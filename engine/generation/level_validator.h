#pragma once

#include "candidate_generator.h"
#include "hazard.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>

// Pre-play validity check for generated levels (D-M3-10).
namespace cymatica::generation {

inline constexpr std::uint32_t kMinValidLevelFamilies = 3;
inline constexpr std::uint64_t kMinValidLevelCoveragePercent = 60;

enum class LevelValidityError : std::uint8_t {
    Ok = 0,
    EmptyLevel,
    TooFewFamilies,
    CoverageBelowThreshold,
    WallsNotAllowedInM3
};

struct LevelValidityReport {
    bool valid{false};
    LevelValidityError error{LevelValidityError::Ok};
    bool hasTooFewFamilies{false};
    bool hasLowCoverage{false};
    bool hasWalls{false};
    std::uint32_t distinctFamilies{0};
    std::array<std::uint32_t, kPatternFamilyCount> familySlotCounts{};
    std::uint64_t coveredTicks{0};
    std::uint64_t totalTicks{0};
    double coverageRatio{0.0};
    std::uint32_t wallCount{0};
    std::uint32_t activeSlots{0};
    std::uint32_t pauseSlots{0};
    std::string summary;
};

[[nodiscard]] LevelValidityReport validateGeneratedLevel(std::span<const SlotDecision> decisions,
                                                         std::span<const core::OccupancyInterval> intervals,
                                                         std::uint64_t totalTicks, std::uint32_t wallCount = 0);

} // namespace cymatica::generation
