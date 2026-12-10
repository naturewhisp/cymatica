#pragma once

#include "pattern_definition.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

// Interface frozen in M3.1; body in M3.2c.
namespace cymatica::generation {

struct CatalogError {
    std::string file;
    std::string field; // JSON pointer, empty for the whole file
    std::string reason;
};

struct PatternCatalog {
    std::vector<PatternDefinition> patterns; // sorted by id, unique
    std::uint64_t fingerprint{0};            // of the contents in that order, with the mixers of engine/core

    [[nodiscard]] const PatternDefinition* find(std::string_view id) const noexcept;
};

// All or nothing: with any error the catalog is empty, and `errors` lists every problem of every file.
struct CatalogLoadResult {
    PatternCatalog catalog;
    std::vector<CatalogError> errors;

    [[nodiscard]] bool ok() const noexcept { return errors.empty(); }
};

[[nodiscard]] CatalogLoadResult loadPatternCatalog(const std::filesystem::path& directory);

struct PatternSource {
    std::string file;
    std::string json;
};
[[nodiscard]] CatalogLoadResult parsePatternCatalog(const std::vector<PatternSource>& sources);

} // namespace cymatica::generation
