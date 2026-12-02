#include "cp3_check_piece.h"

#include "audio_probe.h"
#include "cumulative_listening.h"
#include "diversity.h"
#include "evaluation_pack.h"
#include "loudness.h"
#include "music_planner.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <vector>

namespace cymatica::cacp {

using nlohmann::json;

namespace {

json variantJson(const audio::FixtureVariant& v) {
    return {{"a_trama_entry", v.aTramaEntry}, {"b_displacement_start", v.bDisplacementStart}, {"a_prime_kick_rest", v.aPrimeKickRest},
            {"aura_motif_a", v.auraMotifA}, {"aura_motif_b", v.auraMotifB}, {"b_harmony", v.bHarmony}, {"melody", v.melody}};
}

// The whole piece of `seed` with variant `v` through the fixture probe, written as <dir>/brano.wav with its manifest
std::string renderPiece(const std::string& outputDir, const std::string& scenario, const std::string& preregistration,
                        std::uint64_t seed, const audio::FixtureVariant& drawn, const audio::FixtureVariant& v,
                        const std::string& expectedGolden) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(outputDir) / scenario;
    std::error_code ec;
    fs::create_directories(dir, ec);
    json out{{"scenario", scenario}, {"preregistration", preregistration}, {"reasons", json::array()}};
    std::vector<float> stereo;
    audio::ProbeAnalysisCapture pc{};
    pc.fixtureSeed = seed;
    pc.fixtureVariant = v;
    pc.stereo = &stereo;
    const auto probe = audio::runFixtureProbeV1Offline(outputDir, false, audio::FixtureInjectedFault::None, &pc);
    if (!probe.passed) out["reasons"].push_back("probe failed: " + probe.failureReason);
    const auto bytes = encodeWavStereo16(stereo, 48000);
    std::ofstream wav(dir / "brano.wav", std::ios::binary);
    wav.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!wav.good() || stereo.empty()) out["reasons"].push_back("cannot write brano.wav");
    wav.close();
    const LoudnessResult lu = measureLoudnessStereo(stereo, 48000);
    out["seed"] = seed;
    out["variant_drawn"] = variantJson(drawn);
    out["variant_used"] = variantJson(v);
    out["melody_used"] = v.melody;
    out["probe_passed"] = probe.passed;
    out["golden_pcm_status"] = probe.goldenPcmStatus;
    out["canonical_plan_hash"] = probe.canonicalPlanHash;
    out["pcm_content_hash"] = probe.pcmContentHash;
    out["integrated_lufs"] = lu.integratedLufs ? json(*lu.integratedLufs) : json(nullptr);
    out["true_peak_dbtp"] = probe.truePeakDbtp;
    out["max_gain_reduction_db"] = probe.maxGainReductionDb;
    out["voice_drop_count"] = probe.voiceDropCount;
    out["orphan_note_recovered"] = probe.orphanNoteRecoveredCount;
    out["duration_s"] = static_cast<double>(stereo.size() / 2) / 48000.0;
    // Every phrase must carry t3-melody-v1 (no phrase refused by a hard constraint)
    const FixturePlan plan = planFixtureVariant(seed, v);
    std::size_t t3 = 0, rejected = 0, moved = 0;
    for (const auto& t : plan.traces) {
        t3 += (t.melodySource == 1) ? 1 : 0;
        rejected += t.melodyTableRejected ? 1 : 0;
        moved += t.melodyMovedNotes;
    }
    out["t3_phrases"] = t3;
    out["t3_rejected_phrases"] = rejected;
    out["t3_moved_notes"] = moved;
    if (!plan.ok || t3 != 24 || rejected != 0) out["reasons"].push_back("t3-melody-v1 not on every phrase");
    if (probe.goldenPcmStatus != expectedGolden) out["reasons"].push_back("golden status " + probe.goldenPcmStatus);
    if (!(probe.maxGainReductionDb == 0.0f)) out["reasons"].push_back("limiter in gain reduction");
    out["status"] = out["reasons"].empty() ? "MEASURED" : "INCONCLUSIVE";
    std::ofstream f(dir / (scenario + "_manifest.json"));
    f << out.dump(2);
    f.close();
    return f.good() ? out.dump(2) : std::string{};
}

} // namespace

std::string runCp3CheckPieceV1(const std::string& outputDir) {
    const auto seed = secondListeningSeed();
    if (!seed) return {};
    const audio::FixtureVariant drawn = audio::MusicPlanner::drawFixtureVariant(*seed, audio::kPlannerPolicyVersion);
    audio::FixtureVariant v = drawn;
    v.melody = 1; // t3-melody-v1, declared deviation from the drawn melody
    return renderPiece(outputDir, "cp3_check_piece_v1", "docs/research/M2_5_CP3_Gemini_Check_Preregistration.md", *seed, drawn, v,
                       "NOT_APPLICABLE");
}

std::string runCp3ControlPieceV1(const std::string& outputDir) {
    return renderPiece(outputDir, "cp3_control_piece_v1", "docs/research/M2_5_CP3_Gemini_Control_Preregistration.md", 1337,
                       audio::kFixtureReferenceVariant, audio::kFixtureReferenceVariant, "PASS");
}

} // namespace cymatica::cacp
