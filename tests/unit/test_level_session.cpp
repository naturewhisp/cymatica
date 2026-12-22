#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "allocation_tracker.h"
#include "event_chain_log.h"
#include "jukebox.h"
#include "level_rehearsal.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

// The level while it is played (M3.4): NT-18, NT-31, NT-33.
using namespace cymatica;
using generation::MappingMode;
using session::LevelCoordinator;
using session::LevelSlot;
using Work = session::LevelCoordinator::Work;

namespace {

const generation::PatternCatalog& catalog() {
    static const auto loaded = generation::loadPatternCatalog(std::filesystem::path(CYMATICA_SOURCE_DIR) / "data" / "patterns");
    REQUIRE(loaded.ok());
    return loaded.catalog;
}

std::uint64_t lastTickOf(const LevelCoordinator& level) { return core::frameToTick(level.endFrame()); }

// The level with the engine and no device: the device asks for blocks, the window follows some frames behind.
struct Live {
    LevelCoordinator level;
    audio::AudioEngine engine;
    audio::AppliedEventLog log{audio::kEventChainLogCapacity};
    std::vector<float> samples;
    std::uint32_t block;

    explicit Live(const session::LevelConfig& config, std::uint32_t blockFrames = 480) : level(config, catalog()), block(blockFrames) {
        INFO(level.problem());
        REQUIRE(level.problem().empty());
        REQUIRE(engine.initOffline({48'000, 2, 220.0f}));
        REQUIRE(engine.setAppliedEventLog(&log));
        level.startAudio(engine);
        samples.resize(static_cast<std::size_t>(block) * 2);
    }
    // One block. The tick stays behind the render cursor by the block, as in the window.
    void turn() {
        engine.processBlock(samples.data(), block);
        level.feedAudio(engine.framesRendered(), engine);
        (void)engine.updateTelemetry();
        const std::uint64_t heard = engine.framesRendered() - std::min<std::uint64_t>(engine.framesRendered(), block);
        level.stepTo(heard / core::kFramesPerTick);
    }
    void playTo(std::uint64_t frame) {
        while (engine.framesRendered() < frame) turn();
    }
    void playToEnd() {
        for (int guard = 0; !level.stopped() && guard < 40'000; ++guard) turn();
        level.stepTo(lastTickOf(level));
    }
    void checkSound() {
        CHECK(level.stopped());
        CHECK(level.rejectedCommands() == 0);
        CHECK(log.overflow() == 0);
        CHECK(engine.droppedScheduledEvents() == 0);
        CHECK(engine.deferredScheduledEvents() == 0);
        CHECK(level.backpressureDrops() == 0);
        CHECK(cacp::notesOffPlan(level.music().intentsPerPhrase, log.records()) == 0);
    }
};

// Every id once, nothing without a place, nothing alive past the end.
void checkThreats(const LevelCoordinator& level) {
    std::set<std::uint64_t> ids;
    for (const LevelSlot& s : level.slots()) {
        for (const auto& h : s.hazards) {
            CHECK(ids.insert(h.eventId).second);
            CHECK(h.timing.endFrame() <= level.endFrame());
        }
    }
    CHECK(level.threatsWithoutPlace() == 0);
    CHECK(level.liveTelegraphs() + level.liveActive() == 0);
}

} // namespace

TEST_CASE("Level session: planned on the way, the level is the one planned whole, on 100 seeds", "[session]") {
    for (std::uint64_t seed = 100; seed < 200; ++seed) {
        const auto mapping = static_cast<MappingMode>(seed % 3);
        CAPTURE(seed, static_cast<int>(mapping));
        // Whole: all the music, then all the threats, on a queue that never moves.
        const auto whole = audio::planLevelFormM3(seed, audio::drawLevelFormM3Profile(seed), audio::kPlannerPolicyVersion, 2); // epoch of A in the engine
        REQUIRE(whole.valid);
        generation::CandidateGenerator generator(catalog(), {.runSeed = seed, .mapping = mapping,
                                                             .endOfFormFrame = whole.sectionBoundariesFrames.endOfFormFrame,
                                                             .totalSlots = session::kLevelSlotCount});
        gameplay::PlanScheduler queue;
        generation::PatternBuffer buffer;

        const auto run = session::rehearseLevel({.seed = seed, .mapping = mapping}, catalog());
        INFO(run.problem);
        REQUIRE(run.valid());
        CHECK((run.level->music().intentsPerPhrase == whole.intentsPerPhrase)); // not printed when they differ
        CHECK((run.level->music().contexts == whole.contexts));
        CHECK(run.level->endFrame() == whole.sectionBoundariesFrames.endOfFormFrame);
        REQUIRE(run.level->slots().size() == session::kLevelSlotCount);
        for (const LevelSlot& s : run.level->slots()) {
            const auto decision = generator.generateSlot(whole.contexts[s.phrase], s.slot, queue.occupancy(), buffer);
            CAPTURE(s.slotIndex);
            CHECK(s.decision == decision);
            CHECK(std::ranges::equal(s.hazards, buffer.hazards()));
            CHECK_FALSE(s.recoveryWindow);
            if (decision.pause == generation::PauseReason::None) {
                REQUIRE(queue.stagePattern(s.slotIndex + 1, buffer.hazards()) == gameplay::StageResult::Staged);
            }
        }
        CHECK(run.level->record().runtimeInterventions.empty());
        CHECK(run.level->record().pureSeedEligible);
        checkThreats(*run.level);
    }
}

TEST_CASE("Level session: rehearsal and run plan on the same ticks, with the same occupancy", "[session]") {
    struct Planned {
        std::uint64_t tick;
        Work work;
        std::vector<core::OccupancyInterval> after;
        bool operator==(const Planned&) const = default;
    };
    const auto watch = [](LevelCoordinator& level, std::vector<Planned>& out, std::uint64_t to) {
        while (level.nextTick() <= to) {
            level.step();
            if (level.lastWork() != Work::None) {
                out.push_back({level.nextTick() - 1, level.lastWork(), {level.occupancy().begin(), level.occupancy().end()}});
            }
        }
    };
    const std::uint64_t seed = GENERATE(100ULL, 117ULL, 142ULL);
    const std::uint32_t block = GENERATE(480U, 4'096U);
    CAPTURE(seed, block);
    LevelCoordinator alone({.seed = seed}, catalog());
    std::vector<Planned> expected, found;
    watch(alone, expected, lastTickOf(alone));

    Live live({.seed = seed}, block);
    while (!live.level.stopped()) {
        live.engine.processBlock(live.samples.data(), block);
        live.level.feedAudio(live.engine.framesRendered(), live.engine);
        watch(live.level, found, (live.engine.framesRendered() - block) / core::kFramesPerTick);
    }
    watch(live.level, found, lastTickOf(live.level));
    live.checkSound();
    CHECK(expected.size() > 10); // most of the level is planned while it runs
    CHECK(found == expected);
    CHECK(session::checkPlayedLevel(live.level, session::rehearseLevel({.seed = seed}, catalog())).empty());
}

TEST_CASE("NT-31: on every tick the plan reaches beyond what is committed (D-M3-07)", "[session]") {
    for (std::uint64_t seed = 100; seed < 130; ++seed) {
        LevelCoordinator level({.seed = seed}, catalog());
        const std::uint64_t last = lastTickOf(level);
        std::uint64_t shortest = UINT64_MAX;
        while (level.nextTick() <= last) {
            const std::uint64_t now = level.nextTick() * core::kFramesPerTick;
            const auto before = level.slots().size();
            level.step();
            CHECK(level.slots().size() <= before + 1);
            // The render cursor may be ahead of the tick by the operational margin: judged there.
            const std::uint64_t cut = core::patternCutFrame(now + core::kOperationalMarginFrames);
            if (level.slots().size() > before && level.slots().back().exposeFrame < cut) FAIL("late pattern, seed " << seed);
            if (level.fullyPlanned()) continue;
            const auto& phrases = level.music().phrases;
            const std::uint64_t plannedEnd = phrases[level.slots().size() / session::kSlotsPerPhrase - 1].endFrame;
            for (const LevelSlot& s : level.slots()) {
                if (s.exposeFrame >= cut) continue;
                std::uint64_t lastActivation = 0;
                for (const auto& h : s.hazards) lastActivation = std::max(lastActivation, h.timing.activationFrame());
                shortest = std::min(shortest, plannedEnd - std::min(plannedEnd, lastActivation));
            }
        }
        CAPTURE(seed, shortest);
        CHECK(shortest >= core::kMinMutableBeyondSlotFrames);
    }
}

TEST_CASE("NT-18: a plan that comes too late leaves rest and simpler music, goes on record and breaks nothing", "[session]") {
    const std::uint64_t seed = GENERATE(100ULL, 105ULL, 111ULL);
    // From the first tick, in the middle, and near the end of the piece; for one phrase or for three.
    const std::uint64_t from = GENERATE(0ULL, 900'000ULL, 2'300'000ULL);
    const std::uint64_t length = GENERATE(400'000ULL, 1'200'000ULL);
    CAPTURE(seed, from, length);
    Live live({.seed = seed});
    live.playTo(from);
    live.level.holdPlanning(true);
    live.playTo(std::min(from + length, live.level.endFrame() - 100'000));
    CHECK(live.level.record().runtimeInterventions.empty()); // nothing was delivered yet
    const bool wasWhole = live.level.fullyPlanned();
    live.level.holdPlanning(false);
    live.playToEnd();
    INFO(live.level.problem());
    REQUIRE(live.level.problem().empty());
    CHECK(live.level.fullyPlanned());
    live.checkSound(); // time and audio never stopped, and no note is sent late
    checkThreats(live.level);

    const auto& record = live.level.record();
    std::size_t rests = 0;
    for (const LevelSlot& s : live.level.slots()) {
        rests += s.recoveryWindow;
        if (s.recoveryWindow) CHECK(s.hazards.empty());
    }
    CHECK(record.pureSeedEligible == record.runtimeInterventions.empty());
    for (const auto& i : record.runtimeInterventions) CHECK(i.reason == replay::kPlannerDeadlineMiss);
    std::string statuses;
    for (const LevelSlot& s : live.level.slots()) statuses += std::string(session::slotStatus(s)) + " ";
    INFO(statuses << " late " << record.runtimeInterventions.size());
    CHECK((rests == 0 || !record.runtimeInterventions.empty()));
    if (wasWhole) CHECK(record.runtimeInterventions.empty());
    else if (length > 1'000'000) CHECK_FALSE(record.runtimeInterventions.empty()); // the short one may be in time
    // Near the end one phrase is left: its simpler music may find no pattern, and that slot rests on its own.
    if (length > 1'000'000 && from < 1'000'000) CHECK(rests > 0);
    CHECK(record.decisions.size() == session::kLevelSlotCount);
    std::string why;
    CHECK(record.validate(&why));
    // The declared cause keeps the run out of the comparison instead of failing it.
    CHECK(session::checkPlayedLevel(live.level, session::rehearseLevel({.seed = seed}, catalog())).empty());
}

TEST_CASE("NT-31: a tempo change nobody planned moves what is revocable and nothing else", "[session][slow]") {
    const std::uint64_t seed = GENERATE(100ULL, 104ULL, 113ULL, 121ULL);
    const std::uint64_t at = GENERATE(10'000ULL, 700'000ULL, 1'500'000ULL, 2'200'000ULL);
    const std::uint32_t bpm = GENERATE(96U, 160U);
    CAPTURE(seed, at, bpm);
    Live live({.seed = seed});
    live.playTo(at);
    const std::vector<LevelSlot> before(live.level.slots().begin(), live.level.slots().end());
    const auto musicBefore = live.level.music().intentsPerPhrase;
    const std::uint64_t now = std::max(live.engine.framesRendered(), live.level.nextTick() * core::kFramesPerTick);

    auto map = live.level.music().form.sections[0].tempoMap;
    map.bpm = {bpm, 1};
    const auto landed = live.level.requestTempoMap(map);
    INFO(live.level.problem());
    REQUIRE(live.level.problem().empty());
    REQUIRE(landed.has_value());
    CHECK(*landed >= core::audioCutFrame(now));

    // Committed patterns: at their own frames, marked when they cross the change.
    const auto after = live.level.slots();
    for (const LevelSlot& s : before) {
        if (s.exposeFrame >= core::patternCutFrame(now)) continue;
        REQUIRE(s.slotIndex < after.size());
        LevelSlot kept = after[s.slotIndex];
        const bool crosses = std::ranges::any_of(s.hazards, [&](const auto& h) { return h.timing.endFrame() > *landed; });
        CHECK(kept.committedBeforeTempoChange == crosses);
        kept.committedBeforeTempoChange = s.committedBeforeTempoChange;
        CHECK(kept == s);
    }
    for (std::size_t p = 0; p < musicBefore.size(); ++p) {
        if (live.level.music().phrases[p].startFrame < *landed && !musicBefore[p].empty()) CHECK((live.level.music().intentsPerPhrase[p] == musicBefore[p]));
    }
    // The new ones stand on the new grid.
    for (const LevelSlot& s : after) {
        if (s.exposeFrame < core::patternCutFrame(now)) continue;
        const auto& grid = live.level.music().contexts[s.phrase].gridSixteenthFrames;
        for (const auto& h : s.hazards) CHECK(std::ranges::find(grid, h.timing.activationFrame()) != grid.end());
    }

    live.playToEnd();
    INFO(live.level.problem());
    CHECK(live.level.problem().empty());
    CHECK(live.level.fullyPlanned());
    live.checkSound();
    checkThreats(live.level);
    CHECK_FALSE(live.level.record().pureSeedEligible);
    CHECK(std::ranges::any_of(live.level.tempoAcks(), [&](const auto& a) { return a.sampleFrame == *landed; }));
}

TEST_CASE("Level session: a tempo the level cannot play is refused and changes nothing", "[session]") {
    LevelCoordinator level({.seed = 100}, catalog());
    level.stepTo(100);
    const std::vector<LevelSlot> before(level.slots().begin(), level.slots().end());
    const auto form = level.music().form.sections[0].tempoMap;
    for (const std::uint32_t bpm : {39U, 301U}) {
        auto map = form;
        map.bpm = {bpm, 1};
        CHECK_FALSE(level.requestTempoMap(map).has_value());
    }
    auto waltz = form;
    waltz.beatsPerBar = 3;
    waltz.timeSignatureNum = 3;
    CHECK_FALSE(level.requestTempoMap(waltz).has_value());
    level.stepTo(lastTickOf(level) - 1'000); // no phrase left
    CHECK_FALSE(level.requestTempoMap(form).has_value());
    CHECK(level.record().runtimeInterventions.empty());
    CHECK(std::ranges::equal(before, level.slots().first(before.size())));
}

TEST_CASE("NT-33: the check of the level counts the walls it really has, and a level not valid says why", "[session]") {
    const auto walled = session::rehearseLevel({.seed = 100, .walls = {gameplay::Wall{0.2f, 0.1f, 0.05f, 0.05f}}}, catalog());
    CHECK_FALSE(walled.valid());
    CHECK(walled.validity.wallCount == 1);
    CHECK_FALSE(walled.problem.empty());

    generation::PatternCatalog oneFamily;
    for (const auto& p : catalog().patterns) {
        if (p.family == generation::PatternFamily::ExpandingRing) oneFamily.patterns.push_back(p);
    }
    REQUIRE_FALSE(oneFamily.patterns.empty());
    const auto poor = session::rehearseLevel({.seed = 100}, oneFamily);
    CHECK_FALSE(poor.valid());
    CHECK(poor.validity.distinctFamilies < 3);
    CHECK_FALSE(session::rehearseLevel({.seed = 100}, {}).valid());

    // A run that differs from its rehearsal without a declared cause is an error.
    const auto one = session::rehearseLevel({.seed = 100}, catalog());
    const auto other = session::rehearseLevel({.seed = 101}, catalog());
    CHECK(session::checkPlayedLevel(*one.level, one).empty());
    CHECK_FALSE(session::checkPlayedLevel(*other.level, one).empty());
    CHECK_FALSE(session::checkPlayedLevel(LevelCoordinator({.seed = 100}, catalog()), one).empty()); // not at its end
}

TEST_CASE("NT-31: ordinary ticks take no memory; planning ticks take a counted, bounded amount", "[session]") {
    std::size_t ordinary = 0, planning = 0, mostPhrase = 0, mostSlot = 0, phrases = 0, slots = 0;
    for (std::uint64_t seed = 100; seed < 120; ++seed) {
        Live live({.seed = seed});
        while (!live.level.stopped()) { // then the time of the audio stands still
            {
                // The callback and the feeding of the engine
                test::AllocationScope scope;
                live.engine.processBlock(live.samples.data(), live.block);
                live.level.feedAudio(live.engine.framesRendered(), live.engine);
                (void)live.engine.updateTelemetry();
                ordinary += scope.count();
            }
            while (live.level.nextTick() * core::kFramesPerTick < live.engine.framesRendered()) {
                test::AllocationScope scope;
                live.level.step();
                (void)live.level.view();
                const std::size_t n = scope.count();
                switch (live.level.lastWork()) {
                    case Work::None: ordinary += n; break;
                    case Work::Phrase: planning += n; ++phrases; mostPhrase = std::max(mostPhrase, n); break;
                    case Work::Slot: planning += n; ++slots; mostSlot = std::max(mostSlot, n); break;
                }
            }
        }
        CHECK(live.level.stopped());
    }
    std::printf("[session] allocations: ordinary %zu; %zu phrases in play, most %zu each; %zu slots, most %zu each; total %zu\n", ordinary,
                phrases, mostPhrase, slots, mostSlot, planning);
    CHECK(ordinary == 0);
    CHECK(phrases > 100);
    CHECK(slots > 200);
    CHECK(mostPhrase <= 64);
#ifdef NDEBUG
    CHECK(mostSlot == 0); // SEM-49 speaks of the phrases only
#else
    CHECK(mostSlot <= 16); // 13 in Debug, none in Release
#endif
}

TEST_CASE("NT-31: time of the whole tick of the level, planning included", "[session][perf]") {
    std::vector<double> all, phrase, slot, rehearsal;
    for (std::uint64_t seed = 100; seed < 200; ++seed) {
        rehearsal.push_back(session::rehearseLevel({.seed = seed}, catalog()).milliseconds);
        LevelCoordinator level({.seed = seed}, catalog());
        const std::uint64_t last = lastTickOf(level);
        while (level.nextTick() <= last) {
            const auto start = std::chrono::steady_clock::now();
            level.step();
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            all.push_back(ms);
            if (level.lastWork() == Work::Phrase) phrase.push_back(ms);
            if (level.lastWork() == Work::Slot) slot.push_back(ms);
        }
    }
    const auto report = [](const char* name, std::vector<double> v) {
        std::sort(v.begin(), v.end());
        const double p95 = v[v.size() * 95 / 100];
        const auto slow = v.end() - std::upper_bound(v.begin(), v.end(), 1.0);
        std::printf("[session] %-9s n=%zu median=%.4f p95=%.4f max=%.4f ms, over 1 ms: %td\n", name, v.size(), v[v.size() / 2], p95, v.back(), slow);
        return p95;
    };
    const double p95 = report("tick", all);
    report("phrase", phrase);
    report("slot", slot);
    report("rehearsal", rehearsal);
    CHECK(p95 < 1.0);
}
