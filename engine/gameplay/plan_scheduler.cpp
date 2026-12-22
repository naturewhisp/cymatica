#include "plan_scheduler.h"

#include <algorithm>
#include <array>
#include <optional>

namespace cymatica::gameplay {

namespace {

constexpr std::size_t kCapacity = core::kPlanQueueCapacity;

struct Entry {
    std::optional<core::PlannedHazard> hazard;
    std::uint64_t pattern{0};
    std::uint64_t exposeFrame{0}; // of its pattern: the first telegraph frame
    bool ended{false};            // its End was handed out; removed at the next non-const call
};

// A change of the number of threats together, at the start of a tick.
struct Step {
    std::uint64_t tick{0};
    std::int8_t delta{0}; // -1 an end, +1 a telegraph; ends first, since [telegraph, end) is half open
    core::HazardPoolKind pool{core::HazardPoolKind::Disc};
};

struct KeyedEvent {
    std::uint64_t tick{0};
    PlanEvent event{};
};

std::size_t limitOf(core::HazardPoolKind pool) noexcept {
    return pool == core::HazardPoolKind::Disc ? core::kMaxPlannedDiscs : core::kMaxPlannedExtended;
}

} // namespace

struct PlanScheduler::Impl {
    std::array<Entry, kCapacity> entries{};
    std::size_t size{0};           // entries [0, size), in the order they were staged
    std::uint64_t nextTick{0};     // the tick eventsForTick hands out next
    std::array<Step, 2 * kCapacity> steps{};
    std::array<std::uint64_t, kCapacity> ids{};
    std::array<KeyedEvent, 3 * kCapacity> keyed{};
    std::array<PlanEvent, 3 * kCapacity> events{};
    std::size_t eventCount{0};
    std::array<core::OccupancyInterval, kCapacity> intervals{};
    std::size_t intervalCount{0};

    // Drops the threats whose End was handed out: the pointers of those events lived until this call.
    void purge() noexcept {
        keepOnly([](const Entry& e) { return !e.ended; });
        eventCount = 0;
    }

    // Keeps the entries `keep` accepts, in their order. By hand: std::stable_partition may take memory.
    template <class Keep>
    void keepOnly(Keep keep) noexcept {
        std::size_t kept = 0;
        for (std::size_t i = 0; i < size; ++i) {
            if (!keep(entries[i])) continue;
            if (kept != i) entries[kept] = entries[i];
            ++kept;
        }
        for (std::size_t i = kept; i < size; ++i) entries[i] = Entry{};
        size = kept;
    }

    void rebuildOccupancy() noexcept {
        intervalCount = 0;
        for (std::size_t i = 0; i < size; ++i) {
            if (entries[i].ended) continue;
            const auto& h = *entries[i].hazard;
            intervals[intervalCount++] = {.telegraphTick = h.timing.telegraphTick(),
                                          .endTick = h.timing.endTick(),
                                          .pool = core::poolOf(h.body.shape)};
        }
    }

    // Do the queued threats plus `hazards` stay within the plan limits in every tick?
    StageResult checkLimits(std::span<const core::PlannedHazard> hazards) noexcept {
        std::size_t n = 0;
        const auto add = [&](const core::PlannedHazard& h) {
            const auto pool = core::poolOf(h.body.shape);
            steps[n++] = {h.timing.telegraphTick(), +1, pool};
            steps[n++] = {h.timing.endTick(), -1, pool};
        };
        for (std::size_t i = 0; i < size; ++i) add(*entries[i].hazard);
        for (const auto& h : hazards) add(h);
        std::sort(steps.begin(), steps.begin() + static_cast<std::ptrdiff_t>(n), [](const Step& a, const Step& b) {
            return a.tick != b.tick ? a.tick < b.tick : a.delta < b.delta;
        });
        std::array<std::size_t, 2> together{};
        std::size_t spawns = 0;
        bool overPlan = false;
        for (std::size_t i = 0; i < n; ++i) {
            const Step& s = steps[i];
            if (i > 0 && steps[i - 1].tick != s.tick) spawns = 0;
            auto& count = together[static_cast<std::size_t>(s.pool)];
            if (s.delta < 0) {
                --count;
                continue;
            }
            ++count;
            if (++spawns > core::kMaxSpawnsPerTick) return StageResult::OverSpawnLimit;
            overPlan = overPlan || count > limitOf(s.pool);
        }
        return overPlan ? StageResult::OverPlanLimit : StageResult::Staged;
    }
};

PlanScheduler::PlanScheduler() : impl_(std::make_unique<Impl>()) {}
PlanScheduler::~PlanScheduler() = default;

StageResult PlanScheduler::stagePattern(std::uint64_t patternInstanceId,
                                        std::span<const core::PlannedHazard> hazards) noexcept {
    Impl& q = *impl_;
    q.purge();
    if (hazards.empty()) return StageResult::EmptyPattern;
    if (hazards.size() > kCapacity - q.size) return StageResult::QueueFull;

    // Event ids: unique inside the pattern and against the queue.
    for (std::size_t i = 0; i < hazards.size(); ++i) q.ids[i] = hazards[i].eventId;
    const auto ids = std::span(q.ids).first(hazards.size());
    std::sort(ids.begin(), ids.end());
    if (std::adjacent_find(ids.begin(), ids.end()) != ids.end()) return StageResult::DuplicateEvent;
    for (std::size_t i = 0; i < q.size; ++i) {
        if (std::binary_search(ids.begin(), ids.end(), q.entries[i].hazard->eventId)) return StageResult::DuplicateEvent;
        if (q.entries[i].pattern == patternInstanceId) return StageResult::DuplicatePattern;
    }

    // A threat whose three moments do not fall in three increasing ticks cannot reach here: HazardTiming::create
    // refuses it, and the generator discards its whole pattern (ADR-0011 P-10, NT-19).
    std::uint64_t expose = UINT64_MAX;
    for (const auto& h : hazards) expose = std::min(expose, h.timing.telegraphFrame());
    if (core::frameToTick(expose) < q.nextTick) return StageResult::AlreadyExposed;

    if (const StageResult limits = q.checkLimits(hazards); limits != StageResult::Staged) return limits;

    for (const auto& h : hazards) q.entries[q.size++] = {.hazard = h, .pattern = patternInstanceId, .exposeFrame = expose};
    q.rebuildOccupancy();
    return StageResult::Staged;
}

std::size_t PlanScheduler::revokeFromExposeFrame(std::uint64_t frame) noexcept {
    Impl& q = *impl_;
    q.purge();
    // A pattern already shown stays whole, whatever the frame: its telegraphs own pool slots.
    const auto revoked = [&](const Entry& e) {
        return e.exposeFrame >= frame && core::frameToTick(e.exposeFrame) >= q.nextTick;
    };
    std::size_t patterns = 0;
    for (std::size_t i = 0; i < q.size; ++i) {
        // The threats of a pattern are staged together, so they sit next to each other.
        if (revoked(q.entries[i]) && (i == 0 || q.entries[i - 1].pattern != q.entries[i].pattern)) ++patterns;
    }
    q.keepOnly([&](const Entry& e) { return !revoked(e); });
    q.rebuildOccupancy();
    return patterns;
}

std::span<const PlanEvent> PlanScheduler::eventsForTick(std::uint64_t tick) noexcept {
    Impl& q = *impl_;
    q.purge();
    if (tick < q.nextTick) return {}; // already handed out
    // Normally one tick. If the caller skipped some, their events come too, tick by tick: none is lost.
    const std::uint64_t first = q.nextTick;
    std::size_t n = 0;
    for (std::size_t i = 0; i < q.size; ++i) {
        Entry& e = q.entries[i];
        const auto& h = *e.hazard;
        const auto add = [&](core::PlanEventKind kind, std::uint64_t eventTick, std::uint64_t frame) {
            if (eventTick < first || eventTick > tick) return;
            q.keyed[n++] = {eventTick, {.kind = kind, .sampleFrame = frame, .eventId = h.eventId, .hazard = &h}};
        };
        add(core::PlanEventKind::Telegraph, h.timing.telegraphTick(), h.timing.telegraphFrame());
        add(core::PlanEventKind::Activation, h.timing.activationTick(), h.timing.activationFrame());
        add(core::PlanEventKind::End, h.timing.endTick(), h.timing.endFrame());
        e.ended = h.timing.endTick() <= tick;
    }
    std::sort(q.keyed.begin(), q.keyed.begin() + static_cast<std::ptrdiff_t>(n),
              [](const KeyedEvent& a, const KeyedEvent& b) {
                  return a.tick != b.tick ? a.tick < b.tick : a.event.before(b.event);
              });
    for (std::size_t i = 0; i < n; ++i) q.events[i] = q.keyed[i].event;
    q.eventCount = n;
    q.nextTick = tick + 1;
    q.rebuildOccupancy();
    return std::span<const PlanEvent>(q.events).first(n);
}

std::size_t PlanScheduler::occupied(core::HazardPoolKind pool, std::uint64_t tick) const noexcept {
    const Impl& q = *impl_;
    std::size_t n = 0;
    for (std::size_t i = 0; i < q.size; ++i) {
        if (q.entries[i].ended) continue; // out of the queue already, as for occupancy()
        const auto& h = *q.entries[i].hazard;
        n += static_cast<std::size_t>(core::poolOf(h.body.shape) == pool && h.timing.occupiesAt(tick));
    }
    return n;
}

std::size_t PlanScheduler::queuedHazards() const noexcept { return impl_->intervalCount; }

std::span<const core::OccupancyInterval> PlanScheduler::occupancy() const noexcept {
    return std::span<const core::OccupancyInterval>(impl_->intervals).first(impl_->intervalCount);
}

void PlanScheduler::clear() noexcept {
    Impl& q = *impl_;
    for (std::size_t i = 0; i < q.size; ++i) q.entries[i] = Entry{};
    q.size = 0;
    q.nextTick = 0;
    q.eventCount = 0;
    q.intervalCount = 0;
}

} // namespace cymatica::gameplay
