#pragma once

#include "version_ids.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cymatica::replay {

struct DecisionRecord {
    std::uint64_t decisionId{0};
    std::uint64_t sampleFrame{0};
    std::uint32_t archetypeId{0};
    std::string patternTag;

    [[nodiscard]] bool operator==(const DecisionRecord& other) const noexcept = default;
};

struct RuntimeIntervention {
    std::uint64_t sampleFrame{0};
    std::uint64_t tick{0};
    std::string reason;

    [[nodiscard]] bool operator==(const RuntimeIntervention& other) const noexcept = default;
};

// Timing profile required by Spec §7.5 / DIF-M1-23
struct TimingProfile {
    std::uint64_t sampleRate{48000};
    std::uint32_t simulationHz{120};
    std::uint32_t framesPerTick{400};

    [[nodiscard]] bool operator==(const TimingProfile& other) const noexcept = default;
};

// Reasons of recordIntervention with a fixed name (D-M3-07)
inline constexpr std::string_view kPlannerDeadlineMiss = "planner_deadline_miss";

// What identifies the generated threats of a run (D-M3-04). Absent from the records made before M3.
struct GameplayVersions {
    std::uint32_t policyVersion{core::GAMEPLAY_POLICY_VERSION_ID.toU32()};
    std::string mappingMode{"structural"}; // beat, roles or structural
    std::uint64_t catalogFingerprint{0};

    [[nodiscard]] bool operator==(const GameplayVersions& other) const noexcept = default;
};

struct RunRecord {
    std::uint32_t schemaVersion{core::RUN_RECORD_SCHEMA_VERSION};
    std::string buildId{"cymatica-dev"};
    std::string policyVersion{core::DEFAULT_POLICY_VERSION_STRING};
    core::PolicyVersionId policyVersionId{core::DEFAULT_POLICY_VERSION_ID};
    std::uint32_t rngVersion{core::RNG_VERSION};
    std::uint64_t runSeed{0};
    std::string mode{"infinite"};
    std::string difficultyPolicy{"standard-adaptive"};
    bool pureSeedEligible{true};
    TimingProfile timingProfile{};
    std::optional<GameplayVersions> gameplay;
    std::vector<DecisionRecord> decisions;
    std::vector<RuntimeIntervention> runtimeInterventions;
    std::map<std::string, double> finalMetrics; // Spec §15.7 schema: "final_metrics": {} (DIF-M1-14)

    // Centralized fail-fast validation per Spec §23.4 (DIF-M1-23)
    [[nodiscard]] bool validate(std::string* error = nullptr) const;

    // Record technical suspension or runtime intervention and invalidate Pure Seed (§15, §20.3, DIF-M1-21)
    void recordIntervention(std::uint64_t sampleFrame, std::string_view reason, std::uint64_t tick = 0);

    [[nodiscard]] std::string toJson() const;
    static RunRecord fromJson(std::string_view jsonStr);

    [[nodiscard]] bool operator==(const RunRecord& other) const noexcept = default;
};

} // namespace cymatica::replay
