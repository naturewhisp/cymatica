#include "flash_meter.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace cymatica::cacp {

namespace {

constexpr float kChange = 0.10f;
constexpr float kDarkerBelow = 0.80f;

const std::array<float, 256>& linear() {
    static const auto table = [] {
        std::array<float, 256> t{};
        for (std::size_t i = 0; i < t.size(); ++i) {
            const double c = static_cast<double>(i) / 255.0;
            t[i] = static_cast<float>(c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4));
        }
        return t;
    }();
    return table;
}

} // namespace

FlashMeter::FlashMeter(std::size_t pixels, std::uint32_t imagesPerSecond) : pixels_(pixels), second_(imagesPerSecond) {}

void FlashMeter::add(std::span<const std::uint8_t> rgb) {
    if (pixels_.empty() || rgb.size() != pixels_.size() * 3) return;
    const auto& light = linear();
    ++image_;
    std::size_t hot = 0;
    for (std::size_t i = 0; i < pixels_.size(); ++i) {
        Pixel& p = pixels_[i];
        const float y = 0.2126f * light[rgb[3 * i]] + 0.7152f * light[rgb[3 * i + 1]] + 0.0722f * light[rgb[3 * i + 2]];
        if (image_ == 1) p.low = p.high = y;
        p.low = std::min(p.low, y);
        p.high = std::max(p.high, y);
        const bool up = p.direction <= 0 && y - p.low >= kChange && p.low < kDarkerBelow;
        const bool down = p.direction >= 0 && p.high - y >= kChange && y < kDarkerBelow;
        if (up || down) {
            p.direction = up ? 1 : -1;
            p.low = p.high = y;
            p.changes[p.next] = image_;
            p.next = static_cast<std::uint8_t>((p.next + 1) % kChanges);
        } else if (p.direction > 0) {
            p.low = p.high; // only a fall from the top counts now
        } else if (p.direction < 0) {
            p.high = p.low;
        }
        const std::uint32_t oldest = p.changes[p.next];
        if (oldest != 0 && image_ - oldest < second_) ++hot;
    }
    const double share = static_cast<double>(hot) / static_cast<double>(pixels_.size());
    if (share > worstShare_) {
        worstShare_ = share;
        worstImage_ = image_ - 1;
    }
}

} // namespace cymatica::cacp
