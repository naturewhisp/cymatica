#pragma once

#include "play_record.h"
#include "playtest.h"

#include <filesystem>
#include <optional>
#include <string>

// The game: what the program does when no diagnostic scenario and no jukebox is asked for. Returns the exit code.
[[nodiscard]] int runGameCommand(int argc, char** argv);

// A recording from disk; nullopt after saying why on stderr.
[[nodiscard]] std::optional<cymatica::replay::PlayRecord> readRecording(const std::string& file);

// The key of data/playtest/d_m3_10.json, beside data/patterns; nullopt while the playtest is closed.
[[nodiscard]] std::optional<cymatica::session::PlaytestKey> playtestKey(const std::filesystem::path& patterns);
