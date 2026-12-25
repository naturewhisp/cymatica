#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "arena_renderer.h"
#include "frame_capture.h"
#include "jukebox.h"
#include "level_form_m3_probe.h"
#include "level_rehearsal.h"
#include "presentation_follower.h"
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

// Jukebox (D-M3-11, ADR-0011 P-03): images, audio and manifests of a level played by the coordinator of the game.
using namespace cymatica;
using session::LevelCoordinator;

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
    void render(LevelCoordinator& run, std::uint32_t frames) {
        run.feedAudio(frame(), engine);
        block.resize(static_cast<std::size_t>(frames) * 2);
        engine.processBlock(block.data(), frames);
        (void)engine.updateTelemetry();
    }
};

} // namespace

TEST_CASE("Jukebox: the seeds of the playtest and the others below 100 are refused", "[jukebox]") {
    for (const std::uint64_t seed : {0ULL, 1ULL, 2ULL, 3ULL, 99ULL}) {
        CHECK_FALSE(session::rehearseLevel({.seed = seed}, catalog()).valid());
        CHECK_FALSE(LevelCoordinator({.seed = seed}, catalog()).problem().empty());
        const auto r = cacp::runJukeboxV1({.seed = seed, .catalogDirectory = kPatterns}, {});
        CHECK_FALSE(r.passed);
        CHECK_FALSE(r.failureReason.empty());
    }
}

TEST_CASE("Jukebox: pauses stop the time of the piece and lose no note", "[jukebox]") {
    // Pauses inside section A, across the change to B, in B and right before the end; small and large blocks.
    struct Heard {
        std::vector<audio::AppliedEventRecord> events;
        std::uint64_t dropped, end;
    };
    const auto play = [&](std::uint32_t block, std::vector<std::uint64_t> pauseAt) {
        audio::AppliedEventLog log{audio::kEventChainLogCapacity};
        LevelCoordinator run({.seed = 100}, catalog());
        REQUIRE(run.problem().empty());
        Player player;
        REQUIRE(player.engine.setAppliedEventLog(&log));
        run.startAudio(player.engine);
        for (int guard = 0; !run.stopped() && guard < 20'000; ++guard) {
            player.render(run, block);
            run.feedAudio(player.frame(), player.engine); // the answers of this block
            run.stepTo(player.frame() / kTickFrames);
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
        CHECK(cacp::notesOffPlan(run.music().intentsPerPhrase, log.records()) == 0);
        return Heard{{log.records().begin(), log.records().end()}, player.engine.droppedScheduledEvents(), run.stopAck().sampleFrame};
    };
    const Heard straight = play(480, {});
    CHECK(straight.dropped == 0);
    const LevelCoordinator plan({.seed = 100}, catalog());
    const auto boundary = plan.music().sections.boundaryB;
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

TEST_CASE("SEM-59: the last notes of a level fade away instead of being cut", "[jukebox]") {
    const std::uint64_t seed = GENERATE(100ULL, 102ULL, 103ULL);
    CAPTURE(seed);
    LevelCoordinator run({.seed = seed}, catalog());
    REQUIRE(run.problem().empty());
    Player player;
    run.startAudio(player.engine);
    const std::uint64_t end = run.endFrame();
    // Loudest sample of each tenth of a second, from one second before the end of the form to five after it.
    std::vector<float> peaks(60, 0.0f);
    // Counted here: after the Stop the frames of the engine stand still.
    for (std::uint64_t first = 0; first + 480 <= end + 5 * 48'000; first += 480) {
        player.render(run, 480);
        run.feedAudio(player.frame(), player.engine);
        run.stepTo(std::min(player.frame(), end) / kTickFrames);
        for (std::size_t i = 0; i < 480; ++i) {
            const std::uint64_t at = first + i + 48'000;
            if (at < end || at >= end + 6 * 48'000) continue;
            float& peak = peaks[static_cast<std::size_t>(at - end) / 4'800];
            peak = std::max({peak, std::abs(player.block[2 * i]), std::abs(player.block[2 * i + 1])});
        }
    }
    const float before = peaks[9]; // the last tenth of a second of the form
    REQUIRE(before > 0.05f);
    CHECK(peaks[11] > before * 0.5f);           // no cut
    CHECK(peaks[20] > before * 0.1f);           // a second later it still rings
    CHECK(peaks[25] < peaks[15]);               // and goes down
    CHECK(peaks[35] < before * 0.05f);
    CHECK(*std::max_element(peaks.begin() + 41, peaks.end()) == 0.0f); // then silence
    CHECK(run.stopped());
    CHECK(run.stopAck().sampleFrame == run.stopFrame());
    CHECK(run.rejectedCommands() == 0);
    CHECK(player.engine.droppedScheduledEvents() == 0);
}

TEST_CASE("SEM-59: the level is over at the end of its form, while the last notes still fade", "[jukebox]") {
    LevelCoordinator run({.seed = 100}, catalog());
    Player player;
    run.startAudio(player.engine);
    const auto go = [&](std::uint64_t to) {
        while (player.frame() < to) {
            player.render(run, 480);
            run.feedAudio(player.frame(), player.engine);
            run.stepTo(std::min(player.frame(), run.endFrame()) / kTickFrames);
        }
    };
    // A pause asked just before the end is answered after it, and can still be taken back.
    go(run.endFrame() - 480);
    CHECK_FALSE(run.over());
    REQUIRE(run.togglePause(player.engine));
    player.render(run, 480);
    run.feedAudio(player.frame(), player.engine);
    REQUIRE(run.paused());
    REQUIRE(run.togglePause(player.engine));
    player.render(run, 480);
    run.feedAudio(player.frame(), player.engine);
    CHECK_FALSE(run.paused());
    go(run.endFrame() + 48'000);
    CHECK(run.over());
    CHECK_FALSE(run.stopped());
    CHECK_FALSE(run.togglePause(player.engine)); // nothing left to pause
    CHECK(session::checkPlayedLevel(run, session::rehearseLevel({.seed = 100}, catalog())).empty());
}

TEST_CASE("Jukebox: the drawn frame follows the audio, smoothly, without going back or ahead", "[jukebox]") {
    session::PresentationFollower follower;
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
    LevelCoordinator run({.seed = 100}, catalog());
    REQUIRE(run.problem().empty());
    Player player;
    REQUIRE(player.engine.setAppliedEventLog(&log));
    run.startAudio(player.engine);
    while (!run.stopped() && player.frame() < 2 * run.endFrame()) {
        player.render(run, 480);
        run.feedAudio(player.frame(), player.engine);
        run.stepTo(player.frame() / kTickFrames);
    }
    run.stepTo(core::frameToTick(run.endFrame()));
    const std::vector<audio::AppliedEventRecord> records(log.records().begin(), log.records().end());
    REQUIRE(cacp::notesOffPlan(run.music().intentsPerPhrase, records) == 0);
    int tried = 0;
    for (const auto& p : run.slots()) {
        if (p.hazards.empty()) continue;
        const auto* definition = catalog().find(p.decision.patternId);
        REQUIRE(definition != nullptr);
        const auto& music = run.music().contexts[p.phrase];
        const auto waves = cacp::explainWaves(p, *definition, music, run.config().mapping, records);
        for (std::size_t i = 0; i < waves.size(); ++i) {
            const auto& w = waves[i];
            CAPTURE(p.decision.patternId, w.activationFrame);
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
            CHECK_FALSE(cacp::explainWaves(p, *definition, music, run.config().mapping, lost)[i].explained);
            CHECK(cacp::notesOffPlan(run.music().intentsPerPhrase, lost) == refused);
        }
    }
    CHECK(tried > 20);
    auto late = records;
    const auto note = std::find_if(late.begin(), late.end(), [](const auto& r) { return r.id.type == audio::AudioEventType::NoteOn; });
    REQUIRE(note != late.end());
    ++note->consumedFrame;
    CHECK(cacp::notesOffPlan(run.music().intentsPerPhrase, late) == 2); // missing at its frame, extra at the other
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

    // The same music as the probe of M3.2e, sample by sample, up to the NoteOff of the last notes: the probe cuts them
    // there, the game lets them fade (ADR-0011 P-13).
    const auto probe = cacp::runLevelFormM3Offline(100, (folder.path / "b").string());
    REQUIRE(probe.passed);
    std::ifstream in(r.manifestPath);
    const auto j = nlohmann::json::parse(in);
    const auto samples = [](const std::filesystem::path& file, std::uint64_t frames) {
        std::ifstream wav(file, std::ios::binary);
        const std::vector<char> bytes{std::istreambuf_iterator<char>(wav), {}};
        REQUIRE(bytes.size() > frames * 4);
        return std::vector<char>(bytes.end() - static_cast<std::ptrdiff_t>(frames * 4), bytes.end()); // stereo, 16 bits
    };
    const auto game = samples(folder.path / "a" / "jukebox_v1.wav", r.capturedFrames);
    const auto cut = samples(probe.wavFilePath, probe.totalCapturedFrames);
    const std::uint64_t release = j.at("end_frame").get<std::uint64_t>() - audio::kFixtureM24V1ReleaseLeadFrames;
    REQUIRE(cut.size() > release * 4);
    REQUIRE(game.size() > cut.size());
    CHECK(static_cast<std::uint64_t>(std::mismatch(cut.begin(), cut.end(), game.begin()).first - cut.begin()) / 4 >= release);
    CHECK_FALSE(std::equal(cut.begin(), cut.end(), game.begin())); // and there they part
    CHECK(j.at("verdict") == "PASS");
    CHECK(j.at("threat_source") == "candidate_generator");
    CHECK(j.at("mapping_mode") == "structural");
    CHECK(j.at("level_check").at("valid") == true);
    CHECK(j.at("level_check").at("walls") == 0);
    CHECK(j.at("screen_to_speaker_delay") == "not_measured");
    CHECK(j.at("notes_off_plan") == 0);
    CHECK(j.at("max_lead_note_tick_offset") == 0);
    CHECK(j.at("slots").size() == 20);
    CHECK(j.at("wav_sha256") == r.wavSha256);
    std::ifstream visualIn(folder.path / "a" / "visual_probe_v1.json");
    const auto v = nlohmann::json::parse(visualIn);
    CHECK(v.at("mapping_mode") == "structural");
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

TEST_CASE("jukebox_v1 passes on several seeds, windows and mappings", "[jukebox][slow]") {
    Folder folder;
    const auto capture = [](const gameplay::SimulationView&, const std::string&, const std::filesystem::path& png) {
        std::ofstream(png) << "x";
        return std::optional<std::size_t>(1);
    };
    for (std::uint64_t seed = 101; seed < 113; ++seed) {
        CAPTURE(seed);
        const auto r = cacp::runJukeboxV1({.seed = seed, .mapping = static_cast<generation::MappingMode>(seed % 3), .fromTick = (seed - 101) * 600, .catalogDirectory = kPatterns, .outputDirectory = folder.path}, capture);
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
