#include "acao02_thresholds.h"

#include "audio_probe.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

namespace cymatica::cacp {

using nlohmann::json;

namespace {

constexpr std::uint64_t kReferenceSeed = 1337;
constexpr std::size_t kCaptureFrames = 8'900'000;   // as acao02_v1 and threshold_verification_v1

// A non-finite measure (NaN or infinity) never meets a threshold: fail closed (DIF-M256-05)
bool meets(double measure, double threshold) {
    return std::isfinite(measure) && measure >= threshold;
}

} // namespace

ThresholdVerdict acao02ThresholdVerdict(const std::array<RoleSetEvaluation, kRoleCount>& roles,
                                        const std::array<RatifiedThresholds, kRoleCount>& t) {
    ThresholdVerdict v;
    bool anyFail = false, allPass = true;
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        auto& out = v.roles[r];
        if (roles[r].status != "MEASURED") {
            out.status = "NOT_MEASURED";
            allPass = false;
            continue;
        }
        out.recallOk = meets(roles[r].recall50, t[r].recall);
        out.precisionOk = meets(roles[r].precision50, t[r].precision);
        out.precisionExclReleasesOk = meets(roles[r].precisionExclReleases, t[r].precisionExclReleases);
        const bool ok = out.recallOk && out.precisionOk && out.precisionExclReleasesOk;
        out.status = ok ? "PASS" : "FAIL";
        anyFail = anyFail || !ok;
        allPass = allPass && ok;
    }
    v.status = anyFail ? "FAIL" : (allPass ? "PASS" : "INCONCLUSIVE");
    return v;
}

FixtureStemEvaluation evaluateFixtureStems(std::uint64_t seed, const audio::FixtureVariant& v, std::uint32_t releaseOverride,
                                           StemCapture& cap, const std::array<RoleOnsetProfile, kRoleCount>& profile,
                                           const std::string& outputDir) {
    FixtureStemEvaluation r;
    cap.reset();
    std::vector<AppliedEventRecord> applied;
    std::uint64_t appliedOverflow = 0;
    audio::ProbeAnalysisCapture pc{};
    pc.fixtureSeed = seed;
    pc.fixtureVariant = v;
    pc.stems = cap.sink();
    pc.applied = &applied;
    pc.appliedOverflow = &appliedOverflow;
    pc.noteReleaseFrames = releaseOverride;
    const auto probe = audio::runFixtureProbeV1Offline(outputDir, false, audio::FixtureInjectedFault::None, &pc);
    r.check = stemProbeCaptureCheck(probe.passed, probe.failureReason, probe.requestedSampleFrames, cap, appliedOverflow);
    r.invalidReason = captureInvalidReason(r.check);
    if (!r.invalidReason.empty()) return r;
    r.roles = evaluateStemCapture(cap, applied, profile);
    for (std::size_t role = 0; role < kRoleCount; ++role) {
        const std::string why = roleAnalysisInvalidReason(r.roles[role]);
        if (!why.empty()) r.invalidReason += std::string(kRoleNames[role]) + ": " + why + "; ";
    }
    return r;
}

std::string Acao02ThresholdCheck::toJson() const {
    json roles = json::object();
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        const auto& e = evaluation.roles[r];
        const auto& t = kAcao02ThresholdsCp5[r];
        const auto& d = verdict.roles[r];
        roles[kRoleNames[r]] = {{"status", d.status},
                                {"analysis_status", e.status},
                                {"recall50", e.recall50}, {"recall_threshold", t.recall}, {"recall_ok", d.recallOk},
                                {"precision50", e.precision50}, {"precision_threshold", t.precision}, {"precision_ok", d.precisionOk},
                                {"precision_excl_releases", e.precisionExclReleases},
                                {"precision_excl_releases_threshold", t.precisionExclReleases},
                                {"precision_excl_releases_ok", d.precisionExclReleasesOk},
                                {"references", e.references}, {"detections", e.detections}, {"release_detections", e.releaseDetections}};
    }
    json j{{"scenario", "acao02_threshold_check_v1"},
           {"build_id", CYMATICA_BUILD_ID},   // M3.0a: the limit declared in the M2.5.6 quality dossier
           {"decision", "ADR-0010 D-M2-65, D-M2-66, D-M2-68"},
           {"seed", seed},
           {"configuration", configuration},
           {"variant", {{"a_trama_entry", variant.aTramaEntry}, {"b_displacement_start", variant.bDisplacementStart},
                        {"a_prime_kick_rest", variant.aPrimeKickRest}, {"aura_motif_a", variant.auraMotifA},
                        {"aura_motif_b", variant.auraMotifB}, {"b_harmony", variant.bHarmony}, {"melody", variant.melody}}},
           {"profile", "stem_onset_profile_v2"},
           {"profile_sha256", profileSha256},
           {"tolerance_ms", 50},
           {"capture_valid", evaluation.invalidReason.empty()},
           {"invalid_reason", evaluation.invalidReason},
           {"status", verdict.status},
           {"roles", roles}};
    return j.dump(2);
}

Acao02ThresholdCheck runAcao02ThresholdCheckV1(std::optional<std::uint64_t> seed, const std::string& outputDir) {
    Acao02ThresholdCheck c;
    if (seed) {
        c.seed = *seed;
        c.variant = audio::MusicPlanner::drawFixtureVariant(*seed, audio::kPlannerPolicyVersion);
        c.variant.melody = 1;   // D-M2-68: the configuration of evaluation_pack_v4
        c.configuration = "drawn variant, melody = 1 (evaluation_pack_v4, D-M2-68)";
    } else {
        c.seed = kReferenceSeed;
        c.variant = audio::kFixtureReferenceVariant;
        c.configuration = "seed 1337, reference variant (frozen content, D-M2-61)";
    }
    const auto frozen = frozenStemProfileV2();
    if (!frozen) {
        c.evaluation.invalidReason = "stem_onset_profile_v2 not frozen";
        c.verdict.status = "INCONCLUSIVE";
    } else {
        c.profileSha256 = stemProfileSha256(frozen->roles);
        StemCapture cap(kCaptureFrames);
        c.evaluation = evaluateFixtureStems(c.seed, c.variant, 0, cap, frozen->roles, outputDir);
        c.verdict = c.evaluation.invalidReason.empty() ? acao02ThresholdVerdict(c.evaluation.roles) : ThresholdVerdict{"INCONCLUSIVE", {}};
    }
    std::error_code ec;
    std::filesystem::create_directories(outputDir, ec);
    c.manifestFilePath = (std::filesystem::path(outputDir) / ("acao02_threshold_check_v1_" + std::to_string(c.seed) + "_manifest.json")).string();
    std::ofstream out(c.manifestFilePath, std::ios::binary);
    out << c.toJson() << '\n';
    c.manifestWriteSuccess = out.good();
    return c;
}

} // namespace cymatica::cacp
