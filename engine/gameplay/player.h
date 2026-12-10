#pragma once

#include "hazard.h"
#include "player_command.h"
#include "player_profile.h"
#include "wall.h"

#include <cstdint>
#include <span>

// The Seme, headless. Interface frozen in M3.1; bodies in M3.2a.
namespace cymatica::gameplay {

struct PlayerState {
    float x{0.0f};
    float y{0.0f};
    // Unit vector of the last non-null move command; at the start, the top of the screen (world y grows downwards).
    float facingX{0.0f};
    float facingY{-1.0f};
    // Direction fixed when the dash started (ADR-0011 P-06).
    float dashX{0.0f};
    float dashY{0.0f};
    std::uint32_t dashTicksLeft{0};
    std::uint64_t nextDashTick{0}; // first tick in which a dash may start

    [[nodiscard]] constexpr bool invulnerable() const noexcept { return dashTicksLeft > 0; }
    [[nodiscard]] constexpr bool operator==(const PlayerState&) const noexcept = default;
};

// What step k did. The move is the segment from (fromX, fromY) to the new position of the state.
struct PlayerStep {
    float fromX{0.0f};
    float fromY{0.0f};
    bool invulnerable{false}; // during step k, so also in the last tick of a dash
    bool dashStarted{false};
    bool dashRefused{false};  // pressed while recharging: refused, not stored

    [[nodiscard]] constexpr bool operator==(const PlayerStep&) const noexcept = default;
};

// Moves the player through step command.tick: sliding on walls and border when walking, stopping when dashing.
PlayerStep stepPlayer(const PlayerProfile& profile, PlayerState& state, const core::PlayerCommand& command,
                      std::span<const Wall> walls) noexcept;

// Does the threat touch the hit circle at any moment of step `tick`? Relative sweep over the whole interval.
// False outside [activationTick, endTick). Ignores invulnerability: the caller decides (ADR-0011 P-07).
[[nodiscard]] bool touchesPlayer(const PlayerProfile& profile, const PlayerStep& step, const PlayerState& after,
                                 const core::PlannedHazard& hazard, std::uint64_t tick) noexcept;

} // namespace cymatica::gameplay
