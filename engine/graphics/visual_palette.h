#pragma once

#include "visual_invariants.h"

#include <array>
#include <cstddef>
#include <cstdint>

// Provisional Synthetic palette of M3 (D-M3-01): the colours of docs/M3_visual_invariants/tavola.html. The palettes of
// the archetypes belong to M7. No raylib here.
namespace cymatica::graphics {

struct Rgb {
    std::uint8_t r{0};
    std::uint8_t g{0};
    std::uint8_t b{0};

    [[nodiscard]] constexpr bool operator==(const Rgb&) const noexcept = default;
};

// CIE L* (D65) of an sRGB colour.
[[nodiscard]] float lightness(Rgb colour) noexcept;

// One colour per Layer, inside its band of kLightness.
inline constexpr std::array<Rgb, kLightness.size()> kLayerColour{{
    {0x09, 0x0e, 0x18}, {0x23, 0x31, 0x47}, {0x3d, 0x53, 0x76}, {0x59, 0x66, 0x7d},
    {0x6b, 0x7f, 0x18}, {0x1b, 0x99, 0xaa}, {0x94, 0xed, 0xff}, {0xff, 0xff, 0xff}}};
[[nodiscard]] constexpr Rgb colourOf(Layer layer) noexcept { return kLayerColour[static_cast<std::size_t>(layer)]; }

// Lights that belong to a sign without being its core or outline: each has a band of its own (NT-08). Initial values.
enum class AuxLight : std::uint8_t { TelegraphFill = 0, DangerBorder, SemeRing, WallGrainDark, WallGrainLight };
inline constexpr std::array<Rgb, 5> kAuxColour{{
    {0x11, 0x4d, 0x5a}, {0x22, 0xb6, 0xca}, {0x9c, 0xb2, 0xd7}, {0x3a, 0x50, 0x71}, {0x41, 0x57, 0x7b}}};
inline constexpr std::array<LightnessBand, 5> kAuxLightness{{
    {28.0f, 31.0f},   // telegraph fill: between the grains (26) and the walls (32), so a filling bar is not a wall
    {66.0f, 69.5f},   // danger border: above the telegraph (60), below the Seme ring
    {70.5f, 74.0f},   // Seme ring: below the danger core (84)
    {32.0f, 38.0f}, {32.0f, 38.0f}}}; // wall grains stay inside the band of the structure
[[nodiscard]] constexpr Rgb colourOf(AuxLight light) noexcept { return kAuxColour[static_cast<std::size_t>(light)]; }
[[nodiscard]] constexpr LightnessBand lightnessOf(AuxLight light) noexcept {
    return kAuxLightness[static_cast<std::size_t>(light)];
}

// Around the plate, darker than the background.
inline constexpr Rgb kOutsideColour{0x07, 0x0b, 0x14};

// Debug view only: warm colours, which the player palette never uses (r > g).
inline constexpr Rgb kDebugActive{0xff, 0x3d, 0xf2};
inline constexpr Rgb kDebugTelegraph{0xff, 0x9e, 0x1a};
inline constexpr Rgb kDebugText{0xff, 0xd9, 0xb0};

} // namespace cymatica::graphics
