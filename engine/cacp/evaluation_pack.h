#pragma once

#include "analysis_status.h"
#include "event_chain_log.h"
#include "music_intent.h"
#include "music_planner.h"
#include "presence_stats.h"
#include "presence_stats_v2.h"
#include "stem_analysis.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cymatica::cacp {

// evaluation_pack_v1, evaluation_result_v0 and the claims_v0 checker (ADR-0006 D-M2-15, Inc-5 phase 5d).
// Offline only. The pack has a public part per mode (blind, diagnostic) handed to an evaluator and a sealed
// part (ground truth, key, selection seed) used only by the checker. The checker outcome is reported apart
// from the gates and never decides a verdict (D-M2-11).

inline constexpr const char* kEvaluationPackVersion = "evaluation_pack_v1";
// v2 (ADR-0006 5e-11, DIF-5e.0-02): musical groups, one test window per group, removal negatives balanced per role,
// references from reserved groups, group_id and negative_kind in the sealed truth, staff view in the diagnostic pack.
// v1 stays generable and readable, unchanged byte for byte.
inline constexpr const char* kEvaluationPackVersionV2 = "evaluation_pack_v2";
// v3 (ADR-0006 5e.3c, AG-MM-07): v2 with the musical groups of the symbolic per-phrase fingerprint
// (per_phrase_symbolic_fingerprint) instead of the frame-relative one; v1 and v2 stay generable and readable.
inline constexpr const char* kEvaluationPackVersionV3 = "evaluation_pack_v3";
// v4 (M2.5.5 E4, docs/research/M2_5_5_E4_New_Seed_Pack_Preregistration.md): v3 on a new fixture seed with its drawn
// variant and the melody set to t3-melody-v1, frozen stem_onset_profile_v2, the D-M2-64 super-group of every blind
// window and the unit structure per role in the sealed truth, seed commitments with a per-version domain prefix
// (AG-ADR-03). v1-v3 keep the historical evaluation_pack_v1 prefix, so that their sealed packs stay verifiable.
inline constexpr const char* kEvaluationPackVersionV4 = "evaluation_pack_v4";
// Versions with musical groups in the sealed truth (v2, v3, v4)
[[nodiscard]] inline bool isGroupedPackVersion(const std::string& v) noexcept {
    return v == kEvaluationPackVersionV2 || v == kEvaluationPackVersionV3 || v == kEvaluationPackVersionV4;
}
inline constexpr const char* kEvaluationResultSchema = "evaluation_result_v0";
inline constexpr const char* kClaimsVersion = "claims_v0";
inline constexpr std::uint64_t kDefaultPackSeed = 20261029ULL; // public: never valid for a blind session

// role_signal_present base of truth and the numerical floor of the demonstrated absence (D-M2-15, 5d values)
struct PresenceProfile {
    const char* version{"presence_profile_v1"};
    double absoluteRmsDbfs{-60.0};   // stem RMS in the window (dB re 1.0, both channels)
    double stemToMixDb{-30.0};       // stem energy / delivered mix energy in the window
    double numericalFloorDbfs{-120.0};
};
[[nodiscard]] PresenceProfile presenceProfileV1() noexcept;

// Level of a role signal in a window. Only ExactSilence (every sample 0) is a demonstrated absence.
enum class SignalLevel : std::uint8_t { Unavailable, ExactSilence, BelowNumericalFloor, BelowThreshold, Present };
[[nodiscard]] const char* signalLevelName(SignalLevel s) noexcept;
[[nodiscard]] std::optional<SignalLevel> signalLevelFromName(std::string_view name) noexcept;

// Parameters fixed for 5d (ADR-0006 D-M2-15, 5d entry precisions)
struct PackConfig {
    double blindWindowS{6.0};          // common blind excerpt from the phrase start, <= shortest phrase (6.857 s)
    double fadeS{0.010};               // raised-cosine fade in and out of every delivered window
    double duplicateGainDb{-0.1};      // hidden duplicate: gain change ...
    double duplicateShiftS{0.007};     // ... and excerpt start shifted (not a multiple of the hop): PNGs differ too
    std::size_t windowsPerMaskGroup{2}; // test windows per (section, planned role mask)
    double stereoMarginDb{1.0};        // stereo_wider_than: |difference| below the margin is unverifiable
    double onsetToleranceS{0.050};     // role_onset_detected: detection matched to an applied NoteOn
    double clickResolutionS{0.010};    // artifact_present(click) needs a channel resolution at least this fine
};

// Interval in which a role sounds: [startFrame, endFrame)
struct RoleSpan {
    audio::MusicRole role{audio::MusicRole::Pulso};
    std::uint64_t startFrame{0};
    std::uint64_t endFrame{0};
};
// Planned spans: intent start to its planner NoteOff when it has one (open pad), else start + duration
[[nodiscard]] std::vector<RoleSpan> plannedSpans(std::span<const audio::MusicIntentEvent> intents,
                                                 std::span<const audio::PlannedNoteOff> noteOffs);
// Applied spans: Applied NoteOn to the Applied NoteOff of the same event (or endFrame when none)
[[nodiscard]] std::vector<RoleSpan> appliedSpans(std::span<const AppliedEventRecord> applied, std::uint64_t endFrame);

struct PackPhrase {
    std::uint32_t index{0};
    std::uint32_t section{0};
    std::uint32_t startBar{0};
    std::uint32_t barCount{0};
    std::uint64_t startFrame{0};
    std::uint64_t endFrame{0};
    std::vector<std::uint64_t> barFrames{};   // bar lines of the phrase (staff view); empty when unknown
};

// Everything the pack is built from, in memory (render of a scenario with stems and event logs)
struct PackSource {
    std::string name;
    std::uint32_t sampleRate{48000};
    std::array<std::span<const float>, kRoleCount> stems{};  // interleaved stereo, frame-aligned with the render
    std::vector<AppliedEventRecord> applied{};
    std::vector<RoleSpan> planned{};
    std::vector<PackPhrase> phrases{};
    std::array<RoleOnsetProfile, kRoleCount> onsetProfile{};  // frozen stem_onset_profile_v1
    std::string onsetProfileSha256{};
    std::vector<audio::MusicIntentEvent> intents{};   // the plan (musical groups, staff view); optional for v1
    std::vector<audio::PlannedNoteOff> noteOffs{};
    std::optional<std::uint64_t> fixtureSeed{};       // v4: fixture seed of the render (sealed; committed in public)
};

// Ground truth of one role in one delivered window (the four truth levels of D-M2-15, kept distinct)
struct RoleWindowTruth {
    bool planned{false};
    bool applied{false};
    SignalLevel signal{SignalLevel::Unavailable};
    double peakDbfs{std::numeric_limits<double>::quiet_NaN()};
    double rmsDbfs{std::numeric_limits<double>::quiet_NaN()};
    double stemToMixDb{std::numeric_limits<double>::quiet_NaN()};
    std::string onsetStatus{"NOT_RUN"};   // MEASURED or the detector status
    std::size_t appliedNoteOns{0};        // applied NoteOn references starting in the window
    std::size_t matchedOnsets{0};         // of those, matched by a detection within the tolerance
    bool onsetDetected{false};
    std::string negativeKind{};           // v2: "natural" or "removal" when the role is absent, else empty
};

struct WindowTruth {
    std::string id;
    std::string kind{"test"};             // test, duplicate, catch, altered
    std::string duplicateOf{};
    int removedRole{-1};                   // altered: role removed from the audio
    int phrase{-1};                        // -1 for the catch trial (synthetic silence)
    std::uint32_t section{0};
    std::uint32_t startBar{0};
    std::uint32_t barCount{0};
    std::uint64_t startFrame{0};
    std::uint64_t endFrame{0};
    double gainDb{0.0};
    std::array<RoleWindowTruth, kRoleCount> roles{};
    std::string sideMidStatus{"NOT_RUN"};
    std::optional<double> sideMidDb{};
    bool sideIsZero{false};
    bool midIsZero{false};
    std::uint64_t clippedSamples{0};
    std::string melMidStatus{"NOT_RUN"};
    std::string melSideStatus{"NOT_RUN"};
    std::string groupId{};                 // v2: musical group (DIF-5e.0-02); empty in v1 (grouping by phrase)
    std::string superGroup{};              // v4: D-M2-64 super-group of the source phrase (t3SuperGroup); empty before v4
};

// What is delivered for one window: frames [start, end), included roles, gain and fades
struct WindowRender {
    std::uint64_t startFrame{0};
    std::uint64_t endFrame{0};
    std::array<bool, kRoleCount> include{true, true, true, true};
    double gainDb{0.0};
    double fadeS{0.010};
};

// Detector run once per role on the full stem (frozen profile), with the matching against the applied NoteOns
struct OnsetIndex {
    std::array<std::string, kRoleCount> status{};
    std::array<std::vector<double>, kRoleCount> referencesS{};
    std::array<std::vector<bool>, kRoleCount> referenceMatched{};
};
[[nodiscard]] OnsetIndex buildOnsetIndex(const PackSource& src, double toleranceS);

// Measures the truth of a delivered window and optionally returns its audio (interleaved stereo)
[[nodiscard]] WindowTruth measureWindow(const PackSource& src, const OnsetIndex& onsets, const WindowRender& w,
                                        const PresenceProfile& profile, std::vector<float>* audioOut = nullptr);

// Unit structure of one role under presence_stats_v2 (D-M2-64), from the sealed truth only (no answer): units
// (super-group, truth) over the blind windows except the catch trial, truth = signal Present. Checked before the
// session: at least kPackMinUnitsPerClass units per class and pMin <= kPackMaxPMin (E4 pre-registration §4).
inline constexpr std::size_t kPackMinUnitsPerClass = 4;
inline constexpr double kPackMaxPMin = 0.01;
struct PackRoleUnits {
    std::size_t units{0};
    std::size_t positiveUnits{0};
    std::size_t negativeUnits{0};
    std::size_t negativeUnitsRemovalOnly{0};   // declared confounder: negatives that exist only as removal clips
    double distinctAssignments{0.0};           // C(units, positive units)
    double pMin{1.0};                          // exact below 1000 assignments: 1 / C; otherwise 1 / (1 + 10000)
    bool ok{false};                            // enough units per class and pMin <= kPackMaxPMin
};

// Sealed truth of a pack, as read by the checker
struct TruthBundle {
    std::string packVersion{kEvaluationPackVersion};
    std::string sourceName{};
    std::uint64_t packSeed{0};
    std::string seedSha256{};
    bool defaultSeed{false};
    PresenceProfile profile{};
    PackConfig config{};
    std::string onsetProfileSha256{};
    std::vector<WindowTruth> blind{};
    std::vector<WindowTruth> diagnostic{};
    std::vector<WindowTruth> phrases{};    // blind excerpt of every phrase: presence calibration evidence
    bool alteredMaskNovel{false};          // altered item leaves a role set that no phrase has (AG-5d-03)
    // v2 only
    std::string groupingRule{};            // per_phrase_content_fingerprint or source_phrase_only
    std::size_t musicalGroups{0};
    std::size_t referenceGroups{0};
    double expectedPositiveNeff{0.0};      // one claim per (window, role), test and removal windows
    double expectedNegativeNeff{0.0};
    std::array<std::size_t, kRoleCount> removalsPerRole{};
    std::map<std::string, std::string> publicBlindFiles{};       // file name -> SHA-256
    std::map<std::string, std::string> publicDiagnosticFiles{};
    // v4 only
    std::optional<std::uint64_t> fixtureSeed{};
    std::string fixtureSeedSha256{};
    std::array<PackRoleUnits, kRoleCount> unitStructure{};
};
// Removal role of evaluation_pack_v4 (E4 bis): among the present roles of the clip, the minimum of the key (super-group
// already negative for the role, number of super-groups already negative, removals so far, role index)
[[nodiscard]] std::size_t chooseRemovalRoleV4(const std::vector<std::size_t>& presentRoles, const std::string& superGroup,
                                              const std::array<std::set<std::string>, kRoleCount>& negativeCoverage,
                                              const std::array<std::size_t, kRoleCount>& removals);
// Unit structure per role of a sealed truth (v4 super-groups; empty super-groups give no units)
[[nodiscard]] std::array<PackRoleUnits, kRoleCount> packUnitStructure(const TruthBundle& t);
[[nodiscard]] std::string truthToJson(const TruthBundle& t);
[[nodiscard]] std::optional<TruthBundle> truthFromJson(std::string_view json, std::string* error = nullptr);
// Commitment published in the blind pack instead of the seed: SHA-256("evaluation_pack_v1|selection_seed|" || S), the
// historical prefix kept by v1-v3
[[nodiscard]] std::string packSeedCommitment(std::uint64_t seed);
// Per-version commitment (AG-ADR-03): v1-v3 the historical one above; v4 and later "<pack version>|selection_seed|S"
[[nodiscard]] std::string packSeedCommitmentFor(const std::string& packVersion, std::uint64_t seed);
// Fixture seed commitment of v4: SHA-256("<pack version>|fixture_seed|" || S_f)
[[nodiscard]] std::string fixtureSeedCommitment(const std::string& packVersion, std::uint64_t seed);

struct PackBuild {
    bool ok{false};
    std::vector<std::string> errors{};
    std::map<std::string, std::vector<std::uint8_t>> publicBlind{};
    std::map<std::string, std::vector<std::uint8_t>> publicDiagnostic{};
    std::map<std::string, std::vector<std::uint8_t>> sealed{};
    TruthBundle truth{};
    std::size_t references{0};
    std::size_t phrasesMeasured{0};
};
// Deterministic for a given source, seed, configuration and profile
[[nodiscard]] PackBuild buildEvaluationPack(const PackSource& src, std::uint64_t packSeed, const PackConfig& cfg = {},
                                            const PresenceProfile& profile = presenceProfileV1());
[[nodiscard]] PackBuild buildEvaluationPackV2(const PackSource& src, std::uint64_t packSeed, const PackConfig& cfg = {},
                                              const PresenceProfile& profile = presenceProfileV1());
[[nodiscard]] PackBuild buildEvaluationPackV3(const PackSource& src, std::uint64_t packSeed, const PackConfig& cfg = {},
                                              const PresenceProfile& profile = presenceProfileV1());
[[nodiscard]] PackBuild buildEvaluationPackV4(const PackSource& src, std::uint64_t packSeed, const PackConfig& cfg = {},
                                              const PresenceProfile& profile = presenceProfileV1());
// Musical group of every phrase of a source: per-phrase content fingerprint of its plan, or "p<index>" when the
// source carries no plan (rule source_phrase_only, the v1 compatibility case). With a plan, a fingerprint that
// cannot be computed is an error (DIF-5e.2-03): an empty vector and the reason, never a group of its own that
// would count as independent. symbolic selects the symbolic per-phrase fingerprint (v3, ADR-0006 5e.3c).
[[nodiscard]] std::vector<std::string> sourcePhraseGroups(const PackSource& src, std::string* rule = nullptr,
                                                          std::string* error = nullptr, bool symbolic = false);

// 16-bit PCM stereo WAV with only the RIFF, fmt and data chunks (same quantization as writeWavStereo16)
[[nodiscard]] std::vector<std::uint8_t> encodeWavStereo16(std::span<const float> interleaved, std::uint32_t sampleRate);

// ---- claims_v0 checker ----

struct ClaimOutcome {
    std::size_t index{0};
    std::string windowId{};
    std::string method{};
    std::string predicate{};
    std::string outcome{};   // supported, compatible, contradicted, not_attributable, inadmissible, unverifiable, abstained
    std::string reason{};
};

struct ProportionCi {
    std::size_t successes{0};
    std::size_t trials{0};
    double value{std::numeric_limits<double>::quiet_NaN()};
    double low{std::numeric_limits<double>::quiet_NaN()};
    double high{std::numeric_limits<double>::quiet_NaN()};
};
// Wilson score interval, z = 1.96 (95 %)
[[nodiscard]] ProportionCi wilsonInterval(std::size_t successes, std::size_t trials) noexcept;

// D-M2-54 D1: abstained + omitted pairs allowed per class: floor(expected / 10)
inline constexpr std::size_t kAbstentionQuotaDivisor = 10;
// Seed of the presence_stats_v2 permutations in the checker (E5 pre-registration §2)
inline constexpr std::uint64_t kPresenceV2CheckSeed = 20261203ULL;

struct CheckReport {
    bool checked{false};
    std::string error{};
    std::string packMode{};
    bool resultAdmissible{false};
    std::vector<std::string> inadmissibleReasons{};
    bool blindQualified{false};
    std::vector<std::string> blindNotQualifiedReasons{};
    std::vector<ClaimOutcome> claims{};
    std::map<std::string, std::size_t> outcomeCounts{};
    // Controls (D-M2-15, 5d precisions)
    bool catchTrialFailed{false};
    std::size_t alteredPlanFollowing{0};   // true claims on the removed role of an altered item
    std::size_t duplicatePairsCompared{0};
    std::size_t duplicatePairsAgreeing{0};
    std::size_t duplicateWindows{0};       // D: consistency control, not an independent observation
    // role_signal_present against the measured truth (presence_stats_v1, 5e-09): perceptual claims only, test,
    // altered and removal windows (duplicate and catch excluded), musical groups as the unit
    std::string presenceStatus{"NOT_RUN"}; // MEASURED, INSUFFICIENT_DATA, DESCRIPTIVE_ONLY, NOT_RUN, EXCLUDED_BY_CATCH_RULE, ABSTENTION_EXCESS
    std::string groupingRule{};
    PresenceStats presence{};
    std::size_t presenceAbstained{0};      // role_signal_present abstentions, counted apart
    std::size_t presenceOmitted{0};        // measurable roles of the presence sample never claimed (CACP-01)
    // D-M2-54 D1: measurable (window, role) pairs of the sample per class; abstained + omitted above
    // floor(10 %) of a class void the primary statistics (ABSTENTION_EXCESS)
    std::size_t presenceExpectedPositives{0};
    std::size_t presenceExpectedNegatives{0};
    bool abstentionExcess{false};
    PresenceStats worstCasePresence{};     // abstentions and omissions counted as errors
    // D-M2-54 D3: measurable roles of the duplicate windows, and those without an answer in both windows
    std::size_t duplicatePairsExpected{0};
    std::size_t duplicatePairsNotCompared{0};
    double worstCasePositiveRate{std::numeric_limits<double>::quiet_NaN()};   // abstentions counted as errors
    double worstCaseNegativeRate{std::numeric_limits<double>::quiet_NaN()};
    // presence_stats_v2 (D-M2-64), evaluation_pack_v4 only: units (super-group, role, truth), per-role permutation
    std::optional<PresenceStatsV2> presenceV2{};
    std::size_t presenceV2Observations{0};

    [[nodiscard]] std::string toJson() const;
};

// sealedFileHashes: SHA-256 of the sealed files, so that a result declaring one of them is inadmissible
[[nodiscard]] CheckReport checkEvaluation(const TruthBundle& truth, std::string_view resultJson,
                                          const std::vector<std::string>& sealedFileHashes);

// ---- scenario ----

struct EvaluationPackRun {
    std::string scenario{kEvaluationPackVersion};
    bool ok{false};
    std::string status{"NOT_RUN"};
    std::vector<std::string> errors{};
    std::uint64_t packSeed{0};
    bool defaultSeed{false};
    std::string captureInvalid{};
    std::size_t blindWindows{0};
    std::size_t diagnosticWindows{0};
    std::size_t references{0};
    std::size_t publicBlindFiles{0};
    std::size_t publicDiagnosticFiles{0};
    bool repeatIdentical{false};
    std::string publicBlindDir{};
    std::string publicDiagnosticDir{};
    std::string sealedDir{};
    std::string manifestFilePath{};
    bool manifestWriteSuccess{false};
    // v2 only: counts, never the key
    std::string groupingRule{};
    std::size_t musicalGroups{0};
    std::size_t referenceGroups{0};
    double expectedPositiveNeff{0.0};
    double expectedNegativeNeff{0.0};
    // v4 only: generator checks (E4 pre-registration §4) and the unit structure (counts and pMin, never the key)
    std::string fixtureSeedCommitment{};
    std::size_t t3Phrases{0};
    std::size_t t3RejectedPhrases{0};
    float maxGainReductionDb{0.0f};
    std::uint64_t voiceDropCount{0};
    std::array<PackRoleUnits, kRoleCount> unitStructure{};
    bool structureOk{false};
    std::vector<std::string> notes{};   // non-fatal: e.g. a .previous directory that could not be removed

    [[nodiscard]] std::string toJson() const;
};

// Output directory isolation (DIF-5d-01): empty when public_blind, public_diagnostic and sealed are pairwise
// disjoint (no equality, no ancestor/descendant relation, symbolic links resolved) and sealed is neither inside
// nor an ancestor of the public root; otherwise the reason. Checked before any render or write.
[[nodiscard]] std::string validatePackDirectories(const std::string& publicBlind, const std::string& publicDiagnostic,
                                                  const std::string& sealed, const std::string& publicRoot);
// Writes one pack directory: refuses a symbolic link, a non-directory, or an existing non-empty directory that
// is not an intact directory of the same pack version written by this generator (DIF-5d-R2-01, DIF-5e.2-01: the
// version is read from the pack.json or evaluation_truth.json being written); replaces only the files it listed;
// then verifies that the directory holds exactly the built files with their hashes. Empty on success.
[[nodiscard]] std::string writePackDirectory(const std::string& dir, const std::map<std::string, std::vector<std::uint8_t>>& files);

// Staged write of the directories of one pack (OSS-5e.2-R2-01): every directory is first written and verified in
// "<dir>.staging"; only when all are staged, each existing "<dir>" becomes "<dir>.previous" and the staging becomes
// "<dir>"; a failure undoes the swaps already made, so the directories are all old or all new; finally the
// .previous directories are removed (a failure there is only a note). A leftover .staging or .previous is replaced
// only when it is an intact directory of the same pack version written by this generator. injectFailureAt (tests):
// k in [0, n) fails the staging of target k, k in [n, 2n) fails the swap of target k - n; -1 = no fault.
struct PackDirectoryTarget {
    std::string dir;
    const std::map<std::string, std::vector<std::uint8_t>>* files{nullptr};
};
[[nodiscard]] std::string writePackDirectoriesStaged(const std::vector<PackDirectoryTarget>& targets, std::vector<std::string>* notes = nullptr,
                                                     int injectFailureAt = -1);

// Renders fixture_probe_v1 (seed 1337) with stems, builds the pack, writes public_blind/ and
// public_diagnostic/ under publicRoot and the sealed part under sealedDir (outside artifacts/cacp by default),
// then renders and builds again and checks that every file hash is identical.
[[nodiscard]] EvaluationPackRun runEvaluationPackV1(const std::string& publicRoot, const std::string& sealedDir,
                                                    std::uint64_t packSeed);
[[nodiscard]] EvaluationPackRun runEvaluationPackV2(const std::string& publicRoot, const std::string& sealedDir,
                                                    std::uint64_t packSeed);
[[nodiscard]] EvaluationPackRun runEvaluationPackV3(const std::string& publicRoot, const std::string& sealedDir,
                                                    std::uint64_t packSeed);
// v4: the fixture of fixtureSeed with its drawn variant and melody 1 (E4); every generator check of the
// pre-registration §4 must pass for GENERATED
[[nodiscard]] EvaluationPackRun runEvaluationPackV4(const std::string& publicRoot, const std::string& sealedDir,
                                                    std::uint64_t packSeed, std::uint64_t fixtureSeed);

// Reads the sealed truth (verified against sealed/SHA256SUMS) and a result file, checks it, writes the report
[[nodiscard]] CheckReport runEvaluationCheck(const std::string& resultPath, const std::string& sealedDir,
                                             const std::string& reportPath);

} // namespace cymatica::cacp
