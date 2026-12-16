// A stand-in for the body of engine/gameplay/hazard_pool.h, only for the tests of the drawing (M3.2d).
// TO BE REMOVED when M3.2b lands: tests/CMakeLists.txt already leaves it out as soon as cymatica_gameplay has a
// hazard_pool*.cpp of its own, because with both the linker would silently pick this one.
#include "hazard_pool.h"

#include <array>
#include <span>

namespace cymatica::gameplay {

struct HazardPool::Impl {
    struct Slot {
        std::optional<core::PlannedHazard> hazard;
        std::uint32_t generation{1};
        bool hit{false};
    };
    std::array<Slot, core::kDiscPoolCapacity> discs;
    std::array<Slot, core::kExtendedPoolCapacity> extended;

    std::span<Slot> slots(core::HazardPoolKind kind) noexcept {
        if (kind == core::HazardPoolKind::Disc) return discs;
        return extended;
    }
    Slot* resolve(HazardHandle h) noexcept {
        const auto all = slots(h.pool);
        if (h.index >= all.size()) return nullptr;
        Slot& s = all[h.index];
        return s.hazard && s.generation == h.generation ? &s : nullptr;
    }
};

HazardPool::HazardPool() : impl_(std::make_unique<Impl>()) {}
HazardPool::~HazardPool() = default;

std::optional<HazardHandle> HazardPool::claim(const core::PlannedHazard& hazard) noexcept {
    const auto kind = core::poolOf(hazard.body.shape);
    const auto all = impl_->slots(kind);
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].hazard) continue;
        all[i].hazard = hazard;
        all[i].hit = false;
        return HazardHandle{kind, static_cast<std::uint16_t>(i), all[i].generation};
    }
    return std::nullopt;
}

bool HazardPool::release(HazardHandle handle) noexcept {
    Impl::Slot* s = impl_->resolve(handle);
    if (!s) return false;
    s->hazard.reset();
    ++s->generation;
    return true;
}

void HazardPool::clear() noexcept {
    for (const auto kind : {core::HazardPoolKind::Disc, core::HazardPoolKind::Extended}) {
        for (auto& s : impl_->slots(kind)) {
            if (s.hazard) ++s.generation;
            s.hazard.reset();
        }
    }
}

const core::PlannedHazard* HazardPool::find(HazardHandle handle) const noexcept {
    const Impl::Slot* s = impl_->resolve(handle);
    return s ? &*s->hazard : nullptr;
}

bool HazardPool::markHit(HazardHandle handle) noexcept {
    Impl::Slot* s = impl_->resolve(handle);
    if (!s || s->hit) return false;
    s->hit = true;
    return true;
}

std::size_t HazardPool::count(core::HazardPoolKind pool) const noexcept {
    std::size_t n = 0;
    for (const auto& s : impl_->slots(pool)) n += s.hazard.has_value();
    return n;
}

std::optional<HazardHandle> HazardPool::at(core::HazardPoolKind pool, std::size_t index) const noexcept {
    const auto all = impl_->slots(pool);
    if (index >= all.size() || !all[index].hazard) return std::nullopt;
    return HazardHandle{pool, static_cast<std::uint16_t>(index), all[index].generation};
}

} // namespace cymatica::gameplay
