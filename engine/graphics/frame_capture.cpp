#include "frame_capture.h"

#include "visual_probe.h"

#include <raylib.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>

namespace cymatica::graphics {

namespace {

std::optional<std::vector<std::uint8_t>> readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), {});
}

} // namespace

HiddenWindow::HiddenWindow() {
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(kCaptureWidth, kCaptureHeight, "CYMATICA capture");
}
HiddenWindow::~HiddenWindow() {
    if (IsWindowReady()) CloseWindow();
}
bool HiddenWindow::ready() const noexcept { return IsWindowReady(); }

std::optional<FrameRgb> captureFrame(ArenaRenderer& renderer, const gameplay::SimulationView& view, ViewMode mode,
                                     int width, int height) {
    if (width <= 0 || height <= 0 || !IsWindowReady()) return std::nullopt;
    const RenderTexture2D target = LoadRenderTexture(width, height);
    if (!IsRenderTextureValid(target)) return std::nullopt;
    BeginTextureMode(target);
    renderer.draw(view, mode, width, height);
    EndTextureMode();
    const Image image = LoadImageFromTexture(target.texture);
    UnloadRenderTexture(target);
    if (!image.data || image.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) {
        UnloadImage(image);
        return std::nullopt;
    }
    // The texture is stored bottom up; its alpha has no meaning.
    const std::size_t w = static_cast<std::size_t>(width);
    const std::size_t h = static_cast<std::size_t>(height);
    FrameRgb frame{width, height, std::vector<std::uint8_t>(w * h * 3)};
    const auto* rgba = static_cast<const std::uint8_t*>(image.data);
    for (std::size_t y = 0; y < h; ++y) {
        const std::uint8_t* from = rgba + (h - 1 - y) * w * 4;
        std::uint8_t* to = frame.rgb.data() + y * w * 3;
        for (std::size_t x = 0; x < w; ++x, from += 4, to += 3) std::memcpy(to, from, 3);
    }
    UnloadImage(image);
    return frame;
}

std::optional<std::size_t> writePng(const FrameRgb& frame, const std::filesystem::path& png) {
    if (frame.width <= 0 || frame.height <= 0 ||
        frame.rgb.size() != static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height) * 3) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> pixels = frame.rgb; // raylib takes a mutable pointer
    const Image image{pixels.data(), frame.width, frame.height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8};
    int size = 0;
    // To memory and then to disk, because raylib opens files with the narrow path of Windows.
    unsigned char* bytes = ExportImageToMemory(image, ".png", &size);
    if (!bytes) return std::nullopt;
    std::ofstream out(png, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes), size);
    out.close();
    MemFree(bytes);
    if (size <= 0 || !out) return std::nullopt;
    return static_cast<std::size_t>(size);
}

std::optional<std::size_t> captureView(ArenaRenderer& renderer, const gameplay::SimulationView& view, ViewMode mode,
                                       const std::filesystem::path& png) {
    if (view.interpolation != 0.0f) return std::nullopt; // not on a tick boundary
    const auto frame = captureFrame(renderer, view, mode);
    return frame ? writePng(*frame, png) : std::nullopt;
}

std::optional<std::size_t> writeSheet(std::span<const SheetCell> cells, const std::filesystem::path& png) {
    if (cells.empty()) return std::nullopt;
    constexpr int kCell = 480;
    constexpr int kLabel = 28;
    constexpr int kColumns = 3;
    const int count = static_cast<int>(cells.size());
    Image sheet = GenImageColor(std::min(count, kColumns) * kCell, (count + kColumns - 1) / kColumns * (kCell + kLabel),
                                Color{20, 20, 20, 255});
    bool ok = true;
    for (int i = 0; i < count && ok; ++i) {
        const SheetCell& cell = cells[static_cast<std::size_t>(i)];
        const auto bytes = readFile(cell.png);
        Image image{};
        if (bytes) image = LoadImageFromMemory(".png", bytes->data(), static_cast<int>(bytes->size()));
        ok = image.data != nullptr;
        if (!ok) break;
        const int side = std::min(image.width, image.height);
        const Rectangle from{static_cast<float>((image.width - side) / 2), static_cast<float>((image.height - side) / 2),
                             static_cast<float>(side), static_cast<float>(side)};
        const int x = i % kColumns * kCell;
        const int y = i / kColumns * (kCell + kLabel);
        ImageDraw(&sheet, image, from, {static_cast<float>(x), static_cast<float>(y + kLabel), kCell, kCell}, WHITE);
        ImageDrawText(&sheet, cell.label.c_str(), x + 8, y + 6, 20, RAYWHITE);
        UnloadImage(image);
    }
    std::optional<std::size_t> size;
    if (ok) {
        FrameRgb out{sheet.width, sheet.height, {}};
        const auto* rgba = static_cast<const std::uint8_t*>(sheet.data);
        const std::size_t pixels = static_cast<std::size_t>(sheet.width) * static_cast<std::size_t>(sheet.height);
        out.rgb.reserve(pixels * 3);
        for (std::size_t k = 0; k < pixels; ++k) out.rgb.insert(out.rgb.end(), rgba + 4 * k, rgba + 4 * k + 3);
        size = writePng(out, png);
    }
    UnloadImage(sheet);
    return size;
}

} // namespace cymatica::graphics
