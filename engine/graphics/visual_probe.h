#pragma once

#include "arena_renderer.h"

#include <cstddef>
#include <filesystem>
#include <optional>

// Offline capture (D-M3-02). Pixels are read here; the manifest is engine/cacp/visual_probe_manifest.h.
// Interface frozen in M3.1; body in M3.2d.
namespace cymatica::graphics {

// Draws one view at 1280 x 720 off screen and writes a PNG. Returns its size in bytes, nullopt on failure.
// The view must stand on a tick boundary (interpolation 0). Needs a GPU: tests carry [gpu].
[[nodiscard]] std::optional<std::size_t> captureView(ArenaRenderer& renderer, const gameplay::SimulationView& view,
                                                     ViewMode mode, const std::filesystem::path& png);

} // namespace cymatica::graphics
