#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "arena_renderer.h"
#include "flash_meter.h"
#include "frame_capture.h"
#include "jukebox.h"
#include "level_play.h"
#include "playtest.h"
#include "visual_invariants.h"
#include "visual_probe.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <string>
#include <vector>

// play_v1 (AC-AO-03, NT-22, NT-29), the lock of the playtest (D-M3-10, ADR-0011 P-04) and the flashes (NT-11).
using namespace cymatica;

namespace {

const std::filesystem::path kData = std::filesystem::path(CYMATICA_SOURCE_DIR) / "data";

const generation::PatternCatalog& catalog() {
    static const auto loaded = generation::loadPatternCatalog(kData / "patterns");
    REQUIRE(loaded.ok());
    return loaded.catalog;
}

struct Folder {
    std::filesystem::path path{std::filesystem::temp_directory_path() / ("cymatica_play_" + std::to_string(std::random_device{}()))};
    Folder() { std::filesystem::create_directories(path); }
    ~Folder() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

std::optional<session::Playtest> written(const std::filesystem::path& file, const std::string& text) {
    std::ofstream(file) << text;
    std::string why;
    auto test = session::loadPlaytest(file, why);
    CHECK(test.has_value() == why.empty());
    return test;
}

} // namespace

TEST_CASE("play_v1: images, WAV and manifest show the recorded game", "[session][play_capture]") {
    Folder folder;
    const replay::PlayRecord game = cacp::demonstrationGame(catalog());
    REQUIRE(game.finished);
    CHECK(game.dashTicks.size() > 20);
    REQUIRE_FALSE(game.hits.empty());
    CHECK(session::checkRecording(game, catalog()).empty());

    std::map<std::uint64_t, gameplay::SimulationView> drawn; // by tick, only the plain fields are read
    const auto capture = [&](const gameplay::SimulationView& v, const std::string&, const std::filesystem::path& png) {
        CHECK(v.showPlayer);
        CHECK(v.interpolation == 0.0f);
        drawn[v.tick] = v;
        std::ofstream(png) << "x";
        return std::optional<std::size_t>(1);
    };
    const auto r = cacp::runJukeboxV1({.visualInvariantsVersion = 1, .catalogDirectory = kData / "patterns", .outputDirectory = folder.path / "game", .game = game}, capture);
    INFO(r.failureReason);
    REQUIRE(r.passed);

    std::ifstream in(folder.path / "game" / "play_v1_manifest.json");
    const auto j = nlohmann::json::parse(in);
    CHECK(j.at("schema") == "play_v1");
    CHECK(j.at("verdict") == "PASS");
    const auto& g = j.at("game");
    CHECK(g.at("same_as_recorded") == true);
    CHECK(g.at("hits").size() == game.hits.size());
    CHECK(g.at("dash_ticks").size() == game.dashTicks.size());
    // The first hit is inside the images, and the sign of the dash lasts the 6 ticks of the invulnerability (NT-22).
    REQUIRE(drawn.contains(r.visual.firstTick));
    CHECK(r.visual.firstTick < game.hits.front().tick);
    CHECK(game.hits.front().tick < r.visual.lastTick);
    CHECK(g.at("player_at_images").size() == drawn.size());
    int dashing = 0;
    for (const auto& [tick, v] : drawn) {
        const bool inDash = std::any_of(game.dashTicks.begin(), game.dashTicks.end(), [&](std::uint64_t d) { return tick >= d && tick < d + 6; });
        CHECK(v.invulnerable == inDash);
        const auto& said = g.at("player_at_images").at(static_cast<std::size_t>(std::distance(drawn.begin(), drawn.find(tick))));
        CHECK(said.at("tick") == tick);
        const bool recharging = std::any_of(game.dashTicks.begin(), game.dashTicks.end(), [&](std::uint64_t d) { return tick >= d && tick < d + 60; });
        CHECK(said.at("dash_ready") == !recharging);
        dashing += inDash ? 1 : 0;
        std::uint64_t last = UINT64_MAX;
        for (const auto& h : game.hits) last = h.tick < tick ? h.tick : last;
        CHECK(v.ticksSinceHit == (last == UINT64_MAX ? UINT32_MAX : static_cast<std::uint32_t>(tick - last - 1)));
    }
    CHECK(dashing > 0);
    std::ifstream copy(folder.path / "game" / "play_v1_recording.json");
    CHECK((replay::PlayRecord::fromJson(std::string(std::istreambuf_iterator<char>(copy), {})) == game));

    // The player is seen, not heard: the same WAV as the level alone.
    const auto alone = cacp::runJukeboxV1({.visualInvariantsVersion = 1, .catalogDirectory = kData / "patterns", .outputDirectory = folder.path / "alone"},
                                          [](const gameplay::SimulationView& v, const std::string&, const std::filesystem::path& png) {
                                              CHECK_FALSE(v.showPlayer);
                                              std::ofstream(png) << "x";
                                              return std::optional<std::size_t>(1);
                                          });
    REQUIRE(alone.passed);
    CHECK(alone.wavSha256 == r.wavSha256);
}

TEST_CASE("play_v1 refuses a game that is not the one recorded, and a lost image", "[session][play_capture]") {
    Folder folder;
    replay::PlayRecord game = cacp::demonstrationGame(catalog());
    const auto run = [&](std::size_t lostImage) {
        std::size_t calls = 0;
        return cacp::runJukeboxV1({.catalogDirectory = kData / "patterns", .outputDirectory = folder.path, .game = game},
                                  [&](const gameplay::SimulationView&, const std::string&, const std::filesystem::path& png) {
                                      std::ofstream(png) << "x";
                                      return ++calls == lostImage ? std::nullopt : std::optional<std::size_t>(1);
                                  });
    };
    CHECK_FALSE(run(9).passed); // NT-29
    const replay::PlayRecord good = game;
    game.hits.pop_back();
    CHECK_FALSE(run(0).passed);
    game = good;
    game.stateDigest ^= 1;
    CHECK_FALSE(run(0).passed);
    game = good;
    game.run.recordIntervention(5, std::string(replay::kTechnicalSuspension));
    CHECK_FALSE(run(0).passed);
    // A game of the playtest, without its key: refused before any threat is made.
    game = good;
    game.run.runSeed = 1;
    CHECK(session::checkRecording(game, catalog()).find("playtest") != std::string::npos);
    CHECK(run(0).failureReason.find("playtest") != std::string::npos);
}

TEST_CASE("play_v1 says FAIL when the copy of the game cannot be written (DIF-M34-01)", "[session][play_capture]") {
    Folder folder;
    std::filesystem::create_directories(folder.path / "play_v1_recording.json"); // a folder where the file should go
    const auto r = cacp::runJukeboxV1({.catalogDirectory = kData / "patterns", .outputDirectory = folder.path, .game = cacp::demonstrationGame(catalog())},
                                      [](const gameplay::SimulationView&, const std::string&, const std::filesystem::path& png) {
                                          std::ofstream(png) << "x";
                                          return std::optional<std::size_t>(1);
                                      });
    CHECK_FALSE(r.passed);
    std::ifstream in(r.manifestPath);
    const auto j = nlohmann::json::parse(in);
    CHECK(j.at("verdict") == "FAIL");
    CHECK(j.at("failure_reason") == "copy of the recording not written");
}

TEST_CASE("play_v1: after a game left early nobody moves the Seme", "[session][play_capture]") {
    Folder folder;
    core::InputTrace script;
    script.entries = {{.tick = 0, .moveX = 127}};
    script.closed = true;
    script.closedAtTick = 60;
    session::LevelPlay play({.seed = 100}, catalog(), script);
    play.stepTo(59);
    const auto game = play.record();
    REQUIRE(game.hits.empty());
    const float x = play.player().x;
    CHECK(x > 0.0f);
    play.stepTo(200);
    CHECK(play.player().x == x);
    const auto r = cacp::runJukeboxV1({.catalogDirectory = kData / "patterns", .outputDirectory = folder.path, .game = game},
                                      [](const gameplay::SimulationView&, const std::string&, const std::filesystem::path& png) {
                                          std::ofstream(png) << "x";
                                          return std::optional<std::size_t>(1);
                                      });
    INFO(r.failureReason);
    CHECK(r.passed);
    CHECK(r.visual.firstTick == 0); // the images show the game, not what came after
}

TEST_CASE("D-M3-10: a game counts only when it ended, undisturbed, and is on disk (DIF-M34-03)", "[session][playtest]") {
    const session::PlaytestGame good{.finished = true, .saved = true};
    CHECK(session::whyRepeat(good).empty());
    const auto repeat = [&](auto change) {
        auto game = good;
        change(game);
        return !session::whyRepeat(game).empty();
    };
    CHECK(repeat([](auto& g) { g.levelProblem = "x"; }));
    CHECK(repeat([](auto& g) { g.finished = false; }));
    CHECK(repeat([](auto& g) { g.suspensions = 1; }));
    CHECK(repeat([](auto& g) { g.planDisturbed = true; }));
    CHECK(repeat([](auto& g) { g.droppedNotes = 1; }));
    CHECK(repeat([](auto& g) { g.saved = false; }));
}

TEST_CASE("D-M3-10: the versioned playtest is written as decided", "[session][playtest]") {
    std::string why;
    const auto test = session::loadPlaytest(kData / "playtest" / "d_m3_10.json", why);
    INFO(why);
    REQUIRE(test.has_value());
    CHECK(test->id == "D-M3-10");
    CHECK(test->warmUpSeed == 100);
    CHECK(test->levelSeeds == std::vector<std::uint64_t>{1, 2, 3});
    CHECK(test->mapping == generation::MappingMode::Structural);
    // Whether it is open is the choice of the owner in M3.5: not checked here.
}

TEST_CASE("ADR-0011 P-04: only the key of an open playtest lets its seeds through", "[session][playtest]") {
    Folder folder;
    const auto text = [](const std::string& open, const std::string& seeds) {
        return R"({"schema":"playtest_v1","id":"T","open":)" + open + R"(,"mapping_mode":"structural","warm_up_seed":100,"level_seeds":)" + seeds + "}";
    };
    const auto file = folder.path / "t.json";
    const auto closed = written(file, text("false", "[1,2,3]"));
    REQUIRE(closed);
    CHECK_FALSE(closed->key.has_value());
    const auto open = written(file, text("true", "[1,2,3]"));
    REQUIRE((open && open->key));
    // No level of these seeds is made here: only the question whether it may be.
    for (const std::uint64_t seed : {0ULL, 1ULL, 2ULL, 3ULL, 4ULL, 99ULL, 100ULL}) {
        CAPTURE(seed);
        CHECK(session::seedAllowed({.seed = seed}) == (seed >= 100));
        CHECK(session::seedAllowed({.seed = seed, .playtest = closed->key}) == (seed >= 100));
        CHECK(session::seedAllowed({.seed = seed, .playtest = open->key}) == ((seed >= 1 && seed <= 3) || seed >= 100));
    }
    for (const std::string& bad : {std::string(), std::string("[]"), text("1", "[1]"), text("true", "[]"), text("true", "[1,1]"), text("true", "[-1]"), text("true", "[1.5]"), text("true", R"({"a":1})"),
                                   std::string(R"({"schema":"playtest_v1","id":"","open":true,"mapping_mode":"structural","warm_up_seed":100,"level_seeds":[1]})"),
                                   text("true", "[1],\"more\":0"), std::string(R"({"schema":"playtest_v2"})")}) {
        CAPTURE(bad);
        CHECK_FALSE(written(file, bad).has_value());
    }
    std::string why;
    CHECK_FALSE(session::loadPlaytest(folder.path / "absent.json", why).has_value());
}

TEST_CASE("NT-11: the meter counts flashes as W3C does", "[flash]") {
    // 60 images a second, 100 pixels of which `area` blink between two greys with the given period.
    const auto share = [](int period, std::uint8_t dark, std::uint8_t light, std::size_t area) {
        cacp::FlashMeter meter(100, 60);
        std::vector<std::uint8_t> rgb(300, dark);
        for (int image = 0; image < 180; ++image) {
            std::fill_n(rgb.begin(), area * 3, image % period < period / 2 ? dark : light);
            meter.add(rgb);
        }
        return meter.worstShare();
    };
    CHECK(share(12, 0, 255, 30) == 0.30); // 5 flashes a second
    CHECK(share(30, 0, 255, 100) == 0.0); // 2 a second
    CHECK(share(20, 0, 255, 100) == 0.0); // three a second are still allowed
    CHECK(share(12, 0, 60, 100) == 0.0);    // luminance 0 to 0.045: too small a change
    CHECK(share(12, 235, 255, 100) == 0.0); // the darker side is already bright
    // A slow rise is one change, however many images it takes.
    cacp::FlashMeter ramp(1, 60);
    for (int image = 0; image < 240; ++image) {
        const auto level = static_cast<std::uint8_t>(image % 60 * 4);
        ramp.add(std::vector<std::uint8_t>{level, level, level});
    }
    CHECK(ramp.worstShare() == 0.0);
}

TEST_CASE("NT-11: flashes of whole levels with a player, as drawn", "[flash][gpu]") {
    graphics::HiddenWindow window;
    REQUIRE(window.ready());
    graphics::ArenaRenderer renderer;
    constexpr int kWidth = 640, kHeight = 360;
    const std::uint64_t seed = GENERATE(100ULL, 107ULL, 123ULL, 146ULL);
    session::LevelPlay play({.seed = seed}, catalog(), cacp::demonstrationGame(catalog()).input);
    REQUIRE(play.level().problem().empty());
    const std::uint64_t last = core::frameToTick(play.level().endFrame());
    cacp::FlashMeter meter(static_cast<std::size_t>(kWidth) * kHeight, 60);
    for (std::uint64_t tick = 0; tick <= last; tick += 2) { // the 60 images a second of the window
        play.stepTo(tick);
        const auto image = graphics::captureFrame(renderer, play.view(), graphics::ViewMode::Player, kWidth, kHeight);
        REQUIRE(image.has_value());
        meter.add(image->rgb);
    }
    std::printf("NT-11 seed %llu: worst share %.5f at %.2f s, limit %.4f\n", static_cast<unsigned long long>(seed), meter.worstShare(),
                static_cast<double>(meter.worstImage()) / 60.0, cacp::kFlashAreaLimit);
    CHECK(meter.worstShare() < cacp::kFlashAreaLimit);
}

TEST_CASE("play_v1 draws with the renderer of the game", "[session][play_capture][gpu]") {
    Folder folder;
    graphics::HiddenWindow window;
    REQUIRE(window.ready());
    graphics::ArenaRenderer renderer;
    const auto r = cacp::runJukeboxV1({.visualInvariantsVersion = graphics::kVisualInvariantsVersion, .catalogDirectory = kData / "patterns", .outputDirectory = folder.path,
                                       .game = cacp::demonstrationGame(catalog())},
                                      [&](const gameplay::SimulationView& state, const std::string& view, const std::filesystem::path& png) {
                                          return graphics::captureView(renderer, state, view == "debug" ? graphics::ViewMode::Debug : graphics::ViewMode::Player, png);
                                      });
    INFO(r.failureReason);
    CHECK(r.passed);
}
