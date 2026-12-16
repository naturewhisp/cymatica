#pragma once

#include "arena_renderer.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The pixels behind VisualProbe, and what tests need to look at them. No raylib in this header.
namespace cymatica::graphics {

inline constexpr int kCaptureWidth = 1280;
inline constexpr int kCaptureHeight = 720;

// 8-bit RGB, rows top to bottom.
struct FrameRgb {
    int width{0};
    int height{0};
    std::vector<std::uint8_t> rgb;
};

// A hidden window, for captures outside the game. One at a time; none while the game window is open.
class HiddenWindow {
public:
    HiddenWindow();
    ~HiddenWindow();
    HiddenWindow(const HiddenWindow&) = delete;
    HiddenWindow& operator=(const HiddenWindow&) = delete;
    [[nodiscard]] bool ready() const noexcept;
};

// Draws one view off screen, at kCaptureWidth x kCaptureHeight unless asked otherwise.
[[nodiscard]] std::optional<FrameRgb> captureFrame(ArenaRenderer& renderer, const gameplay::SimulationView& view,
                                                   ViewMode mode, int width = kCaptureWidth, int height = kCaptureHeight);

// PNG through the encoder of raylib. Returns the size in bytes.
[[nodiscard]] std::optional<std::size_t> writePng(const FrameRgb& frame, const std::filesystem::path& png);

// The summary sheet of VisualProbe: the key moments of a threat in one image, each cropped to the plate and labelled.
struct SheetCell {
    std::filesystem::path png; // a capture
    std::string label;
};
[[nodiscard]] std::optional<std::size_t> writeSheet(std::span<const SheetCell> cells, const std::filesystem::path& png);

} // namespace cymatica::graphics
