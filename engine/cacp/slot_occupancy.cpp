#include "slot_occupancy.h"

#include "audio_probe.h"
#include "diversity.h"
#include "event_chain_log.h"
#include "music_planner.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <vector>

namespace cymatica::cacp {

using nlohmann::json;

namespace {

constexpr std::uint64_t kSeed = 1337;
constexpr std::uint32_t kRelease80MsFrames = 3840; // 80 ms at 48 kHz, H-03 of CP-4 applied to every note (C4)
using SlotCounts = std::array<std::uint32_t, 8>;

struct CaseRun {
    SlotCounts slots{};
    std::uint32_t tramaReleaseCuts{0};   // CP-4 K1, C8
    std::uint32_t tramaVoiceDrops{0};
    bool probePassed{false};
    bool crossCheck{false};
    std::string golden{};
    std::string failure{};
};

CaseRun runOne(const std::string& outputDir, std::uint64_t seed, std::optional<audio::FixtureVariant> variant,
               std::uint32_t releaseFrames) {
    audio::VoiceConfounders conf{};
    std::vector<audio::AppliedEventRecord> applied;
    std::uint64_t overflow = 0;
    audio::ProbeAnalysisCapture pc{};
    pc.fixtureSeed = seed;
    pc.fixtureVariant = variant;
    pc.noteReleaseFrames = releaseFrames;
    pc.confounders = &conf;
    pc.applied = &applied;
    pc.appliedOverflow = &overflow;
    const auto probe = audio::runFixtureProbeV1Offline(outputDir, false, audio::FixtureInjectedFault::None, &pc);
    CaseRun r;
    r.slots = conf.slotNoteOns;
    r.tramaReleaseCuts = conf.roleReleaseCuts[2];
    r.tramaVoiceDrops = conf.roleVoiceDrops[2];
    r.probePassed = probe.passed;
    r.golden = probe.goldenPcmStatus;
    r.failure = probe.failureReason;
    SlotCounts fromLog{};
    for (const auto& a : applied) {
        if (a.id.type == audio::AudioEventType::NoteOn && a.disposition == audio::EventDisposition::Applied && a.slot >= 0 &&
            a.slot < static_cast<std::int16_t>(fromLog.size())) {
            ++fromLog[static_cast<std::size_t>(a.slot)];
        }
    }
    r.crossCheck = overflow == 0 && fromLog == conf.slotNoteOns;
    return r;
}

json variantJson(const audio::FixtureVariant& v) {
    return {{"a_trama_entry", v.aTramaEntry}, {"b_displacement_start", v.bDisplacementStart}, {"a_prime_kick_rest", v.aPrimeKickRest},
            {"aura_motif_a", v.auraMotifA}, {"aura_motif_b", v.auraMotifB}, {"b_harmony", v.bHarmony}, {"melody", v.melody}};
}

} // namespace

std::string runSlotOccupancyV1(const std::string& outputDir) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(outputDir) / "slot_occupancy_v1";
    std::error_code ec;
    fs::create_directories(dir, ec);
    json out{{"scenario", "slot_occupancy_v1"},
             {"preregistration", "docs/research/M2_5_CP3_Slot_Occupancy_Preregistration.md"},
             {"cases", json::object()},
             {"reasons", json::array()}};
    bool allOk = true;
    const auto record = [&](const std::string& group, json item, const CaseRun& r) {
        item["slot_note_ons"] = r.slots;
        item["probe_passed"] = r.probePassed;
        item["cross_check"] = r.crossCheck;
        item["golden_pcm_status"] = r.golden;
        if (!r.probePassed) item["failure"] = r.failure;
        if (!r.probePassed || !r.crossCheck) allOk = false;
        out["cases"][group].push_back(std::move(item));
    };
    std::array<SlotCounts, 4> maxPerCase{}; // C1..C4: maximum NoteOns per slot over the runs of the case
    const auto keepMax = [&](std::size_t c, const SlotCounts& s) {
        for (std::size_t i = 0; i < s.size(); ++i) maxPerCase[c][i] = (std::max)(maxPerCase[c][i], s[i]);
    };

    // C1: reference fixture, twice (repeat identical) and the golden PCM unchanged by the counter
    const CaseRun c1 = runOne(outputDir, kSeed, std::nullopt, 0);
    const CaseRun c1b = runOne(outputDir, kSeed, std::nullopt, 0);
    record("C1", {{"seed", kSeed}, {"run", 1}}, c1);
    record("C1", {{"seed", kSeed}, {"run", 2}}, c1b);
    keepMax(0, c1.slots);
    keepMax(0, c1b.slots);
    const bool repeat = c1.slots == c1b.slots;
    if (!repeat) out["reasons"].push_back("C1: repeat differs");
    if (c1.golden != "PASS") out["reasons"].push_back("C1: golden PCM " + c1.golden);

    // C2: every combination of fixture-variants-v1 at seed 1337
    for (const auto trama : audio::kVariantTramaEntries) {
        for (const auto disp : audio::kVariantDisplacementStarts) {
            for (const auto rest : audio::kVariantKickRests) {
                for (const bool auraA : {false, true}) {
                    for (const bool auraB : {false, true}) {
                        for (std::uint8_t h = 0; h < audio::kVariantBHarmonyCount; ++h) {
                            audio::FixtureVariant v{};
                            v.aTramaEntry = trama;
                            v.bDisplacementStart = disp;
                            v.aPrimeKickRest = rest;
                            v.auraMotifA = auraA;
                            v.auraMotifB = auraB;
                            v.bHarmony = h;
                            const CaseRun r = runOne(outputDir, kSeed, v, 0);
                            record("C2", {{"seed", kSeed}, {"variant", variantJson(v)}}, r);
                            keepMax(1, r.slots);
                        }
                    }
                }
            }
        }
    }

    // C3: seeds of the diversity scenario with the drawn variant
    for (std::uint64_t s = kDiversitySeedFirst; s <= kDiversitySeedLast; ++s) {
        const auto v = audio::MusicPlanner::drawFixtureVariant(s, audio::kPlannerPolicyVersion);
        const CaseRun r = runOne(outputDir, s, v, 0);
        record("C3", {{"seed", s}, {"variant", variantJson(v)}}, r);
        keepMax(2, r.slots);
    }

    // C4: reference fixture with an 80 ms release on every ordinary NoteOff
    const CaseRun c4 = runOne(outputDir, kSeed, std::nullopt, kRelease80MsFrames);
    record("C4", {{"seed", kSeed}, {"release_frames", kRelease80MsFrames}}, c4);
    keepMax(3, c4.slots);

    if (!allOk) out["reasons"].push_back("a probe failed or a cross-check differs");
    json maxJson = json::object();
    const std::array<const char*, 4> names{"C1", "C2", "C3", "C4"};
    for (std::size_t c = 0; c < names.size(); ++c) maxJson[names[c]] = maxPerCase[c];
    out["max_per_slot"] = maxJson;
    out["c1_repeat_identical"] = repeat;
    out["predictions"] = {{"P1_slot1_zero_C1_C4", maxPerCase[0][1] == 0 && maxPerCase[1][1] == 0 && maxPerCase[2][1] == 0 && maxPerCase[3][1] == 0},
                          {"P2_slot5_used_C1", maxPerCase[0][5] > 0},
                          {"P3_slot5_C4_ge_C1", c4.slots[5] >= c1.slots[5]},
                          {"note", "P1 also needs C5 (warped_plan_render_v1 manifest)"}};
    out["status"] = out["reasons"].empty() ? "MEASURED" : "INCONCLUSIVE";
    std::ofstream f(dir / "slot_occupancy_v1_manifest.json");
    f << out.dump(2);
    f.close();
    return f.good() ? out.dump(2) : std::string{};
}


// CP-4 K1, control C8 (docs/research/M2_5_CP4_H03_Repeat_Preregistration.md §4): Trama release cuts and voice drops with
// an 80 ms release on every ordinary NoteOff (the bass keeps 2 ms), on the 768 combinations of fixture-variants-v1 at
// seed 1337, on seeds 1-64 with the drawn variant and on seeds 1-64 with the melody swapped. 80 ms is the top of the
// H-03 grid: cuts and drops can only grow with the release, so zero at 80 ms covers every smaller candidate.
std::string runReleaseVariantsV1(const std::string& outputDir) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(outputDir) / "release_variants_v1";
    std::error_code ec;
    fs::create_directories(dir, ec);
    json out{{"scenario", "release_variants_v1"},
             {"preregistration", "docs/research/M2_5_CP4_H03_Repeat_Preregistration.md"},
             {"release_frames", kRelease80MsFrames},
             {"reasons", json::array()}};
    std::size_t renders = 0, failed = 0, cuts = 0, drops = 0;
    json worst = json::array();
    const auto take = [&](const std::string& group, std::uint64_t seed, const audio::FixtureVariant& v) {
        const CaseRun r = runOne(outputDir, seed, v, kRelease80MsFrames);
        ++renders;
        if (!r.probePassed) ++failed;
        cuts += r.tramaReleaseCuts;
        drops += r.tramaVoiceDrops;
        if (r.tramaReleaseCuts > 0 || r.tramaVoiceDrops > 0 || !r.probePassed) {
            worst.push_back({{"group", group}, {"seed", seed}, {"variant", variantJson(v)}, {"trama_release_cuts", r.tramaReleaseCuts},
                             {"trama_voice_drops", r.tramaVoiceDrops}, {"probe_passed", r.probePassed}});
        }
    };
    for (const auto trama : audio::kVariantTramaEntries) {
        for (const auto disp : audio::kVariantDisplacementStarts) {
            for (const auto rest : audio::kVariantKickRests) {
                for (const bool auraA : {false, true}) {
                    for (const bool auraB : {false, true}) {
                        for (std::uint8_t h = 0; h < audio::kVariantBHarmonyCount; ++h) {
                            audio::FixtureVariant v{};
                            v.aTramaEntry = trama;
                            v.bDisplacementStart = disp;
                            v.aPrimeKickRest = rest;
                            v.auraMotifA = auraA;
                            v.auraMotifB = auraB;
                            v.bHarmony = h;
                            take("variants", kSeed, v);
                        }
                    }
                }
            }
        }
    }
    for (std::uint64_t s = kDiversitySeedFirst; s <= kDiversitySeedLast; ++s) {
        const auto v = audio::MusicPlanner::drawFixtureVariant(s, audio::kPlannerPolicyVersion);
        take("seeds_drawn", s, v);
        audio::FixtureVariant w = v;
        w.melody = static_cast<std::uint8_t>(1 - v.melody);
        take("seeds_melody_swapped", s, w);
    }
    out["renders"] = renders;
    out["probe_failures"] = failed;
    out["trama_release_cuts"] = cuts;
    out["trama_voice_drops"] = drops;
    out["cases_with_cuts_drops_or_failures"] = worst;
    out["C8"] = renders == 896 && failed == 0 && cuts == 0 && drops == 0;
    if (renders != 896) out["reasons"].push_back("expected 896 renders");
    if (failed != 0) out["reasons"].push_back("probe failures");
    out["status"] = out["reasons"].empty() ? "MEASURED" : "INCONCLUSIVE";
    std::ofstream f(dir / "release_variants_v1_manifest.json");
    f << out.dump(2);
    f.close();
    return f.good() ? out.dump(2) : std::string{};
}

} // namespace cymatica::cacp
