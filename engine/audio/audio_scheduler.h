#pragma once

#include "audio_engine.h"
#include "event_chain_log.h"
#include "music_intent.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cymatica::audio {

struct AudioSchedulerConfig {
    // Nominal lookahead: 150 ms = 7200 frames at 48 kHz (18 ticks at 120 Hz) (ADR-0003 D-M2-03)
    // Allowed range: 100-250 ms (4800 to 12000 frames)
    std::uint64_t lookaheadFrames{7200};
    std::uint32_t sampleRate{48000};
};

// Ahead-of-time lookahead audio event scheduler (Spec §16.9, §20.7, ADR-0003 D-M2-03)
// Owned exclusively by the Coordinator thread; single producer to AudioEngine's SpscQueue.
class AudioScheduler {
public:
    explicit AudioScheduler(const AudioSchedulerConfig& config = {}) noexcept;

    // Stable ordering comparator implementing Spec §7.5:
    // (sampleFrame, eventPriority [NoteOff < ParameterChange < NoteOn], eventId)
    struct EventPriorityComparator {
        bool operator()(const ScheduledAudioEvent& a, const ScheduledAudioEvent& b) const noexcept {
            if (a.sampleFrame != b.sampleFrame) {
                return a.sampleFrame < b.sampleFrame;
            }
            if (a.type != b.type) {
                return static_cast<std::uint8_t>(a.type) < static_cast<std::uint8_t>(b.type);
            }
            return a.eventId < b.eventId;
        }
    };

    // Staging API (Coordinator thread only, outside realtime audio callback)
    void stageEvent(const ScheduledAudioEvent& event);
    void scheduleIntent(const MusicIntentEvent& intent, std::uint64_t transportEpoch = 0);
    // Explicit NoteOff scheduling for open-pad leases (ADR-0003 D-M2-04 §4, INC3-R01)
    void scheduleNoteOff(std::uint64_t eventId, MusicRole role, std::uint64_t sampleFrame, std::uint64_t transportEpoch = 0);

    // NoteOffs sent from now on, at or after this frame, carry kEventFlagFinalRelease (ADR-0011 P-13). Never by default.
    void setFinalReleaseFrom(std::uint64_t frame) noexcept { finalReleaseFrom_ = frame; }

    // Staging revocation (ADR-0005 D-M2-09, INC4-R01, INC4-R02):
    // Removes staged NoteOn events with sampleFrame >= boundaryFrame and their staged NoteOffs.
    // Preserves staged NoteOff events whose NoteOn was already committed to AudioEngine (sampleFrame < boundaryFrame).
    // Returns the number of events removed.
    std::size_t revokeFromFrame(std::uint64_t boundaryFrame);

    // Transport epoch tracking
    void setTransportEpoch(std::uint64_t epoch) noexcept;
    [[nodiscard]] std::uint64_t transportEpoch() const noexcept;

    // Lookahead dispatch: pushes events within [currentRenderCursor, currentRenderCursor + lookaheadFrames]
    // into AudioEngine::scheduleAudioEvent. Returns number of events successfully dispatched in this call.
    std::size_t dispatchDueEvents(std::uint64_t currentRenderCursor, AudioEngine& audioEngine);

    // Backpressure & telemetry accessors
    [[nodiscard]] std::size_t stagedEventCount() const noexcept;
    [[nodiscard]] std::uint64_t totalDispatchedEvents() const noexcept;
    [[nodiscard]] std::uint64_t backpressureDrops() const noexcept;
    [[nodiscard]] std::uint64_t lookaheadFrames() const noexcept;
    void setLookaheadFrames(std::uint64_t frames) noexcept;

    void clear() noexcept;
    // Clears the staging on an applied Stop: logged as ClearedAtStop with the Stop frame as causal context
    // (ADR-0006 D-M2-12, DIF-5a-01). A plain clear() is logged as Cleared, which O3 never admits.
    void clearAtStop(std::uint64_t stopFrame) noexcept;
    void resetDiagnosticCounters() noexcept;

    // O3 scheduler log (ADR-0006 D-M2-12): one record per event sent to the engine SPSC (Sent) or removed from
    // the staging before being sent (Canceled: Revoked, ClearedAtStop). Optional, null by default; Coordinator
    // thread only. A rejected push under backpressure is not a cancellation: the event stays staged.
    void setEventLog(SchedulerEventLog* log) noexcept;

private:
    AudioSchedulerConfig config_{};
    std::uint64_t currentEpoch_{1};
    std::uint64_t finalReleaseFrom_{UINT64_MAX};
    std::vector<ScheduledAudioEvent> stagedEvents_{};
    std::uint64_t totalDispatched_{0};
    std::uint64_t backpressureDrops_{0};
    SchedulerEventLog* eventLog_{nullptr};

    void logEvent(const ScheduledAudioEvent& e, SchedulerEventKind kind, EventCancelReason reason,
                  std::uint64_t contextFrame = 0) noexcept {
        if (eventLog_ != nullptr) {
            eventLog_->push(SchedulerEventRecord{.id = EventIdentity::of(e), .kind = kind, .reason = reason,
                                                 .contextFrame = contextFrame});
        }
    }
    void clearWithReason(EventCancelReason reason, std::uint64_t contextFrame) noexcept;
};

} // namespace cymatica::audio
