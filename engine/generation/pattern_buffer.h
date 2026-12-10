#pragma once

#include "hazard.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace cymatica::generation {

// The threats of one candidate. Memory is taken once, at construction; past the capacity push() refuses, and the
// candidate is discarded whole.
class PatternBuffer {
public:
    core::ChladniFigure figure{}; // set by NodalCorridor; none for the other families

    static constexpr std::size_t kCapacity = core::kMaxPlannedDiscs + core::kMaxPlannedExtended;

    PatternBuffer() { hazards_.reserve(kCapacity); }

    [[nodiscard]] bool push(const core::PlannedHazard& hazard) noexcept {
        if (hazards_.size() == kCapacity) {
            overflowed_ = true;
            return false;
        }
        hazards_.push_back(hazard);
        return true;
    }
    void clear() noexcept {
        hazards_.clear();
        figure = {};
        overflowed_ = false;
    }
    [[nodiscard]] std::span<const core::PlannedHazard> hazards() const noexcept { return hazards_; }
    [[nodiscard]] bool overflowed() const noexcept { return overflowed_; }
    // First telegraph frame: the pattern is committed or revoked by it. UINT64_MAX when empty.
    [[nodiscard]] std::uint64_t exposeFrame() const noexcept {
        std::uint64_t first = UINT64_MAX;
        for (const auto& h : hazards_) first = std::min(first, h.timing.telegraphFrame());
        return first;
    }

private:
    std::vector<core::PlannedHazard> hazards_;
    bool overflowed_{false};
};

} // namespace cymatica::generation
