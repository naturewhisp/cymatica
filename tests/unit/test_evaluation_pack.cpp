#include <catch2/catch_test_macros.hpp>

#include "acao02_calibration.h"
#include "audio_engine.h"
#include "audio_probe.h"
#include "audio_scheduler.h"
#include "check_selftest.h"
#include "evaluation_pack.h"
#include "music_planner.h"
#include "presence_stats_v2.h"
#include "sha256.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <functional>
#include <limits>
#include <iterator>
#include <memory>
#include <regex>
#include <string>
#include <vector>

using namespace cymatica::cacp;
using cymatica::audio::MusicRole;
using nlohmann::json;

namespace {

// planner_probe_v1 rendered with stems, applied events and the plan, as a pack source
struct PlannerSource {
    StemCapture cap{800000};
    std::vector<AppliedEventRecord> applied;
    std::vector<cymatica::audio::MusicIntentEvent> intents;
    std::vector<cymatica::audio::PlannedNoteOff> noteOffs;
    PackSource src;
};

std::unique_ptr<PlannerSource> plannerSource() {
    auto ps = std::make_unique<PlannerSource>();
    cymatica::audio::ProbeAnalysisCapture pc{};
    pc.stems = ps->cap.sink();
    pc.applied = &ps->applied;
    pc.intents = &ps->intents;
    pc.noteOffs = &ps->noteOffs;
    const auto res = cymatica::audio::runPlannerProbeV1Offline("artifacts/cacp", false, &pc);
    REQUIRE(res.passed);
    REQUIRE(ps->cap.overflowFrames() == 0);
    ps->src.name = "planner_probe_v1";
    for (std::size_t r = 0; r < kRoleCount; ++r) ps->src.stems[r] = ps->cap.stem(r);
    ps->src.applied = ps->applied;
    ps->src.planned = plannedSpans(ps->intents, ps->noteOffs);
    const auto clock = cymatica::audio::MusicPlanner::makePlannerProbeV1Clock();
    REQUIRE(clock.has_value());
    for (const auto& p : cymatica::audio::MusicPlanner::makePlannerProbeV1Phrases(*clock)) {
        ps->src.phrases.push_back({static_cast<std::uint32_t>(ps->src.phrases.size()), p.sectionIndex, p.startBar, p.barCount,
                                   p.startFrame, p.endFrame});
    }
    const auto frozen = frozenStemProfileV1();
    REQUIRE(frozen.has_value());
    ps->src.onsetProfile = frozen->roles;
    ps->src.onsetProfileSha256 = stemProfileSha256(frozen->roles);
    ps->src.intents = ps->intents;
    ps->src.noteOffs = ps->noteOffs;
    return ps;
}

std::string str(const std::vector<std::uint8_t>& b) { return {b.begin(), b.end()}; }

std::vector<std::string> pngChunkTypes(const std::vector<std::uint8_t>& png) {
    std::vector<std::string> types;
    std::size_t pos = 8;
    while (pos + 8 <= png.size()) {
        const std::uint32_t len = (std::uint32_t{png[pos]} << 24) | (std::uint32_t{png[pos + 1]} << 16) |
                                  (std::uint32_t{png[pos + 2]} << 8) | std::uint32_t{png[pos + 3]};
        types.emplace_back(png.begin() + static_cast<std::ptrdiff_t>(pos + 4), png.begin() + static_cast<std::ptrdiff_t>(pos + 8));
        pos += 12 + len;
    }
    return types;
}

// ---- prefabricated truth for the checker ----

RoleWindowTruth roleTruth(SignalLevel s, bool planned, bool onset, std::string onsetStatus = "MEASURED") {
    RoleWindowTruth r;
    r.planned = planned;
    r.applied = planned;
    r.signal = s;
    r.onsetStatus = std::move(onsetStatus);
    r.appliedNoteOns = onset ? 2 : 0;
    r.matchedOnsets = onset ? 2 : 0;
    r.onsetDetected = onset;
    return r;
}

WindowTruth window(std::string id, std::string kind) {
    WindowTruth w;
    w.id = std::move(id);
    w.kind = std::move(kind);
    w.sideMidStatus = "OK";
    w.sideMidDb = -20.0;
    w.roles = {roleTruth(SignalLevel::ExactSilence, false, false),          // pulso
               roleTruth(SignalLevel::BelowThreshold, true, false),         // corpo
               roleTruth(SignalLevel::Present, true, true),                 // trama
               roleTruth(SignalLevel::BelowNumericalFloor, false, false)};  // vettore
    return w;
}

TruthBundle prefabTruth() {
    TruthBundle t;
    t.packSeed = 987654321;
    t.seedSha256 = packSeedCommitment(t.packSeed);
    t.blind.push_back(window("w0000000a", "test"));
    auto b = window("w0000000b", "test");
    b.sideMidDb = -10.0;  // wider than w0000000a by 10 dB
    b.clippedSamples = 3;
    b.roles[0] = roleTruth(SignalLevel::Present, true, true);
    b.roles[1] = roleTruth(SignalLevel::Unavailable, true, false, "NON_FINITE_INPUT");
    t.blind.push_back(b);
    auto c = window("w0000000c", "test");
    c.sideMidDb = -20.5;  // within the 1 dB margin of w0000000a
    t.blind.push_back(c);
    auto dup = window("w0000000d", "duplicate");
    dup.duplicateOf = "w0000000a";
    t.blind.push_back(dup);
    auto alt = window("w0000000e", "altered");
    alt.removedRole = 2;
    alt.roles[2] = roleTruth(SignalLevel::ExactSilence, true, false);
    t.blind.push_back(alt);
    auto cat = window("w0000000f", "catch");
    for (auto& r : cat.roles) r = roleTruth(SignalLevel::ExactSilence, false, false);
    t.blind.push_back(cat);
    t.diagnostic.push_back(window("p00", "test"));
    // Every window has its files, with stand-in hashes; one labelled reference per mode
    auto addFiles = [](std::map<std::string, std::string>& files, const std::string& id, const std::string& salt) {
        for (const char* suffix : {".wav", "_mid.png", "_side.png"}) files[id + suffix] = sha256Hex(std::string_view(salt + id + suffix));
    };
    for (const auto& w : t.blind) addFiles(t.publicBlindFiles, w.id, "blind:");
    t.publicBlindFiles["pack.json"] = sha256Hex(std::string_view("blind:pack.json"));
    t.publicBlindFiles["ref_trama_s0_mid.png"] = sha256Hex(std::string_view("blind:ref"));
    addFiles(t.publicDiagnosticFiles, "p00", "diag:");
    t.publicDiagnosticFiles["pack.json"] = sha256Hex(std::string_view("diag:pack.json"));
    t.publicDiagnosticFiles["p00_trama_mid.png"] = sha256Hex(std::string_view("diag:stem"));
    t.publicDiagnosticFiles["truth.json"] = sha256Hex(std::string_view("diag:truth"));
    return t;
}

const std::vector<std::string> kSealedHashes{std::string(64, '9')};

json hashesOf(const std::map<std::string, std::string>& files) {
    json a = json::array();
    for (const auto& [name, h] : files) a.push_back(h);
    return a;
}

// A result that declares every public file of the mode
json resultBase(const TruthBundle& t, const char* mode = "blind") {
    return json{{"schema", "evaluation_result_v0"},
                {"claims_version", "claims_v0"},
                {"pack_mode", mode},
                {"evaluator", {{"type", "agent"}, {"model", "test"}, {"version", "0"}}},
                {"channel", {{"audio_channels", 2}, {"tokens_per_s", 0}}},
                {"access", {{"repository", false}, {"sealed", false}, {"diagnostic_pack", false}, {"code_execution", false}}},
                {"spectrogram_references_used", true},
                {"input_hashes", hashesOf(std::string(mode) == "blind" ? t.publicBlindFiles : t.publicDiagnosticFiles)},
                {"timestamp", "2026-10-29T00:00:00Z"},
                {"claims", json::array()}};
}

json claim(const char* window, const char* method, const char* predicate, json args, json value) {
    return json{{"window_id", window}, {"method", method}, {"predicate", predicate}, {"args", std::move(args)},
                {"claimed_value", std::move(value)}, {"text", "descriptive only"}};
}

std::string outcomeOf(const TruthBundle& t, const json& c, json base) {
    base["claims"] = json::array({c});
    const CheckReport rep = checkEvaluation(t, base.dump(), kSealedHashes);
    REQUIRE(rep.checked);
    REQUIRE(rep.claims.size() == 1);
    INFO(rep.claims[0].reason);
    return rep.claims[0].outcome;
}

std::string outcomeOf(const TruthBundle& t, const json& c) { return outcomeOf(t, c, resultBase(t)); }

json role(const char* r) { return json{{"role", r}}; }

// Every measurable (window, role) pair of the presence sample answered with its true value, by listening
json answerAll(const TruthBundle& t, json r, const std::set<std::string>& skip = {}) {
    for (const auto& w : t.blind) {
        if (!(w.kind == "test" || w.kind == "altered" || w.kind == "removal" || w.kind == "catch")) continue;
        for (std::size_t i = 0; i < kRoleCount; ++i) {
            if (w.roles[i].signal == SignalLevel::Unavailable) continue;
            const std::string key = w.id + "|" + kRoleNames[i];
            if (skip.contains(key)) continue;
            r["claims"].push_back(claim(w.id.c_str(), "listening", "role_signal_present", role(kRoleNames[i]),
                                        w.roles[i].signal == SignalLevel::Present));
        }
    }
    return r;
}

// The catch window answered on every measurable role with "absent" (D-M2-54 D2)
json answerCatch(const TruthBundle& t, json r) {
    for (const auto& w : t.blind) {
        if (w.kind != "catch") continue;
        for (std::size_t i = 0; i < kRoleCount; ++i) {
            if (w.roles[i].signal != SignalLevel::Unavailable) {
                r["claims"].push_back(claim(w.id.c_str(), "listening", "role_signal_present", role(kRoleNames[i]), false));
            }
        }
    }
    return r;
}

} // namespace

TEST_CASE("evaluation_pack_v1 is deterministic and the selection stream is isolated (D-M2-15)", "[evaluation_pack][m2_archive][slow]") {
    auto a = plannerSource();
    auto b = plannerSource(); // second independent render
    const PackBuild p1 = buildEvaluationPack(a->src, 424242);
    const PackBuild p2 = buildEvaluationPack(b->src, 424242);
    INFO((p1.errors.empty() ? std::string{} : p1.errors.front()));
    REQUIRE(p1.ok);
    REQUIRE(p2.ok);
    CHECK(p1.publicBlind == p2.publicBlind);
    CHECK(p1.publicDiagnostic == p2.publicDiagnostic);
    CHECK(p1.sealed == p2.sealed);
    // Another selection seed changes the opaque identifiers, never the musical content
    const PackBuild p3 = buildEvaluationPack(a->src, 424243);
    REQUIRE(p3.ok);
    CHECK(p3.publicBlind != p1.publicBlind);
    CHECK(p3.publicDiagnostic.at("p00.wav") == p1.publicDiagnostic.at("p00.wav"));
    // Sealed truth round-trips through JSON
    const auto truth = truthFromJson(str(p1.sealed.at("evaluation_truth.json")));
    REQUIRE(truth.has_value());
    CHECK(truthToJson(*truth) == str(p1.sealed.at("evaluation_truth.json")));
    CHECK(truth->blind.size() == p1.truth.blind.size());
}

TEST_CASE("evaluation_pack_v1 blind mode does not leak the ground truth (D-M2-15 leakage test)", "[evaluation_pack][leakage][m2_archive][slow]") {
    auto ps = plannerSource();
    const std::uint64_t seed = 31415926535ULL;
    const PackBuild p = buildEvaluationPack(ps->src, seed);
    REQUIRE(p.ok);
    const std::regex windowFile("^w[0-9a-f]{8}(_mid|_side)?\\.(wav|png)$");
    const std::regex refFile("^ref_(pulso|corpo|trama|vettore)_s[0-9]+_mid\\.png$");
    std::size_t wavSize = 0;
    for (const auto& [name, bytes] : p.publicBlind) {
        INFO(name);
        const bool known = std::regex_match(name, windowFile) || std::regex_match(name, refFile) || name == "pack.json" ||
                           name == "SHA256SUMS";
        CHECK(known);
        if (name.ends_with(".wav")) {
            // RIFF/WAVE with only fmt and data chunks, every window of the same duration
            REQUIRE(bytes.size() > 44);
            CHECK(str({bytes.begin(), bytes.begin() + 4}) == "RIFF");
            CHECK(str({bytes.begin() + 12, bytes.begin() + 16}) == "fmt ");
            CHECK(str({bytes.begin() + 36, bytes.begin() + 40}) == "data");
            CHECK(bytes.size() == 44 + static_cast<std::size_t>(6.0 * 48000) * 4);
            if (wavSize == 0) wavSize = bytes.size();
            CHECK(bytes.size() == wavSize);
        }
        if (name.ends_with(".png")) CHECK(pngChunkTypes(bytes) == std::vector<std::string>{"IHDR", "IDAT", "IEND"});
        if (std::regex_match(name, windowFile)) {
            const std::string text = str(bytes);
            for (const char* r : kRoleNames) CHECK(text.find(r) == std::string::npos);
        }
    }
    // pack.json: only non-revealing fields; window entries carry nothing but the opaque files
    const json pack = json::parse(str(p.publicBlind.at("pack.json")));
    CHECK(pack.at("mode") == "blind");
    for (const auto& w : pack.at("windows")) {
        CHECK(w.size() == 4);
        for (const char* k : {"id", "audio", "mel_mid", "mel_side"}) CHECK(w.contains(k));
    }
    const std::string packText = str(p.publicBlind.at("pack.json"));
    for (const char* forbidden : {"start_frame", "end_frame", "start_bar", "bar_count", "epoch", "event", "phrase", "\"kind\"",
                                  "duplicate_of", "removed_role", "truth", "pack_seed", "\"section\""}) {
        INFO(forbidden);
        CHECK(packText.find(forbidden) == std::string::npos);
    }
    CHECK(packText.find(std::to_string(seed)) == std::string::npos);
    CHECK(pack.at("seed_commitment_sha256") == packSeedCommitment(seed));
    // Every window has the same duration; SHA256SUMS lists every other public file with its hash
    const std::string sums = str(p.publicBlind.at("SHA256SUMS"));
    for (const auto& [name, bytes] : p.publicBlind) {
        if (name == "SHA256SUMS") continue;
        CHECK(sums.find(sha256Hex(std::span<const std::uint8_t>(bytes.data(), bytes.size())) + "  " + name + "\n") != std::string::npos);
    }
    // The controls exist in the sealed key: duplicate, catch; diagnostic mode keeps the seed in clear
    std::size_t duplicates = 0, catches = 0;
    for (const auto& w : p.truth.blind) {
        duplicates += w.kind == "duplicate";
        catches += w.kind == "catch";
        CHECK(w.endFrame - w.startFrame == 288000);
        if (w.kind != "duplicate") continue;
        // AG-5d-03: shifted by 7 ms (336 frames) as well as attenuated, so that the PNGs differ, not only the WAV
        for (const auto& o : p.truth.blind) {
            if (o.id != w.duplicateOf) continue;
            CHECK(w.startFrame == o.startFrame + 336);
            const auto& a = p.publicBlind.at(w.id + "_mid.png");
            const auto& b = p.publicBlind.at(o.id + "_mid.png");
            REQUIRE(a.size() == b.size());
            std::size_t differing = 0;
            for (std::size_t k = 0; k < a.size(); ++k) differing += a[k] != b[k];
            CHECK(differing > a.size() / 10);
        }
    }
    CHECK(duplicates == 1);
    CHECK(catches == 1);
    // AG-5d-03: unless declared novel, the altered item leaves a role set that some phrase has
    for (const auto& w : p.truth.blind) {
        if (w.kind != "altered" || p.truth.alteredMaskNovel) continue;
        std::uint32_t remaining = 0;
        for (std::size_t r = 0; r < kRoleCount; ++r) remaining |= (w.roles[r].signal == SignalLevel::Present ? 1U : 0U) << r;
        bool exists = false;
        for (const auto& ph : p.truth.phrases) {
            std::uint32_t m = 0;
            for (std::size_t r = 0; r < kRoleCount; ++r) m |= (ph.roles[r].planned ? 1U : 0U) << r;
            exists = exists || m == remaining;
        }
        CHECK(exists);
    }
    CHECK(str(p.publicDiagnostic.at("pack.json")).find(std::to_string(seed)) != std::string::npos);
    CHECK(p.publicDiagnostic.contains("truth.json"));
}

TEST_CASE("Window truth levels: exact silence, numerical floor, threshold, presence (D-M2-15)", "[evaluation_pack][truth]") {
    constexpr std::size_t kFrames = 48000;
    std::vector<float> silent(2 * kFrames, 0.0f), tiny(2 * kFrames), weak(2 * kFrames), loud(2 * kFrames);
    for (std::size_t i = 0; i < kFrames; ++i) {
        const float s = std::sin(2.0f * 3.14159265f * 440.0f * static_cast<float>(i) / 48000.0f);
        tiny[2 * i] = tiny[2 * i + 1] = 1e-7f * s;   // -140 dBFS peak: below the -120 dBFS floor
        weak[2 * i] = weak[2 * i + 1] = 3e-4f * s;   // about -73 dBFS RMS: above the floor, below -60 dBFS
        loud[2 * i] = loud[2 * i + 1] = 0.3f * s;
    }
    PackSource src;
    src.stems = {silent, tiny, weak, loud};
    const OnsetIndex idx = buildOnsetIndex(src, 0.050);
    const WindowTruth t = measureWindow(src, idx, {0, kFrames, {true, true, true, true}, 0.0, 0.0}, presenceProfileV1());
    CHECK(t.roles[0].signal == SignalLevel::ExactSilence);
    CHECK(t.roles[1].signal == SignalLevel::BelowNumericalFloor);
    CHECK(t.roles[2].signal == SignalLevel::BelowThreshold);
    CHECK(t.roles[3].signal == SignalLevel::Present);
    CHECK(t.sideIsZero); // L = R
    // Removing a role from the delivered audio is measured as exact silence for it (altered-truth item)
    const WindowTruth removed = measureWindow(src, idx, {0, kFrames, {true, true, true, false}, 0.0, 0.0}, presenceProfileV1());
    CHECK(removed.roles[3].signal == SignalLevel::ExactSilence);
    // Outside the stems: unavailable, never silence
    const WindowTruth outside = measureWindow(src, idx, {0, kFrames + 1, {true, true, true, true}, 0.0, 0.0}, presenceProfileV1());
    CHECK(outside.roles[3].signal == SignalLevel::Unavailable);
}

TEST_CASE("Sustained pad across the window start: present, no attack, audible compatible (D-M2-15)", "[evaluation_pack][sustained]") {
    // Corpo note from 0.5 s to 3.5 s rendered by the real synth; window [1.0, 3.0) s has no NoteOn
    constexpr std::uint32_t kFs = 48000;
    StemCapture cap(5 * kFs);
    cymatica::audio::AudioEngine engine;
    REQUIRE(engine.initOffline({kFs, 2, 220.0f}));
    AppliedEventLog log(cymatica::audio::kEventChainLogCapacity);
    (void)engine.setAppliedEventLog(&log);
    (void)engine.setRoleStemSink(cap.sink());
    cymatica::audio::AudioScheduler scheduler({.lookaheadFrames = 7200, .sampleRate = kFs});
    engine.sendCommand(cymatica::audio::AudioCommand{.commandId = 1, .type = cymatica::audio::AudioCommandType::Start, .targetSampleFrame = 0});
    const cymatica::audio::MusicIntentEvent pad{.eventId = 1, .sampleFrame = kFs / 2, .tick = 0, .transportEpoch = 1,
                                                .role = MusicRole::Corpo, .pitchHz = 220.0f, .velocity = 0.8f,
                                                .durationFrames = 3 * kFs, .timbreParam = 0.5f};
    scheduler.scheduleIntent(pad, 1);
    std::vector<float> block(800);
    for (std::uint64_t t = 0; t < 5ULL * kFs / 400; ++t) {
        (void)scheduler.dispatchDueEvents(t * 400, engine);
        engine.processBlock(block.data(), 400);
        cymatica::audio::AudioCommandAck ack{};
        while (engine.pollAck(ack)) {}
    }
    (void)engine.setRoleStemSink(nullptr);
    (void)engine.setAppliedEventLog(nullptr);
    engine.shutdown();

    PackSource src;
    for (std::size_t r = 0; r < kRoleCount; ++r) src.stems[r] = cap.stem(r);
    src.applied.assign(log.records().begin(), log.records().end());
    const std::array<cymatica::audio::MusicIntentEvent, 1> intents{pad};
    src.planned = plannedSpans(intents, {});
    src.onsetProfile = frozenStemProfileV1()->roles;
    const OnsetIndex idx = buildOnsetIndex(src, 0.050);
    WindowTruth w = measureWindow(src, idx, {kFs, 3 * kFs, {true, true, true, true}, 0.0, 0.010}, presenceProfileV1());
    w.id = "w00000001";
    CHECK(w.roles[1].planned);
    CHECK(w.roles[1].applied);
    CHECK(w.roles[1].signal == SignalLevel::Present);
    CHECK(w.roles[1].appliedNoteOns == 0);
    CHECK_FALSE(w.roles[1].onsetDetected);

    TruthBundle t;
    t.packSeed = 5;
    t.blind.push_back(w);
    t.publicBlindFiles = {{"w00000001.wav", std::string(64, '2')}, {"w00000001_mid.png", std::string(64, '3')},
                          {"ref_corpo_s0_mid.png", std::string(64, '4')}};
    CHECK(outcomeOf(t, claim("w00000001", "listening", "role_signal_present", role("corpo"), true)) == "supported");
    CHECK(outcomeOf(t, claim("w00000001", "listening", "role_onset_detected", role("corpo"), true)) == "contradicted");
    CHECK(outcomeOf(t, claim("w00000001", "listening", "role_audible", role("corpo"), true)) == "compatible");
}

TEST_CASE("claims_v0 checker: every outcome for every predicate (D-M2-15)", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    // role_signal_present
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_signal_present", role("trama"), true)) == "supported");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_signal_present", role("pulso"), true)) == "contradicted");
    CHECK(outcomeOf(t, claim("w0000000b", "listening", "role_signal_present", role("corpo"), true)) == "unverifiable");
    // role_onset_detected
    CHECK(outcomeOf(t, claim("w0000000a", "spectrogram", "role_onset_detected", role("trama"), true)) == "supported");
    CHECK(outcomeOf(t, claim("w0000000a", "spectrogram", "role_onset_detected", role("corpo"), true)) == "contradicted");
    CHECK(outcomeOf(t, claim("w0000000b", "spectrogram", "role_onset_detected", role("corpo"), false)) == "unverifiable");
    // role_audible: never supported; contradicted only by exact silence
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_audible", role("pulso"), true)) == "contradicted");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_audible", role("vettore"), true)) == "unverifiable"); // below floor, not zero
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_audible", role("corpo"), true)) == "unverifiable");   // below threshold
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_audible", role("trama"), true)) == "compatible");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_audible", role("trama"), false)) == "unverifiable");  // maybe masked
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_audible", role("pulso"), false)) == "compatible");
    CHECK(outcomeOf(t, claim("w0000000a", "code", "role_audible", role("trama"), true)) == "not_attributable");
    CHECK(outcomeOf(t, claim("w0000000b", "listening", "role_audible", role("corpo"), true)) == "unverifiable");   // unavailable
    // role_planned (from code, with the repository access it needs in blind mode)
    json repoAccess = resultBase(t);
    repoAccess["access"]["repository"] = true;
    CHECK(outcomeOf(t, claim("w0000000a", "code", "role_planned", role("trama"), true), repoAccess) == "supported");
    CHECK(outcomeOf(t, claim("w0000000a", "code", "role_planned", role("pulso"), true), repoAccess) == "contradicted");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_planned", role("trama"), true)) == "not_attributable");
    // stereo_wider_than
    json other = {{"window_id_other", "w0000000a"}};
    CHECK(outcomeOf(t, claim("w0000000b", "spectrogram", "stereo_wider_than", other, true)) == "supported");
    CHECK(outcomeOf(t, claim("w0000000b", "spectrogram", "stereo_wider_than", other, false)) == "contradicted");
    CHECK(outcomeOf(t, claim("w0000000c", "spectrogram", "stereo_wider_than", other, true)) == "unverifiable");
    json mono = resultBase(t);
    mono["channel"]["audio_channels"] = 1;
    CHECK(outcomeOf(t, claim("w0000000b", "listening", "stereo_wider_than", other, true), mono) == "not_attributable");
    // artifact_present
    json withCode = resultBase(t); // D-M2-54 D4: in blind mode a descriptor needs declared code execution
    withCode["access"]["code_execution"] = true;
    CHECK(outcomeOf(t, claim("w0000000b", "descriptor", "artifact_present", {{"kind", "clipping"}}, true), withCode) == "supported");
    CHECK(outcomeOf(t, claim("w0000000a", "descriptor", "artifact_present", {{"kind", "clipping"}}, true), withCode) == "contradicted");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "artifact_present", {{"kind", "click"}}, true)) == "unverifiable");
    json gemini = resultBase(t);
    gemini["channel"] = {{"audio_channels", 1}, {"bitrate_kbps", 16}, {"tokens_per_s", 32}};
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "artifact_present", {{"kind", "click"}}, true), gemini) == "not_attributable");
    // observation, abstention
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "observation", json::object(), nullptr)) == "unverifiable");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_signal_present", role("trama"), nullptr)) == "abstained");
    // inadmissible claims
    CHECK(outcomeOf(t, claim("w99999999", "listening", "role_signal_present", role("trama"), true)) == "inadmissible");
    CHECK(outcomeOf(t, claim("w0000000a", "intuition", "role_signal_present", role("trama"), true)) == "inadmissible");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_loud", role("trama"), true)) == "inadmissible");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_signal_present", role("basso"), true)) == "inadmissible");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_signal_present", role("trama"), "yes")) == "inadmissible");
    CHECK(outcomeOf(t, claim("w0000000b", "spectrogram", "stereo_wider_than", {{"window_id_other", "w0000000b"}}, true)) == "inadmissible");
    json noRefs = resultBase(t);
    noRefs["spectrogram_references_used"] = false;
    CHECK(outcomeOf(t, claim("w0000000a", "spectrogram", "role_onset_detected", role("trama"), true), noRefs) == "inadmissible");
    // A diagnostic window id does not exist in the blind mode
    CHECK(outcomeOf(t, claim("p00", "listening", "role_signal_present", role("trama"), true)) == "inadmissible");
}

TEST_CASE("claims_v0 checker: result-level admissibility and blind qualification (D-M2-15)", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    auto run = [&](json r) {
        r["claims"] = json::array({claim(r["pack_mode"] == "diagnostic" ? "p00" : "w0000000a", "listening", "role_signal_present",
                                         role("trama"), true)});
        return checkEvaluation(t, r.dump(), kSealedHashes);
    };
    {
        const auto rep = run(resultBase(t));
        CHECK(rep.resultAdmissible);
        CHECK(rep.blindQualified);
        CHECK(rep.claims[0].outcome == "supported");
    }
    auto expectInadmissible = [&](json r, const char* what) {
        const auto rep = run(std::move(r));
        INFO(what);
        CHECK_FALSE(rep.resultAdmissible);
        CHECK_FALSE(rep.blindQualified);
        CHECK(rep.claims[0].outcome == "inadmissible");
    };
    json sealed = resultBase(t);
    sealed["input_hashes"].push_back(std::string(64, '9'));
    expectInadmissible(sealed, "sealed input");
    json diagAsBlind = resultBase(t);
    diagAsBlind["input_hashes"].push_back(t.publicDiagnosticFiles.at("pack.json"));
    expectInadmissible(diagAsBlind, "diagnostic file presented as blind");
    json unknown = resultBase(t);
    unknown["input_hashes"].push_back(std::string(64, '7'));
    expectInadmissible(unknown, "unknown input");
    json none = resultBase(t);
    none["input_hashes"] = json::array();
    expectInadmissible(none, "no input");
    json schema = resultBase(t);
    schema["schema"] = "evaluation_result_v1";
    expectInadmissible(schema, "schema");
    json declaredSealed = resultBase(t);
    declaredSealed["access"]["sealed"] = true;
    expectInadmissible(declaredSealed, "access to sealed");

    // Admissible but not blind: repository access, diagnostic pack, default seed (undeclared access: DIF-5d-03 below)
    json repo = resultBase(t);
    repo["access"]["repository"] = true;
    CHECK(run(repo).resultAdmissible);
    CHECK_FALSE(run(repo).blindQualified);
    const auto diag = run(resultBase(t, "diagnostic"));
    CHECK(diag.resultAdmissible);
    CHECK_FALSE(diag.blindQualified);
    TruthBundle defaultSeed = prefabTruth();
    defaultSeed.defaultSeed = true;
    json r = resultBase(t);
    r["claims"] = json::array();
    CHECK_FALSE(checkEvaluation(defaultSeed, r.dump(), kSealedHashes).blindQualified);
    // Not JSON: not checked
    CHECK_FALSE(checkEvaluation(t, "{not json", kSealedHashes).checked);
}

TEST_CASE("claims_v0 checker: catch trial, altered item, duplicates and the trivial baseline (D-M2-15)", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    json r = answerCatch(t, resultBase(t)); // D-M2-54 D2: the catch needs an answer on every measurable role
    for (const auto& c : json::array({
        claim("w0000000a", "listening", "role_signal_present", role("trama"), true),   // TP
        claim("w0000000a", "listening", "role_signal_present", role("pulso"), false),  // TN
        claim("w0000000d", "listening", "role_signal_present", role("trama"), true),   // duplicate agrees
        claim("w0000000d", "listening", "role_signal_present", role("pulso"), true),   // duplicate disagrees (FP)
        claim("w0000000e", "listening", "role_signal_present", role("trama"), true),   // altered: follows the plan
    })) {
        r["claims"].push_back(c);
    }
    auto rep = checkEvaluation(t, r.dump(), kSealedHashes);
    CHECK(rep.alteredPlanFollowing == 1);
    CHECK(rep.duplicatePairsCompared == 2);
    CHECK(rep.duplicatePairsAgreeing == 1);
    CHECK_FALSE(rep.catchTrialFailed);
    // OSS-5d-01: the hidden duplicate is a consistency control, not an independent observation
    CHECK(rep.presence.positives.claims == 1); // w0000000a trama
    CHECK(rep.presence.negatives.claims == 2); // w0000000a pulso, w0000000e trama
    CHECK(rep.duplicateWindows == 1);
    // D-M2-54 D1: 3 of 15 measurable pairs answered: the primary statistics are void
    CHECK(rep.presenceStatus == "ABSTENTION_EXCESS");
    CHECK_FALSE(rep.presence.aboveTrivialBaseline.has_value());
    // presence_stats_v1: with every pair answered, few groups still give only descriptive values
    CHECK(checkEvaluation(t, answerAll(t, resultBase(t)).dump(), kSealedHashes).presenceStatus == "DESCRIPTIVE_ONLY");

    // Catch trial failed: the presence statistics are excluded by the declared rule
    r["claims"].push_back(claim("w0000000f", "listening", "role_audible", role("corpo"), true));
    rep = checkEvaluation(t, r.dump(), kSealedHashes);
    CHECK(rep.catchTrialFailed);
    CHECK(rep.presenceStatus == "EXCLUDED_BY_CATCH_RULE");

    // Many correct claims exceed the baseline; Wilson interval on known values
    const auto ci = wilsonInterval(40, 40);
    CHECK(ci.low > 0.91);
    CHECK(ci.high == 1.0);
    const auto half = wilsonInterval(5, 10);
    CHECK(std::abs(half.low - 0.2366) < 1e-3);
    CHECK(std::abs(half.high - 0.7634) < 1e-3);
}

TEST_CASE("Sealed truth integrity is verified against sealed/SHA256SUMS before checking (D-M2-15)", "[evaluation_pack][checker][m2_archive][slow]") {
    auto ps = plannerSource();
    const PackBuild p = buildEvaluationPack(ps->src, 77);
    REQUIRE(p.ok);
    const auto dir = std::filesystem::temp_directory_path() / "cymatica_eval_pack_test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "sealed");
    for (const auto& [name, bytes] : p.sealed) {
        std::ofstream(dir / "sealed" / name, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()),
                                                                     static_cast<std::streamsize>(bytes.size()));
    }
    // A result that declares the sealed truth as input is inadmissible
    json r = resultBase(p.truth);
    r["input_hashes"] = json::array({sha256Hex(std::span<const std::uint8_t>(p.sealed.at("evaluation_truth.json").data(),
                                                                              p.sealed.at("evaluation_truth.json").size()))});
    std::ofstream(dir / "result.json") << r.dump();
    const auto rep = runEvaluationCheck((dir / "result.json").string(), (dir / "sealed").string(), (dir / "report.json").string());
    INFO(rep.error);
    CHECK(rep.checked);
    CHECK_FALSE(rep.resultAdmissible);
    CHECK(std::filesystem::exists(dir / "report.json"));
    // Tampered truth: refused
    std::ofstream(dir / "sealed" / "evaluation_truth.json", std::ios::app) << " ";
    const auto tampered = runEvaluationCheck((dir / "result.json").string(), (dir / "sealed").string(), "");
    CHECK_FALSE(tampered.checked);
    CHECK(tampered.error.find("does not match") != std::string::npos);
    std::filesystem::remove_all(dir);
}

TEST_CASE("claims_v0 checker: repeated claims and undeclared inputs are inadmissible (AG-5d-01, AG-5d-02)", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    // A repeated claim never overwrites the first one nor inflates the counts
    json r = resultBase(t);
    for (int k = 0; k < 10; ++k) r["claims"].push_back(claim("w0000000a", "listening", "role_signal_present", role("trama"), true));
    auto rep = checkEvaluation(t, r.dump(), kSealedHashes);
    CHECK(rep.outcomeCounts["supported"] == 1);
    CHECK(rep.outcomeCounts["inadmissible"] == 9);
    CHECK(rep.presence.positives.claims == 1);
    // Catch trial: a later false cannot cancel an earlier true
    r = resultBase(t);
    r["claims"].push_back(claim("w0000000f", "listening", "role_audible", role("corpo"), true));
    r["claims"].push_back(claim("w0000000f", "listening", "role_audible", role("corpo"), false));
    rep = checkEvaluation(t, r.dump(), kSealedHashes);
    CHECK(rep.catchTrialFailed);
    CHECK(rep.claims[1].outcome == "inadmissible");
    // Altered item: a later false cannot cancel the plan-following true
    r = resultBase(t);
    r["claims"].push_back(claim("w0000000e", "listening", "role_signal_present", role("trama"), true));
    r["claims"].push_back(claim("w0000000e", "listening", "role_signal_present", role("trama"), false));
    CHECK(checkEvaluation(t, r.dump(), kSealedHashes).alteredPlanFollowing == 1);
    // The same predicate with different arguments is not a repetition; observations may repeat
    r = resultBase(t);
    r["claims"].push_back(claim("w0000000a", "listening", "role_signal_present", role("trama"), true));
    r["claims"].push_back(claim("w0000000a", "listening", "role_signal_present", role("pulso"), false));
    r["claims"].push_back(claim("w0000000a", "listening", "observation", json::object(), nullptr));
    r["claims"].push_back(claim("w0000000a", "listening", "observation", json::object(), nullptr));
    rep = checkEvaluation(t, r.dump(), kSealedHashes);
    CHECK(rep.outcomeCounts["inadmissible"] == 0);

    // Inputs: only w0000000b and pack.json declared
    json partial = resultBase(t);
    partial["input_hashes"] = json::array({t.publicBlindFiles.at("pack.json"), t.publicBlindFiles.at("w0000000b.wav"),
                                           t.publicBlindFiles.at("w0000000b_mid.png")});
    CHECK(outcomeOf(t, claim("w0000000b", "listening", "role_signal_present", role("pulso"), true), partial) == "supported");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_signal_present", role("trama"), true), partial) == "inadmissible");
    CHECK(outcomeOf(t, claim("w0000000a", "descriptor", "artifact_present", {{"kind", "clipping"}}, false), partial) == "inadmissible");
    // Spectrogram: the window image is declared but no labelled reference is
    CHECK(outcomeOf(t, claim("w0000000b", "spectrogram", "role_onset_detected", role("pulso"), true), partial) == "inadmissible");
    partial["input_hashes"].push_back(t.publicBlindFiles.at("ref_trama_s0_mid.png"));
    CHECK(outcomeOf(t, claim("w0000000b", "spectrogram", "role_onset_detected", role("pulso"), true), partial) == "supported");
    // stereo_wider_than needs the other window's input too
    CHECK(outcomeOf(t, claim("w0000000b", "spectrogram", "stereo_wider_than", {{"window_id_other", "w0000000a"}}, true), partial) ==
          "inadmissible");
    // A claim from code needs no audio input
    json partialRepo = partial;
    partialRepo["access"]["repository"] = true;
    CHECK(outcomeOf(t, claim("w0000000a", "code", "role_planned", role("trama"), true), partialRepo) == "supported");
}

TEST_CASE("Unavailable measures are null, never zero (AG-5d-05)", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    const json truth = json::parse(truthToJson(t));
    const json& corpo = truth.at("blind").at(1).at("roles").at("corpo"); // onset status NON_FINITE_INPUT
    CHECK(corpo.at("matched_onsets").is_null());
    CHECK(corpo.at("onset_detected").is_null());
    CHECK(corpo.at("peak_dbfs").is_null());
    const auto back = truthFromJson(truthToJson(t));
    REQUIRE(back.has_value());
    CHECK(truthToJson(*back) == truthToJson(t));
    // Excluded or insufficient presence scoring keeps the counts but no rate or interval
    json r = resultBase(t);
    r["claims"].push_back(claim("w0000000a", "listening", "role_signal_present", role("trama"), true));
    const json report = json::parse(checkEvaluation(t, r.dump(), kSealedHashes).toJson());
    const json& sens = report.at("role_signal_present_scoring").at("sensitivity");
    CHECK(report.at("role_signal_present_scoring").at("status") == "EXCLUDED_BY_CATCH_RULE"); // catch unanswered (D-M2-54 D2)
    CHECK(sens.at("claims") == 1);
    CHECK(sens.at("rate") == 1.0);                // descriptive value kept
    CHECK(sens.at("wilson95_low").is_null());      // no interval without a usable sample
    CHECK(report.at("role_signal_present_scoring").at("above_trivial_baseline").is_null());
    CHECK(report.at("role_signal_present_scoring").at("coverage") == "model_based_unverified");
}

TEST_CASE("claims_v0 checker: acoustic predicates are never supported from code (DIF-5d-02)", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    // Only pack.json declared, access declared false, non-default seed: still no perceptual score from code
    json onlyPack = resultBase(t);
    onlyPack["input_hashes"] = json::array({t.publicBlindFiles.at("pack.json")});
    for (const char* predicate : {"role_signal_present", "role_onset_detected", "role_audible"}) {
        INFO(predicate);
        CHECK(outcomeOf(t, claim("w0000000a", "code", predicate, role("trama"), true), onlyPack) == "not_attributable");
        CHECK(outcomeOf(t, claim("w0000000a", "code", predicate, role("trama"), true)) == "not_attributable");
    }
    CHECK(outcomeOf(t, claim("w0000000b", "code", "stereo_wider_than", {{"window_id_other", "w0000000a"}}, true)) == "not_attributable");
    CHECK(outcomeOf(t, claim("w0000000b", "code", "artifact_present", {{"kind", "clipping"}}, true)) == "not_attributable");
    // Audibility from a spectrogram or a descriptor is not a perception of audibility
    CHECK(outcomeOf(t, claim("w0000000a", "spectrogram", "role_audible", role("trama"), true)) == "not_attributable");
    CHECK(outcomeOf(t, claim("w0000000a", "descriptor", "role_audible", role("trama"), true)) == "not_attributable");
    // DIF-5d-R2-02: in blind mode a plan claim from code needs declared repository access, which also removes the
    // blind qualification; the reviewer's combination (blind, no repository, no code execution, only pack.json) fails
    CHECK(outcomeOf(t, claim("w0000000a", "code", "role_planned", role("trama"), true), onlyPack) == "not_attributable");
    {
        json withRepo = onlyPack;
        withRepo["access"]["repository"] = true;
        withRepo["claims"] = json::array({claim("w0000000a", "code", "role_planned", role("trama"), true)});
        const auto rep = checkEvaluation(t, withRepo.dump(), kSealedHashes);
        CHECK(rep.claims[0].outcome == "supported");
        CHECK_FALSE(rep.blindQualified);
    }
    // The diagnostic pack exposes the plan: role_planned from code keeps its diagnostic path there
    CHECK(outcomeOf(t, claim("p00", "code", "role_planned", role("trama"), true), resultBase(t, "diagnostic")) == "supported");
    // OSS-5d-R3-01: in the diagnostic pack the plan claim needs truth.json among the declared inputs
    json noTruth = resultBase(t, "diagnostic");
    noTruth["input_hashes"] = json::array({t.publicDiagnosticFiles.at("pack.json")});
    CHECK(outcomeOf(t, claim("p00", "code", "role_planned", role("trama"), true), noTruth) == "not_attributable");
    // A code claim never enters the presence sample; descriptors neither (not a perception)
    json r = resultBase(t);
    r["access"]["code_execution"] = true; // D-M2-54 D4
    r["claims"].push_back(claim("w0000000a", "code", "role_signal_present", role("trama"), true));
    r["claims"].push_back(claim("w0000000c", "descriptor", "role_signal_present", role("trama"), true));
    const auto rep = checkEvaluation(t, r.dump(), kSealedHashes);
    CHECK(rep.presence.positives.claims == 0);
    CHECK(rep.presence.negatives.claims == 0);
    CHECK(rep.presenceStatus == "EXCLUDED_BY_CATCH_RULE"); // catch unanswered (D-M2-54 D2)
    CHECK(rep.claims[1].outcome == "supported");
    // Listening needs an audio channel; stereo by listening needs two
    json noAudio = resultBase(t);
    noAudio["channel"]["audio_channels"] = 0;
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_signal_present", role("trama"), true), noAudio) == "not_attributable");
    CHECK(outcomeOf(t, claim("w0000000a", "spectrogram", "role_signal_present", role("trama"), true), noAudio) == "supported");
}

TEST_CASE("evaluation_result_v0 mandatory metadata are validated before any claim (DIF-5d-03)", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    auto expectInadmissible = [&](const std::function<void(json&)>& mutate, const char* what) {
        json r = resultBase(t);
        r["claims"] = json::array({claim("w0000000a", "spectrogram", "role_signal_present", role("trama"), true)});
        mutate(r);
        const auto rep = checkEvaluation(t, r.dump(), kSealedHashes);
        INFO(what);
        CHECK(rep.checked);
        CHECK_FALSE(rep.resultAdmissible);
        CHECK_FALSE(rep.blindQualified);
        for (const auto& c : rep.claims) CHECK(c.outcome == "inadmissible");
    };
    expectInadmissible([](json& r) { r.erase("evaluator"); }, "no evaluator");
    expectInadmissible([](json& r) { r["evaluator"].erase("model"); }, "no model");
    expectInadmissible([](json& r) { r["evaluator"]["version"] = ""; }, "empty version");
    expectInadmissible([](json& r) { r.erase("timestamp"); }, "no timestamp");
    expectInadmissible([](json& r) { r.erase("channel"); }, "no channel");
    expectInadmissible([](json& r) { r["channel"].erase("audio_channels"); }, "unknown audio channels");
    expectInadmissible([](json& r) { r["channel"]["audio_channels"] = -1; }, "negative channels");
    expectInadmissible([](json& r) { r["channel"]["audio_channels"] = 2.5; }, "non-integer channels");
    expectInadmissible([](json& r) { r["channel"].erase("tokens_per_s"); }, "unknown token rate");
    expectInadmissible([](json& r) { r["channel"]["tokens_per_s"] = -32; }, "negative token rate");
    expectInadmissible([](json& r) { r.erase("access"); }, "no access");
    expectInadmissible([](json& r) { r["access"].erase("code_execution"); }, "access flag missing");
    expectInadmissible([](json& r) { r["access"]["repository"] = "no"; }, "access flag not boolean");
    expectInadmissible([](json& r) { r.erase("spectrogram_references_used"); }, "references flag missing");
    {
        json r = resultBase(t);
        r.erase("claims");
        const auto rep = checkEvaluation(t, r.dump(), kSealedHashes);
        CHECK_FALSE(rep.resultAdmissible);
    }
    // The complete result stays admissible and blind-qualified
    json ok = resultBase(t);
    const auto rep = checkEvaluation(t, ok.dump(), kSealedHashes);
    CHECK(rep.resultAdmissible);
    CHECK(rep.blindQualified);
}

TEST_CASE("Pack output directories are isolated and never removed blindly (DIF-5d-01)", "[evaluation_pack][dirs]") {
    namespace fs = std::filesystem;
    const fs::path base = fs::temp_directory_path() / "cymatica_pack_dirs_test";
    fs::remove_all(base);
    fs::create_directories(base);
    const std::string root = (base / "pack").string();
    const std::string blind = (base / "pack" / "public_blind").string();
    const std::string diag = (base / "pack" / "public_diagnostic").string();
    const std::string sealed = (base / "sealed").string();
    CHECK(validatePackDirectories(blind, diag, sealed, root).empty());
    // Conflicts: equality, sealed inside a public dir or the root, sealed ancestor of the root, public dirs nested
    CHECK_FALSE(validatePackDirectories(blind, diag, blind, root).empty());
    CHECK_FALSE(validatePackDirectories(blind, diag, diag, root).empty());
    CHECK_FALSE(validatePackDirectories(blind, diag, root, root).empty());
    CHECK_FALSE(validatePackDirectories(blind, diag, (base / "pack" / "public_blind" / "s").string(), root).empty());
    CHECK_FALSE(validatePackDirectories(blind, diag, (base / "pack" / "other").string(), root).empty());
    CHECK_FALSE(validatePackDirectories(blind, diag, base.string(), root).empty());
    CHECK_FALSE(validatePackDirectories(blind, blind, sealed, root).empty());
    CHECK_FALSE(validatePackDirectories(blind, (base / "pack" / "public_blind" / "d").string(), sealed, root).empty());
    CHECK_FALSE(validatePackDirectories(blind, diag, (base / "pack" / "public_blind" / "..").string(), root).empty());
    CHECK_FALSE(validatePackDirectories(blind, diag, "", root).empty());
    // A symbolic link that resolves into a public dir is detected (skipped where links cannot be created)
    fs::create_directories(blind);
    std::error_code ec;
    fs::create_directory_symlink(blind, base / "link_to_blind", ec);
    if (!ec) {
        CHECK_FALSE(validatePackDirectories(blind, diag, (base / "link_to_blind").string(), root).empty());
        CHECK_FALSE(writePackDirectory((base / "link_to_blind").string(), {{"a.txt", {1}}}).empty());
    }

    // writePackDirectory: a foreign non-empty directory is refused and left untouched
    const fs::path foreign = base / "foreign";
    fs::create_directories(foreign);
    std::ofstream(foreign / "keep.txt") << "user data";
    // A minimal pack: identifier pack.json, one payload file, SHA256SUMS over both
    const std::string packJson = R"({"pack_version": "evaluation_pack_v1", "mode": "blind"})";
    std::map<std::string, std::vector<std::uint8_t>> files{{"a.bin", {1, 2, 3}},
                                                           {"pack.json", std::vector<std::uint8_t>(packJson.begin(), packJson.end())}};
    {
        std::string sums;
        for (const auto& [name, bytes] : files) {
            sums += sha256Hex(std::span<const std::uint8_t>(bytes.data(), bytes.size())) + "  " + name + "\n";
        }
        files["SHA256SUMS"] = std::vector<std::uint8_t>(sums.begin(), sums.end());
    }
    CHECK_FALSE(writePackDirectory(foreign.string(), files).empty());
    CHECK(fs::exists(foreign / "keep.txt"));
    // A fresh directory is written and verified; rewriting a directory it owns replaces only its files
    const fs::path own = base / "own";
    CHECK(writePackDirectory(own.string(), files).empty());
    CHECK(writePackDirectory(own.string(), files).empty());
    // A stray file in an owned directory makes it foreign again
    std::ofstream(own / "stray.txt") << "x";
    CHECK_FALSE(writePackDirectory(own.string(), files).empty());
    CHECK(fs::exists(own / "stray.txt"));
    fs::remove(own / "stray.txt");
    CHECK(writePackDirectory(own.string(), files).empty());

    // DIF-5d-R2-01: a manifest is trusted only if intact. Each case must be refused and leave the files untouched.
    auto expectUntouched = [&](const fs::path& dir, const std::map<std::string, std::string>& content, const char* what) {
        fs::remove_all(dir);
        fs::create_directories(dir);
        for (const auto& [name, text] : content) std::ofstream(dir / name, std::ios::binary) << text;
        INFO(what);
        CHECK_FALSE(writePackDirectory(dir.string(), files).empty());
        for (const auto& [name, text] : content) {
            std::ifstream in(dir / name, std::ios::binary);
            const std::string now((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            CHECK(now == text);
        }
        std::size_t n = 0;
        for ([[maybe_unused]] const auto& e : fs::directory_iterator(dir)) ++n;
        CHECK(n == content.size());
    };
    const fs::path victim = base / "victim";
    const std::string userData = "user data";
    const std::string realDigest = sha256Hex(std::string_view(userData));
    const std::string packDigest = sha256Hex(std::string_view(packJson));
    // The reviewer's counterexample: keep.txt listed with a wrong digest
    expectUntouched(victim, {{"keep.txt", userData}, {"pack.json", packJson},
                             {"SHA256SUMS", std::string(64, '0') + "  keep.txt\n" + packDigest + "  pack.json\n"}},
                    "listed with a wrong digest");
    // Correct digests but no pack identifier
    expectUntouched(victim, {{"keep.txt", userData}, {"SHA256SUMS", realDigest + "  keep.txt\n"}}, "no identifier");
    // Identifier of another kind of directory
    const std::string otherJson = R"({"pack_version": "something_else"})";
    expectUntouched(victim, {{"keep.txt", userData}, {"pack.json", otherJson},
                             {"SHA256SUMS", realDigest + "  keep.txt\n" + sha256Hex(std::string_view(otherJson)) + "  pack.json\n"}},
                    "foreign identifier");
    // Malformed SHA256SUMS: bad hex, one space, path in the name, duplicate entries, listed file missing
    expectUntouched(victim, {{"keep.txt", userData}, {"SHA256SUMS", "zz" + std::string(62, '0') + "  keep.txt\n"}}, "bad hex");
    expectUntouched(victim, {{"keep.txt", userData}, {"SHA256SUMS", realDigest + " keep.txt\n"}}, "one space");
    expectUntouched(victim, {{"keep.txt", userData}, {"SHA256SUMS", realDigest + "  ../keep.txt\n"}}, "path in the name");
    expectUntouched(victim, {{"keep.txt", userData}, {"pack.json", packJson},
                             {"SHA256SUMS", realDigest + "  keep.txt\n" + realDigest + "  keep.txt\n" + packDigest + "  pack.json\n"}},
                    "duplicate entry");
    expectUntouched(victim, {{"keep.txt", userData}, {"pack.json", packJson},
                             {"SHA256SUMS", realDigest + "  keep.txt\n" + packDigest + "  pack.json\n" + realDigest + "  gone.txt\n"}},
                    "listed file missing");
    // Altered content of an owned pack: refused, nothing removed
    fs::remove_all(own);
    CHECK(writePackDirectory(own.string(), files).empty());
    std::ofstream(own / "a.bin", std::ios::binary) << "altered";
    CHECK_FALSE(writePackDirectory(own.string(), files).empty());
    CHECK(fs::exists(own / "a.bin"));
    CHECK(fs::exists(own / "pack.json"));

    // A regular file in place of the directory is refused
    std::ofstream(base / "plainfile") << "x";
    CHECK_FALSE(writePackDirectory((base / "plainfile").string(), files).empty());
    fs::remove_all(base);
}

TEST_CASE("evaluation_pack_v2: groups, removal negatives, staff view; v1 unchanged (5e-11, DIF-5e.0-02)", "[evaluation_pack][v2][m2_archive][slow]") {
    auto ps = plannerSource();
    // v1 output does not depend on the plan carried by the source: byte-identical with and without it
    PackSource noPlan = ps->src;
    noPlan.intents.clear();
    noPlan.noteOffs.clear();
    const PackBuild v1a = buildEvaluationPack(ps->src, 77), v1b = buildEvaluationPack(noPlan, 77);
    REQUIRE(v1a.ok);
    CHECK(v1a.publicBlind == v1b.publicBlind);
    CHECK(v1a.publicDiagnostic == v1b.publicDiagnostic);
    CHECK(v1a.sealed == v1b.sealed);
    CHECK(str(v1a.sealed.at("evaluation_truth.json")).find("group_id") == std::string::npos);

    const PackBuild v2 = buildEvaluationPackV2(ps->src, 77);
    INFO((v2.errors.empty() ? std::string{} : v2.errors.front()));
    REQUIRE(v2.ok);
    CHECK(v2.truth.packVersion == kEvaluationPackVersionV2);
    CHECK(v2.truth.groupingRule == "per_phrase_content_fingerprint");
    const auto groups = sourcePhraseGroups(ps->src);
    std::size_t removals = 0, tests = 0;
    for (const auto& w : v2.truth.blind) {
        if (w.kind == "catch") continue;
        REQUIRE(w.phrase >= 0);
        // Review case: a variant with a removed role (and the duplicate) belongs to the group of its source phrase
        CHECK(w.groupId == groups[static_cast<std::size_t>(w.phrase)]);
        if (w.kind == "removal") {
            ++removals;
            REQUIRE(w.removedRole >= 0);
            const auto& rt = w.roles[static_cast<std::size_t>(w.removedRole)];
            CHECK(rt.negativeKind == "removal");
            CHECK(rt.signal == SignalLevel::ExactSilence);
        }
        if (w.kind == "test") ++tests;
        for (const auto& rt : w.roles) {
            if (rt.signal == SignalLevel::Present) CHECK(rt.negativeKind.empty());
            else CHECK_FALSE(rt.negativeKind.empty());
        }
    }
    std::size_t perRole = 0;
    for (const auto n : v2.truth.removalsPerRole) perRole += n;
    CHECK(perRole == removals);
    CHECK(tests >= 1);
    CHECK(v2.truth.expectedPositiveNeff > 0.0);
    // Deterministic, and the sealed truth round-trips
    const PackBuild again = buildEvaluationPackV2(ps->src, 77);
    CHECK(again.publicBlind == v2.publicBlind);
    CHECK(again.sealed == v2.sealed);
    const auto truth = truthFromJson(str(v2.sealed.at("evaluation_truth.json")));
    REQUIRE(truth.has_value());
    CHECK(truthToJson(*truth) == str(v2.sealed.at("evaluation_truth.json")));
    // Blind pack: no group, removal or negative-kind information
    const std::string packText = str(v2.publicBlind.at("pack.json"));
    for (const char* forbidden : {"group", "removal", "negative_kind", "\"kind\""}) {
        INFO(forbidden);
        CHECK(packText.find(forbidden) == std::string::npos);
    }
    CHECK(json::parse(packText).at("pack_version") == kEvaluationPackVersionV2);
    // Diagnostic pack: one staff view per window, plain PNG
    const json diag = json::parse(str(v2.publicDiagnostic.at("pack.json")));
    for (const auto& w : diag.at("windows")) {
        const std::string name = w.at("staff_view").get<std::string>();
        REQUIRE(v2.publicDiagnostic.contains(name));
        CHECK(pngChunkTypes(v2.publicDiagnostic.at(name)) == std::vector<std::string>{"IHDR", "IDAT", "IEND"});
        CHECK(w.contains("group_id"));
    }
    // The checker reads v2 and groups the claims by musical group
    json r = resultBase(v2.truth);
    for (const auto& w : v2.truth.blind) {
        if (w.kind != "test" && w.kind != "removal") continue;
        for (std::size_t k = 0; k < kRoleCount; ++k) {
            r["claims"].push_back(claim(w.id.c_str(), "listening", "role_signal_present", role(kRoleNames[k]),
                                        w.roles[k].signal == SignalLevel::Present));
        }
    }
    const auto rep = checkEvaluation(v2.truth, r.dump(), kSealedHashes);
    CHECK(rep.resultAdmissible);
    CHECK_FALSE(rep.outcomeCounts.contains("contradicted"));
    CHECK(rep.groupingRule == "per_phrase_content_fingerprint");
    CHECK(rep.presence.positives.groups == tests);
    CHECK(rep.presence.removalNegatives.claims == removals);
}

TEST_CASE("The checker keeps reading evaluation_pack_v1 truths (5e-11 compatibility)", "[evaluation_pack][v2][m2_archive][slow]") {
    auto ps = plannerSource();
    const PackBuild v1 = buildEvaluationPack(ps->src, 99);
    REQUIRE(v1.ok);
    const auto truth = truthFromJson(str(v1.sealed.at("evaluation_truth.json")));
    REQUIRE(truth.has_value());
    CHECK(truth->packVersion == kEvaluationPackVersion);
    json r = resultBase(*truth);
    for (const auto& w : truth->blind) {
        if (w.kind == "catch") continue;
        r["claims"].push_back(claim(w.id.c_str(), "listening", "role_signal_present", role("pulso"),
                                    w.roles[0].signal == SignalLevel::Present));
    }
    const auto rep = checkEvaluation(*truth, r.dump(), kSealedHashes);
    CHECK(rep.checked);
    CHECK(rep.resultAdmissible);
    CHECK(rep.groupingRule.find("source_phrase_only") != std::string::npos);
    CHECK(rep.presence.positives.claims + rep.presence.negatives.claims >= 1);
}

TEST_CASE("evaluation_pack_v3: symbolic musical groups, read by the checker; v2 unchanged (ADR-0006 5e.3c)", "[evaluation_pack][v3][m2_archive][slow]") {
    auto ps = plannerSource();
    const PackBuild v2 = buildEvaluationPackV2(ps->src, 77);
    const PackBuild v3 = buildEvaluationPackV3(ps->src, 77);
    INFO((v3.errors.empty() ? std::string{} : v3.errors.front()));
    REQUIRE(v2.ok);
    REQUIRE(v3.ok);
    CHECK(v2.truth.groupingRule == "per_phrase_content_fingerprint");
    CHECK(v3.truth.packVersion == kEvaluationPackVersionV3);
    CHECK(v3.truth.groupingRule == "per_phrase_symbolic_fingerprint");
    CHECK(isGroupedPackVersion(v3.truth.packVersion));
    CHECK_FALSE(isGroupedPackVersion(kEvaluationPackVersion));
    std::string rule;
    const auto groups = sourcePhraseGroups(ps->src, &rule, nullptr, true);
    CHECK(rule == "per_phrase_symbolic_fingerprint");
    for (const auto& w : v3.truth.blind) {
        if (w.kind == "catch") continue;
        REQUIRE(w.phrase >= 0);
        CHECK(w.groupId == groups[static_cast<std::size_t>(w.phrase)]);
        CHECK(w.groupId.rfind("s", 0) == 0);
    }
    // The sealed truth round-trips and the checker uses the v3 groups
    const auto truth = truthFromJson(str(v3.sealed.at("evaluation_truth.json")));
    REQUIRE(truth.has_value());
    CHECK(truth->packVersion == kEvaluationPackVersionV3);
    CHECK(truth->groupingRule == "per_phrase_symbolic_fingerprint");
    json r = resultBase(*truth);
    for (const auto& w : truth->blind) {
        if (w.kind == "catch") continue;
        r["claims"].push_back(claim(w.id.c_str(), "listening", "role_signal_present", role("pulso"),
                                    w.roles[0].signal == SignalLevel::Present));
    }
    const auto rep = checkEvaluation(*truth, r.dump(), kSealedHashes);
    CHECK(rep.checked);
    CHECK(rep.resultAdmissible);
    CHECK(rep.groupingRule == "per_phrase_symbolic_fingerprint");
    // A v3 directory is never replaced by v2 (and vice versa): the ownership check is version-aware
    const auto dir = (std::filesystem::temp_directory_path() / "cymatica_v3_dir_test").string();
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    CHECK(writePackDirectory(dir, v3.publicBlind).empty());
    CHECK_FALSE(writePackDirectory(dir, v2.publicBlind).empty());
    CHECK(writePackDirectory(dir, v3.publicBlind).empty());
    std::filesystem::remove_all(dir, ec);
}

TEST_CASE("evaluation_check_selftest_v1 runs on the sealed truths of v1, v2 and v3 and fails closed (5e.4a)",
          "[evaluation_pack][selftest][m2_archive][slow]") {
    auto ps = plannerSource();
    const auto root = std::filesystem::temp_directory_path() / "cymatica_selftest";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    const PackBuild b1 = buildEvaluationPack(ps->src, 31), b2 = buildEvaluationPackV2(ps->src, 31), b3 = buildEvaluationPackV3(ps->src, 31);
    REQUIRE(b1.ok);
    REQUIRE(b2.ok);
    REQUIRE(b3.ok);
    const std::vector<std::string> dirs{(root / "v1").string(), (root / "v2").string(), (root / "v3").string()};
    REQUIRE(writePackDirectory(dirs[0], b1.sealed).empty());
    REQUIRE(writePackDirectory(dirs[1], b2.sealed).empty());
    REQUIRE(writePackDirectory(dirs[2], b3.sealed).empty());

    // planner_probe_v1 has 2 phrases, hence 2 musical groups: S4 and S5 cannot be composed here (INCONCLUSIVE, never
    // PASS); every other case runs and passes. The full PASS is shown by full_m2_suite on the 24-phrase fixture.
    const auto ok = runEvaluationCheckSelftestV1(dirs, (root / "work").string(), root.string(), false);
    CHECK(ok.status == "INCONCLUSIVE");
    std::set<std::string> statuses;
    std::size_t notComposable = 0;
    for (const auto& c : ok.cases) {
        INFO(c.version << " " << c.name << " " << (c.failures.empty() ? std::string{} : c.failures.front()));
        if (c.composable) {
            CHECK(c.passed);
            statuses.insert(c.presenceStatus);
        } else {
            CHECK((c.name == "S4_descriptive_only" || c.name == "S5_insufficient_data"));
            ++notComposable;
        }
    }
    CHECK(ok.cases.size() == 3 * 3 + 1 + 2 * 2);   // S1-S3 on three versions, S6 on v1, S4-S5 on v2 and v3
    CHECK(notComposable == 4);
    CHECK(statuses.contains("EXCLUDED_BY_CATCH_RULE"));

    // A tampered sealed truth breaks the integrity check: the selftest fails, it never passes on altered data
    {
        auto tampered = b2.sealed;
        auto& bytes = tampered.at("evaluation_truth.json");
        bytes.push_back(' ');
        const auto dir = (root / "v2t").string();
        std::filesystem::create_directories(dir, ec);
        for (const auto& [name, data] : tampered) {
            std::ofstream out(std::filesystem::path(dir) / name, std::ios::binary);
            out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        }
        const auto bad = runEvaluationCheckSelftestV1({dirs[0], dir, dirs[2]}, (root / "work2").string(), root.string(), false);
        CHECK(bad.status == "FAIL");
    }
    // A missing truth: INCONCLUSIVE, never PASS
    {
        const auto missing = runEvaluationCheckSelftestV1({dirs[0], dirs[1], (root / "absent").string()}, (root / "work3").string(),
                                                          root.string(), false);
        CHECK(missing.status == "INCONCLUSIVE");
        const auto wrongCount = runEvaluationCheckSelftestV1({dirs[0]}, (root / "work4").string(), root.string(), false);
        CHECK(wrongCount.status == "INCONCLUSIVE");
    }
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("v2 pack directories are regenerable in place; versions never replace each other (DIF-5e.2-01)", "[evaluation_pack][v2][dirs][m2_archive][slow]") {
    namespace fs = std::filesystem;
    auto ps = plannerSource();
    const PackBuild v1 = buildEvaluationPack(ps->src, 5), v2 = buildEvaluationPackV2(ps->src, 5);
    REQUIRE(v1.ok);
    REQUIRE(v2.ok);
    const fs::path base = fs::temp_directory_path() / "cymatica_pack_v2_dirs";
    fs::remove_all(base);
    auto snapshot = [](const fs::path& d) {
        std::map<std::string, std::string> m;
        for (const auto& e : fs::directory_iterator(d)) {
            std::ifstream in(e.path(), std::ios::binary);
            m[e.path().filename().string()] = std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        }
        return m;
    };
    // Two consecutive v2 writes on the same directories: both succeed, identical content
    for (const auto& [name, files] : {std::pair{"blind", &v2.publicBlind}, std::pair{"diag", &v2.publicDiagnostic},
                                      std::pair{"sealed", &v2.sealed}}) {
        const fs::path d = base / "v2" / name;
        INFO(name);
        CHECK(writePackDirectory(d.string(), *files).empty());
        const auto first = snapshot(d);
        CHECK(writePackDirectory(d.string(), *files).empty());
        CHECK(snapshot(d) == first);
    }
    // A v1 directory is never replaced by v2, nor the opposite: refused and untouched
    const fs::path d1 = base / "v1_blind";
    REQUIRE(writePackDirectory(d1.string(), v1.publicBlind).empty());
    const auto v1Before = snapshot(d1);
    CHECK_FALSE(writePackDirectory(d1.string(), v2.publicBlind).empty());
    CHECK(snapshot(d1) == v1Before);
    const fs::path d2 = base / "v2" / "blind";
    const auto v2Before = snapshot(d2);
    CHECK_FALSE(writePackDirectory(d2.string(), v1.publicBlind).empty());
    CHECK(snapshot(d2) == v2Before);
    // An altered v2 directory is refused without deletions
    std::ofstream(d2 / "pack.json", std::ios::app) << " ";
    const auto altered = snapshot(d2);
    CHECK_FALSE(writePackDirectory(d2.string(), v2.publicBlind).empty());
    CHECK(snapshot(d2) == altered);
    // A foreign directory is refused without deletions
    const fs::path foreign = base / "foreign";
    fs::create_directories(foreign);
    std::ofstream(foreign / "keep.txt") << "user data";
    CHECK_FALSE(writePackDirectory(foreign.string(), v2.publicBlind).empty());
    CHECK(fs::exists(foreign / "keep.txt"));
    // Files without a known pack version are never written
    CHECK_FALSE(writePackDirectory((base / "noversion").string(), {{"a.bin", {1}}}).empty());
    CHECK_FALSE(fs::exists(base / "noversion"));
    fs::remove_all(base);
}

TEST_CASE("A plan whose fingerprint cannot be computed stops v2; v1 compatibility unaffected (DIF-5e.2-03)", "[evaluation_pack][v2][m2_archive][slow]") {
    auto ps = plannerSource();
    PackSource bad = ps->src;
    REQUIRE_FALSE(bad.intents.empty());
    bad.intents.front().pitchHz = std::numeric_limits<float>::quiet_NaN();
    std::string rule, error;
    CHECK(sourcePhraseGroups(bad, &rule, &error).empty());
    CHECK(error.find("fingerprint") != std::string::npos);
    const PackBuild v2 = buildEvaluationPackV2(bad, 5);
    CHECK_FALSE(v2.ok);
    REQUIRE_FALSE(v2.errors.empty());
    CHECK(v2.errors.front().find("musical grouping failed") != std::string::npos);
    CHECK(v2.publicBlind.empty());
    // Without a plan the fallback stays source_phrase_only (v1 compatibility), never an error
    PackSource noPlan = ps->src;
    noPlan.intents.clear();
    rule.clear();
    error.clear();
    CHECK(sourcePhraseGroups(noPlan, &rule, &error).size() == noPlan.phrases.size());
    CHECK(rule == "source_phrase_only");
    CHECK(error.empty());
    CHECK(buildEvaluationPack(bad, 5).ok); // v1 never uses the plan
}

TEST_CASE("The presence report declares its statistical parameters (OSS-5e.2-01)", "[evaluation_pack][v2]") {
    const TruthBundle t = prefabTruth();
    json r = resultBase(t);
    r["claims"].push_back(claim("w0000000a", "listening", "role_signal_present", role("trama"), true));
    r["claims"].push_back(claim("w0000000a", "listening", "role_signal_present", role("pulso"), true)); // wrong
    const json report = json::parse(checkEvaluation(t, r.dump(), kSealedHashes).toJson());
    const json& sc = report.at("role_signal_present_scoring");
    CHECK(sc.at("parameters").at("z").get<double>() > 1.959);
    CHECK(sc.at("parameters").at("rho_assumed_within_group") == 1.0);
    CHECK(sc.at("parameters").at("min_groups_per_class") == 4);
    CHECK(sc.at("parameters").at("min_n_eff_per_class") == 4.0);
    CHECK(sc.at("windows_in_sample") == 1);
    CHECK(sc.at("windows_all_claims_correct") == 0);
}

TEST_CASE("claims_v0 checker: Side images for stereo, attribution before abstention, omissions reported (CACP-01, CACP-03)",
          "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    // stereo_wider_than from spectrogram with only the Mid images: no stereo information, inadmissible
    json midOnly = resultBase(t);
    midOnly["input_hashes"] = json::array();
    for (const auto& [name, hash] : t.publicBlindFiles) {
        if (!name.ends_with("_side.png")) midOnly["input_hashes"].push_back(hash);
    }
    const json other = {{"window_id_other", "w0000000a"}};
    CHECK(outcomeOf(t, claim("w0000000b", "spectrogram", "stereo_wider_than", other, true), midOnly) == "inadmissible");
    CHECK(outcomeOf(t, claim("w0000000b", "spectrogram", "stereo_wider_than", other, true)) == "supported");
    // An abstention on a claim the method could never make is not an abstention
    CHECK(outcomeOf(t, claim("w0000000a", "code", "role_audible", role("trama"), nullptr)) == "not_attributable");
    CHECK(outcomeOf(t, claim("w0000000a", "listening", "role_signal_present", role("trama"), nullptr)) == "abstained");
    // Omissions: with no claim at all every measurable role of the presence sample is omitted; one claim removes one
    json none = resultBase(t);
    const auto all = checkEvaluation(t, none.dump(), kSealedHashes).presenceOmitted;
    CHECK(all > 0);
    none["claims"].push_back(claim("w0000000a", "listening", "role_signal_present", role("trama"), nullptr));
    CHECK(checkEvaluation(t, none.dump(), kSealedHashes).presenceOmitted == all - 1);
}


TEST_CASE("D-M2-54 D1: abstentions and omissions above 10 % per class void the presence statistics", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth(); // sample: 4 positives, 11 negatives
    auto rep = checkEvaluation(t, answerAll(t, resultBase(t)).dump(), kSealedHashes);
    CHECK(rep.presenceExpectedPositives == 4);
    CHECK(rep.presenceExpectedNegatives == 11);
    CHECK_FALSE(rep.abstentionExcess);
    CHECK(rep.presenceStatus != "ABSTENTION_EXCESS");
    // One negative omitted: 1 of 11 is within floor(1.1) = 1; the worst case counts it as an error
    rep = checkEvaluation(t, answerAll(t, resultBase(t), {"w0000000c|pulso"}).dump(), kSealedHashes);
    CHECK_FALSE(rep.abstentionExcess);
    CHECK(rep.presenceOmitted == 1);
    CHECK(std::abs(rep.worstCaseNegativeRate - 10.0 / 11.0) < 1e-12);
    // Two negatives left out (one omitted, one abstained): 2 > 1, excess
    json r = answerAll(t, resultBase(t), {"w0000000c|pulso", "w0000000c|vettore"});
    r["claims"].push_back(claim("w0000000c", "listening", "role_signal_present", role("vettore"), nullptr));
    rep = checkEvaluation(t, r.dump(), kSealedHashes);
    CHECK(rep.abstentionExcess);
    CHECK(rep.presenceStatus == "ABSTENTION_EXCESS");
    CHECK(std::abs(rep.worstCaseNegativeRate - 9.0 / 11.0) < 1e-12);
    // One positive left out: floor(0.4) = 0 allowed, excess
    rep = checkEvaluation(t, answerAll(t, resultBase(t), {"w0000000b|trama"}).dump(), kSealedHashes);
    CHECK(rep.abstentionExcess);
}

TEST_CASE("D-M2-54: a non-perceptual claim does not cover an omission (review of CACP-01)", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    json r = resultBase(t);
    r["access"]["code_execution"] = true;
    const auto none = checkEvaluation(t, r.dump(), kSealedHashes).presenceOmitted;
    r["claims"].push_back(claim("w0000000a", "descriptor", "role_signal_present", role("trama"), true));
    CHECK(checkEvaluation(t, r.dump(), kSealedHashes).presenceOmitted == none);
    r["claims"].push_back(claim("w0000000a", "listening", "role_signal_present", role("pulso"), false));
    CHECK(checkEvaluation(t, r.dump(), kSealedHashes).presenceOmitted == none - 1);
}

TEST_CASE("D-M2-54 D2: the catch trial needs a boolean answer on every measurable role", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    CHECK(checkEvaluation(t, resultBase(t).dump(), kSealedHashes).catchTrialFailed);           // no answer
    CHECK_FALSE(checkEvaluation(t, answerAll(t, resultBase(t)).dump(), kSealedHashes).catchTrialFailed);
    json r = answerAll(t, resultBase(t), {"w0000000f|corpo"});
    r["claims"].push_back(claim("w0000000f", "listening", "role_signal_present", role("corpo"), nullptr));
    CHECK(checkEvaluation(t, r.dump(), kSealedHashes).catchTrialFailed);                       // abstention
}

TEST_CASE("D-M2-54 D3: duplicate pairs not compared are reported", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    auto rep = checkEvaluation(t, answerAll(t, resultBase(t)).dump(), kSealedHashes);
    CHECK(rep.duplicatePairsExpected == 4);
    CHECK(rep.duplicatePairsNotCompared == 4);
    json r = answerAll(t, resultBase(t));
    r["claims"].push_back(claim("w0000000d", "listening", "role_signal_present", role("trama"), true));
    rep = checkEvaluation(t, r.dump(), kSealedHashes);
    CHECK(rep.duplicatePairsNotCompared == 3);
    CHECK(rep.toJson().find("duplicate_pairs_not_compared") != std::string::npos);
}

TEST_CASE("D-M2-54 D4: code execution removes the blind qualification; descriptors need it in blind mode", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    json r = resultBase(t);
    r["access"]["code_execution"] = true;
    CHECK_FALSE(checkEvaluation(t, r.dump(), kSealedHashes).blindQualified);
    CHECK(outcomeOf(t, claim("w0000000b", "descriptor", "artifact_present", {{"kind", "clipping"}}, true)) == "not_attributable");
    CHECK(outcomeOf(t, claim("w0000000b", "descriptor", "artifact_present", {{"kind", "clipping"}}, true), r) == "supported");
    // Diagnostic mode: the descriptors are already in truth.json, no code execution needed
    json d = resultBase(t, "diagnostic");
    CHECK(outcomeOf(t, claim("p00", "descriptor", "artifact_present", {{"kind", "clipping"}}, false), d) != "not_attributable");
}

TEST_CASE("D-M2-54 D5: the reversed stereo pair is a repetition", "[evaluation_pack][checker]") {
    const TruthBundle t = prefabTruth();
    json r = resultBase(t);
    r["claims"].push_back(claim("w0000000b", "spectrogram", "stereo_wider_than", {{"window_id_other", "w0000000a"}}, true));
    r["claims"].push_back(claim("w0000000a", "spectrogram", "stereo_wider_than", {{"window_id_other", "w0000000b"}}, false));
    const auto rep = checkEvaluation(t, r.dump(), kSealedHashes);
    CHECK(rep.claims[0].outcome == "supported");
    CHECK(rep.claims[1].outcome == "inadmissible");
}

TEST_CASE("evaluation_pack_v4: super-groups, per-version commitments, unit structure; v3 unchanged (M2.5.5 E4)", "[evaluation_pack][v4][m2_archive][slow]") {
    auto ps = plannerSource();
    PackSource src = ps->src;
    src.fixtureSeed = 4242424242ULL;
    const PackBuild v3 = buildEvaluationPackV3(ps->src, 77);
    const PackBuild v4 = buildEvaluationPackV4(src, 77);
    INFO((v4.errors.empty() ? std::string{} : v4.errors.front()));
    REQUIRE(v3.ok);
    REQUIRE(v4.ok);
    CHECK(v4.truth.packVersion == kEvaluationPackVersionV4);
    CHECK(isGroupedPackVersion(v4.truth.packVersion));
    CHECK(v4.truth.groupingRule == "per_phrase_symbolic_fingerprint");
    // AG-ADR-03: v4 commitments carry their own version; v1-v3 keep the historical prefix
    CHECK(v4.truth.seedSha256 == sha256Hex(std::string_view("evaluation_pack_v4|selection_seed|77")));
    CHECK(v4.truth.seedSha256 != packSeedCommitment(77));
    CHECK(v3.truth.seedSha256 == packSeedCommitment(77));
    CHECK(packSeedCommitmentFor(kEvaluationPackVersionV3, 77) == packSeedCommitment(77));
    CHECK(packSeedCommitment(77) == sha256Hex(std::string_view("evaluation_pack_v1|selection_seed|77")));
    CHECK(v4.truth.fixtureSeedSha256 == sha256Hex(std::string_view("evaluation_pack_v4|fixture_seed|4242424242")));
    CHECK(v4.truth.fixtureSeed == std::optional<std::uint64_t>{4242424242ULL});
    // v3 truth carries no super-group, so its bytes do not change
    for (const auto& w : v3.truth.blind) CHECK(w.superGroup.empty());
    CHECK(str(v3.sealed.at("evaluation_truth.json")).find("super_group") == std::string::npos);
    // Every blind window but the catch trial has the super-group of its source phrase (D-M2-64)
    for (const auto& w : v4.truth.blind) {
        if (w.kind == "catch") {
            CHECK(w.superGroup.empty());
            continue;
        }
        CHECK(w.superGroup == t3SuperGroup(w.phrase));
    }
    // The public blind pack carries the commitments, never the fixture seed
    const std::string pub = str(v4.publicBlind.at("pack.json"));
    CHECK(pub.find(v4.truth.fixtureSeedSha256) != std::string::npos);
    CHECK(pub.find("4242424242") == std::string::npos);
    for (const auto& [name, bytes] : v4.publicBlind) CHECK(str(bytes).find("super_group") == std::string::npos);
    // The sealed truth round-trips; the unit structure is recomputed from the windows
    const auto truth = truthFromJson(str(v4.sealed.at("evaluation_truth.json")));
    REQUIRE(truth.has_value());
    CHECK(truth->packVersion == kEvaluationPackVersionV4);
    CHECK(truth->fixtureSeed == v4.truth.fixtureSeed);
    CHECK(truth->fixtureSeedSha256 == v4.truth.fixtureSeedSha256);
    REQUIRE(truth->blind.size() == v4.truth.blind.size());
    for (std::size_t i = 0; i < truth->blind.size(); ++i) CHECK(truth->blind[i].superGroup == v4.truth.blind[i].superGroup);
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        const auto& a = truth->unitStructure[r];
        const auto& b = v4.truth.unitStructure[r];
        CHECK(a.units == b.units);
        CHECK(a.positiveUnits == b.positiveUnits);
        CHECK(a.negativeUnits == b.negativeUnits);
        CHECK(a.units == a.positiveUnits + a.negativeUnits);
        CHECK(a.distinctAssignments == presenceV2Binomial(a.units, a.positiveUnits));
        CHECK(a.ok == (a.positiveUnits >= kPackMinUnitsPerClass && a.negativeUnits >= kPackMinUnitsPerClass && a.pMin <= kPackMaxPMin));
    }
    json r = resultBase(*truth);
    for (const auto& w : truth->blind) {
        if (w.kind == "catch") continue;
        r["claims"].push_back(claim(w.id.c_str(), "listening", "role_signal_present", role("pulso"),
                                    w.roles[0].signal == SignalLevel::Present));
    }
    const auto rep = checkEvaluation(*truth, r.dump(), kSealedHashes);
    CHECK(rep.checked);
    CHECK(rep.resultAdmissible);
}

TEST_CASE("Unit structure of a hand-made truth: units, removal-only negatives, exact p minimum (M2.5.5 E4)", "[evaluation_pack][v4]") {
    TruthBundle t;
    t.packVersion = kEvaluationPackVersionV4;
    // Pulso present in five super-groups, absent (removal) in four of them; one natural negative in a fifth
    const std::vector<std::pair<std::string, bool>> cells{{"AA:S", true}, {"AA:SP", true}, {"AA:V", true}, {"B:S", true}, {"B:V", true},
                                                          {"AA:S", false}, {"AA:SP", false}, {"AA:V", false}, {"B:S", false}, {"B:F", false}};
    for (std::size_t i = 0; i < cells.size(); ++i) {
        WindowTruth w;
        w.id = "w" + std::to_string(i);
        w.kind = cells[i].second ? "test" : "removal";
        w.superGroup = cells[i].first;
        w.roles[0].signal = cells[i].second ? SignalLevel::Present : SignalLevel::ExactSilence;
        w.roles[0].negativeKind = cells[i].second ? "" : (cells[i].first == "B:F" ? "natural" : "removal");
        t.blind.push_back(w);
        // a duplicate of the first window collapses into the same unit
        if (i == 0) {
            w.id = "dup";
            w.kind = "duplicate";
            t.blind.push_back(w);
        }
    }
    WindowTruth c;
    c.id = "catch";
    c.kind = "catch";
    t.blind.push_back(c);
    const auto us = packUnitStructure(t);
    CHECK(us[0].units == 10);
    CHECK(us[0].positiveUnits == 5);
    CHECK(us[0].negativeUnits == 5);
    CHECK(us[0].negativeUnitsRemovalOnly == 4);
    CHECK(us[0].distinctAssignments == 252.0);
    CHECK(us[0].pMin == 1.0 / 252.0);
    CHECK(us[0].ok);
    // Roles never set: every unit negative, no positive class
    CHECK(us[1].positiveUnits == 0);
    CHECK_FALSE(us[1].ok);
}

namespace {

std::map<std::string, std::string> readPackDir(const std::filesystem::path& d) {
    std::map<std::string, std::string> out;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(d, ec)) {
        std::ifstream in(e.path(), std::ios::binary);
        out[e.path().filename().string()] = std::string(std::istreambuf_iterator<char>(in), {});
    }
    return out;
}

std::map<std::string, std::vector<std::uint8_t>> packFiles(const std::string& marker) {
    auto bytes = [](const std::string& s) { return std::vector<std::uint8_t>(s.begin(), s.end()); };
    std::map<std::string, std::vector<std::uint8_t>> f{{"pack.json", bytes("{\"pack_version\": \"evaluation_pack_v4\"}\n")},
                                                       {"data.txt", bytes(marker)}};
    std::string sums;
    for (const auto& [name, b] : f) sums += sha256Hex(std::string_view(reinterpret_cast<const char*>(b.data()), b.size())) + "  " + name + "\n";
    f["SHA256SUMS"] = bytes(sums);
    return f;
}

} // namespace

TEST_CASE("Staged pack write: all old or all new under every injected failure (OSS-5e.2-R2-01)", "[evaluation_pack][dirs][staging]") {
    namespace fs = std::filesystem;
    const fs::path base = fs::temp_directory_path() / "cymatica_pack_staging_test";
    std::error_code ec;
    fs::remove_all(base, ec);
    fs::create_directories(base, ec);
    const auto oldFiles = packFiles("old"), newFiles = packFiles("new");
    const std::array<std::string, 3> dirs{(base / "public_blind").string(), (base / "public_diagnostic").string(), (base / "sealed").string()};
    auto targets = [&](const std::map<std::string, std::vector<std::uint8_t>>& files) {
        std::vector<PackDirectoryTarget> t;
        for (const auto& d : dirs) t.push_back({d, &files});
        return t;
    };
    auto allHold = [&](const std::string& marker) {
        for (const auto& d : dirs) {
            if (readPackDir(d)["data.txt"] != marker) return false;
            if (fs::exists(d + ".staging") || fs::exists(d + ".previous")) return false;
        }
        return true;
    };
    std::vector<std::string> notes;
    REQUIRE(writePackDirectoriesStaged(targets(oldFiles), &notes).empty());
    CHECK(allHold("old"));
    CHECK(notes.empty());
    // Every failure point, staging (0..2) and swap (3..5): the three directories stay the old pack
    for (int k = 0; k < 6; ++k) {
        INFO("injected failure at " << k);
        CHECK_FALSE(writePackDirectoriesStaged(targets(newFiles), &notes, k).empty());
        CHECK(allHold("old"));
    }
    REQUIRE(writePackDirectoriesStaged(targets(newFiles), &notes).empty());
    CHECK(allHold("new"));
    // An intact leftover staging of the generator is replaced; a foreign one refuses the write, nothing changes
    REQUIRE(writePackDirectory(dirs[1] + ".staging", oldFiles).empty());
    CHECK(writePackDirectoriesStaged(targets(oldFiles), &notes).empty());
    CHECK(allHold("old"));
    fs::create_directories(dirs[2] + ".previous", ec);
    std::ofstream(fs::path(dirs[2] + ".previous") / "foreign.txt") << "not ours";
    CHECK_FALSE(writePackDirectoriesStaged(targets(newFiles), &notes).empty());
    for (const auto& d : dirs) CHECK(readPackDir(d)["data.txt"] == "old");
    CHECK(fs::exists(fs::path(dirs[2] + ".previous") / "foreign.txt"));
    // A target that is not an intact pack directory is refused before anything is written
    fs::remove_all(dirs[2] + ".previous", ec);
    std::ofstream(fs::path(dirs[0]) / "extra.txt") << "x";
    CHECK_FALSE(writePackDirectoriesStaged(targets(newFiles), &notes).empty());
    CHECK(readPackDir(dirs[1])["data.txt"] == "old");
    CHECK_FALSE(fs::exists(dirs[1] + ".staging"));
    fs::remove_all(base, ec);
}

TEST_CASE("evaluation_pack_v4 removal role: uncovered super-group first, then least covered, removals, index (E4 bis)",
          "[evaluation_pack][v4]") {
    std::array<std::set<std::string>, kRoleCount> cov{};
    std::array<std::size_t, kRoleCount> rem{};
    // Nothing covered: the role index decides
    CHECK(chooseRemovalRoleV4({0, 1, 2, 3}, "AA:S", cov, rem) == 0);
    // Pulso already negative in this super-group: Corpo, not yet covered there, wins over it
    cov[0] = {"AA:S"};
    CHECK(chooseRemovalRoleV4({0, 1}, "AA:S", cov, rem) == 1);
    // Both uncovered here: fewer covered super-groups wins, even with more removals
    cov[0] = {"B:V"};
    cov[1] = {"B:V", "AA:F"};
    rem = {5, 0, 0, 0};
    CHECK(chooseRemovalRoleV4({0, 1}, "AA:S", cov, rem) == 0);
    // Same coverage: fewer removals wins
    cov[1] = {"AA:F"};
    CHECK(chooseRemovalRoleV4({0, 1}, "AA:S", cov, rem) == 1);
    // Covered here beats nothing: an uncovered role with larger coverage still wins over a covered one
    cov[2] = {"AA:S"};
    cov[3] = {"B:S", "B:V", "B:F"};
    CHECK(chooseRemovalRoleV4({2, 3}, "AA:S", cov, rem) == 3);
    // Only present roles are candidates
    CHECK(chooseRemovalRoleV4({2}, "AA:S", cov, rem) == 2);
}

namespace {

// Hand-made v4 truth: Pulso present in five super-groups and absent (removal) in five; the other roles always present;
// one hidden duplicate of the first window and one catch trial
TruthBundle handMadeV4Truth() {
    TruthBundle t;
    t.packVersion = kEvaluationPackVersionV4;
    t.groupingRule = "per_phrase_symbolic_fingerprint";
    const std::vector<std::pair<std::string, bool>> cells{{"AA:S", true}, {"AA:SP", true}, {"AA:V", true}, {"B:S", true}, {"B:V", true},
                                                          {"AA:F", false}, {"AA:C", false}, {"B:F", false}, {"B:C", false}, {"AA:Z", false}};
    for (std::size_t i = 0; i < cells.size(); ++i) {
        WindowTruth w;
        w.id = "w" + std::to_string(i);
        w.kind = cells[i].second ? "test" : "removal";
        w.phrase = static_cast<int>(i);
        w.superGroup = cells[i].first;
        w.groupId = "g" + std::to_string(i);
        for (auto& r : w.roles) r.signal = SignalLevel::Present;
        if (!cells[i].second) {
            w.removedRole = 0;
            w.roles[0].signal = SignalLevel::ExactSilence;
            w.roles[0].negativeKind = "removal";
        }
        t.blind.push_back(w);
    }
    WindowTruth d = t.blind[0];
    d.id = "dup";
    d.kind = "duplicate";
    d.duplicateOf = "w0";
    t.blind.push_back(d);
    WindowTruth c;
    c.id = "catch";
    c.kind = "catch";
    for (auto& r : c.roles) r.signal = SignalLevel::ExactSilence;
    t.blind.push_back(c);
    // Every window has its audio among the public files, so that a listening claim on it is attributable
    t.publicBlindFiles.clear();
    for (const auto& w : t.blind) t.publicBlindFiles[w.id + ".wav"] = sha256Hex(std::string_view(w.id + ".wav"));
    return t;
}

} // namespace

TEST_CASE("presence_stats_v2 in the checker: units from super-groups, duplicate collapsed, abstentions and code excluded (E5)",
          "[evaluation_pack][v4][presence_v2]") {
    const TruthBundle t = handMadeV4Truth();
    auto answer = [&](auto valueOf, const char* method = "listening") {
        json r = resultBase(t);
        for (const auto& w : t.blind) {
            for (std::size_t ri = 0; ri < kRoleCount; ++ri) {
                r["claims"].push_back(claim(w.id.c_str(), method, "role_signal_present", role(kRoleNames[ri]), valueOf(w, ri)));
            }
        }
        return checkEvaluation(t, r.dump(), kSealedHashes);
    };
    // Perfect evaluator: BA_u = 1 for Pulso, exact p = 1 / C(10, 5); the other roles have no negative unit
    const auto perfect = answer([](const WindowTruth& w, std::size_t ri) { return json(w.roles[ri].signal == SignalLevel::Present); });
    REQUIRE(perfect.checked);
    REQUIRE(perfect.presenceV2.has_value());
    CHECK(perfect.presenceV2Observations == 11 * 4); // ten windows + the duplicate, catch excluded
    const auto& pulso = perfect.presenceV2->perRole.at("pulso");
    CHECK(pulso.status == "MEASURED");
    CHECK(pulso.positiveUnits == 5);
    CHECK(pulso.negativeUnits == 5);
    CHECK(pulso.negativeUnitsRemovalOnly == 5);
    CHECK(pulso.observations == 11);
    CHECK(pulso.exact);
    CHECK(pulso.balancedAccuracy == 1.0);
    CHECK(pulso.pValue == 1.0 / 252.0);
    CHECK(perfect.presenceV2->perRole.at("corpo").status == "INSUFFICIENT_DATA");
    CHECK(perfect.presenceV2->globalStatus == "MEASURED");
    CHECK(perfect.presenceV2->globalRoles == 1);
    CHECK(perfect.presenceV2->seed == kPresenceV2CheckSeed);
    CHECK(json::parse(perfect.toJson()).contains("presence_stats_v2"));
    // Always "present": BA_u = 0.5, p = 1
    const auto yes = answer([](const WindowTruth&, std::size_t) { return json(true); });
    CHECK(yes.presenceV2->perRole.at("pulso").balancedAccuracy == 0.5);
    CHECK(yes.presenceV2->perRole.at("pulso").pValue == 1.0);
    // Abstentions are not observations
    const auto none = answer([](const WindowTruth&, std::size_t) { return json(nullptr); });
    CHECK(none.presenceV2Observations == 0);
    CHECK(none.presenceV2->globalStatus == "NOT_RUN");
    // Descriptor claims are not perception: no v2 observation
    const auto desc = answer([](const WindowTruth& w, std::size_t ri) { return json(w.roles[ri].signal == SignalLevel::Present); },
                             "descriptor");
    CHECK(desc.presenceV2Observations == 0);
    // A v3 truth gets no v2 statistics
    TruthBundle v3 = t;
    v3.packVersion = kEvaluationPackVersionV3;
    json r = resultBase(v3);
    CHECK_FALSE(checkEvaluation(v3, r.dump(), kSealedHashes).presenceV2.has_value());
}
