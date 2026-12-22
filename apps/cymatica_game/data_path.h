#pragma once

#include <filesystem>
#include <optional>

// Where the program reads data/patterns, whatever folder it is started from (NT-25): the nearest "data/patterns" going
// up from the folder of the executable. An installed game has it at its side; a build finds the one of its repository.
[[nodiscard]] std::optional<std::filesystem::path> findPatternsDirectory(const std::filesystem::path& executableDirectory);
[[nodiscard]] std::optional<std::filesystem::path> findPatternsDirectory(); // of the running program
