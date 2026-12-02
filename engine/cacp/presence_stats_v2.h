#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <vector>

namespace cymatica::cacp {

// presence_stats_v2 (ADR-0009 D-M2-64; dossier docs/research/M2_5_R-M25-6_Group_Statistics.md §4.2, design II).
// Statistics of the role_signal_present claims of a blind evaluator, with the unit of exchangeability one level above
// presence_stats_v1: every (super-group, role, truth) collapses to one unit whose value is the share of "present"
// claims among its observations (abstentions are not observations). Per role, the truth bits are permuted among the
// units with the numbers of positive and negative units kept; the statistic is the unweighted balanced accuracy
//   BA_u = 1/2 (mean over positive units of v + mean over negative units of (1 - v)).
// Per role: exact enumeration below kPresenceV2ExactLimit distinct assignments, otherwise Monte Carlo with B
// permutations, p = (1 + #{BA_perm >= BA_obs}) / (1 + B). INSUFFICIENT_DATA under kPresenceV2MinUnitsPerClass units in a
// class. Global: mean BA_u over the MEASURED roles, with independent per-role permutations, Monte Carlo B.
// Validity rests on the declared exchangeability of the units of a role under H0 (truth fixed by the pack design,
// not randomised). Never a gate: thresholds are fixed at CP-5.
inline constexpr const char* kPresenceStatsV2Profile = "presence_stats_v2";
inline constexpr std::size_t kPresenceV2MinUnitsPerClass = 4;
inline constexpr double kPresenceV2ExactLimit = 1000.0;
inline constexpr std::size_t kPresenceV2DefaultPermutations = 10000;

struct PresenceUnitObservation {
    std::string superGroup{};     // declared from the plan before the session (e.g. t3SuperGroup)
    std::string role{};
    bool truthPresent{false};
    bool claimedPresent{false};
    std::string negativeKind{};   // "natural" or "removal" for a negative, empty for a positive
};

struct RoleUnitTest {
    std::string status{"NOT_RUN"};   // MEASURED, INSUFFICIENT_DATA or NOT_RUN (no observation)
    std::size_t observations{0};
    std::size_t positiveUnits{0};
    std::size_t negativeUnits{0};
    std::size_t negativeUnitsRemovalOnly{0};   // declared confounder: negatives that exist only as removal clips
    std::size_t negativeUnitsWithNatural{0};
    double distinctAssignments{0.0};           // C(units, positive units)
    bool exact{false};
    std::size_t permutations{0};               // enumerated (exact) or sampled (Monte Carlo)
    double balancedAccuracy{std::numeric_limits<double>::quiet_NaN()};
    double pValue{std::numeric_limits<double>::quiet_NaN()};
    double pMinAchievable{std::numeric_limits<double>::quiet_NaN()};   // exact: 1 / distinct; Monte Carlo: 1 / (1 + B)
};

struct PresenceStatsV2 {
    std::string profile{kPresenceStatsV2Profile};
    std::string validity{"declared_unit_exchangeability"};
    std::uint64_t seed{0};
    std::size_t permutations{0};
    std::map<std::string, RoleUnitTest> perRole{};
    std::string globalStatus{"NOT_RUN"};       // MEASURED when at least one role is MEASURED
    std::size_t globalRoles{0};
    double globalBalancedAccuracy{std::numeric_limits<double>::quiet_NaN()};
    double globalPValue{std::numeric_limits<double>::quiet_NaN()};
};

// Super-group of a fixture phrase under t3-melody-v1 (D-M2-64): form of the phrase x section group, with A and A'
// together and B apart ("AA:S", "B:V", ..., "AA:Z" for the last phrase). Empty for a phrase outside 0..23.
[[nodiscard]] std::string t3SuperGroup(int phrase);

// Number of distinct assignments C(n, k) as a double (exact for every value this test can reach)
[[nodiscard]] double presenceV2Binomial(std::size_t n, std::size_t k) noexcept;

[[nodiscard]] PresenceStatsV2 computePresenceStatsV2(const std::vector<PresenceUnitObservation>& observations, std::uint64_t seed,
                                                     std::size_t permutations = kPresenceV2DefaultPermutations);

} // namespace cymatica::cacp
