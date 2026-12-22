#include <catch2/catch_test_macros.hpp>

#include "allocation_tracker.h"
#include "hazard_pool.h"
#include "music_clock.h"
#include "pattern_catalog.h"
#include "pattern_family.h"
#include "plan_scheduler.h"
#include "planning_horizon.h"
#include "player.h"
#include "stable_random.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <vector>

// M3.2b: the queue of the plan (D-M3-06, D-M3-07, ADR-0011 P-10). Seeds from 100 up.
using namespace cymatica;
using namespace cymatica::gameplay;
using core::HazardPoolKind;
using core::HazardShape;
using core::PlanEventKind;

namespace {

constexpr std::uint64_t kTick = core::kFramesPerTick;

// A threat by frames; `shape` picks the pool.
core::PlannedHazard threat(std::uint64_t id, std::uint64_t telegraphFrame, std::uint64_t activationFrame,
                           std::uint64_t endFrame, HazardShape shape = HazardShape::Disc) {
    const auto timing = core::HazardTiming::create(telegraphFrame, activationFrame, endFrame);
    REQUIRE(timing);
    core::HazardBody body{.shape = shape, .radius = 10.0f};
    if (shape != HazardShape::Disc) body = {.shape = shape, .radius = 60.0f, .halfLength = 40.0f, .halfThickness = 6.0f};
    return {.eventId = id, .timing = *timing, .body = body};
}

// By ticks: telegraph at the start of `telegraphTick`, 0.6 s or more before the activation.
core::PlannedHazard threatAt(std::uint64_t id, std::uint64_t telegraphTick, std::uint64_t endTick,
                             HazardShape shape = HazardShape::Disc) {
    return threat(id, telegraphTick * kTick, (telegraphTick + 72) * kTick, endTick * kTick, shape);
}

struct Seen {
    PlanEventKind kind;
    std::uint64_t frame;
    std::uint64_t id;
    bool operator==(const Seen&) const = default;
};

std::vector<Seen> seen(std::span<const PlanEvent> events) {
    std::vector<Seen> out;
    for (const auto& e : events) {
        REQUIRE(e.hazard != nullptr);
        CHECK(e.hazard->eventId == e.eventId);
        out.push_back({e.kind, e.sampleFrame, e.eventId});
    }
    return out;
}

// Plays the queue into a pool tick by tick, as the game will: End releases, Telegraph claims.
struct Player {
    PlanScheduler& plan;
    HazardPool pool;
    std::map<std::uint64_t, HazardHandle> handles;
    std::size_t refusedClaims{0};

    void step(std::uint64_t tick) {
        for (const auto& e : plan.eventsForTick(tick)) {
            if (e.kind == PlanEventKind::End) {
                REQUIRE(pool.release(handles.at(e.eventId)));
                handles.erase(e.eventId);
            } else if (e.kind == PlanEventKind::Telegraph) {
                const auto h = pool.claim(*e.hazard);
                if (!h) {
                    ++refusedClaims;
                    continue;
                }
                handles[e.eventId] = *h;
            }
        }
    }
};

audio::TempoMap meter(std::uint32_t num, std::uint32_t den, std::uint32_t bpm) {
    return {.bpm = {bpm, 1}, .timeSignatureNum = num, .timeSignatureDen = den, .subdivisionsPerBeat = 4,
            .beatsPerBar = num, .barsPerPhrase = 4};
}

} // namespace

TEST_CASE("P-10: in a step, ends, then activations, then telegraphs; then the audio frame, then the id", "[gameplay]") {
    PlanScheduler plan;
    // All in step 100, frames (39 601 .. 40 000]. The telegraphs come before the end by frame, never by order.
    const std::uint64_t t = 100 * kTick;
    REQUIRE(plan.stagePattern(1, std::array{threat(10, t - 100 * kTick, t - 20 * kTick, t - 5)}) == StageResult::Staged);
    REQUIRE(plan.stagePattern(2, std::array{threat(20, t - 399, t + 72 * kTick, t + 90 * kTick),
                                            threat(21, t - 399, t + 72 * kTick, t + 90 * kTick)}) == StageResult::Staged);
    REQUIRE(plan.stagePattern(3, std::array{threat(30, t - 72 * kTick - 200, t - 200, t + 10 * kTick),
                                            threat(31, t - 72 * kTick - 300, t - 300, t + 10 * kTick)}) == StageResult::Staged);
    for (std::uint64_t tick = 0; tick < 100; ++tick) (void)plan.eventsForTick(tick);
    const auto events = seen(plan.eventsForTick(100));
    CHECK(events == std::vector<Seen>{{PlanEventKind::End, t - 5, 10},
                                      {PlanEventKind::Activation, t - 300, 31},
                                      {PlanEventKind::Activation, t - 200, 30},
                                      {PlanEventKind::Telegraph, t - 399, 20},
                                      {PlanEventKind::Telegraph, t - 399, 21}});
    for (std::size_t i = 1; i < events.size(); ++i) {
        const PlanEvent a{events[i - 1].kind, events[i - 1].frame, events[i - 1].id};
        const PlanEvent b{events[i].kind, events[i].frame, events[i].id};
        CHECK(a.before(b));
    }
    CHECK(plan.eventsForTick(100).empty()); // once
    CHECK(plan.eventsForTick(99).empty());
}

TEST_CASE("Ticks skipped by the caller still hand out their events, tick by tick", "[gameplay]") {
    PlanScheduler plan;
    REQUIRE(plan.stagePattern(1, std::array{threatAt(1, 10, 90), threatAt(2, 12, 200)}) == StageResult::Staged);
    (void)plan.eventsForTick(5);
    const auto events = seen(plan.eventsForTick(90));
    CHECK(events == std::vector<Seen>{{PlanEventKind::Telegraph, 10 * kTick, 1},
                                      {PlanEventKind::Telegraph, 12 * kTick, 2},
                                      {PlanEventKind::Activation, 82 * kTick, 1},
                                      {PlanEventKind::Activation, 84 * kTick, 2},
                                      {PlanEventKind::End, 90 * kTick, 1}});
    CHECK(plan.queuedHazards() == 1);
    // Threat 1 is out of the queue for every query, before and after the next call drops its entry.
    CHECK(plan.occupied(HazardPoolKind::Disc, 85) == 1);
    (void)plan.eventsForTick(91);
    CHECK(plan.occupied(HazardPoolKind::Disc, 85) == 1);
}

TEST_CASE("A pattern is staged whole or refused whole, with its reason", "[gameplay]") {
    PlanScheduler plan;
    const auto unchanged = [&](std::size_t queued) {
        CHECK(plan.queuedHazards() == queued);
        CHECK(plan.occupancy().size() == queued);
    };
    CHECK(plan.stagePattern(1, {}) == StageResult::EmptyPattern);
    REQUIRE(plan.stagePattern(1, std::array{threatAt(1, 100, 300), threatAt(2, 100, 300)}) == StageResult::Staged);
    unchanged(2);

    CHECK(plan.stagePattern(1, std::array{threatAt(3, 100, 300)}) == StageResult::DuplicatePattern);
    CHECK(plan.stagePattern(2, std::array{threatAt(2, 100, 300)}) == StageResult::DuplicateEvent);
    CHECK(plan.stagePattern(2, std::array{threatAt(5, 100, 300), threatAt(5, 101, 300)}) == StageResult::DuplicateEvent);
    unchanged(2);

    // 256 discs together, 64 others: one more in any tick is refused, wherever the overlap is.
    std::vector<core::PlannedHazard> discs, others;
    for (std::uint64_t i = 0; i < 254; ++i) discs.push_back(threatAt(100 + i, 200 + i / 60, 400));
    REQUIRE(plan.stagePattern(2, discs) == StageResult::Staged);
    CHECK(plan.occupied(HazardPoolKind::Disc, 299) == 256);
    CHECK(plan.stagePattern(3, std::array{threatAt(999, 299, 450)}) == StageResult::OverPlanLimit);
    CHECK(plan.stagePattern(3, std::array{threatAt(999, 150, 1'000)}) == StageResult::OverPlanLimit);
    CHECK(plan.stagePattern(3, std::array{threatAt(999, 300, 450)}) == StageResult::Staged); // [telegraph, end): two free at 300
    for (std::uint64_t i = 0; i < 64; ++i) others.push_back(threatAt(2'000 + i, 600, 700, HazardShape::Ring));
    REQUIRE(plan.stagePattern(4, others) == StageResult::Staged);
    CHECK(plan.stagePattern(5, std::array{threatAt(3'000, 650, 900, HazardShape::Bar)}) == StageResult::OverPlanLimit);
    CHECK(plan.stagePattern(5, std::array{threatAt(3'000, 650, 900)}) == StageResult::Staged); // the other pool
    unchanged(2 + 254 + 1 + 64 + 1);

    // 64 telegraphs in a tick, across the two pools
    std::vector<core::PlannedHazard> burst;
    for (std::uint64_t i = 0; i < 64; ++i) burst.push_back(threatAt(4'000 + i, 1'000, 1'100, i % 2 ? HazardShape::Arc : HazardShape::Disc));
    REQUIRE(plan.stagePattern(6, burst) == StageResult::Staged);
    CHECK(plan.stagePattern(7, std::array{threatAt(5'000, 1'000, 1'200)}) == StageResult::OverSpawnLimit);
    CHECK(plan.stagePattern(7, std::array{threatAt(5'000, 1'001, 1'200)}) == StageResult::Staged);
    const std::size_t queued = plan.queuedHazards();

    // Already shown: its first telegraph before the tick to step next
    (void)plan.eventsForTick(50);
    CHECK(plan.stagePattern(8, std::array{threatAt(6'000, 60, 150), threatAt(6'001, 50, 150)}) == StageResult::AlreadyExposed);
    CHECK(plan.stagePattern(8, std::array{threatAt(6'000, 60, 150), threatAt(6'001, 51, 150)}) == StageResult::Staged);
    unchanged(queued + 2);
}

TEST_CASE("The queue holds 1024 threats, and a pattern that does not fit is refused whole", "[gameplay]") {
    PlanScheduler plan;
    // In turns, so that the limits of the plan never bind: 16 per pattern, each pattern alone in its ticks.
    for (std::uint64_t p = 0; p < 64; ++p) {
        std::vector<core::PlannedHazard> hazards;
        for (std::uint64_t i = 0; i < 16; ++i) hazards.push_back(threatAt(p * 16 + i, 100 + p * 100, 190 + p * 100));
        REQUIRE(plan.stagePattern(p, hazards) == StageResult::Staged);
    }
    CHECK(plan.queuedHazards() == core::kPlanQueueCapacity);
    CHECK(plan.stagePattern(100, std::array{threatAt(9'999, 10'000, 10'100)}) == StageResult::QueueFull);
    // One ends: room for one
    for (std::uint64_t tick = 0; tick <= 190; ++tick) (void)plan.eventsForTick(tick);
    CHECK(plan.queuedHazards() == core::kPlanQueueCapacity - 16);
    std::vector<core::PlannedHazard> seventeen;
    for (std::uint64_t i = 0; i < 17; ++i) seventeen.push_back(threatAt(20'000 + i, 10'000, 10'100));
    CHECK(plan.stagePattern(100, seventeen) == StageResult::QueueFull);
    seventeen.pop_back();
    CHECK(plan.stagePattern(100, seventeen) == StageResult::Staged);
}

TEST_CASE("NT-04: with the plan at its limit, a threat ends and another begins in the same step; no telegraph is left "
          "without a slot", "[gameplay]") {
    PlanScheduler plan;
    Player game{plan};
    std::uint64_t id = 1;
    // Waves of 64 discs and 16 rings; each wave ends in the step where the next but three is announced, at other
    // frames. Four waves alive at once: 256 discs and 64 rings, the limits of the plan. Each wave is staged 150 ticks
    // before it shows, as the coordinator would.
    const auto stage = [&](std::uint64_t wave) {
        std::vector<core::PlannedHazard> hazards;
        const std::uint64_t start = 10 + wave * 100;
        for (std::uint64_t i = 0; i < 64; ++i) {
            hazards.push_back(threat(id++, start * kTick - 397 + i, (start + 80) * kTick, (start + 400) * kTick - 3 * i));
        }
        for (std::uint64_t i = 0; i < 16; ++i) {
            // a tick later: 80 telegraphs would be over the 64 of a tick
            hazards.push_back(threat(id++, start * kTick + 50 + i, (start + 80) * kTick, (start + 400) * kTick - 200 + i,
                                     HazardShape::Ring));
        }
        REQUIRE(plan.stagePattern(wave, hazards) == StageResult::Staged);
    };
    stage(0);
    std::size_t fullTicks = 0;
    for (std::uint64_t tick = 0; tick < 4'500; ++tick) {
        if (tick % 100 == 0 && tick / 100 + 1 < 40) stage(tick / 100 + 1); // shows at tick + 110
        game.step(tick);
        CHECK(game.pool.count(HazardPoolKind::Disc) == plan.occupied(HazardPoolKind::Disc, tick));
        CHECK(game.pool.count(HazardPoolKind::Extended) == plan.occupied(HazardPoolKind::Extended, tick));
        fullTicks += static_cast<std::size_t>(game.pool.count(HazardPoolKind::Disc) == core::kMaxPlannedDiscs &&
                                              game.pool.count(HazardPoolKind::Extended) == core::kMaxPlannedExtended);
    }
    CHECK(game.refusedClaims == 0);
    CHECK(fullTicks > 3'000);
    CHECK(plan.queuedHazards() == 0);
    CHECK(game.handles.empty());
}

TEST_CASE("NT-19: a threat whose three moments do not fall in three increasing ticks cannot be built, and its pattern "
          "is discarded whole", "[gameplay]") {
    const std::uint64_t a = 1'000 * kTick;
    CHECK(core::HazardTiming::create(a - core::kMinTelegraphFrames, a, a + kTick));
    CHECK(core::HazardTiming::create(a - core::kMinTelegraphFrames, a, a + 1));               // the end in the next tick
    CHECK_FALSE(core::HazardTiming::create(a - 1 - core::kMinTelegraphFrames, a - 1, a));     // activation and end in one tick
    CHECK_FALSE(core::HazardTiming::create(a - core::kMinTelegraphFrames, a, a));
    CHECK_FALSE(core::HazardTiming::create(a - core::kMinTelegraphFrames, a, a - kTick));     // end before activation
    CHECK_FALSE(core::HazardTiming::create(a - core::kMinTelegraphFrames + 1, a, a + kTick)); // telegraph too short
    CHECK_FALSE(core::HazardTiming::create(a + 1, a, a + kTick));

    // From the generator: the end of the level cut right after the first activation leaves a threat without its
    // tick of life, and the whole pattern is refused, so nothing reaches the queue.
    const auto loaded = generation::loadPatternCatalog(std::filesystem::path(CYMATICA_SOURCE_DIR) / "data" / "patterns");
    REQUIRE(loaded.ok());
    const auto clock = audio::MusicClock::create(48'000, meter(4, 4, 120));
    REQUIRE(clock);
    core::PhraseMusicContext music;
    music.leadSixteenthCount = 16;
    music.phraseSixteenthCount = 64;
    music.sixteenthsPerBar.fill(16);
    for (std::size_t i = 0; i <= 80; ++i) music.gridSixteenthFrames[i] = clock->frameAtBeatStep((64 + i - 16) / 4, (64 + i - 16) % 4, 4);
    music.startFrame = music.gridSixteenthFrames[16];
    music.endFrame = music.gridSixteenthFrames[80];
    for (const auto& p : loaded.catalog.patterns) {
        CAPTURE(p.id);
        generation::GenerationContext context{.music = music, .slot = 0, .anchorSixteenth = 0, .endSixteenth = 32,
                                              .lastEndFrame = UINT64_MAX, .firstEventId = 1};
        generation::PatternBuffer out;
        const generation::PatternParameters base{.steps = p.safeBaseline};
        REQUIRE(generation::familySpec(p.family).generate(p, base, context, out) == generation::GenerateResult::Ok);
        context.lastEndFrame = out.hazards()[0].timing.activationFrame() + 1;
        CHECK(generation::familySpec(p.family).generate(p, base, context, out) == generation::GenerateResult::InvalidTiming);
    }
}

TEST_CASE("NT-17: patterns are revoked whole from the cut, and a committed pattern does not move", "[gameplay]") {
    PlanScheduler plan;
    const std::uint64_t now = 50'000;
    const std::uint64_t cut = core::patternCutFrame(now);
    // Pattern 1 committed by one frame; pattern 2 revocable by none; pattern 3 later; pattern 4 committed long ago.
    const auto p1 = std::array{threat(1, cut - 1, cut + 40'000, cut + 80'000), threat(2, cut + 5'000, cut + 40'000, cut + 90'000)};
    const auto p2 = std::array{threat(3, cut, cut + 40'000, cut + 80'000), threat(4, cut + 9'000, cut + 40'000, cut + 80'000)};
    const auto p3 = std::array{threat(5, cut + 100'000, cut + 140'000, cut + 180'000)};
    const auto p4 = std::array{threat(6, 1'000, 40'000, cut + 2'000)};
    for (const auto& [id, hazards] : {std::pair{1, std::span<const core::PlannedHazard>(p1)}, {2, p2}, {3, p3}, {4, p4}}) {
        REQUIRE(plan.stagePattern(static_cast<std::uint64_t>(id), hazards) == StageResult::Staged);
    }
    CHECK(audio::isPatternCommitted(cut - 1, now));
    CHECK(audio::isPatternRevocable(cut, now));

    // A tempo change at `now`: the revocable patterns go, to be planned again on the new grid
    CHECK(plan.revokeFromExposeFrame(cut) == 2);
    CHECK(plan.queuedHazards() == 3);
    CHECK(plan.stagePattern(2, std::array{threat(3, cut + 700, cut + 41'000, cut + 81'000)}) == StageResult::Staged);

    std::vector<Seen> all;
    for (std::uint64_t tick = 0; tick <= (cut + 200'000) / kTick; ++tick) {
        for (const auto& e : seen(plan.eventsForTick(tick))) all.push_back(e);
    }
    const auto at = [&](PlanEventKind kind, std::uint64_t id) {
        const auto it = std::find_if(all.begin(), all.end(), [&](const Seen& s) { return s.kind == kind && s.id == id; });
        return it == all.end() ? UINT64_MAX : it->frame;
    };
    // The committed ones at their frames, to the frame
    for (const auto& h : {p1[0], p1[1], p4[0]}) {
        CHECK(at(PlanEventKind::Telegraph, h.eventId) == h.timing.telegraphFrame());
        CHECK(at(PlanEventKind::Activation, h.eventId) == h.timing.activationFrame());
        CHECK(at(PlanEventKind::End, h.eventId) == h.timing.endFrame());
    }
    CHECK(at(PlanEventKind::Telegraph, 3) == cut + 700); // the new one
    CHECK(at(PlanEventKind::Telegraph, 4) == UINT64_MAX);
    CHECK(at(PlanEventKind::Telegraph, 5) == UINT64_MAX);
    CHECK(all.size() == 4 * 3); // two committed, one long ago, one planned again
}

TEST_CASE("A pattern already shown is never revoked, whatever the frame asked", "[gameplay]") {
    PlanScheduler plan;
    REQUIRE(plan.stagePattern(1, std::array{threatAt(1, 10, 200), threatAt(2, 30, 200)}) == StageResult::Staged);
    REQUIRE(plan.stagePattern(2, std::array{threatAt(3, 40, 200)}) == StageResult::Staged);
    for (std::uint64_t tick = 0; tick <= 10; ++tick) (void)plan.eventsForTick(tick);
    CHECK(plan.revokeFromExposeFrame(0) == 1); // pattern 2 only: pattern 1 owns a slot since tick 10
    CHECK(plan.queuedHazards() == 2);
}

TEST_CASE("NT-18: a slot without a plan stops nothing, and a pattern that arrives late is refused without harm",
          "[gameplay]") {
    PlanScheduler plan;
    Player game{plan};
    REQUIRE(plan.stagePattern(1, std::array{threatAt(1, 0, 400)}) == StageResult::Staged);
    // Pattern 2 should have been announced at tick 300: nothing came, and the ticks go on.
    for (std::uint64_t tick = 0; tick < 310; ++tick) game.step(tick);
    std::vector<core::PlannedHazard> late{threatAt(2, 300, 600), threatAt(3, 320, 600)};
    CHECK(plan.stagePattern(2, late) == StageResult::AlreadyExposed);
    CHECK(plan.queuedHazards() == 1);
    // Its ids are not taken: the plan of the next slot may use them.
    late = {threatAt(2, 400, 700), threatAt(3, 420, 700)};
    CHECK(plan.stagePattern(2, late) == StageResult::Staged);
    for (std::uint64_t tick = 310; tick < 800; ++tick) game.step(tick);
    CHECK(game.refusedClaims == 0);
    CHECK(plan.queuedHazards() == 0);
}

// NT-16, the part of the queue: the coordinator of M3.4 plans as D-M3-07 says (shouldPlanPhrase) and stages one pattern
// per slot, its first telegraph as early as a pattern may be (16 sixteenths before the slot) or at the start of the
// level, its last activation as late as the slot allows. Every pattern must arrive in time, the queue must keep >= 48 000 revocable frames beyond the committed
// activations while phrases remain, and the queue played into a pool must never miss a slot.
TEST_CASE("NT-16: the queue keeps pace with the planning horizon at every supported tempo and meter", "[gameplay]") {
    struct Case {
        std::uint32_t num, den, bpm, bpmAfter;
        std::size_t phrases;
    };
    const std::array cases{Case{4, 4, 40, 40, 6},    Case{4, 4, 120, 120, 8}, Case{4, 4, 300, 300, 10},
                           Case{3, 4, 120, 120, 8},  Case{3, 8, 240, 240, 10}, Case{1, 16, 300, 300, 20},
                           Case{4, 4, 112, 150, 9},  Case{4, 4, 60, 121, 9},   Case{3, 8, 60, 121, 9}};
    for (const auto& c : cases) {
        CAPTURE(c.num, c.den, c.bpm, c.bpmAfter);
        auto clock = *audio::MusicClock::create(core::kSampleRate, meter(c.num, c.den, c.bpm));
        if (c.bpmAfter != c.bpm) REQUIRE(clock.setTempoMap(meter(c.num, c.den, c.bpmAfter), clock.frameAtBar(12)));
        REQUIRE(audio::validateGameplayClock(clock) == audio::GameplayClockStatus::Ok);

        std::vector<audio::PhraseSlotMetrics> phrases;
        for (std::size_t i = 0; i < c.phrases; ++i) {
            const auto pm = audio::computePhraseSlotMetrics(clock, static_cast<std::uint32_t>(i * core::kPhraseBars));
            REQUIRE(pm);
            phrases.push_back(*pm);
        }
        struct Staged {
            std::uint64_t expose, slotEnd; // no activation of the pattern falls after slotEnd
        };
        std::vector<Staged> staged;
        PlanScheduler plan;
        Player game{plan};
        std::size_t next = 0;
        std::uint64_t id = 1, minTail = UINT64_MAX;
        const std::uint64_t levelEnd = phrases.back().endFrame;
        for (std::uint64_t tick = 0; tick * kTick < levelEnd + 200'000; ++tick) {
            const std::uint64_t now = tick * kTick;
            for (;;) {
                if (next == phrases.size()) break;
                std::uint64_t maxSlot = 0;
                for (std::size_t j = 0; j < next; ++j) {
                    if (phrases[j].endFrame > now) maxSlot = std::max(maxSlot, phrases[j].maxSlotDurationFrames);
                }
                if (!audio::shouldPlanPhrase(now, phrases[next], maxSlot)) break;
                const auto& pm = phrases[next];
                for (std::uint32_t s = 0; s < pm.slotCount; ++s) {
                    const std::uint32_t bar = pm.startBar + s * pm.barsPerSlot;
                    const std::uint64_t slotStart = clock.frameAtBar(bar);
                    const std::uint64_t slotEnd = clock.frameAtBar(bar + pm.barsPerSlot);
                    const std::uint64_t telegraph = *audio::frameSixteenthsBefore(clock, bar);
                    const std::uint64_t activation = std::max(slotStart, telegraph + core::kMinTelegraphFrames);
                    const std::uint64_t last = std::max(slotEnd - 1, activation);
                    const auto hazards = std::array{threat(2 * id, telegraph, activation, activation + 2 * kTick),
                                                    threat(2 * id + 1, telegraph, last, last + 2 * kTick)};
                    CAPTURE(next, s, tick, telegraph);
                    if (tick > 0) CHECK(audio::isPatternRevocable(telegraph, now)); // planned before its cut
                    REQUIRE(plan.stagePattern(id, hazards) == StageResult::Staged);
                    staged.push_back({telegraph, slotEnd});
                    ++id;
                }
                ++next;
            }
            if (next < phrases.size()) {
                std::uint64_t committedAct = now;
                for (const auto& p : staged) {
                    if (audio::isPatternCommitted(p.expose, now)) committedAct = std::max(committedAct, p.slotEnd);
                }
                // From the last activation a committed pattern may have to the end of the planned phrases.
                const std::uint64_t plannedEnd = phrases[next - 1].endFrame;
                REQUIRE(plannedEnd >= committedAct);
                minTail = std::min(minTail, plannedEnd - committedAct);
            }
            game.step(tick);
        }
        CHECK(next == phrases.size());
        CHECK(minTail >= core::kMinMutableBeyondSlotFrames);
        CHECK(game.refusedClaims == 0);
        CHECK(plan.queuedHazards() == 0);
    }
}

TEST_CASE("The queue takes no memory after construction", "[gameplay]") {
    PlanScheduler plan;
    std::vector<core::PlannedHazard> wave;
    for (std::uint64_t i = 0; i < 64; ++i) wave.push_back(threatAt(i, 0, 300));
    std::vector<std::vector<core::PlannedHazard>> waves;
    for (std::uint64_t w = 0; w < 30; ++w) {
        auto copy = wave;
        for (auto& h : copy) h = threatAt(w * 100 + h.eventId, 10 + w * 100, 300 + w * 100);
        waves.push_back(copy);
    }
    test::gAllocationCount.store(0);
    test::gTrackAllocations.store(true);
    for (std::uint64_t w = 0; w < waves.size(); ++w) (void)plan.stagePattern(w, waves[w]);
    for (std::uint64_t tick = 0; tick < 3'500; ++tick) {
        (void)plan.eventsForTick(tick);
        (void)plan.occupancy();
        (void)plan.occupied(HazardPoolKind::Disc, tick);
        if (tick == 1'000) (void)plan.revokeFromExposeFrame(core::patternCutFrame(tick * kTick));
    }
    plan.clear();
    test::gTrackAllocations.store(false);
    CHECK(test::gAllocationCount.load() == 0);
}

TEST_CASE("clear() empties the queue and starts again from tick 0", "[gameplay]") {
    PlanScheduler plan;
    REQUIRE(plan.stagePattern(1, std::array{threatAt(1, 10, 200)}) == StageResult::Staged);
    (void)plan.eventsForTick(50);
    plan.clear();
    CHECK(plan.queuedHazards() == 0);
    CHECK(plan.occupancy().empty());
    CHECK(plan.stagePattern(1, std::array{threatAt(1, 0, 200)}) == StageResult::Staged);
    CHECK(seen(plan.eventsForTick(0)) == std::vector<Seen>{{PlanEventKind::Telegraph, 0, 1}});
}

// D-M3-06: a tick under 1 ms (p95, Release) with the plan at its limits. Here the part of the queue and the pool, with
// the collisions against the player: 256 discs and 64 others live, 64 new and 64 ended in some ticks.
TEST_CASE("A tick of queue, pool and collisions stays under 1 ms with the plan at its limits", "[gameplay][perf]") {
    PlanScheduler plan;
    Player game{plan};
    std::uint64_t id = 1, pattern = 1;
    const auto stageWave = [&](std::uint64_t start) {
        std::vector<core::PlannedHazard> hazards;
        for (std::uint64_t i = 0; i < 64; ++i) {
            auto h = threatAt(id++, start, start + 400);
            const auto r = core::randomU64({110, 7, 0, static_cast<std::uint32_t>(id)});
            h.motion = {.x = static_cast<float>(r % 700) - 350.0f, .y = static_cast<float>((r >> 16) % 700) - 350.0f,
                        .velocityX = 1.5f, .velocityY = -1.0f};
            hazards.push_back(h);
        }
        for (std::uint64_t i = 0; i < 16; ++i) {
            auto h = threatAt(id++, start + 1, start + 400, i % 2 ? HazardShape::Ring : HazardShape::Arc);
            h.body.halfSpan = 0.6f;
            h.motion = {.angularVelocity = 0.02f, .radialVelocity = 0.8f};
            hazards.push_back(h);
        }
        REQUIRE(plan.stagePattern(pattern++, hazards) == StageResult::Staged);
    };
    for (std::uint64_t w = 0; w < 4; ++w) stageWave(10 + w * 100);
    PlayerState player{};
    std::vector<double> ms;
    for (std::uint64_t tick = 0; tick < 2'400; ++tick) {
        if (tick % 100 == 10 && tick >= 300) stageWave(tick + 100);
        const auto t0 = std::chrono::steady_clock::now();
        game.step(tick);
        const PlayerStep step = stepPlayer(kPlayerProfileV1, player, {.tick = tick, .moveX = 90, .moveY = 40}, {});
        for (const auto& [eventId, handle] : game.handles) {
            const auto* h = game.pool.find(handle);
            if (touchesPlayer(kPlayerProfileV1, step, player, *h, tick)) (void)game.pool.markHit(handle);
        }
        const auto t1 = std::chrono::steady_clock::now();
        if (tick >= 500) ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
    }
    std::sort(ms.begin(), ms.end());
    const double p95 = ms[ms.size() * 95 / 100];
    std::printf("[perf] queue + pool + collisions, 320 live threats: median=%.4f ms, p95=%.4f ms, max=%.4f ms\n",
                ms[ms.size() / 2], p95, ms.back());
    CHECK(game.refusedClaims == 0);
    CHECK(p95 < 1.0);
}

TEST_CASE("Staging and revoking a pattern with the queue full stays under 1 ms", "[gameplay][perf]") {
    PlanScheduler plan;
    const auto pattern = [](std::uint64_t p) {
        std::vector<core::PlannedHazard> hazards;
        for (std::uint64_t i = 0; i < 16; ++i) hazards.push_back(threatAt(p * 16 + i, 100 + p * 100, 190 + p * 100));
        return hazards;
    };
    for (std::uint64_t p = 0; p < 63; ++p) REQUIRE(plan.stagePattern(p, pattern(p)) == StageResult::Staged);
    const auto last = pattern(63);
    std::vector<double> ms;
    for (int i = 0; i < 500; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        const auto result = plan.stagePattern(63, last);
        const auto revoked = plan.revokeFromExposeFrame(last[0].timing.telegraphFrame());
        const auto t1 = std::chrono::steady_clock::now();
        REQUIRE(result == StageResult::Staged);
        REQUIRE(revoked == 1);
        ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
    }
    std::sort(ms.begin(), ms.end());
    const double p95 = ms[ms.size() * 95 / 100];
    std::printf("[perf] stage + revoke, queue at 1024: median=%.4f ms, p95=%.4f ms, max=%.4f ms\n", ms[ms.size() / 2], p95,
                ms.back());
    CHECK(p95 < 1.0);
}
