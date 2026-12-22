#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Flashes over the whole image (DESIGN 19.6, NT-11), as W3C "Three Flashes or Below Threshold" counts them: a flash is
// a pair of opposing changes of relative luminance of 10 % or more, the darker side below 0.80. Red flashes are not
// measured. The area counted is the sum over the image, not the largest patch in one place, so it errs on the high side.
namespace cymatica::cacp {

// W3C: a quarter of any 10 degree field, 341 x 256 pixels of a 1024 x 768 screen. Here as a share of a 16:9 image of the
// same height, which is the stricter reading.
inline constexpr double kFlashAreaLimit = 341.0 * 256.0 * 0.25 / (768.0 * 768.0 * 16.0 / 9.0);

class FlashMeter {
public:
    FlashMeter(std::size_t pixels, std::uint32_t imagesPerSecond);
    // The next image, 8-bit RGB, always the same size.
    void add(std::span<const std::uint8_t> rgb);

    // The largest share of the image with more than three flashes within one second, and the image where it happened.
    [[nodiscard]] double worstShare() const noexcept { return worstShare_; }
    [[nodiscard]] std::uint64_t worstImage() const noexcept { return worstImage_; }

private:
    static constexpr std::size_t kChanges = 7; // three flashes are six changes: the seventh begins the fourth
    struct Pixel {
        float low{0.0f}, high{0.0f};
        std::int8_t direction{0};
        std::uint8_t next{0};
        std::uint32_t changes[kChanges]{}; // images, counted from 1; 0 = never
    };
    std::vector<Pixel> pixels_;
    std::uint32_t second_;
    std::uint32_t image_{0};
    double worstShare_{0.0};
    std::uint64_t worstImage_{0};
};

} // namespace cymatica::cacp
