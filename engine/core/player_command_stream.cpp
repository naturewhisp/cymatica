#include "player_command_stream.h"

#include <algorithm>
#include <cstddef>

namespace cymatica::core {

namespace {

constexpr std::size_t kInitialTraceCapacity = 16'384; // more than the ticks of a level: a stick may change at every tick

[[nodiscard]] bool isValidPlayerAction(InputAction action) noexcept {
    return action == InputAction::MoveX || action == InputAction::MoveY || action == InputAction::Dash;
}

[[nodiscard]] bool isValidActionState(ActionState s) noexcept {
    return s == ActionState::Pressed || s == ActionState::Held || s == ActionState::Released;
}

[[nodiscard]] bool isValidBatchEntry(const NormalizedAction& e) noexcept {
    if (e.source != ActionSource::AgentRunner) return false;
    if (!isValidPlayerAction(e.action) || !isValidActionState(e.state)) return false;
    if (e.action == InputAction::Dash) {
        return e.value == 0 && (e.state == ActionState::Pressed || e.state == ActionState::Released);
    }
    // MoveX / MoveY
    if (e.state == ActionState::Released) {
        return e.value == 0;
    }
    return e.value >= -kAxisMax && e.value <= kAxisMax;
}

} // namespace

PlayerCommand replayTraceCommandAt(const InputTrace& trace, std::uint64_t tick, std::uint32_t inputSession) noexcept {
    const auto it = std::upper_bound(
        trace.entries.begin(), trace.entries.end(), tick,
        [](std::uint64_t t, const InputTraceEntry& entry) { return t < entry.tick; });
    if (it == trace.entries.begin()) {
        return PlayerCommand{.tick = tick, .inputSession = inputSession};
    }
    const InputTraceEntry& active = *(it - 1);
    return PlayerCommand{
        .tick = tick,
        .inputSession = inputSession,
        .moveX = active.moveX,
        .moveY = active.moveY,
        .dashPressed = (active.tick == tick) && active.dashPressed
    };
}

PlayerCommandStream::PlayerCommandStream(ActionSource initialSource)
    : activeSource_(initialSource) {
    trace_.entries.reserve(kInitialTraceCapacity);
}

void PlayerCommandStream::invalidateSessionAndReleaseAll() {
    ++inputSession_;
    physicalMoveX_ = 0;
    physicalMoveY_ = 0;
    pendingDash_ = false;
    agentMoveX_ = 0;
    agentMoveY_ = 0;
    agentQueue_.clear();
}

void PlayerCommandStream::setActiveSource(ActionSource source) {
    if (activeSource_ != source) {
        activeSource_ = source;
        invalidateSessionAndReleaseAll();
    }
}

void PlayerCommandStream::onPause() {
    paused_ = true;
    invalidateSessionAndReleaseAll();
}

void PlayerCommandStream::onResume() {
    paused_ = false;
}

void PlayerCommandStream::onFocusLost() {
    invalidateSessionAndReleaseAll();
}

void PlayerCommandStream::onStop(std::uint64_t currentTick) {
    paused_ = false;
    invalidateSessionAndReleaseAll();
    if (!trace_.closed) {
        trace_.closed = true;
        trace_.closedAtTick = currentTick;
    }
}

void PlayerCommandStream::onReset(std::uint64_t currentTick) {
    paused_ = false;
    invalidateSessionAndReleaseAll();
    if (!trace_.closed) {
        trace_.closed = true;
        trace_.closedAtTick = currentTick;
    }
}

void PlayerCommandStream::onTechnicalSuspension(std::uint64_t currentTick) {
    invalidateSessionAndReleaseAll();
    if (!trace_.technicalSuspensionOccurred) {
        trace_.technicalSuspensionOccurred = true;
        trace_.technicalSuspensionTick = currentTick;
    }
}

void PlayerCommandStream::resetForNewRun(ActionSource source) {
    activeSource_ = source;
    ++inputSession_;
    paused_ = false;
    nextExpectedTick_ = 0;
    physicalMoveX_ = 0;
    physicalMoveY_ = 0;
    pendingDash_ = false;
    agentMoveX_ = 0;
    agentMoveY_ = 0;
    agentQueue_.clear();
    trace_ = InputTrace{};
    trace_.entries.reserve(kInitialTraceCapacity);
    lastRecordedMoveX_ = 0;
    lastRecordedMoveY_ = 0;
}

SampledFrameInput PlayerCommandStream::beginPhysicalFrame(const PhysicalFrameInput& raw) {
    const SampledFrameInput sampled = sampler_.sampleFrame(raw);
    if (activeSource_ != ActionSource::PhysicalInput) {
        return sampled;
    }

    // Step order (M3_0_Decisions_Proposal §1.1): 1. session control (pause), 2. player command.
    if (sampled.pausePressed) {
        if (!paused_) {
            onPause(); // Opens new session and releases all; same-frame or pending dash is discarded.
            return sampled;
        }
        onResume();
        // Held directional axes become active again on resume; same-frame dash with pause is ignored (needs fresh press).
        physicalMoveX_ = sampled.moveX;
        physicalMoveY_ = sampled.moveY;
        pendingDash_ = false;
        return sampled;
    }

    if (paused_) {
        return sampled;
    }

    physicalMoveX_ = sampled.moveX;
    physicalMoveY_ = sampled.moveY;
    if (sampled.dashPressed) {
        pendingDash_ = true;
    }
    return sampled;
}

BatchRejection PlayerCommandStream::submitAgentBatch(const AgentCommandBatch& batch) {
    if (activeSource_ != ActionSource::AgentRunner || batch.inputSession != inputSession_) {
        return BatchRejection::StaleSession;
    }
    if (appliedBatchIds_.contains(batch.batchId)) {
        return BatchRejection::DuplicateBatchId;
    }
    if (batch.entries.size() > kMaxAgentBatchEntries) {
        return BatchRejection::TooManyEntries;
    }

    for (std::size_t i = 0; i < batch.entries.size(); ++i) {
        const NormalizedAction& e = batch.entries[i];
        if (!isValidBatchEntry(e)) {
            return BatchRejection::InvalidEntry;
        }
        if (e.targetTick < nextExpectedTick_) {
            return BatchRejection::LateEntry;
        }
        if (i > 0 && e.targetTick < batch.entries[i - 1].targetTick) {
            return BatchRejection::NotInTickOrder;
        }
        // Within the batch, entries are non-decreasing by targetTick: scan backward only over equal ticks.
        for (std::size_t j = i; j > 0 && batch.entries[j - 1].targetTick == e.targetTick; --j) {
            if (batch.entries[j - 1].action == e.action) {
                return BatchRejection::DuplicateAction;
            }
        }
        // In the existing sorted queue, binary-search the tick range.
        const auto qBegin = std::lower_bound(
            agentQueue_.begin(), agentQueue_.end(), e.targetTick,
            [](const NormalizedAction& queued, std::uint64_t t) { return queued.targetTick < t; });
        for (auto it = qBegin; it != agentQueue_.end() && it->targetTick == e.targetTick; ++it) {
            if (it->action == e.action) {
                return BatchRejection::DuplicateAction;
            }
        }
    }

    appliedBatchIds_.insert(batch.batchId);
    agentQueue_.insert(agentQueue_.end(), batch.entries.begin(), batch.entries.end());
    std::stable_sort(agentQueue_.begin(), agentQueue_.end(), [](const NormalizedAction& a, const NormalizedAction& b) {
        return a.targetTick < b.targetTick;
    });
    return BatchRejection::None;
}

PlayerCommand PlayerCommandStream::consumeTickCommand(std::uint64_t tick) {
    if (tick >= nextExpectedTick_) {
        nextExpectedTick_ = tick + 1;
    }

    PlayerCommand cmd{.tick = tick, .inputSession = inputSession_};
    if (!paused_) {
        if (activeSource_ == ActionSource::PhysicalInput) {
            cmd.moveX = physicalMoveX_;
            cmd.moveY = physicalMoveY_;
            cmd.dashPressed = pendingDash_;
            pendingDash_ = false;
        } else {
            // Drop any stale queued items before `tick` defensively, then consume all items for `tick`.
            std::size_t start = 0;
            while (start < agentQueue_.size() && agentQueue_[start].targetTick < tick) {
                ++start;
            }
            std::size_t end = start;
            while (end < agentQueue_.size() && agentQueue_[end].targetTick == tick) {
                ++end;
            }

            // Canonical intra-tick order (M3_0_Decisions_Proposal §1.1): releases -> axes -> presses.
            for (std::size_t i = start; i < end; ++i) {
                const NormalizedAction& a = agentQueue_[i];
                if (a.state == ActionState::Released) {
                    if (a.action == InputAction::MoveX) agentMoveX_ = 0;
                    else if (a.action == InputAction::MoveY) agentMoveY_ = 0;
                }
            }
            for (std::size_t i = start; i < end; ++i) {
                const NormalizedAction& a = agentQueue_[i];
                if (a.state != ActionState::Released &&
                    (a.action == InputAction::MoveX || a.action == InputAction::MoveY)) {
                    const auto v = static_cast<std::int8_t>(std::clamp<std::int16_t>(a.value, -kAxisMax, kAxisMax));
                    if (a.action == InputAction::MoveX) agentMoveX_ = v;
                    else agentMoveY_ = v;
                }
            }
            bool dash = false;
            for (std::size_t i = start; i < end; ++i) {
                const NormalizedAction& a = agentQueue_[i];
                if (a.action == InputAction::Dash && a.state == ActionState::Pressed) {
                    dash = true;
                }
            }
            if (end > 0) {
                agentQueue_.erase(agentQueue_.begin(), agentQueue_.begin() + static_cast<std::ptrdiff_t>(end));
            }

            cmd.moveX = agentMoveX_;
            cmd.moveY = agentMoveY_;
            cmd.dashPressed = dash;
        }
    }

    if (!trace_.closed) {
        if (cmd.dashPressed || cmd.moveX != lastRecordedMoveX_ || cmd.moveY != lastRecordedMoveY_) {
            trace_.entries.push_back(InputTraceEntry{
                .tick = tick,
                .moveX = cmd.moveX,
                .moveY = cmd.moveY,
                .dashPressed = cmd.dashPressed
            });
            lastRecordedMoveX_ = cmd.moveX;
            lastRecordedMoveY_ = cmd.moveY;
        }
    }

    return cmd;
}

} // namespace cymatica::core
