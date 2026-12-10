#pragma once

#include "hazard_pool.h"
#include "player.h"
#include "wall.h"

#include <cstdint>
#include <span>

namespace cymatica::gameplay {

// Live play draws after step `tick`: threats as of tick, player between S(tick) and S(tick + 1). VisualProbe draws at
// the boundary, before the move, with interpolation 0.
// The state S(tick) that graphics and VisualProbe read. Valid for the current frame only; nothing here is copied.
// A telegraph is a threat with !timing.activeAt(tick).
struct SimulationView {
    std::uint64_t tick{0};
    PlayerState player{};
    float nextPlayerX{0.0f}; // position in S(tick + 1); read only when interpolation > 0
    float nextPlayerY{0.0f};
    const PlayerProfile* profile{&kPlayerProfileV1};
    const HazardPool* hazards{nullptr};
    std::span<const Wall> walls;
    float interpolation{0.0f}; // [0, 1) towards S(tick + 1); VisualProbe uses 0
    float beatPhase{0.0f};     // [0, 1) at the drawn instant, from the MusicClock: the pulse follows tempo changes
    core::ChladniFigure figure{}; // of the pattern shown; none = the plate at rest
    bool showPlayer{true};     // false in the jukebox
    std::uint32_t ticksSinceHit{UINT32_MAX}; // the ring of the Seme breaks for a quarter of a second
    // During step `tick`, as PlayerStep::invulnerable: true for all the ticks of a dash, and only those (NT-22).
    // VisualProbe's picture of boundary k also carries the value of step k, whose command is already known.
    bool invulnerable{false};
};

} // namespace cymatica::gameplay
