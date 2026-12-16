#include <catch2/catch_test_macros.hpp>

#include "visual_probe_manifest.h"
#include "visual_probe_session.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

// M3.2d: VisualProbe without a GPU (D-M3-02).
using namespace cymatica;

namespace {

cacp::VisualProbeHazard hazard(std::uint64_t id, std::uint64_t telegraph, std::uint64_t activation, std::uint64_t end) {
    return {.eventId = id, .patternId = "fixture", .shape = "disc", .telegraphTick = telegraph,
            .activationTick = activation, .endTick = end};
}

// A fresh folder that goes away with the test. Its name is unique: other worktrees run the same tests meanwhile.
struct Folder {
    std::filesystem::path path;
    explicit Folder(const char* name) : path(std::filesystem::temp_directory_path() / (std::string("cymatica_visual_probe_") + name + "_" + std::to_string(std::random_device{}()))) {
        std::filesystem::remove_all(path);
    }
    ~Folder() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

bool writeBytes(const std::filesystem::path& path, std::size_t size) {
    std::ofstream out(path, std::ios::binary);
    out << std::string(size, 'x');
    return static_cast<bool>(out);
}

} // namespace

TEST_CASE("VisualProbe ticks: every fourth, plus the exact moments of each threat", "[render][visual_probe]") {
    using Ticks = std::vector<std::uint64_t>;
    CHECK(cacp::visualProbeTicks(100, 112, {}) == Ticks{100, 104, 108, 112});
    CHECK(cacp::visualProbeTicks(100, 110, {}) == Ticks{100, 104, 108});
    CHECK(cacp::visualProbeTicks(7, 7, {}) == Ticks{7});
    CHECK(cacp::visualProbeTicks(100, 112, {hazard(1, 101, 106, 111)}) == Ticks{100, 101, 104, 105, 106, 108, 111, 112});
    // outside the window, on the grid, twice the same
    CHECK(cacp::visualProbeTicks(100, 108, {hazard(1, 20, 104, 200), hazard(2, 20, 104, 108)}) == Ticks{100, 103, 104, 108});
    CHECK(cacp::visualProbeTicks(0, 1'200, {}).size() == 301);
    CHECK(cacp::visualProbeTicks(0, 1'201, {}).empty());
    CHECK(cacp::visualProbeTicks(10, 9, {}).empty());
    CHECK(cacp::visualProbeTicks(UINT64_MAX - 5, UINT64_MAX, {}) == Ticks{UINT64_MAX - 5, UINT64_MAX - 1});
}

TEST_CASE("visual_probe_v1 is JSON with every field", "[render][visual_probe]") {
    cacp::VisualProbeManifest m;
    m.buildId = "abc \"quoted\" \\ path";
    m.runSeed = UINT64_MAX;
    m.gameplayPolicyVersion = 11;
    m.plannerPolicyVersion = 12;
    m.playerProfileVersion = 13;
    m.visualInvariantsVersion = 14;
    m.catalogFingerprint = 0xABCULL;
    m.mappingMode = "structural";
    m.firstTick = 100;
    m.lastTick = 200;
    m.wavFile = "jukebox.wav";
    m.complete = false;
    m.missingTicks = {104, 108};
    m.frames = {{.tick = 100, .sampleFrame = 40'000, .transportEpoch = 3, .view = "player", .file = "p.png",
                 .telegraphs = 4, .activeHazards = 5, .walls = 6}};
    m.hazards = {{.eventId = 9, .patternId = "radial", .shape = "ring", .telegraphTick = 90, .activationTick = 170,
                  .endTick = 190, .committedBeforeTempoChange = true}};
    const auto j = nlohmann::json::parse(cacp::toJson(m));
    CHECK(j == nlohmann::json{
        {"schema", "visual_probe_v1"}, {"schema_version", 1}, {"build_id", m.buildId}, {"run_seed", UINT64_MAX},
        {"gameplay_policy_version", 11}, {"planner_policy_version", 12}, {"player_profile_version", 13},
        {"visual_invariants_version", 14}, {"catalog_fingerprint", "0x0000000000000abc"}, {"mapping_mode", "structural"},
        {"width", 1280}, {"height", 720}, {"first_tick", 100}, {"last_tick", 200}, {"wav_file", "jukebox.wav"},
        {"logical_skew_frames", 0}, {"complete", false}, {"missing_ticks", {104, 108}},
        {"frames", nlohmann::json::array({{{"tick", 100}, {"sample_frame", 40'000}, {"transport_epoch", 3},
            {"interpolation", 0.0}, {"view", "player"}, {"file", "p.png"}, {"telegraphs", 4}, {"active_hazards", 5}, {"walls", 6}}})},
        {"hazards", nlohmann::json::array({{{"event_id", 9}, {"pattern_id", "radial"}, {"shape", "ring"},
            {"telegraph_tick", 90}, {"activation_tick", 170}, {"end_tick", 190}, {"committed_before_tempo_change", true}}})}});
}

TEST_CASE("A capture steps the simulation forward and records both views", "[render][visual_probe]") {
    const Folder folder("plain");
    cacp::VisualProbeManifest m;
    m.firstTick = 100;
    m.lastTick = 120;
    m.hazards = {hazard(5, 102, 110, 118)};
    std::vector<std::uint64_t> steps;
    cacp::VisualProbeHooks hooks;
    hooks.advanceTo = [&](std::uint64_t tick, cacp::VisualProbeScene& scene) {
        steps.push_back(tick);
        scene = {7, 1, 2, 3};
        return true;
    };
    hooks.capture = [](const std::string&, const std::filesystem::path& png) -> std::optional<std::size_t> {
        return writeBytes(png, 10) ? std::optional<std::size_t>(10) : std::nullopt;
    };
    REQUIRE(cacp::runVisualProbe(m, folder.path, hooks));
    CHECK(steps == cacp::visualProbeTicks(100, 120, m.hazards));
    CHECK(m.complete);
    CHECK(m.missingTicks.empty());
    REQUIRE(m.frames.size() == 2 * steps.size());
    for (std::size_t i = 0; i < m.frames.size(); ++i) {
        const auto& f = m.frames[i];
        CHECK(f.tick == steps[i / 2]);
        CHECK(f.sampleFrame == 400 * f.tick);
        CHECK(f.interpolation == 0.0f);
        CHECK(f.view == (i % 2 == 0 ? "player" : "debug"));
        CHECK(f.transportEpoch == 7);
        CHECK(std::filesystem::exists(folder.path / f.file));
    }
    std::ifstream in(folder.path / "visual_probe_v1.json");
    CHECK(nlohmann::json::parse(in) == nlohmann::json::parse(cacp::toJson(m)));

    // the summary sheet: in order, player view only, exact where it must be
    std::vector<std::uint64_t> moments;
    for (const auto& k : cacp::keyMoments(m, m.hazards[0], "player")) {
        CHECK(m.frames[k.frame].view == "player");
        moments.push_back(m.frames[k.frame].tick);
    }
    CHECK(moments == std::vector<std::uint64_t>{102, 104, 109, 110, 112, 118});
}

TEST_CASE("The byte budget stops the capture and says so", "[render][visual_probe]") {
    const Folder folder("budget");
    cacp::VisualProbeManifest m;
    m.lastTick = 40;
    std::size_t bytes = 0;
    cacp::VisualProbeHooks hooks;
    hooks.advanceTo = [](std::uint64_t, cacp::VisualProbeScene&) { return true; };
    hooks.capture = [&](const std::string&, const std::filesystem::path& png) -> std::optional<std::size_t> {
        bytes += 100;
        return writeBytes(png, 100) ? std::optional<std::size_t>(100) : std::nullopt;
    };
    REQUIRE(cacp::runVisualProbe(m, folder.path, hooks, 550)); // two ticks whole, half of the third
    CHECK(bytes <= 550);
    CHECK_FALSE(m.complete);
    CHECK(m.frames.size() == 4);
    CHECK(m.missingTicks == std::vector<std::uint64_t>{8, 12, 16, 20, 24, 28, 32, 36, 40});
    std::size_t files = 0;
    for ([[maybe_unused]] const auto& e : std::filesystem::directory_iterator(folder.path)) ++files;
    CHECK(files == 5); // four images and the manifest: no half tick left behind
}

TEST_CASE("Images of any size stay inside the byte budget", "[render][visual_probe]") {
    const Folder folder("uneven");
    cacp::VisualProbeManifest m;
    m.lastTick = 12;
    std::vector<std::size_t> sizes; // of the images, in order; afterwards 100 each
    std::size_t next = 0;
    cacp::VisualProbeHooks hooks;
    hooks.advanceTo = [](std::uint64_t, cacp::VisualProbeScene&) { return true; };
    hooks.capture = [&](const std::string&, const std::filesystem::path& png) -> std::optional<std::size_t> {
        const std::size_t size = next < sizes.size() ? sizes[next] : 100;
        ++next;
        if (!writeBytes(png, size == 0 ? 7 : size) || size == 0) return std::nullopt; // 0: fails with half a file written
        return size;
    };
    const auto run = [&](std::uint64_t budget) {
        next = 0;
        std::filesystem::remove_all(folder.path);
        REQUIRE(cacp::runVisualProbe(m, folder.path, hooks, budget));
        std::uint64_t bytes = 0;
        std::size_t images = 0;
        for (const auto& e : std::filesystem::directory_iterator(folder.path)) {
            if (e.path().extension() != ".png") continue;
            bytes += e.file_size();
            ++images;
        }
        CHECK(bytes <= budget);
        CHECK(images == m.frames.size());
    };
    SECTION("a larger image near the limit") {
        sizes = {100, 100, 100, 300};
        run(500);
        CHECK_FALSE(m.complete);
        CHECK(m.frames.size() == 2);
        CHECK(m.missingTicks == std::vector<std::uint64_t>{4, 8, 12});
    }
    SECTION("the very last image is too large") {
        sizes = {100, 100, 100, 100, 100, 100, 100, 101};
        run(800);
        CHECK_FALSE(m.complete);
        CHECK(m.missingTicks == std::vector<std::uint64_t>{12});
    }
    SECTION("a budget used to the last byte is enough") {
        run(800);
        CHECK(m.complete);
        CHECK(m.missingTicks.empty());
    }
    SECTION("the first image is already too large") {
        run(50);
        CHECK_FALSE(m.complete);
        CHECK(m.frames.empty());
    }
    SECTION("an image thrown away gives its bytes back") {
        sizes = {100, 0}; // tick 0 loses its debug view
        run(600);
        CHECK(m.complete);
        CHECK(m.missingTicks == std::vector<std::uint64_t>{0});
        CHECK(m.frames.size() == 6);
    }
    SECTION("no limit") {
        run(UINT64_MAX);
        CHECK(m.complete);
        CHECK(m.frames.size() == 8);
    }
}

TEST_CASE("Ticks whose sample frame does not exist are refused", "[render][visual_probe]") {
    const Folder folder("overflow");
    cacp::VisualProbeManifest m;
    cacp::VisualProbeHooks hooks;
    hooks.advanceTo = [](std::uint64_t, cacp::VisualProbeScene&) { return true; };
    hooks.capture = [](const std::string&, const std::filesystem::path& png) -> std::optional<std::size_t> {
        return writeBytes(png, 1) ? std::optional<std::size_t>(1) : std::nullopt;
    };
    m.firstTick = m.lastTick = UINT64_MAX / 400;
    CHECK(cacp::runVisualProbe(m, folder.path, hooks));
    CHECK(m.frames.size() == 2);
    m.firstTick = m.lastTick = UINT64_MAX / 400 + 1;
    CHECK_FALSE(cacp::runVisualProbe(m, folder.path, hooks));
    CHECK(m.frames.empty());
}

TEST_CASE("The summary sheet of a threat with impossible times is empty", "[render][visual_probe]") {
    cacp::VisualProbeManifest m;
    m.lastTick = 20;
    for (std::uint64_t tick = 0; tick <= 20; ++tick) m.frames.push_back({.tick = tick, .view = "player"});
    CHECK(cacp::keyMoments(m, hazard(1, 2, 10, 18), "player").size() == 6);
    CHECK(cacp::keyMoments(m, hazard(1, 0, 0, 18), "player").empty());
    CHECK(cacp::keyMoments(m, hazard(1, 10, 2, 18), "player").empty());
    CHECK(cacp::keyMoments(m, hazard(1, 2, 18, 10), "player").empty());
}

TEST_CASE("A failed image is a gap, not the end of the capture", "[render][visual_probe]") {
    const Folder folder("gap");
    cacp::VisualProbeManifest m;
    m.lastTick = 12;
    cacp::VisualProbeHooks hooks;
    hooks.advanceTo = [](std::uint64_t, cacp::VisualProbeScene&) { return true; };
    hooks.capture = [](const std::string& view, const std::filesystem::path& png) -> std::optional<std::size_t> {
        if (png.filename() == "debug_00000004.png") return std::nullopt;
        return writeBytes(png, view.size()) ? std::optional<std::size_t>(view.size()) : std::nullopt;
    };
    REQUIRE(cacp::runVisualProbe(m, folder.path, hooks));
    CHECK(m.missingTicks == std::vector<std::uint64_t>{4});
    CHECK(m.frames.size() == 6);
    CHECK_FALSE(std::filesystem::exists(folder.path / "player_00000004.png"));

    SECTION("the simulation that ends early leaves gaps too") {
        hooks.advanceTo = [](std::uint64_t tick, cacp::VisualProbeScene&) { return tick < 8; };
        REQUIRE(cacp::runVisualProbe(m, folder.path, hooks));
        CHECK(m.missingTicks == std::vector<std::uint64_t>{4, 8, 12});
    }
    SECTION("a window that is not valid captures nothing") {
        m.lastTick = 5'000;
        CHECK_FALSE(cacp::runVisualProbe(m, folder.path, hooks));
        CHECK(m.frames.empty());
    }
}

TEST_CASE("A planned threat is described with its ticks", "[render][visual_probe]") {
    core::PlannedHazard h{.eventId = 3, .timing = *core::HazardTiming::create(401, 48'000, 96'001)};
    h.body.shape = core::HazardShape::Arc;
    const auto d = cacp::describeHazard(h, "rotating_arc");
    CHECK(d.eventId == 3);
    CHECK(d.patternId == "rotating_arc");
    CHECK(d.shape == "arc");
    CHECK(d.telegraphTick == 2); // never before its frame
    CHECK(d.activationTick == 120);
    CHECK(d.endTick == 241);
}
