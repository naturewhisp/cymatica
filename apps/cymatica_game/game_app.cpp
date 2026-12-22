#include "game_app.h"

#include "data_path.h"
#include "level_play.h"
#include "level_rehearsal.h"
#include "level_window.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>

namespace {

using namespace cymatica;

struct Options {
    session::LevelConfig level{};
    double smokeSeconds{0.0};
    std::string replay; // a recording to watch
    std::string check;  // a recording to compare, without window or audio
};

template <typename Number>
bool parseNumber(const char* text, Number& out) {
    const char* end = text + std::strlen(text);
    const auto [stop, error] = std::from_chars(text, end, out);
    return error == std::errc{} && stop == end && stop != text;
}

std::optional<replay::PlayRecord> readRecording(const std::string& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        std::fprintf(stderr, "[cymatica_game] ERROR: cannot read %s\n", file.c_str());
        return std::nullopt;
    }
    try {
        return replay::PlayRecord::fromJson(std::string(std::istreambuf_iterator<char>(in), {}));
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[cymatica_game] ERROR: %s is not a recording: %s\n", file.c_str(), e.what());
        return std::nullopt;
    }
}

// A new file for every game; none is ever overwritten.
std::optional<std::filesystem::path> writeRecording(const replay::PlayRecord& record, const std::filesystem::path& folder) {
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const std::string name = std::format("play_seed_{}_{}_{:%Y%m%dT%H%M%SZ}", record.run.runSeed, record.run.gameplay->mappingMode, now);
    std::filesystem::path file = folder / (name + ".json");
    for (int n = 2; std::filesystem::exists(file, error); ++n) file = folder / std::format("{}_{}.json", name, n);
    std::ofstream out(file, std::ios::binary);
    out << record.toJson() << '\n';
    out.close();
    if (!out) return std::nullopt;
    return file;
}

int play(const Options& options, const generation::PatternCatalog& catalog, const std::filesystem::path& recordings) {
    std::optional<replay::PlayRecord> recording;
    session::LevelConfig config = options.level;
    if (!options.replay.empty()) {
        recording = readRecording(options.replay);
        if (!recording) return 1;
        std::string why;
        const auto level = session::levelOf(*recording, catalog, why);
        if (!level) {
            std::fprintf(stderr, "[cymatica_game] ERROR: %s cannot be played again: %s\n", options.replay.c_str(), why.c_str());
            return 1;
        }
        config = *level;
        if (!recording->reproducible()) std::printf("[cymatica_game] this game was disturbed: what you see may differ from what was played\n");
    }

    // The whole check of the level ends before the window and the audio exist (D-M3-10).
    const session::LevelRehearsal rehearsal = session::rehearseLevel(config, catalog);
    if (!rehearsal.valid()) {
        std::fprintf(stderr, "[cymatica_game] ERROR: the level of seed %llu is not valid: %s\n", static_cast<unsigned long long>(config.seed),
                     rehearsal.problem.c_str());
        return 1;
    }
    std::printf("[cymatica_game] level valid (%s), rehearsal_ms=%.1f\n", rehearsal.validity.summary.c_str(), rehearsal.milliseconds);

    const auto run = recording ? std::make_unique<session::LevelPlay>(config, catalog, recording->input)
                               : std::make_unique<session::LevelPlay>(config, catalog);
    const std::string title = std::format("CYMATICA | seed {} | {} | {} | build {}", config.seed, mappingName(config.mapping),
                                          recording ? "partita registrata | P: pausa | Esc: esci"
                                                    : "WASD, frecce o levetta: muovi | Spazio: dash | P: pausa | Esc: esci",
                                          CYMATICA_BUILD_ID);
    const LevelWindowReport report = playInWindow(*run, {.title = title, .showPlayer = true, .smokeSeconds = options.smokeSeconds});

    // A level closed before its end was not played whole: there is nothing to compare.
    std::string problem = run->level().problem();
    if (problem.empty() && run->level().stopped()) problem = session::checkPlayedLevel(run->level(), rehearsal);
    printReport("cymatica_game", *run, report, problem);
    replay::PlayRecord record = run->record();
    std::printf("[cymatica_game] hits=%zu dashes=%zu pauses=%u reproducible=%s\n", record.hits.size(), record.dashTicks.size(), run->pauses(),
                record.reproducible() ? "yes" : "no");
    for (const auto& h : record.hits) {
        std::printf("[cymatica_game]   hit at %.2f s by %s (threat %llu)\n", static_cast<double>(h.tick) / static_cast<double>(core::kSimulationHz),
                    h.patternTag.c_str(), static_cast<unsigned long long>(h.eventId));
    }
    bool written = true;
    if (!recording && report.windowOk && report.audioOk) {
        record.run.finalMetrics["avg_fps"] = report.averageFps;
        record.run.finalMetrics["worst_frame_ms"] = report.worstImageSeconds * 1000.0;
        record.run.finalMetrics["suspensions"] = report.suspensions;
        record.run.finalMetrics["dropped_notes"] = static_cast<double>(report.droppedNotes);
        const auto file = writeRecording(record, recordings);
        written = file.has_value();
        if (written) std::printf("[cymatica_game] recording: %s\n", file->string().c_str());
        else std::fprintf(stderr, "[cymatica_game] ERROR: recording not written in %s\n", recordings.string().c_str());
    }
    return report.windowOk && report.audioOk && problem.empty() && written ? 0 : 1;
}

} // namespace

int runGameCommand(int argc, char** argv) {
    Options options;
    bool good = true;
    for (int i = 1; i < argc; ++i) {
        const auto is = [&](const char* name) { return std::strcmp(argv[i], name) == 0; };
        const char* value = i + 1 < argc ? argv[i + 1] : "";
        if (is("--play")) good = parseNumber(value, options.level.seed) && good;
        else if (is("--mapping")) good = parseMapping(value, options.level.mapping) && good;
        else if (is("--smoke-seconds")) good = parseNumber(value, options.smokeSeconds) && options.smokeSeconds >= 0.0 && good;
        else if (is("--replay")) options.replay = value;
        else if (is("--check-replay")) options.check = value;
        else good = false;
        if ((is("--replay") || is("--check-replay")) && *value == '\0') good = false;
        ++i; // every option has a value
    }
    if (!good || options.level.seed < session::kFirstToolSeed || (!options.replay.empty() && !options.check.empty())) {
        std::fprintf(stderr, "usage: cymatica_game [--play <seed>] [--mapping beat|roles|structural] [--smoke-seconds <seconds>]\n"
                             "       cymatica_game --replay <recording>        watch a game again\n"
                             "       cymatica_game --check-replay <recording>  compare it, without window or audio\n"
                             "       cymatica_game --jukebox <seed> | --cacp-run <scenario>\n"
                             "The seed is a whole number from 100 up, 100 when absent: 1, 2 and 3 are kept for the playtest (ADR-0011 P-04).\n");
        return 2;
    }
    const auto patterns = findPatternsDirectory();
    if (!patterns) {
        std::fprintf(stderr, "ERROR: no folder data/patterns beside the program or above it\n");
        return 1;
    }
    const auto loaded = generation::loadPatternCatalog(*patterns);
    if (!loaded.ok() || loaded.catalog.patterns.empty()) {
        std::fprintf(stderr, "[cymatica_game] ERROR: patterns not loaded from %s\n", patterns->string().c_str());
        return 1;
    }
    if (!options.check.empty()) {
        const auto recording = readRecording(options.check);
        if (!recording) return 1;
        const std::string why = session::checkRecording(*recording, loaded.catalog);
        std::printf("[cymatica_game] replay %s: %s\n", why.empty() ? "IDENTICAL" : "NOT IDENTICAL", why.empty() ? options.check.c_str() : why.c_str());
        return why.empty() ? 0 : 1;
    }
    return play(options, loaded.catalog, patterns->parent_path().parent_path() / "artifacts" / "plays");
}
