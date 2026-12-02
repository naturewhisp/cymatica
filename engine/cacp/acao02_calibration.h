#pragma once

#include "onset.h"
#include "stem_analysis.h"

#include <array>
#include <optional>
#include <span>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cymatica::cacp {

// Scenario acao02_v1 (ADR-0006 D-M2-13/14/16, Inc-5 phase 5c): per-role onset evaluation on the offline stems,
// with the calibration / verification separation of R6. Order of the procedure, fixed in advance:
//   a. intrinsic latency of the detector on synthetic per-role notes rendered by the real synth (set A);
//   b. calibration of delta and constant offset per role on fixture-m2-4-v1, seed 1337 only;
//   c. comparison of the calibrated profile with the FROZEN profile below (versioned, hashed, set before (d));
//   d. verification with the frozen profile, never re-tuned, on: (1) fixture seeds whose musical content
//      fingerprint differs from seed 1337 (declared scan 1..32), (2) planner_probe_v1, (3) synthetic per-role
//      notes with timings, densities and pitches different from set A (set B);
//   e. bus-mix reconstruction from the stems and stem presence measured on the PCM (OSS-5b-01).
// Everything is MEASURED; thresholds are only proposed (D-M2-16) and ratified at the M2.5 gate.

// Isolated note of a synthetic per-role set, rendered by the real synth (sets A and B of acao02_v1, also reused by
// release_ab_v1 so that the release experiment measures exactly the 5c signals)
struct SynthNote {
    double timeS;
    float pitchHz;
    float velocity;
    double durationS;
    float timbre;
};
// Set A (intrinsic latency): 24 notes per role, every 0.5 s. Set B (verification): 40 notes per role, irregular
// intervals {0.18, 0.31, 0.45, 0.27, 0.62, 0.22, 0.38, 0.70} s, duration 0.6 x interval.
[[nodiscard]] std::vector<SynthNote> syntheticNotesSetA(std::size_t role);
[[nodiscard]] std::vector<SynthNote> syntheticNotesSetB(std::size_t role);

// Calibration grid and selection rule (declared before the measurement)
inline constexpr std::array<double, 8> kCalibrationDeltas{0.02, 0.03, 0.05, 0.07, 0.10, 0.15, 0.20, 0.30};
// Selection per role: maximum F at +-50 ms after subtracting the median signed error (nearest detection within
// +-100 ms) measured at the same delta; ties (|dF| < 1e-9) go to the larger delta (fewer false positives).

// Frozen profile stem_onset_profile_v1 (per role: delta, offset in seconds). Empty until the first calibration
// run has been reviewed and the values copied here; the verification runs only with a frozen profile.
struct FrozenStemProfile {
    std::array<RoleOnsetProfile, kRoleCount> roles{};
    const char* version{"stem_onset_profile_v1"};
};
[[nodiscard]] std::optional<FrozenStemProfile> frozenStemProfileV1() noexcept;
// stem_onset_profile_v2 (M2.5.5 E2): the M2.4 procedure on the content frozen by ADR-0009 D-M2-61; v1 stays for history
[[nodiscard]] std::optional<FrozenStemProfile> frozenStemProfileV2() noexcept;
// SHA-256 of the canonical text of a profile ("role delta offset_us" per line)
[[nodiscard]] std::string stemProfileSha256(const std::array<RoleOnsetProfile, kRoleCount>& roles);

struct CalibrationGridPoint {
    double delta{0.0};
    double offsetS{0.0};
    std::size_t detections{0};
    std::size_t pairs{0};
    double precision{0.0}, recall{0.0}, f{0.0};
};

// Measurement package 1 (docs/research/M2_5_Pkg1_Labeled_Onset_Calibration_Preregistration.md): calibration with
// labelled events (O1: attacks from Applied NoteOns, releases from Applied NoteOffs) and a bounded offset (O2:
// intrinsic latency of step a +- 15 ms). A point outside the window is never admissible.
inline constexpr double kLabeledOffsetMarginS = 0.015;
inline constexpr double kLabelToleranceS = 0.050;
struct OffsetWindow {
    double loS{0.0};
    double hiS{0.0};
};
struct LabeledCalibrationPoint {
    double delta{0.0};
    double offsetS{0.0};                 // median signed error of the attack-labelled detections (NaN when none)
    bool admissible{false};              // offset inside the window and at least one attack-labelled detection
    std::size_t detections{0};
    std::size_t attackLabelled{0};
    std::size_t releaseLabelled{0};
    std::size_t falsePositives{0};
    std::size_t matches{0};              // one-to-one attack matches at 50 ms after the offset correction
    double attackRecall{0.0};
    double precision{0.0};               // matches / (attack-labelled + false positives): releases excluded
    double f{0.0};
};
[[nodiscard]] LabeledCalibrationPoint labeledCalibrationPoint(std::span<const double> attacksS, std::span<const double> releasesS,
                                                              std::span<const double> estimatesS, double delta, OffsetWindow window,
                                                              std::vector<double>* keptCorrectedOut = nullptr);
// Admissible point with the highest F (ties: larger delta); nullopt when no point is admissible
[[nodiscard]] std::optional<LabeledCalibrationPoint> chooseLabeledPoint(std::span<const LabeledCalibrationPoint> points);

struct RoleSetEvaluation {
    std::size_t references{0};
    std::size_t detections{0};
    double precision50{0.0}, recall50{0.0}, f50{0.0};
    double precision25{0.0}, recall25{0.0}, f25{0.0};
    double errMedianMs{0.0}, errP05Ms{0.0}, errP95Ms{0.0};
    std::size_t unmatched{0};
    std::size_t releaseDetections{0};
    double precisionExclReleases{0.0};
    double unmatchedLagMedianMs{0.0}, unmatchedLagP05Ms{0.0}, unmatchedLagP95Ms{0.0};
    std::string status{"NOT_RUN"};
};

// Validity of one captured render (DIF-5c-02). MEASURED means "measured on valid data": a capture is valid only
// when the render ran, its own verdict passed (scenario probe, or every synthetic NoteOn Applied), the stems cover
// exactly the rendered frames without overflow and the applied-event log did not overflow.
struct CaptureCheck {
    bool rendered{false};
    bool probePassed{false};
    std::string probeFailure{};
    std::size_t expectedFrames{0};
    std::size_t stemFrames{0};
    std::uint64_t stemOverflowFrames{0};
    std::uint64_t appliedOverflow{0};
};
// Empty when the capture is valid, otherwise the reasons it is not
[[nodiscard]] std::string captureInvalidReason(const CaptureCheck& c);

struct VerificationSet {
    std::string name;
    std::string status{"NOT_RUN"};        // MEASURED, INCONCLUSIVE (with reason) or NOT_RUN
    std::string note{};
    std::array<RoleSetEvaluation, kRoleCount> roles{};
    bool invalidCapture{false};           // a render of the set failed its CaptureCheck: no scores (DIF-5c-02)
    bool invalidAnalysis{false};          // a role analysis returned an error status: not usable (DIF-5c-R2-01)
};

// Validity of one per-role analysis (DIF-5c-R2-01), separate from the capture validity. MEASURED is valid with
// scores; NO_REFERENCES is valid without evidence (no scores, never read as precision or recall 0); any other
// status (NON_FINITE_INPUT, INVALID_CONFIG, EXACT_SILENCE, BELOW_NUMERICAL_FLOOR, NOT_RUN, ...) is an analysis
// failure. Empty when valid, otherwise the reason.
[[nodiscard]] std::string roleAnalysisInvalidReason(const RoleSetEvaluation& e);

// Verification set from its captures and role analyses: an invalid capture makes the set INCONCLUSIVE with no
// usable scores; a valid capture with an invalid role analysis makes it INCONCLUSIVE too, keeping the role
// statuses as the recorded reason (DIF-5c-R2-01)
[[nodiscard]] VerificationSet verificationSetFromCaptures(std::string name, const std::vector<CaptureCheck>& checks,
                                                         const std::array<RoleSetEvaluation, kRoleCount>& roles);

// The per-role evaluation of one capture with a given profile and the capture check of a scenario probe render: the
// code of phases b-d, public for threshold_verification_v1 (M2.5.5 E3) so that the verification measures exactly
// what acao02_v1 measures
[[nodiscard]] std::array<RoleSetEvaluation, kRoleCount> evaluateStemCapture(const StemCapture& cap,
                                                                           const std::vector<AppliedEventRecord>& applied,
                                                                           const std::array<RoleOnsetProfile, kRoleCount>& profile);
[[nodiscard]] CaptureCheck stemProbeCaptureCheck(bool passed, const std::string& failure, std::uint64_t expectedFrames,
                                                 const StemCapture& cap, std::uint64_t appliedOverflow);

struct Acao02Result {
    bool completed{false};
    // MEASURED only when every capture is valid, the reconstruction is exact and the calibrated profile equals
    // the frozen one; otherwise INCONCLUSIVE with the reasons (DIF-5c-02). Never a gate (D-M2-16).
    std::string status{"NOT_RUN"};
    std::vector<std::string> inconclusiveReasons{};
    // a. intrinsic latency (set A), default delta 0.10, no offset
    std::array<RoleSetEvaluation, kRoleCount> intrinsic{};
    std::vector<CaptureCheck> intrinsicCaptures{};
    // b. calibration on seed 1337
    bool fixturePassed{false};
    CaptureCheck calibrationCapture{};
    bool calibrationAnalysisOk{false};
    std::array<std::vector<CalibrationGridPoint>, kRoleCount> grid{};     // previous procedure, diagnostic only
    std::array<RoleOnsetProfile, kRoleCount> previousProcedureChoice{};  // previous procedure's choice (diagnostic)
    std::array<OffsetWindow, kRoleCount> offsetWindow{};                 // package 1, O2
    std::array<std::vector<LabeledCalibrationPoint>, kRoleCount> labeledGrid{};
    std::vector<std::string> labeledCalibrationFailures{};              // roles without an admissible point
    std::array<RoleOnsetProfile, kRoleCount> calibrated{};
    std::string calibratedSha256{};
    std::array<RoleSetEvaluation, kRoleCount> calibrationScores{};
    // c. frozen profile
    bool profileFrozen{false};
    std::string frozenSha256{};
    bool calibratedEqualsFrozen{false};
    // d. verification
    std::vector<std::uint64_t> scannedSeeds{};
    std::vector<std::uint64_t> distinctSeeds{};      // fingerprint != seed 1337
    std::size_t distinctFingerprints{0};             // among the scanned seeds, 1337 included
    std::vector<VerificationSet> verification{};
    std::string verificationStatus{"NOT_RUN"};       // MEASURED or INCONCLUSIVE (frozen != calibrated, invalid data)
    // e. reconstruction and presence
    std::size_t stemFrames{0};
    std::uint64_t stemOverflowFrames{0};
    std::size_t stemBytes{0};
    std::string reconstructionStatus{"NOT_RUN"};
    std::size_t reconstructionMismatches{0};
    double reconstructionMaxAbsError{0.0};
    std::array<std::string, 8> tramaPresenceA{};     // Trama stem presence per phrase of section A (0..7)
    std::array<double, 8> tramaPeakDbfsA{};
    // proposed thresholds (D-M2-16): PROPOSED only when status is MEASURED, else NOT_PROPOSED (NaN values)
    std::string thresholdsStatus{"NOT_PROPOSED"};
    std::array<double, kRoleCount> proposedRecall{};
    std::array<double, kRoleCount> proposedPrecision{};
    std::string failureReason{};
    bool manifestWriteSuccess{false};
    std::string manifestFilePath{};

    [[nodiscard]] std::string toJson() const;
};

// Aggregate verdict, verification status and proposed thresholds from the recorded checks (DIF-5c-02,
// DIF-5c-R2-01). Pure: reads the captures, the per-role analyses (intrinsic, calibration scores, verification
// sets), reconstruction and profile of r and writes status, reasons, verificationStatus, thresholdsStatus and the
// thresholds. Thresholds use only MEASURED role scores of sets with valid captures and valid analyses.
void finalizeAcao02Status(Acao02Result& r);

[[nodiscard]] Acao02Result runAcao02V1(const std::string& outputDir = "artifacts/cacp", bool writeFiles = true);

} // namespace cymatica::cacp
