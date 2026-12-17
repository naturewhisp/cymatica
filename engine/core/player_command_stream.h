#pragma once

#include "input_action.h"
#include "input_frame.h"
#include "player_command.h"

#include <cstdint>
#include <span>
#include <unordered_set>
#include <vector>

namespace cymatica::core {

// Complete in-memory input_trace_v1 record (D-M3-02, NT-02). JSON persistence lives in cymatica_replay (M3.4).
struct InputTrace {
    std::uint32_t schemaVersion{kInputTraceSchemaVersion};
    std::vector<InputTraceEntry> entries{};
    bool closed{false};
    std::uint64_t closedAtTick{0};
    bool technicalSuspensionOccurred{false};
    std::uint64_t technicalSuspensionTick{0};

    [[nodiscard]] bool reproducible() const noexcept { return !technicalSuspensionOccurred; }
    [[nodiscard]] bool operator==(const InputTrace&) const noexcept = default;
};

// Reconstructs the exact PlayerCommand delivered at `tick` from a recorded InputTrace.
[[nodiscard]] PlayerCommand replayTraceCommandAt(const InputTrace& trace, std::uint64_t tick,
                                                   std::uint32_t inputSession = 0) noexcept;

struct AgentCommandBatch {
    std::uint64_t batchId{0};
    std::uint32_t inputSession{0};
    std::span<const NormalizedAction> entries{};
};

// Coordinator-thread command router unifying physical frames, agent batches, session boundaries, and input_trace_v1.
class PlayerCommandStream {
public:
    explicit PlayerCommandStream(ActionSource initialSource = ActionSource::PhysicalInput);

    void setActiveSource(ActionSource source);
    [[nodiscard]] ActionSource activeSource() const noexcept { return activeSource_; }
    [[nodiscard]] std::uint32_t inputSession() const noexcept { return inputSession_; }
    [[nodiscard]] bool isPaused() const noexcept { return paused_; }
    [[nodiscard]] std::uint64_t nextExpectedTick() const noexcept { return nextExpectedTick_; }

    // Session-level transitions (step 1 of M3_0_Decisions_Proposal §1.1).
    void onPause();
    void onResume();
    void onFocusLost();
    void onStop(std::uint64_t currentTick);
    void onReset(std::uint64_t currentTick);
    void onTechnicalSuspension(std::uint64_t currentTick);

    // Resets stream and trace for a brand-new run.
    void resetForNewRun(ActionSource source = ActionSource::PhysicalInput);

    // Drains the physical frame input once before stepping ticks. Handles Pause -> new session before Dash (NT-03).
    SampledFrameInput beginPhysicalFrame(const PhysicalFrameInput& raw);

    // All-or-nothing agent batch submission (up to kMaxAgentBatchEntries).
    [[nodiscard]] BatchRejection submitAgentBatch(const AgentCommandBatch& batch);

    // Delivers the single PlayerCommand for step `tick` (dash holds for one tick only) and records changes.
    [[nodiscard]] PlayerCommand consumeTickCommand(std::uint64_t tick);

    [[nodiscard]] const InputTrace& trace() const noexcept { return trace_; }

private:
    void invalidateSessionAndReleaseAll();

    ActionSource activeSource_{ActionSource::PhysicalInput};
    std::uint32_t inputSession_{0};
    bool paused_{false};
    std::uint64_t nextExpectedTick_{0};

    std::int8_t physicalMoveX_{0};
    std::int8_t physicalMoveY_{0};
    bool pendingDash_{false};
    PhysicalInputSampler sampler_{};

    std::int8_t agentMoveX_{0};
    std::int8_t agentMoveY_{0};
    std::vector<NormalizedAction> agentQueue_{};
    std::unordered_set<std::uint64_t> appliedBatchIds_{};

    InputTrace trace_{};
    std::int8_t lastRecordedMoveX_{0};
    std::int8_t lastRecordedMoveY_{0};
};

} // namespace cymatica::core
