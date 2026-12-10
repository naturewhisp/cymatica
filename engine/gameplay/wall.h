#pragma once

#include "hazard.h"

namespace cymatica::gameplay {

// A wall blocks and does not hurt; it stands still for the whole level, and no dash crosses it (D-M3-03, D-M3-05).
// Levels generated in M3 have none (ADR-0011 A-01). Axis-aligned rectangle, in u.
struct Wall {
    float centreX{0.0f};
    float centreY{0.0f};
    float halfWidth{0.0f};
    float halfHeight{0.0f};

    [[nodiscard]] constexpr bool operator==(const Wall&) const noexcept = default;
};

} // namespace cymatica::gameplay
