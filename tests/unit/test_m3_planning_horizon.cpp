#include <catch2/catch_test_macros.hpp>

#include "audio_engine.h"
#include "audio_scheduler.h"
#include "event_chain_log.h"
#include "music_clock.h"
#include "music_pattern_bridge.h"
#include "music_planner.h"
#include "planning_horizon.h"
#include "sim_time.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

using namespace cymatica;
using namespace cymatica::audio;

namespace {

TempoMap makeGameplayTempoMap(std::uint32_t num, std::uint32_t den, std::uint32_t bpmNum, std::uint32_t bpmDen = 1U) {
    return TempoMap{
        .bpm = RationalBpm{bpmNum, bpmDen},
        .timeSignatureNum = num,
        .timeSignatureDen = den,
        .subdivisionsPerBeat = 4U,
        .beatsPerBar = num,
        .barsPerPhrase = 4U
    };
}

struct SlotBounds {
    std::uint64_t firstLockFrame{0};
    std::uint64_t endFrame{0};
};

std::vector<SlotBounds> computePhraseSlots(const MusicClock& clock, const PhraseSlotMetrics& pm) {
    std::vector<SlotBounds> out;
    out.reserve(pm.slotCount);
    for (std::uint8_t s = 0; s < pm.slotCount; ++s) {
        const std::uint32_t slotStartBar = pm.startBar + static_cast<std::uint32_t>(s) * pm.barsPerSlot;
        const std::uint32_t slotEndBar = slotStartBar + pm.barsPerSlot;
        const std::uint64_t slotStartFrame = clock.frameAtBar(slotStartBar);
        const std::uint64_t slotEndFrame = clock.frameAtBar(slotEndBar);
        const auto leadOpt = frameSixteenthsBefore(clock, slotStartBar);
        REQUIRE(leadOpt.has_value());
        const std::uint64_t audioLock =
            (slotStartFrame > core::kAudioLookaheadFrames) ? (slotStartFrame - core::kAudioLookaheadFrames) : 0ULL;
        const std::uint64_t firstLock = (std::min)(audioLock, *leadOpt);
        out.push_back(SlotBounds{.firstLockFrame = firstLock, .endFrame = slotEndFrame});
    }
    return out;
}

struct HorizonSimulationStats {
    std::size_t initialPhrasesAtT0{0};
    std::size_t totalPhrasesPlanned{0};
    std::uint64_t minTailBeyondCommitAct{UINT64_MAX};
    std::uint64_t minTailBeyondCommittedSlots{UINT64_MAX};
};

HorizonSimulationStats simulatePlanningHorizon(const MusicClock& clock,
                                                 std::size_t totalPhrases,
                                                 bool constantTempo) {
    REQUIRE(validateGameplayClock(clock) == GameplayClockStatus::Ok);
    REQUIRE(totalPhrases >= 2U);

    std::vector<PhraseSlotMetrics> phrases;
    std::vector<std::vector<SlotBounds>> slotsPerPhrase;
    phrases.reserve(totalPhrases);
    slotsPerPhrase.reserve(totalPhrases);

    for (std::size_t i = 0; i < totalPhrases; ++i) {
        const auto pm = computePhraseSlotMetrics(clock, static_cast<std::uint32_t>(i * core::kPhraseBars));
        REQUIRE(pm.has_value());
        slotsPerPhrase.push_back(computePhraseSlots(clock, *pm));
        phrases.push_back(*pm);
    }

    HorizonSimulationStats stats{};
    std::size_t nextToPlan = 0;
    const std::uint64_t lastPhraseEnd = phrases.back().endFrame;

    for (std::uint64_t tick = 0ULL; nextToPlan < totalPhrases; ++tick) {
        const std::uint64_t nowFrame = tick * core::kFramesPerTick;
        if (nowFrame >= lastPhraseEnd) {
            break;
        }

        for (;;) {
            if (nextToPlan >= totalPhrases) {
                break;
            }
            std::uint64_t maxActiveSlotDuration = 0ULL;
            for (std::size_t j = 0; j < nextToPlan; ++j) {
                if (phrases[j].endFrame > nowFrame) {
                    maxActiveSlotDuration = (std::max)(maxActiveSlotDuration, phrases[j].maxSlotDurationFrames);
                }
            }
            if (!shouldPlanPhrase(nowFrame, phrases[nextToPlan], maxActiveSlotDuration)) {
                break;
            }
            if (tick > 0ULL) {
                CAPTURE(tick, nowFrame, nextToPlan, phrases[nextToPlan].firstLockFrame,
                        core::patternCutFrame(nowFrame));
                REQUIRE(phrases[nextToPlan].firstLockFrame >= core::patternCutFrame(nowFrame));
            }
            ++nextToPlan;
        }

        if (tick == 0ULL) {
            stats.initialPhrasesAtT0 = nextToPlan;
        }

        if (nextToPlan < totalPhrases) {
            REQUIRE(nextToPlan >= 1U);
            const std::uint64_t plannedEnd = phrases[nextToPlan - 1U].endFrame;
            const std::uint64_t patternCut = core::patternCutFrame(nowFrame);

            // Check every committed slot across already-planned phrases
            for (std::size_t j = 0; j < nextToPlan; ++j) {
                for (const SlotBounds& sb : slotsPerPhrase[j]) {
                    if (sb.firstLockFrame < patternCut) {
                        CAPTURE(tick, nowFrame, j, sb.endFrame, plannedEnd);
                        REQUIRE(plannedEnd >= sb.endFrame + core::kMinMutableBeyondSlotFrames);
                        stats.minTailBeyondCommittedSlots =
                            (std::min)(stats.minTailBeyondCommittedSlots, plannedEnd - sb.endFrame);
                    }
                }
            }

            if (constantTempo) {
                std::uint64_t maxLead = 0ULL;
                std::uint64_t maxActiveSlot = 0ULL;
                for (std::size_t j = 0; j < nextToPlan; ++j) {
                    if (phrases[j].endFrame > nowFrame) {
                        maxLead = (std::max)(maxLead, phrases[j].startFrame - phrases[j].firstLockFrame);
                        maxActiveSlot = (std::max)(maxActiveSlot, phrases[j].maxSlotDurationFrames);
                    }
                }
                const std::uint64_t commitEnd =
                    commitHorizonActivationEnd(nowFrame, maxLead, maxActiveSlot);
                CAPTURE(tick, nowFrame, plannedEnd, commitEnd);
                REQUIRE(plannedEnd >= commitEnd + core::kMinMutableBeyondSlotFrames);
                stats.minTailBeyondCommitAct =
                    (std::min)(stats.minTailBeyondCommitAct, plannedEnd - commitEnd);
            }
        }
    }

    stats.totalPhrasesPlanned = nextToPlan;
    REQUIRE(stats.totalPhrasesPlanned == totalPhrases);
    return stats;
}

} // namespace

TEST_CASE("NT-16: gameplay tempo/meter validation rejects <40 BPM, >300 BPM, and >32 sixteenths/bar",
          "[music_planner]") {
    // Valid boundary tempos and meters
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(4U, 4U, 40U, 1U)) == GameplayClockStatus::Ok);
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(4U, 4U, 300U, 1U)) == GameplayClockStatus::Ok);
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(8U, 4U, 120U, 1U)) == GameplayClockStatus::Ok);
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(4U, 2U, 120U, 1U)) == GameplayClockStatus::Ok);
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(1U, 16U, 300U, 1U)) == GameplayClockStatus::Ok);

    // Out-of-range tempos (< 40 or > 300 BPM)
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(4U, 4U, 39U, 1U)) ==
          GameplayClockStatus::UnsupportedGameplayTempo);
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(4U, 4U, 301U, 1U)) ==
          GameplayClockStatus::UnsupportedGameplayTempo);
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(4U, 4U, 79U, 2U)) ==
          GameplayClockStatus::UnsupportedGameplayTempo);
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(4U, 4U, 601U, 2U)) ==
          GameplayClockStatus::UnsupportedGameplayTempo);

    // Meters > 32 sixteenths/bar
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(9U, 4U, 120U, 1U)) ==
          GameplayClockStatus::UnsupportedMeter);
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(5U, 2U, 120U, 1U)) ==
          GameplayClockStatus::UnsupportedMeter);
    CHECK(validateGameplayTempoMap(makeGameplayTempoMap(33U, 16U, 120U, 1U)) !=
          GameplayClockStatus::Ok);

    // validateGameplayClock rejects clocks with an invalid segment
    auto badClock = MusicClock::create(core::kSampleRate, makeGameplayTempoMap(4U, 4U, 120U));
    REQUIRE(badClock.has_value());
    REQUIRE(badClock->setTempoMap(makeGameplayTempoMap(4U, 4U, 301U), badClock->frameAtBar(4ULL)));
    CHECK(validateGameplayClock(*badClock) == GameplayClockStatus::UnsupportedGameplayTempo);
}

TEST_CASE("NT-16: constant-tempo horizon across 40..300 BPM and 4/4, 3/4, 3/8, 1/16 (K0==12) keeps >=48000 revocable tail and zero late deliveries",
          "[music_planner]") {
    struct Profile {
        std::uint32_t bpm;
        std::uint32_t num;
        std::uint32_t den;
        std::size_t phrases;
        std::uint64_t expectedMinTail;
        std::size_t expectedK0;
    };

    const std::array<Profile, 8> profiles{{
        {40U, 4U, 4U, 6U, core::kMinMutableBeyondSlotFrames, 2U},
        {120U, 4U, 4U, 8U, 192'000ULL, 2U},
        {300U, 4U, 4U, 10U, core::kMinMutableBeyondSlotFrames, 2U},
        {120U, 3U, 4U, 8U, core::kMinMutableBeyondSlotFrames, 2U},
        {300U, 3U, 4U, 10U, core::kMinMutableBeyondSlotFrames, 2U},
        {240U, 3U, 8U, 10U, core::kMinMutableBeyondSlotFrames, 3U},
        {300U, 3U, 8U, 12U, core::kMinMutableBeyondSlotFrames, 3U},
        {300U, 1U, 16U, 20U, core::kMinMutableBeyondSlotFrames, 12U}
    }};

    for (const auto& prof : profiles) {
        CAPTURE(prof.bpm, prof.num, prof.den);
        const auto clockOpt = MusicClock::create(core::kSampleRate, makeGameplayTempoMap(prof.num, prof.den, prof.bpm));
        REQUIRE(clockOpt.has_value());
        const HorizonSimulationStats stats = simulatePlanningHorizon(*clockOpt, prof.phrases, true);
        CHECK(stats.initialPhrasesAtT0 == prof.expectedK0);
        CHECK(stats.minTailBeyondCommitAct >= prof.expectedMinTail);
        CHECK(stats.minTailBeyondCommittedSlots >= prof.expectedMinTail);
    }
}

TEST_CASE("NT-16: slow->fast tempo transitions (112->150 and 60->121 BPM) across >=6-sixteenth meters preserve >=48000 revocable tail",
          "[music_planner]") {
    struct TransitionCase {
        std::uint32_t slowBpm;
        std::uint32_t fastBpm;
        std::uint32_t num;
        std::uint32_t den;
    };

    const std::array<TransitionCase, 6> cases{{
        {112U, 150U, 4U, 4U},
        {60U, 121U, 4U, 4U},
        {60U, 121U, 3U, 4U},
        {60U, 121U, 6U, 8U},
        {60U, 121U, 5U, 8U},
        {60U, 121U, 3U, 8U}
    }};

    for (const auto& tc : cases) {
        CAPTURE(tc.slowBpm, tc.fastBpm, tc.num, tc.den);
        auto clockOpt = MusicClock::create(core::kSampleRate, makeGameplayTempoMap(tc.num, tc.den, tc.slowBpm));
        REQUIRE(clockOpt.has_value());
        MusicClock clock = *clockOpt;
        constexpr std::uint32_t kBoundaryBar = 12U;
        const std::uint64_t boundaryFrame = clock.frameAtBar(kBoundaryBar);
        REQUIRE(clock.setTempoMap(makeGameplayTempoMap(tc.num, tc.den, tc.fastBpm), boundaryFrame));

        const std::uint64_t prevBarDuration = boundaryFrame - clock.frameAtBar(kBoundaryBar - 1U);
        CHECK(tempoMapDispatchLeadFrames(clock, kBoundaryBar) == (std::max)(prevBarDuration, core::audioCutFrame(0ULL)));

        const HorizonSimulationStats stats = simulatePlanningHorizon(clock, 9U, false);
        CHECK(stats.minTailBeyondCommittedSlots >= core::kMinMutableBeyondSlotFrames);
    }
}

TEST_CASE("NT-17: exact commit/revoke boundary partitions with zero grey zone", "[music_planner]") {
    for (const std::uint64_t nowFrame : {0ULL, 400ULL, 48'000ULL, 1'000'000ULL}) {
        CAPTURE(nowFrame);
        const std::uint64_t pCut = core::patternCutFrame(nowFrame);
        const std::uint64_t aCut = core::audioCutFrame(nowFrame);
        REQUIRE(pCut == nowFrame + 9'600ULL);
        REQUIRE(aCut == nowFrame + 16'800ULL);

        CHECK(isPatternCommitted(pCut - 1ULL, nowFrame));
        CHECK_FALSE(isPatternRevocable(pCut - 1ULL, nowFrame));
        CHECK_FALSE(isPatternCommitted(pCut, nowFrame));
        CHECK(isPatternRevocable(pCut, nowFrame));

        CHECK(isAudioEventCommitted(aCut - 1ULL, nowFrame));
        CHECK_FALSE(isAudioEventRevocable(aCut - 1ULL, nowFrame));
        CHECK_FALSE(isAudioEventCommitted(aCut, nowFrame));
        CHECK(isAudioEventRevocable(aCut, nowFrame));
    }
}

TEST_CASE("DIF-M32E-05: cut frames, partitions, and horizon helpers saturate cleanly near UINT64_MAX",
          "[music_planner]") {
    STATIC_CHECK(saturatingAudioCutFrame(UINT64_MAX) == UINT64_MAX);
    STATIC_CHECK(saturatingPatternCutFrame(UINT64_MAX) == UINT64_MAX);
    STATIC_CHECK(saturatingAudioCutFrame(UINT64_MAX - core::audioCutFrame(0ULL)) == UINT64_MAX);
    STATIC_CHECK(saturatingPatternCutFrame(UINT64_MAX - core::kOperationalMarginFrames) == UINT64_MAX);

    for (const std::uint64_t now : {
             UINT64_MAX,
             UINT64_MAX - 1ULL,
             UINT64_MAX - core::kOperationalMarginFrames}) {
        CAPTURE(now);
        CHECK(saturatingPatternCutFrame(now) == UINT64_MAX);
        CHECK(saturatingAudioCutFrame(now) == UINT64_MAX);
    }

    const std::uint64_t exactPatternSatBoundary = UINT64_MAX - core::kOperationalMarginFrames;
    CHECK(saturatingPatternCutFrame(exactPatternSatBoundary - 1ULL) == UINT64_MAX - 1ULL);
    CHECK(saturatingAudioCutFrame(exactPatternSatBoundary) == UINT64_MAX);

    const std::uint64_t exactAudioSatBoundary = UINT64_MAX - core::audioCutFrame(0ULL);
    CHECK(saturatingAudioCutFrame(exactAudioSatBoundary) == UINT64_MAX);
    CHECK(saturatingAudioCutFrame(exactAudioSatBoundary - 1ULL) == UINT64_MAX - 1ULL);

    for (const std::uint64_t frame : {0ULL, 48'000ULL, UINT64_MAX - 16'801ULL, UINT64_MAX - 1ULL}) {
        CAPTURE(frame);
        CHECK(isAudioEventCommitted(frame, UINT64_MAX));
        CHECK_FALSE(isAudioEventRevocable(frame, UINT64_MAX));
        CHECK(isPatternCommitted(frame, UINT64_MAX));
        CHECK_FALSE(isPatternRevocable(frame, UINT64_MAX));
    }
    CHECK_FALSE(isAudioEventCommitted(UINT64_MAX, UINT64_MAX));
    CHECK(isAudioEventRevocable(UINT64_MAX, UINT64_MAX));
    CHECK_FALSE(isPatternCommitted(UINT64_MAX, UINT64_MAX));
    CHECK(isPatternRevocable(UINT64_MAX, UINT64_MAX));

    const auto clockOpt = MusicClock::create(core::kSampleRate, makeGameplayTempoMap(4U, 4U, 120U));
    REQUIRE(clockOpt.has_value());
    const auto pm = computePhraseSlotMetrics(*clockOpt, 4U);
    REQUIRE(pm.has_value());
    CHECK(shouldPlanPhrase(UINT64_MAX, *pm, pm->maxSlotDurationFrames));
    CHECK(shouldPlanPhrase(exactPatternSatBoundary, *pm, pm->maxSlotDurationFrames));
    CHECK(commitHorizonActivationEnd(UINT64_MAX, 96'000ULL, 192'000ULL) == UINT64_MAX);
    CHECK(commitHorizonActivationEnd(exactPatternSatBoundary, 96'000ULL, 192'000ULL) == UINT64_MAX);
}

TEST_CASE("NT-17: unforeseen SetTempoMap revokes >= audioCutFrame, keeps < audioCutFrame invariant, restores planner checkpoint, and realigns PhraseMusicContext",
          "[music_planner]") {
    SECTION("Full planner + scheduler + PhraseMusicContext rollback and realignment at phrase boundary cut") {
        auto clockOpt = MusicClock::create(core::kSampleRate, makeGameplayTempoMap(4U, 4U, 120U));
        REQUIRE(clockOpt.has_value());
        MusicClock clock = *clockOpt;

        const ModalScale dorian{62, ScaleMode::Dorian};
        FormPlan form{};
        form.sectionCount = 1U;
        form.sections[0] = SectionPlan{
            .sectionIndex = 0U,
            .startBar = 0U,
            .barCount = 12U,
            .tempoMap = makeGameplayTempoMap(4U, 4U, 120U),
            .scale = dorian,
            .baseTension = 0.25f,
            .sectionMotif = MusicPlanner::makeDorianBaseMotif(),
            .sustainPadIntoNextSection = false
        };

        const std::array<ChordSpec, 4> chords{{
            ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
            ChordSpec{3, 5, 0, HarmonicFunction::Preparation, false},
            ChordSpec{4, 6, 1, HarmonicFunction::Tension, false},
            ChordSpec{0, 2, 4, HarmonicFunction::Resolution, false}
        }};

        MusicPlanner planner({
            .runSeed = 100ULL,
            .policyVersion = kPlannerPolicyVersion,
            .candidateCount = 6U,
            .sampleRate = static_cast<std::uint32_t>(core::kSampleRate),
            .lookaheadFrames = core::kAudioLookaheadFrames
        });
        planner.setFormPlan(form);

        AudioScheduler scheduler({
            .lookaheadFrames = core::kAudioLookaheadFrames,
            .sampleRate = static_cast<std::uint32_t>(core::kSampleRate)
        });
        SchedulerEventLog eventLog(4096U);
        scheduler.setEventLog(&eventLog);

        // Plan phrase 0 (bars 0..3 -> [0, 384,000)) on epoch 1
        const PhrasePlan p0 = MusicPlanner::makePhrasePlan(clock, form.sections[0], 0U, chords, CadenceGoal::Sustain);
        std::vector<MusicIntentEvent> intents0;
        planner.planPhrase(p0, clock, 0ULL, 1ULL, intents0, &scheduler);
        REQUIRE_FALSE(intents0.empty());
        const auto cpAfterP0 = planner.createCheckpoint();
        const std::size_t stagedAfterP0 = scheduler.stagedEventCount();

        // Speculatively plan phrase 1 (bars 4..7 -> [384,000, 768,000)) on epoch 1
        const PhrasePlan p1Before = MusicPlanner::makePhrasePlan(clock, form.sections[0], 1U, chords, CadenceGoal::Sustain);
        std::vector<MusicIntentEvent> intents1Before;
        planner.planPhrase(p1Before, clock, 0ULL, 1ULL, intents1Before, &scheduler);
        REQUIRE_FALSE(intents1Before.empty());
        const auto ctx1BeforeOpt = buildPhraseMusicContext({
            .clock = clock,
            .phrase = p1Before,
            .trace = planner.decisionTraces()[1],
            .intents = intents1Before,
            .previousPhrase = &p0,
            .globalPhraseIndex = 1U,
            .transportEpoch = 1ULL
        });
        REQUIRE(ctx1BeforeOpt.has_value());
        CHECK(scheduler.stagedEventCount() > stagedAfterP0);

        // Unforeseen SetTempoMap arrives at nowFrame = 367,200 -> cut = 384,000 (exact start of phrase 1)
        const std::uint64_t nowFrame = 367'200ULL;
        const std::uint64_t cut = core::audioCutFrame(nowFrame);
        REQUIRE(cut == p1Before.startFrame);

        const std::size_t revokedCount = scheduler.revokeFromFrame(cut);
        CHECK(revokedCount > 0U);
        CHECK(scheduler.stagedEventCount() == stagedAfterP0);

        planner.restoreCheckpoint(cpAfterP0);
        REQUIRE(planner.decisionTraceCount() == 1U);

        // Apply new tempo (140 BPM) at bar 4 (cut = 384,000) and replan phrase 1 on epoch 2
        const TempoMap newTempo = makeGameplayTempoMap(4U, 4U, 140U);
        REQUIRE(clock.setTempoMap(newTempo, cut));
        scheduler.setTransportEpoch(2ULL);

        SectionPlan secAfter = form.sections[0];
        secAfter.tempoMap = newTempo;
        const PhrasePlan p1After = MusicPlanner::makePhrasePlan(clock, secAfter, 1U, chords, CadenceGoal::Sustain);
        REQUIRE(p1After.startFrame == cut);
        REQUIRE(p1After.endFrame < p1Before.endFrame);

        std::vector<MusicIntentEvent> intents1After;
        planner.planPhrase(p1After, clock, cut, 2ULL, intents1After, &scheduler);
        REQUIRE(planner.decisionTraceCount() == 2U);
        REQUIRE_FALSE(intents1After.empty());

        const auto ctx1AfterOpt = buildPhraseMusicContext({
            .clock = clock,
            .phrase = p1After,
            .trace = planner.decisionTraces()[1],
            .intents = intents1After,
            .previousPhrase = &p0,
            .globalPhraseIndex = 1U,
            .transportEpoch = 2ULL
        });
        REQUIRE(ctx1AfterOpt.has_value());
        const core::PhraseMusicContext& ctx1After = *ctx1AfterOpt;
        CHECK(ctx1After.transportEpoch == 2ULL);
        CHECK(ctx1After.startFrame == cut);
        CHECK(ctx1After.endFrame == p1After.endFrame);
        CHECK(ctx1After.leadSixteenthCount == 16U);

        // Verify every grid point of rebuilt PhraseMusicContext matches the new 140 BPM MusicClock
        const std::uint64_t bar4Beat = 16ULL;
        for (std::uint32_t s = 0; s <= ctx1After.phraseSixteenthCount; ++s) {
            CHECK(ctx1After.gridSixteenthFrames[core::kLeadSixteenths + s] ==
                  clock.frameAtBeatStep(bar4Beat, s, 4U));
        }

        // Verify every replanned NoteOn of phrase 1 falls on the rebuilt 140 BPM sixteenth grid
        std::set<std::uint64_t> newGridFrames;
        for (std::uint32_t s = 0; s < ctx1After.phraseSixteenthCount; ++s) {
            newGridFrames.insert(ctx1After.gridSixteenthFrames[core::kLeadSixteenths + s]);
        }
        for (const auto& ev : intents1After) {
            CHECK(ev.sampleFrame >= cut);
            CHECK(ev.sampleFrame < p1After.endFrame);
            CHECK(ev.transportEpoch == 2ULL);
            CHECK(newGridFrames.contains(ev.sampleFrame));
        }

        // Dispatch everything to an offline engine and verify O3 log:
        // - all committed phrase 0 events (< cut) remain at exact sampleFrame
        // - all epoch-1 phrase 1 NoteOns (>= cut) were canceled with Revoked at contextFrame == cut
        AudioEngine engine;
        REQUIRE(engine.initOffline({static_cast<std::uint32_t>(core::kSampleRate), 2U, 220.0f}));
        for (std::uint64_t cursor = 0ULL; cursor <= p1After.endFrame + 48'000ULL; cursor += core::kFramesPerTick) {
            (void)scheduler.dispatchDueEvents(cursor, engine);
        }
        engine.shutdown();

        REQUIRE(eventLog.overflow() == 0ULL);
        std::vector<std::pair<std::uint64_t, std::uint64_t>> sentBeforeCut;
        std::size_t revokedP1NoteOns = 0U;
        for (const auto& rec : eventLog.records()) {
            if (rec.kind == SchedulerEventKind::Canceled) {
                CHECK(rec.reason == EventCancelReason::Revoked);
                CHECK(rec.contextFrame == cut);
                CHECK(rec.id.sampleFrame >= cut);
                CHECK(rec.id.transportEpoch == 1ULL);
                if (rec.id.type == AudioEventType::NoteOn) {
                    ++revokedP1NoteOns;
                }
            } else if (rec.kind == SchedulerEventKind::Sent && rec.id.sampleFrame < cut) {
                if (rec.id.type == AudioEventType::NoteOn) {
                    sentBeforeCut.emplace_back(rec.id.eventId, rec.id.sampleFrame);
                }
            }
        }
        CHECK(revokedP1NoteOns == intents1Before.size());

        std::vector<std::pair<std::uint64_t, std::uint64_t>> expectedP0;
        for (const auto& ev : intents0) {
            expectedP0.emplace_back(ev.eventId, ev.sampleFrame);
        }
        std::sort(expectedP0.begin(), expectedP0.end());
        std::sort(sentBeforeCut.begin(), sentBeforeCut.end());
        CHECK(sentBeforeCut == expectedP0);
    }

    SECTION("Mid-phrase cut preserves < audioCutFrame NoteOns and their NoteOffs while revoking >= audioCutFrame") {
        AudioScheduler scheduler({
            .lookaheadFrames = core::kAudioLookaheadFrames,
            .sampleRate = static_cast<std::uint32_t>(core::kSampleRate)
        });
        SchedulerEventLog log(256U);
        scheduler.setEventLog(&log);

        const std::uint64_t nowFrame = 180'000ULL;
        const std::uint64_t cut = core::audioCutFrame(nowFrame); // 196,800

        // Event 1: completely before cut
        scheduler.scheduleIntent(MusicIntentEvent{
            .eventId = 1ULL, .sampleFrame = 185'000ULL, .transportEpoch = 1ULL,
            .role = MusicRole::Pulso, .pitchHz = 65.41f, .velocity = 0.8f, .durationFrames = 4'000U
        }, 1ULL);
        // Event 2: NoteOn < cut (at cut - 1), NoteOff >= cut -> both MUST remain
        scheduler.scheduleIntent(MusicIntentEvent{
            .eventId = 2ULL, .sampleFrame = cut - 1ULL, .transportEpoch = 1ULL,
            .role = MusicRole::Corpo, .pitchHz = 220.0f, .velocity = 0.7f, .durationFrames = 10'000U
        }, 1ULL);
        // Event 3: NoteOn == cut -> NoteOn and NoteOff MUST be revoked
        scheduler.scheduleIntent(MusicIntentEvent{
            .eventId = 3ULL, .sampleFrame = cut, .transportEpoch = 1ULL,
            .role = MusicRole::Vettore, .pitchHz = 440.0f, .velocity = 0.8f, .durationFrames = 6'000U
        }, 1ULL);

        CHECK(scheduler.stagedEventCount() == 6U);
        CHECK(scheduler.revokeFromFrame(cut) == 2U);
        CHECK(scheduler.stagedEventCount() == 4U);

        AudioEngine engine;
        REQUIRE(engine.initOffline({static_cast<std::uint32_t>(core::kSampleRate), 2U, 220.0f}));
        (void)scheduler.dispatchDueEvents(cut + 20'000ULL, engine);
        engine.shutdown();

        std::vector<std::uint64_t> sentIds;
        std::vector<std::uint64_t> canceledIds;
        for (const auto& rec : log.records()) {
            if (rec.kind == SchedulerEventKind::Sent && rec.id.type == AudioEventType::NoteOn) {
                sentIds.push_back(rec.id.eventId);
            } else if (rec.kind == SchedulerEventKind::Canceled && rec.id.type == AudioEventType::NoteOn) {
                canceledIds.push_back(rec.id.eventId);
            }
        }
        CHECK(sentIds == std::vector<std::uint64_t>{1ULL, 2ULL});
        CHECK(canceledIds == std::vector<std::uint64_t>{3ULL});
    }
}
