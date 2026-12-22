#include "jukebox_app.h"

#include "arena_renderer.h"
#include "audio_engine.h"
#include "data_path.h"
#include "fixed_step.h"
#include "frame_capture.h"
#include "jukebox.h"
#include "level_rehearsal.h"
#include "presentation_follower.h"
#include "scene.h"
#include "version_ids.h"
#include "visual_invariants.h"
#include "visual_probe.h"
#include "visual_probe_session.h"

#include "raylib.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace cymatica;

// Opening the window costs an image of 60 to 100 ms: the measures of the images start after it. The first threat shows
// later still, and the suspensions are counted from the start.
constexpr double kWarmUpSeconds = 1.0;

struct Options {
    bool live{false};
    bool scenario{false};
    double smokeSeconds{0.0};
    cacp::JukeboxOptions run{};
};

template <typename Number>
bool parseNumber(const char* text, Number& out) {
    const char* end = text + std::strlen(text);
    const auto [stop, error] = std::from_chars(text, end, out);
    return error == std::errc{} && stop == end && stop != text;
}

const char* mappingName(generation::MappingMode mapping) {
    return generation::kMappingModeNames[static_cast<std::size_t>(mapping)].data();
}

bool parseMapping(const char* text, generation::MappingMode& out) {
    for (std::size_t i = 0; i < generation::kMappingModeNames.size(); ++i) {
        if (generation::kMappingModeNames[i] != text) continue;
        out = static_cast<generation::MappingMode>(i);
        return true;
    }
    return false;
}

// The versions are those of the manifest.
std::string windowTitle(const Options& options, const generation::PatternCatalog& catalog) {
    char text[256];
    std::snprintf(text, sizeof text,
                  "CYMATICA jukebox | seed %llu | mapping %s | LevelFormM3_v1 | planner %08x | regole %08x | catalogo %016llx | "
                  "segni v%u | build %s",
                  static_cast<unsigned long long>(options.run.seed), mappingName(options.run.mapping), audio::kPlannerPolicyVersion.toU32(),
                  core::GAMEPLAY_POLICY_VERSION_ID.toU32(),
                  static_cast<unsigned long long>(catalog.fingerprint), graphics::kVisualInvariantsVersion, CYMATICA_BUILD_ID);
    return text;
}

int runScenario(const Options& options) {
    std::printf("[cacp] Running scenario 'jukebox_v1' (D-M3-11: LevelFormM3_v1 and its threats, seed %llu, mapping %s)...\n",
                static_cast<unsigned long long>(options.run.seed), mappingName(options.run.mapping));
    graphics::HiddenWindow window;
    if (!window.ready()) {
        std::fprintf(stderr, "[cacp] ERROR: jukebox_v1 needs a graphics card\n");
        return 1;
    }
    graphics::ArenaRenderer renderer;
    const auto r = cacp::runJukeboxV1(options.run, [&](const gameplay::SimulationView& state, const std::string& view,
                                                       const std::filesystem::path& png) {
        return graphics::captureView(renderer, state, view == "debug" ? graphics::ViewMode::Debug : graphics::ViewMode::Player, png);
    });
    // One summary sheet per pattern: its first threat with all six moments inside the window.
    bool sheetsOk = true;
    std::set<std::string> done;
    for (const auto& h : r.visual.hazards) {
        if (done.contains(h.patternId)) continue;
        const auto moments = cacp::keyMoments(r.visual, h, "player");
        if (moments.size() != 6) continue;
        std::vector<graphics::SheetCell> cells;
        for (const auto& k : moments) cells.push_back({r.directory / r.visual.frames[k.frame].file, k.label});
        sheetsOk = graphics::writeSheet(cells, r.directory / ("sheet_" + h.patternId + ".png")).has_value() && sheetsOk;
        done.insert(h.patternId);
    }
    std::printf("[cacp] Verdict: %s %s%s\n", r.passed && sheetsOk ? "PASS" : "FAIL", r.failureReason.c_str(),
                sheetsOk ? "" : " (summary sheet not written; the manifest speaks of the capture only)");
    std::printf("[cacp] level: %s; rehearsal %.1f ms\n[cacp] images %zu, sheets %zu, waves %zu, notes %llu, peak %.2f dBFS, WAV %s\n[cacp] Manifest: %s\n",
                r.validity.summary.c_str(), r.rehearsalMilliseconds, r.visual.frames.size(), done.size(), r.waves.size(), static_cast<unsigned long long>(r.appliedNotes),
                static_cast<double>(r.peakDbfs), r.wavSha256.c_str(), r.manifestPath.string().c_str());
    return r.passed && sheetsOk ? 0 : 1;
}

int runLive(const Options& options) {
    const auto loaded = generation::loadPatternCatalog(options.run.catalogDirectory);
    if (!loaded.ok() || loaded.catalog.patterns.empty()) {
        std::fprintf(stderr, "[jukebox] ERROR: patterns not loaded from %s\n",
                     options.run.catalogDirectory.string().c_str());
        return 1;
    }
    // The whole check of the level ends before the window and the audio exist (D-M3-10).
    const session::LevelConfig level{.seed = options.run.seed, .mapping = options.run.mapping, .walls = {}};
    const session::LevelRehearsal rehearsal = session::rehearseLevel(level, loaded.catalog);
    if (!rehearsal.valid()) {
        std::fprintf(stderr, "[jukebox] ERROR: the level of seed %llu is not valid: %s\n",
                     static_cast<unsigned long long>(options.run.seed), rehearsal.problem.c_str());
        return 1;
    }
    std::printf("[jukebox] level valid (%s), rehearsal_ms=%.1f\n", rehearsal.validity.summary.c_str(), rehearsal.milliseconds);
    const auto run = std::make_unique<session::LevelCoordinator>(level, loaded.catalog);

    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(1280, 720, windowTitle(options, loaded.catalog).c_str());
    if (!IsWindowReady()) {
        std::fprintf(stderr, "[jukebox] ERROR: window not opened\n");
        return 1;
    }
    SetTargetFPS(60);
    auto renderer = std::make_unique<graphics::ArenaRenderer>(); // goes before the window

    // Tempo, start and first notes wait in the engine before the device asks for its first block.
    audio::AudioEngine engine;
    bool audioOk = engine.init({48'000, 2, 220.0f});
    if (audioOk) {
        run->startAudio(engine);
        audioOk = engine.startTone(220.0f, 0.0f); // starts the device; the diagnostic tone stays silent
    }
    if (!audioOk) std::fprintf(stderr, "[jukebox] ERROR: no audio device\n");

    // Past the last note the plate comes to rest, then nothing moves until Esc.
    const std::uint64_t restTick = core::frameToTick(run->endFrame()) + graphics::kDissolveTicks;
    const std::uint32_t suspensionTicks = core::FixedStepConfig{}.overloadThresholdTicks;
    session::PresentationFollower follower;
    std::uint64_t shown = 0; // the frame drawn last
    double worstFrame = 0.0;
    double worstFrameAt = 0.0; // seconds from the opening of the window
    std::uint64_t frames = 0;
    std::uint64_t mostTicks = 0;
    std::uint32_t suspensions = 0;
    const double start = GetTime();
    double previous = start;
    double measuredSeconds = 0.0;
    std::uint64_t measured = 0;
    while (audioOk && run->problem().empty() && !WindowShouldClose()) {
        const double now = GetTime();
        const double delta = now - previous;
        previous = now;
        if (options.smokeSeconds > 0.0 && now - start >= options.smokeSeconds) break;

        run->feedAudio(engine.framesRendered(), engine); // first: its answers say whether the piece has ended
        if (IsKeyPressed(KEY_P)) (void)run->togglePause(engine);
        (void)engine.updateTelemetry();

        std::uint64_t frame = follower.advance(engine.telemetry(), delta);
        if (run->stopped()) { // the time of the audio stands still: the window alone goes on to the rest
            frame = std::min(shown + static_cast<std::uint64_t>(std::max(delta, 0.0) * 48'000.0), restTick * core::kFramesPerTick);
        }
        shown = frame;
        const std::uint64_t before = run->nextTick();
        const std::uint64_t tick = std::max(frame / core::kFramesPerTick, before == 0 ? 0 : before - 1);
        run->stepTo(tick);
        const std::uint64_t ticks = run->nextTick() - before;
        // No tick is thrown away: a jump that reaches the limit of the game is a technical suspension of the picture.
        if (frames > 0 && ticks >= suspensionTicks) ++suspensions;
        if (now - start - delta >= kWarmUpSeconds) {
            ++measured;
            measuredSeconds += delta;
            mostTicks = std::max(mostTicks, ticks);
            if (delta > worstFrame) {
                worstFrame = delta;
                worstFrameAt = now - start;
            }
        }
        BeginDrawing();
        renderer->draw(run->view(static_cast<std::uint32_t>(frame % core::kFramesPerTick)), graphics::ViewMode::Player,
                       GetScreenWidth(), GetScreenHeight());
        EndDrawing();
        ++frames;
    }
    const double total = GetTime() - start;

    audio::AudioDeviceReport device;
    const bool deviceKnown = engine.deviceReport(device);
    const std::uint64_t audioFrames = engine.framesRendered();
    const std::uint64_t dropped = engine.droppedScheduledEvents();
    engine.shutdown();
    renderer.reset();
    CloseWindow();

    // A level closed before its end was not played whole: there is nothing to compare.
    std::string problem = run->problem();
    if (problem.empty() && run->stopped()) problem = session::checkPlayedLevel(*run, rehearsal);
    std::printf("[jukebox] seed=%llu mapping=%s build=%s frames=%llu seconds=%.2f avg_fps=%.1f worst_frame_ms=%.1f worst_frame_at_s=%.2f suspensions=%u "
                "max_ticks_per_frame=%llu audio_frames=%llu ticks=%llu finished=%s dropped_notes=%llu threats_without_place=%u late_plans=%zu "
                "device_period_frames=%u screen_to_speaker_delay=not_measured audio=%s level=%s\n",
                static_cast<unsigned long long>(options.run.seed), mappingName(options.run.mapping), CYMATICA_BUILD_ID, static_cast<unsigned long long>(frames),
                total, measuredSeconds > 0.0 ? static_cast<double>(measured) / measuredSeconds : 0.0, worstFrame * 1000.0, worstFrameAt, suspensions,
                static_cast<unsigned long long>(mostTicks), static_cast<unsigned long long>(audioFrames),
                static_cast<unsigned long long>(run->nextTick()), run->stopped() ? "yes" : "no",
                static_cast<unsigned long long>(dropped), run->threatsWithoutPlace(), run->record().runtimeInterventions.size(),
                deviceKnown ? device.internalPeriodFrames : 0U, audioOk ? "OK" : "FAIL", problem.empty() ? "OK" : problem.c_str());
    return audioOk && problem.empty() ? 0 : 1;
}

} // namespace

std::optional<int> runJukeboxCommand(int argc, char** argv) {
    Options options;
    options.run.visualInvariantsVersion = graphics::kVisualInvariantsVersion;
    bool good = true;
    for (int i = 1; i < argc; ++i) {
        const auto is = [&](const char* name) { return std::strcmp(argv[i], name) == 0; };
        const char* value = i + 1 < argc ? argv[i + 1] : "";
        std::uint64_t number = 0;
        if (is("--jukebox")) {
            options.live = true;
            good = parseNumber(value, options.run.seed) && good;
        } else if (is("--cacp-run") && (std::strcmp(value, "jukebox_v1") == 0 || std::strcmp(value, "jukebox") == 0)) {
            options.scenario = true;
        } else if (is("--jukebox-seed")) {
            good = parseNumber(value, options.run.seed) && good;
        } else if (is("--mapping")) {
            good = parseMapping(value, options.run.mapping) && good;
        } else if (is("--jukebox-from-tick")) {
            good = parseNumber(value, number) && good;
            options.run.fromTick = number;
        } else if (is("--smoke-seconds")) {
            good = parseNumber(value, options.smokeSeconds) && options.smokeSeconds >= 0.0 && good;
        }
    }
    if (!options.live && !options.scenario) return std::nullopt;
    if (!good || options.run.seed < session::kFirstToolSeed || (options.live && options.scenario)) {
        std::fprintf(stderr, "usage: cymatica_game --jukebox <seed> [--mapping <mode>] [--smoke-seconds <seconds>]\n"
                             "       cymatica_game --cacp-run jukebox_v1 [--jukebox-seed <seed>] [--mapping <mode>] [--jukebox-from-tick <tick>]\n"
                             "The mode is beat, roles or structural; structural when absent.\n"
                             "The seed is a whole number from 100 up: 1, 2 and 3 are kept for the playtest (ADR-0011 P-04).\n");
        return 2;
    }
    const auto patterns = findPatternsDirectory();
    if (!patterns) {
        std::fprintf(stderr, "ERROR: no folder data/patterns beside the program or above it\n");
        return 1;
    }
    options.run.catalogDirectory = *patterns;
    return options.live ? runLive(options) : runScenario(options);
}
