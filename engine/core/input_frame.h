#pragma once

#include <cstdint>
#include <span>

namespace cymatica::core {

// D-M3-05 / PlayerProfile_v1 §6: radial deadzone and full-tilt saturation for analogue sticks.
inline constexpr float kStickDeadzone = 0.20f;
inline constexpr float kStickSaturation = 0.95f;

// Key-press events drained once per frame from the platform press queue (NT-03).
enum class PhysicalKeyEvent : std::uint8_t {
    Dash = 0,
    Pause = 1
};

struct PhysicalFrameInput {
    bool moveLeft{false};
    bool moveRight{false};
    bool moveUp{false};
    bool moveDown{false};
    std::span<const PhysicalKeyEvent> keyPressQueue{};
    float stickX{0.0f};
    float stickY{0.0f};
    bool gamepadDashDown{false};
};

struct SampledFrameInput {
    std::int8_t moveX{0};
    std::int8_t moveY{0};
    bool dashPressed{false};
    bool pausePressed{false};

    [[nodiscard]] constexpr bool operator==(const SampledFrameInput&) const noexcept = default;
};

struct StickVector {
    float x{0.0f};
    float y{0.0f};
    float magnitude{0.0f};
};

// Radial deadzone [0, kStickDeadzone] -> 0, linear ramp up to kStickSaturation -> 1.
[[nodiscard]] StickVector sampleStickAxis(float rawX, float rawY) noexcept;

// Samples one render frame of physical keyboard + gamepad inputs into integer axes and edge presses.
class PhysicalInputSampler {
public:
    [[nodiscard]] SampledFrameInput sampleFrame(const PhysicalFrameInput& raw) noexcept;
    void reset() noexcept;

private:
    bool prevGamepadDashDown_{false};
};

} // namespace cymatica::core
