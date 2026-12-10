#pragma once

#include <cstdint>

namespace cymatica::core {

// Authoritative input action definitions (ADR-0003, Spec §31.5)
enum class InputAction : std::uint8_t {
    ToneShift = 0,
    MoveX = 1, // M3 (D-M3-02): an axis, NormalizedAction::value in [-127, 127]
    MoveY = 2,
    Dash = 3   // a press
};

enum class ActionState : std::uint8_t {
    Pressed,
    Held,
    Released
};

enum class ActionSource : std::uint8_t {
    PhysicalInput,
    AgentRunner
};

struct NormalizedAction {
    InputAction action{InputAction::ToneShift};
    ActionState state{ActionState::Released};
    ActionSource source{ActionSource::PhysicalInput};
    std::uint64_t targetTick{0};
    std::int16_t value{0}; // axes only; 0 for the other actions

    [[nodiscard]] constexpr bool operator==(const NormalizedAction& other) const noexcept {
        return action == other.action &&
               state == other.state &&
               source == other.source &&
               targetTick == other.targetTick &&
               value == other.value;
    }
};

} // namespace cymatica::core
