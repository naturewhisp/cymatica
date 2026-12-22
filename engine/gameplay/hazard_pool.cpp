#include "hazard_pool.h"

#include <array>
#include <span>

namespace cymatica::gameplay {

namespace {

// One pool: fixed slots and a stack of the free ones. The lowest free index is taken first after construction or
// clear(); afterwards the last one freed. Either way the order depends only on the calls, so a replay finds the
// same slots.
template <std::size_t Capacity>
struct Slots {
    static_assert(Capacity <= UINT16_MAX + 1u, "an index is 16 bits");

    struct Slot {
        std::optional<core::PlannedHazard> hazard; // empty when free
        std::uint32_t generation{1};               // never 0
        bool hit{false};
    };
    std::array<Slot, Capacity> slots{};
    std::array<std::uint16_t, Capacity> free{};
    std::size_t freeCount{0};

    Slots() noexcept { reset(); }

    // Frees every slot; a handle given before is stale afterwards.
    void reset() noexcept {
        for (auto& s : slots) {
            if (s.hazard) bump(s);
            s.hazard.reset();
            s.hit = false;
        }
        freeCount = Capacity;
        for (std::size_t i = 0; i < Capacity; ++i) free[i] = static_cast<std::uint16_t>(Capacity - 1 - i);
    }
    static void bump(Slot& s) noexcept {
        if (++s.generation == 0) s.generation = 1; // after 2^32 - 1 reuses; 0 stays invalid
    }
    Slot* resolve(HazardHandle h) noexcept {
        if (h.index >= Capacity) return nullptr;
        Slot& s = slots[h.index];
        return s.hazard && h.generation != 0 && s.generation == h.generation ? &s : nullptr;
    }
    const Slot* resolve(HazardHandle h) const noexcept { return const_cast<Slots*>(this)->resolve(h); }
};

} // namespace

struct HazardPool::Impl {
    Slots<core::kDiscPoolCapacity> discs;
    Slots<core::kExtendedPoolCapacity> extended;

    template <class Visit>
    decltype(auto) with(core::HazardPoolKind kind, Visit visit) noexcept {
        return kind == core::HazardPoolKind::Disc ? visit(discs) : visit(extended);
    }
    template <class Visit>
    decltype(auto) with(core::HazardPoolKind kind, Visit visit) const noexcept {
        return kind == core::HazardPoolKind::Disc ? visit(discs) : visit(extended);
    }
};

HazardPool::HazardPool() : impl_(std::make_unique<Impl>()) {}
HazardPool::~HazardPool() = default;

std::optional<HazardHandle> HazardPool::claim(const core::PlannedHazard& hazard) noexcept {
    const auto kind = core::poolOf(hazard.body.shape);
    return impl_->with(kind, [&](auto& pool) -> std::optional<HazardHandle> {
        if (pool.freeCount == 0) return std::nullopt;
        const std::uint16_t index = pool.free[--pool.freeCount];
        auto& s = pool.slots[index];
        s.hazard = hazard;
        s.hit = false;
        return HazardHandle{kind, index, s.generation};
    });
}

bool HazardPool::release(HazardHandle handle) noexcept {
    return impl_->with(handle.pool, [&](auto& pool) {
        auto* s = pool.resolve(handle);
        if (s == nullptr) return false;
        s->hazard.reset();
        s->hit = false;
        pool.bump(*s);
        pool.free[pool.freeCount++] = handle.index;
        return true;
    });
}

void HazardPool::clear() noexcept {
    impl_->discs.reset();
    impl_->extended.reset();
}

const core::PlannedHazard* HazardPool::find(HazardHandle handle) const noexcept {
    return impl_->with(handle.pool, [&](const auto& pool) -> const core::PlannedHazard* {
        const auto* s = pool.resolve(handle);
        return s != nullptr ? &*s->hazard : nullptr;
    });
}

bool HazardPool::markHit(HazardHandle handle) noexcept {
    return impl_->with(handle.pool, [&](auto& pool) {
        auto* s = pool.resolve(handle);
        if (s == nullptr || s->hit) return false;
        s->hit = true;
        return true;
    });
}

std::size_t HazardPool::count(core::HazardPoolKind pool) const noexcept {
    return impl_->with(pool, [](const auto& p) { return p.slots.size() - p.freeCount; });
}

std::optional<HazardHandle> HazardPool::at(core::HazardPoolKind pool, std::size_t index) const noexcept {
    return impl_->with(pool, [&](const auto& p) -> std::optional<HazardHandle> {
        if (index >= p.slots.size() || !p.slots[index].hazard) return std::nullopt;
        return HazardHandle{pool, static_cast<std::uint16_t>(index), p.slots[index].generation};
    });
}

} // namespace cymatica::gameplay
