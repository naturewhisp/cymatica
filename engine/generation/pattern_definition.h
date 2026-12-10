#pragma once

#include "phrase_music_context.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// A pattern file of data/patterns, loaded (D-M3-03). Only threats: walls are not patterns (ADR-0011 P-11).
namespace cymatica::generation {

inline constexpr std::uint32_t kPatternSchemaVersion = 1;
inline constexpr std::size_t kMaxTransforms = 3;

// Canonical order: candidates are drawn family by family in it (M3_0_Music_Decisions_Proposal 1.5).
enum class PatternFamily : std::uint8_t {
    RadialPulse = 0,
    CartesianCrossfire = 1,
    ExpandingRing = 2,
    RotatingArc = 3,
    NodalCorridor = 4
};
inline constexpr std::size_t kPatternFamilyCount = 5;

// The string of the JSON field `generator`.
inline constexpr std::array<std::string_view, kPatternFamilyCount> kGeneratorNames{
    "radial_pulse", "cartesian_crossfire", "expanding_ring", "rotating_arc", "nodal_corridor"};

// Index into the role arrays of PhraseMusicContext of the role that leads each family.
inline constexpr std::array<std::size_t, kPatternFamilyCount> kLeadRole{0, 2, 0, 3, 1};

// Applied in this order, at most kMaxTransforms; the geometry is checked after them.
enum class TransformKind : std::uint8_t { Rotate90 = 0, Mirror = 1, ShiftSixteenths = 2, Scale = 3 };
inline constexpr std::size_t kTransformKindCount = 4;
inline constexpr std::array<std::string_view, kTransformKindCount> kTransformNames{"rotate_90", "mirror",
                                                                                   "shift_sixteenths", "scale"};

// Value k of the interval: min + k (max - min) / steps, k in [0, steps]. No decimal step in the file.
struct ParameterRange {
    std::string name;
    double min{0.0};
    double max{0.0};
    std::uint32_t steps{0}; // 0: the single value min

    [[nodiscard]] double valueAt(std::uint32_t k) const noexcept {
        if (k == 0 || steps == 0) return min;
        if (k >= steps) return max; // exact: the formula may miss it by one ULP
        return min + static_cast<double>(k) * (max - min) / static_cast<double>(steps);
    }
    [[nodiscard]] bool operator==(const ParameterRange&) const = default;
};

struct Descriptor {
    std::string name;
    double value{0.0};
    [[nodiscard]] bool operator==(const Descriptor&) const = default;
};

struct TransformRule {
    TransformKind kind{TransformKind::Rotate90};
    std::vector<Descriptor> descriptorDeltas;
    [[nodiscard]] bool operator==(const TransformRule&) const = default;
};

// Most threats the generator may build with any parameters.
struct PatternCost {
    std::uint32_t discs{0};
    std::uint32_t extended{0};
    [[nodiscard]] constexpr bool operator==(const PatternCost&) const noexcept = default;
};

struct PatternDefinition {
    std::string id;
    PatternFamily family{PatternFamily::RadialPulse};
    std::vector<std::string> roles;
    std::vector<std::string> archetypes;
    std::uint32_t durationSixteenths{0};
    std::uint32_t telegraphSixteenths{0}; // lengthened until it lasts 0.6 s, up to 16
    std::vector<ParameterRange> parameters; // sorted by name: the order of the draws
    std::vector<std::uint32_t> safeBaseline; // step k of each parameter
    std::vector<TransformRule> transforms;  // accepted ones, in the order of TransformKind
    std::vector<Descriptor> descriptors;    // sorted by name
    PatternCost cost;
    bool requiresDash{false}; // must be false in M3

    [[nodiscard]] bool operator==(const PatternDefinition&) const = default;
};

} // namespace cymatica::generation
