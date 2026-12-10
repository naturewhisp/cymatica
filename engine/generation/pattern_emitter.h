#pragma once

#include "pattern_family.h"

#include <cstddef>
#include <cstdint>

// The one way a family adds a threat: timing on the grid, transforms, then the check of the geometry. Internal.
namespace cymatica::generation {

// Born inside the inner line of the border: a disc whole, the others by their origin; nothing thinner than
// kMinHazardRadiusU (D-M3-03).
[[nodiscard]] bool bornInsideArena(const core::HazardBody& body, const core::HazardMotion& motion) noexcept;

// Before the transforms, in u, seconds and radians.
struct Threat {
    core::HazardShape shape{core::HazardShape::Disc};
    double x{0.0};
    double y{0.0};
    double angle{0.0};
    double velocityX{0.0};
    double velocityY{0.0};
    double spin{0.0};
    double radialSpeed{0.0};
    double radius{0.0};
    double halfLength{0.0};
    double halfThickness{0.0};
    double halfSpan{0.0};
    std::uint32_t lifeSixteenths{0}; // 0: until it leaves the arena
};

class PatternEmitter {
public:
    // Empties `out`.
    PatternEmitter(const PatternDefinition& definition, const PatternParameters& parameters,
                   const GenerationContext& context, PatternBuffer& out);

    [[nodiscard]] bool ok() const noexcept { return status_ == GenerateResult::Ok; }
    // Also refuses a pattern without threats.
    [[nodiscard]] GenerateResult finish() noexcept;

    // Index into FamilySpec::parameters.
    [[nodiscard]] double value(std::size_t parameter) const noexcept;
    [[nodiscard]] std::uint32_t count(std::size_t parameter) const noexcept;

    // The definition's duration is split into `waves` windows. A wave activates on the first onset of the lead role in
    // the first half of its window, or on the first sixteenth of the window when that role is silent there.
    bool beginWave(std::uint32_t wave, std::uint32_t waves) noexcept;
    bool emit(const Threat& threat) noexcept; // in the wave begun last

    bool fail(GenerateResult result) noexcept {
        if (ok()) status_ = result;
        return false;
    }

private:
    [[nodiscard]] bool leadRoleOnset(std::uint32_t phraseSixteenth) const noexcept;
    bool readTransforms() noexcept;

    const PatternDefinition& definition_;
    const PatternParameters& parameters_;
    const GenerationContext& context_;
    PatternBuffer& out_;
    GenerateResult status_{GenerateResult::Ok};

    std::int32_t quarterTurns_{0};
    bool mirrorX_{false};
    bool mirrorY_{false};
    std::int32_t shift_{0};
    double scale_{1.0};

    std::uint32_t activationSixteenth_{0};
    std::uint64_t telegraphFrame_{0};
    std::uint64_t activationFrame_{0};
};

} // namespace cymatica::generation
