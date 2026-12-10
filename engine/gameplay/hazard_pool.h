#pragma once

#include "hazard.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

// Live threats. Interface frozen in M3.1; body in M3.2b.
namespace cymatica::gameplay {

// Index and generation: a handle to a slot reused since is stale and resolves to nothing.
struct HazardHandle {
    core::HazardPoolKind pool{core::HazardPoolKind::Disc};
    std::uint16_t index{0};
    std::uint32_t generation{0}; // 0 is never valid

    [[nodiscard]] constexpr bool operator==(const HazardHandle&) const noexcept = default;
};

// Two pools, allocated once at construction. A telegraph already owns the slot of its threat: there is no separate
// pool, so an announced threat always has the place to activate (D-M3-06).
class HazardPool {
public:
    HazardPool();
    ~HazardPool();
    HazardPool(const HazardPool&) = delete;
    HazardPool& operator=(const HazardPool&) = delete;

    // At telegraphTick. nullopt when the pool is full; the slot starts with its hit mark cleared.
    [[nodiscard]] std::optional<HazardHandle> claim(const core::PlannedHazard& hazard) noexcept;
    // At endTick. False for a stale handle.
    bool release(HazardHandle handle) noexcept;
    void clear() noexcept;

    [[nodiscard]] const core::PlannedHazard* find(HazardHandle handle) const noexcept; // null for a stale handle
    // One hit per threat: true the first time, false afterwards and for a stale handle.
    bool markHit(HazardHandle handle) noexcept;

    [[nodiscard]] std::size_t count(core::HazardPoolKind pool) const noexcept;
    // Slot `index` in [0, capacity), for a stable iteration; nullopt when it is free.
    [[nodiscard]] std::optional<HazardHandle> at(core::HazardPoolKind pool, std::size_t index) const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cymatica::gameplay
