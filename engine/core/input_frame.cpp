#include "input_frame.h"

#include "player_command.h"

#include <algorithm>
#include <cmath>

namespace cymatica::core {

StickVector sampleStickAxis(float rawX, float rawY) noexcept {
    if (!std::isfinite(rawX) || !std::isfinite(rawY)) {
        return {};
    }
    const double x = static_cast<double>(rawX);
    const double y = static_cast<double>(rawY);
    const double rawMag = std::hypot(x, y);
    if (rawMag <= static_cast<double>(kStickDeadzone) || rawMag <= 1e-9) {
        return {};
    }
    const double range = static_cast<double>(kStickSaturation - kStickDeadzone);
    const double scaled = range > 1e-9 ? std::clamp((rawMag - static_cast<double>(kStickDeadzone)) / range, 0.0, 1.0)
                                       : 1.0;
    const double ux = x / rawMag;
    const double uy = y / rawMag;
    return {
        static_cast<float>(ux * scaled),
        static_cast<float>(uy * scaled),
        static_cast<float>(scaled)
    };
}

SampledFrameInput PhysicalInputSampler::sampleFrame(const PhysicalFrameInput& raw) noexcept {
    SampledFrameInput out;

    // Single-point queue drain (NT-03): brief key presses (including Dash + Pause in one frame) are all observed.
    for (const PhysicalKeyEvent ev : raw.keyPressQueue) {
        if (ev == PhysicalKeyEvent::Dash) {
            out.dashPressed = true;
        } else if (ev == PhysicalKeyEvent::Pause) {
            out.pausePressed = true;
        }
    }

    // Gamepad has no press queue (SD §1.1): detect rising edge only, so holding through pause/resume never re-fires.
    const bool gamepadRising = raw.gamepadDashDown && !prevGamepadDashDown_;
    prevGamepadDashDown_ = raw.gamepadDashDown;
    if (gamepadRising) {
        out.dashPressed = true;
    }

    // Keyboard: opposite keys cancel; diagonal has the same speed (magnitude 1.0).
    const int kx = (raw.moveRight ? 1 : 0) - (raw.moveLeft ? 1 : 0);
    const int ky = (raw.moveDown ? 1 : 0) - (raw.moveUp ? 1 : 0);
    const float keyMag = (kx != 0 || ky != 0) ? 1.0f : 0.0f;

    const StickVector stick = sampleStickAxis(raw.stickX, raw.stickY);

    if (keyMag >= stick.magnitude) {
        if (keyMag > 0.0f) {
            // (±127, ±127) preserves exact 45-degree symmetry; stepPlayer normalizes by max(127, hypot).
            out.moveX = static_cast<std::int8_t>(kx * kAxisMax);
            out.moveY = static_cast<std::int8_t>(ky * kAxisMax);
        }
    } else {
        const long rx = std::lround(static_cast<double>(stick.x) * static_cast<double>(kAxisMax));
        const long ry = std::lround(static_cast<double>(stick.y) * static_cast<double>(kAxisMax));
        out.moveX = static_cast<std::int8_t>(std::clamp<long>(rx, -kAxisMax, kAxisMax));
        out.moveY = static_cast<std::int8_t>(std::clamp<long>(ry, -kAxisMax, kAxisMax));
    }

    return out;
}

void PhysicalInputSampler::reset() noexcept {
    prevGamepadDashDown_ = false;
}

} // namespace cymatica::core
