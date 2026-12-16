#include <catch2/catch_test_macros.hpp>

#include "level_form_m3.h"
#include "music_clock.h"
#include "music_pattern_bridge.h"
#include "music_planner.h"
#include "random_key.h"
#include "sim_time.h"
#include "stable_random.h"

#include <array>
#include <cstdint>
#include <tuple>
#include <utility>
#include <vector>

using namespace cymatica;
using namespace cymatica::audio;

namespace {

TempoMap makeMeterTempoMap(std::uint32_t num, std::uint32_t den, std::uint32_t bpmNum, std::uint32_t bpmDen = 1U) {
    return TempoMap{
        .bpm = RationalBpm{bpmNum, bpmDen},
        .timeSignatureNum = num,
        .timeSignatureDen = den,
        .subdivisionsPerBeat = 4U,
        .beatsPerBar = num,
        .barsPerPhrase = 4U
    };
}

PhrasePlan makeSyntheticPhrase(const MusicClock& clock,
                               std::uint32_t sectionIndex,
                               std::uint32_t phraseIndex,
                               std::uint32_t startBar,
                               const ModalScale& scale,
                               const std::array<ChordSpec, 4>& chords) {
    PhrasePlan ph{};
    ph.sectionIndex = sectionIndex;
    ph.phraseIndex = phraseIndex;
    ph.startBar = startBar;
    ph.barCount = 4U;
    ph.startFrame = clock.frameAtBar(startBar);
    ph.endFrame = clock.frameAtBar(static_cast<std::uint64_t>(startBar) + 4ULL);
    ph.scale = scale;
    ph.chords = chords;
    ph.targetTension = 0.4f;
    return ph;
}

std::array<ChordSpec, 4> constantTriadChords(HarmonicFunction f0 = HarmonicFunction::Stability,
                                             HarmonicFunction f1 = HarmonicFunction::Stability,
                                             HarmonicFunction f2 = HarmonicFunction::Stability,
                                             HarmonicFunction f3 = HarmonicFunction::Stability) {
    return {
        ChordSpec{0, 2, 4, f0, false, 0},
        ChordSpec{0, 2, 4, f1, false, 0},
        ChordSpec{0, 2, 4, f2, false, 0},
        ChordSpec{0, 2, 4, f3, false, 0}
    };
}

} // namespace

TEST_CASE("sixteenthOnsetMask maps downbeat, boundaries, intermediate frames, masks unused bits, and counts Bass in Corpo",
          "[music_planner]") {
    struct MeterCase {
        std::uint32_t num;
        std::uint32_t den;
        std::uint32_t bpm;
        std::uint32_t expectedSixteenthsPerBar;
        std::uint8_t expectedBarsPerSlot;
        std::uint8_t expectedSlotCount;
    };

    const std::array<MeterCase, 3> cases{{
        {4U, 4U, 120U, 16U, 2U, 2U},
        {3U, 8U, 137U, 6U, 4U, 1U},
        {8U, 4U, 120U, 32U, 2U, 2U}
    }};

    for (const auto& mc : cases) {
        CAPTURE(mc.num, mc.den, mc.bpm);
        const auto clockOpt = MusicClock::create(core::kSampleRate, makeMeterTempoMap(mc.num, mc.den, mc.bpm));
        REQUIRE(clockOpt.has_value());
        const MusicClock& clock = *clockOpt;

        const PhrasePlan phrase = makeSyntheticPhrase(
            clock, 0U, 0U, 0U, ModalScale{62, ScaleMode::Dorian}, constantTriadChords());
        PhraseDecisionTrace trace{};
        trace.targetTensionMilli = 400;

        // First obtain the exact grid with empty intents
        const auto gridCtxOpt = buildPhraseMusicContext({
            .clock = clock,
            .phrase = phrase,
            .trace = trace,
            .intents = {}
        });
        REQUIRE(gridCtxOpt.has_value());
        const core::PhraseMusicContext& grid = *gridCtxOpt;
        REQUIRE(grid.barsPerSlot == mc.expectedBarsPerSlot);
        REQUIRE(grid.slotCount == mc.expectedSlotCount);
        for (std::size_t b = 0; b < core::kPhraseBars; ++b) {
            REQUIRE(grid.sixteenthsPerBar[b] == mc.expectedSixteenthsPerBar);
        }

        const std::uint32_t spb = mc.expectedSixteenthsPerBar;
        const std::size_t bar0Offset = core::kLeadSixteenths;
        const std::size_t bar1Offset = core::kLeadSixteenths + spb;
        const std::size_t bar3Offset = core::kLeadSixteenths + 3U * spb;

        const std::uint32_t midIdx = (spb > 2U) ? 2U : 0U;
        const std::uint64_t midStart = grid.gridSixteenthFrames[bar1Offset + midIdx];
        const std::uint64_t midNext = grid.gridSixteenthFrames[bar1Offset + midIdx + 1U];
        REQUIRE(midNext > midStart + 2ULL);

        std::vector<MusicIntentEvent> intents{
            // Bar 0: Pulso downbeat (bit 0) and out-of-range endFrame (ignored)
            MusicIntentEvent{.eventId = 1, .sampleFrame = phrase.startFrame, .role = MusicRole::Pulso,
                             .pitchHz = 65.41f, .velocity = 0.9f, .durationFrames = 400U},
            MusicIntentEvent{.eventId = 2, .sampleFrame = phrase.endFrame, .role = MusicRole::Pulso,
                             .pitchHz = 65.41f, .velocity = 0.9f, .durationFrames = 400U},
            // Bar 0: Pulso on last sixteenth (spb - 1)
            MusicIntentEvent{.eventId = 3, .sampleFrame = grid.gridSixteenthFrames[bar0Offset + spb - 1U],
                             .role = MusicRole::Pulso, .pitchHz = 65.41f, .velocity = 0.8f, .durationFrames = 400U},
            // Bar 1: Pulso strictly inside intermediate sixteenth midIdx (at midStart + 1 and midNext - 1)
            MusicIntentEvent{.eventId = 4, .sampleFrame = midStart + 1ULL,
                             .role = MusicRole::Pulso, .pitchHz = 65.41f, .velocity = 0.6f, .durationFrames = 400U},
            MusicIntentEvent{.eventId = 5, .sampleFrame = midNext - 1ULL,
                             .role = MusicRole::Pulso, .pitchHz = 65.41f, .velocity = 0.4f, .durationFrames = 400U},
            // Bar 0: Corpo open pad (Default, duration 0) + Corpo Bass (VoiceLane::Bass) on sixteenth 1
            MusicIntentEvent{.eventId = 6, .sampleFrame = grid.gridSixteenthFrames[bar0Offset],
                             .role = MusicRole::Corpo, .lane = VoiceLane::Default,
                             .pitchHz = midiNoteToPitchHz(62), .velocity = 0.7f, .durationFrames = 0U},
            MusicIntentEvent{.eventId = 7, .sampleFrame = grid.gridSixteenthFrames[bar0Offset + 1U],
                             .role = MusicRole::Corpo, .lane = VoiceLane::Bass,
                             .pitchHz = midiNoteToPitchHz(38), .velocity = 0.85f, .durationFrames = 1200U},
            // Bar 3: Vettore ascending contour
            MusicIntentEvent{.eventId = 8, .sampleFrame = grid.gridSixteenthFrames[bar3Offset],
                             .role = MusicRole::Vettore, .pitchHz = midiNoteToPitchHz(62),
                             .velocity = 0.75f, .durationFrames = 800U},
            MusicIntentEvent{.eventId = 9, .sampleFrame = grid.gridSixteenthFrames[bar3Offset + spb - 1U],
                             .role = MusicRole::Vettore, .pitchHz = midiNoteToPitchHz(74),
                             .velocity = 0.85f, .durationFrames = 800U}
        };

        // Also test ignoring an intent strictly before startFrame when startBar > 0
        const auto ctxOpt = buildPhraseMusicContext({
            .clock = clock,
            .phrase = phrase,
            .trace = trace,
            .intents = intents
        });
        REQUIRE(ctxOpt.has_value());
        const core::PhraseMusicContext& ctx = *ctxOpt;

        CHECK(ctx.sixteenthOnsetMask[static_cast<std::size_t>(MusicRole::Pulso)][0] ==
              ((std::uint32_t{1} << 0U) | (std::uint32_t{1} << (spb - 1U))));
        CHECK(ctx.sixteenthOnsetMask[static_cast<std::size_t>(MusicRole::Pulso)][1] ==
              (std::uint32_t{1} << midIdx));
        CHECK(ctx.sixteenthOnsetMask[static_cast<std::size_t>(MusicRole::Corpo)][0] ==
              ((std::uint32_t{1} << 0U) | (std::uint32_t{1} << 1U)));
        CHECK(ctx.sixteenthOnsetMask[static_cast<std::size_t>(MusicRole::Vettore)][3] ==
              ((std::uint32_t{1} << 0U) | (std::uint32_t{1} << (spb - 1U))));

        // Unused bits >= sixteenthsPerBar[bar] must always be 0
        for (std::size_t r = 0; r < core::kMusicRoleCount; ++r) {
            for (std::size_t b = 0; b < core::kPhraseBars; ++b) {
                const std::uint32_t validMask = (ctx.sixteenthsPerBar[b] >= 32U)
                    ? 0xFFFFFFFFU
                    : ((std::uint32_t{1} << ctx.sixteenthsPerBar[b]) - 1U);
                CHECK((ctx.sixteenthOnsetMask[r][b] & ~validMask) == 0U);
            }
        }

        // Bass counts in Corpo + slotBassOnsetCount
        CHECK(ctx.slotBassOnsetCount[0] == 1U);
        CHECK(ctx.slotRoleOnsetCount[0][static_cast<std::size_t>(MusicRole::Corpo)] == 2U);
        CHECK(ctx.slotHasOpenPad[0]);
        if (ctx.slotCount == 2U) {
            CHECK(ctx.slotHasOpenPad[1]);
        }

        const std::size_t lastSlot = static_cast<std::size_t>(ctx.slotCount) - 1U;
        CHECK(ctx.slotPitchSpanSemitones[lastSlot][static_cast<std::size_t>(MusicRole::Vettore)] == 12U);
        CHECK(ctx.motifContourSign == 1);
    }

    // Also verify strictly before startFrame (< phrase.startFrame) is ignored when startBar > 0
    const auto clockOpt = MusicClock::create(core::kSampleRate, makeMeterTempoMap(4U, 4U, 120U));
    REQUIRE(clockOpt.has_value());
    const PhrasePlan p1 = makeSyntheticPhrase(*clockOpt, 0U, 1U, 4U, ModalScale{62, ScaleMode::Dorian}, constantTriadChords());
    PhraseDecisionTrace t1{};
    const std::array<MusicIntentEvent, 2> edgeIntents{{
        MusicIntentEvent{.eventId = 10, .sampleFrame = p1.startFrame - 1ULL, .role = MusicRole::Pulso, .durationFrames = 400U},
        MusicIntentEvent{.eventId = 11, .sampleFrame = p1.endFrame, .role = MusicRole::Pulso, .durationFrames = 400U}
    }};
    const auto ctxEdge = buildPhraseMusicContext({.clock = *clockOpt, .phrase = p1, .trace = t1, .intents = edgeIntents});
    REQUIRE(ctxEdge.has_value());
    CHECK(ctxEdge->slotTotalOnsets[0] == 0U);
    CHECK(ctxEdge->slotTotalOnsets[1] == 0U);
    CHECK(ctxEdge->sixteenthOnsetMask[0][0] == 0U);
}

TEST_CASE("buildPhraseMusicContext fills 145-entry sixteenth grid, leadSixteenthCount, tempo transitions, and rejects invalid inputs",
          "[music_planner]") {
    SECTION("Phrase 0 in 4/4 has leadSixteenthCount == 0 and zeros outside [16, 80]") {
        const auto clockOpt = MusicClock::create(core::kSampleRate, makeMeterTempoMap(4U, 4U, 120U));
        REQUIRE(clockOpt.has_value());
        const PhrasePlan ph = makeSyntheticPhrase(*clockOpt, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
        const auto ctx = buildPhraseMusicContext({.clock = *clockOpt, .phrase = ph, .trace = {}, .intents = {}});
        REQUIRE(ctx.has_value());
        CHECK(ctx->leadSixteenthCount == 0U);
        CHECK(ctx->phraseSixteenthCount == 64U);
        CHECK(ctx->gridSixteenthFrames[16] == ph.startFrame);
        CHECK(ctx->gridSixteenthFrames[16 + 64] == ph.endFrame);
        for (std::size_t i = 0; i < core::kGridSixteenthCount; ++i) {
            if (i < 16U || i > 80U) {
                CHECK_FALSE(ctx->hasGridIndex(i));
                CHECK(ctx->gridSixteenthFrames[i] == 0ULL);
            } else {
                CHECK(ctx->hasGridIndex(i));
                CHECK(ctx->gridSixteenthFrames[i] == 6000ULL * (i - 16U));
            }
        }
    }

    SECTION("Phrase 1 in 1/16 has leadSixteenthCount == 4 and barsPerSlot == 4") {
        const auto clockOpt = MusicClock::create(core::kSampleRate, makeMeterTempoMap(1U, 16U, 120U));
        REQUIRE(clockOpt.has_value());
        const PhrasePlan ph = makeSyntheticPhrase(*clockOpt, 0U, 1U, 4U, ModalScale{}, constantTriadChords());
        const auto ctx = buildPhraseMusicContext({.clock = *clockOpt, .phrase = ph, .trace = {}, .intents = {}});
        REQUIRE(ctx.has_value());
        CHECK(ctx->leadSixteenthCount == 4U);
        CHECK(ctx->phraseSixteenthCount == 4U);
        CHECK(ctx->barsPerSlot == 4U);
        CHECK(ctx->slotCount == 1U);
        CHECK(ctx->gridSixteenthFrames[16] == ph.startFrame);
        CHECK(ctx->gridSixteenthFrames[20] == ph.endFrame);
        for (std::size_t i = 0; i < core::kGridSixteenthCount; ++i) {
            if (i < 12U || i > 20U) {
                CHECK_FALSE(ctx->hasGridIndex(i));
                CHECK(ctx->gridSixteenthFrames[i] == 0ULL);
            } else {
                CHECK(ctx->hasGridIndex(i));
                CHECK(ctx->gridSixteenthFrames[i] == 6000ULL * (i - 12U));
            }
        }
    }

    SECTION("Steady-state 4/4 has leadSixteenthCount == 16 and handles A->B tempo change seamlessly") {
        auto clockOpt = MusicClock::create(core::kSampleRate, makeMeterTempoMap(4U, 4U, 120U));
        REQUIRE(clockOpt.has_value());
        MusicClock clock = *clockOpt;
        const std::uint64_t boundaryB = clock.frameAtBar(4ULL); // 384,000
        REQUIRE(clock.setTempoMap(makeMeterTempoMap(4U, 4U, 150U), boundaryB));

        const PhrasePlan ph = makeSyntheticPhrase(clock, 1U, 0U, 4U, ModalScale{55, ScaleMode::Aeolian}, constantTriadChords());
        const auto ctx = buildPhraseMusicContext({
            .clock = clock,
            .phrase = ph,
            .trace = {},
            .intents = {},
            .globalPhraseIndex = 1U,
            .transportEpoch = 2ULL
        });
        REQUIRE(ctx.has_value());
        CHECK(ctx->leadSixteenthCount == 16U);
        CHECK(ctx->phraseSixteenthCount == 64U);
        CHECK(ctx->transportEpoch == 2ULL);
        CHECK(ctx->gridSixteenthFrames[16] == boundaryB);
        CHECK(ctx->gridSixteenthFrames[80] == ph.endFrame);

        // Lead sixteenths [0..15] are at 120 BPM (6000 frames/step) ending at boundaryB
        for (std::size_t i = 0; i < 16U; ++i) {
            CHECK(ctx->hasGridIndex(i));
            CHECK(ctx->gridSixteenthFrames[i] == boundaryB - (16ULL - i) * 6000ULL);
        }
        // Phrase sixteenths [16..80] are at 150 BPM (4800 frames/step)
        for (std::size_t i = 16U; i <= 80U; ++i) {
            CHECK(ctx->hasGridIndex(i));
            CHECK(ctx->gridSixteenthFrames[i] == boundaryB + (i - 16ULL) * 4800ULL);
        }
        for (std::size_t i = 81U; i < core::kGridSixteenthCount; ++i) {
            CHECK_FALSE(ctx->hasGridIndex(i));
            CHECK(ctx->gridSixteenthFrames[i] == 0ULL);
        }
    }

    SECTION("Returns nullopt on invalid barCount, off-grid phrase, invalid sample rate, out-of-range BPM, or >32 sixteenths/bar") {
        const auto validClockOpt = MusicClock::create(core::kSampleRate, makeMeterTempoMap(4U, 4U, 120U));
        REQUIRE(validClockOpt.has_value());
        const MusicClock& validClock = *validClockOpt;

        // barCount != 4
        for (const std::uint32_t badBars : {0U, 3U, 5U}) {
            PhrasePlan ph = makeSyntheticPhrase(validClock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            ph.barCount = badBars;
            CHECK_FALSE(buildPhraseMusicContext({.clock = validClock, .phrase = ph, .trace = {}, .intents = {}}).has_value());
        }

        // Off-grid startFrame / endFrame
        {
            PhrasePlan ph = makeSyntheticPhrase(validClock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            ph.startFrame += 1ULL;
            CHECK_FALSE(buildPhraseMusicContext({.clock = validClock, .phrase = ph, .trace = {}, .intents = {}}).has_value());
        }
        {
            PhrasePlan ph = makeSyntheticPhrase(validClock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            ph.endFrame -= 1ULL;
            CHECK_FALSE(buildPhraseMusicContext({.clock = validClock, .phrase = ph, .trace = {}, .intents = {}}).has_value());
        }

        // Non-48kHz clock
        {
            const auto clock44k = MusicClock::create(44100ULL, makeMeterTempoMap(4U, 4U, 120U));
            REQUIRE(clock44k.has_value());
            const PhrasePlan ph = makeSyntheticPhrase(*clock44k, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            CHECK_FALSE(buildPhraseMusicContext({.clock = *clock44k, .phrase = ph, .trace = {}, .intents = {}}).has_value());
        }

        // BPM < 40 or > 300
        struct BadTempo { std::uint32_t num; std::uint32_t den; };
        for (const BadTempo bt : {BadTempo{39U, 1U}, BadTempo{301U, 1U}, BadTempo{79U, 2U}, BadTempo{601U, 2U}}) {
            const auto badClock = MusicClock::create(core::kSampleRate, makeMeterTempoMap(4U, 4U, bt.num, bt.den));
            REQUIRE(badClock.has_value());
            const PhrasePlan ph = makeSyntheticPhrase(*badClock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            CHECK_FALSE(buildPhraseMusicContext({.clock = *badClock, .phrase = ph, .trace = {}, .intents = {}}).has_value());
        }

        // > 32 sixteenths/bar
        for (const std::pair<std::uint32_t, std::uint32_t> badMeter :
             {std::pair<std::uint32_t, std::uint32_t>{9U, 4U},
              std::pair<std::uint32_t, std::uint32_t>{5U, 2U},
              std::pair<std::uint32_t, std::uint32_t>{17U, 8U}}) {
            const auto badClock = MusicClock::create(core::kSampleRate, makeMeterTempoMap(badMeter.first, badMeter.second, 120U));
            if (badClock.has_value()) {
                const PhrasePlan ph = makeSyntheticPhrase(*badClock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
                CHECK_FALSE(buildPhraseMusicContext({.clock = *badClock, .phrase = ph, .trace = {}, .intents = {}}).has_value());
            }
        }
    }
}

TEST_CASE("NT-14: stream isolation, slotChordChanges, AuthoredT3 falsifiable test, and nextPhraseHasMusicalRest",
          "[music_planner]") {
    SECTION("DIF-M32E-01: independent profile oracle matches MusicForm/Harmony RandomKeys and resists Vfx/Cosmetic/AudioHumanization draws") {
        const std::array<core::PolicyVersionId, 2> policies{{
            kPlannerPolicyVersion,
            core::PolicyVersionId{1U, 0U, 99U, 0U}
        }};
        for (const core::PolicyVersionId& policy : policies) {
            const std::uint32_t policyU32 = policy.toU32();
            for (const std::uint64_t seed : {100ULL, 101ULL, 123ULL, 150ULL, 199ULL}) {
                CAPTURE(seed, policyU32);
                const auto drawForm = [&](std::uint32_t slot) noexcept -> std::uint64_t {
                    const core::RandomKey key{
                        seed,
                        static_cast<std::uint32_t>(core::StreamId::MusicForm),
                        core::deriveDecisionId(0U, 0U, 0U, slot, policyU32),
                        0U
                    };
                    return core::randomU64(key, policyU32);
                };

                LevelFormM3Profile expected{};
                expected.tempoPairIndex = static_cast<std::uint8_t>(drawForm(100U) % 4ULL);
                expected.tonicPairIndex = static_cast<std::uint8_t>(drawForm(101U) % 4ULL);
                expected.auraMotifA = (drawForm(102U) % 2ULL) != 0ULL;
                expected.auraMotifB = (drawForm(103U) % 2ULL) != 0ULL;
                expected.useAuthoredT3 = (drawForm(104U) % 2ULL) != 0ULL;
                expected.bDisplacementSteps = static_cast<std::uint8_t>(((drawForm(105U) % 2ULL) == 0ULL) ? 2U : 3U);
                expected.aPrimePulsoRest = (drawForm(106U) % 2ULL) != 0ULL;

                const core::RandomKey harmonyKey{
                    seed,
                    static_cast<std::uint32_t>(core::StreamId::Harmony),
                    core::deriveDecisionId(1U, 0U, 12U, 0U, policyU32),
                    0U
                };
                expected.bHarmony = static_cast<std::uint8_t>(core::randomU64(harmonyKey, policyU32) % 3ULL);

                const LevelFormM3Profile baseProfile = drawLevelFormM3Profile(seed, policy);
                CHECK(baseProfile == expected);

                const LevelFormM3PlanResult basePlan = planLevelFormM3(seed, baseProfile, policy);
                REQUIRE(basePlan.valid);

                // Consume non-gameplay / humanization streams
                volatile std::uint64_t sink = 0;
                for (std::uint32_t i = 0; i < 64U; ++i) {
                    for (const core::StreamId sid :
                         {core::StreamId::Vfx, core::StreamId::Cosmetic, core::StreamId::AudioHumanization}) {
                        const core::RandomKey key{seed, static_cast<std::uint32_t>(sid), i + 1ULL, i};
                        sink ^= core::randomU64(key, policyU32);
                        sink ^= static_cast<std::uint64_t>(core::randomRangeI32(key, -100, 100, policyU32));
                    }
                }
                (void)sink;

                const LevelFormM3Profile afterProfile = drawLevelFormM3Profile(seed, policy);
                const LevelFormM3PlanResult afterPlan = planLevelFormM3(seed, afterProfile, policy);
                REQUIRE(afterPlan.valid);
                CHECK(afterProfile == baseProfile);
                CHECK(afterPlan.contexts == basePlan.contexts);
                CHECK(afterPlan.contentFingerprint.sameContent(basePlan.contentFingerprint));
            }
        }
    }

    SECTION("slotChordChanges ignores HarmonicFunction-only changes, detects thirdChromaticOffset, and compares bar 0 with previousPhrase bar 3") {
        const auto clockOpt = MusicClock::create(core::kSampleRate, makeMeterTempoMap(4U, 4U, 120U));
        REQUIRE(clockOpt.has_value());
        const MusicClock& clock = *clockOpt;
        const ModalScale dorian{62, ScaleMode::Dorian};

        const PhrasePlan prevPhrase = makeSyntheticPhrase(
            clock, 0U, 0U, 0U, dorian,
            constantTriadChords(HarmonicFunction::Stability, HarmonicFunction::Preparation,
                                HarmonicFunction::Tension, HarmonicFunction::Resolution));

        // Bar 0 has same pitch classes as prevPhrase bar 3 (only HarmonicFunction differs) -> 0 changes
        // Bar 1 changes only HarmonicFunction -> 0 changes
        // Bar 2 changes chord to V (4, 6, 1) -> +1 change in slot 1
        // Bar 3 keeps V (4, 6, 1) but applies thirdChromaticOffset = +1 -> +1 change in slot 1
        const std::array<ChordSpec, 4> curChords{{
            ChordSpec{0, 2, 4, HarmonicFunction::Stability, false, 0},
            ChordSpec{0, 2, 4, HarmonicFunction::Tension, false, 0},
            ChordSpec{4, 6, 1, HarmonicFunction::Tension, false, 0},
            ChordSpec{4, 6, 1, HarmonicFunction::Tension, false, 1}
        }};
        const PhrasePlan curPhrase = makeSyntheticPhrase(clock, 0U, 1U, 4U, dorian, curChords);

        const auto ctxWithPrevSame = buildPhraseMusicContext({
            .clock = clock, .phrase = curPhrase, .trace = {}, .intents = {}, .previousPhrase = &prevPhrase
        });
        REQUIRE(ctxWithPrevSame.has_value());
        CHECK(ctxWithPrevSame->slotChordChanges[0] == 0U);
        CHECK(ctxWithPrevSame->slotChordChanges[1] == 2U);

        // Now make prevPhrase bar 3 a different triad: bar 0 must detect the cross-phrase change
        PhrasePlan prevDiff = prevPhrase;
        prevDiff.chords[3] = ChordSpec{3, 5, 0, HarmonicFunction::Preparation, false, 0};
        const auto ctxWithPrevDiff = buildPhraseMusicContext({
            .clock = clock, .phrase = curPhrase, .trace = {}, .intents = {}, .previousPhrase = &prevDiff
        });
        REQUIRE(ctxWithPrevDiff.has_value());
        CHECK(ctxWithPrevDiff->slotChordChanges[0] == 1U);
        CHECK(ctxWithPrevDiff->slotChordChanges[1] == 2U);

        // Without previousPhrase, bar 0 never counts as a change
        const auto ctxNoPrev = buildPhraseMusicContext({
            .clock = clock, .phrase = curPhrase, .trace = {}, .intents = {}, .previousPhrase = nullptr
        });
        REQUIRE(ctxNoPrev.has_value());
        CHECK(ctxNoPrev->slotChordChanges[0] == 0U);
        CHECK(ctxNoPrev->slotChordChanges[1] == 2U);
    }

    SECTION("AuthoredT3 falsifiable test: section B exposes ContourInversion and mutating discarded generator trace fields leaves PhraseMusicContext bit-identical") {
        LevelFormM3Profile authoredProfile{};
        authoredProfile.tempoPairIndex = 1U;
        authoredProfile.tonicPairIndex = 0U;
        authoredProfile.bHarmony = 2U;
        authoredProfile.useAuthoredT3 = true;

        const LevelFormM3PlanResult plan = planLevelFormM3(100ULL, authoredProfile);
        REQUIRE(plan.valid);

        // All 4 phrases of section B (global indices 3..6) must expose ContourInversion
        for (std::size_t i = 3U; i <= 6U; ++i) {
            CAPTURE(i);
            CHECK(plan.traces[i].melodySource == static_cast<std::uint8_t>(MelodySource::AuthoredT3));
            CHECK(plan.contexts[i].sectionIndex == 1U);
            CHECK(plan.contexts[i].effectiveMotifTransform == core::PhraseMotifTransform::ContourInversion);
            CHECK(plan.contexts[i].motifOrigin == ((i == 3U) ? core::PhraseMotifOrigin::SectionBase
                                                             : core::PhraseMotifOrigin::PreviousWinner));
        }

        // Recall opening on A' phrase 0 (global index 7)
        CHECK(plan.contexts[7].motifOrigin == core::PhraseMotifOrigin::RecallSectionOpening);
        CHECK(plan.contexts[7].effectiveMotifTransform == core::PhraseMotifTransform::Identity);

        const auto clockOpt = makeLevelFormM3Clock(authoredProfile);
        REQUIRE(clockOpt.has_value());
        const MusicClock& clock = *clockOpt;

        // Mutate every discarded generator recipe field in trace across A, B, A'
        for (std::size_t i = 0; i < kLevelFormM3PhraseCount; ++i) {
            PhraseDecisionTrace mutatedTrace = plan.traces[i];
            mutatedTrace.winningTransformKind = MotifTransformKind::Liquidation;
            mutatedTrace.winningTransformParam = 13;
            mutatedTrace.winningCandidateId = 0xDEADBEEFCAFEBABEULL;
            mutatedTrace.winningMotif.motifId = 0xBAD0F00DU;
            mutatedTrace.baseMotifId = 0x12345678U;
            mutatedTrace.lineageReset = !mutatedTrace.lineageReset;

            const auto ctxMutated = buildPhraseMusicContext({
                .clock = clock,
                .phrase = plan.phrases[i],
                .trace = mutatedTrace,
                .intents = plan.intentsPerPhrase[i],
                .previousPhrase = (i > 0U) ? &plan.phrases[i - 1U] : nullptr,
                .nextPhrase = (i + 1U < kLevelFormM3PhraseCount) ? &plan.phrases[i + 1U] : nullptr,
                .globalPhraseIndex = static_cast<std::uint32_t>(i),
                .isFirstPhraseWithTrama = plan.contexts[i].isFirstPhraseWithTrama,
                .transportEpoch = plan.contexts[i].transportEpoch
            });
            REQUIRE(ctxMutated.has_value());
            CHECK(*ctxMutated == plan.contexts[i]);
        }

        // Falsifiability control: with Generator source, mutating the same trace fields DOES change PhraseMusicContext
        LevelFormM3Profile genProfile = authoredProfile;
        genProfile.useAuthoredT3 = false;
        const LevelFormM3PlanResult genPlan = planLevelFormM3(100ULL, genProfile);
        REQUIRE(genPlan.valid);
        PhraseDecisionTrace mutatedGenTrace = genPlan.traces[3];
        mutatedGenTrace.winningTransformKind =
            (mutatedGenTrace.winningTransformKind == MotifTransformKind::Liquidation)
                ? MotifTransformKind::ContourInversion
                : MotifTransformKind::Liquidation;
        mutatedGenTrace.winningMotif.motifId ^= 0x00FF00FFU;
        const auto ctxGenMutated = buildPhraseMusicContext({
            .clock = clock,
            .phrase = genPlan.phrases[3],
            .trace = mutatedGenTrace,
            .intents = genPlan.intentsPerPhrase[3],
            .previousPhrase = &genPlan.phrases[2],
            .nextPhrase = &genPlan.phrases[4],
            .globalPhraseIndex = 3U,
            .isFirstPhraseWithTrama = genPlan.contexts[3].isFirstPhraseWithTrama,
            .transportEpoch = genPlan.contexts[3].transportEpoch
        });
        REQUIRE(ctxGenMutated.has_value());
        CHECK_FALSE(*ctxGenMutated == genPlan.contexts[3]);
    }

    SECTION("nextPhraseHasMusicalRest on phrases 7, 8, 9 with and without aPrimePulsoRest") {
        LevelFormM3Profile pWithRest{};
        pWithRest.aPrimePulsoRest = true;
        const LevelFormM3PlanResult planWithRest = planLevelFormM3(100ULL, pWithRest);
        REQUIRE(planWithRest.valid);
        CHECK(planWithRest.contexts[7].nextPhraseHasMusicalRest);
        CHECK(planWithRest.contexts[8].nextPhraseHasMusicalRest);
        CHECK_FALSE(planWithRest.contexts[9].nextPhraseHasMusicalRest);

        LevelFormM3Profile pNoRest{};
        pNoRest.aPrimePulsoRest = false;
        const LevelFormM3PlanResult planNoRest = planLevelFormM3(100ULL, pNoRest);
        REQUIRE(planNoRest.valid);
        CHECK_FALSE(planNoRest.contexts[7].nextPhraseHasMusicalRest);
        CHECK(planNoRest.contexts[8].nextPhraseHasMusicalRest);
        CHECK_FALSE(planNoRest.contexts[9].nextPhraseHasMusicalRest);
    }
}

TEST_CASE("DIF-M32E-03: PhraseMusicContext populates slot thresholds, velocity, bass, Trama, tension, displacement, goals, contour, masks, AuthoredT3 A/A', and fallback kind",
          "[music_planner]") {
    SECTION("(1) barsPerSlot and slotCount threshold at 8 sixteenths/bar") {
        struct ThresholdCase {
            std::uint32_t num;
            std::uint32_t den;
            std::uint8_t expectedBarsPerSlot;
            std::uint8_t expectedSlotCount;
        };
        const std::array<ThresholdCase, 4> cases{{
            {7U, 16U, 4U, 1U}, // 7 sixteenths/bar
            {2U, 4U, 2U, 2U},  // 8 sixteenths/bar
            {3U, 8U, 4U, 1U},  // 6 sixteenths/bar
            {5U, 8U, 2U, 2U}   // 10 sixteenths/bar
        }};
        for (const auto& tc : cases) {
            CAPTURE(tc.num, tc.den);
            const auto clockOpt = MusicClock::create(core::kSampleRate, makeMeterTempoMap(tc.num, tc.den, 120U));
            REQUIRE(clockOpt.has_value());
            const PhrasePlan ph = makeSyntheticPhrase(*clockOpt, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            const auto ctx = buildPhraseMusicContext({.clock = *clockOpt, .phrase = ph, .trace = {}, .intents = {}});
            REQUIRE(ctx.has_value());
            CHECK(ctx->barsPerSlot == tc.expectedBarsPerSlot);
            CHECK(ctx->slotCount == tc.expectedSlotCount);
        }
    }

    const auto clockOpt = MusicClock::create(core::kSampleRate, makeMeterTempoMap(4U, 4U, 120U));
    REQUIRE(clockOpt.has_value());
    const MusicClock& clock = *clockOpt;

    SECTION("(2) roleMeanVelocityMilli rounds multi-note means and leaves silent roles at 0") {
        const PhrasePlan ph = makeSyntheticPhrase(clock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
        PhraseDecisionTrace trace{};
        const std::array<MusicIntentEvent, 5> intents{{
            MusicIntentEvent{.eventId = 1, .sampleFrame = ph.startFrame, .role = MusicRole::Pulso,
                             .pitchHz = 65.41f, .velocity = 0.90f, .durationFrames = 400U},
            MusicIntentEvent{.eventId = 2, .sampleFrame = ph.startFrame + 6000ULL, .role = MusicRole::Pulso,
                             .pitchHz = 65.41f, .velocity = 0.80f, .durationFrames = 400U},
            MusicIntentEvent{.eventId = 3, .sampleFrame = ph.startFrame + 12000ULL, .role = MusicRole::Pulso,
                             .pitchHz = 65.41f, .velocity = 0.40f, .durationFrames = 400U},
            MusicIntentEvent{.eventId = 4, .sampleFrame = ph.startFrame, .role = MusicRole::Vettore,
                             .pitchHz = midiNoteToPitchHz(62), .velocity = 0.25f, .durationFrames = 800U},
            MusicIntentEvent{.eventId = 5, .sampleFrame = ph.startFrame + 6000ULL, .role = MusicRole::Vettore,
                             .pitchHz = midiNoteToPitchHz(64), .velocity = 0.75f, .durationFrames = 800U}
        }};
        const auto ctx = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = trace, .intents = intents});
        REQUIRE(ctx.has_value());
        CHECK(ctx->roleMeanVelocityMilli[static_cast<std::size_t>(MusicRole::Pulso)] == 700U);
        CHECK(ctx->roleMeanVelocityMilli[static_cast<std::size_t>(MusicRole::Corpo)] == 0U);
        CHECK(ctx->roleMeanVelocityMilli[static_cast<std::size_t>(MusicRole::Trama)] == 0U);
        CHECK(ctx->roleMeanVelocityMilli[static_cast<std::size_t>(MusicRole::Vettore)] == 500U);
    }

    SECTION("(3)-(7) & (9) bassMode, isFirstPhraseWithTrama, targetTensionMilli, displacementSixteenths, cadenceGoal, metricState, isPulsoMasked") {
        for (const auto& [bm, expectedBm] : std::array<std::pair<BassMode, core::PhraseBassMode>, 3>{{
                 {BassMode::None, core::PhraseBassMode::None},
                 {BassMode::Pedal, core::PhraseBassMode::Pedal},
                 {BassMode::Cells, core::PhraseBassMode::Cells}}}) {
            PhrasePlan ph = makeSyntheticPhrase(clock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            ph.bassMode = bm;
            const auto ctx = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = {}, .intents = {}});
            REQUIRE(ctx.has_value());
            CHECK(ctx->bassMode == expectedBm);
        }

        for (const bool firstTrama : {false, true}) {
            const PhrasePlan ph = makeSyntheticPhrase(clock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            const auto ctx = buildPhraseMusicContext({
                .clock = clock, .phrase = ph, .trace = {}, .intents = {}, .isFirstPhraseWithTrama = firstTrama
            });
            REQUIRE(ctx.has_value());
            CHECK(ctx->isFirstPhraseWithTrama == firstTrama);
        }

        {
            PhrasePlan ph = makeSyntheticPhrase(clock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            ph.targetTension = 0.20f;
            PhraseDecisionTrace tr{};
            tr.targetTensionMilli = 200;
            const auto ctx200 = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = tr, .intents = {}});
            REQUIRE(ctx200.has_value());
            CHECK(ctx200->targetTensionMilli == 200);

            ph.targetTension = 0.70f;
            tr.targetTensionMilli = 700;
            const auto ctx700 = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = tr, .intents = {}});
            REQUIRE(ctx700.has_value());
            CHECK(ctx700->targetTensionMilli == 700);

            // DIF-M32E-06: distinguish trace.targetTensionMilli == 0 fallback vs non-zero trace precedence
            ph.targetTension = 0.45f;
            const PhraseDecisionTrace trEmpty{};
            const auto ctxFallback = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = trEmpty, .intents = {}});
            REQUIRE(ctxFallback.has_value());
            CHECK(ctxFallback->targetTensionMilli == 450);

            ph.targetTension = 0.70f;
            PhraseDecisionTrace trDiff{};
            trDiff.targetTensionMilli = 300;
            const auto ctxTraceWins = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = trDiff, .intents = {}});
            REQUIRE(ctxTraceWins.has_value());
            CHECK(ctxTraceWins->targetTensionMilli == 300);
        }

        for (const auto& [ms, expectedMs, dispIn, expectedDisp] :
             std::array<std::tuple<MetricState, core::PhraseMetricState, std::int32_t, std::int32_t>, 4>{{
                 {MetricState::Ancorato, core::PhraseMetricState::Ancorato, 2, 0},
                 {MetricState::Spostato, core::PhraseMetricState::Spostato, 2, 2},
                 {MetricState::Spostato, core::PhraseMetricState::Spostato, 3, 3},
                 {MetricState::Ritorno, core::PhraseMetricState::Ritorno, 2, 0}}}) {
            PhrasePlan ph = makeSyntheticPhrase(clock, 1U, 1U, 4U, ModalScale{}, constantTriadChords());
            ph.metricState = ms;
            ph.pulsoDisplacementSteps = dispIn;
            const auto ctx = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = {}, .intents = {}});
            REQUIRE(ctx.has_value());
            CHECK(ctx->metricState == expectedMs);
            CHECK(ctx->displacementSixteenths == expectedDisp);
        }

        for (const auto& [cg, expectedCg] : std::array<std::pair<CadenceGoal, core::PhraseCadenceGoal>, 4>{{
                 {CadenceGoal::Sustain, core::PhraseCadenceGoal::Sustain},
                 {CadenceGoal::HalfCadence, core::PhraseCadenceGoal::HalfCadence},
                 {CadenceGoal::ModalResolution, core::PhraseCadenceGoal::ModalResolution},
                 {CadenceGoal::ContrastShift, core::PhraseCadenceGoal::ContrastShift}}}) {
            PhrasePlan ph = makeSyntheticPhrase(clock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
            ph.cadenceGoal = cg;
            const auto ctx = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = {}, .intents = {}});
            REQUIRE(ctx.has_value());
            CHECK(ctx->cadenceGoal == expectedCg);
        }

        for (const bool maskPulso : {false, true}) {
            PhrasePlan ph = makeSyntheticPhrase(clock, 2U, 1U, 0U, ModalScale{}, constantTriadChords());
            ph.maskPulso = maskPulso;
            const auto ctx = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = {}, .intents = {}});
            REQUIRE(ctx.has_value());
            CHECK(ctx->isPulsoMasked == maskPulso);
        }
    }

    SECTION("(8) motifContourSign for ascending (+1), descending (-1), flat (0), and <2 Vettore notes (0)") {
        const PhrasePlan ph = makeSyntheticPhrase(clock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
        const auto buildSign = [&](std::vector<std::int32_t> midis) -> std::int8_t {
            std::vector<MusicIntentEvent> intents;
            for (std::size_t idx = 0; idx < midis.size(); ++idx) {
                intents.push_back(MusicIntentEvent{
                    .eventId = idx + 1ULL,
                    .sampleFrame = ph.startFrame + idx * 6000ULL,
                    .role = MusicRole::Vettore,
                    .pitchHz = midiNoteToPitchHz(midis[idx]),
                    .velocity = 0.8f,
                    .durationFrames = 800U
                });
            }
            const auto ctx = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = {}, .intents = intents});
            REQUIRE(ctx.has_value());
            return ctx->motifContourSign;
        };

        CHECK(buildSign({62, 69}) == 1);
        CHECK(buildSign({69, 62}) == -1);
        CHECK(buildSign({65, 69, 65}) == 0);
        CHECK(buildSign({65}) == 0);
        CHECK(buildSign({}) == 0);
    }

    SECTION("(10) complete AuthoredT3 mapping across A (0..7) and A' (16..23)") {
        struct T3Case {
            std::uint32_t sectionIndex;
            std::uint32_t phraseIndex;
            std::uint32_t melodyTablePhrase;
            core::PhraseMotifTransform expectedTransform;
            core::PhraseMotifOrigin expectedOrigin;
            std::uint32_t expectedWinningMotifId;
        };
        const std::array<T3Case, 16> cases{{
            {0U, 0U, 0U, core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::SectionBase, 0x54330000U},
            {0U, 1U, 1U, core::PhraseMotifTransform::PassingOrnament, core::PhraseMotifOrigin::PreviousWinner, 0x54330001U},
            {0U, 2U, 2U, core::PhraseMotifTransform::PassingOrnament, core::PhraseMotifOrigin::PreviousWinner, 0x54330002U},
            {0U, 3U, 3U, core::PhraseMotifTransform::PassingOrnament, core::PhraseMotifOrigin::PreviousWinner, 0x54330003U},
            {0U, 4U, 4U, core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::PreviousWinner, 0x54330004U},
            {0U, 5U, 5U, core::PhraseMotifTransform::ModalTranspose, core::PhraseMotifOrigin::PreviousWinner, 0x54330005U},
            {0U, 6U, 6U, core::PhraseMotifTransform::PassingOrnament, core::PhraseMotifOrigin::PreviousWinner, 0x54330006U},
            {0U, 7U, 7U, core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::SectionBase, 0x54330007U},
            {2U, 0U, 16U, core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::RecallSectionOpening, 0x54330000U},
            {2U, 1U, 17U, core::PhraseMotifTransform::PassingOrnament, core::PhraseMotifOrigin::PreviousWinner, 0x54330011U},
            {2U, 2U, 18U, core::PhraseMotifTransform::PassingOrnament, core::PhraseMotifOrigin::PreviousWinner, 0x54330012U},
            {2U, 3U, 19U, core::PhraseMotifTransform::PassingOrnament, core::PhraseMotifOrigin::PreviousWinner, 0x54330013U},
            {2U, 4U, 20U, core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::PreviousWinner, 0x54330014U},
            {2U, 5U, 21U, core::PhraseMotifTransform::ModalTranspose, core::PhraseMotifOrigin::PreviousWinner, 0x54330015U},
            {2U, 6U, 22U, core::PhraseMotifTransform::PassingOrnament, core::PhraseMotifOrigin::PreviousWinner, 0x54330016U},
            {2U, 7U, 23U, core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::SectionBase, 0x54330017U}
        }};
        for (const auto& tc : cases) {
            CAPTURE(tc.melodyTablePhrase);
            PhrasePlan ph = makeSyntheticPhrase(clock, tc.sectionIndex, tc.phraseIndex, 0U, ModalScale{}, constantTriadChords());
            ph.melodySource = MelodySource::AuthoredT3;
            ph.melodyTablePhrase = tc.melodyTablePhrase;
            ph.recallSection = 7U;
            PhraseDecisionTrace tr{};
            tr.melodySource = static_cast<std::uint8_t>(MelodySource::AuthoredT3);
            tr.winningTransformKind = MotifTransformKind::Liquidation; // must be ignored
            const auto ctx = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = tr, .intents = {}});
            REQUIRE(ctx.has_value());
            CHECK(ctx->effectiveMotifTransform == tc.expectedTransform);
            CHECK(ctx->motifOrigin == tc.expectedOrigin);
            CHECK(ctx->recallSectionIndex == 0U);
            CHECK(ctx->winningMotifId == tc.expectedWinningMotifId);
        }
    }

    SECTION("(11) isFallbackPhrase is true only for FallbackKind::SilentRecovery") {
        const PhrasePlan ph = makeSyntheticPhrase(clock, 0U, 0U, 0U, ModalScale{}, constantTriadChords());
        for (const auto& [fk, expected] : std::array<std::pair<FallbackKind, bool>, 4>{{
                 {FallbackKind::None, false},
                 {FallbackKind::RarefiedMotif, false},
                 {FallbackKind::PadSustainOnly, false},
                 {FallbackKind::SilentRecovery, true}}}) {
            CAPTURE(static_cast<int>(fk));
            PhraseDecisionTrace tr{};
            tr.fallbackKind = fk;
            const auto ctx = buildPhraseMusicContext({.clock = clock, .phrase = ph, .trace = tr, .intents = {}});
            REQUIRE(ctx.has_value());
            CHECK(ctx->isFallbackPhrase == expected);
        }
    }
}
