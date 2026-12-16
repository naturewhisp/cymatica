#include <catch2/catch_test_macros.hpp>

#include "level_form_m3.h"
#include "level_form_m3_probe.h"
#include "sim_time.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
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

std::int32_t pitchHzToMidiRounded(float pitchHz) noexcept {
    return static_cast<std::int32_t>(std::lround(69.0 + 12.0 * std::log2(static_cast<double>(pitchHz) / 440.0)));
}

std::int32_t pitchClassMod12(std::int32_t midi) noexcept {
    return ((midi % 12) + 12) % 12;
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
    sample.tempoAckA = {5ULL, AudioCommandStatus::Applied, 0ULL, 2ULL};
    sample.tempoAckB = {2ULL, AudioCommandStatus::Applied, 1000ULL, 3ULL};
    sample.tempoAckAPrime = {3ULL, AudioCommandStatus::Applied, 2000ULL, 4ULL};
    sample.stopAck = {4ULL, AudioCommandStatus::Applied, 3000ULL, 5ULL};

    const std::string sampleJson = sample.toJson();
    const auto parsedSample = nlohmann::json::parse(sampleJson);
    CHECK(parsedSample.at("schema_version") == 1);
    CHECK(parsedSample.at("scenario") == "level_form_m3");
    CHECK(parsedSample.at("verdict") == "PASS");
    CHECK(parsedSample.at("wav_file_path") == "C:\\cymatica\\artifacts\\cacp\\level_form_m3_seed_100.wav");
    CHECK(parsedSample.at("tempo_ack_a").at("status") == "Applied");
    CHECK(parsedSample.at("tempo_ack_b").at("status") == "Applied");
    CHECK(parsedSample.at("tempo_ack_a_prime").at("status") == "Applied");
    CHECK(parsedSample.at("stop_ack").at("status") == "Applied");
    CHECK(parsedSample.at("backpressure_drops").get<std::uint64_t>() == 0ULL);
    CHECK(parsedSample.at("deferred_scheduled_events").get<std::uint64_t>() == 0ULL);
    CHECK(parsedSample.at("dropped_scheduled_events").get<std::uint64_t>() == 0ULL);
}

TEST_CASE("DIF-M32E-02 & Obs 1/2: full 10-phrase LevelFormM3_v1 parameter table, B harmonies, motifs, and transportEpoch alignment",
          "[music_planner]") {
    constexpr std::array<std::uint32_t, kLevelFormM3PhraseCount> kExpectedSections{0U, 0U, 0U, 1U, 1U, 1U, 1U, 2U, 2U, 2U};
    constexpr std::array<std::uint32_t, kLevelFormM3PhraseCount> kExpectedPhraseInSec{0U, 1U, 2U, 0U, 1U, 2U, 3U, 0U, 1U, 2U};
    constexpr std::array<std::uint32_t, kLevelFormM3PhraseCount> kExpectedStartBar{0U, 4U, 8U, 12U, 16U, 20U, 24U, 28U, 32U, 36U};
    constexpr std::array<std::uint32_t, kLevelFormM3PhraseCount> kExpectedTablePhrase{0U, 2U, 7U, 8U, 10U, 13U, 15U, 16U, 21U, 23U};
    constexpr std::array<float, 3> kExpectedBassVel{0.85f, 0.7904081343438277f, 0.8036633091043935f};

    for (const bool aPrimePulsoRest : {false, true}) {
        for (const std::uint8_t bDisp : {std::uint8_t{2U}, std::uint8_t{3U}}) {
            for (const bool useT3 : {false, true}) {
                LevelFormM3Profile p{};
                p.tempoPairIndex = 1U; // (120, 140)
                p.tonicPairIndex = 0U; // (62, 55)
                p.aPrimePulsoRest = aPrimePulsoRest;
                p.bDisplacementSteps = bDisp;
                p.useAuthoredT3 = useT3;
                p.bHarmony = 0U;

                const auto clockOpt = makeLevelFormM3Clock(p);
                REQUIRE(clockOpt.has_value());
                const MusicClock& clock = *clockOpt;
                const auto phrases = makeLevelFormM3Phrases(clock, p);

                const std::uint64_t expectedCrossAB = clock.frameAtBeat(12ULL * 4ULL + 1ULL);
                const std::uint64_t expectedCrossBAPrime = clock.frameAtBeat(28ULL * 4ULL + 1ULL);

                for (std::size_t g = 0; g < kLevelFormM3PhraseCount; ++g) {
                    CAPTURE(aPrimePulsoRest, bDisp, useT3, g);
                    const PhrasePlan& ph = phrases[g];
                    const std::uint32_t sec = kExpectedSections[g];
                    CHECK(ph.sectionIndex == sec);
                    CHECK(ph.phraseIndex == kExpectedPhraseInSec[g]);
                    CHECK(ph.startBar == kExpectedStartBar[g]);
                    CHECK(ph.barCount == 4U);

                    constexpr std::array<float, kLevelFormM3PhraseCount> kBaseTensions{
                        0.20f, 0.35f, 0.45f, 0.55f, 0.70f, 0.65f, 0.50f, 0.35f, 0.45f, 0.20f
                    };
                    const float expectedTension = (g == 8U && aPrimePulsoRest) ? 0.25f : kBaseTensions[g];
                    CHECK(ph.targetTension == expectedTension);

                    CHECK(ph.maskTrama == (g == 0U || g == 4U || g == 7U));
                    CHECK(ph.maskPulso == (g == 8U && aPrimePulsoRest));

                    const BassMode expectedBass =
                        (g == 0U) ? BassMode::None
                                  : ((g == 1U || g == 4U || g == 5U || g == 8U) ? BassMode::Cells : BassMode::Pedal);
                    CHECK(ph.bassMode == expectedBass);
                    CHECK(ph.bassCopyPairFrom == (g == 8U ? 1 : -1));
                    CHECK(ph.bassPhraseNumber == g);
                    CHECK(ph.bassVelocity == kExpectedBassVel[sec]);
                    const double expectedBassBarSec = (sec == 1U) ? (240.0 / 140.0) : (240.0 / 120.0);
                    CHECK(ph.bassBarSeconds == expectedBassBarSec);

                    const CandidateRecipeSet expectedRecipe =
                        (sec == 0U) ? CandidateRecipeSet::Standard
                                    : ((sec == 1U) ? CandidateRecipeSet::ContrastB : CandidateRecipeSet::RepriseAPrime);
                    CHECK(ph.recipeSet == expectedRecipe);
                    CHECK(ph.melodyFollowsChords);
                    CHECK(ph.melodySource == (useT3 ? MelodySource::AuthoredT3 : MelodySource::Generator));
                    CHECK(ph.melodyTablePhrase == kExpectedTablePhrase[g]);

                    const MetricState expectedMetric =
                        (g == 4U) ? MetricState::Spostato : ((g == 5U) ? MetricState::Ritorno : MetricState::Ancorato);
                    CHECK(ph.metricState == expectedMetric);
                    CHECK(ph.pulsoDisplacementSteps == (g == 4U ? static_cast<std::int32_t>(bDisp) : 0));

                    const MotifSource expectedMotifSrc =
                        (g == 7U) ? MotifSource::RecallSectionOpening
                                  : ((g == 1U || g == 4U || g == 5U || g == 8U) ? MotifSource::PreviousWinner
                                                                                : MotifSource::SectionBase);
                    CHECK(ph.motifSource == expectedMotifSrc);
                    CHECK(ph.recallSection == 0U);

                    const CadenceGoal expectedCadence =
                        (g == 2U || g == 6U) ? CadenceGoal::ContrastShift
                                             : ((g == 9U) ? CadenceGoal::ModalResolution : CadenceGoal::Sustain);
                    CHECK(ph.cadenceGoal == expectedCadence);
                    CHECK(ph.delayCorpoOnsetByOneBeat == (g == 3U || g == 7U));
                    CHECK(ph.isCrossSectionPadPhrase == (g == 2U || g == 6U));
                    if (g == 2U) {
                        CHECK(ph.crossSectionNoteOffFrame == expectedCrossAB);
                    } else if (g == 6U) {
                        CHECK(ph.crossSectionNoteOffFrame == expectedCrossBAPrime);
                    } else {
                        CHECK(ph.crossSectionNoteOffFrame == 0ULL);
                    }
                    CHECK(ph.releaseLeadFrames == (g == 9U ? kFixtureM24V1ReleaseLeadFrames : 0ULL));
                    CHECK(ph.resolveFinalBarToTonic == ((g == 9U) && !useT3));
                }
            }
        }
    }

    // Section B harmonies for bHarmony in {0, 1, 2}
    for (const std::uint8_t bHarm : {std::uint8_t{0U}, std::uint8_t{1U}, std::uint8_t{2U}}) {
        CAPTURE(bHarm);
        LevelFormM3Profile p{};
        p.bHarmony = bHarm;
        const auto clockOpt = makeLevelFormM3Clock(p);
        REQUIRE(clockOpt.has_value());
        const auto phrases = makeLevelFormM3Phrases(*clockOpt, p);

        if (bHarm == 0U) {
            for (std::size_t g = 3U; g <= 6U; ++g) {
                CHECK(phrases[g].chords[0].rootDegree == 0);
                CHECK(phrases[g].chords[1].rootDegree == 5);
                CHECK(phrases[g].chords[2].rootDegree == 6);
                CHECK(phrases[g].chords[3].rootDegree == 0);
                CHECK(phrases[g].chords[3].thirdChromaticOffset == 0);
            }
        } else {
            const std::int8_t expectedLeadTone = (bHarm == 2U) ? std::int8_t{1} : std::int8_t{0};
            for (std::size_t g = 3U; g <= 5U; ++g) {
                CHECK(phrases[g].chords[0].rootDegree == 0);
                CHECK(phrases[g].chords[1].rootDegree == 5);
                CHECK(phrases[g].chords[2].rootDegree == 3);
                CHECK(phrases[g].chords[3].rootDegree == 4);
                CHECK(phrases[g].chords[3].thirdChromaticOffset == expectedLeadTone);
            }
            CHECK(phrases[6].chords[0].rootDegree == 0);
            CHECK(phrases[6].chords[1].rootDegree == 3);
            CHECK(phrases[6].chords[2].rootDegree == 4);
            CHECK(phrases[6].chords[2].thirdChromaticOffset == expectedLeadTone);
            CHECK(phrases[6].chords[3].rootDegree == 0);
            CHECK(phrases[6].chords[3].openPadSustain);
        }
    }

    // AURA vs authored section motifs
    for (const bool auraA : {false, true}) {
        for (const bool auraB : {false, true}) {
            LevelFormM3Profile p{};
            p.auraMotifA = auraA;
            p.auraMotifB = auraB;
            const FormPlan form = makeLevelFormM3Form(p);
            CHECK(form.sections[0].sectionMotif ==
                  (auraA ? MusicPlanner::makeDorianAuraMotif() : MusicPlanner::makeDorianBaseMotif()));
            CHECK(form.sections[1].sectionMotif ==
                  (auraB ? MusicPlanner::makeAeolianAuraMotif() : MusicPlanner::makeAeolianBaseMotif()));
            CHECK(form.sections[2].sectionMotif ==
                  (auraA ? MusicPlanner::makeDorianAuraMotif() : MusicPlanner::makeDorianBaseMotif()));
        }
    }

    // Obs 1 & Obs 2: initialTransportEpoch == 2 aligns contexts, intents, and noteOffs to {2, 3, 4} with 0 fallbacks
    const LevelFormM3Profile prof = drawLevelFormM3Profile(100ULL);
    const LevelFormM3PlanResult plan = planLevelFormM3(100ULL, prof, kPlannerPolicyVersion, 2ULL);
    REQUIRE(plan.valid);
    CHECK(plan.fallbackPhraseCount == 0U);
    for (std::size_t i = 0; i < kLevelFormM3PhraseCount; ++i) {
        const std::uint64_t expectedEpoch = 2ULL + plan.phrases[i].sectionIndex;
        CHECK(plan.contexts[i].transportEpoch == expectedEpoch);
        CHECK_FALSE(plan.traces[i].fallbackTriggered);
        for (const auto& intent : plan.intentsPerPhrase[i]) {
            CHECK(intent.transportEpoch == expectedEpoch);
        }
    }
    for (const auto& off : plan.noteOffs) {
        CHECK(off.transportEpoch >= 2ULL);
        CHECK(off.transportEpoch <= 4ULL);
    }
}

TEST_CASE("Option 1: resolveFinalBarToTonic resolves phrase 9 bar 3 to chord tonic only when opted in with Generator",
          "[music_planner]") {
    const LevelFormM3Profile prof102 = drawLevelFormM3Profile(102ULL);
    REQUIRE_FALSE(prof102.useAuthoredT3);

    const auto clockOpt = makeLevelFormM3Clock(prof102);
    REQUIRE(clockOpt.has_value());
    const MusicClock& clock = *clockOpt;
    const FormPlan form = makeLevelFormM3Form(prof102);
    const auto phrases = makeLevelFormM3Phrases(clock, prof102);

    const std::uint64_t bar3Start = clock.frameAtBar(39ULL);
    const std::uint64_t threeBeatsFrames = clock.frameAtBeat(39ULL * 4ULL + 3ULL) - clock.frameAtBeat(39ULL * 4ULL);

    MusicPlannerConfig cfg{};
    cfg.runSeed = 102ULL;
    cfg.policyVersion = kPlannerPolicyVersion;
    cfg.candidateCount = 8U;
    cfg.sampleRate = static_cast<std::uint32_t>(core::kSampleRate);
    cfg.lookaheadFrames = AudioSchedulerConfig{}.lookaheadFrames;

    MusicPlanner planner{cfg};
    planner.setFormPlan(form);
    std::vector<MusicIntentEvent> scratch;
    for (std::uint32_t i = 0; i < 9U; ++i) {
        planner.planPhrase(phrases[i], clock, 0ULL, static_cast<std::uint64_t>(phrases[i].sectionIndex) + 1ULL,
                           scratch, nullptr);
    }
    const auto cpAfter8 = planner.createCheckpoint();

    const auto findLastVettore = [](const std::vector<MusicIntentEvent>& intents) -> MusicIntentEvent {
        bool found = false;
        MusicIntentEvent best{};
        for (const auto& e : intents) {
            if (e.role == MusicRole::Vettore) {
                if (!found || e.sampleFrame > best.sampleFrame ||
                    (e.sampleFrame == best.sampleFrame && e.eventId > best.eventId)) {
                    best = e;
                    found = true;
                }
            }
        }
        REQUIRE(found);
        return best;
    };

    // (a) resolveFinalBarToTonic = false with ModalResolution kept: last Vettore note stays < 3 beats
    PhrasePlan p9Off = phrases[9];
    p9Off.resolveFinalBarToTonic = false;
    REQUIRE(p9Off.cadenceGoal == CadenceGoal::ModalResolution);
    std::vector<MusicIntentEvent> intentsOff;
    planner.planPhrase(p9Off, clock, 0ULL, 3ULL, intentsOff, nullptr);
    const PhraseDecisionTrace traceOff = planner.decisionTraces().back();
    CHECK_FALSE(traceOff.finalBarTonicResolved);
    CHECK_FALSE(traceOff.finalBarTonicRejected);
    const MusicIntentEvent lastOff = findLastVettore(intentsOff);
    CHECK(lastOff.durationFrames < threeBeatsFrames);

    bool hasPrevVettore = false;
    MusicIntentEvent prevVettore{};
    for (const auto& e : intentsOff) {
        if (e.role == MusicRole::Vettore && e.sampleFrame < bar3Start) {
            if (!hasPrevVettore || e.sampleFrame > prevVettore.sampleFrame ||
                (e.sampleFrame == prevVettore.sampleFrame && e.eventId > prevVettore.eventId)) {
                prevVettore = e;
                hasPrevVettore = true;
            }
        }
    }
    REQUIRE(hasPrevVettore);

    // (b) resolveFinalBarToTonic = true: long tonic note at bar 3 downbeat, above Corpo upper voice, <= MIDI 86
    planner.restoreCheckpoint(cpAfter8);
    PhrasePlan p9On = phrases[9];
    p9On.resolveFinalBarToTonic = true;
    std::vector<MusicIntentEvent> intentsOn;
    planner.planPhrase(p9On, clock, 0ULL, 3ULL, intentsOn, nullptr);
    const PhraseDecisionTrace traceOn = planner.decisionTraces().back();
    CHECK(traceOn.finalBarTonicResolved);
    CHECK_FALSE(traceOn.finalBarTonicRejected);
    const MusicIntentEvent lastOn = findLastVettore(intentsOn);

    CHECK(lastOn.sampleFrame == bar3Start);
    CHECK(lastOn.sampleFrame + lastOn.durationFrames == p9On.endFrame - p9On.releaseLeadFrames);
    CHECK(lastOn.durationFrames >= threeBeatsFrames);
    CHECK(lastOn.velocity == prevVettore.velocity);
    CHECK(lastOn.timbreParam == prevVettore.timbreParam);

    const std::int32_t rootMidi =
        chordToneMidi(p9On.scale, p9On.chords[3], p9On.chords[3].rootDegree);
    const std::int32_t rootPc = pitchClassMod12(rootMidi);
    const std::int32_t lastOnMidi = pitchHzToMidiRounded(lastOn.pitchHz);
    CHECK(pitchClassMod12(lastOnMidi) == rootPc);
    CHECK(lastOnMidi <= 86);

    std::int32_t maxCorpoUpperBar3 = -1;
    for (const auto& e : intentsOn) {
        if (e.role == MusicRole::Corpo && e.lane == VoiceLane::Default) {
            const std::uint64_t end = (e.durationFrames > 0U) ? (e.sampleFrame + e.durationFrames) : p9On.endFrame;
            if (e.sampleFrame <= bar3Start && bar3Start < end) {
                maxCorpoUpperBar3 = (std::max)(maxCorpoUpperBar3, pitchHzToMidiRounded(e.pitchHz));
            }
        }
    }
    REQUIRE(maxCorpoUpperBar3 >= 0);
    CHECK(lastOnMidi > maxCorpoUpperBar3);

    const std::int32_t prevMidi = pitchHzToMidiRounded(prevVettore.pitchHz);
    const std::int32_t diff = pitchClassMod12(prevMidi - rootPc);
    std::int32_t expectedMidi = (diff <= 6) ? (prevMidi - diff) : (prevMidi + (12 - diff));
    while (expectedMidi <= maxCorpoUpperBar3 && expectedMidi + 12 <= 127) {
        expectedMidi += 12;
    }
    CHECK(lastOnMidi == expectedMidi);

    // Obs-G4 2: SimulatedVoiceTracker records the active Vettore slot for the resolved bar-3 note
    bool foundTrackerSlot = false;
    for (const auto& slot : planner.voiceTracker().slots()) {
        if (slot.active && slot.role == MusicRole::Vettore && slot.startFrame == bar3Start &&
            slot.noteOffFrame == (p9On.endFrame - p9On.releaseLeadFrames)) {
            foundTrackerSlot = true;
            break;
        }
    }
    CHECK(foundTrackerSlot);

    // Vettore notes before bar3Start and all non-Vettore notes stay musically unchanged (eventId shifts after bar 3)
    const auto normalizeEventId = [](MusicIntentEvent e) noexcept {
        e.eventId = 0ULL;
        return e;
    };
    std::vector<MusicIntentEvent> nonVettoreOff;
    std::vector<MusicIntentEvent> nonVettoreOn;
    std::vector<MusicIntentEvent> preBar3VettoreOff;
    std::vector<MusicIntentEvent> preBar3VettoreOn;
    for (const auto& e : intentsOff) {
        if (e.role != MusicRole::Vettore) {
            nonVettoreOff.push_back(normalizeEventId(e));
        } else if (e.sampleFrame < bar3Start) {
            MusicIntentEvent trimmed = normalizeEventId(e);
            if (trimmed.sampleFrame + trimmed.durationFrames > bar3Start) {
                trimmed.durationFrames = static_cast<std::uint32_t>(bar3Start - trimmed.sampleFrame);
            }
            preBar3VettoreOff.push_back(trimmed);
        }
    }
    for (const auto& e : intentsOn) {
        if (e.role != MusicRole::Vettore) {
            nonVettoreOn.push_back(normalizeEventId(e));
        } else if (e.sampleFrame < bar3Start) {
            preBar3VettoreOn.push_back(normalizeEventId(e));
        }
    }
    CHECK(nonVettoreOn == nonVettoreOff);
    CHECK(preBar3VettoreOn == preBar3VettoreOff);

    // (c) With MelodySource::AuthoredT3, resolveFinalBarToTonic false vs true produces identical intents & traces
    LevelFormM3Profile profT3 = prof102;
    profT3.useAuthoredT3 = true;
    const auto phrasesT3 = makeLevelFormM3Phrases(clock, profT3);
    MusicPlanner plannerT3{cfg};
    plannerT3.setFormPlan(makeLevelFormM3Form(profT3));
    for (std::uint32_t i = 0; i < 9U; ++i) {
        plannerT3.planPhrase(phrasesT3[i], clock, 0ULL, static_cast<std::uint64_t>(phrasesT3[i].sectionIndex) + 1ULL,
                             scratch, nullptr);
    }
    const auto cpT3After8 = plannerT3.createCheckpoint();

    PhrasePlan p9T3Off = phrasesT3[9];
    p9T3Off.resolveFinalBarToTonic = false;
    std::vector<MusicIntentEvent> intentsT3Off;
    plannerT3.planPhrase(p9T3Off, clock, 0ULL, 3ULL, intentsT3Off, nullptr);
    const PhraseDecisionTrace traceT3Off = plannerT3.decisionTraces().back();

    plannerT3.restoreCheckpoint(cpT3After8);
    PhrasePlan p9T3On = phrasesT3[9];
    p9T3On.resolveFinalBarToTonic = true;
    std::vector<MusicIntentEvent> intentsT3On;
    plannerT3.planPhrase(p9T3On, clock, 0ULL, 3ULL, intentsT3On, nullptr);
    const PhraseDecisionTrace traceT3On = plannerT3.decisionTraces().back();

    CHECK(intentsT3On == intentsT3Off);
    CHECK(traceT3On == traceT3Off);
    CHECK_FALSE(traceT3On.finalBarTonicResolved);
    CHECK_FALSE(traceT3On.finalBarTonicRejected);
}

TEST_CASE("DIF-M32E-07 & DIF-M32E-08: applyFinalBarTonicResolution octave rounding, Corpo ceiling, and horizon rejection",
          "[music_planner]") {
    const TempoMap tm120{
        .bpm = RationalBpm{120U, 1U},
        .timeSignatureNum = 4U,
        .timeSignatureDen = 4U,
        .subdivisionsPerBeat = 4U,
        .beatsPerBar = 4U,
        .barsPerPhrase = 4U
    };
    const auto clockOpt = MusicClock::create(core::kSampleRate, tm120);
    REQUIRE(clockOpt.has_value());
    const MusicClock& clock = *clockOpt;

    const auto findLastVettore = [](const std::vector<MusicIntentEvent>& intents) -> MusicIntentEvent {
        bool found = false;
        MusicIntentEvent best{};
        for (const auto& e : intents) {
            if (e.role == MusicRole::Vettore) {
                if (!found || e.sampleFrame > best.sampleFrame ||
                    (e.sampleFrame == best.sampleFrame && e.eventId > best.eventId)) {
                    best = e;
                    found = true;
                }
            }
        }
        REQUIRE(found);
        return best;
    };

    const auto findPrevVettore = [](const std::vector<MusicIntentEvent>& intents,
                                    std::uint64_t barStart) -> MusicIntentEvent {
        bool found = false;
        MusicIntentEvent best{};
        for (const auto& e : intents) {
            if (e.role == MusicRole::Vettore && e.sampleFrame < barStart) {
                if (!found || e.sampleFrame > best.sampleFrame ||
                    (e.sampleFrame == best.sampleFrame && e.eventId > best.eventId)) {
                    best = e;
                    found = true;
                }
            }
        }
        REQUIRE(found);
        return best;
    };

    MusicPlannerConfig cfg{};
    cfg.runSeed = 100ULL;
    cfg.policyVersion = kPlannerPolicyVersion;
    cfg.candidateCount = 4U;
    cfg.sampleRate = static_cast<std::uint32_t>(core::kSampleRate);
    cfg.lookaheadFrames = AudioSchedulerConfig{}.lookaheadFrames;
    cfg.vettoreReadsChord = false;

    const ModalScale d4Dorian{62, ScaleMode::Dorian};
    const std::array<ChordSpec, 4> tonicChords{{
        ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
        ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
        ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
        ChordSpec{0, 2, 4, HarmonicFunction::Resolution, false}
    }};

    SECTION("1. Nearest octave rounds UP when diff >= 7 and copies non-default velocity/timbreParam") {
        Motif motif{};
        motif.motifId = 9001U;
        motif.targetRole = MusicRole::Vettore;
        motif.registerOctaveOffset = 1;
        motif.lengthSteps = 16U;
        motif.noteCount = 1U;
        motif.notes[0] = MotifNote{
            .scaleDegree = 5, // B4 (71) + 12 = B5 (83) -> diff from D (pc 2) = 9 >= 7 -> rounds up to D6 (86)
            .chromaticOffset = 0,
            .stepOffset = 0U,
            .durationSteps = 2U,
            .velocity = 0.63f,
            .isAnchor = false
        };

        FormPlan form{};
        form.sectionCount = 1U;
        form.sections[0] = SectionPlan{
            .sectionIndex = 0U,
            .startBar = 0U,
            .barCount = 4U,
            .tempoMap = tm120,
            .scale = d4Dorian,
            .baseTension = 0.0f,
            .sectionMotif = motif,
            .sustainPadIntoNextSection = false
        };

        PhrasePlan ph = MusicPlanner::makePhrasePlan(clock, form.sections[0], 0U, tonicChords, CadenceGoal::ModalResolution);
        ph.targetTension = 0.0f;
        ph.maskTrama = true;
        ph.recipeSet = CandidateRecipeSet::RepriseAPrime;
        ph.motifSource = MotifSource::SectionBase;
        ph.resolveFinalBarToTonic = true;

        MusicPlanner planner{cfg};
        planner.setFormPlan(form);
        std::vector<MusicIntentEvent> intents;
        planner.planPhrase(ph, clock, 0ULL, 1ULL, intents, nullptr);

        REQUIRE(planner.decisionTraces().size() == 1U);
        const PhraseDecisionTrace& trace = planner.decisionTraces()[0];
        REQUIRE_FALSE(trace.fallbackTriggered);

        const std::uint64_t bar3Start = clock.frameAtBar(3ULL);
        const MusicIntentEvent prev = findPrevVettore(intents, bar3Start);
        REQUIRE(pitchHzToMidiRounded(prev.pitchHz) == 83);

        const MusicIntentEvent last = findLastVettore(intents);
        CHECK(last.sampleFrame == bar3Start);
        CHECK(pitchHzToMidiRounded(last.pitchHz) == 86);
        CHECK(last.velocity == 0.63f);
        CHECK(last.timbreParam == 0.60f);
        CHECK(trace.finalBarTonicResolved);
        CHECK_FALSE(trace.finalBarTonicRejected);
    }

    SECTION("2. Exact 6-semitone tie rounds DOWN (diff == 6)") {
        Motif motif{};
        motif.motifId = 9002U;
        motif.targetRole = MusicRole::Vettore;
        motif.registerOctaveOffset = 1;
        motif.lengthSteps = 16U;
        motif.noteCount = 1U;
        motif.notes[0] = MotifNote{
            .scaleDegree = 3, // G4 (67) + 12 + 1 = G#5 (80) -> diff from D (pc 2) = 6 -> rounds down to D5 (74)
            .chromaticOffset = 1,
            .stepOffset = 0U,
            .durationSteps = 2U,
            .velocity = 0.72f,
            .isAnchor = true
        };

        FormPlan form{};
        form.sectionCount = 1U;
        form.sections[0] = SectionPlan{
            .sectionIndex = 0U,
            .startBar = 0U,
            .barCount = 4U,
            .tempoMap = tm120,
            .scale = d4Dorian,
            .baseTension = 0.0f,
            .sectionMotif = motif,
            .sustainPadIntoNextSection = false
        };

        PhrasePlan ph = MusicPlanner::makePhrasePlan(clock, form.sections[0], 0U, tonicChords, CadenceGoal::ModalResolution);
        ph.targetTension = 0.0f;
        ph.maskTrama = true;
        ph.recipeSet = CandidateRecipeSet::RepriseAPrime;
        ph.motifSource = MotifSource::SectionBase;
        ph.resolveFinalBarToTonic = true;

        MusicPlanner planner{cfg};
        planner.setFormPlan(form);
        std::vector<MusicIntentEvent> intents;
        planner.planPhrase(ph, clock, 0ULL, 1ULL, intents, nullptr);

        REQUIRE(planner.decisionTraces().size() == 1U);
        const PhraseDecisionTrace& trace = planner.decisionTraces()[0];
        REQUIRE_FALSE(trace.fallbackTriggered);

        const std::uint64_t bar3Start = clock.frameAtBar(3ULL);
        const MusicIntentEvent prev = findPrevVettore(intents, bar3Start);
        const std::int32_t prevMidi = pitchHzToMidiRounded(prev.pitchHz);
        REQUIRE(prevMidi == 80);
        REQUIRE(pitchClassMod12(prevMidi - 2) == 6);

        const MusicIntentEvent last = findLastVettore(intents);
        CHECK(pitchHzToMidiRounded(last.pitchHz) == 74);
        CHECK(trace.finalBarTonicResolved);
        CHECK_FALSE(trace.finalBarTonicRejected);
    }

    SECTION("3. Target tonic equal to sounding Corpo upper voice is lifted by +12 semitones") {
        Motif motif{};
        motif.motifId = 9003U;
        motif.targetRole = MusicRole::Vettore;
        motif.registerOctaveOffset = 0;
        motif.lengthSteps = 16U;
        motif.noteCount = 1U;
        motif.notes[0] = MotifNote{
            .scaleDegree = 5, // B4 (71) -> nearest A (pc 9) is A4 (69), equal to bar-0 open pad upper voice A4 (69)
            .chromaticOffset = 0,
            .stepOffset = 0U,
            .durationSteps = 2U,
            .velocity = 0.78f,
            .isAnchor = false
        };

        FormPlan form{};
        form.sectionCount = 1U;
        form.sections[0] = SectionPlan{
            .sectionIndex = 0U,
            .startBar = 0U,
            .barCount = 4U,
            .tempoMap = tm120,
            .scale = d4Dorian,
            .baseTension = 0.0f,
            .sectionMotif = motif,
            .sustainPadIntoNextSection = false
        };

        const std::array<ChordSpec, 4> openPadToDominant{{
            ChordSpec{0, 2, 4, HarmonicFunction::Stability, true},  // open pad (D3=50, A4=69) held across phrase
            ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
            ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
            ChordSpec{4, 6, 1, HarmonicFunction::Resolution, false} // root = A4 (69)
        }};

        PhrasePlan ph = MusicPlanner::makePhrasePlan(clock, form.sections[0], 0U, openPadToDominant, CadenceGoal::ModalResolution);
        ph.targetTension = 0.0f;
        ph.maskTrama = true;
        ph.recipeSet = CandidateRecipeSet::RepriseAPrime;
        ph.motifSource = MotifSource::SectionBase;
        ph.resolveFinalBarToTonic = true;

        MusicPlanner planner{cfg};
        planner.setFormPlan(form);
        std::vector<MusicIntentEvent> intents;
        planner.planPhrase(ph, clock, 0ULL, 1ULL, intents, nullptr);

        REQUIRE(planner.decisionTraces().size() == 1U);
        const PhraseDecisionTrace& trace = planner.decisionTraces()[0];
        REQUIRE_FALSE(trace.fallbackTriggered);

        const std::uint64_t bar3Start = clock.frameAtBar(3ULL);
        std::int32_t corpoUpper = -1;
        for (const auto& e : intents) {
            if (e.role == MusicRole::Corpo && e.lane == VoiceLane::Default) {
                const std::uint64_t end = (e.durationFrames > 0U) ? (e.sampleFrame + e.durationFrames) : ph.endFrame;
                if (e.sampleFrame <= bar3Start && bar3Start < end) {
                    corpoUpper = (std::max)(corpoUpper, pitchHzToMidiRounded(e.pitchHz));
                }
            }
        }
        REQUIRE(corpoUpper == 69);

        const MusicIntentEvent prev = findPrevVettore(intents, bar3Start);
        const std::int32_t prevMidi = pitchHzToMidiRounded(prev.pitchHz);
        REQUIRE(prevMidi == 71);
        const std::int32_t rootPc = pitchClassMod12(chordToneMidi(ph.scale, ph.chords[3], ph.chords[3].rootDegree));
        const std::int32_t diff = pitchClassMod12(prevMidi - rootPc);
        const std::int32_t nearestTonic = (diff <= 6) ? (prevMidi - diff) : (prevMidi + (12 - diff));
        REQUIRE(nearestTonic == corpoUpper);

        const MusicIntentEvent last = findLastVettore(intents);
        CHECK(pitchHzToMidiRounded(last.pitchHz) == 81); // 69 + 12
        CHECK(trace.finalBarTonicResolved);
        CHECK_FALSE(trace.finalBarTonicRejected);
    }

    SECTION("4. Horizon rejection (committedHorizonFrame > barStart) sets finalBarTonicRejected without fallback") {
        // Note on music_planner.cpp:2275-2277: generateCandidates (music_planner.cpp:1389-1391) clamps
        // offStep <= steps, so any Vettore note in b < lastBar already ends <= barStart; the duration
        // truncation guard at music_planner.cpp:2275-2277 is defensive and unreachable via planPhrase.
        Motif motif{};
        motif.motifId = 9004U;
        motif.targetRole = MusicRole::Vettore;
        motif.registerOctaveOffset = 0;
        motif.lengthSteps = 16U;
        motif.noteCount = 1U;
        motif.notes[0] = MotifNote{
            .scaleDegree = 4,
            .chromaticOffset = 0,
            .stepOffset = 4U,
            .durationSteps = 2U,
            .velocity = 0.80f,
            .isAnchor = true
        };

        FormPlan form{};
        form.sectionCount = 1U;
        form.sections[0] = SectionPlan{
            .sectionIndex = 0U,
            .startBar = 0U,
            .barCount = 1U,
            .tempoMap = tm120,
            .scale = d4Dorian,
            .baseTension = 0.0f,
            .sectionMotif = motif,
            .sustainPadIntoNextSection = false
        };

        PhrasePlan ph{};
        ph.sectionIndex = 0U;
        ph.phraseIndex = 0U;
        ph.startBar = 0U;
        ph.barCount = 1U;
        ph.startFrame = clock.frameAtBar(0ULL);
        ph.endFrame = clock.frameAtBar(1ULL);
        ph.scale = d4Dorian;
        ph.chords = tonicChords;
        ph.targetTension = 0.0f;
        ph.cadenceGoal = CadenceGoal::ModalResolution;
        ph.delayCorpoOnsetByOneBeat = true;
        ph.maskTrama = true;
        ph.metricState = MetricState::Spostato;
        ph.pulsoDisplacementSteps = 1;
        ph.motifSource = MotifSource::SectionBase;
        ph.recipeSet = CandidateRecipeSet::RepriseAPrime;
        ph.resolveFinalBarToTonic = true;

        constexpr std::uint64_t kCommittedHorizon = 1ULL;
        MusicPlanner planner{cfg};
        planner.setFormPlan(form);
        std::vector<MusicIntentEvent> intents;
        planner.planPhrase(ph, clock, kCommittedHorizon, 1ULL, intents, nullptr);

        REQUIRE(planner.decisionTraces().size() == 1U);
        const PhraseDecisionTrace& trace = planner.decisionTraces()[0];
        REQUIRE_FALSE(trace.fallbackTriggered);
        CHECK_FALSE(trace.finalBarTonicResolved);
        CHECK(trace.finalBarTonicRejected);
        for (const auto& e : intents) {
            if (e.role == MusicRole::Vettore) {
                CHECK(e.sampleFrame >= kCommittedHorizon);
            }
        }
    }
}

TEST_CASE("NT-13: all 1536 LevelFormM3_v1 profiles yield 1536 distinct fingerprints, 0 boundary Corpo Rule-2 steals, and Vettore <= MIDI 86",
          "[music_planner][slow]") {
    std::array<MusicClock, 4> clocksByTempoPair{};
    for (std::uint8_t t = 0U; t < 4U; ++t) {
        LevelFormM3Profile tp{};
        tp.tempoPairIndex = t;
        const auto cOpt = makeLevelFormM3Clock(tp);
        REQUIRE(cOpt.has_value());
        clocksByTempoPair[t] = *cOpt;
    }

    std::map<std::uint64_t, std::vector<std::uint32_t>> byHash;
    for (std::uint32_t idx = 0U; idx < kLevelFormM3ProfileCount; ++idx) {
        const LevelFormM3Profile profile = levelFormM3ProfileFromIndex(idx);
        const LevelFormM3PlanResult plan = planLevelFormM3(100ULL, profile);
        CAPTURE(idx);
        REQUIRE(plan.valid);
        CHECK(plan.fallbackPhraseCount == 0U);
        CHECK(plan.durationSeconds >= 60.0);
        CHECK(plan.durationSeconds <= 90.0);
        CHECK(plan.totalRule2Steals == 0U);
        CHECK(plan.boundaryCorpoRule2Steals == 0U);
        CHECK(plan.maxVettoreMidi <= 86);

        REQUIRE(plan.traces.size() == kLevelFormM3PhraseCount);
        for (std::size_t i = 0U; i < kLevelFormM3PhraseCount; ++i) {
            CAPTURE(i);
            CHECK(plan.traces[i].finalBarTonicResolved == ((i == 9U) && !profile.useAuthoredT3));
            CHECK_FALSE(plan.traces[i].finalBarTonicRejected);
        }

        bool hasVettore9 = false;
        MusicIntentEvent lastVettore9{};
        for (const auto& e : plan.intentsPerPhrase[9]) {
            if (e.role == MusicRole::Vettore) {
                if (!hasVettore9 || e.sampleFrame > lastVettore9.sampleFrame ||
                    (e.sampleFrame == lastVettore9.sampleFrame && e.eventId > lastVettore9.eventId)) {
                    lastVettore9 = e;
                    hasVettore9 = true;
                }
            }
        }
        REQUIRE(hasVettore9);

        const MusicClock& clock = clocksByTempoPair[profile.tempoPairIndex];
        const std::uint64_t threeBeatsFrames =
            clock.frameAtBeat(39ULL * 4ULL + 3ULL) - clock.frameAtBeat(39ULL * 4ULL);
        CHECK(lastVettore9.durationFrames >= threeBeatsFrames);

        const ChordSpec& finalChord = plan.phrases[9].chords[3];
        const ModalScale& finalScale = plan.phrases[9].scale;
        const std::int32_t lastPc = pitchClassMod12(pitchHzToMidiRounded(lastVettore9.pitchHz));
        const std::int32_t rootPc = pitchClassMod12(chordToneMidi(finalScale, finalChord, finalChord.rootDegree));
        const std::int32_t thirdPc = pitchClassMod12(chordToneMidi(finalScale, finalChord, finalChord.thirdDegree));
        const std::int32_t fifthPc = pitchClassMod12(chordToneMidi(finalScale, finalChord, finalChord.fifthDegree));
        const bool inFinalTriad = (lastPc == rootPc || lastPc == thirdPc || lastPc == fifthPc);
        CHECK(inFinalTriad);
        if (!profile.useAuthoredT3) {
            CHECK(lastPc == rootPc);
        }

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
        CHECK(res.tempoAckA.status == AudioCommandStatus::Applied);
        CHECK(res.tempoAckB.status == AudioCommandStatus::Applied);
        CHECK(res.tempoAckAPrime.status == AudioCommandStatus::Applied);
        CHECK(res.stopAck.status == AudioCommandStatus::Applied);
        CHECK(res.backpressureDrops == 0ULL);
        CHECK(res.deferredScheduledEvents == 0ULL);
        CHECK(res.droppedScheduledEvents == 0ULL);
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
    CHECK(res.tempoAckA.status == AudioCommandStatus::Applied);
    CHECK(res.tempoAckB.status == AudioCommandStatus::Applied);
    CHECK(res.tempoAckAPrime.status == AudioCommandStatus::Applied);
    CHECK(res.stopAck.status == AudioCommandStatus::Applied);
    CHECK(res.backpressureDrops == 0ULL);
    CHECK(res.deferredScheduledEvents == 0ULL);
    CHECK(res.droppedScheduledEvents == 0ULL);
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
    CHECK(manifest.at("tempo_ack_a").at("status") == "Applied");
    CHECK(manifest.at("tempo_ack_a").at("sample_frame").get<std::uint64_t>() == 0ULL);
    CHECK(manifest.at("tempo_ack_a").at("transport_epoch").get<std::uint64_t>() == 2ULL);
    CHECK(manifest.at("tempo_ack_b").at("status") == "Applied");
    CHECK(manifest.at("tempo_ack_b").at("transport_epoch").get<std::uint64_t>() == 3ULL);
    CHECK(manifest.at("tempo_ack_a_prime").at("status") == "Applied");
    CHECK(manifest.at("tempo_ack_a_prime").at("transport_epoch").get<std::uint64_t>() == 4ULL);
    CHECK(manifest.at("stop_ack").at("status") == "Applied");
    CHECK(manifest.at("backpressure_drops").get<std::uint64_t>() == 0ULL);
    CHECK(manifest.at("deferred_scheduled_events").get<std::uint64_t>() == 0ULL);
    CHECK(manifest.at("dropped_scheduled_events").get<std::uint64_t>() == 0ULL);
    CHECK(manifest.at("wav_sha256") == res.wavSha256);
}
