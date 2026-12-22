#pragma once

#include "level_play.h"

#include <cstdint>
#include <string>

// The window where a level plays: the only live loop, for the game, the jukebox and a recording played again.
struct LevelWindowOptions {
    std::string title;
    bool showPlayer{true};    // false in the jukebox, which reads nothing but the pause
    bool allowDash{true};     // false in the games of D-M3-10 without the dash: the press never reaches the game
    double smokeSeconds{0.0}; // 0 = until the window is closed
};

struct LevelWindowReport {
    bool windowOk{false};
    bool audioOk{false};
    std::uint64_t images{0};
    double seconds{0.0};
    double averageFps{0.0};
    double worstImageSeconds{0.0};
    double worstImageAt{0.0}; // seconds from the opening of the window
    std::uint32_t suspensions{0};
    std::uint64_t mostTicksPerImage{0};
    std::uint64_t audioFrames{0};
    std::uint64_t droppedNotes{0};
    std::uint32_t devicePeriodFrames{0}; // 0 = unknown
};

// Opens the window and the audio device, plays, closes both. The recording is closed when it returns.
[[nodiscard]] LevelWindowReport playInWindow(cymatica::session::LevelPlay& play, const LevelWindowOptions& options);

// The last line of a run, the same for every program. `level` is what checkPlayedLevel said.
void printReport(const char* program, const cymatica::session::LevelPlay& play, const LevelWindowReport& report, const std::string& level);

[[nodiscard]] const char* mappingName(cymatica::generation::MappingMode mapping) noexcept;
[[nodiscard]] bool parseMapping(const char* text, cymatica::generation::MappingMode& out) noexcept;
