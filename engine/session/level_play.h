#pragma once

#include "input_frame.h"
#include "level_coordinator.h"
#include "play_record.h"
#include "player.h"
#include "player_command_stream.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// A level with somebody in it (M3.4): the coordinator, the commands, the Seme, the collisions, the recording. The
// window, the captures and the tests step this same class; hits are counted and nobody loses (D-M3-10).
namespace cymatica::session {

class LevelPlay {
public:
    LevelPlay(const LevelConfig& config, const generation::PatternCatalog& catalog,
              core::ActionSource source = core::ActionSource::PhysicalInput);
    // Plays a recording again: the commands come from it alone.
    LevelPlay(const LevelConfig& config, const generation::PatternCatalog& catalog, const core::InputTrace& script);

    [[nodiscard]] LevelCoordinator& level() noexcept { return level_; }
    [[nodiscard]] const LevelCoordinator& level() const noexcept { return level_; }
    // Agents hand in their batches here. The source of the commands is the one of this stream and has no copy.
    [[nodiscard]] core::PlayerCommandStream& commands() noexcept { return commands_; }

    // The keys and the stick, once per image, after LevelCoordinator::feedAudio and before the ticks. The pause of the
    // player and of the audio change together: a press the engine cannot take yet is not taken by the game either.
    // Losing the focus releases everything, and nothing pressed elsewhere counts when it comes back.
    void readFrame(const core::PhysicalFrameInput& raw, bool focused, audio::AudioEngine& engine);
    [[nodiscard]] std::uint32_t pauses() const noexcept { return pauses_; }

    // The window lost too much time (spec 20.3). Every tick is still stepped, with the controls released; the game goes
    // on record as disturbed.
    void suspend();

    // One tick, in the order of M3_0_Decisions_Proposal 1.1: command, events of the plan, player, threats, collisions.
    void step();
    void stepTo(std::uint64_t tick) {
        while (level_.nextTick() <= tick) step();
    }
    // Every tick of the form has been stepped. The sound may have reached the end just before (LevelCoordinator::over).
    [[nodiscard]] bool reachedEnd() const noexcept { return level_.nextTick() > core::frameToTick(level_.endFrame()); }
    // Closes the recording at the next tick. To be called once, after the last step.
    void finish();

    [[nodiscard]] const gameplay::PlayerState& player() const noexcept { return player_; } // S(nextTick)
    struct Hit {
        std::uint64_t tick{0};
        std::uint64_t eventId{0};
        [[nodiscard]] constexpr bool operator==(const Hit&) const noexcept = default;
    };
    [[nodiscard]] std::span<const Hit> hits() const noexcept { return hits_; }
    [[nodiscard]] std::span<const std::uint64_t> dashTicks() const noexcept { return dashTicks_; }
    [[nodiscard]] std::uint64_t stateDigest() const noexcept { return digest_; }

    // The last step k: the player between S(k) and S(k + 1). With framesPast 0 it is the picture of the boundary k,
    // which VisualProbe takes before the move: a hit of step k shows from the next one.
    [[nodiscard]] gameplay::SimulationView view(std::uint32_t framesPast = 0) const noexcept;

    [[nodiscard]] replay::PlayRecord record() const;

private:
    void reserve();

    LevelCoordinator level_;
    core::PlayerCommandStream commands_;
    std::optional<core::InputTrace> script_;
    gameplay::PlayerState before_{};
    gameplay::PlayerState player_{};
    gameplay::PlayerStep last_{};
    std::vector<Hit> hits_;
    std::vector<std::uint64_t> dashTicks_;
    std::uint64_t digest_{0};
    std::uint32_t pauses_{0};
    bool focused_{true};
};

// The level a recording speaks of. nullopt, with the reason, when rules, catalog or player are not those of today. A
// game of the playtest needs its key.
[[nodiscard]] std::optional<LevelConfig> levelOf(const replay::PlayRecord& record, const generation::PatternCatalog& catalog, std::string& why,
                                                 const std::optional<PlaytestKey>& key = std::nullopt);

// Plays the recording again without audio. Empty when every tick, hit and decision is the same; otherwise the reason.
[[nodiscard]] std::string checkRecording(const replay::PlayRecord& record, const generation::PatternCatalog& catalog,
                                         const std::optional<PlaytestKey>& key = std::nullopt);

} // namespace cymatica::session
