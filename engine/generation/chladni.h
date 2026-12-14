#pragma once

#include "hazard.h"

#include <array>
#include <cstddef>

// Where the plate vibrates (spec 17.3): F = cos(n pi x) cos(m pi y) - cos(m pi x) cos(n pi y), x and y in [0, 1].
namespace cymatica::generation {

[[nodiscard]] double chladniField(core::ChladniFigure figure, double worldX, double worldY) noexcept;

// A bar inside one antinode: along its edges the field keeps one sign and stays at least kAntinodeFloor away from the
// nodal lines, so the lines stay free (DESIGN 13.0: a node is quiet, an antinode is energy).
inline constexpr double kAntinodeFloor = 0.3;
struct AntinodeBar {
    double x{0.0};
    double y{0.0};
    double angle{0.0};
    double halfLength{0.0};
};

inline constexpr std::size_t kMaxAntinodeBars = 16;
struct AntinodeBars {
    std::array<AntinodeBar, kMaxAntinodeBars> bars{};
    std::size_t count{0};
    bool overflow{false}; // the figure has more of them
};

// Of one sign of the field. Stable order: strongest first, then by position.
[[nodiscard]] AntinodeBars antinodeBars(core::ChladniFigure figure, bool positive, double halfThickness);

} // namespace cymatica::generation
