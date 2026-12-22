#include "level_validator.h"

#include <algorithm>
#include <sstream>
#include <utility>
#include <vector>

namespace cymatica::generation {

namespace {

[[nodiscard]] bool meetsCoverageThreshold(std::uint64_t coveredTicks, std::uint64_t totalTicks) noexcept {
    if (totalTicks == 0ULL) return false;
    if (coveredTicks >= totalTicks) return true;
    // Exact overflow-free check for coveredTicks * 100 >= totalTicks * kMinValidLevelCoveragePercent.
    const std::uint64_t q = totalTicks / 100ULL;
    const std::uint64_t r = totalTicks % 100ULL;
    const std::uint64_t required =
        q * kMinValidLevelCoveragePercent + (r * kMinValidLevelCoveragePercent + 99ULL) / 100ULL;
    return coveredTicks >= required;
}

[[nodiscard]] std::uint64_t computeCoveredTicks(std::span<const core::OccupancyInterval> intervals,
                                                std::uint64_t totalTicks) {
    if (totalTicks == 0ULL || intervals.empty()) return 0ULL;

    std::vector<std::pair<std::uint64_t, std::uint64_t>> clamped;
    clamped.reserve(intervals.size());
    for (const core::OccupancyInterval& iv : intervals) {
        const std::uint64_t start = std::min(iv.telegraphTick, totalTicks);
        const std::uint64_t end = std::min(iv.endTick, totalTicks);
        if (start < end) {
            clamped.emplace_back(start, end);
        }
    }
    if (clamped.empty()) return 0ULL;

    std::sort(clamped.begin(), clamped.end());

    std::uint64_t covered = 0;
    std::uint64_t curStart = clamped[0].first;
    std::uint64_t curEnd = clamped[0].second;
    for (std::size_t i = 1; i < clamped.size(); ++i) {
        const auto [start, end] = clamped[i];
        if (start <= curEnd) {
            curEnd = std::max(curEnd, end);
        } else {
            covered += curEnd - curStart;
            curStart = start;
            curEnd = end;
        }
    }
    covered += curEnd - curStart;
    return covered;
}

} // namespace

LevelValidityReport validateGeneratedLevel(std::span<const SlotDecision> decisions,
                                           std::span<const core::OccupancyInterval> intervals,
                                           std::uint64_t totalTicks, std::uint32_t wallCount) {
    LevelValidityReport report{};
    report.totalTicks = totalTicks;
    report.wallCount = wallCount;

    for (const SlotDecision& d : decisions) {
        if (d.pause == PauseReason::None) {
            ++report.activeSlots;
            const auto famIdx = static_cast<std::size_t>(d.family);
            if (famIdx < kPatternFamilyCount) {
                ++report.familySlotCounts[famIdx];
            }
        } else {
            ++report.pauseSlots;
        }
    }

    for (const std::uint32_t count : report.familySlotCounts) {
        if (count > 0U) ++report.distinctFamilies;
    }

    report.coveredTicks = computeCoveredTicks(intervals, totalTicks);
    report.coverageRatio =
        (totalTicks > 0ULL) ? static_cast<double>(report.coveredTicks) / static_cast<double>(totalTicks) : 0.0;

    report.hasWalls = wallCount > 0U;
    report.hasTooFewFamilies = report.distinctFamilies < kMinValidLevelFamilies;
    report.hasLowCoverage = !meetsCoverageThreshold(report.coveredTicks, totalTicks);

    const bool isEmpty = decisions.empty() || report.activeSlots == 0U || totalTicks == 0ULL;
    if (isEmpty) {
        report.error = LevelValidityError::EmptyLevel;
    } else if (report.hasWalls) {
        report.error = LevelValidityError::WallsNotAllowedInM3;
    } else if (report.hasTooFewFamilies) {
        report.error = LevelValidityError::TooFewFamilies;
    } else if (report.hasLowCoverage) {
        report.error = LevelValidityError::CoverageBelowThreshold;
    } else {
        report.error = LevelValidityError::Ok;
    }

    report.valid = (report.error == LevelValidityError::Ok);

    if (report.valid) {
        std::ostringstream oss;
        oss << "Valid level: families=" << report.distinctFamilies << " covered=" << report.coveredTicks << "/"
            << report.totalTicks << " activeSlots=" << report.activeSlots << " pauseSlots=" << report.pauseSlots;
        report.summary = oss.str();
    } else {
        std::ostringstream oss;
        oss << "InvalidGeneratedLevel:";
        bool wroteReason = false;
        const auto addReason = [&](const std::string& text) {
            oss << (wroteReason ? "; " : " ") << text;
            wroteReason = true;
        };
        if (isEmpty) {
            addReason("empty level (activeSlots=" + std::to_string(report.activeSlots) +
                      ", totalTicks=" + std::to_string(report.totalTicks) + ")");
        }
        if (report.hasWalls) {
            addReason("walls not allowed in M3 (wallCount=" + std::to_string(report.wallCount) + ")");
        }
        if (report.hasTooFewFamilies) {
            addReason("too few families (" + std::to_string(report.distinctFamilies) + " < " +
                      std::to_string(kMinValidLevelFamilies) + ")");
        }
        if (report.hasLowCoverage) {
            addReason("coverage below threshold (" + std::to_string(report.coveredTicks) + "/" +
                      std::to_string(report.totalTicks) + " ticks, min " +
                      std::to_string(kMinValidLevelCoveragePercent) + "%)");
        }
        report.summary = oss.str();
    }

    return report;
}

} // namespace cymatica::generation
