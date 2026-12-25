#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "allocation_tracker.h"
#include "level_play.h"
#include "level_rehearsal.h"
#include "scene.h"
#include "stable_random.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

// A level with somebody in it (M3.4): NT-02, NT-03, NT-22, NT-30, NT-31, AC-AO-03.
using namespace cymatica;
using core::PhysicalKeyEvent;
using session::LevelPlay;

namespace {

const generation::PatternCatalog& catalog() {
    static const auto loaded = generation::loadPatternCatalog(std::filesystem::path(CYMATICA_SOURCE_DIR) / "data" / "patterns");
    REQUIRE(loaded.ok());
    return loaded.catalog;
}

std::uint64_t lastTickOf(const LevelPlay& play) { return core::frameToTick(play.level().endFrame()); }

// The hands of somebody who never stands still for long: keys held for a while, a dash now and then.
struct Hands {
    core::PhysicalFrameInput input{};
    std::vector<PhysicalKeyEvent> queue;

    void at(std::uint64_t seed, std::uint64_t image) {
        const std::uint64_t held = core::stableMix3(seed, image / 9, 1);
        input = {.moveLeft = (held & 3U) == 0, .moveRight = (held & 3U) == 1, .moveUp = (held & 12U) == 0, .moveDown = (held & 12U) == 4};
        if ((held & 0x700U) == 0) { // the stick, between its dead zone and its end
            input = {.stickX = static_cast<float>(core::stableMix3(seed, image, 2) % 2'000) / 1'000.0f - 1.0f,
                     .stickY = static_cast<float>(core::stableMix3(seed, image, 3) % 2'000) / 1'000.0f - 1.0f};
        }
        queue.clear();
        if (core::stableMix3(seed, image, 4) % 40 == 0) queue.push_back(PhysicalKeyEvent::Dash);
        input.keyPressQueue = queue;
    }
};

// The loop of the window with the engine and no device. One image is one block.
struct Game {
    std::unique_ptr<LevelPlay> play;
    audio::AudioEngine engine;
    std::vector<float> samples;
    std::uint32_t block;
    std::uint64_t image{0};
    std::vector<std::uint64_t> digests; // after every tick: equal digests, equal states from the start

    explicit Game(std::unique_ptr<LevelPlay> p, std::uint32_t blockFrames = 800) : play(std::move(p)), block(blockFrames) {
        INFO(play->level().problem());
        REQUIRE(play->level().problem().empty());
        REQUIRE(engine.initOffline({48'000, 2, 220.0f}));
        play->level().startAudio(engine);
        samples.resize(static_cast<std::size_t>(block) * 2);
    }
    void turn(const core::PhysicalFrameInput& input, bool focused = true) {
        engine.processBlock(samples.data(), block);
        play->level().feedAudio(engine.framesRendered(), engine);
        play->readFrame(input, focused, engine);
        stepTo((engine.framesRendered() - block) / core::kFramesPerTick);
        ++image;
    }
    void stepTo(std::uint64_t tick) {
        while (play->level().nextTick() <= tick) {
            play->step();
            digests.push_back(play->stateDigest());
        }
    }
    void end() {
        stepTo(lastTickOf(*play) + graphics::kDissolveTicks);
        play->finish();
    }
};

std::unique_ptr<LevelPlay> newPlay(std::uint64_t seed, core::ActionSource source = core::ActionSource::PhysicalInput) {
    return std::make_unique<LevelPlay>(session::LevelConfig{.seed = seed}, catalog(), source);
}

// What an agent sends to do what the recording did.
void submitAsAgent(LevelPlay& play, const core::InputTrace& trace) {
    std::vector<core::NormalizedAction> batch;
    std::uint64_t id = 1;
    const auto send = [&] {
        REQUIRE(play.commands().submitAgentBatch({.batchId = id++, .inputSession = play.commands().inputSession(), .entries = batch}) ==
                core::BatchRejection::None);
        batch.clear();
    };
    for (const auto& e : trace.entries) {
        const auto axis = [&](core::InputAction a, std::int8_t v) {
            batch.push_back({a, v == 0 ? core::ActionState::Released : core::ActionState::Pressed, core::ActionSource::AgentRunner, e.tick, v});
        };
        axis(core::InputAction::MoveX, e.moveX);
        axis(core::InputAction::MoveY, e.moveY);
        if (e.dashPressed) batch.push_back({core::InputAction::Dash, core::ActionState::Pressed, core::ActionSource::AgentRunner, e.tick, 0});
        if (batch.size() + 3 > core::kMaxAgentBatchEntries) send();
    }
    send();
}

} // namespace

TEST_CASE("a game reaches its end only when the last tick of the form has been stepped", "[session][play]") {
    session::LevelPlay play({.seed = 100}, catalog());
    REQUIRE(play.level().problem().empty());
    const std::uint64_t last = core::frameToTick(play.level().endFrame());
    play.stepTo(last - 1);
    CHECK_FALSE(play.reachedEnd());
    CHECK_FALSE(play.record().finished);
    play.step();
    CHECK(play.reachedEnd());
    CHECK(play.record().finished);
}

TEST_CASE("AC-AO-03, NT-02: keyboard, agent and file give the same whole level, tick by tick", "[session][play]") {
    const std::uint64_t seed = GENERATE(100ULL, 107ULL, 123ULL, 146ULL, 188ULL);
    const bool tempoChange = GENERATE(false, true); // one nobody planned, beside the two of the piece
    CAPTURE(seed, tempoChange);
    const auto changeTempo = [&](Game& g) {
        auto map = g.play->level().music().form.sections[0].tempoMap;
        map.bpm = {150, 1};
        REQUIRE(g.play->level().requestTempoMap(map).has_value());
    };
    constexpr std::uint64_t kTempoImage = 700, kPauseImage = 1'000, kAwayImage = 1'500;

    Game keyboard(newPlay(seed));
    Hands hands;
    const std::vector<PhysicalKeyEvent> pauseAndDash{PhysicalKeyEvent::Dash, PhysicalKeyEvent::Pause};
    std::uint64_t standing = 0;
    while (!keyboard.play->level().stopped()) {
        const std::uint64_t i = keyboard.image;
        hands.at(seed, i);
        if (tempoChange && i == kTempoImage) changeTempo(keyboard);
        if (i == kPauseImage || i == kPauseImage + 60) hands.input.keyPressQueue = pauseAndDash;
        const auto before = keyboard.play->level().nextTick();
        keyboard.turn(hands.input, i < kAwayImage || i >= kAwayImage + 30);
        if (keyboard.play->level().nextTick() == before) ++standing;
        REQUIRE(i < 20'000);
    }
    keyboard.end();
    CHECK(standing > 50); // the pause did stop the time
    CHECK(keyboard.play->pauses() == 1);
    const replay::PlayRecord record = keyboard.play->record();
    CHECK(record.finished);
    CHECK(record.dashTicks.size() > 20);
    CHECK_FALSE(record.hits.empty()); // blind hands get hit
    CHECK(record.reproducible() == !tempoChange);

    // The agent does not pause; blocks of the same length, because a tempo change lands where the audio is.
    Game agent(newPlay(seed, core::ActionSource::AgentRunner));
    submitAsAgent(*agent.play, record.input);
    while (!agent.play->level().stopped()) {
        if (tempoChange && agent.image == kTempoImage) changeTempo(agent);
        agent.turn({.moveLeft = true}); // the keyboard is not the source: nothing of it may pass
    }
    agent.end();
    CHECK((agent.digests == keyboard.digests));
    CHECK(agent.play->player() == keyboard.play->player());
    CHECK(std::ranges::equal(agent.play->hits(), keyboard.play->hits()));
    CHECK(agent.play->record().run.decisions == record.run.decisions);

    // Written, read, played again.
    const auto read = replay::PlayRecord::fromJson(record.toJson());
    CHECK((read == record));
    if (tempoChange) {
        CHECK_FALSE(session::checkRecording(read, catalog()).empty());
        return;
    }
    CHECK(session::checkRecording(read, catalog()).empty());
    LevelPlay again({.seed = seed}, catalog(), read.input);
    for (const std::uint64_t digest : keyboard.digests) {
        again.step();
        REQUIRE(again.stateDigest() == digest);
    }
}

TEST_CASE("Level play: a threat hits once, whenever it touches somebody not in a dash, and never otherwise", "[session][play]") {
    std::size_t hits = 0, spared = 0;
    for (std::uint64_t seed = 100; seed < 112; ++seed) {
        LevelPlay play({.seed = seed}, catalog());
        audio::AudioEngine unused;
        Hands hands;
        std::map<std::uint64_t, std::uint64_t> expected; // threat, first tick: from the plan, without the pool
        for (const std::uint64_t last = lastTickOf(play); play.level().nextTick() <= last;) {
            const std::uint64_t tick = play.level().nextTick();
            if (tick % 2 == 0) {
                hands.at(seed, tick / 2);
                play.readFrame(hands.input, true, unused);
            }
            const auto before = play.player();
            play.step();
            const auto view = play.view();
            const gameplay::PlayerStep step{.fromX = before.x, .fromY = before.y, .invulnerable = view.invulnerable};
            for (const auto& s : play.level().slots()) {
                for (const auto& h : s.hazards) {
                    if (!h.timing.activeAt(tick) || !gameplay::touchesPlayer(gameplay::kPlayerProfileV1, step, play.player(), h, tick)) continue;
                    if (view.invulnerable) ++spared;
                    else expected.emplace(h.eventId, tick);
                }
            }
        }
        std::map<std::uint64_t, std::uint64_t> found;
        for (const auto& h : play.hits()) CHECK(found.emplace(h.eventId, h.tick).second);
        CAPTURE(seed);
        CHECK((found == expected));
        hits += found.size();
    }
    CHECK(hits > 20);
    CHECK(spared > 0);
}

TEST_CASE("NT-22: the picture shows the dash for its 6 ticks and the hit for a quarter of a second after it", "[session][play]") {
    // Still at the centre, with one dash: the first seed where a threat comes there.
    for (std::uint64_t seed = 100; seed < 140; ++seed) {
        core::InputTrace script;
        script.entries.push_back({.tick = 300, .dashPressed = true});
        script.entries.push_back({.tick = 301});
        LevelPlay play({.seed = seed}, catalog(), script);
        std::vector<std::uint64_t> dashing, broken;
        while (play.level().nextTick() <= lastTickOf(play)) {
            play.step();
            const auto v = play.view();
            REQUIRE(v.showPlayer);
            REQUIRE(v.tick == play.level().nextTick() - 1);
            if (v.invulnerable) dashing.push_back(v.tick);
            if (graphics::semeOf(v).broken) broken.push_back(v.tick);
        }
        CHECK(dashing == std::vector<std::uint64_t>{300, 301, 302, 303, 304, 305});
        CHECK(std::ranges::equal(play.dashTicks(), std::vector<std::uint64_t>{300}));
        if (play.hits().empty()) continue;
        const std::uint64_t first = play.hits().front().tick;
        REQUIRE_FALSE(broken.empty());
        CHECK(broken.front() == first + 1); // the picture of a boundary comes before the hit of its step
        const bool alone = std::ranges::none_of(play.hits(), [&](const auto& h) { return h.tick > first && h.tick <= first + graphics::kHitTicks; });
        if (alone && first + graphics::kHitTicks <= lastTickOf(play)) {
            CHECK(std::ranges::count_if(broken, [&](std::uint64_t t) { return t <= first + 2 * graphics::kHitTicks; }) >= graphics::kHitTicks);
            CHECK(std::ranges::find(broken, first + graphics::kHitTicks) != broken.end());
            CHECK(std::ranges::find(broken, first + graphics::kHitTicks + 1) == broken.end());
            return;
        }
    }
    FAIL("no seed with a hit at the centre");
}

TEST_CASE("NT-03, NT-30: pause, dash and focus as they come from the window", "[session][play]") {
    Game g(newPlay(100));
    LevelPlay& play = *g.play;
    const std::vector<PhysicalKeyEvent> p{PhysicalKeyEvent::Pause}, both{PhysicalKeyEvent::Pause, PhysicalKeyEvent::Dash}, dash{PhysicalKeyEvent::Dash};
    for (int i = 0; i < 30; ++i) g.turn({.moveRight = true});
    const float x = play.player().x;
    CHECK(x > 0.0f);

    // Paused at once for the hands, and within a few ticks for the time; the dash of that image is lost.
    g.turn({.moveRight = true, .keyPressQueue = both});
    CHECK(play.commands().isPaused());
    const std::uint64_t asked = play.level().nextTick();
    const float still = play.player().x;
    // A second press before the engine has answered is taken by nobody: hands and audio stay together.
    REQUIRE(play.level().pausePending());
    play.readFrame({.keyPressQueue = p}, true, g.engine);
    CHECK(play.commands().isPaused());
    for (int i = 0; i < 40; ++i) g.turn({.moveRight = true, .keyPressQueue = dash});
    CHECK(play.level().paused());
    const std::uint64_t stopped = play.level().nextTick();
    CHECK(stopped - asked <= 12);
    CHECK(play.player().x == still);
    CHECK(play.dashTicks().empty());

    g.turn({.moveRight = true, .keyPressQueue = both});
    CHECK_FALSE(play.commands().isPaused());
    for (int i = 0; i < 10; ++i) g.turn({.moveRight = true});
    CHECK_FALSE(play.level().paused());
    CHECK(play.level().nextTick() > stopped);
    CHECK(play.player().x > still); // the key was held all the time
    CHECK(play.dashTicks().empty());
    CHECK(play.pauses() == 1);

    // Away: released, and nothing done elsewhere counts, not even a button still down on return.
    g.turn({.moveRight = true}, false);
    const float away = play.player().x;
    for (int i = 0; i < 10; ++i) g.turn({.moveRight = true, .keyPressQueue = both, .gamepadDashDown = true}, false);
    CHECK(play.player().x == away);
    CHECK_FALSE(play.commands().isPaused());
    for (int i = 0; i < 5; ++i) g.turn({.gamepadDashDown = true});
    CHECK(play.dashTicks().empty());
    g.turn({});
    g.turn({.gamepadDashDown = true});
    g.turn({});
    CHECK(play.dashTicks().size() == 1);
}

TEST_CASE("Level play: a window that lost time runs every tick with the hands off and says so", "[session][play]") {
    const auto rehearsal = session::rehearseLevel({.seed = 100}, catalog());
    Game g(newPlay(100));
    for (int i = 0; i < 200; ++i) g.turn({.moveRight = true});
    const float x = g.play->player().x;
    const std::uint64_t tick = g.play->level().nextTick();
    g.play->suspend();
    g.stepTo(tick + 59);
    CHECK(g.play->player().x == x);
    CHECK(g.play->level().nextTick() == tick + 60);
    while (!g.play->level().stopped()) g.turn({});
    g.end();
    const auto record = g.play->record();
    CHECK_FALSE(record.reproducible());
    CHECK(record.input.technicalSuspensionTick == tick);
    REQUIRE(record.run.runtimeInterventions.size() == 1);
    CHECK(record.run.runtimeInterventions[0].reason == replay::kTechnicalSuspension);
    CHECK(session::checkRecording(record, catalog()).find("disturbed") != std::string::npos);
    CHECK((replay::PlayRecord::fromJson(record.toJson()) == record));
    // The plan has not moved, and is still checked.
    CHECK(session::checkPlayedLevel(g.play->level(), rehearsal).empty());
    CHECK_FALSE(session::checkPlayedLevel(g.play->level(), session::rehearseLevel({.seed = 101}, catalog())).empty());
}

TEST_CASE("NT-02: a recording changed, cut or written by other rules is refused with the reason", "[session][play]") {
    core::InputTrace script;
    script.entries = {{.tick = 5, .moveX = 127}, {.tick = 90, .moveX = -40, .moveY = -127, .dashPressed = true}, {.tick = 91}};
    script.closed = true;
    script.closedAtTick = 2'000; // closed in the middle, as with Esc
    LevelPlay play({.seed = 100}, catalog(), script);
    while (play.level().nextTick() < script.closedAtTick) play.step();
    const auto good = play.record();
    CHECK_FALSE(good.finished);
    CHECK((replay::inputTraceFromJson(replay::inputTraceToJson(script)) == script));
    REQUIRE(session::checkRecording(good, catalog()).empty());

    const auto refused = [&](const char* what, const std::function<void(replay::PlayRecord&)>& change) {
        auto r = good;
        change(r);
        INFO(what);
        CHECK_FALSE(session::checkRecording(r, catalog()).empty());
    };
    refused("another command", [](auto& r) { r.input.entries[1].moveX = -41; });
    refused("another seed", [](auto& r) { r.run.runSeed = 101; });
    refused("a hit more", [](auto& r) { r.hits.push_back({1'999, 1, "x"}); });
    refused("a dash less", [](auto& r) { r.dashTicks.clear(); });
    refused("another digest", [](auto& r) { r.stateDigest ^= 1U; });
    refused("another end", [](auto& r) { r.finished = true; });
    refused("another catalog", [](auto& r) { r.run.gameplay->catalogFingerprint ^= 1U; });
    refused("other rules", [](auto& r) { ++r.run.gameplay->policyVersion; });
    refused("no rules", [](auto& r) { r.run.gameplay.reset(); });
    refused("another player", [](auto& r) { ++r.playerProfileVersion; });
    refused("not closed", [](auto& r) { r.input.closed = false; });
    refused("endless", [](auto& r) { r.input.closedAtTick = UINT64_MAX; });
    refused("declared not comparable", [](auto& r) { r.run.pureSeedEligible = false; });
    refused("another clock", [](auto& r) { r.run.timingProfile = {44'100, 100, 441}; });
    refused("not a level", [](auto& r) { r.run.mode = "fake_mode"; });
    refused("a playtest seed", [](auto& r) { r.run.runSeed = 0; });

    const std::string text = good.toJson();
    const auto broken = [&](const std::string& from, const std::string& to) {
        std::string t = text;
        const auto at = t.find(from);
        INFO(from);
        REQUIRE(at != std::string::npos);
        t.replace(at, from.size(), to);
        CHECK_THROWS_AS(replay::PlayRecord::fromJson(t), std::runtime_error);
    };
    broken("\"move_x\": 127", "\"move_x\": 128");
    broken("\"move_x\": 127", "\"move_x\": 1.5");
    broken("\"tick\": 90", "\"tick\": 5");   // not in order
    broken("\"tick\": 91", "\"tick\": 2000"); // after the end
    broken("\"tick\": 90", "\"tick\": -90");
    broken("\"dash\": true", "\"dash\": 1");
    broken("\"closed_at_tick\"", "\"closed\"");
    broken("\"state_digest\": \"0x", "\"state_digest\": \"");
    broken("\"entries\"", "\"entry\"");
    broken("\"input_trace\"", "\"input\"");
    broken("\"schema_version\": 1", "\"schema_version\": 2");
    // DIF-M34-02
    broken("\"play_record_v1\"", "\"not_a_play_record\"");
    broken("\"input_trace_v1\"", "\"not_an_input_trace\"");
    broken("\"schema\": \"play_record_v1\"", "\"scheme\": \"play_record_v1\"");
    broken("\"reproducible\": true", "\"reproducible\": \"banana\"");
    broken("\"reproducible\": true", "\"reproducible\": false");
    broken("\"pure_seed_eligible\": true", "\"pure_seed_eligible\": false");
    broken("\"closed\": true", "\"closed\": false"); // with its end still there
    broken("\"closed\": true", "\"technical_suspension_tick\": 2000, \"closed\": true");
    const auto unwritten = [&](const char* what, const std::function<void(replay::PlayRecord&)>& change) {
        auto r = good;
        change(r);
        INFO(what);
        CHECK_THROWS_AS(replay::PlayRecord::fromJson(r.toJson()), std::runtime_error);
    };
    unwritten("hits not in order", [](auto& r) { r.hits = {{50, 2, "x"}, {40, 1, "x"}}; });
    unwritten("a hit after the end", [](auto& r) { r.hits = {{2'000, 1, "x"}}; });
    unwritten("dashes not in order", [](auto& r) { r.dashTicks = {90, 90}; });
    unwritten("a dash after the end", [](auto& r) { r.dashTicks = {90, 2'000}; });
    auto together = good;
    together.hits = {{40, 1, "x"}, {40, 2, "x"}}; // two threats in one tick are possible
    CHECK((replay::PlayRecord::fromJson(together.toJson()) == together));
    CHECK_THROWS_AS(replay::PlayRecord::fromJson(text.substr(0, text.size() / 2)), std::runtime_error);
    CHECK_THROWS_AS(replay::PlayRecord::fromJson("[]"), std::runtime_error);
    CHECK_THROWS_AS(replay::inputTraceFromJson(""), std::runtime_error);
}

TEST_CASE("NT-31: an ordinary tick with player and collisions takes no memory", "[session][play]") {
    std::size_t ordinary = 0, ticks = 0;
    for (std::uint64_t seed = 100; seed < 106; ++seed) {
        Game g(newPlay(seed));
        Hands hands;
        while (!g.play->level().stopped()) {
            hands.at(seed, g.image++);
            {
                test::AllocationScope scope;
                g.engine.processBlock(g.samples.data(), g.block);
                g.play->level().feedAudio(g.engine.framesRendered(), g.engine);
                g.play->readFrame(hands.input, true, g.engine);
                ordinary += scope.count();
            }
            while (g.play->level().nextTick() * core::kFramesPerTick < g.engine.framesRendered()) {
                test::AllocationScope scope;
                g.play->step();
                (void)g.play->view(100);
                if (g.play->level().lastWork() != session::LevelCoordinator::Work::None) continue; // counted in test_level_session.cpp
                ordinary += scope.count();
                ++ticks;
            }
        }
    }
    CHECK(ticks > 40'000);
    CHECK(ordinary == 0);
}

TEST_CASE("NT-31: time of the whole tick of the game", "[session][play][perf]") {
    std::vector<double> all, plain;
    for (std::uint64_t seed = 100; seed < 200; ++seed) {
        LevelPlay play({.seed = seed}, catalog());
        audio::AudioEngine unused;
        Hands hands;
        for (const std::uint64_t last = lastTickOf(play); play.level().nextTick() <= last;) {
            if (play.level().nextTick() % 2 == 0) {
                hands.at(seed, play.level().nextTick() / 2);
                play.readFrame(hands.input, true, unused);
            }
            const auto start = std::chrono::steady_clock::now();
            play.step();
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            all.push_back(ms);
            if (play.level().lastWork() == session::LevelCoordinator::Work::None) plain.push_back(ms);
        }
    }
    const auto report = [](const char* name, std::vector<double> v) {
        std::sort(v.begin(), v.end());
        const double p95 = v[v.size() * 95 / 100];
        std::printf("[play] %-14s n=%zu median=%.4f p95=%.4f max=%.4f ms, over 1 ms: %td\n", name, v.size(), v[v.size() / 2], p95, v.back(),
                    v.end() - std::upper_bound(v.begin(), v.end(), 1.0));
        return p95;
    };
    const double p95 = report("whole tick", all);
    report("without plans", plain);
    CHECK(p95 < 1.0);
}
