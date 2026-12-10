#pragma once

#include "hazard.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

// Queue of planned threats (D-M3-06, D-M3-07). Interface frozen in M3.1; body in M3.2b.
namespace cymatica::gameplay {

enum class StageResult : std::uint8_t {
    Staged = 0,
    EmptyPattern,
    QueueFull,        // over kPlanQueueCapacity
    OverPlanLimit,    // over kMaxPlannedDiscs or kMaxPlannedExtended in some tick
    OverSpawnLimit,   // over kMaxSpawnsPerTick telegraphs in one tick
    AlreadyExposed,   // its first telegraph lies before the tick to step next
    DuplicatePattern, // pattern id still in the queue
    DuplicateEvent    // event id still in the queue
};

struct PlanEvent {
    core::PlanEventKind kind{core::PlanEventKind::End};
    std::uint64_t sampleFrame{0};
    std::uint64_t eventId{0};
    const core::PlannedHazard* hazard{nullptr}; // owned by the scheduler, valid until the next non-const call

    // ADR-0011 P-10
    [[nodiscard]] constexpr bool before(const PlanEvent& o) const noexcept {
        if (kind != o.kind) return kind < o.kind;
        if (sampleFrame != o.sampleFrame) return sampleFrame < o.sampleFrame;
        return eventId < o.eventId;
    }
};

// A pattern is atomic: staged whole or refused whole, committed whole or revoked whole. All memory is allocated at
// construction.
class PlanScheduler {
public:
    PlanScheduler();
    ~PlanScheduler();
    PlanScheduler(const PlanScheduler&) = delete;
    PlanScheduler& operator=(const PlanScheduler&) = delete;

    [[nodiscard]] StageResult stagePattern(std::uint64_t patternInstanceId,
                                           std::span<const core::PlannedHazard> hazards) noexcept;
    // Revokes the patterns whose first telegraph frame is >= frame; returns how many. Pass core::patternCutFrame(now).
    std::size_t revokeFromExposeFrame(std::uint64_t frame) noexcept;

    // The events of step `tick`, in the order of PlanEvent::before. To be called once per tick, ticks increasing.
    // The span is valid until the next non-const call.
    [[nodiscard]] std::span<const PlanEvent> eventsForTick(std::uint64_t tick) noexcept;

    // Threats occupying a slot at `tick`, telegraph included.
    [[nodiscard]] std::size_t occupied(core::HazardPoolKind pool, std::uint64_t tick) const noexcept;
    [[nodiscard]] std::size_t queuedHazards() const noexcept;
    // One entry per queued threat, from a buffer allocated at construction; what the candidate generator reads.
    // The span is valid until the next non-const call.
    [[nodiscard]] std::span<const core::OccupancyInterval> occupancy() const noexcept;
    void clear() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cymatica::gameplay
