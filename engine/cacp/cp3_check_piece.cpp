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

std::string runCp3CheckPieceV1(const std::string& outputDir) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(outputDir) / "cp3_check_piece_v1";
    std::error_code ec;
    fs::create_directories(dir, ec);
    json out{{"scenario", "cp3_check_piece_v1"},
             {"preregistration", "docs/research/M2_5_CP3_Gemini_Check_Preregistration.md"},
             {"reasons", json::array()}};
    const auto seed = secondListeningSeed();
    if (!seed) {
        out["status"] = "INCONCLUSIVE";
        out["reasons"].push_back("no seed satisfies the second-listening rule");
        return {};
    }
    const audio::FixtureVariant drawn = audio::MusicPlanner::drawFixtureVariant(*seed, audio::kPlannerPolicyVersion);
    audio::FixtureVariant v = drawn;
    v.melody = 1; // t3-melody-v1, declared deviation from the drawn melody
    std::vector<float> stereo;
    audio::ProbeAnalysisCapture pc{};
    pc.fixtureSeed = *seed;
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
    out["seed"] = *seed;
    out["variant_drawn"] = {{"a_trama_entry", drawn.aTramaEntry}, {"b_displacement_start", drawn.bDisplacementStart},
                            {"a_prime_kick_rest", drawn.aPrimeKickRest}, {"aura_motif_a", drawn.auraMotifA},
                            {"aura_motif_b", drawn.auraMotifB}, {"b_harmony", drawn.bHarmony}, {"melody", drawn.melody}};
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
    const FixturePlan plan = planFixtureVariant(*seed, v);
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
    if (probe.goldenPcmStatus != "NOT_APPLICABLE") out["reasons"].push_back("golden status " + probe.goldenPcmStatus);
    if (!(probe.maxGainReductionDb == 0.0f)) out["reasons"].push_back("limiter in gain reduction");
    out["status"] = out["reasons"].empty() ? "MEASURED" : "INCONCLUSIVE";
    std::ofstream f(dir / "cp3_check_piece_v1_manifest.json");
    f << out.dump(2);
    f.close();
    return f.good() ? out.dump(2) : std::string{};
}

} // namespace cymatica::cacp
