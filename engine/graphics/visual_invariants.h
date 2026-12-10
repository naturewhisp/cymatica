#pragma once

#include <array>
#include <cstdint>

namespace cymatica::graphics {

// VisualInvariants_v1 (D-M3-01, DESIGN 13.3). Lightness is L* (CIE, D65). Initial values, not validated.
inline constexpr std::uint32_t kVisualInvariantsVersion = 1;

struct LightnessBand {
    float min;
    float max;
};
enum class Layer : std::uint8_t {
    Background = 0, Context, Structure, SafeNode, Opportunity, Telegraph, DangerCore, SemeCore
};
inline constexpr std::array<LightnessBand, 8> kLightness{{
    {0.0f, 10.0f}, {14.0f, 26.0f}, {32.0f, 38.0f}, {41.0f, 45.0f},
    {48.0f, 52.0f}, {56.0f, 60.0f}, {84.0f, 92.0f}, {100.0f, 100.0f}}};
[[nodiscard]] constexpr LightnessBand lightnessOf(Layer layer) noexcept {
    return kLightness[static_cast<std::size_t>(layer)];
}

// World units
inline constexpr float kSemeHaloRadiusU = 22.0f; // the other radii are in PlayerProfile_v1
inline constexpr float kDangerBorderU = 2.0f;    // inside the collision limit
inline constexpr float kMaxGrainRadiusU = 1.0f;
inline constexpr float kBorderInnerU = 383.0f;
inline constexpr float kBorderOuterU = 400.0f;

} // namespace cymatica::graphics
