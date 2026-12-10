#pragma once

#include "sim_time.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>

// Threats as planned data: written by engine/generation, realized by engine/gameplay, drawn by engine/graphics.
// World units (u): arena 800 x 800, origin in the centre, x to the right, y downwards. Angles in radians.
namespace cymatica::core {

inline constexpr float kArenaSizeU = 800.0f;
inline constexpr float kArenaInnerEdgeU = 383.0f;    // inner line of the drawn border (D-M3-02)
inline constexpr float kMinHazardRadiusU = 6.0f;     // D-M3-01
inline constexpr std::uint64_t kMinTelegraphFrames = 28'800; // 0.6 s (D-M3-03)
inline constexpr std::uint32_t kMaxTelegraphSixteenths = 16;

// Pattern files use [0, 1]; the world uses u.
[[nodiscard]] constexpr float worldFromNormalized(float p) noexcept { return (p - 0.5f) * kArenaSizeU; }

enum class HazardShape : std::uint8_t { Disc = 0, Bar = 1, Ring = 2, Arc = 3 };

// Discs have their own pool; bars, rings and arcs share the other (D-M3-06).
enum class HazardPoolKind : std::uint8_t { Disc = 0, Extended = 1 };
[[nodiscard]] constexpr HazardPoolKind poolOf(HazardShape shape) noexcept {
    return shape == HazardShape::Disc ? HazardPoolKind::Disc : HazardPoolKind::Extended;
}

// D-M3-06: pool capacity and the lower limit the planner respects. "Together" counts ticks [telegraph, end).
inline constexpr std::size_t kDiscPoolCapacity = 512;
inline constexpr std::size_t kExtendedPoolCapacity = 128;
inline constexpr std::size_t kWallCapacity = 16;
inline constexpr std::size_t kPlanQueueCapacity = 1024; // one entry per threat
inline constexpr std::size_t kMaxPlannedDiscs = 256;
inline constexpr std::size_t kMaxPlannedExtended = 64;
inline constexpr std::size_t kMaxSpawnsPerTick = 64;

// The pool place a queued threat takes, in ticks [telegraphTick, endTick).
struct OccupancyInterval {
    std::uint64_t telegraphTick{0};
    std::uint64_t endTick{0};
    HazardPoolKind pool{HazardPoolKind::Disc};

    [[nodiscard]] constexpr bool operator==(const OccupancyInterval&) const noexcept = default;
};

// The nodal figure a pattern follows and the plate shows (D-M3-03); one at a time. 0, 0 = none.
struct ChladniFigure {
    std::uint8_t n{0};
    std::uint8_t m{0};

    [[nodiscard]] constexpr bool valid() const noexcept { return n >= 1 && n < m && m <= 8; }
    [[nodiscard]] constexpr bool operator==(const ChladniFigure&) const noexcept = default;
};

// Order of the plan events inside one step (ADR-0011 P-10): (kind, sampleFrame, eventId). The end of a threat frees
// its slot before another one claims it.
enum class PlanEventKind : std::uint8_t { End = 0, Activation = 1, Telegraph = 2 };

// Telegraph, activation and end of one threat. Only create() builds one, so a threat without a telegraph cannot exist.
class HazardTiming {
public:
    // nullopt when the telegraph is shorter than kMinTelegraphFrames or the three moments do not fall in three
    // increasing ticks (ADR-0011 P-10).
    [[nodiscard]] static constexpr std::optional<HazardTiming> create(std::uint64_t telegraphFrame,
                                                                      std::uint64_t activationFrame,
                                                                      std::uint64_t endFrame) noexcept {
        if (activationFrame < telegraphFrame || activationFrame - telegraphFrame < kMinTelegraphFrames) return std::nullopt;
        const HazardTiming t(telegraphFrame, activationFrame, endFrame);
        if (t.telegraphTick() >= t.activationTick() || t.activationTick() >= t.endTick()) return std::nullopt;
        return t;
    }

    [[nodiscard]] constexpr std::uint64_t telegraphFrame() const noexcept { return telegraph_; }
    [[nodiscard]] constexpr std::uint64_t activationFrame() const noexcept { return activation_; }
    [[nodiscard]] constexpr std::uint64_t endFrame() const noexcept { return end_; }
    [[nodiscard]] constexpr std::uint64_t telegraphTick() const noexcept { return frameToTick(telegraph_); }
    [[nodiscard]] constexpr std::uint64_t activationTick() const noexcept { return frameToTick(activation_); }
    [[nodiscard]] constexpr std::uint64_t endTick() const noexcept { return frameToTick(end_); }

    // Occupies its pool slot, as telegraph or active, in [telegraphTick, endTick).
    [[nodiscard]] constexpr bool occupiesAt(std::uint64_t tick) const noexcept {
        return tick >= telegraphTick() && tick < endTick();
    }
    // Collides in the steps [activationTick, endTick).
    [[nodiscard]] constexpr bool activeAt(std::uint64_t tick) const noexcept {
        return tick >= activationTick() && tick < endTick();
    }
    [[nodiscard]] constexpr bool operator==(const HazardTiming&) const noexcept = default;

private:
    constexpr HazardTiming(std::uint64_t telegraph, std::uint64_t activation, std::uint64_t end) noexcept
        : telegraph_(telegraph), activation_(activation), end_(end) {}
    std::uint64_t telegraph_;
    std::uint64_t activation_;
    std::uint64_t end_;
};

// Half sizes; the outer edge is the collision limit.
struct HazardBody {
    HazardShape shape{HazardShape::Disc};
    float radius{kMinHazardRadiusU}; // disc: its radius; ring and arc: radius of the middle line at activation
    float halfLength{0.0f};          // bar, along its angle
    float halfThickness{0.0f};       // bar, ring, arc
    float halfSpan{0.0f};            // arc: half of the angle it covers; ring: half of its gap, 0 = closed

    [[nodiscard]] constexpr bool operator==(const HazardBody&) const noexcept = default;
};

// Motion per tick since activation; a telegraph stands still at tick 0.
struct HazardMotion {
    float x{0.0f};
    float y{0.0f};
    float angle{0.0f};          // bar: its direction; arc: its middle; ring: middle of its gap
    float velocityX{0.0f};      // u / tick
    float velocityY{0.0f};
    float angularVelocity{0.0f};// rad / tick
    float radialVelocity{0.0f}; // u / tick, ring and arc

    [[nodiscard]] constexpr bool operator==(const HazardMotion&) const noexcept = default;
};

struct HazardPose {
    float x{0.0f};
    float y{0.0f};
    float angle{0.0f};
    float radius{0.0f};

    [[nodiscard]] constexpr bool operator==(const HazardPose&) const noexcept = default;
};

struct PlannedHazard {
    std::uint64_t eventId{0};
    HazardTiming timing;
    HazardBody body{};
    HazardMotion motion{};

    [[nodiscard]] constexpr bool operator==(const PlannedHazard&) const noexcept = default;

    // Closed formula from the activation tick: no accumulated drift.
    [[nodiscard]] constexpr HazardPose poseAt(std::uint64_t tick) const noexcept {
        const std::uint64_t start = timing.activationTick();
        const float t = tick > start ? static_cast<float>(tick - start) : 0.0f;
        return {motion.x + motion.velocityX * t, motion.y + motion.velocityY * t,
                motion.angle + motion.angularVelocity * t, body.radius + motion.radialVelocity * t};
    }
};
static_assert(std::is_trivially_copyable_v<PlannedHazard>);
static_assert(!std::is_default_constructible_v<PlannedHazard>, "a threat needs its timing");

} // namespace cymatica::core
