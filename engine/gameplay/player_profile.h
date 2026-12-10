#pragma once

#include <cstdint>

namespace cymatica::gameplay {

// PlayerProfile_v1 (docs/player_contract_m1.md): frozen for M3 and M4, not empirically validated. World units (u).
struct PlayerProfile {
    std::uint32_t version{1};
    float hitRadius{3.0f};
    float grazeRadius{12.0f};       // no events in M3 (ADR-0011 P-09)
    float maxSpeedPerTick{2.0f};
    float centreLimit{380.0f};      // both axes
    float dashDistance{96.0f};
    std::uint32_t dashTicks{6};     // also the invulnerability
    std::uint32_t dashCooldownTicks{60}; // counted from the start of the dash

    [[nodiscard]] constexpr float dashSpeedPerTick() const noexcept {
        return dashDistance / static_cast<float>(dashTicks);
    }
    [[nodiscard]] constexpr bool operator==(const PlayerProfile&) const noexcept = default;
};

inline constexpr PlayerProfile kPlayerProfileV1{};
static_assert(kPlayerProfileV1.dashSpeedPerTick() == 16.0f);

} // namespace cymatica::gameplay
