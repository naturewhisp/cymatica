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

using namespace cymatica;

static std::filesystem::path playtestFile(const std::filesystem::path& patterns) { return patterns.parent_path() / "playtest" / "d_m3_10.json"; }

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

std::optional<session::PlaytestKey> playtestKey(const std::filesystem::path& patterns) {
    std::string why;
    const auto test = session::loadPlaytest(playtestFile(patterns), why);
    return test ? test->key : std::nullopt;
}

namespace {

struct Options {
    session::LevelConfig level{};
    double smokeSeconds{0.0};
    std::string replay; // a recording to watch
    std::string check;  // a recording to compare, without window or audio
    std::optional<std::uint32_t> playtest; // 0 = warm-up, then the levels of D-M3-10 in their order
    bool noDash{false};
    bool trial{false}; // the whole procedure on the warm-up seed, while the test is closed
    std::string title;
};

template <typename Number>
bool parseNumber(const char* text, Number& out) {
    const char* end = text + std::strlen(text);
    const auto [stop, error] = std::from_chars(text, end, out);
    return error == std::errc{} && stop == end && stop != text;
}

// A new file for every game; none is ever overwritten.
std::optional<std::filesystem::path> writeRecording(const replay::PlayRecord& record, const std::filesystem::path& folder, const std::string& prefix) {
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const std::string name = std::format("{}_seed_{}_{}_{:%Y%m%dT%H%M%SZ}", prefix, record.run.runSeed, record.run.gameplay->mappingMode, now);
    std::filesystem::path file = folder / (name + ".json");
    for (int n = 2; std::filesystem::exists(file, error); ++n) file = folder / std::format("{}_{}.json", name, n);
    std::ofstream out(file, std::ios::binary);
    out << record.toJson() << '\n';
    out.close();
    if (!out) return std::nullopt;
    return file;
}

int play(const Options& options, const generation::PatternCatalog& catalog, const std::filesystem::path& recordings, const std::optional<session::PlaytestKey>& key) {
    std::optional<replay::PlayRecord> recording;
    session::LevelConfig config = options.level;
    if (!options.replay.empty()) {
        recording = readRecording(options.replay);
        if (!recording) return 1;
        std::string why;
        const auto level = session::levelOf(*recording, catalog, why, key);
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
    const std::string& shownTitle = options.title.empty() ? title : options.title;
    const LevelWindowReport report = playInWindow(*run, {.title = shownTitle, .showPlayer = true, .allowDash = !options.noDash, .smokeSeconds = options.smokeSeconds});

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
        if (options.playtest) {
            record.run.finalMetrics["playtest_level"] = *options.playtest;
            record.run.finalMetrics["playtest_dash_allowed"] = options.noDash ? 0.0 : 1.0;
        }
        const std::string prefix = options.playtest ? std::format("level_{}_{}", *options.playtest, options.noDash ? "no_dash" : "free") : "play";
        const auto file = writeRecording(record, recordings, prefix);
        written = file.has_value();
        if (written) std::printf("[cymatica_game] recording: %s\n", file->string().c_str());
        else std::fprintf(stderr, "[cymatica_game] ERROR: recording not written in %s\n", recordings.string().c_str());
    }
    if (options.playtest) {
        const std::string why = !report.windowOk || !report.audioOk
                                    ? std::string("finestra o audio non aperti")
                                    : session::whyRepeat({.levelProblem = problem,
                                                          .finished = run->level().stopped() && record.finished,
                                                          .suspensions = report.suspensions,
                                                          .planDisturbed = !record.run.runtimeInterventions.empty(),
                                                          .droppedNotes = report.droppedNotes,
                                                          .saved = written});
        std::printf("[cymatica_game] prova %s: partita %s%s\n", options.trial ? "di collaudo" : "D-M3-10", why.empty() ? "valida" : "DA RIPETERE: ", why.c_str());
    }
    return report.windowOk && report.audioOk && problem.empty() && written ? 0 : 1;
}

} // namespace

int runGameCommand(int argc, char** argv) {
    Options options;
    bool good = true;
    bool levelChosen = false; // by --play or --mapping
    for (int i = 1; i < argc; ++i) {
        const auto is = [&](const char* name) { return std::strcmp(argv[i], name) == 0; };
        if (is("--no-dash") || is("--trial")) { // the two without a value
            (is("--trial") ? options.trial : options.noDash) = true;
            continue;
        }
        const char* value = i + 1 < argc ? argv[i + 1] : "";
        levelChosen = levelChosen || is("--play") || is("--mapping");
        if (is("--play")) good = parseNumber(value, options.level.seed) && good;
        else if (is("--mapping")) good = parseMapping(value, options.level.mapping) && good;
        else if (is("--smoke-seconds")) good = parseNumber(value, options.smokeSeconds) && options.smokeSeconds >= 0.0 && good;
        else if (is("--playtest")) good = parseNumber(value, options.playtest.emplace()) && good;
        else if (is("--replay")) options.replay = value;
        else if (is("--check-replay")) options.check = value;
        else good = false;
        if ((is("--replay") || is("--check-replay")) && *value == '\0') good = false;
        ++i;
    }
    // The playtest has its own seeds and mapping; nothing else goes with it.
    if (options.playtest) good = good && !levelChosen && options.replay.empty() && options.check.empty();
    else good = good && !options.trial && !options.noDash;
    if (!good || options.level.seed < session::kFirstToolSeed || (!options.replay.empty() && !options.check.empty())) {
        std::fprintf(stderr, "usage: cymatica_game [--play <seed>] [--mapping beat|roles|structural] [--smoke-seconds <seconds>]\n"
                             "       cymatica_game --replay <recording>        watch a game again\n"
                             "       cymatica_game --check-replay <recording>  compare it, without window or audio\n"
                             "       cymatica_game --playtest <0..3> [--no-dash] [--trial]   0 is the warm-up; --trial plays it all on seed 100\n"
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
        const std::string why = session::checkRecording(*recording, loaded.catalog, playtestKey(*patterns));
        std::printf("[cymatica_game] replay %s: %s\n", why.empty() ? "IDENTICAL" : "NOT IDENTICAL", why.empty() ? options.check.c_str() : why.c_str());
        return why.empty() ? 0 : 1;
    }
    const auto artifacts = patterns->parent_path().parent_path() / "artifacts";
    if (!options.playtest) return play(options, loaded.catalog, artifacts / "plays", playtestKey(*patterns));

    std::string why;
    const auto test = session::loadPlaytest(playtestFile(*patterns), why);
    if (!test) {
        std::fprintf(stderr, "[cymatica_game] ERROR: %s\n", why.c_str());
        return 1;
    }
    if (*options.playtest > test->levelSeeds.size()) {
        std::fprintf(stderr, "[cymatica_game] ERROR: the playtest has %zu levels\n", test->levelSeeds.size());
        return 2;
    }
    const bool warmUp = *options.playtest == 0;
    if (!warmUp && !options.trial && !test->key) {
        std::fprintf(stderr, "[cymatica_game] La prova %s e' chiusa: la apre il titolare in M3.5. Per il collaudo sul seed %llu si aggiunge --trial.\n",
                     test->id.c_str(), static_cast<unsigned long long>(test->warmUpSeed));
        return 1;
    }
    options.level = {.seed = warmUp || options.trial ? test->warmUpSeed : test->levelSeeds[*options.playtest - 1], .mapping = test->mapping, .walls = {}, .playtest = test->key};
    options.title = std::format("CYMATICA | {}{} | {} | {}P: pausa | build {}", options.trial ? "collaudo della prova " : "prova ", test->id,
                                warmUp ? std::string("riscaldamento") : std::format("livello {} di {}", *options.playtest, test->levelSeeds.size()),
                                options.noDash ? "SENZA DASH | " : "Spazio: dash | ", CYMATICA_BUILD_ID);
    return play(options, loaded.catalog, artifacts / "playtest" / (options.trial ? test->id + "_collaudo" : test->id), test->key);
}
