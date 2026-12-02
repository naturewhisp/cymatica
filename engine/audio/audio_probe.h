#pragma once

#include "audio_control.h"
#include "fade_event_log.h"
#include "device_loopback_tap.h"
#include "event_chain_log.h"
#include "music_intent.h"
#include "music_planner.h"
#include "input_dispatcher.h"
#include "voice_allocator.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cymatica::audio {

class AudioEngine;

// AudioProbe lock-free SPSC PCM tap (Spec §31.5, ADR-0003 D-AO-02).
// Producer is the realtime audio callback (processBlock).
// Consumer is an asynchronous worker or test diagnostic runner.
// Invariants: zero heap allocation, zero blocking locks, bounded execution in realtime path.
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 4324) // structure was padded due to alignment specifier
#endif
class AudioProbe {
public:
    static constexpr std::uint32_t kDefaultCapacityFrames = 24000; // 0.5 s @ 48 kHz stereo = 192 KB

    explicit AudioProbe(std::uint32_t capacityFrames = kDefaultCapacityFrames,
                        std::uint32_t channels = 2,
                        std::uint32_t sampleRate = 48000);
    ~AudioProbe() = default;

    AudioProbe(const AudioProbe&) = delete;
    AudioProbe& operator=(const AudioProbe&) = delete;

    // Realtime producer path: called from AudioEngine::Impl::processBlock.
    // If buffer is full, increments droppedFrames counter without blocking or allocating.
    void writeFrames(const float* pInterleavedInput, std::uint32_t frameCount) noexcept;

    // Consumer path: called from worker / diagnostic runner thread.
    // Reads up to maxFrames, returning the number of frames actually read.
    std::uint32_t readFrames(float* pInterleavedOutput, std::uint32_t maxFrames) noexcept;

    [[nodiscard]] std::uint64_t droppedFrames() const noexcept;
    [[nodiscard]] std::uint32_t availableFrames() const noexcept;
    [[nodiscard]] std::uint32_t capacityFrames() const noexcept;
    [[nodiscard]] std::uint32_t channels() const noexcept;
    [[nodiscard]] std::uint32_t sampleRate() const noexcept;

    void reset() noexcept;

private:
    const std::uint32_t capacityFrames_;
    const std::uint32_t channels_;
    const std::uint32_t sampleRate_;
    const std::uint32_t capacitySamples_; // capacityFrames_ * channels_

    std::vector<float> ringBuffer_;

    // SPSC cursors
    alignas(64) std::atomic<std::uint64_t> writeHead_{0};
    alignas(64) std::atomic<std::uint64_t> readHead_{0};
    alignas(64) std::atomic<std::uint64_t> droppedFrames_{0};
};
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

// Quantitative analysis utilities (ADR-0003 D-AO-02)
namespace analysis {

// Computes Root-Mean-Square in dBFS (0 dBFS = full scale 1.0 sine/square)
float computeRmsDbfs(const float* pSamples, std::size_t sampleCount) noexcept;

// Estimates fundamental frequency in Hz using normalized autocorrelation with parabolic interpolation.
float estimatePitchHz(const float* pSamples,
                      std::size_t sampleCount,
                      std::uint32_t sampleRate,
                      float minFreqHz = 80.0f,
                      float maxFreqHz = 1000.0f) noexcept;

// Writes 16-bit PCM stereo WAV file
bool writeWavStereo16(const std::string& filePath,
                      const float* pInterleavedSamples,
                      std::size_t frameCount,
                      std::uint32_t sampleRate);

// Estimates True Peak level linearly (1.0 = 0 dBTP) using standard 4x oversampled polyphase FIR
// (ITU-R BS.1770-4/-5 Annex 2, 48-tap 4x polyphase FIR; estimate, not an exact reconstruction)
float estimateTruePeakLinear(const float* pInterleavedSamples,
                             std::size_t frameCount,
                             std::uint32_t channels) noexcept;

// Estimates True Peak level in dBTP (0 dBTP = 1.0 linear peak)
float estimateTruePeakDbtp(const float* pInterleavedSamples,
                           std::size_t frameCount,
                           std::uint32_t channels) noexcept;

} // namespace analysis

#ifndef CYMATICA_BUILD_ID
#define CYMATICA_BUILD_ID "unknown"
#endif

// Profile metrics for tone_probe_v0 (Spec §31.5, ADR-0003 D-AO-02)
struct PhaseMetric {
    std::uint32_t startMs{0};
    std::uint64_t startSampleFrame{0};
    std::uint32_t durationMs{250};
    float targetFreqHz{220.0f};
    float estimatedFreqHz{0.0f};
    float rmsDbfs{-120.0f};
    bool freqPassed{false};
    bool rmsPassed{false};
    bool passed{false};
};

struct ToneProbeResult {
    bool passed{false};
    PhaseMetric phase1Baseline{};
    PhaseMetric phase2Hold{};
    PhaseMetric phase3Release{};
    std::uint64_t totalCapturedFrames{0};
    std::uint64_t droppedFrames{0};
    std::string buildId{CYMATICA_BUILD_ID};
    std::uint64_t transportEpoch{1};
    std::uint64_t simulationTicks{360};
    std::uint64_t requestedSampleFrames{144000};
    std::uint64_t appliedSampleFrames{144000};
    std::string presentationQuality{"Estimated"};
    bool wavWriteSuccess{false};
    bool manifestWriteSuccess{false};
    std::string wavFilePath{};
    std::string manifestFilePath{};
    std::string failureReason{};

    [[nodiscard]] std::string toJson() const;
};

// Runs the authoritative tone_probe_v0 scenario offline in 120 Hz simulation ticks
ToneProbeResult runToneProbeV0Offline(const std::string& outputDir = "artifacts/cacp",
                                      bool writeFiles = true);

// Runs tone_probe_v0 scenario against an already initialized AudioEngine and InputDispatcher
ToneProbeResult runToneProbeV0(AudioEngine& engine,
                               cymatica::core::InputDispatcher& dispatcher,
                               const std::string& outputDir = "artifacts/cacp",
                               bool writeFiles = true);

// Profile metrics for voice_probe_v1 (ADR-0003 D-M2-03, ADR-0004 AUD-D-01)
struct VoiceProbeResult {
    bool passed{false};
    std::uint64_t totalCapturedFrames{0};
    std::uint64_t droppedFrames{0};
    std::uint32_t voiceStealsDetected{0};
    std::uint32_t activeVoicesPhase1{0};
    bool stealContinuityPassed{false};
    bool pauseSilencePassed{false};
    bool resumePassed{false};
    bool stopSilencePassed{false};
    bool dspAnomaliesPassed{false};
    std::uint32_t clippedSamples{0};
    float peakAmplitude{0.0f};
    bool headroomPassed{false};
    std::string buildId{CYMATICA_BUILD_ID};
    std::uint64_t transportEpoch{1};
    std::uint64_t simulationTicks{300};
    std::uint64_t requestedSampleFrames{120000};
    std::string presentationQuality{"Estimated"};
    bool wavWriteSuccess{false};
    bool manifestWriteSuccess{false};
    std::string wavFilePath{};
    std::string manifestFilePath{};
    std::string failureReason{};

    [[nodiscard]] std::string toJson() const;
};

// Runs the authoritative voice_probe_v1 scenario offline in 120 Hz simulation ticks (Inc-1)
VoiceProbeResult runVoiceProbeV1Offline(const std::string& outputDir = "artifacts/cacp",
                                        bool writeFiles = true);

// Profile metrics for timbre_bus_probe_v1 (Spec §16.8, §31.5, ADR-0003 D-M2-06, ADR-0004 AUD-D-01/02)
struct TimbreBusProbeResult {
    bool passed{false};
    std::uint64_t totalCapturedFrames{0};
    std::uint64_t droppedFrames{0};
    float peakAmplitude{0.0f};
    float truePeakDbtp{-120.0f};
    bool truePeakPassed{false};       // <= -1.0 dBTP verified by BS.1770-5 meter
    bool roleIsolationPassed{false};  // Per-role bus energy only inside the role's solo window (>= 60 dB isolation)
    bool duckingPassed{false};        // Corpo bus attenuated 1.5..3.0 dB during Pulso hit vs no-hit reference
    bool delayPassed{false};          // Trama echo isolated by difference arrives at 11/17 ms and decays
    bool dspAnomaliesPassed{false};   // Zero NaN/Inf/denormals (voices, buses and terminal limiter)
    std::uint32_t clippedSamples{0};
    // Measurements behind the checks (manifest "measurements" block)
    float roleIsolationWorstLeakDb{0.0f};       // Worst other-role / active-role energy ratio in solo windows
    float roleIsolationWeakestActiveDbfs{-240.0f};
    float duckingAttenuationDb{0.0f};           // Peak Corpo bus attenuation during the Pulso hit
    float duckingPreHitDeviationDb{0.0f};       // Corpo bus deviation before the hit (must be ~0)
    std::int64_t delayLagLFrames{-1};           // First echo sample after Trama onset (expected 528 + 1)
    std::int64_t delayLagRFrames{-1};           // (expected 816 + 1)
    float delayEchoRmsDbfs{-240.0f};            // Echo-path RMS while the Trama note sounds
    float delayLateEchoRmsDbfs{-240.0f};        // Echo-path RMS 5000..6000 frames after the note end
    std::string buildId{CYMATICA_BUILD_ID};
    std::uint64_t transportEpoch{1};
    std::uint64_t simulationTicks{360};
    std::uint64_t requestedSampleFrames{144000};
    std::string presentationQuality{"Estimated"};
    bool wavWriteSuccess{false};
    bool manifestWriteSuccess{false};
    std::string wavFilePath{};
    std::string manifestFilePath{};
    std::string failureReason{};

    [[nodiscard]] std::string toJson() const;
};

// Runs the authoritative timbre_bus_probe_v1 scenario offline in 120 Hz simulation ticks (Inc-2)
TimbreBusProbeResult runTimbreBusProbeV1Offline(const std::string& outputDir = "artifacts/cacp",
                                               bool writeFiles = true);

// Profile metrics for planner_probe_v1 (Spec §11.7, §16, ADR-0003 D-M2-02/04/05/06, Inc-3)
struct PlannerProbeResult {
    bool passed{false};
    std::uint64_t totalCapturedFrames{0};
    std::uint64_t droppedFrames{0};
    std::uint32_t generatedEvents{0};          // MusicIntentEvents (NoteOns) emitted by the planner
    std::uint32_t plannerNoteOffs{0};          // Explicit open-pad NoteOffs scheduled by the planner
    std::uint32_t expectedScheduledEvents{0};  // NoteOn + NoteOff SPSC events expected (2 x generatedEvents)
    std::uint32_t committedEvents{0};          // Events dispatched by the AudioScheduler into the engine SPSC
    std::uint64_t engineProcessedEvents{0};    // Scheduled events consumed by the audio callback
    std::uint64_t droppedScheduledEvents{0};
    std::uint64_t deferredScheduledEvents{0};
    std::uint64_t schedulerBackpressure{0};
    std::uint32_t orphanNoteRecoveredCount{0};
    bool schedulingAccountingPassed{false};    // every planned event committed and consumed, none dropped/deferred/orphaned
    bool noteOffPairingPassed{false};          // every NoteOn matched by exactly one NoteOff after its onset
    bool determinismPassed{false};      // Canonical equality of all intents, NoteOffs and decision traces of two independent runs
    bool streamIsolationPassed{false};  // Metamorphic seed isolation + StreamId domain separation of the tie-break key
    bool motifInvariancePassed{false};  // Winning transform invariants re-verified from the decision trace + realized Vettore notes
    bool triadBudgetPassed{false};      // Overlapping Corpo notes in the emitted intents never > 2 at any frame
    std::uint32_t maxCorpoOverlap{0};
    bool fallbackPassed{false};         // L1 / L2 / L3 fallback levels reached under constructed conditions
    bool tempoAckPassed{false};         // SetTempoMap ack Applied at frameAtBar(4) with transport epoch 2
    std::uint32_t tempoAckStatus{0};    // AudioCommandStatus of the SetTempoMap ack (0 = none received)
    std::uint64_t tempoAckFrame{0};
    std::uint64_t tempoAckEpoch{0};
    std::uint64_t tempoChangeFrame{0};  // Requested frame = clock.frameAtBar(4)
    std::uint32_t stopAckStatus{0};
    std::uint64_t stopAckFrame{0};
    std::uint64_t contentEndFrame{0};   // clock.frameAtBar(8): last planner NoteOff
    std::uint64_t stopFrame{0};         // Stop target frame (after content end + release margin)
    bool nonSilentAudioPassed{false};   // RMS energy in section A bar 1 and section B bar 1 > -40 dBFS
    float sectionARmsDbfs{-120.0f};
    float sectionBRmsDbfs{-120.0f};
    std::uint64_t winningCandidateIdA{0};
    std::uint64_t winningCandidateIdB{0};
    std::int32_t winningScoreA{0};
    std::int32_t winningScoreB{0};
    float peakAmplitude{0.0f};
    float truePeakDbtp{-120.0f};
    bool truePeakPassed{false};         // <= -1.0 dBTP verified by BS.1770-5 meter
    std::uint32_t clippedSamples{0};
    bool dspAnomaliesPassed{false};
    std::string buildId{CYMATICA_BUILD_ID};
    std::uint64_t transportEpoch{0};    // Final telemetry transport epoch (after Stop)
    std::uint64_t simulationTicks{0};
    std::uint64_t requestedSampleFrames{0};
    std::string presentationQuality{"Estimated"};
    bool wavWriteSuccess{false};
    bool manifestWriteSuccess{false};
    std::string wavFilePath{};
    std::string manifestFilePath{};
    std::string failureReason{};

    [[nodiscard]] std::string toJson() const;
};

// Regression golden of the fixture_probe_v1 decision trace (seed 1337, policy DEFAULT_POLICY_VERSION_ID,
// kPlannerScoringProfileV2). Produced by commit 9c61f88 and unchanged by the explicit PhrasePlan flags of
// the Inc-4 remediation; it may only change together with a reviewed policy or fixture version bump.
// History: 10949526468471789087 -> 10233665394142753888 (M2.5.3-4 F3: planner policy 1.0.2.0 and Pulso/Trama
// pattern continuity at section boundaries; ADR-0007 D-M2-38, D-M2-39) -> 17158827938453439384 (M2.5.3-4 F1:
// declared metric anchor, Pulso rotation only in the declared displacement of B phrases 12-13; D-M2-40)
// -> 7595762444317258244 (M2.5.3-4 contract point 1, C1c: Corpo dyad repaired after selection, new trace fields;
// D-M2-41) -> 7802016689135067568 (M2.5.3-4 contract point 2: Vettore reads the chord after selection, adaptations
// in the trace; D-M2-42) -> 7620653259624784472 (M2.5.3-4 contract point 3: the dominant Vettore sits above the
// Corpo upper voice, +12 in A and +24 in A'; D-M2-43) -> 3614853450997319296 (M2.5.3-4 contract point 4: declared
// role masks fixture-orchestration-v1, new winners in phrases 10-11, 17-19 and 22; D-M2-44) -> 5749962721823883068
// (M2.5.3-4 contract point 5: derivation chain fixture-lineage-v1, origin and reset in the trace; D-M2-45)
// -> 92717741569625359 (M2.5.3-4 contract point 5b: chain operations, scoring profile version 2; D-M2-46)
// -> 462136604501102608 (M2.5.3-4 pacchetto 6b: the phrase melody follows the chord roots; D-M2-48)
// -> 14195447651844631551 (CP-3 D-M2-56: t3-melody-v1 replaces the generator's Vettore after selection; the
// selection, scores and winners are unchanged, the trace records the melody source and the moved notes; ADR-0008).
inline constexpr std::uint64_t kFixtureProbeV1GoldenTraceHash = 14195447651844631551ULL;
// Regression golden of the full canonical plan of fixture_probe_v1 (events + planner NoteOffs + decision traces,
// canonicalPlanHash format version 1, DIF-INC4-R3-03). Same value as the [fixture_golden] test, which uses the
// same shared serialization.
// History: 0x4f021cb9e8637598 -> 0xb91ce72feeb37bc7 (M2.5.3-4 F3, same reason as the trace) -> 0x7aa477a5519f9cf8
// (M2.5.3-4 F1, same reason as the trace) -> 0xc5fc6a007f0a0a34 (M2.5.3-4 C1c, canonical format 2; D-M2-41)
// -> 0x18cc6d32dc2fa60c (M2.5.3-4 contract point 2, canonical format 3; D-M2-42) -> 0x17aade206b9ac268
// (M2.5.3-4 contract point 3, canonical format 4; D-M2-43) -> 0xeb6a2fd17e8f0722 (M2.5.3-4 contract point 4, role
// masks; D-M2-44) -> 0xf2ce734ee88095a7 (M2.5.3-4 contract point 5, canonical format 5; D-M2-45)
// -> 0x39017615657f1fbd (M2.5.3-4 contract point 5b, chain operations; D-M2-46) -> 0x416d343bb5dc66b9
// (M2.5.3-4 pacchetto 6b, canonical format 6; D-M2-48) -> 0x12e8dc8a53fef221 (CP-3 D-M2-58: Pulso on C2, MIDI 36,
// in every section; same decisions, trace unchanged; ADR-0008) -> 0xaee83875d65aa8b4 (CP-3 D-M2-57: the 243 notes of
// the bass line bass-v2-v1, canonical format 7; the other events and the trace unchanged; ADR-0008)
// -> 0xcced6498e58e466c (CP-3 D-M2-56: the 259 notes of t3-melody-v1 in place of the generator's 516, canonical
// format 8; every non-Vettore event unchanged; ADR-0008).
inline constexpr std::uint64_t kFixtureProbeV1GoldenPlanHash = 0xcced6498e58e466cULL;
// Regression golden of the fixture_probe_v1 PCM (seed 1337, nominal path; FNV-1a of the recorded float samples,
// pcmContentHash). Verified separately from the plan (DIF-5e.1-01): a synthesis change that alters the audio
// without changing events or decisions must fail. Recorded identically on the development machine and on the
// windows-2025 CI runner (run 41501164874). Same versioning rule as the other goldens: it changes only with a
// reviewed synthesis, fixture or toolchain change, recorded with its reason.
// History: 15126969907236845529 (M2.4 baseline, Pulso bus -6 dB) -> 365661633327826884 (M2.5.2 F4a, Pulso bus
// +2 dB, ADR-0007 D-M2-31; plan, trace and events unchanged) -> 7790666370008029299 (M2.5.2, Trama FM ratio
// 1:1 with Trama bus -9 dB for loudness alignment; plan, trace and events unchanged) -> 18256941985354732249
// (M2.5.2 F2, Trama voice centred at constant power; plan, trace and events unchanged) -> 8159713709400020277
// (M2.5.2 F4b, Pulso one-shot: the kick follows its designed envelope; plan, trace and events unchanged)
// -> 15689200359660949538 (M2.5.2 F4c, Pulso decay x1.5; plan, trace and events unchanged)
// -> 15914153099858413724 (M2.5.3-4 F3, boundary pattern continuity: phrase 8 changes) -> 8239929959925757461
// (M2.5.3-4 F1, declared metric anchor: Pulso on beat 1 except the declared displacement of B phrases 12-13)
// -> 795499972965883485 (M2.5.3-4 C1c: Corpo plays G + D instead of G + B in the 16 G bars of A and A'; D-M2-41)
// -> 9396686444379387342 (M2.5.3-4 contract point 2: 40 Vettore notes moved to chord tones; D-M2-42)
// -> 11240606778404684750 (M2.5.3-4 contract point 3: Vettore +12 in A, +24 in A'; D-M2-43)
// -> 871685324087719297 (M2.5.3-4 contract point 4: Trama out in 10-11 and 16-19, Pulso out in 22; D-M2-44)
// -> 682170244392377824 (M2.5.3-4 contract point 5: derived variation chain and reprise; D-M2-45)
// -> 16057152926442900680 (M2.5.3-4 contract point 5b: passing ornaments and liquidation in the chain; D-M2-46)
// -> 13522047511299799422 (M2.5.3-4 pacchetto 6b: melodic sequence on the chord roots; D-M2-48)
// -> 18187435926515335799 (CP-3 D-M2-58: kick on C2 with the click +3 dB; ADR-0008. Byte-identical to the offline
// candidate kick of CP-3 I1-I2 rendered with build cac788c; trace unchanged) -> 3930257675361224152 (CP-3 D-M2-57:
// the bass line inside Corpo; Pulso, Trama and Vettore stems byte-identical, the bass within 1e-5 LU of the
// prototype heard by the expert; ADR-0008) -> 4079021555378856688 (CP-3 D-M2-56: the melody t3-melody-v1; ADR-0008)
// -> 17434780870029734029 (CP-4 K1: Trama release 80 ms by the H-03 rule; Pulso, Corpo and Vettore stems byte-identical,
// Trama +0.33 LU, mix +0.005 LU, limiter 0; plan and trace unchanged; ADR-0009).
inline constexpr std::uint64_t kFixtureProbeV1GoldenPcmHash = 17434780870029734029ULL;
// Minimum post-bus telemetry energy for a role to count as active in a section (D-M2-11)
inline constexpr float kFixtureRoleActivityFloor = 1.0e-4f;

// Fault injected into fixture_probe_v1 to exercise the terminal fail-closed safe stop (D-INC4-R3-01)
enum class FixtureInjectedFault : std::uint8_t {
    None            = 0,
    InvalidTempoMap = 1, // B SetTempoMap with an unsupported map: rejected on receipt, one bar before the boundary
    LateTempoMap    = 2  // B SetTempoMap sent after its boundary: rejected as late, epoch-2 events already committed
};

// Metrics of fixture_probe_v1 (ADR-0005 D-M2-08/09/11, Inc-4)
struct FixtureProbeResult {
    bool passed{false};
    std::uint64_t runSeed{1337};
    // The fixed goldens describe seed 1337 only (DIF-5c-01). Another seed keeps every structural check
    // (determinism, offline == JIT, O3 reconciliation, integrity) with the goldens NOT_APPLICABLE.
    bool goldenApplicable{true};
    std::uint64_t totalCapturedFrames{0};
    std::uint64_t droppedFrames{0};
    std::uint64_t contentEndFrame{0};
    std::uint64_t lookaheadFrames{0};
    std::uint32_t phrasesPlanned{0};
    std::uint32_t generatedEvents{0};
    std::uint32_t plannerNoteOffs{0};
    std::uint64_t engineProcessedEvents{0};
    std::uint64_t droppedScheduledEvents{0};
    std::uint64_t deferredScheduledEvents{0};
    std::uint64_t schedulerBackpressureDrops{0};
    std::size_t revokedStagedEvents{0};
    std::size_t stagedEventsAtStop{0};
    std::uint32_t orphanNoteRecoveredCount{0};
    std::uint32_t voiceDropCount{0};
    std::array<AudioCommandAck, 4> transportAcks{}; // Start, SetTempoMap B, SetTempoMap A', Stop
    std::array<std::array<float, 4>, 3> roleEnergyMax{}; // [section][Pulso, Corpo, Trama, Vettore]
    std::array<float, 3> sectionRmsDbfs{-120.0f, -120.0f, -120.0f};
    bool captureCompletePassed{false};
    bool tempoAckPassed{false};
    bool noteOffPairingPassed{false};
    bool schedulingAccountingPassed{false};
    bool nonSilentAudioPassed{false};
    bool roleActivityPassed{false};
    bool silenceBoundaryPassed{false};
    bool determinismPassed{false};
    bool goldenTracePassed{false};
    float peakAmplitude{0.0f};
    bool sampleCeilingPassed{false};
    float truePeakDbtp{-120.0f};
    bool truePeakPassed{false};
    float maxGainReductionDb{0.0f};
    std::uint32_t clippedSamples{0};
    bool dspAnomaliesPassed{false};
    std::uint64_t decisionTraceHash{0};
    std::uint64_t canonicalPlanHash{0};
    bool goldenPlanPassed{false};
    std::string goldenPcmStatus{"NOT_RUN"};   // PASS / FAIL (seed 1337, nominal path) or NOT_APPLICABLE
    std::uint32_t noteReleaseOverride{0};     // 5e-08 offline release experiment (0 = production release)
    float pulsoBusGainScaleOverride{1.0f};    // M2.5.2 F4a offline kick-level experiment (1 = production)
    float tramaBusGainScaleOverride{1.0f};    // measurement package 4b offline Trama-level experiment (1 = production)
    float pulsoDecayScaleOverride{1.0f};      // M2.5.2 F4c offline kick-decay experiment (1 = production)
    std::int32_t pulsoFixedMidiOverride{0};   // CP-3 I1 (0 = production)
    float pulsoClickScaleOverride{1.0f};      // CP-3 I2 (1 = production)
    bool corpoBassOctaveDownOverride{false};  // CP-3 I3 prototype V1
    TimbrePalette timbrePaletteOverride{TimbrePalette::Production}; // spike R-M25-9, offline chiptune palette
    bool fixtureVariantOverride{false};       // cumulative listening (D-M2-50): a non-reference path was rendered
    std::uint64_t expectedEngineEvents{0}; // 2 x generatedEvents: one NoteOn and one NoteOff per intent
    // O3 chain and plan identities (ADR-0006 D-M2-12, Inc-5 phase 5a)
    std::uint64_t jitPlanHash{0};             // canonicalPlanHash of the intents the Coordinator planned just in time
    std::string jitGoldenStatus{"NOT_RUN"};   // PASS / FAIL (nominal, seed 1337), NOT_APPLICABLE (injected fault:
                                              // partial plan; or a seed without golden)
    bool jitOfflinePlanMatch{false};          // jitPlanHash == canonicalPlanHash (nominal path)
    std::uint64_t contentFingerprint{0};      // musicalContentFingerprint of the offline plan
    std::uint64_t contentFingerprintNotes{0};
    std::uint64_t contentFingerprintExplicitReleases{0};
    bool contentFingerprintJitMatch{false};   // the JIT plan has the same musical content (nominal run)
    std::uint64_t chainExpectedEvents{0};     // |E_exp| of the JIT plan
    std::uint64_t chainSentEvents{0};
    std::uint64_t chainCanceledEvents{0};
    std::uint64_t chainConsumedEvents{0};
    std::uint64_t chainAppliedEvents{0};
    std::uint64_t chainIgnoredEvents{0};
    std::uint64_t chainDroppedEvents{0};
    std::uint64_t chainFaultCutFrame{0};
    std::uint64_t chainMismatches{0};
    bool chainSpscDrained{false};
    std::string chainFirstMismatch{};
    bool eventChainPassed{false};             // identity reconciliation E_exp = E_sent (+) E_canceled, E_sent = E_cons
    // Terminal fail-closed safe stop (D-INC4-R3-01); populated in every run, exercised by injected faults
    FixtureInjectedFault injectedFault{FixtureInjectedFault::None};
    bool coordinatorFailed{false};
    std::string coordinatorFailureReason{};
    std::uint64_t failedCommandId{0};
    std::uint64_t failureDetectedAtFrame{0};  // first audio block boundary still executable after the ack
    std::uint64_t emergencyStopFrame{0};      // target frame of the emergency Stop
    std::uint32_t emergencyStopAttempts{0};   // >1 only under command-queue backpressure
    AudioCommandAck emergencyStopAck{};
    std::uint64_t dispatchedEvents{0};        // events the scheduler pushed to the engine SPSC
    std::uint64_t unexpectedDroppedEvents{0}; // drops before the failed transition took effect
    std::uint64_t invalidatedDroppedEvents{0};// drops caused by the failure and the emergency Stop
    std::uint32_t activeVoicesAfterStop{0};
    bool staleEventRejected{false};           // an old-epoch NoteOn after the Stop never sounds
    bool safeStopPassed{false};
    std::uint64_t pcmContentHash{0};
    std::string buildId{CYMATICA_BUILD_ID};
    std::uint64_t transportEpoch{0};
    std::uint64_t simulationTicks{0};
    std::uint64_t requestedSampleFrames{0};
    std::string presentationQuality{"Estimated"};
    bool wavWriteSuccess{false};
    bool manifestWriteSuccess{false};
    std::string wavFilePath{};
    std::string manifestFilePath{};
    std::string failureReason{};

    [[nodiscard]] std::string toJson() const;
};

// Benchmark profile of profile_probe_v1 (ADR-0005 D-M2-10): Release, offline, 512-frame blocks
inline constexpr std::uint32_t kProfileBlockFrames = 512;
inline constexpr std::uint32_t kProfileWarmupBlocks = 64;
inline constexpr std::uint32_t kProfileWorkloadWBlocks = 10000;
inline constexpr std::uint32_t kProfileRepetitions = 3;
// Workload W diagnostic tone amplitude (Start.paramF32): the tone is summed before the limiter and, with the voices,
// gives about 3.1 dB of sustained gain reduction (DIF-INC4-R2-01, docs/research/M2_4_DIF-INC4-R2-01_Limiter_GR_Analysis.md)
inline constexpr float kProfileWorkloadWToneVolume = 0.8f;

enum class ProfileWorkload : std::uint8_t {
    W = 0, // worst-case stress: 8 held voices, one steal per block, Trama delay, diagnostic tone, limiter in gain reduction
    F = 1  // full fixture-m2-4-v1 driven by the just-in-time Coordinator
};

// One measured repetition of a workload (warm-up blocks discarded)
struct ProfileWorkloadRun {
    ProfileWorkload workload{ProfileWorkload::W};
    bool cacpEnabled{false};
    std::uint32_t repetition{0};
    bool isRetry{false};
    double p50Ms{0.0};
    double p95Ms{0.0};
    double p99Ms{0.0};
    double p999Ms{0.0};
    double maxMs{0.0};
    double meanMs{0.0};
    std::uint64_t totalBlocks{0};
    std::uint64_t blocksExceeding2Ms{0};
    std::uint64_t blocksExceedingBlockPeriod{0};
    float maxGainReductionDb{0.0f};
    std::uint32_t voiceSteals{0};
    bool stressConditionsMet{true}; // W: 8 active voices, >= 1 steal per block, limiter GR > 0; F: fixture acks and scheduling correct
    bool p999Passed{false};
    bool blockPeriodPassed{false};
};

// Metrics of profile_probe_v1 (ADR-0005 D-M2-10/11, Inc-4): W and F, CACP OFF/ON, 3 repetitions each
struct ProfileProbeResult {
    bool passed{false};
    bool timingGated{false}; // Release only; Debug reports timings without gating
    std::vector<ProfileWorkloadRun> runs{};
    double worstP999Ms{0.0};
    double worstMaxMs{0.0};
    std::string buildId{CYMATICA_BUILD_ID};
    std::string osVersion{};
    std::string cpuInfo{};
    std::string compilerVersion{};
    std::string buildConfig{};
    bool manifestWriteSuccess{false};
    std::string manifestFilePath{};
    std::string failureReason{};

    [[nodiscard]] std::string toJson() const;
};

// Scheduling-accounting verdict of fixture_probe_v1 (DIF-INC4-R3-02): every planned intent reaches the engine as
// exactly one NoteOn and one NoteOff, none dropped or deferred, no backpressure, empty staging at Stop, no orphan
// recovery and every phrase planned. Pure function so that negative cases can be tested directly.
[[nodiscard]] bool fixtureSchedulingAccountingPassed(const FixtureProbeResult& r, std::size_t expectedPhrases) noexcept;

// Golden PCM check of fixture_probe_v1 (DIF-5e.1-01): NOT_APPLICABLE for another seed, an injected fault or an
// offline release override (5e-08: the audio differs by design; the plan goldens still apply), otherwise PASS when
// pcmContentHash equals expected.
// Pure function so that a negative case (altered expected hash, every other check valid) can be tested directly.
[[nodiscard]] std::string fixturePcmGoldenStatus(const FixtureProbeResult& r,
                                                 std::uint64_t expected = kFixtureProbeV1GoldenPcmHash);

struct RoleStemSink;
struct PlannedNoteOff;

// Voice confounders of a release experiment (ADR-0006 5e-08), in total and per role (DIF-5e.3-03)
struct VoiceConfounders {
    std::uint32_t voiceDrops{0};       // steals of an active (non-releasing) voice
    std::uint32_t releaseCuts{0};      // steals of a voice still in Release
    std::uint32_t releaseOverlaps{0};  // NoteOns while the other voice of the role is releasing
    std::array<std::uint32_t, 4> roleVoiceDrops{};      // per MusicRole (Pulso, Corpo, Trama, Vettore)
    std::array<std::uint32_t, 4> roleReleaseCuts{};
    std::array<std::uint32_t, 4> roleReleaseOverlaps{};
    std::array<std::uint32_t, 8> slotNoteOns{};         // NoteOns accepted per slot (D-M2-57 slot measurement)
};
class VoiceAllocator;
// Confounders read from the allocator at the end of a run (totals and per-role values)
[[nodiscard]] VoiceConfounders voiceConfoundersOf(const VoiceAllocator& va) noexcept;

// Optional offline capture for CACP analysis (ADR-0006 D-M2-13/16, Inc-5 phase 5c). Every pointer may be null.
// The stem sink is installed for the scenario render only (removed before the probe-only stale-event check).
struct ProbeAnalysisCapture {
    std::uint64_t fixtureSeed{1337};                       // fixture planner seed; the goldens apply to 1337 only
    RoleStemSink* stems{nullptr};                          // per-role stems + bus mix, frame-aligned with the PCM
    std::vector<float>* stereo{nullptr};                   // recorded interleaved stereo PCM
    std::vector<AppliedEventRecord>* applied{nullptr};     // records consumed by the engine during the scenario
    std::uint64_t* appliedOverflow{nullptr};               // overflow count of that applied-event log
    std::vector<MusicIntentEvent>* intents{nullptr};       // planned intents of the scenario (JIT plan for the fixture)
    std::vector<PlannedNoteOff>* noteOffs{nullptr};        // planner NoteOffs of the open pads
    // Offline release experiment (5e-08): release of ordinary NoteOffs in frames, 0 = the 2 ms de-click
    std::uint32_t noteReleaseFrames{0};
    // Offline kick-level experiment (M2.5.2 F4a): linear scale of the Pulso bus gain, 1 = production
    float pulsoBusGainScale{1.0f};
    float tramaBusGainScale{1.0f};                         // measurement package 4b, offline Trama-level experiment
    float pulsoDecayScale{1.0f};                           // M2.5.2 F4c, offline kick-decay experiment
    std::int32_t pulsoFixedMidi{0};                        // CP-3 I1, offline fixed kick pitch, 0 = production
    float pulsoClickScale{1.0f};                           // CP-3 I2, offline kick click scale, 1 = production
    bool corpoBassOctaveDown{false};                       // CP-3 I3 prototype V1, every golden NOT_APPLICABLE
    TimbrePalette timbrePalette{TimbrePalette::Production}; // spike R-M25-9, offline timbre palette
    // Cumulative listening (D-M2-50): offline render of a path of fixture-variants-v1; every golden NOT_APPLICABLE
    std::optional<FixtureVariant> fixtureVariant{};
    FadeEventLog* fadeLog{nullptr};                        // measurement package 2b, fixture scenario only
    VoiceConfounders* confounders{nullptr};                // voice drops, release cuts and overlaps of the run
};

FixtureProbeResult runFixtureProbeV1Offline(const std::string& outputDir = "artifacts/cacp",
                                           bool writeFiles = true,
                                           FixtureInjectedFault fault = FixtureInjectedFault::None,
                                           const ProbeAnalysisCapture* capture = nullptr);

ProfileWorkloadRun runProfileWorkload(ProfileWorkload workload, bool cacpEnabled);

ProfileProbeResult runProfileProbeV1Offline(const std::string& outputDir = "artifacts/cacp",
                                           bool writeFiles = true);

// Sample-exact comparison of two interleaved stereo captures
struct PcmComparison {
    std::uint64_t comparedFrames{0};
    std::uint64_t differingSamples{0};
    std::uint64_t firstDifferentFrame{0}; // meaningful only when differingSamples > 0
    float maxAbsDifference{0.0f};
};
[[nodiscard]] PcmComparison comparePcm(const std::vector<float>& a, const std::vector<float>& b, std::uint64_t frames) noexcept;

// Offline render of the fixture in blocks of blockFrames, through the same coordinator as the device path.
// Empty on failure. M2.5.1d: tells a block-size dependence apart from a device effect.
[[nodiscard]] std::vector<float> renderFixtureOfflineForComparison(std::uint32_t blockFrames);
[[nodiscard]] std::uint64_t fixturePcmHash(const std::vector<float>& samples) noexcept;
inline constexpr std::uint64_t kFixtureRenderedFrames = 8825200; // tick-aligned length of the golden PCM

// Fixture played on the default device in real time (M2.5.1, ADR-0007): measures, gates nothing.
// WASAPI shared mode exposes no underrun count, so suspectedUnderruns is a proxy from the callback intervals.
struct DeviceProbeResult {
    bool completed{false};                // the whole fixture was played: see deviceProbeFailures()
    bool manifestRequested{false};
    std::string usage{};
    std::string buildId{};
    std::string buildConfig{};
    std::string cpuInfo{};
    std::string osVersion{};
    std::string compilerVersion{};
    AudioDeviceReport device{};
    double elapsedSeconds{0.0};           // device start to Stop acknowledged
    double framesPerSecond{0.0};          // rendered, not heard
    std::uint64_t framesRendered{0};
    std::uint64_t droppedEvents{0};
    std::uint64_t deferredEvents{0};
    bool startAckValid{false};
    bool tempoAcksValid{false};
    bool stopAckValid{false};
    bool reportValid{false};
    bool histogramValid{false};
    bool coordinatorStopped{false};
    bool timedOut{false};
    // Musical load actually delivered (DIF-M2.5.1a-02)
    std::uint64_t phrasesPlanned{0};
    std::uint64_t expectedPhrases{0};
    std::uint64_t generatedEvents{0};     // NoteOn intents; each one also produces a NoteOff
    std::uint64_t dispatchedEvents{0};
    std::uint64_t engineProcessedEvents{0};
    std::uint64_t stagedEventsAtStop{0};
    std::uint64_t backpressureDrops{0};
    std::uint32_t orphanNoteRecovered{0};
    double p50Ms{0.0};
    double p999Ms{0.0};
    double maxMs{0.0};
    double meanMs{0.0};
    std::uint64_t totalBlocks{0};
    std::uint32_t minBlockFrames{0};
    std::uint32_t maxBlockFrames{0};
    std::uint64_t blocksExceeding2Ms{0};
    std::uint64_t blocksExceedingBlockPeriod{0};
    double maxIntervalMs{0.0};
    double periodMs{0.0};
    double bufferMs{0.0};
    std::uint64_t intervalsOverTwicePeriod{0};
    std::uint64_t suspectedUnderruns{0};  // intervals of at least the whole device buffer
    double maxCoordinatorGapMs{0.0};
    float maxGainReductionDb{0.0f};
    // PCM of the callback against the offline render (M2.5.1d): upstream of the Windows mixer, not audio heard
    bool pcmCaptureRequested{false};
    std::uint64_t pcmCapturedFrames{0};
    std::uint64_t pcmDroppedFrames{0};
    std::uint64_t pcmDeviceHash{0};
    std::uint64_t pcmOfflineHash{0};      // offline render with the device block size
    PcmComparison pcmAgainstOffline{};
    bool pcmOfflineMatchesGolden{false};
    // Loopback downstream of the Windows mixer (M2.5.1d): raw float files analysed offline, never gated here
    bool loopbackRequested{false};
    std::uint64_t loopbackFrames{0};
    std::uint64_t loopbackOverflowFrames{0};
    std::uint32_t loopbackMixSampleRate{0};
    std::uint32_t loopbackMixChannels{0};
    EndpointVolumeReading loopbackVolumeStart{};  // endpoint master volume, read only (CP-1, R-M25-12)
    EndpointVolumeReading loopbackVolumeStop{};
    SessionVolumeReading loopbackSessionsStart{};   // this process's sessions on the endpoint (CP-1, H2)
    SessionVolumeReading loopbackSessionsStop{};
    // WASAPI device clock read every 50 ms by the coordinator (CP-1, R-M25-8): deficit = QPC time elapsed minus
    // device position elapsed; a jump is an increase of the deficit between two readings
    std::uint64_t clockSamples{0};
    std::uint64_t clockFailures{0};
    double clockFinalDeficitMs{0.0};
    double clockMaxJumpMs{0.0};                    // after the first 500 ms
    std::uint64_t clockJumpsOver5Ms{0};             // after the first 500 ms
    double clockMaxJumpAtSeconds{0.0};
    bool clockClientChanged{false};                 // the WASAPI client was replaced: the clock is not valid (DIF-CP1-CLOCK-01)
    double clockMaxReadIntervalMs{0.0};             // largest gap between two readings (OSS-CP1-CLOCK-01)
    std::string loopbackFilePath{};
    std::string referenceFilePath{};
    std::string manifestFilePath{};
    bool manifestWriteSuccess{false};
    std::string failureReason{};
    [[nodiscard]] std::string toJson() const;
    // The measure and its persistence are separate outcomes: a run succeeds only with both (DIF-M2.5.1a-01)
    [[nodiscard]] bool succeeded() const noexcept { return completed && (!manifestRequested || manifestWriteSuccess); }
};

// Why the run does not count as a complete fixture; empty when it does (DIF-M2.5.1a-02)
[[nodiscard]] std::string deviceProbeFailures(const DeviceProbeResult& r);
// Writes the manifest and sets manifestWriteSuccess only if the file was written and closed
bool writeDeviceProbeManifest(DeviceProbeResult& r, const std::string& outputDir);

// Frames a loopback tap must hold: start of the capture, the fixture and the tail
inline constexpr std::uint64_t kDeviceProbeLoopbackCapacityFrames = kFixtureRenderedFrames + 10ULL * 48000ULL;

// loopbackTap: capture of the Windows mix, owned by the caller and outside this library (cymatica_audio_diag).
// nullptr means no loopback. The tap must hold kDeviceProbeLoopbackCapacityFrames.
DeviceProbeResult runDeviceProbeV1(AudioDeviceUsage usage, const std::string& outputDir = "artifacts/cacp",
                                   bool writeFiles = true, bool capturePcm = false,
                                   DeviceLoopbackTap* loopbackTap = nullptr);

// Runs the authoritative planner_probe_v1 scenario offline in 120 Hz simulation ticks (Inc-3)
PlannerProbeResult runPlannerProbeV1Offline(const std::string& outputDir = "artifacts/cacp",
                                           bool writeFiles = true,
                                           const ProbeAnalysisCapture* capture = nullptr);

} // namespace cymatica::audio
