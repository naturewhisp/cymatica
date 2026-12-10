#pragma once

#include "pattern_definition.h"
#include "pattern_registry.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// What each family accepts, the native side of the files of data/patterns (D-M3-03). M3.3 reads it to draw the steps.
namespace cymatica::generation {

struct ParameterSpec {
    std::string_view name;
    double lowest; // in the file, bounds included
    double highest;
    bool integer;
    bool followsTension; // M3.3 picks its step from targetTensionMilli instead of drawing it
};

struct FamilySpec {
    std::span<const ParameterSpec> parameters; // sorted by name, all of them required
    std::uint8_t transformMask;                // bit = TransformKind
    PatternGeneratorFn generate;

    [[nodiscard]] constexpr bool accepts(TransformKind kind) const noexcept {
        return ((transformMask >> static_cast<unsigned>(kind)) & 1u) != 0;
    }
};

[[nodiscard]] const FamilySpec& familySpec(PatternFamily family) noexcept;

// Upper bound over all the parameters; the definition must satisfy its spec.
[[nodiscard]] PatternCost patternCost(const PatternDefinition& definition) noexcept;

// Rules that tie several parameters together. `field` is a name under /parameters.
struct FamilyProblem {
    std::string field;
    std::string reason;
};
[[nodiscard]] std::vector<FamilyProblem> familyProblems(const PatternDefinition& definition);

[[nodiscard]] std::string_view toString(GenerateResult result) noexcept;

// --- Transforms ---
// Amounts: Rotate90 quarter turns, 1 to 3; Mirror 0 left-right, 1 up-down; ShiftSixteenths -16 to 16;
// Scale +-1 or +-2 eighths around the centre of the arena. An amount that changes nothing is refused.
inline constexpr std::int32_t kMaxShiftSixteenths = 16;
[[nodiscard]] bool isValidAmount(TransformKind kind, std::int32_t amount) noexcept;
// The amounts M3.3 draws from.
[[nodiscard]] std::span<const std::int32_t> drawableAmounts(TransformKind kind) noexcept;

} // namespace cymatica::generation
