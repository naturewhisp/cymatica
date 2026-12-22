// CYMATICA: the game (game_app.cpp), the jukebox (jukebox_app.cpp) and the M2 diagnostic scenarios (--cacp-run).
#include "audio_engine.h"
#include "audio_probe.h"
#include "game_app.h"
#include "jukebox_app.h"
#include "loopback_capture.h"
#include "acao02_calibration.h"
#include "ensemble_tools.h"
#include "evaluation_pack.h"
#include "onset_parity.h"
#include "procedural_scenario.h"
#include "kick_level_ab.h"
#include "trama_stereo.h"
#include "discontinuity.h"
#include "fade_events.h"
#include "release_null.h"
#include "binaural.h"
#include "meter_change.h"
#include "development_measures.h"
#include "plan_export.h"
#include "lineage_measures.h"
#include "chiptune_ab.h"
#include "harmony_alternatives.h"
#include "cumulative_listening.h"
#include "kick_presence_ab.h"
#include "bass_prototype.h"
#include "slot_occupancy.h"
#include "cp3_check_piece.h"
#include "threshold_verification.h"
#include "adapter_evidence.h"
#include "acao02_thresholds.h"
#include "form_investigation.h"
#include "warped_plan_render.h"
#include "stem_export.h"
#include "timbre_descriptors.h"
#include "release_ab.h"
#include "trama_diagnosis.h"
#include "m2_suite.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

int main(int argc, char** argv) {
    if (const auto exitCode = runJukeboxCommand(argc, argv)) return *exitCode; // --jukebox, --cacp-run jukebox_v1 or play_v1
    // Options of the evaluation pack and of its checker (ADR-0006 D-M2-15), read before any scenario runs.
    // The sealed part defaults outside artifacts/cacp so that it never sits next to the public files.
    std::uint64_t packSeed = cymatica::cacp::kDefaultPackSeed;
    std::string sealedDir = "artifacts/sealed/evaluation_pack_v1";
    bool sealedDirGiven = false;
    std::uint64_t fixtureSeed = 0;    // evaluation_pack_v4 only (M2.5.5 E4): mandatory, no default
    bool fixtureSeedGiven = false;
    std::string reportPath;
    std::string handoffDir;           // adapter_evidence_v1 only (M2.5.5 E6): the folder handed to the verifier
    auto deviceUsage = cymatica::audio::AudioDeviceUsage::Default; // device_probe_v1 only (M2.5.1)
    bool deviceCapturePcm = false;                                 // device_probe_v1 only (M2.5.1d)
    bool deviceLoopback = false;                                   // device_probe_v1 only (M2.5.1d)
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--device-capture-pcm") == 0) deviceCapturePcm = true;
        if (std::strcmp(argv[i], "--device-loopback") == 0) deviceLoopback = true;
        if (std::strcmp(argv[i], "--device-usage") == 0 && i + 1 < argc) {
            const char* value = argv[i + 1];
            if (std::strcmp(value, "games") == 0) {
                deviceUsage = cymatica::audio::AudioDeviceUsage::Games;
            } else if (std::strcmp(value, "pro_audio") == 0) {
                deviceUsage = cymatica::audio::AudioDeviceUsage::ProAudio;
            } else if (std::strcmp(value, "default") != 0) {
                std::fprintf(stderr, "[cacp] ERROR: --device-usage accepts default, games or pro_audio\n");
                return 2;
            }
        }
        const bool valueOption = std::strcmp(argv[i], "--pack-seed") == 0 || std::strcmp(argv[i], "--fixture-seed") == 0 ||
                                 std::strcmp(argv[i], "--sealed-dir") == 0 || std::strcmp(argv[i], "--handoff-dir") == 0 ||
                                 std::strcmp(argv[i], "--report") == 0 || std::strcmp(argv[i], "--cacp-check-evaluation") == 0;
        if (valueOption && i + 1 >= argc) {
            std::fprintf(stderr, "[cacp] ERROR: %s requires a value\n", argv[i]);
            return 2;
        }
        if (std::strcmp(argv[i], "--pack-seed") == 0) {
            // Decimal digits only, within uint64 (AG-5d-06): a malformed seed never becomes 0 or a wrapped value
            const std::string v = argv[i + 1];
            errno = 0;
            char* end = nullptr;
            const unsigned long long parsed = std::strtoull(v.c_str(), &end, 10);
            if (v.empty() || v.find_first_not_of("0123456789") != std::string::npos || errno == ERANGE || *end != '\0') {
                std::fprintf(stderr, "[cacp] ERROR: --pack-seed needs an unsigned decimal integer, got '%s'\n", v.c_str());
                return 2;
            }
            packSeed = parsed;
        }
        if (std::strcmp(argv[i], "--fixture-seed") == 0) {
            // Same rule as --pack-seed: decimal digits only, within uint64 (evaluation_pack_v4, M2.5.5 E4)
            const std::string v = argv[i + 1];
            errno = 0;
            char* end = nullptr;
            const unsigned long long parsed = std::strtoull(v.c_str(), &end, 10);
            if (v.empty() || v.find_first_not_of("0123456789") != std::string::npos || errno == ERANGE || *end != '\0') {
                std::fprintf(stderr, "[cacp] ERROR: --fixture-seed needs an unsigned decimal integer, got '%s'\n", v.c_str());
                return 2;
            }
            fixtureSeed = parsed;
            fixtureSeedGiven = true;
        }
        if (std::strcmp(argv[i], "--sealed-dir") == 0) {
            sealedDir = argv[i + 1];
            sealedDirGiven = true;
        }
        if (std::strcmp(argv[i], "--report") == 0) reportPath = argv[i + 1];
        if (std::strcmp(argv[i], "--handoff-dir") == 0) handoffDir = argv[i + 1];
    }
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--cacp-check-evaluation") == 0 && i + 1 < argc) {
            const std::string resultPath = argv[++i];
            if (reportPath.empty()) reportPath = resultPath + ".check.json";
            std::printf("[cacp] Checking evaluation result '%s' against '%s' (claims_v0, not a gate)...\n", resultPath.c_str(),
                        sealedDir.c_str());
            const auto rep = cymatica::cacp::runEvaluationCheck(resultPath, sealedDir, reportPath);
            std::printf("%s\n", rep.toJson().c_str());
            std::printf("[cacp] Report: %s\n", reportPath.c_str());
            return rep.checked ? 0 : 1;
        }
        if (std::strcmp(argv[i], "--cacp-run") == 0 && i + 1 < argc) {
            const char* scenario = argv[++i];
            if (std::strcmp(scenario, "tone_test") == 0 || std::strcmp(scenario, "tone_probe_v0") == 0) {
                std::printf("[cacp] Running scenario '%s' (AC-AO-01A tone_probe_v0)...\n", scenario);
                auto res = cymatica::audio::runToneProbeV0Offline("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.passed ? "PASS" : "FAIL");
                std::printf("%s\n", res.toJson().c_str());
                return res.passed ? 0 : 1;
            } else if (std::strcmp(scenario, "voice_test") == 0 || std::strcmp(scenario, "voice_probe_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-1 voice_probe_v1)...\n", scenario);
                auto res = cymatica::audio::runVoiceProbeV1Offline("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.passed ? "PASS" : "FAIL");
                std::printf("%s\n", res.toJson().c_str());
                return res.passed ? 0 : 1;
            } else if (std::strcmp(scenario, "synth_test") == 0 ||
                       std::strcmp(scenario, "timbre_test") == 0 ||
                       std::strcmp(scenario, "timbre_bus_probe_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-2 timbre_bus_probe_v1)...\n", scenario);
                auto res = cymatica::audio::runTimbreBusProbeV1Offline("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.passed ? "PASS" : "FAIL");
                std::printf("%s\n", res.toJson().c_str());
                return res.passed ? 0 : 1;
            } else if (std::strcmp(scenario, "planner_test") == 0 ||
                       std::strcmp(scenario, "planner_probe_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-3 planner_probe_v1)...\n", scenario);
                auto res = cymatica::audio::runPlannerProbeV1Offline("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.passed ? "PASS" : "FAIL");
                std::printf("%s\n", res.toJson().c_str());
                return res.passed ? 0 : 1;
            } else if (std::strcmp(scenario, "fixture_test") == 0 ||
                       std::strcmp(scenario, "fixture_probe_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-4 fixture_probe_v1)...\n", scenario);
                auto res = cymatica::audio::runFixtureProbeV1Offline("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.passed ? "PASS" : "FAIL");
                std::printf("%s\n", res.toJson().c_str());
                return res.passed ? 0 : 1;
            } else if (std::strcmp(scenario, "profile_test") == 0 ||
                       std::strcmp(scenario, "profile_probe_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-4 profile_probe_v1)...\n", scenario);
                auto res = cymatica::audio::runProfileProbeV1Offline("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.passed ? "PASS" : "FAIL");
                std::printf("%s\n", res.toJson().c_str());
                return res.passed ? 0 : 1;
            } else if (std::strcmp(scenario, "device_probe") == 0 || std::strcmp(scenario, "device_probe_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.5.1 device_probe_v1, plays the fixture on the default device, about 184 s)...\n", scenario);
                // The capture device exists only for --device-loopback, and only here: the engine never opens it
                std::unique_ptr<cymatica::audio::LoopbackCapture> loopback;
                if (deviceLoopback) {
                    loopback = std::make_unique<cymatica::audio::LoopbackCapture>(cymatica::audio::kDeviceProbeLoopbackCapacityFrames, 48000u);
                }
                auto res = cymatica::audio::runDeviceProbeV1(deviceUsage, "artifacts/cacp", true, deviceCapturePcm, loopback.get());
                std::printf("[cacp] Verdict: %s\n", res.completed ? "MEASURED" : "INVALID");
                if (!res.manifestWriteSuccess) std::fprintf(stderr, "[cacp] ERROR: manifest not written\n");
                std::printf("%s\n", res.toJson().c_str());
                return res.succeeded() ? 0 : 1;
            } else if (std::strcmp(scenario, "acao02") == 0 || std::strcmp(scenario, "acao02_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-5 5c acao02_v1, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runAcao02V1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                // 0 only for a measurement on valid data with its manifest written (DIF-5c-02); never a gate
                return (res.completed && res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "evaluation_pack") == 0 || std::strcmp(scenario, "evaluation_pack_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-5 5d evaluation_pack_v1, not a gate)...\n", scenario);
                if (packSeed == cymatica::cacp::kDefaultPackSeed) {
                    std::printf("[cacp] Default public selection seed: the pack is reproducible but never valid for a blind session "
                                "(pass --pack-seed)\n");
                }
                auto res = cymatica::cacp::runEvaluationPackV1("artifacts/cacp/evaluation_pack_v1", sealedDir, packSeed);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.ok && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "evaluation_pack_v2") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-5 5e.2 evaluation_pack_v2, not a gate)...\n", scenario);
                if (packSeed == cymatica::cacp::kDefaultPackSeed) {
                    std::printf("[cacp] Default public selection seed: the pack is reproducible but never valid for a blind session "
                                "(pass --pack-seed)\n");
                }
                // v2 has its own sealed default, so that it never overwrites the v1 truth
                const std::string sealedV2 = sealedDirGiven ? sealedDir : std::string("artifacts/sealed/evaluation_pack_v2");
                auto res = cymatica::cacp::runEvaluationPackV2("artifacts/cacp/evaluation_pack_v2", sealedV2, packSeed);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.ok && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "evaluation_pack_v3") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-5 5e.3c evaluation_pack_v3, symbolic groups, not a gate)...\n", scenario);
                if (packSeed == cymatica::cacp::kDefaultPackSeed) {
                    std::printf("[cacp] Default public selection seed: the pack is reproducible but never valid for a blind session "
                                "(pass --pack-seed)\n");
                }
                // v3 has its own sealed default, so that it never overwrites the v1 or v2 truth
                const std::string sealedV3 = sealedDirGiven ? sealedDir : std::string("artifacts/sealed/evaluation_pack_v3");
                auto res = cymatica::cacp::runEvaluationPackV3("artifacts/cacp/evaluation_pack_v3", sealedV3, packSeed);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.ok && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "evaluation_pack_v4") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.5.5 E4 evaluation_pack_v4, new fixture seed, not a gate)...\n", scenario);
                if (!fixtureSeedGiven) {
                    std::fprintf(stderr, "[cacp] ERROR: evaluation_pack_v4 needs --fixture-seed (the new seed of E4)\n");
                    return 2;
                }
                if (packSeed == cymatica::cacp::kDefaultPackSeed) {
                    std::printf("[cacp] Default public selection seed: the pack is reproducible but never valid for a blind session "
                                "(pass --pack-seed)\n");
                }
                const std::string sealedV4 = sealedDirGiven ? sealedDir : std::string("artifacts/sealed/evaluation_pack_v4");
                auto res = cymatica::cacp::runEvaluationPackV4("artifacts/cacp/evaluation_pack_v4", sealedV4, packSeed, fixtureSeed);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.ok && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "procedural") == 0 || std::strcmp(scenario, "procedural_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-5 5e.1 procedural_v1: binding checks + MEASURED)...\n", scenario);
                auto res = cymatica::cacp::runProceduralV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "PASS" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "release_ab") == 0 || std::strcmp(scenario, "release_ab_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-5 5e.3 release_ab_v1: offline release A/B, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runReleaseAbV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "kick_level_ab") == 0 || std::strcmp(scenario, "kick_level_ab_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.5.2 F4a kick_level_ab_v1: offline kick-level A/B, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runKickLevelAbV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "trama_stereo") == 0 || std::strcmp(scenario, "trama_stereo_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.5.2 F2 trama_stereo_v1: Trama lateralisation measures, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runTramaStereoV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "discontinuity") == 0 || std::strcmp(scenario, "discontinuity_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (measurement package 2: discontinuity detector, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runDiscontinuityV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "fade_events") == 0 || std::strcmp(scenario, "fade_events_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (measurement package 2b: fade-event log of the fixture, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runFadeEventsV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "release_null") == 0 || std::strcmp(scenario, "release_null_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (H-03: per-role release null test, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runReleaseNullV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.json.c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "corpo_release_export") == 0 || std::strcmp(scenario, "corpo_release_export_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.5.6 gate listening: Corpo release A/B material, offline)...\n", scenario);
                auto res = cymatica::cacp::runCorpoReleaseExportV1(30.0, "artifacts/cacp");
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.json.c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "binaural") == 0 || std::strcmp(scenario, "binaural_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (measurement package 3: ILD/ITD/IACC per auditory band, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runBinauralV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "stem_export") == 0 || std::strcmp(scenario, "stem_export_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (measurement package 4: section excerpts of stems and mixes as float WAV)...\n", scenario);
                auto res = cymatica::cacp::runStemExportV1("artifacts/cacp");
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "timbre_descriptors") == 0 || std::strcmp(scenario, "timbre_descriptors_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (measurement package 5: timbre descriptors and separability, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runTimbreDescriptorsV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "stem_export_v2") == 0) {
                std::printf("[cacp] Running scenario '%s' (measurement package 4b: whole-piece stems and Trama-level excerpts)...\n", scenario);
                auto res = cymatica::cacp::runStemExportV2("artifacts/cacp");
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "stem_export_v3") == 0) {
                std::printf("[cacp] Running scenario '%s' (Trama level criterion: excerpts at Trama offsets 0..+8 dB)...\n", scenario);
                auto res = cymatica::cacp::runStemExportV3("artifacts/cacp");
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "kick_decay_ab") == 0 || std::strcmp(scenario, "kick_decay_ab_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.5.2 F4c: kick decay ladder, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runKickDecayAbV1("artifacts/cacp");
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "meter_change") == 0 || std::strcmp(scenario, "meter_change_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (D-M2-21: technical qualification of a time-signature change)...\n", scenario);
                auto res = cymatica::cacp::runMeterChangeV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.verdict.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.verdict == "PASS" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "development_measures") == 0 || std::strcmp(scenario, "development_measures_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (measurement package 6: development measures validated on declared truths)...\n", scenario);
                auto res = cymatica::cacp::runDevelopmentMeasuresV1("artifacts/cacp", true);
                std::printf("[cacp] Status: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "plan_export") == 0 || std::strcmp(scenario, "plan_export_v1") == 0) {
                const std::string path = cymatica::cacp::runPlanExportV1("artifacts/cacp");
                std::printf("[cacp] plan_export_v1: %s\n", path.empty() ? "FAILED" : path.c_str());
                return path.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "chiptune_ab") == 0 || std::strcmp(scenario, "chiptune_ab_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (spike R-M25-9: offline chiptune palette, MEASURED, not a gate)...\n", scenario);
                const auto res = cymatica::cacp::runChiptuneAbV1("artifacts/cacp", true);
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "warped_plan_render") == 0 || std::strcmp(scenario, "warped_plan_render_v1") == 0) {
                const std::string json = cymatica::cacp::runWarpedPlanRenderV1("artifacts/cacp");
                std::printf("%s\n", json.empty() ? "[cacp] warped_plan_render_v1: FAILED" : json.c_str());
                return json.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "form_investigation") == 0 || std::strcmp(scenario, "form_investigation_v1") == 0) {
                const std::string path = cymatica::cacp::runFormInvestigationV1("artifacts/cacp");
                std::printf("[cacp] form_investigation_v1: %s\n", path.empty() ? "FAILED" : path.c_str());
                return path.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "bass_prototype") == 0 || std::strcmp(scenario, "bass_prototype_v1") == 0) {
                const std::string json = cymatica::cacp::runBassPrototypeV1("artifacts/cacp");
                std::printf("%s\n", json.empty() ? "[cacp] bass_prototype_v1: FAILED" : json.c_str());
                return json.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "cp3_check_piece") == 0 || std::strcmp(scenario, "cp3_check_piece_v1") == 0) {
                const std::string json = cymatica::cacp::runCp3CheckPieceV1("artifacts/cacp");
                std::printf("%s\n", json.empty() ? "[cacp] cp3_check_piece_v1: FAILED" : json.c_str());
                return json.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "cp3_control_piece") == 0 || std::strcmp(scenario, "cp3_control_piece_v1") == 0) {
                const std::string json = cymatica::cacp::runCp3ControlPieceV1("artifacts/cacp");
                std::printf("%s\n", json.empty() ? "[cacp] cp3_control_piece_v1: FAILED" : json.c_str());
                return json.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "threshold_verification") == 0 || std::strcmp(scenario, "threshold_verification_v1") == 0) {
                const std::string json = cymatica::cacp::runThresholdVerificationV1("artifacts/cacp");
                std::printf("%s\n", json.empty() ? "[cacp] threshold_verification_v1: FAILED" : json.c_str());
                return json.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "acao02_threshold_check") == 0 || std::strcmp(scenario, "acao02_threshold_check_v1") == 0) {
                // ADR-0010 D-M2-68: without --fixture-seed the frozen content (1337, reference variant); with it the
                // configuration of evaluation_pack_v4 (drawn variant, melody 1)
                std::printf("[cacp] Running scenario 'acao02_threshold_check_v1' (ADR-0010 D-M2-68, ratified AC-AO-02 thresholds)...\n");
                auto res = cymatica::cacp::runAcao02ThresholdCheckV1(
                    fixtureSeedGiven ? std::optional<std::uint64_t>(fixtureSeed) : std::nullopt, "artifacts/cacp");
                std::printf("[cacp] Verdict: %s\n", res.verdict.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.verdict.status == "PASS" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "adapter_evidence") == 0 || std::strcmp(scenario, "adapter_evidence_v1") == 0) {
                // M2.5.5 E6 (D-M2-63): the two E5 results, with the hashes recorded before the checker
                std::printf("[cacp] Running scenario 'adapter_evidence_v1' (M2.5.5 E6, AC-AO-02 adapter offline, not a gate)...\n");
                const std::string sealedV4 = sealedDirGiven ? sealedDir : std::string("artifacts/sealed/evaluation_pack_v4");
                const std::vector<cymatica::cacp::AdapterSessionInput> sessions{
                    {"docs/research/experiments/m25_5_e5/sessione_1.json",
                     "48f9c3ef17041d6b43d9b95ea4a5f8a9214bd3190d1278c56be197bd5e481f88", 176},
                    {"docs/research/experiments/m25_5_e5/sessione_2.json",
                     "8c160c4fcf5958f4199007fada26715309b9546ef663b177177881c5e865a556", 173}};
                auto res = cymatica::cacp::runAdapterEvidenceV1(sealedV4, "artifacts/cacp/evaluation_pack_v4/public_blind", handoffDir,
                                                                sessions, "artifacts/cacp");
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "PASS" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "release_variants") == 0 || std::strcmp(scenario, "release_variants_v1") == 0) {
                const std::string json = cymatica::cacp::runReleaseVariantsV1("artifacts/cacp");
                std::printf("%s\n", json.empty() ? "[cacp] release_variants_v1: FAILED" : json.c_str());
                return json.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "slot_occupancy") == 0 || std::strcmp(scenario, "slot_occupancy_v1") == 0) {
                const std::string json = cymatica::cacp::runSlotOccupancyV1("artifacts/cacp");
                std::printf("%s\n", json.empty() ? "[cacp] slot_occupancy_v1: FAILED" : json.c_str());
                return json.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "kick_presence_ab") == 0 || std::strcmp(scenario, "kick_presence_ab_v1") == 0) {
                const std::string json = cymatica::cacp::runKickPresenceAbV1("artifacts/cacp");
                std::printf("%s\n", json.empty() ? "[cacp] kick_presence_ab_v1: FAILED" : json.c_str());
                return json.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "cumulative_listening") == 0 || std::strcmp(scenario, "cumulative_listening_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (D-M2-50: full pieces of the cumulative listening, MEASURED, not a gate)...\n", scenario);
                const auto res = cymatica::cacp::runCumulativeListeningV1("artifacts/cacp", true);
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "harmony_alternatives") == 0 || std::strcmp(scenario, "harmony_alternatives_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (pacchetto 6c: harmony alternatives of B, MEASURED, not a gate)...\n", scenario);
                const auto res = cymatica::cacp::runHarmonyAlternativesV1("artifacts/cacp", true);
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "lineage_measures") == 0 || std::strcmp(scenario, "lineage_measures_v1") == 0) {
                const std::string json = cymatica::cacp::runLineageMeasuresV1("artifacts/cacp");
                std::printf("%s", json.empty() ? "[cacp] lineage_measures_v1: FAILED\n" : json.c_str());
                return json.empty() ? 1 : 0;
            } else if (std::strcmp(scenario, "trama_miss_diagnosis") == 0 || std::strcmp(scenario, "trama_miss_diagnosis_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-5 5e.3b: causal diagnosis of the missed Trama attacks, MEASURED, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runTramaMissDiagnosisV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess && res.curvesWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "ensemble_tools") == 0 || std::strcmp(scenario, "ensemble_tools_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.5.1c R-M25-7: offline ensemble and development measures, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runEnsembleToolsV1("artifacts/cacp", true);
                std::printf("[cacp] Status: %s, horse criterion %s\n", res.status.c_str(), res.horseCriterionMet ? "met" : "NOT met");
                std::printf("%s\n", res.toJson().c_str());
                return (res.status == "MEASURED" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "full_m2_suite") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-5 5e.4a: every M2 scenario, local gate, never in CI)...\n", scenario);
                if (packSeed == cymatica::cacp::kDefaultPackSeed) {
                    std::printf("[cacp] Default public selection seed: the packs are reproducible but never valid for a blind session "
                                "(pass --pack-seed)\n");
                }
                auto res = cymatica::cacp::runFullM2Suite(packSeed, "artifacts/cacp", "artifacts/sealed");
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("[cacp] Manifest: %s\n", res.manifestFilePath.c_str());
                return (res.status == "PASS" && res.manifestWriteSuccess) ? 0 : 1;
            } else if (std::strcmp(scenario, "onset_parity") == 0 ||
                       std::strcmp(scenario, "onset_parity_v1") == 0) {
                std::printf("[cacp] Running scenario '%s' (M2.4 Inc-5 5b onset_parity_v1, not a gate)...\n", scenario);
                auto res = cymatica::cacp::runOnsetParityV1("artifacts/cacp", true);
                std::printf("[cacp] Verdict: %s\n", res.status.c_str());
                std::printf("%s\n", res.toJson().c_str());
                return (res.completed && res.inputValid) ? 0 : 1;
            } else {
                std::fprintf(stderr, "[cacp] ERROR: unknown scenario '%s' (known: tone_test, voice_test, "
                                     "synth_test, timbre_test, planner_test, fixture_test, profile_test, device_probe, onset_parity, acao02, evaluation_pack, procedural, release_ab, kick_level_ab, trama_stereo, discontinuity, fade_events, release_null, corpo_release_export, binaural, stem_export, stem_export_v2, stem_export_v3, kick_decay_ab, meter_change, development_measures, plan_export, lineage_measures, chiptune_ab, harmony_alternatives, cumulative_listening, kick_presence_ab, bass_prototype, slot_occupancy, release_variants, cp3_check_piece, cp3_control_piece, threshold_verification, evaluation_pack_v4, adapter_evidence, acao02_threshold_check, form_investigation, warped_plan_render, timbre_descriptors, trama_miss_diagnosis, full_m2_suite, jukebox_v1, play_v1 "
                                     "and their *_v* aliases)\n",
                             scenario);
                return 2;
            }
        } else if (std::strcmp(argv[i], "--cacp-run") == 0) {
            std::fprintf(stderr, "[cacp] ERROR: --cacp-run requires a scenario name\n");
            return 2;
        }
    }

    return runGameCommand(argc, argv);
}
