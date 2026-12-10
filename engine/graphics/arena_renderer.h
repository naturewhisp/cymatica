#pragma once

#include "simulation_view.h"

#include <cstdint>
#include <memory>

// Interface frozen in M3.1; body in M3.2d.
namespace cymatica::graphics {

// Both views come from the same state; debug adds collision shapes, ids and ticks, and its colours never appear in
// the player view.
enum class ViewMode : std::uint8_t { Player = 0, Debug = 1 };

// The only drawing path: game, jukebox and VisualProbe use it (D-M3-11). Construct after the window exists.
class ArenaRenderer {
public:
    ArenaRenderer();
    ~ArenaRenderer();
    ArenaRenderer(const ArenaRenderer&) = delete;
    ArenaRenderer& operator=(const ArenaRenderer&) = delete;

    // Draws into the current render target, inside Begin/EndDrawing or a texture mode.
    void draw(const gameplay::SimulationView& view, ViewMode mode, int width, int height);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cymatica::graphics
