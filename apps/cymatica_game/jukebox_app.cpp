#include "jukebox_app.h"

#include "arena_renderer.h"
#include "data_path.h"
#include "game_app.h"
#include "frame_capture.h"
#include "jukebox.h"
#include "level_play.h"
#include "level_rehearsal.h"
#include "level_window.h"
#include "version_ids.h"
#include "visual_invariants.h"
#include "visual_probe.h"
#include "visual_probe_session.h"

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

struct Options {
    bool live{false};
    bool scenario{false};
    bool withGame{false};  // play_v1
    std::string recording; // empty: the demonstration
    double smokeSeconds{0.0};
    cacp::JukeboxOptions run{};
};

template <typename Number>
bool parseNumber(const char* text, Number& out) {
    const char* end = text + std::strlen(text);
    const auto [stop, error] = std::from_chars(text, end, out);
    return error == std::errc{} && stop == end && stop != text;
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
    const char* scenario = options.run.game ? "play_v1" : "jukebox_v1";
    std::printf("[cacp] Running scenario '%s' (LevelFormM3_v1 and its threats%s, seed %llu)...\n", scenario, options.run.game ? ", with a recorded game" : "",
                static_cast<unsigned long long>(options.run.game ? options.run.game->run.runSeed : options.run.seed));
    graphics::HiddenWindow window;
    if (!window.ready()) {
        std::fprintf(stderr, "[cacp] ERROR: %s needs a graphics card\n", scenario);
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
    // Nobody is at the controls and nobody is drawn: the Seme stays still out of sight.
    const auto run = std::make_unique<session::LevelPlay>(level, loaded.catalog);
    const LevelWindowReport report =
        playInWindow(*run, {.title = windowTitle(options, loaded.catalog), .showPlayer = false, .smokeSeconds = options.smokeSeconds});

    // A level closed before its end was not played whole: there is nothing to compare.
    std::string problem = run->level().problem();
    if (problem.empty() && run->level().stopped()) problem = session::checkPlayedLevel(run->level(), rehearsal);
    printReport("jukebox", *run, report, problem);
    return report.windowOk && report.audioOk && problem.empty() ? 0 : 1;
}

} // namespace

std::optional<int> runJukeboxCommand(int argc, char** argv) {
    Options options;
    options.run.visualInvariantsVersion = graphics::kVisualInvariantsVersion;
    bool good = true;
    bool unknown = false; // an option of nobody, or of another program
    for (int i = 1; i < argc; ++i) {
        const auto is = [&](const char* name) { return std::strcmp(argv[i], name) == 0; };
        const char* value = i + 1 < argc ? argv[i + 1] : "";
        std::uint64_t number = 0;
        if (is("--jukebox")) {
            options.live = true;
            good = parseNumber(value, options.run.seed) && good;
        } else if (is("--cacp-run") && (std::strcmp(value, "jukebox_v1") == 0 || std::strcmp(value, "jukebox") == 0)) {
            options.scenario = true;
        } else if (is("--cacp-run") && std::strcmp(value, "play_v1") == 0) {
            options.scenario = options.withGame = true;
        } else if (is("--recording")) {
            options.recording = value;
            good = good && *value != '\0';
        } else if (is("--jukebox-seed")) {
            good = parseNumber(value, options.run.seed) && good;
        } else if (is("--mapping")) {
            good = parseMapping(value, options.run.mapping) && good;
        } else if (is("--jukebox-from-tick") || is("--from-tick")) {
            good = parseNumber(value, number) && good;
            options.run.fromTick = number;
        } else if (is("--smoke-seconds")) {
            good = parseNumber(value, options.smokeSeconds) && options.smokeSeconds >= 0.0 && good;
        } else {
            unknown = true;
            continue;
        }
        ++i; // each of these has a value
    }
    if (!options.live && !options.scenario) return std::nullopt;
    if (!good || unknown || options.run.seed < session::kFirstToolSeed || (options.live && options.scenario) ||
        (!options.recording.empty() && !options.withGame)) {
        std::fprintf(stderr, "usage: cymatica_game --jukebox <seed> [--mapping <mode>] [--smoke-seconds <seconds>]\n"
                             "       cymatica_game --cacp-run jukebox_v1 [--jukebox-seed <seed>] [--mapping <mode>] [--jukebox-from-tick <tick>]\n"
                             "       cymatica_game --cacp-run play_v1 [--recording <file>] [--from-tick <tick>]\n"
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
    if (options.withGame) {
        if (options.recording.empty()) {
            const auto loaded = generation::loadPatternCatalog(*patterns);
            if (!loaded.ok() || loaded.catalog.patterns.empty()) {
                std::fprintf(stderr, "[cacp] ERROR: patterns not loaded from %s\n", patterns->string().c_str());
                return 1;
            }
            options.run.game = cacp::demonstrationGame(loaded.catalog);
        } else {
            options.run.game = readRecording(options.recording);
            if (!options.run.game) return 1;
            options.run.playtest = playtestKey(*patterns);
            options.run.outputDirectory = std::filesystem::path("artifacts/cacp") / ("play_v1_" + std::filesystem::path(options.recording).stem().string());
        }
    }
    return options.live ? runLive(options) : runScenario(options);
}
