#include "data_path.h"

#include "raylib.h"

#include <system_error>

std::optional<std::filesystem::path> findPatternsDirectory(const std::filesystem::path& executableDirectory) {
    std::error_code ignored;
    for (auto folder = std::filesystem::absolute(executableDirectory, ignored).lexically_normal(); !folder.empty(); folder = folder.parent_path()) {
        const auto candidate = folder / "data" / "patterns";
        if (std::filesystem::is_directory(candidate, ignored)) return candidate;
        if (folder == folder.parent_path()) break;
    }
    return std::nullopt;
}

std::optional<std::filesystem::path> findPatternsDirectory() {
    // raylib gives the path of the executable in the code page of the process: UTF-8, by cymatica_game.manifest.
    const char* folder = GetApplicationDirectory();
    return findPatternsDirectory(std::filesystem::path(reinterpret_cast<const char8_t*>(folder)));
}
