#pragma once

#include "acao02_calibration.h"
#include "music_planner.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace cymatica::cacp {

// Thresholds of AC-AO-02 ratified at CP-5 (ADR-0010): D-M2-65 (H-01, recall and raw precision at +-50 ms) and
// D-M2-66 (H-02, precision without the release detections), profile stem_onset_profile_v2. A value equal to the
// threshold passes.
struct RatifiedThresholds {
    double recall;
    double precision;
    double precisionExclReleases;
};
inline constexpr std::array<RatifiedThresholds, kRoleCount> kAcao02ThresholdsCp5{{
    {0.90, 0.95, 0.95},   // Pulso
    {0.75, 0.50, 0.95},   // Corpo
    {0.90, 0.95, 0.95},   // Trama (D-M2-65: the stricter M2.4-rule value)
    {0.90, 0.45, 0.95},   // Vettore
}};

struct RoleThresholdVerdict {
    std::string status{"NOT_MEASURED"};   // PASS, FAIL, or NOT_MEASURED when the role analysis is not MEASURED
    bool recallOk{false};
    bool precisionOk{false};
    bool precisionExclReleasesOk{false};
};
struct ThresholdVerdict {
    std::string status{"NOT_RUN"};        // PASS only when every role PASSes; FAIL when one FAILs; else INCONCLUSIVE
    std::array<RoleThresholdVerdict, kRoleCount> roles{};
};
// Pure: the verdict of D-M2-68 from the per-role evaluation
[[nodiscard]] ThresholdVerdict acao02ThresholdVerdict(const std::array<RoleSetEvaluation, kRoleCount>& roles,
                                                      const std::array<RatifiedThresholds, kRoleCount>& t = kAcao02ThresholdsCp5);

// One fixture render with stems, evaluated with a profile: the code shared by threshold_verification_v1 (E3) and
// acao02_threshold_check_v1. releaseOverride 0 = production releases.
struct FixtureStemEvaluation {
    CaptureCheck check{};
    std::array<RoleSetEvaluation, kRoleCount> roles{};
    std::string invalidReason{};   // empty when the capture and every role analysis are valid
};
[[nodiscard]] FixtureStemEvaluation evaluateFixtureStems(std::uint64_t seed, const audio::FixtureVariant& v, std::uint32_t releaseOverride,
                                                         StemCapture& cap, const std::array<RoleOnsetProfile, kRoleCount>& profile,
                                                         const std::string& outputDir);

// Scenario acao02_threshold_check_v1 (ADR-0010 D-M2-68): the fixture of a seed and variant, production releases,
// stem_onset_profile_v2, verdict against the ratified thresholds. Without a seed: seed 1337 with the reference
// variant (the frozen content, full_m2_suite). With a seed: the variant drawn from it with melody = 1, the
// configuration of evaluation_pack_v4 (E4). Writes <outputDir>/acao02_threshold_check_v1_<seed>_manifest.json.
struct Acao02ThresholdCheck {
    std::uint64_t seed{0};
    audio::FixtureVariant variant{};
    std::string configuration{};
    std::string profileSha256{};
    FixtureStemEvaluation evaluation{};
    ThresholdVerdict verdict{};
    std::string manifestFilePath{};
    bool manifestWriteSuccess{false};
    [[nodiscard]] std::string toJson() const;
};
[[nodiscard]] Acao02ThresholdCheck runAcao02ThresholdCheckV1(std::optional<std::uint64_t> seed, const std::string& outputDir = "artifacts/cacp");

} // namespace cymatica::cacp
