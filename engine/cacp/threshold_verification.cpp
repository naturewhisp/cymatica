#include "threshold_verification.h"

#include "acao02_calibration.h"
#include "audio_probe.h"
#include "music_planner.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <vector>

namespace cymatica::cacp {

using nlohmann::json;

namespace {

constexpr std::uint64_t kFirstSeed = 1;
constexpr std::uint64_t kLastSeed = 64;
constexpr std::size_t kMaxInvalidSeeds = 6;             // 10 % of 64, rounded down
constexpr std::size_t kCaptureFrames = 8'900'000;       // as acao02_v1
constexpr std::uint32_t kTwoMsReleaseFrames = 96;       // 2 ms at 48 kHz: the de-click, Trama as before D-M2-59

struct Thresholds {
    double recall;
    double precision;
    double precisionExclReleases;
};
// H-01 (M2.4 calibration §3.5) and H-02 (0.95 in every role), declared in the pre-registration §4
constexpr std::array<Thresholds, kRoleCount> kThresholds{{{0.90, 0.95, 0.95}, {0.75, 0.50, 0.95}, {0.70, 0.40, 0.95}, {0.90, 0.45, 0.95}}};

json variantJson(const audio::FixtureVariant& v) {
    return {{"a_trama_entry", v.aTramaEntry}, {"b_displacement_start", v.bDisplacementStart}, {"a_prime_kick_rest", v.aPrimeKickRest},
            {"aura_motif_a", v.auraMotifA}, {"aura_motif_b", v.auraMotifB}, {"b_harmony", v.bHarmony}, {"melody", v.melody}};
}

json roleJson(const RoleSetEvaluation& e) {
    return {{"status", e.status}, {"references", e.references}, {"detections", e.detections}, {"recall50", e.recall50},
            {"precision50", e.precision50}, {"precision_excl_releases", e.precisionExclReleases},
            {"release_detections", e.releaseDetections}, {"err_median_ms", e.errMedianMs}};
}

struct Render {
    CaptureCheck check{};
    std::array<RoleSetEvaluation, kRoleCount> roles{};
    std::string invalidReason{};
};

Render renderSeed(std::uint64_t seed, const audio::FixtureVariant& v, std::uint32_t releaseOverride, StemCapture& cap,
                  const std::array<RoleOnsetProfile, kRoleCount>& profile, const std::string& outputDir) {
    Render r;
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

double median(std::vector<double> v) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const std::size_t n = v.size();
    return (n % 2 == 1) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

// Summary of one measure of one role over a subset of valid seeds
json summary(const std::vector<double>& values, double threshold) {
    if (values.empty()) return {{"seeds", 0}};
    const auto passing = static_cast<std::size_t>(std::count_if(values.begin(), values.end(), [&](double x) { return x >= threshold; }));
    return {{"seeds", values.size()}, {"threshold", threshold}, {"passing", passing},
            {"share", static_cast<double>(passing) / static_cast<double>(values.size())},
            {"holds", passing == values.size()}, {"min", *std::min_element(values.begin(), values.end())}, {"median", median(values)}};
}

} // namespace

std::string runThresholdVerificationV1(const std::string& outputDir) {
    const auto frozen = frozenStemProfileV2();
    if (!frozen) return {};
    json out{{"scenario", "threshold_verification_v1"},
             {"preregistration", "docs/research/M2_5_5_E3_Threshold_Verification_Preregistration.md"},
             {"profile", frozen->version},
             {"profile_sha256", stemProfileSha256(frozen->roles)},
             {"seeds_first", kFirstSeed},
             {"seeds_last", kLastSeed},
             {"golden_pcm", "NOT_APPLICABLE"}};
    StemCapture cap(kCaptureFrames);
    json seeds = json::array();
    std::array<std::size_t, audio::kVariantMelodyCount> melodyCount{};
    std::array<std::size_t, audio::kVariantBHarmonyCount> harmonyCount{};
    std::size_t invalid = 0;
    std::size_t tramaCompared = 0;
    std::size_t tramaHigher = 0;
    std::vector<double> tramaDiffs;
    // values[role][measure][melody + 1]: index 0 = every melody, 1 = melody 0, 2 = melody 1
    std::array<std::array<std::array<std::vector<double>, 3>, 3>, kRoleCount> values{};
    for (std::uint64_t seed = kFirstSeed; seed <= kLastSeed; ++seed) {
        const audio::FixtureVariant v = audio::MusicPlanner::drawFixtureVariant(seed, audio::kPlannerPolicyVersion);
        ++melodyCount[std::min<std::size_t>(v.melody, melodyCount.size() - 1)];
        ++harmonyCount[std::min<std::size_t>(v.bHarmony, harmonyCount.size() - 1)];
        const Render prod = renderSeed(seed, v, 0, cap, frozen->roles, outputDir);
        const Render twoMs = renderSeed(seed, v, kTwoMsReleaseFrames, cap, frozen->roles, outputDir);
        json s{{"seed", seed}, {"variant", variantJson(v)}, {"valid", prod.invalidReason.empty()}};
        if (!prod.invalidReason.empty()) {
            ++invalid;
            s["invalid_reason"] = prod.invalidReason;
        } else {
            json roles = json::object();
            for (std::size_t role = 0; role < kRoleCount; ++role) {
                const auto& e = prod.roles[role];
                roles[kRoleNames[role]] = roleJson(e);
                if (e.status != "MEASURED") continue;
                const std::array<double, 3> m{e.recall50, e.precision50, e.precisionExclReleases};
                for (std::size_t k = 0; k < 3; ++k) {
                    values[role][k][0].push_back(m[k]);
                    values[role][k][v.melody == 0 ? 1 : 2].push_back(m[k]);
                }
            }
            s["roles"] = roles;
        }
        // V3, second clause: Trama precision on all detections, 80 ms (production) against 2 ms
        const std::size_t t = static_cast<std::size_t>(audio::MusicRole::Trama);
        if (prod.invalidReason.empty() && twoMs.invalidReason.empty() && prod.roles[t].status == "MEASURED" &&
            twoMs.roles[t].status == "MEASURED") {
            const double d = prod.roles[t].precision50 - twoMs.roles[t].precision50;
            s["trama_2ms"] = roleJson(twoMs.roles[t]);
            s["trama_precision_80_minus_2ms"] = d;
            ++tramaCompared;
            tramaHigher += d > 0.0 ? 1 : 0;
            tramaDiffs.push_back(d);
        } else {
            s["trama_2ms_invalid_reason"] = twoMs.invalidReason;
        }
        seeds.push_back(s);
    }
    out["seeds"] = seeds;
    out["melody_counts"] = melodyCount;
    out["b_harmony_counts"] = harmonyCount;
    out["invalid_seeds"] = invalid;

    static constexpr std::array<const char*, 3> kMeasure{"recall50", "precision50", "precision_excl_releases"};
    static constexpr std::array<const char*, 3> kSubset{"all", "melody0", "melody1"};
    json perRole = json::object();
    std::array<std::array<bool, 3>, kRoleCount> holds{};
    for (std::size_t role = 0; role < kRoleCount; ++role) {
        const std::array<double, 3> th{kThresholds[role].recall, kThresholds[role].precision, kThresholds[role].precisionExclReleases};
        json r = json::object();
        for (std::size_t k = 0; k < 3; ++k) {
            json m = json::object();
            for (std::size_t sub = 0; sub < 3; ++sub) m[kSubset[sub]] = summary(values[role][k][sub], th[k]);
            holds[role][k] = !values[role][k][0].empty() && m["all"]["holds"].get<bool>();
            r[kMeasure[k]] = m;
        }
        perRole[kRoleNames[role]] = r;
    }
    out["per_role"] = perRole;
    out["trama_release_comparison"] = {{"seeds", tramaCompared}, {"higher_at_80ms", tramaHigher},
                                       {"median_difference", median(tramaDiffs)},
                                       {"min_difference", tramaDiffs.empty() ? 0.0 : *std::min_element(tramaDiffs.begin(), tramaDiffs.end())}};
    // Predictions of the pre-registration §6, read as written (V3 second clause: higher on every compared seed)
    const bool v3b = tramaCompared > 0 && tramaHigher == tramaCompared;
    bool v5 = true;
    for (std::size_t role = 0; role < kRoleCount; ++role) v5 = v5 && holds[role][2];
    out["predictions"] = {{"V1", holds[0][0] && holds[0][1]},
                          {"V2", holds[1][0] && holds[1][1]},
                          {"V3", holds[2][0] && holds[2][1] && v3b},
                          {"V3_thresholds", holds[2][0] && holds[2][1]},
                          {"V3_release", v3b},
                          {"V4", holds[3][0] && holds[3][1]},
                          {"V5", v5},
                          {"V6", invalid == 0}};
    out["status"] = invalid > kMaxInvalidSeeds ? "INCONCLUSIVE" : "MEASURED";
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(outputDir, ec);
    std::ofstream f(fs::path(outputDir) / "threshold_verification_v1_manifest.json");
    f << out.dump(2);
    f.close();
    return f.good() ? out.dump(2) : std::string{};
}

} // namespace cymatica::cacp
