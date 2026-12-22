#pragma once

#include "audio_engine.h"
#include "audio_scheduler.h"
#include "event_chain_log.h"
#include "hazard_pool.h"
#include "level_form_m3.h"
#include "pattern_buffer.h"
#include "pattern_catalog.h"
#include "phrase_music_context.h"
#include "plan_scheduler.h"
#include "simulation_view.h"
#include "visual_probe_manifest.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Jukebox, first part (D-M3-11, ADR-0011 P-03): LevelFormM3_v1 and test threats, seen and heard together. No player,
// no collisions, no raylib here. The live window and the offline scenario run the same JukeboxRun.
namespace cymatica::cacp {

inline constexpr std::uint64_t kJukeboxFirstSeed = 100;         // seeds 1, 2 and 3 are for D-M3-10 (ADR-0011 P-04)
inline constexpr const char* kJukeboxMappingMode = "test_cycle"; // not a MappingMode: nothing is chosen from the music

// Fills `out` with the threats of one slot and returns the pattern id; empty id and buffer for a slot without threats.
// Same inputs as CandidateGenerator::generateSlot: M3.4 passes the generator here instead of testThreats().
struct SlotThreats {
    std::string patternId;
    std::string problem; // why the slot stayed empty
};
using ThreatSource = std::function<SlotThreats(const core::PhraseMusicContext& music, std::uint32_t slot,
                                               std::span<const core::OccupancyInterval> occupied,
                                               generation::PatternBuffer& out)>;

// Test threats: the patterns of the catalog in a fixed order, short ones first and one family after the other, with
// their baseline parameters and no transform. The music gives the times of the waves, never the pattern.
[[nodiscard]] ThreatSource testThreats(const generation::PatternCatalog& catalog, std::uint64_t endOfFormFrame);

// One slot of the level, as staged.
struct JukeboxPattern {
    std::uint32_t slotIndex{0}; // inside the level
    std::uint32_t phrase{0};
    std::uint32_t slot{0};
    std::string patternId;
    std::string status; // "Staged", or why the slot has no threats
    std::vector<core::PlannedHazard> hazards; // empty unless staged
    core::ChladniFigure figure{};
    std::uint64_t firstTick{0}; // first telegraph
    std::uint64_t endTick{0};   // last end

    [[nodiscard]] bool operator==(const JukeboxPattern&) const = default;
};

class JukeboxRun {
public:
    // The music is planned here, whole. Check valid() before anything else.
    JukeboxRun(std::uint64_t seed, const generation::PatternCatalog& catalog);
    JukeboxRun(const JukeboxRun&) = delete;
    JukeboxRun& operator=(const JukeboxRun&) = delete;

    [[nodiscard]] bool valid() const noexcept { return clock_.has_value(); }
    [[nodiscard]] const audio::LevelFormM3PlanResult& music() const noexcept { return music_; }
    [[nodiscard]] std::uint64_t endFrame() const noexcept { return music_.sectionBoundariesFrames.endOfFormFrame; }

    // --- Audio: every note and command goes through the engine, on its render cursor ---
    // Before the first block, or before the device starts.
    void startAudio(audio::AudioEngine& engine);
    void feedAudio(std::uint64_t renderCursor, audio::AudioEngine& engine);
    // Pause or resume. Ignored, returning false, until the engine has answered the previous request, and after the end.
    bool togglePause(audio::AudioEngine& engine);
    [[nodiscard]] bool paused() const noexcept { return paused_; }
    [[nodiscard]] bool stopped() const noexcept { return stopAck_.status == audio::AudioCommandStatus::Applied; }
    [[nodiscard]] std::span<const audio::AudioCommandAck> tempoAcks() const noexcept { return tempoAcks_; }
    [[nodiscard]] const audio::AudioCommandAck& stopAck() const noexcept { return stopAck_; }
    [[nodiscard]] std::uint32_t rejectedCommands() const noexcept { return rejectedCommands_; }
    [[nodiscard]] std::uint64_t backpressureDrops() const noexcept { return notes_.backpressureDrops(); }
    // Of the last tempo applied by the engine at or before `frame`; 0 before the first.
    [[nodiscard]] std::uint64_t tempoEpochAt(std::uint64_t frame) const noexcept;

    // --- Threats: every tick is stepped, one at a time ---
    void stepTo(std::uint64_t tick);
    [[nodiscard]] std::uint64_t nextTick() const noexcept { return nextTick_; }
    [[nodiscard]] const std::vector<JukeboxPattern>& patterns() const noexcept { return patterns_; }
    [[nodiscard]] std::uint32_t threatsWithoutPlace() const noexcept { return threatsWithoutPlace_; }
    [[nodiscard]] std::uint32_t liveTelegraphs() const noexcept;
    [[nodiscard]] std::uint32_t liveActive() const noexcept;

    // The state after the last step, seen `framesPast` frames after its boundary, less than one tick.
    [[nodiscard]] gameplay::SimulationView view(std::uint32_t framesPast = 0) const noexcept;

private:
    struct Slot {
        std::uint32_t phrase{0};
        std::uint32_t slot{0};
        std::uint64_t earliestTelegraphFrame{0};
    };
    struct Live {
        std::uint64_t eventId{0};
        gameplay::HazardHandle handle{};
    };
    void planSlots();
    void stageDueSlots(std::uint64_t tick);
    void onAck(const audio::AudioCommandAck& ack);

    audio::LevelFormM3PlanResult music_;
    std::optional<audio::MusicClock> clock_;

    audio::AudioScheduler notes_;
    std::vector<audio::AudioCommandAck> tempoAcks_;
    audio::AudioCommandAck stopAck_{};
    std::uint32_t rejectedCommands_{0};
    std::uint32_t commandsSent_{0}; // of the tempo changes and the stop, in order
    std::uint64_t nextPauseId_{0};
    bool pausePending_{false};
    bool paused_{false};

    ThreatSource threats_;
    std::vector<Slot> slots_;
    std::size_t stagedSlots_{0};
    std::vector<JukeboxPattern> patterns_;
    generation::PatternBuffer buffer_;
    gameplay::PlanScheduler plan_;
    gameplay::HazardPool pool_;
    std::vector<Live> live_;
    std::uint64_t nextTick_{0};
    std::uint32_t threatsWithoutPlace_{0};
};

// The frame to draw while the device plays. The estimate of the engine moves by whole blocks: this follows it with the
// clock of the window, corrects the drift little by little, never goes back and never passes the render cursor.
class PresentationFollower {
public:
    // Farther than this the estimate is taken as it is (a stall, or the first call).
    static constexpr double kSnapFrames = 4'800.0;

    std::uint64_t advance(const audio::AudioTelemetryFrame& telemetry, double deltaSeconds) noexcept;

private:
    double frame_{0.0};
};

// --- jukebox_v1, offline: images, WAV and manifests of one plan ---
struct JukeboxOptions {
    std::uint64_t seed{kJukeboxFirstSeed};
    // First tick of the 10 s of images; by default the window is centred on the change of section A to B.
    std::optional<std::uint64_t> fromTick;
    std::uint32_t visualInvariantsVersion{0}; // graphics::kVisualInvariantsVersion: this library does not see graphics
    std::filesystem::path catalogDirectory{"data/patterns"};
    std::filesystem::path outputDirectory; // empty: artifacts/cacp/jukebox_v1_seed_<seed>
};

// Draws the state in "player" or "debug" and writes a PNG; its size, or nullopt on failure (graphics::captureView).
using JukeboxCapture = std::function<std::optional<std::size_t>(const gameplay::SimulationView& state,
                                                                const std::string& view,
                                                                const std::filesystem::path& png)>;

// One wave of a pattern against the notes the engine played.
struct JukeboxWave {
    std::uint32_t slotIndex{0};
    std::uint64_t activationFrame{0};
    std::uint64_t activationTick{0};
    std::uint32_t threats{0};
    std::uint32_t leadRole{0}; // audio::MusicRole
    bool onLeadNote{false};    // the lead role plays in this sixteenth; otherwise it is silent in the first half of the
                               // window and the wave starts with the window (engine/generation/pattern_emitter.h)
    std::int64_t noteOffsetFrames{0}; // onLeadNote: first note of the lead role minus activation
    bool explained{false};     // one of the two cases, checked on the applied events
};

struct JukeboxResult {
    bool passed{false};
    std::string failureReason;
    std::uint64_t seed{0};
    std::filesystem::path directory;
    std::filesystem::path manifestPath;
    std::string wavSha256;
    std::uint64_t capturedFrames{0};
    std::uint64_t droppedEvents{0};
    std::uint64_t deferredEvents{0};
    std::uint64_t appliedNotes{0};
    std::uint64_t notesOffPlan{0};
    float peakDbfs{-120.0f};
    std::vector<JukeboxPattern> patterns;
    std::vector<JukeboxWave> waves;
    VisualProbeManifest visual;
};

// Notes of the plan the engine did not play once, at their frame, plus notes it played without a plan.
[[nodiscard]] std::uint64_t notesOffPlan(const audio::LevelFormM3PlanResult& music,
                                         std::span<const audio::AppliedEventRecord> records);

// Explains each wave of a pattern with the notes really played: either the lead role plays in its sixteenth, or that
// role is silent in the first half of the window, in the plan as in the engine, and the wave starts with the window.
[[nodiscard]] std::vector<JukeboxWave> explainWaves(const JukeboxPattern& pattern, const generation::PatternDefinition& definition,
                                                    const core::PhraseMusicContext& music,
                                                    std::span<const audio::AppliedEventRecord> records);

[[nodiscard]] JukeboxResult runJukeboxV1(const JukeboxOptions& options, const JukeboxCapture& capture);

} // namespace cymatica::cacp
