#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "arena_renderer.h"
#include "frame_capture.h"
#include "jukebox.h"
#include "level_form_m3_probe.h"
#include "sha256.h"
#include "visual_invariants.h"
#include "visual_probe.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <vector>

// Jukebox, first part (D-M3-11, ADR-0011 P-03): the piece of the level and test threats on one plan.
using namespace cymatica;
using cacp::JukeboxRun;

namespace {

constexpr std::uint32_t kTickFrames = static_cast<std::uint32_t>(core::kFramesPerTick);
const std::filesystem::path kPatterns = std::filesystem::path(CYMATICA_SOURCE_DIR) / "data" / "patterns";

const generation::PatternCatalog& catalog() {
    static const auto loaded = generation::loadPatternCatalog(kPatterns);
    REQUIRE(loaded.ok());
    return loaded.catalog;
}

struct Folder {
    std::filesystem::path path{std::filesystem::temp_directory_path() / ("cymatica_jukebox_" + std::to_string(std::random_device{}()))};
    ~Folder() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

// The engine without a device, in blocks of any size, as a callback would ask them.
struct Player {
    audio::AudioEngine engine;
    std::vector<float> block;
    std::uint64_t frame() const { return engine.framesRendered(); }
    Player() { REQUIRE(engine.initOffline({48'000, 2, 220.0f})); }
    void render(JukeboxRun& run, std::uint32_t frames) {
        run.feedAudio(frame(), engine);
        block.resize(static_cast<std::size_t>(frames) * 2);
        engine.processBlock(block.data(), frames);
        (void)engine.updateTelemetry();
    }
};

std::size_t threatsOf(const JukeboxRun& run) {
    std::size_t n = 0;
    for (const auto& p : run.patterns()) n += p.hazards.size();
    return n;
}

} // namespace

TEST_CASE("Jukebox: same seed, same threats, whatever the pace of the window", "[jukebox]") {
    JukeboxRun a(100, catalog()), b(100, catalog());
    REQUIRE(a.valid());
    const std::uint64_t last = core::frameToTick(a.endFrame()) + 1;
    a.stepTo(last);
    for (std::uint64_t tick = 0; tick < last; tick += 7) b.stepTo(tick);
    b.stepTo(last);
    CHECK(a.patterns() == b.patterns());
    CHECK(threatsOf(a) > 100);
}

TEST_CASE("Jukebox: on many seeds every slot has its test threats, twice each pattern, and all of them end", "[jukebox]") {
    for (std::uint64_t seed = 100; seed < 140; ++seed) {
        CAPTURE(seed);
        JukeboxRun run(seed, catalog());
        REQUIRE(run.valid());
        const std::uint64_t last = core::frameToTick(run.endFrame());
        std::uint64_t pictured = 0;
        for (std::uint64_t tick = 0; tick <= last; ++tick) {
            run.stepTo(tick);
            const auto view = run.view();
            if (view.tick != tick || view.showPlayer || !view.walls.empty()) FAIL("wrong view at tick " << tick);
            pictured += view.figure.valid();
        }
        REQUIRE(run.patterns().size() == 20);
        std::map<std::string, int> uses;
        std::set<std::uint64_t> ids;
        for (const auto& p : run.patterns()) {
            CAPTURE(p.slotIndex, p.patternId);
            CHECK(p.status == "Staged");
            ++uses[p.patternId];
            for (const auto& h : p.hazards) {
                CHECK(ids.insert(h.eventId).second);
                CHECK(h.timing.endFrame() <= run.endFrame());
            }
        }
        CHECK(uses.size() == 10);
        CHECK(std::all_of(uses.begin(), uses.end(), [](const auto& u) { return u.second == 2; }));
        CHECK(run.threatsWithoutPlace() == 0);
        CHECK(pictured > 0);
        // The plate at rest: nothing alive, no figure.
        CHECK(run.liveTelegraphs() + run.liveActive() == 0);
        CHECK_FALSE(run.view().figure.valid());
        CHECK(run.view().beatPhase == 0.0f);
    }
}

TEST_CASE("Jukebox: the seeds of the playtest and the others below 100 are refused", "[jukebox]") {
    for (const std::uint64_t seed : {0ULL, 1ULL, 2ULL, 3ULL, 99ULL}) {
        CHECK_FALSE(JukeboxRun(seed, catalog()).valid());
        const auto r = cacp::runJukeboxV1({.seed = seed, .catalogDirectory = kPatterns}, {});
        CHECK_FALSE(r.passed);
        CHECK_FALSE(r.failureReason.empty());
    }
}

TEST_CASE("Jukebox: a slot whose threats are refused stays empty and the rest goes on", "[jukebox]") {
    generation::PatternCatalog longOnly;
    for (const auto& p : catalog().patterns) {
        if (p.durationSixteenths > 16) longOnly.patterns.push_back(p);
    }
    JukeboxRun run(100, longOnly);
    REQUIRE(run.valid());
    run.stepTo(core::frameToTick(run.endFrame()));
    REQUIRE(run.patterns().size() == 20);
    CHECK(run.patterns()[0].status != "Staged"); // the first slot has half the room
    CHECK(run.patterns()[0].hazards.empty());
    CHECK(run.patterns()[1].status == "Staged");
}

TEST_CASE("Jukebox: pauses stop the time of the piece and lose no note", "[jukebox]") {
    // Pauses inside section A, across the change to B, in B and right before the end; small and large blocks.
    struct Heard {
        std::vector<audio::AppliedEventRecord> events;
        std::uint64_t dropped, end;
    };
    const auto play = [&](std::uint32_t block, std::vector<std::uint64_t> pauseAt) {
        audio::AppliedEventLog log{audio::kEventChainLogCapacity};
        JukeboxRun run(100, catalog());
        REQUIRE(run.valid());
        Player player;
        REQUIRE(player.engine.setAppliedEventLog(&log));
        run.startAudio(player.engine);
        for (int guard = 0; !run.stopped() && guard < 20'000; ++guard) {
            player.render(run, block);
            run.feedAudio(player.frame(), player.engine); // the answers of this block
            if (!pauseAt.empty() && player.frame() >= pauseAt.front()) {
                pauseAt.erase(pauseAt.begin());
                CHECK(run.togglePause(player.engine));
                CHECK_FALSE(run.togglePause(player.engine)); // not answered yet
                player.render(run, block);
                run.feedAudio(player.frame(), player.engine);
                CHECK(run.paused());
                const std::uint64_t frozen = player.frame();
                for (int k = 0; k < 50; ++k) player.render(run, block);
                CHECK(player.frame() == frozen);
                CHECK(run.togglePause(player.engine));
                player.render(run, block);
                run.feedAudio(player.frame(), player.engine);
                CHECK_FALSE(run.paused());
            }
        }
        CHECK(run.stopped());
        CHECK(pauseAt.empty());
        CHECK_FALSE(run.togglePause(player.engine)); // after the end
        CHECK(run.rejectedCommands() == 0);
        CHECK(run.tempoAcks().size() == 3);
        CHECK(log.overflow() == 0);
        CHECK(cacp::notesOffPlan(run.music(), log.records()) == 0);
        return Heard{{log.records().begin(), log.records().end()}, player.engine.droppedScheduledEvents(), run.stopAck().sampleFrame};
    };
    const Heard straight = play(480, {});
    CHECK(straight.dropped == 0);
    const JukeboxRun plan(100, catalog());
    const auto boundary = plan.music().sectionBoundariesFrames.boundaryB;
    const std::uint32_t block = GENERATE(480U, 2'048U, 4'096U);
    CAPTURE(block);
    const Heard paused = play(block, {200'000, boundary - block - 1'000, boundary + 300'000, plan.endFrame() - 2 * block - 100});
    CHECK(paused.dropped == 0);
    CHECK(paused.end == straight.end);
    REQUIRE(paused.events.size() == straight.events.size());
    for (std::size_t i = 0; i < paused.events.size(); ++i) {
        CHECK(paused.events[i].id == straight.events[i].id);
        CHECK(paused.events[i].consumedFrame == straight.events[i].consumedFrame);
        CHECK(paused.events[i].disposition == straight.events[i].disposition);
    }
}

TEST_CASE("Jukebox: the drawn frame follows the audio, smoothly, without going back or ahead", "[jukebox]") {
    cacp::PresentationFollower follower;
    audio::AudioTelemetryFrame t;
    t.transportState = audio::TransportState::Running;
    std::uint64_t previous = 0;
    // A device of 480 frames read by a window at 60 images per second.
    for (int image = 1; image <= 600; ++image) {
        const std::uint64_t rendered = 480 * (static_cast<std::uint64_t>(image) * 800 / 480 + 1);
        t.renderCursor = rendered;
        t.presentationCursor = rendered - 480;
        const std::uint64_t f = follower.advance(t, 1.0 / 60.0);
        CHECK(f >= previous);
        CHECK(f <= t.renderCursor);
        if (image > 60) {
            CHECK(f - previous >= 800 - 60); // even steps, where the estimate moves by 480 or 960
            CHECK(f - previous <= 800 + 60);
            CHECK(std::abs(static_cast<double>(f) - static_cast<double>(t.presentationCursor)) < 480.0);
        }
        previous = f;
    }
    t.transportState = audio::TransportState::Paused;
    t.presentationCursor = t.renderCursor;
    CHECK(follower.advance(t, 5.0) == previous);
    // After a stall it takes the estimate at once.
    t.transportState = audio::TransportState::Running;
    t.renderCursor += 48'000;
    t.presentationCursor = t.renderCursor - 480;
    CHECK(follower.advance(t, 0.01) == t.presentationCursor);
}

TEST_CASE("Jukebox: a lost note is not a silent role (DIF-M3JB-01)", "[jukebox]") {
    audio::AppliedEventLog log{audio::kEventChainLogCapacity};
    JukeboxRun run(100, catalog());
    REQUIRE(run.valid());
    Player player;
    REQUIRE(player.engine.setAppliedEventLog(&log));
    run.startAudio(player.engine);
    while (!run.stopped() && player.frame() < 2 * run.endFrame()) {
        player.render(run, 480);
        run.feedAudio(player.frame(), player.engine);
    }
    run.stepTo(core::frameToTick(run.endFrame()));
    const std::vector<audio::AppliedEventRecord> records(log.records().begin(), log.records().end());
    REQUIRE(cacp::notesOffPlan(run.music(), records) == 0);
    int tried = 0;
    for (const auto& p : run.patterns()) {
        const auto* definition = catalog().find(p.patternId);
        REQUIRE(definition != nullptr);
        const auto& music = run.music().contexts[p.phrase];
        const auto waves = cacp::explainWaves(p, *definition, music, records);
        for (std::size_t i = 0; i < waves.size(); ++i) {
            const auto& w = waves[i];
            CAPTURE(p.patternId, w.activationFrame);
            CHECK(w.explained);
            if (!w.onLeadNote) continue;
            ++tried;
            // The voices refuse every note of the lead role from this one to the next wave: no drop is counted.
            const std::uint64_t to = i + 1 < waves.size() ? waves[i + 1].activationFrame : UINT64_MAX;
            auto lost = records;
            std::uint64_t refused = 0;
            for (auto& r : lost) {
                if (r.id.type != audio::AudioEventType::NoteOn || static_cast<std::uint32_t>(r.id.role) != w.leadRole ||
                    r.consumedFrame < w.activationFrame || r.consumedFrame >= to) continue;
                r.disposition = audio::EventDisposition::Ignored;
                ++refused;
            }
            CHECK_FALSE(cacp::explainWaves(p, *definition, music, lost)[i].explained);
            CHECK(cacp::notesOffPlan(run.music(), lost) == refused);
        }
    }
    CHECK(tried > 20);
    auto late = records;
    const auto note = std::find_if(late.begin(), late.end(), [](const auto& r) { return r.id.type == audio::AudioEventType::NoteOn; });
    REQUIRE(note != late.end());
    ++note->consumedFrame;
    CHECK(cacp::notesOffPlan(run.music(), late) == 2); // missing at its frame, extra at the other
}

TEST_CASE("jukebox_v1: images, WAV and manifest of one plan, and the WAV of M3.2e", "[jukebox]") {
    Folder folder;
    std::uint64_t lastTick = 0;
    int images = 0;
    const auto capture = [&](const gameplay::SimulationView& state, const std::string&, const std::filesystem::path& png) {
        CHECK(state.interpolation == 0.0f);
        CHECK(state.tick >= lastTick);
        lastTick = state.tick;
        ++images;
        std::ofstream(png) << "x";
        return std::optional<std::size_t>(1);
    };
    const auto r = cacp::runJukeboxV1({.seed = 100, .visualInvariantsVersion = 1, .catalogDirectory = kPatterns, .outputDirectory = folder.path / "a"}, capture);
    INFO(r.failureReason);
    CHECK(r.passed);
    CHECK(static_cast<std::size_t>(images) == r.visual.frames.size());

    // The same music as the probe of M3.2e, sample by sample.
    const auto probe = cacp::runLevelFormM3Offline(100, (folder.path / "b").string());
    REQUIRE(probe.passed);
    CHECK(r.wavSha256 == probe.wavSha256);

    std::ifstream in(r.manifestPath);
    const auto j = nlohmann::json::parse(in);
    CHECK(j.at("verdict") == "PASS");
    CHECK(j.at("test_threats") == true);
    CHECK(j.at("threat_source") == "test_cycle");
    CHECK(j.at("screen_to_speaker_delay") == "not_measured");
    CHECK(j.at("notes_off_plan") == 0);
    CHECK(j.at("max_lead_note_tick_offset") == 0);
    CHECK(j.at("patterns").size() == 20);
    CHECK(j.at("wav_sha256") == r.wavSha256);
    std::ifstream visualIn(folder.path / "a" / "visual_probe_v1.json");
    const auto v = nlohmann::json::parse(visualIn);
    CHECK(v.at("mapping_mode") == "test_cycle");
    CHECK(v.at("complete") == true);
    CHECK(v.at("missing_ticks").empty());
    // The window stands across the change of tempo: both epochs are there, changing on the boundary.
    const std::uint64_t boundary = j.at("boundary_b_frame");
    for (const auto& f : v.at("frames")) {
        CHECK(f.at("transport_epoch") == (f.at("sample_frame").get<std::uint64_t>() >= boundary ? 3 : 2));
    }
    // Both ways a wave can start are there, and the notes fall in the tick of their activation.
    CHECK(std::any_of(r.waves.begin(), r.waves.end(), [](const auto& w) { return w.onLeadNote; }));
    for (const auto& w : r.waves) {
        CAPTURE(w.slotIndex, w.activationFrame, w.noteOffsetFrames);
        CHECK(w.explained);
        if (w.onLeadNote) CHECK(core::frameToTick(w.activationFrame + static_cast<std::uint64_t>(w.noteOffsetFrames)) == w.activationTick);
    }
}

TEST_CASE("jukebox_v1 does not pass with a lost image (NT-29) or without the catalog", "[jukebox]") {
    Folder folder;
    int calls = 0;
    const auto r = cacp::runJukeboxV1({.seed = 100, .catalogDirectory = kPatterns, .outputDirectory = folder.path},
                                      [&](const gameplay::SimulationView&, const std::string&, const std::filesystem::path& png) {
                                          std::ofstream(png) << "x";
                                          return ++calls == 9 ? std::nullopt : std::optional<std::size_t>(1);
                                      });
    CHECK_FALSE(r.passed);
    CHECK(r.visual.complete); // it speaks of the byte budget only
    CHECK(r.visual.missingTicks.size() == 1);
    const auto lost = cacp::runJukeboxV1({.catalogDirectory = folder.path / "nowhere"}, {});
    CHECK_FALSE(lost.passed);
}

TEST_CASE("jukebox_v1 passes on several seeds and windows", "[jukebox][slow]") {
    Folder folder;
    const auto capture = [](const gameplay::SimulationView&, const std::string&, const std::filesystem::path& png) {
        std::ofstream(png) << "x";
        return std::optional<std::size_t>(1);
    };
    for (std::uint64_t seed = 101; seed < 113; ++seed) {
        CAPTURE(seed);
        const auto r = cacp::runJukeboxV1({.seed = seed, .fromTick = (seed - 101) * 600, .catalogDirectory = kPatterns, .outputDirectory = folder.path}, capture);
        INFO(r.failureReason);
        CHECK(r.passed);
    }
}

TEST_CASE("jukebox_v1 draws with the renderer of the game", "[jukebox][gpu]") {
    Folder folder;
    graphics::HiddenWindow window;
    REQUIRE(window.ready());
    graphics::ArenaRenderer renderer;
    const auto r = cacp::runJukeboxV1({.seed = 100, .visualInvariantsVersion = graphics::kVisualInvariantsVersion, .catalogDirectory = kPatterns, .outputDirectory = folder.path},
                                      [&](const gameplay::SimulationView& state, const std::string& view, const std::filesystem::path& png) {
                                          return graphics::captureView(renderer, state, view == "debug" ? graphics::ViewMode::Debug : graphics::ViewMode::Player, png);
                                      });
    INFO(r.failureReason);
    CHECK(r.passed);
}
