#include <catch2/catch_test_macros.hpp>

#include "level_form_m3.h"
#include "level_form_m3_probe.h"
#include "sim_time.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace cymatica;
using namespace cymatica::audio;
using namespace cymatica::cacp;

namespace {

std::string formatProfile(const LevelFormM3Profile& p) {
    std::ostringstream oss;
    oss << "{tempo=" << static_cast<int>(p.tempoPairIndex)
        << ", tonic=" << static_cast<int>(p.tonicPairIndex)
        << ", bHarmony=" << static_cast<int>(p.bHarmony)
        << ", auraA=" << p.auraMotifA
        << ", auraB=" << p.auraMotifB
        << ", t3=" << p.useAuthoredT3
        << ", disp=" << static_cast<int>(p.bDisplacementSteps)
        << ", pulsoRest=" << p.aPrimePulsoRest << "}";
    return oss.str();
}

} // namespace

TEST_CASE("LevelFormM3_v1 structure, 4 tempo pairs, 4 tonics <= D4, and 1536-profile bijection", "[music_planner]") {
    STATIC_CHECK(kLevelFormM3PhraseCount == 10U);
    STATIC_CHECK(kLevelFormM3SectionCount == 3U);
    STATIC_CHECK(kLevelFormM3BarCount == 40U);
    STATIC_CHECK(kLevelFormM3ProfileCount == 1536U);

    // Bijection over 0..1535
    std::vector<LevelFormM3Profile> seenProfiles;
    seenProfiles.reserve(kLevelFormM3ProfileCount);
    for (std::uint32_t idx = 0U; idx < kLevelFormM3ProfileCount; ++idx) {
        const LevelFormM3Profile p = levelFormM3ProfileFromIndex(idx);
        CHECK(levelFormM3ProfileIndex(p) == idx);
        CHECK(p.tempoPairIndex < 4U);
        CHECK(p.tonicPairIndex < 4U);
        CHECK(p.bHarmony < 3U);
        CHECK((p.bDisplacementSteps == 2U || p.bDisplacementSteps == 3U));
        seenProfiles.push_back(p);
    }
    for (std::size_t i = 0; i < seenProfiles.size(); ++i) {
        for (std::size_t j = i + 1U; j < seenProfiles.size(); ++j) {
            REQUIRE_FALSE(seenProfiles[i] == seenProfiles[j]);
        }
    }

    // 4 tempo pairs: (112, 132), (120, 140), (126, 144), (132, 150)
    const std::array<std::pair<std::uint32_t, std::uint32_t>, 4> expectedTempos{{
        {112U, 132U}, {120U, 140U}, {126U, 144U}, {132U, 150U}
    }};
    for (std::uint8_t t = 0U; t < 4U; ++t) {
        LevelFormM3Profile p{};
        p.tempoPairIndex = t;
        const FormPlan form = makeLevelFormM3Form(p);
        REQUIRE(form.sectionCount == 3U);
        CHECK(form.sections[0].startBar == 0U);
        CHECK(form.sections[0].barCount == 12U);
        CHECK(form.sections[1].startBar == 12U);
        CHECK(form.sections[1].barCount == 16U);
        CHECK(form.sections[2].startBar == 28U);
        CHECK(form.sections[2].barCount == 12U);
        CHECK(form.sections[0].tempoMap.bpm.numerator == expectedTempos[t].first);
        CHECK(form.sections[1].tempoMap.bpm.numerator == expectedTempos[t].second);
        CHECK(form.sections[2].tempoMap.bpm.numerator == expectedTempos[t].first);

        const auto clockOpt = makeLevelFormM3Clock(p);
        REQUIRE(clockOpt.has_value());
        CHECK(clockOpt->segmentCount() == 3U);
        const double durationSec =
            static_cast<double>(clockOpt->frameAtBar(kLevelFormM3BarCount)) / static_cast<double>(core::kSampleRate);
        CHECK(durationSec >= 60.0);
        CHECK(durationSec <= 90.0);

        const auto phrases = makeLevelFormM3Phrases(*clockOpt, p);
        CHECK(phrases[0].startBar == 0U);
        CHECK(phrases[9].startBar == 36U);
        CHECK(phrases[9].endFrame == clockOpt->frameAtBar(40U));
    }

    // 4 tonic pairs <= D4 (MIDI 62)
    const std::array<std::pair<std::int32_t, std::int32_t>, 4> expectedTonics{{
        {62, 55}, {60, 53}, {59, 52}, {58, 51}
    }};
    for (std::uint8_t k = 0U; k < 4U; ++k) {
        LevelFormM3Profile p{};
        p.tonicPairIndex = k;
        const FormPlan form = makeLevelFormM3Form(p);
        CHECK(form.sections[0].scale.rootMidiNote == expectedTonics[k].first);
        CHECK(form.sections[0].scale.rootMidiNote <= 62);
        CHECK(form.sections[0].scale.mode == ScaleMode::Dorian);
        CHECK(form.sections[1].scale.rootMidiNote == expectedTonics[k].second);
        CHECK(form.sections[1].scale.rootMidiNote <= 62);
        CHECK(form.sections[1].scale.mode == ScaleMode::Aeolian);
        CHECK(form.sections[2].scale.rootMidiNote == expectedTonics[k].first);
        CHECK(form.sections[2].scale.mode == ScaleMode::Dorian);
    }
}

TEST_CASE("LevelFormM3_v1 planning is deterministic on seed 100", "[music_planner]") {
    const LevelFormM3Profile profA = drawLevelFormM3Profile(100ULL);
    const LevelFormM3Profile profB = drawLevelFormM3Profile(100ULL);
    REQUIRE(profA == profB);

    const LevelFormM3PlanResult planA = planLevelFormM3(100ULL, profA);
    const LevelFormM3PlanResult planB = planLevelFormM3(100ULL, profB);
    REQUIRE(planA.valid);
    REQUIRE(planB.valid);
    CHECK(planA.contentFingerprint.sameContent(planB.contentFingerprint));
    CHECK(planA.intentsPerPhrase == planB.intentsPerPhrase);
    CHECK(planA.noteOffs == planB.noteOffs);
    CHECK(planA.traces == planB.traces);
    CHECK(planA.contexts == planB.contexts);
    CHECK(planA.sectionBoundariesFrames == planB.sectionBoundariesFrames);
}

TEST_CASE("runLevelFormM3Offline rejects reserved seeds 1..3 and emits valid RFC 8259 JSON manifest", "[music_planner]") {
    for (const std::uint64_t reservedSeed : {1ULL, 2ULL, 3ULL}) {
        const LevelFormM3ProbeResult res = runLevelFormM3Offline(reservedSeed, "artifacts/cacp", false);
        CHECK_FALSE(res.passed);
        CHECK_FALSE(res.failureReason.empty());

        const std::string jsonStr = res.toJson();
        const auto parsed = nlohmann::json::parse(jsonStr);
        CHECK(parsed.at("verdict") == "FAIL");
        CHECK(parsed.at("run_seed").get<std::uint64_t>() == reservedSeed);
    }

    // Verify Windows backslash path escaping produces valid RFC 8259 JSON
    LevelFormM3ProbeResult sample{};
    sample.passed = true;
    sample.runSeed = 100ULL;
    sample.wavFilePath = "C:\\cymatica\\artifacts\\cacp\\level_form_m3_seed_100.wav";
    sample.manifestFilePath = "C:\\cymatica\\artifacts\\cacp\\level_form_m3_seed_100_manifest.json";
    sample.contentFingerprintHex = "0123456789abcdef";
    sample.tempoAckB = {2ULL, AudioCommandStatus::Applied, 1000ULL, 2ULL};
    sample.tempoAckAPrime = {3ULL, AudioCommandStatus::Applied, 2000ULL, 3ULL};
    sample.stopAck = {4ULL, AudioCommandStatus::Applied, 3000ULL, 3ULL};

    const std::string sampleJson = sample.toJson();
    const auto parsedSample = nlohmann::json::parse(sampleJson);
    CHECK(parsedSample.at("schema_version") == 1);
    CHECK(parsedSample.at("scenario") == "level_form_m3");
    CHECK(parsedSample.at("verdict") == "PASS");
    CHECK(parsedSample.at("wav_file_path") == "C:\\cymatica\\artifacts\\cacp\\level_form_m3_seed_100.wav");
    CHECK(parsedSample.at("tempo_ack_b").at("status") == "Applied");
    CHECK(parsedSample.at("tempo_ack_a_prime").at("status") == "Applied");
    CHECK(parsedSample.at("stop_ack").at("status") == "Applied");
}

TEST_CASE("NT-13: all 1536 LevelFormM3_v1 profiles yield 1536 distinct fingerprints, 0 boundary Corpo Rule-2 steals, and Vettore <= MIDI 86",
          "[music_planner][slow]") {
    std::map<std::uint64_t, std::vector<std::uint32_t>> byHash;
    for (std::uint32_t idx = 0U; idx < kLevelFormM3ProfileCount; ++idx) {
        const LevelFormM3Profile profile = levelFormM3ProfileFromIndex(idx);
        const LevelFormM3PlanResult plan = planLevelFormM3(100ULL, profile);
        CAPTURE(idx);
        REQUIRE(plan.valid);
        CHECK(plan.durationSeconds >= 60.0);
        CHECK(plan.durationSeconds <= 90.0);
        CHECK(plan.boundaryCorpoRule2Steals == 0U);
        CHECK(plan.maxVettoreMidi <= 86);
        byHash[plan.contentFingerprint.hash].push_back(idx);
    }

    if (byHash.size() != kLevelFormM3ProfileCount) {
        std::ostringstream collisions;
        for (const auto& [hash, indices] : byHash) {
            if (indices.size() > 1U) {
                collisions << "hash=" << std::hex << hash << std::dec << ": ";
                for (std::size_t k = 0; k < indices.size(); ++k) {
                    if (k > 0U) {
                        collisions << ", ";
                    }
                    collisions << "[" << indices[k] << "]=" << formatProfile(levelFormM3ProfileFromIndex(indices[k]));
                }
                collisions << "\n";
            }
        }
        INFO(collisions.str());
        REQUIRE(byHash.size() == kLevelFormM3ProfileCount);
    }
}

TEST_CASE("NT-13: 100 seeds (100..199) satisfy duration, SetTempoMap Applied, and >= 90 distinct musical fingerprints",
          "[music_planner][slow]") {
    std::set<std::uint64_t> uniqueFingerprints;
    for (std::uint64_t seed = 100ULL; seed <= 199ULL; ++seed) {
        const LevelFormM3ProbeResult res = runLevelFormM3Offline(seed, "artifacts/cacp", false);
        CAPTURE(seed, res.failureReason, res.profileIndex, res.durationSeconds);
        REQUIRE(res.passed);
        CHECK(res.durationSeconds >= 60.0);
        CHECK(res.durationSeconds <= 90.0);
        CHECK(res.tempoAckB.status == AudioCommandStatus::Applied);
        CHECK(res.tempoAckAPrime.status == AudioCommandStatus::Applied);
        CHECK(res.stopAck.status == AudioCommandStatus::Applied);
        CHECK(res.boundaryCorpoRule2Steals == 0U);
        CHECK(res.maxVettoreMidi <= 86);
        CHECK(res.droppedFrames == 0ULL);
        CHECK(res.clippedSamples == 0U);
        uniqueFingerprints.insert(res.contentFingerprint);
    }
    CHECK(uniqueFingerprints.size() >= 90U);
}

TEST_CASE("NT-13: seed 100 generates valid WAV and RFC 8259 manifest in artifacts/cacp", "[music_planner][slow]") {
    const LevelFormM3ProbeResult res = runLevelFormM3Offline(100ULL, "artifacts/cacp", true);
    CAPTURE(res.failureReason, res.wavFilePath, res.manifestFilePath);
    REQUIRE(res.passed);
    REQUIRE(res.wavWriteSuccess);
    REQUIRE(res.manifestWriteSuccess);
    CHECK(res.droppedFrames == 0ULL);
    CHECK(res.clippedSamples == 0U);
    CHECK(res.tempoAckB.status == AudioCommandStatus::Applied);
    CHECK(res.tempoAckAPrime.status == AudioCommandStatus::Applied);
    CHECK(res.stopAck.status == AudioCommandStatus::Applied);
    CHECK(res.boundaryCorpoRule2Steals == 0U);
    CHECK(res.maxVettoreMidi <= 86);
    CHECK_FALSE(res.wavSha256.empty());

    REQUIRE(std::filesystem::exists(res.wavFilePath));
    REQUIRE(std::filesystem::exists(res.manifestFilePath));
    REQUIRE(std::filesystem::file_size(res.wavFilePath) > 44U);

    std::ifstream mf(res.manifestFilePath);
    REQUIRE(mf.is_open());
    const nlohmann::json manifest = nlohmann::json::parse(mf);
    CHECK(manifest.at("schema_version").get<int>() == 1);
    CHECK(manifest.at("scenario") == "level_form_m3");
    CHECK(manifest.at("run_seed").get<std::uint64_t>() == 100ULL);
    CHECK(manifest.at("verdict") == "PASS");
    CHECK(manifest.at("dropped_frames").get<std::uint64_t>() == 0ULL);
    CHECK(manifest.at("clipped_samples").get<std::uint32_t>() == 0U);
    CHECK(manifest.at("boundary_corpo_steals").get<std::uint32_t>() == 0U);
    CHECK(manifest.at("max_vettore_midi").get<std::int32_t>() <= 86);
    CHECK(manifest.at("tempo_ack_b").at("status") == "Applied");
    CHECK(manifest.at("tempo_ack_a_prime").at("status") == "Applied");
    CHECK(manifest.at("stop_ack").at("status") == "Applied");
    CHECK(manifest.at("wav_sha256") == res.wavSha256);
}
