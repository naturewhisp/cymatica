#pragma once

#include "pattern_buffer.h"
#include "pattern_definition.h"
#include "phrase_music_context.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

// Native registry of the generators (spec 11.2). Interface frozen in M3.1; bodies in M3.2c.
namespace cymatica::generation {

enum class GenerateResult : std::uint8_t {
    Ok = 0,
    TelegraphTooShort, // 16 sixteenths do not reach 0.6 s, or they would start before the piece
    InvalidTiming,     // the three moments of a threat do not fall in three increasing ticks
    OutsideArena,      // born under the border, or radius under 6 u, after the transforms
    TooManyHazards,
    OutsideSlot,       // an activation outside the slot
    InvalidParameters
};

struct AppliedTransform {
    TransformKind kind{TransformKind::Rotate90};
    std::int32_t amount{0}; // quarter turns, mirror axis, sixteenths, or step of the scale
    [[nodiscard]] constexpr bool operator==(const AppliedTransform&) const noexcept = default;
};

struct PatternParameters {
    std::span<const std::uint32_t> steps; // one k per PatternDefinition::parameters entry
    std::array<AppliedTransform, kMaxTransforms> transforms{};
    std::size_t transformCount{0};
};

struct GenerationContext {
    const core::PhraseMusicContext& music;
    std::uint32_t slot{0};
    std::uint32_t anchorSixteenth{0}; // of the phrase, 0 = its start; activations start here
    std::uint32_t endSixteenth{0};    // no activation at or after it
    std::uint64_t lastEndFrame{0};    // no threat ends after it (end of the level)
    std::uint64_t firstEventId{0};    // the threats take consecutive ids
};

// On any result but Ok the buffer is to be discarded whole.
using PatternGeneratorFn = GenerateResult (*)(const PatternDefinition&, const PatternParameters&,
                                              const GenerationContext&, PatternBuffer&);

// Null for an unknown name: the catalog then refuses the file.
[[nodiscard]] PatternGeneratorFn findGenerator(std::string_view name) noexcept;

} // namespace cymatica::generation
