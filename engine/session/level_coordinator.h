#pragma once

#include "audio_engine.h"
#include "audio_scheduler.h"
#include "candidate_generator.h"
#include "hazard_pool.h"
#include "level_form_m3.h"
#include "level_validator.h"
#include "music_clock.h"
#include "music_planner.h"
#include "pattern_buffer.h"
#include "pattern_catalog.h"
#include "phrase_music_context.h"
#include "plan_scheduler.h"
#include "planning_horizon.h"
#include "playtest.h"
#include "run_record.h"
#include "simulation_view.h"
#include "wall.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The level while it is played (M3.4, NT-31): the piece of LevelFormM3_v1, the threats of CandidateGenerator and their
// queue, planned on the way with the horizon of D-M3-07. One thread; the audio callback is on the other side of the
// queues of AudioEngine.
namespace cymatica::session {

inline constexpr std::uint64_t kFirstToolSeed = 100; // seeds 1, 2 and 3 are for D-M3-10 (ADR-0011 P-04)
inline constexpr std::uint32_t kSlotsPerPhrase = 2;  // LevelFormM3_v1 is in 4/4
inline constexpr std::uint32_t kLevelSlotCount = audio::kLevelFormM3PhraseCount * kSlotsPerPhrase;

inline constexpr std::string_view kLevelRunMode = "level_m3"; // RunRecord::mode

struct LevelConfig {
    std::uint64_t seed{kFirstToolSeed};
    generation::MappingMode mapping{generation::MappingMode::Structural};
    std::vector<gameplay::Wall> walls; // of the assembled level; M3 has none, and the check of the level counts these
    std::optional<PlaytestKey> playtest{}; // the only way to a seed below 100
};
[[nodiscard]] bool seedAllowed(const LevelConfig& config) noexcept;

struct LevelMusic {
    audio::LevelFormM3Profile profile{};
    audio::FormPlan form{};
    audio::LevelFormM3SectionBoundaries sections{};
    std::array<audio::PhrasePlan, audio::kLevelFormM3PhraseCount> phrases{};
    std::vector<std::vector<audio::MusicIntentEvent>> intentsPerPhrase;                    // empty until planned
    std::array<core::PhraseMusicContext, audio::kLevelFormM3PhraseCount> contexts{};       // the same
};

// One slot of the level, once decided.
struct LevelSlot {
    std::uint32_t slotIndex{0}; // inside the level
    std::uint32_t phrase{0};
    std::uint32_t slot{0};
    generation::SlotDecision decision{};
    std::vector<core::PlannedHazard> hazards; // empty for a pause
    core::ChladniFigure figure{};
    std::uint64_t exposeFrame{UINT64_MAX}; // first telegraph
    std::uint64_t firstTick{0};
    std::uint64_t endTick{0};
    bool recoveryWindow{false};            // its plan came too late: no new threats (spec 14.6)
    bool committedBeforeTempoChange{false}; // kept across a tempo change: may be off the grid of sixteenths

    [[nodiscard]] bool operator==(const LevelSlot&) const = default;
};
[[nodiscard]] std::string_view slotStatus(const LevelSlot& slot) noexcept; // "Staged", "RecoveryWindow" or the pause

class LevelCoordinator {
public:
    // What the last step planned. At most one piece per tick; only these ticks may take memory.
    enum class Work : std::uint8_t { None = 0, Phrase, Slot };

    // Plans what the horizon asks at frame 0. Check problem() before anything else.
    LevelCoordinator(const LevelConfig& config, const generation::PatternCatalog& catalog);
    ~LevelCoordinator();
    LevelCoordinator(const LevelCoordinator&) = delete;
    LevelCoordinator& operator=(const LevelCoordinator&) = delete;

    // Empty while all is well. Otherwise the level must stop and say this; no other seed is tried.
    [[nodiscard]] const std::string& problem() const noexcept { return problem_; }

    [[nodiscard]] const LevelConfig& config() const noexcept { return config_; }
    [[nodiscard]] const LevelMusic& music() const noexcept { return music_; }
    [[nodiscard]] const audio::MusicClock& clock() const noexcept { return clock_; }
    [[nodiscard]] std::uint64_t endFrame() const noexcept { return music_.sections.endOfFormFrame; }
    [[nodiscard]] std::uint32_t phrasesPlanned() const noexcept { return phrasesPlanned_; }
    [[nodiscard]] std::span<const LevelSlot> slots() const noexcept { return std::span(slots_).first(slotsPlanned_); }
    [[nodiscard]] bool fullyPlanned() const noexcept { return slotsPlanned_ == kLevelSlotCount; }
    [[nodiscard]] const replay::RunRecord& record() const noexcept { return record_; }
    // For what happens outside the plan, as a technical suspension: the run is no longer comparable.
    void recordIntervention(std::string_view reason);

    // --- Audio: every note and command goes through the engine, on its render cursor ---
    // Before the first block, or before the device starts.
    void startAudio(audio::AudioEngine& engine);
    void feedAudio(std::uint64_t renderCursor, audio::AudioEngine& engine);
    // The engine stops when the last notes have faded away, not at the end of the form (ADR-0011 P-13).
    [[nodiscard]] std::uint64_t stopFrame() const noexcept {
        return endFrame() + audio::VoiceAllocator::kFinalReleaseSeconds * static_cast<std::uint64_t>(core::kSampleRate);
    }
    // The form has been rendered whole: what still sounds is the fading of its last notes.
    [[nodiscard]] bool over() const noexcept { return renderCursor_ >= endFrame(); }
    // Pause or resume. Ignored, returning false, until the engine has answered the previous request, and after the end.
    bool togglePause(audio::AudioEngine& engine);
    [[nodiscard]] bool paused() const noexcept { return paused_; }
    [[nodiscard]] bool pausePending() const noexcept { return pausePending_; }
    [[nodiscard]] bool stopped() const noexcept { return stopAck_.status == audio::AudioCommandStatus::Applied; }
    [[nodiscard]] std::span<const audio::AudioCommandAck> tempoAcks() const noexcept { return tempoAcks_; }
    [[nodiscard]] const audio::AudioCommandAck& stopAck() const noexcept { return stopAck_; }
    [[nodiscard]] std::uint32_t rejectedCommands() const noexcept { return rejectedCommands_; }
    [[nodiscard]] std::uint64_t backpressureDrops() const noexcept { return notes_.backpressureDrops(); }
    // Of the last tempo applied by the engine at or before `frame`; 0 before the first.
    [[nodiscard]] std::uint64_t tempoEpochAt(std::uint64_t frame) const noexcept;

    // A tempo change nobody planned (M3_0_Music_Decisions_Proposal 2.4): it lands on the first phrase that can still
    // take it, everything revocable is planned again, what is committed stays where it is. Returns that frame; nullopt,
    // changing nothing, for a tempo or metre the level does not support or when no phrase is left.
    std::optional<std::uint64_t> requestTempoMap(const audio::TempoMap& map);

    // --- Threats: every tick is stepped, one at a time ---
    // Step nextTick(): one piece of planning if due, then the events of the queue in the order of ADR-0011 P-10.
    void step();
    void stepTo(std::uint64_t tick) {
        while (nextTick_ <= tick) step();
    }
    [[nodiscard]] Work lastWork() const noexcept { return lastWork_; }
    [[nodiscard]] std::uint64_t nextTick() const noexcept { return nextTick_; }
    [[nodiscard]] gameplay::HazardPool& pool() noexcept { return pool_; }
    [[nodiscard]] const gameplay::HazardPool& pool() const noexcept { return pool_; }
    [[nodiscard]] std::span<const core::OccupancyInterval> occupancy() const noexcept { return plan_.occupancy(); }
    [[nodiscard]] std::uint32_t threatsWithoutPlace() const noexcept { return threatsWithoutPlace_; }
    [[nodiscard]] std::uint32_t liveTelegraphs() const noexcept;
    [[nodiscard]] std::uint32_t liveActive() const noexcept;

    // The state after the last step, seen `framesPast` frames after its boundary, less than one tick. No player.
    [[nodiscard]] gameplay::SimulationView view(std::uint32_t framesPast = 0) const noexcept;

    // D-M3-10 on what was decided so far, with the walls the level really has (NT-33).
    [[nodiscard]] generation::LevelValidityReport validity() const;

    // Fault injection for NT-18: while true no plan is delivered, as with a planner that takes too long.
    void holdPlanning(bool held) noexcept { planningHeld_ = held; }

private:
    struct TempoChange {
        std::uint32_t bar{0};
        audio::TempoMap map{};
        std::uint64_t commandId{0};
        bool sent{false};
    };
    struct Live {
        std::uint64_t eventId{0};
        gameplay::HazardHandle handle{};
    };

    void fail(const std::string& why) {
        if (problem_.empty()) problem_ = why;
    }
    [[nodiscard]] bool started() const noexcept { return nextTick_ > 0 || renderCursor_ > 0; }
    [[nodiscard]] std::uint64_t now() const noexcept; // F_now of D-M3-07
    [[nodiscard]] std::uint64_t epochAtBar(std::uint32_t bar) const noexcept;
    bool layOutForm();             // clock, frames of the phrases not planned yet and horizons, from tempoChanges_
    void makeGenerator();
    Work planOne(std::uint64_t planningFrame);
    void planPhrase();
    void planSlot();
    void onAck(const audio::AudioCommandAck& ack);

    LevelConfig config_;
    generation::PatternCatalog catalog_;
    std::string problem_;
    replay::RunRecord record_;

    // Music
    LevelMusic music_;
    audio::MusicClock clock_;
    std::array<audio::PhraseSlotMetrics, audio::kLevelFormM3PhraseCount> metrics_{};
    std::vector<TempoChange> tempoChanges_; // by bar, the first at bar 0
    audio::MusicPlanner planner_;
    std::array<audio::MusicPlanner::PlannerCheckpoint, audio::kLevelFormM3PhraseCount> checkpoints_{};
    std::uint32_t phrasesPlanned_{0};

    // Audio
    audio::AudioScheduler notes_;
    std::vector<audio::AudioCommandAck> tempoAcks_;
    audio::AudioCommandAck stopAck_{};
    std::uint64_t renderCursor_{0};
    std::uint32_t rejectedCommands_{0};
    std::uint64_t nextTempoId_{0};
    std::uint64_t nextPauseId_{0};
    bool stopSent_{false};
    bool pausePending_{false};
    bool paused_{false};

    // Threats
    std::unique_ptr<generation::CandidateGenerator> generator_;
    std::vector<LevelSlot> slots_; // all of them, the memory taken at construction
    std::uint32_t slotsPlanned_{0};
    std::uint64_t nextPatternId_{1};
    core::PhraseMusicContext recoveryContext_{};
    generation::PatternBuffer buffer_;
    gameplay::PlanScheduler plan_;
    gameplay::HazardPool pool_;
    std::vector<Live> live_;
    std::uint64_t nextTick_{0};
    std::uint32_t threatsWithoutPlace_{0};
    Work lastWork_{Work::None};
    bool planningHeld_{false};
};

} // namespace cymatica::session
