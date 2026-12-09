// Single translation unit containing MINIAUDIO_IMPLEMENTATION in the whole project
// (spec section 28.2, ADR-0001). No other target may open an audio device.
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#ifdef MA_SUPPORT_WASAPI
#include <audioclient.h> // IAudioClock for the device probe (CP-1, R-M25-8); the device stays owned by miniaudio
#endif

#include "audio_engine.h"
#include "audio_probe.h"
#include "music_clock.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <memory>

#if defined(_MSC_VER) || defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

namespace cymatica::audio {

struct AudioEngine::Impl {
    static constexpr std::size_t kCommandCapacity = 128;

    ma_device device{};
    ma_waveform waveform{};
    void* deviceClock{nullptr}; // IAudioClock of the playback client, obtained on demand outside the callback
    void* deviceClockClient{nullptr}; // the client the clock was taken from (DIF-CP1-CLOCK-01)
    bool deviceInitialized{false};
    std::atomic<bool> deviceStarted{false};
    std::uint32_t sampleRate{48000};
    std::uint32_t channels{2};

    std::atomic<AudioProbe*> audioProbe{nullptr}; // Lock-free PCM tap (ADR-0003 D-AO-02)
    std::atomic<std::uint32_t> probeActiveWriters_{0}; // Quiescence tracker (DIF-M2-01)

    // Master control state owned by the control/game thread (§20.5, DIF-M1-17)
    AudioControlFrame masterControl_{};
    std::size_t inFlightCommands_{0}; // Tracked on control/game thread for guaranteed ack delivery (DIF-M1-18)

    static constexpr std::size_t kScheduledEventCapacity = 256;

    // Transport cursors and epoch (§7.5, §20.8, ADR-0002)
    std::uint64_t deviceFramesRendered{0};
    std::uint64_t transportEpoch{1};
    std::uint64_t minValidEpoch_{1};                  // Earliest valid epoch after destructive stop/reset (D-M2-04)
    TransportState transportState{TransportState::Running};
    float activeVolume{0.0f};
    std::atomic<std::uint64_t> renderCursor{0};        // Synchronized authoritative 48 kHz timeline (DIF-M1-16)
    std::atomic<std::uint64_t> droppedAcks{0};         // Dropped command acks defensive counter (DIF-M1-07)
    std::uint64_t telemetrySequence{0};               // Sequence counter for telemetry drops (DIF-M1-13)
    MusicClock musicClock{};

    // Lock-free exchange channels (§20.5–§20.7, ADR-0002, ADR-0003 D-M2-03)
    TripleBuffer<AudioTelemetryFrame> telemetryBuffer{};
    TripleBuffer<AudioControlFrame> controlBuffer{};
    SpscQueue<AudioCommand, kCommandCapacity> commandQueue{};
    SpscQueue<AudioCommandAck, kCommandCapacity> ackQueue{};
    SpscQueue<ScheduledAudioEvent, kScheduledEventCapacity> scheduledEventQueue{};
    std::atomic<std::uint64_t> droppedScheduledEvents{0};
    std::atomic<std::uint64_t> totalScheduledEventsProcessed{0};
    std::atomic<std::uint64_t> deferredScheduledEvents{0}; // Monotonic count of deferred events (DIF-M2-R4-02)

    // Staging buffer for future scheduled commands (prevents head-of-line blocking on immediate transport commands)
    static constexpr std::size_t kMaxPendingScheduledCommands = 32;
    std::array<AudioCommand, kMaxPendingScheduledCommands> pendingScheduledCommands_{};
    std::size_t pendingScheduledCount_{0};

    // VoiceAllocator (ADR-0003 D-M2-03, Inc-1)
    VoiceAllocator voiceAllocator{};

    // MasterLimiter terminal digital protection (ADR-0004 AUD-D-02, Inc-2)
    MasterLimiter masterLimiter_{};

    // Callback profiling histogram (ADR-0005 D-M2-10, INC4-R06)
    CallbackProfileHistogram profileHistogram{};

    // O3 applied-event log (ADR-0006 D-M2-12): null in the realtime path, set only in quiescence
    AppliedEventLog* appliedLog_{nullptr};

    void logConsumed(const ScheduledAudioEvent& e, std::uint64_t frame, EventDisposition disposition,
                     EventDropReason reason, int slot = -1) noexcept {
        if (appliedLog_ != nullptr) {
            appliedLog_->push(AppliedEventRecord{.id = EventIdentity::of(e), .consumedFrame = frame,
                                                 .disposition = disposition, .reason = reason,
                                                 .slot = static_cast<std::int16_t>(slot)});
        }
    }

    void renderWaveformSlice(float* pOut, std::uint32_t offset, std::uint32_t count, std::uint64_t logicalFrame) noexcept {
        if (pOut == nullptr || count == 0) return;
        float* dest = pOut + (static_cast<std::size_t>(offset) * channels);

        if (activeVolume > 1e-6f) {
            ma_waveform_read_pcm_frames(&waveform, dest, count, nullptr);
            // Mix polyphonic voices from VoiceAllocator on top of continuous diagnostic tone
            voiceAllocator.renderBlock(dest, count, logicalFrame, (transportState == TransportState::Paused), true);
        } else {
            // Pure polyphonic synthesis without background test tone (zero-out destination then render)
            voiceAllocator.renderBlock(dest, count, logicalFrame, (transportState == TransportState::Paused), false);
        }
    }

    void triggerNoteOff() noexcept {
        ma_waveform_set_amplitude(&waveform, 0.0f);
    }

    bool stagePendingCommand(const AudioCommand& cmd) noexcept {
        if (pendingScheduledCount_ >= kMaxPendingScheduledCommands) {
            return false;
        }
        std::size_t insertIdx = pendingScheduledCount_;
        while (insertIdx > 0 && pendingScheduledCommands_[insertIdx - 1].targetSampleFrame > cmd.targetSampleFrame) {
            pendingScheduledCommands_[insertIdx] = pendingScheduledCommands_[insertIdx - 1];
            --insertIdx;
        }
        pendingScheduledCommands_[insertIdx] = cmd;
        ++pendingScheduledCount_;
        return true;
    }

    AudioCommandStatus executeCommand(const AudioCommand& cmd,
                                      std::uint64_t blockStartFrame,
                                      std::uint64_t /*blockEndFrame*/,
                                      std::uint64_t& effectiveFrame) noexcept {
        AudioCommandStatus status = AudioCommandStatus::Applied;
        effectiveFrame = cmd.targetSampleFrame;

        switch (cmd.type) {
            case AudioCommandType::Start:
                if (transportState == TransportState::Running ||
                    isValidTransportTransition(transportState, TransportState::Running)) {
                    activeVolume = cmd.paramF32;
                    ma_waveform_set_amplitude(&waveform, activeVolume);
                    // A Start while already Running only updates the tone volume: resetting the role buses
                    // (delay lines) or the terminal limiter mid-stream would produce a discontinuity.
                    if (transportState != TransportState::Running) {
                        voiceAllocator.onStart();
                        masterLimiter_.reset();
                    }
                    transportState = TransportState::Running;
                } else {
                    status = AudioCommandStatus::Rejected;
                }
                break;
            case AudioCommandType::Pause:
                if (isValidTransportTransition(transportState, TransportState::Pausing)) {
                    transportState = TransportState::Pausing;
                    voiceAllocator.onPause();
                    triggerNoteOff();
                    transportState = TransportState::Paused;
                    ++transportEpoch;
                } else {
                    status = AudioCommandStatus::Rejected;
                }
                break;
            case AudioCommandType::Resume:
                if (isValidTransportTransition(transportState, TransportState::Resuming)) {
                    transportState = TransportState::Resuming;
                    voiceAllocator.onResume();
                    ma_waveform_set_amplitude(&waveform, activeVolume);
                    transportState = TransportState::Running;
                    ++transportEpoch;
                } else {
                    status = AudioCommandStatus::Rejected;
                }
                break;
            case AudioCommandType::Stop:
                if (isValidTransportTransition(transportState, TransportState::Stopped)) {
                    voiceAllocator.onStop();
                    // The terminal limiter is not reset here: the 2 ms stop tails still pass through it and a
                    // reset during gain reduction would step their level. Its gain releases on its own.
                    triggerNoteOff();
                    transportState = TransportState::Stopped;
                    ++transportEpoch;
                    minValidEpoch_ = transportEpoch;
                    // Reject any remaining staged future commands upon transport stop
                    for (std::size_t j = 0; j < pendingScheduledCount_; ++j) {
                        if (!ackQueue.tryPush(AudioCommandAck{
                            .commandId = pendingScheduledCommands_[j].commandId,
                            .status = AudioCommandStatus::Rejected,
                            .sampleFrame = blockStartFrame,
                            .transportEpoch = transportEpoch,
                        })) {
                            droppedAcks.fetch_add(1, std::memory_order_relaxed);
                        }
                    }
                    pendingScheduledCount_ = 0;

                    // Invalidate and drain bounded staged scheduled events from the concluded run (D-M2-04, §20.7)
                    ScheduledAudioEvent discardedEvt{};
                    for (std::uint32_t i = 0; i < AudioEngine::kMaxScheduledEventsPerBlock && scheduledEventQueue.tryPop(discardedEvt); ++i) {
                        droppedScheduledEvents.fetch_add(1, std::memory_order_relaxed);
                        totalScheduledEventsProcessed.fetch_add(1, std::memory_order_relaxed);
                        logConsumed(discardedEvt, effectiveFrame, EventDisposition::Dropped, EventDropReason::StopDrain);
                    }
                } else {
                    status = AudioCommandStatus::Rejected;
                }
                break;
            case AudioCommandType::SetTone:
                ma_waveform_set_frequency(&waveform, cmd.paramF32);
                break;
            case AudioCommandType::SetTempoMap: {
                const TempoMap newMap = cmd.extractTempoMap();
                if (MusicClock::isSupportedTempoMap(newMap, sampleRate)) {
                    effectiveFrame = cmd.targetSampleFrame;
                    if (musicClock.setTempoMap(newMap, effectiveFrame)) {
                        ++transportEpoch;
                        status = AudioCommandStatus::Applied;
                    } else {
                        status = AudioCommandStatus::Rejected;
                    }
                } else {
                    status = AudioCommandStatus::Rejected;
                }
                break;
            }
            default:
                status = AudioCommandStatus::Rejected;
                break;
        }
        return status;
    }

    // Realtime processing function: zero heap allocation, bounded execution (§20.2)
    void processBlock(float* pOutput, std::uint32_t frameCount) noexcept {
        const auto tStart = std::chrono::steady_clock::now();
        const std::uint64_t blockStartFrame = renderCursor.load(std::memory_order_relaxed);
        const std::uint64_t blockEndFrame = musicClock.deviceToInternalFrames(deviceFramesRendered + frameCount, sampleRate);

        // One role-telemetry window per callback: every slice rendered below accumulates into it
        voiceAllocator.beginTelemetryWindow();

        // 1. Consume continuous control updates
        if (controlBuffer.update()) {
            const auto& ctrl = controlBuffer.readSlot();
            activeVolume = ctrl.toneVolume;
            ma_waveform_set_frequency(&waveform, ctrl.toneFrequencyHz);
            if (transportState == TransportState::Running) {
                ma_waveform_set_amplitude(&waveform, activeVolume);
            }
        }

        // 2. Consume commands from commandQueue and stage them chronologically (DIF-M2-R3-04)
        for (std::uint32_t i = 0; i < AudioEngine::kMaxCommandsPerBlock; ++i) {
            AudioCommand cmd;
            if (!commandQueue.tryPop(cmd)) break;

            // Reject late commands whose explicit target frame has already passed (DIF-M2-R3-04)
            if (cmd.targetSampleFrame > 0 && cmd.targetSampleFrame < blockStartFrame) {
                if (!ackQueue.tryPush(AudioCommandAck{
                    .commandId = cmd.commandId,
                    .status = AudioCommandStatus::Rejected,
                    .sampleFrame = cmd.targetSampleFrame,
                    .transportEpoch = transportEpoch,
                })) {
                    droppedAcks.fetch_add(1, std::memory_order_relaxed);
                }
                continue;
            }

            // Quantize immediate SetTempoMap during playback to next musical boundary (DIF-M2-R3-04)
            if (cmd.type == AudioCommandType::SetTempoMap) {
                const auto newMap = cmd.extractTempoMap();
                if (!MusicClock::isSupportedTempoMap(newMap, sampleRate)) {
                    if (!ackQueue.tryPush(AudioCommandAck{
                        .commandId = cmd.commandId,
                        .status = AudioCommandStatus::Rejected,
                        .sampleFrame = cmd.targetSampleFrame > 0 ? cmd.targetSampleFrame : blockStartFrame,
                        .transportEpoch = transportEpoch,
                    })) {
                        droppedAcks.fetch_add(1, std::memory_order_relaxed);
                    }
                    continue;
                }

                if (cmd.targetSampleFrame == 0) {
                    if (blockStartFrame == 0 && renderCursor.load(std::memory_order_relaxed) == 0) {
                        cmd.targetSampleFrame = 0;
                    } else {
                        const auto& curMap = musicClock.tempoMap();
                        const bool meterChanged = (newMap.beatsPerBar != curMap.beatsPerBar ||
                                                   newMap.timeSignatureDen != curMap.timeSignatureDen ||
                                                   newMap.timeSignatureNum != curMap.timeSignatureNum);
                        cmd.targetSampleFrame = meterChanged
                            ? musicClock.nextBarBoundary(blockStartFrame)
                            : musicClock.nextBeatBoundary(blockStartFrame);
                    }
                }
            } else if (cmd.targetSampleFrame == 0) {
                cmd.targetSampleFrame = blockStartFrame;
            }

            if (!stagePendingCommand(cmd)) {
                if (!ackQueue.tryPush(AudioCommandAck{
                    .commandId = cmd.commandId,
                    .status = AudioCommandStatus::Rejected,
                    .sampleFrame = cmd.targetSampleFrame,
                    .transportEpoch = transportEpoch,
                })) {
                    droppedAcks.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }

        // 3. Handle paused / stopped state
        if (transportState == TransportState::Paused || transportState == TransportState::Stopped) {
            // Check if a Resume or Start command was staged for blockStartFrame
            while (pendingScheduledCount_ > 0 && pendingScheduledCommands_[0].targetSampleFrame <= blockStartFrame) {
                AudioCommand cmd = pendingScheduledCommands_[0];
                for (std::size_t j = 0; j + 1 < pendingScheduledCount_; ++j) {
                    pendingScheduledCommands_[j] = pendingScheduledCommands_[j + 1];
                }
                --pendingScheduledCount_;

                std::uint64_t effFrame = cmd.targetSampleFrame;
                const AudioCommandStatus status = executeCommand(cmd, blockStartFrame, blockEndFrame, effFrame);
                if (!ackQueue.tryPush(AudioCommandAck{
                    .commandId = cmd.commandId,
                    .status = status,
                    .sampleFrame = effFrame,
                    .transportEpoch = transportEpoch,
                })) {
                    droppedAcks.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }

        if (transportState == TransportState::Paused || transportState == TransportState::Stopped) {
            if (transportState == TransportState::Stopped) {
                // Bounded drain of any residual or newly arrived events while Stopped (ADR-0003 D-M2-04)
                ScheduledAudioEvent discardedEvt{};
                for (std::uint32_t i = 0; i < AudioEngine::kMaxScheduledEventsPerBlock && scheduledEventQueue.tryPop(discardedEvt); ++i) {
                    droppedScheduledEvents.fetch_add(1, std::memory_order_relaxed);
                    totalScheduledEventsProcessed.fetch_add(1, std::memory_order_relaxed);
                    logConsumed(discardedEvt, blockStartFrame, EventDisposition::Dropped, EventDropReason::StopDrain);
                }
            }
            if (pOutput != nullptr && frameCount > 0) {
                for (std::size_t i = 0; i < static_cast<std::size_t>(frameCount) * channels; ++i) {
                    pOutput[i] = 0.0f;
                }
                // Render physical de-click tail if active during pause / stop (ADR-0003 D-M2-03)
                voiceAllocator.renderBlock(pOutput, frameCount, blockStartFrame, true, true);
            }
            // Timeline and scheduled event consumption are frozen during pause / stopped
        } else {
            // Render block with sample-accurate interleaving of scheduled events and commands
            // (Spec §7.5, ADR-0003 D-M2-03, DIF-M2-R3-02, DIF-M2-R3-05, DIF-M2-R4-01, DIF-M2-R4-02)
            std::uint32_t currentDevOffset = 0;
            std::uint32_t eventsExaminedInBlock = 0;
            const std::uint32_t maxInBlockDevOffset = (frameCount > 0) ? (frameCount - 1) : 0;

            auto logicalFrameEndAtDevOffset = [&](std::uint32_t devOffset, std::uint64_t baseLogicalFrame) noexcept -> std::uint64_t {
                if (sampleRate == musicClock.internalSampleRate()) {
                    return baseLogicalFrame;
                }
                const std::uint64_t nextDevLogical =
                    musicClock.deviceToInternalFrames(deviceFramesRendered + devOffset + 1, sampleRate);
                return (nextDevLogical > baseLogicalFrame + 1) ? (nextDevLogical - 1) : baseLogicalFrame;
            };

            while (currentDevOffset < frameCount) {
                const std::uint64_t currentLogicalFrame = (sampleRate == musicClock.internalSampleRate())
                    ? (blockStartFrame + currentDevOffset)
                    : musicClock.deviceToInternalFrames(deviceFramesRendered + currentDevOffset, sampleRate);
                const std::uint64_t currentLogicalFrameEnd =
                    logicalFrameEndAtDevOffset(currentDevOffset, currentLogicalFrame);

                // Check next matured command in this block
                bool hasCmd = (pendingScheduledCount_ > 0 && pendingScheduledCommands_[0].targetSampleFrame < blockEndFrame);
                std::uint32_t targetCmdDevOffset = frameCount;
                if (hasCmd) {
                    const std::uint64_t cmdFrame = pendingScheduledCommands_[0].targetSampleFrame;
                    if (cmdFrame <= currentLogicalFrameEnd) {
                        targetCmdDevOffset = currentDevOffset;
                    } else {
                        const std::uint64_t devF = musicClock.internalToDeviceFrames(cmdFrame, sampleRate);
                        if (devF > deviceFramesRendered) {
                            const std::uint64_t off = devF - deviceFramesRendered;
                            targetCmdDevOffset = static_cast<std::uint32_t>(
                                std::min<std::uint64_t>(off, maxInBlockDevOffset));
                        } else {
                            targetCmdDevOffset = currentDevOffset;
                        }
                    }
                    if (targetCmdDevOffset < currentDevOffset) targetCmdDevOffset = currentDevOffset;
                }

                // Check next scheduled event with bounded budget & 3-way epoch policy
                // (DIF-M2-R3-05, DIF-M2-R4-01, DIF-M2-R4-02)
                bool hasEvt = false;
                std::uint32_t targetEvtDevOffset = frameCount;
                ScheduledAudioEvent schedEvt{};

                while (scheduledEventQueue.peek(schedEvt)) {
                    if (eventsExaminedInBlock >= AudioEngine::kMaxScheduledEventsPerBlock) {
                        // Hard-realtime budget exhausted for this block! (DIF-M2-R4-02)
                        if (schedEvt.sampleFrame < blockEndFrame) {
                            deferredScheduledEvents.fetch_add(1, std::memory_order_relaxed);
                        }
                        hasEvt = false;
                        break;
                    }

                    // 1. Drop stale events whose target frame has already passed, or belonging to a concluded run (D-M2-04)
                    if (schedEvt.sampleFrame < blockStartFrame || schedEvt.transportEpoch < minValidEpoch_) {
                        (void)scheduledEventQueue.tryPop(schedEvt);
                        droppedScheduledEvents.fetch_add(1, std::memory_order_relaxed);
                        totalScheduledEventsProcessed.fetch_add(1, std::memory_order_relaxed);
                        ++eventsExaminedInBlock;
                        logConsumed(schedEvt, currentLogicalFrame, EventDisposition::Dropped, EventDropReason::StaleFrameOrEpoch);
                        continue;
                    }

                    // 2. Future epoch event with target sampleFrame in past (unmatchable) (DIF-M2-R3-05)
                    if (schedEvt.transportEpoch > transportEpoch &&
                        schedEvt.sampleFrame <= currentLogicalFrameEnd &&
                        (!hasCmd || pendingScheduledCommands_[0].targetSampleFrame > schedEvt.sampleFrame)) {
                        (void)scheduledEventQueue.tryPop(schedEvt);
                        droppedScheduledEvents.fetch_add(1, std::memory_order_relaxed);
                        totalScheduledEventsProcessed.fetch_add(1, std::memory_order_relaxed);
                        ++eventsExaminedInBlock;
                        logConsumed(schedEvt, currentLogicalFrame, EventDisposition::Dropped, EventDropReason::FutureEpochUnmatchable);
                        continue;
                    }

                    // 3. Committed event (current epoch or preserved cross-epoch per D-M2-04):
                    if (schedEvt.sampleFrame < blockEndFrame) {
                        hasEvt = true;
                        if (schedEvt.sampleFrame <= currentLogicalFrameEnd) {
                            targetEvtDevOffset = currentDevOffset;
                        } else {
                            const std::uint64_t devF = musicClock.internalToDeviceFrames(schedEvt.sampleFrame, sampleRate);
                            if (devF > deviceFramesRendered) {
                                const std::uint64_t off = devF - deviceFramesRendered;
                                targetEvtDevOffset = static_cast<std::uint32_t>(
                                    std::min<std::uint64_t>(off, maxInBlockDevOffset));
                            } else {
                                targetEvtDevOffset = currentDevOffset;
                            }
                        }
                        if (targetEvtDevOffset < currentDevOffset) targetEvtDevOffset = currentDevOffset;
                    } else {
                        hasEvt = false;
                    }
                    break;
                }

                if (hasCmd && (!hasEvt || targetCmdDevOffset <= targetEvtDevOffset)) {
                    // Render slice before command
                    if (targetCmdDevOffset > currentDevOffset) {
                        const std::uint32_t sliceFrames = targetCmdDevOffset - currentDevOffset;
                        renderWaveformSlice(pOutput, currentDevOffset, sliceFrames, currentLogicalFrame);
                        currentDevOffset = targetCmdDevOffset;
                    }

                    const std::uint64_t nowLogicalFrame = (sampleRate == musicClock.internalSampleRate())
                        ? (blockStartFrame + currentDevOffset)
                        : musicClock.deviceToInternalFrames(deviceFramesRendered + currentDevOffset, sampleRate);
                    const std::uint64_t nowLogicalFrameEnd =
                        logicalFrameEndAtDevOffset(currentDevOffset, nowLogicalFrame);

                    // Execute ALL commands that mature at or before current offset (handles Pause + Resume in same tick!)
                    while (pendingScheduledCount_ > 0 && pendingScheduledCommands_[0].targetSampleFrame <= nowLogicalFrameEnd) {
                        AudioCommand cmd = pendingScheduledCommands_[0];
                        for (std::size_t j = 0; j + 1 < pendingScheduledCount_; ++j) {
                            pendingScheduledCommands_[j] = pendingScheduledCommands_[j + 1];
                        }
                        --pendingScheduledCount_;

                        std::uint64_t effFrame = cmd.targetSampleFrame;
                        const AudioCommandStatus status = executeCommand(cmd, blockStartFrame, blockEndFrame, effFrame);

                        if (!ackQueue.tryPush(AudioCommandAck{
                            .commandId = cmd.commandId,
                            .status = status,
                            .sampleFrame = effFrame,
                            .transportEpoch = transportEpoch,
                        })) {
                            droppedAcks.fetch_add(1, std::memory_order_relaxed);
                        }
                    }

                    // If paused or stopped, render physical de-click tail and break (ADR-0003 D-M2-03)
                    if (transportState != TransportState::Running) {
                        triggerNoteOff();
                        if (pOutput != nullptr && currentDevOffset < frameCount) {
                            const std::uint32_t rem = frameCount - currentDevOffset;
                            float* dest = pOutput + (static_cast<std::size_t>(currentDevOffset) * channels);
                            for (std::size_t s = 0; s < static_cast<std::size_t>(rem) * channels; ++s) {
                                dest[s] = 0.0f;
                            }
                            voiceAllocator.renderBlock(dest, rem, nowLogicalFrame, true, true);
                        }
                        break;
                    }
                } else if (hasEvt) {
                    // Render slice before event
                    if (targetEvtDevOffset > currentDevOffset) {
                        const std::uint32_t sliceFrames = targetEvtDevOffset - currentDevOffset;
                        renderWaveformSlice(pOutput, currentDevOffset, sliceFrames, currentLogicalFrame);
                        currentDevOffset = targetEvtDevOffset;
                    }

                    const std::uint64_t nowLogicalFrame = (sampleRate == musicClock.internalSampleRate())
                        ? (blockStartFrame + currentDevOffset)
                        : musicClock.deviceToInternalFrames(deviceFramesRendered + currentDevOffset, sampleRate);
                    const std::uint64_t nowLogicalFrameEnd =
                        logicalFrameEndAtDevOffset(currentDevOffset, nowLogicalFrame);

                    if (scheduledEventQueue.peek(schedEvt)) {
                        if (eventsExaminedInBlock >= AudioEngine::kMaxScheduledEventsPerBlock) {
                            deferredScheduledEvents.fetch_add(1, std::memory_order_relaxed);
                        } else {
                            (void)scheduledEventQueue.tryPop(schedEvt);
                            totalScheduledEventsProcessed.fetch_add(1, std::memory_order_relaxed);
                            ++eventsExaminedInBlock;

                            if (schedEvt.sampleFrame < blockStartFrame || schedEvt.transportEpoch < minValidEpoch_) {
                                droppedScheduledEvents.fetch_add(1, std::memory_order_relaxed);
                                logConsumed(schedEvt, nowLogicalFrame, EventDisposition::Dropped, EventDropReason::StaleFrameOrEpoch);
                            } else if (schedEvt.transportEpoch > transportEpoch &&
                                       schedEvt.sampleFrame <= nowLogicalFrameEnd &&
                                       (!hasCmd || pendingScheduledCommands_[0].targetSampleFrame > schedEvt.sampleFrame)) {
                                droppedScheduledEvents.fetch_add(1, std::memory_order_relaxed);
                                logConsumed(schedEvt, nowLogicalFrame, EventDisposition::Dropped, EventDropReason::FutureEpochUnmatchable);
                            } else {
                                switch (schedEvt.type) {
                                    case AudioEventType::NoteOn: {
                                        const int slot = voiceAllocator.onNoteOn(schedEvt);
                                        logConsumed(schedEvt, nowLogicalFrame,
                                                    slot >= 0 ? EventDisposition::Applied : EventDisposition::Ignored,
                                                    EventDropReason::None, slot);
                                        break;
                                    }
                                    case AudioEventType::NoteOff: {
                                        const int slot = voiceAllocator.onNoteOff(schedEvt);
                                        logConsumed(schedEvt, nowLogicalFrame,
                                                    slot >= 0 ? EventDisposition::Applied : EventDisposition::Ignored,
                                                    EventDropReason::None, slot);
                                        break;
                                    }
                                    case AudioEventType::ParameterChange:
                                        logConsumed(schedEvt, nowLogicalFrame, EventDisposition::Applied, EventDropReason::None);
                                        if (schedEvt.valueA > 0.0f) {
                                            ma_waveform_set_frequency(&waveform, schedEvt.valueA);
                                        }
                                        if (schedEvt.valueB >= 0.0f && activeVolume > 1e-6f) {
                                            ma_waveform_set_amplitude(&waveform, schedEvt.valueB * activeVolume);
                                        }
                                        break;
                                }
                            }
                        }
                    }
                } else {
                    // Render remaining frames to block boundary
                    const std::uint32_t rem = frameCount - currentDevOffset;
                    if (pOutput != nullptr && rem > 0) {
                        renderWaveformSlice(pOutput, currentDevOffset, rem, currentLogicalFrame);
                    }
                    currentDevOffset = frameCount;
                }
            }

            if (transportState == TransportState::Running) {
                deviceFramesRendered += frameCount;
            } else {
                deviceFramesRendered += currentDevOffset;
            }
            renderCursor.store(musicClock.deviceToInternalFrames(deviceFramesRendered, sampleRate), std::memory_order_release);
        }

        voiceAllocator.endTelemetryWindow();

        // 3a. Master Limiter: the single common terminal digital protection stage (ADR-0004 AUD-D-02,
        // ADR-0003 D-M2-06). Zero-latency (L=0) limiter applied to the final pOutput sum of all voices and the
        // diagnostic tone, downstream of the transport de-click ramp and before the AudioProbe tap. Its hard
        // clamp bounds every sample to <= -1.0 dBFS; being multiplicative with L = 0 it keeps 0.0f -> 0.0f, so
        // the n_pause + N_tail silence boundary is preserved.
        if (pOutput != nullptr && frameCount > 0) {
            masterLimiter_.processBlock(pOutput, frameCount);
        }

        // 3b. AudioProbe tap: lock-free, zero-alloc PCM capture with quiescence tracking (ADR-0003 D-AO-02, Spec §31.5, DIF-M2-01, DIF-M2-09)
        if (pOutput != nullptr && frameCount > 0) {
            probeActiveWriters_.fetch_add(1, std::memory_order_seq_cst);
            AudioProbe* activeProbe = audioProbe.load(std::memory_order_seq_cst);
            if (activeProbe != nullptr) {
                activeProbe->writeFrames(pOutput, frameCount);
            }
            probeActiveWriters_.fetch_sub(1, std::memory_order_release);
        }

        const std::uint64_t currentInternalCursor = renderCursor.load(std::memory_order_relaxed);
        const std::uint64_t presentationDeviceFrames = (transportState == TransportState::Running && deviceFramesRendered >= frameCount)
            ? deviceFramesRendered - frameCount : deviceFramesRendered;
        const std::uint64_t presentationCursor = musicClock.deviceToInternalFrames(presentationDeviceFrames, sampleRate);

        // 4. Publish latest telemetry (§22.1)
        auto& telem = telemetryBuffer.writeSlot();
        telem.sequenceNumber = ++telemetrySequence;
        telem.transportEpoch = transportEpoch;
        telem.transportState = transportState;
        telem.renderCursor = currentInternalCursor;
        telem.presentationCursor = presentationCursor;
        telem.presentationQuality = PresentationQuality::Estimated;
        telem.framesRenderedTotal = currentInternalCursor;

        const auto pos = musicClock.positionAtFrame(presentationCursor, transportEpoch);
        telem.bpm = musicClock.tempoMap().bpm.toF32();
        telem.beatPhase = pos.beatPhase;
        telem.beatConfidence = 1.0f;

        const auto& allocTelem = voiceAllocator.latestTelemetry();
        if (transportState == TransportState::Running) {
            telem.globalEnergy = allocTelem.globalEnergy;
            telem.pulse = allocTelem.pulse;
            telem.body = allocTelem.body;
            telem.texture = allocTelem.texture;
            telem.vector = allocTelem.vector;
        } else {
            telem.globalEnergy = 0.0f;
            telem.pulse.energy = 0.0f;
            telem.body.energy = 0.0f;
            telem.texture.energy = 0.0f;
            telem.vector.energy = 0.0f;
        }
        telem.scheduledEventsDeferred = static_cast<std::uint32_t>(deferredScheduledEvents.load(std::memory_order_relaxed));
        telem.scheduledEventsDroppedTotal = static_cast<std::uint32_t>(droppedScheduledEvents.load(std::memory_order_relaxed));
        telem.activeVoiceCount = voiceAllocator.activeVoiceCount();
        telem.voiceDropCount = voiceAllocator.voiceDropCount();
        telem.orphanNoteRecoveredCount = voiceAllocator.orphanNoteRecoveredCount();
        // Voice/bus sanitisations plus the terminal limiter's non-finite input guard
        telem.dspAnomalyCount = voiceAllocator.dspAnomalyCount() + masterLimiter_.anomalyCount();
        telem.callbackDurationLastUs = static_cast<std::uint32_t>(profileHistogram.lastDurationNs / 1000ULL);
        telem.callbackDurationMaxUs = static_cast<std::uint32_t>(profileHistogram.maxDurationNs / 1000ULL);
        telem.callbackOverruns2Ms = static_cast<std::uint32_t>(profileHistogram.blocksExceeding2Ms);
        telemetryBuffer.publish();

        const auto tEnd = std::chrono::steady_clock::now();
        const auto durNs = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(tEnd - tStart).count());
        profileHistogram.record(durNs, frameCount, sampleRate);
        profileHistogram.recordInterval(static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(tStart.time_since_epoch()).count()), frameCount);
    }

    static void dataCallback(ma_device* pDevice, void* pOutput, const void*, ma_uint32 frameCount) {
        auto* impl = static_cast<Impl*>(pDevice->pUserData);
        impl->processBlock(static_cast<float*>(pOutput), frameCount);
    }
};

AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::init(const AudioEngineConfig& config) {
    if (pImpl_) return true;
    // The realtime chain (voice mix, role buses, limiter, probe tap) is interleaved stereo only
    if (config.channels != 2) return false;

    auto impl = std::make_unique<Impl>();
    impl->sampleRate = config.sampleRate;
    impl->channels = config.channels;
    impl->deviceInitialized = true;

    ma_device_config devCfg = ma_device_config_init(ma_device_type_playback);
    devCfg.playback.format = ma_format_f32;
    devCfg.playback.channels = config.channels;
    devCfg.sampleRate = config.sampleRate;
    devCfg.dataCallback = Impl::dataCallback;
    devCfg.pUserData = impl.get();
    devCfg.wasapi.usage = (config.deviceUsage == AudioDeviceUsage::ProAudio) ? ma_wasapi_usage_pro_audio
                        : (config.deviceUsage == AudioDeviceUsage::Games)    ? ma_wasapi_usage_games
                                                                             : ma_wasapi_usage_default;
    devCfg.wasapi.noAutoStreamRouting = config.diagnosticNoAutoStreamRouting ? MA_TRUE : MA_FALSE;

    if (ma_device_init(nullptr, &devCfg, &impl->device) != MA_SUCCESS) {
        return false;
    }

    ma_waveform_config waveCfg = ma_waveform_config_init(
        impl->device.playback.format,
        impl->device.playback.channels,
        impl->device.sampleRate,
        ma_waveform_type_sine,
        0.0f,
        config.defaultToneFreqHz
    );
    if (ma_waveform_init(&waveCfg, &impl->waveform) != MA_SUCCESS) {
        ma_device_uninit(&impl->device);
        return false;
    }
    impl->sampleRate = impl->device.sampleRate;
    impl->voiceAllocator.init(impl->sampleRate);
    impl->masterLimiter_.init(impl->sampleRate);

    // Seed initial master control values (DIF-M1-17)
    impl->masterControl_.toneFrequencyHz = config.defaultToneFreqHz;
    impl->masterControl_.toneVolume = 0.0f;

    auto& ctrl = impl->controlBuffer.writeSlot();
    ctrl = impl->masterControl_;
    impl->controlBuffer.publish();

    pImpl_ = impl.release();
    return true;
}

bool AudioEngine::initOffline(const AudioEngineConfig& config) {
    if (pImpl_) return true;
    // The realtime chain (voice mix, role buses, limiter, probe tap) is interleaved stereo only
    if (config.channels != 2) return false;

    auto impl = std::make_unique<Impl>();
    impl->sampleRate = config.sampleRate;
    impl->channels = config.channels;
    impl->deviceInitialized = false;

    ma_waveform_config waveCfg = ma_waveform_config_init(
        ma_format_f32,
        config.channels,
        config.sampleRate,
        ma_waveform_type_sine,
        0.0f,
        config.defaultToneFreqHz
    );
    if (ma_waveform_init(&waveCfg, &impl->waveform) != MA_SUCCESS) {
        return false;
    }
    impl->voiceAllocator.init(config.sampleRate);
    impl->masterLimiter_.init(config.sampleRate);

    impl->masterControl_.toneFrequencyHz = config.defaultToneFreqHz;
    impl->masterControl_.toneVolume = 0.0f;

    auto& ctrl = impl->controlBuffer.writeSlot();
    ctrl = impl->masterControl_;
    impl->controlBuffer.publish();

    impl->transportState = TransportState::Running;

    pImpl_ = impl.release();
    return true;
}

void AudioEngine::shutdown() {
    if (!pImpl_) return;
    if (pImpl_->deviceInitialized) {
        if (pImpl_->deviceStarted.load(std::memory_order_acquire)) {
            ma_device_stop(&pImpl_->device);
            pImpl_->deviceStarted.store(false, std::memory_order_release);
        }
#ifdef MA_SUPPORT_WASAPI
        if (pImpl_->deviceClock != nullptr) {
            static_cast<IAudioClock*>(pImpl_->deviceClock)->Release();
            pImpl_->deviceClock = nullptr;
        }
#endif
        ma_device_uninit(&pImpl_->device);
    }
    delete pImpl_;
    pImpl_ = nullptr;
}

bool AudioEngine::startTone(float freqHz, float amplitude) {
    if (!pImpl_) return false;
    pImpl_->masterControl_.toneFrequencyHz = freqHz;
    pImpl_->masterControl_.toneVolume = amplitude;
    publishControl();

    if (pImpl_->deviceInitialized) {
        if (!pImpl_->deviceStarted.load(std::memory_order_acquire)) {
            if (ma_device_start(&pImpl_->device) != MA_SUCCESS) {
                return false;
            }
            pImpl_->deviceStarted.store(true, std::memory_order_release);
        }
    } else {
        pImpl_->transportState = TransportState::Running;
    }
    return true;
}

void AudioEngine::setToneFrequency(float freqHz) noexcept {
    if (!pImpl_) return;
    pImpl_->masterControl_.toneFrequencyHz = freqHz;
    publishControl();
}

void AudioEngine::stopTone() {
    if (!pImpl_) return;
    if (pImpl_->deviceInitialized) {
        if (pImpl_->deviceStarted.load(std::memory_order_acquire)) {
            ma_device_stop(&pImpl_->device);
            pImpl_->deviceStarted.store(false, std::memory_order_release);
        }
    } else {
        pImpl_->transportState = TransportState::Stopped;
    }
}

bool AudioEngine::isRunning() const noexcept {
    if (!pImpl_) return false;
    if (pImpl_->deviceInitialized) {
        return pImpl_->deviceStarted.load(std::memory_order_acquire);
    }
    return pImpl_->transportState == TransportState::Running;
}

TransportState AudioEngine::transportState() const noexcept {
    return pImpl_ ? pImpl_->telemetryBuffer.readSlot().transportState : TransportState::Paused;
}

std::uint64_t AudioEngine::framesRendered() const noexcept {
    return pImpl_ ? pImpl_->renderCursor.load(std::memory_order_acquire) : 0;
}

std::uint32_t AudioEngine::sampleRate() const noexcept {
    return pImpl_ ? pImpl_->sampleRate : 0;
}

bool AudioEngine::updateTelemetry() noexcept {
    return pImpl_ ? pImpl_->telemetryBuffer.update() : false;
}

const AudioTelemetryFrame& AudioEngine::telemetry() const noexcept {
    static const AudioTelemetryFrame empty{};
    return pImpl_ ? pImpl_->telemetryBuffer.readSlot() : empty;
}

AudioControlFrame& AudioEngine::controlWriter() noexcept {
    static AudioControlFrame dummy{};
    return pImpl_ ? pImpl_->masterControl_ : dummy;
}

void AudioEngine::publishControl() noexcept {
    if (pImpl_) {
        auto& slot = pImpl_->controlBuffer.writeSlot();
        slot = pImpl_->masterControl_;
        pImpl_->controlBuffer.publish();
    }
}

bool AudioEngine::sendCommand(const AudioCommand& cmd) noexcept {
    if (!pImpl_) return false;
    // Guaranteed ack delivery backpressure (Spec §20.7, DIF-M1-18)
    if (pImpl_->inFlightCommands_ >= Impl::kCommandCapacity) {
        return false;
    }
    if (pImpl_->commandQueue.tryPush(cmd)) {
        ++pImpl_->inFlightCommands_;
        return true;
    }
    return false;
}

bool AudioEngine::pollAck(AudioCommandAck& ack) noexcept {
    if (!pImpl_) return false;
    if (pImpl_->ackQueue.tryPop(ack)) {
        if (pImpl_->inFlightCommands_ > 0) {
            --pImpl_->inFlightCommands_;
        }
        return true;
    }
    return false;
}

std::uint64_t AudioEngine::droppedAcks() const noexcept {
    return pImpl_ ? pImpl_->droppedAcks.load(std::memory_order_relaxed) : 0;
}

bool AudioEngine::scheduleAudioEvent(const ScheduledAudioEvent& event) noexcept {
    if (!pImpl_) return false;
    if (pImpl_->scheduledEventQueue.tryPush(event)) {
        return true;
    }
    pImpl_->droppedScheduledEvents.fetch_add(1, std::memory_order_relaxed);
    return false;
}

std::uint64_t AudioEngine::droppedScheduledEvents() const noexcept {
    return pImpl_ ? pImpl_->droppedScheduledEvents.load(std::memory_order_relaxed) : 0;
}

std::uint64_t AudioEngine::totalScheduledEventsProcessed() const noexcept {
    return pImpl_ ? pImpl_->totalScheduledEventsProcessed.load(std::memory_order_relaxed) : 0;
}

std::uint64_t AudioEngine::deferredScheduledEvents() const noexcept {
    return pImpl_ ? pImpl_->deferredScheduledEvents.load(std::memory_order_relaxed) : 0;
}

bool AudioEngine::setAppliedEventLog(AppliedEventLog* log) noexcept {
    if (!pImpl_) return false;
    // Quiescence contract: the callback reads the pointer without synchronization, so it may change only
    // while no callback can run (offline engine, or device not started).
    if (pImpl_->deviceStarted.load(std::memory_order_acquire)) return false;
    pImpl_->appliedLog_ = log;
    return true;
}

bool AudioEngine::setRoleStemSink(RoleStemSink* sink) noexcept {
    if (!pImpl_) return false;
    if (pImpl_->deviceStarted.load(std::memory_order_acquire)) return false; // quiescence contract
    pImpl_->voiceAllocator.roleBusProcessor().setStemSink(sink);
    return true;
}

bool AudioEngine::setFadeEventLog(FadeEventLog* log) noexcept {
    if (!pImpl_) return false;
    if (pImpl_->deviceStarted.load(std::memory_order_acquire)) return false; // quiescence contract
    pImpl_->voiceAllocator.setFadeEventLog(log);
    return true;
}

bool AudioEngine::setNoteReleaseFrames(std::uint32_t frames) noexcept {
    if (!pImpl_) return false;
    if (!noteReleaseOverrideAllowed(!pImpl_->deviceInitialized, pImpl_->deviceStarted.load(std::memory_order_acquire))) {
        return false; // offline engines only (DIF-5e.3-01)
    }
    pImpl_->voiceAllocator.setNoteReleaseFrames(frames);
    return true;
}

bool AudioEngine::setPulsoBusGainScale(float scale) noexcept {
    if (!pImpl_) return false;
    if (!noteReleaseOverrideAllowed(!pImpl_->deviceInitialized, pImpl_->deviceStarted.load(std::memory_order_acquire))) {
        return false; // offline engines only, like the release override
    }
    if (!std::isfinite(scale) || !(scale > 0.0f) || scale > kMaxPulsoBusGainScale) return false;
    pImpl_->voiceAllocator.roleBusProcessor().setPulsoGainScale(scale);
    return true;
}

bool AudioEngine::setTramaBusGainScale(float scale) noexcept {
    if (!pImpl_) return false;
    if (!noteReleaseOverrideAllowed(!pImpl_->deviceInitialized, pImpl_->deviceStarted.load(std::memory_order_acquire))) {
        return false; // offline engines only
    }
    if (!std::isfinite(scale) || !(scale > 0.0f) || scale > kMaxPulsoBusGainScale) return false;
    pImpl_->voiceAllocator.roleBusProcessor().setTramaGainScale(scale);
    return true;
}

bool AudioEngine::setPulsoDecayScale(float scale) noexcept {
    if (!pImpl_) return false;
    if (!noteReleaseOverrideAllowed(!pImpl_->deviceInitialized, pImpl_->deviceStarted.load(std::memory_order_acquire))) {
        return false; // offline engines only
    }
    if (!std::isfinite(scale) || scale < 0.25f || scale > 4.0f) return false;
    pImpl_->voiceAllocator.setPulsoDecayScale(scale);
    return true;
}

bool AudioEngine::setPulsoFixedMidi(std::int32_t midi) noexcept {
    if (!pImpl_) return false;
    if (!noteReleaseOverrideAllowed(!pImpl_->deviceInitialized, pImpl_->deviceStarted.load(std::memory_order_acquire))) {
        return false; // offline engines only
    }
    if (midi < 24 || midi > 48) return false;
    pImpl_->voiceAllocator.setPulsoFixedPitchHz(440.0f * std::pow(2.0f, (static_cast<float>(midi) - 69.0f) / 12.0f));
    return true;
}

bool AudioEngine::setPulsoClickScale(float scale) noexcept {
    if (!pImpl_) return false;
    if (!noteReleaseOverrideAllowed(!pImpl_->deviceInitialized, pImpl_->deviceStarted.load(std::memory_order_acquire))) {
        return false; // offline engines only
    }
    if (!std::isfinite(scale) || scale < 0.25f || scale > 4.0f) return false;
    pImpl_->voiceAllocator.setPulsoClickScale(scale);
    return true;
}

bool AudioEngine::setTimbrePalette(TimbrePalette palette) noexcept {
    if (!pImpl_) return false;
    if (!noteReleaseOverrideAllowed(!pImpl_->deviceInitialized, pImpl_->deviceStarted.load(std::memory_order_acquire))) {
        return false; // offline engines only: the game keeps the production palette
    }
    if (palette != TimbrePalette::Production && palette != TimbrePalette::Chiptune8Bit) return false;
    pImpl_->voiceAllocator.setTimbrePalette(palette);
    return true;
}

bool AudioEngine::scheduledEventQueueEmpty() const noexcept {
    if (!pImpl_) return true;
    ScheduledAudioEvent e{};
    return !pImpl_->scheduledEventQueue.peek(e);
}

bool AudioEngine::attachAudioProbe(AudioProbe* probe) noexcept {
    if (!pImpl_) return false;
    // The tap copies frameCount * channels samples: a probe with a different channel layout is refused
    if (probe != nullptr && probe->channels() != pImpl_->channels) return false;
    pImpl_->audioProbe.store(probe, std::memory_order_seq_cst);
    return true;
}

void AudioEngine::detachAudioProbe() noexcept {
    if (pImpl_) {
        pImpl_->audioProbe.store(nullptr, std::memory_order_seq_cst);
        // Quiescence guarantee: wait until any in-flight processBlock writer has finished using the probe (DIF-M2-01, DIF-M2-09)
        while (pImpl_->probeActiveWriters_.load(std::memory_order_seq_cst) > 0) {
            #if defined(_MSC_VER) || defined(__x86_64__) || defined(_M_X64)
            _mm_pause();
            #endif
        }
    }
}

AudioProbe* AudioEngine::audioProbe() const noexcept {
    return pImpl_ ? pImpl_->audioProbe.load(std::memory_order_acquire) : nullptr;
}

void AudioEngine::processBlock(float* pOutput, std::uint32_t frameCount) noexcept {
    if (pImpl_) {
        pImpl_->processBlock(pOutput, frameCount);
    }
}

const VoiceAllocator& AudioEngine::voiceAllocator() const noexcept {
    static const VoiceAllocator empty{};
    return pImpl_ ? pImpl_->voiceAllocator : empty;
}

VoiceAllocator& AudioEngine::voiceAllocator() noexcept {
    static VoiceAllocator fallback{};
    return pImpl_ ? pImpl_->voiceAllocator : fallback;
}

const MasterLimiter& AudioEngine::masterLimiter() const noexcept {
    static const MasterLimiter empty{};
    return pImpl_ ? pImpl_->masterLimiter_ : empty;
}

bool AudioEngine::copyCallbackProfileHistogram(CallbackProfileHistogram& out) const noexcept {
    if (!pImpl_ || pImpl_->deviceStarted.load(std::memory_order_acquire)) return false;
    out = pImpl_->profileHistogram;
    return true;
}

bool AudioEngine::resetCallbackProfileHistogram() noexcept {
    if (!pImpl_ || pImpl_->deviceStarted.load(std::memory_order_acquire)) return false;
    pImpl_->profileHistogram.reset();
    return true;
}

bool AudioEngine::deviceReport(AudioDeviceReport& out) const noexcept {
    if (!pImpl_ || !pImpl_->deviceInitialized) return false;
    const ma_device& device = pImpl_->device;
    out.backendName = ma_get_backend_name(device.pContext->backend);
    out.internalSampleRate = device.playback.internalSampleRate;
    out.internalChannels = device.playback.internalChannels;
    out.internalPeriodFrames = device.playback.internalPeriodSizeInFrames;
    out.internalPeriods = device.playback.internalPeriods;
    out.exclusive = device.playback.shareMode == ma_share_mode_exclusive;
    out.endpointName.fill('\0');
    for (std::size_t i = 0; i + 1 < out.endpointName.size() && i < sizeof(device.playback.name) && device.playback.name[i] != '\0'; ++i) {
        out.endpointName[i] = device.playback.name[i];
    }
#ifdef MA_SUPPORT_WASAPI
    out.mmcssActive = device.pContext->backend == ma_backend_wasapi && device.wasapi.hAvrtHandle != nullptr;
#endif
    return true;
}

bool AudioEngine::sampleDeviceClock(DeviceClockSample& out) noexcept {
    out = {};
#ifdef MA_SUPPORT_WASAPI
    if (!pImpl_ || !pImpl_->deviceInitialized || pImpl_->device.pContext->backend != ma_backend_wasapi) return false;
    // If miniaudio rerouted the stream, the clock still belongs to the old client: report it, never read it again.
    // The device probe disables auto routing, so this is a safety net (DIF-CP1-CLOCK-01).
    void* const current = pImpl_->device.wasapi.pAudioClientPlayback;
    if (pImpl_->deviceClock != nullptr && current != pImpl_->deviceClockClient) {
        out.clientChanged = true;
        return false;
    }
    if (pImpl_->deviceClock == nullptr) {
        auto* client = static_cast<IAudioClient*>(current);
        void* clock = nullptr;
        if (client == nullptr || FAILED(client->GetService(__uuidof(IAudioClock), &clock)) || clock == nullptr) return false;
        pImpl_->deviceClock = clock;
        pImpl_->deviceClockClient = current;
    }
    auto* clock = static_cast<IAudioClock*>(pImpl_->deviceClock);
    UINT64 frequency = 0, position = 0, qpc = 0;
    if (FAILED(clock->GetFrequency(&frequency)) || FAILED(clock->GetPosition(&position, &qpc)) || frequency == 0) return false;
    out.valid = true;
    out.position = position;
    out.frequency = frequency;
    out.qpc100ns = qpc;
    return true;
#else
    return false;
#endif
}

MasterLimiter& AudioEngine::masterLimiter() noexcept {
    static MasterLimiter fallback{};
    return pImpl_ ? pImpl_->masterLimiter_ : fallback;
}

} // namespace cymatica::audio
