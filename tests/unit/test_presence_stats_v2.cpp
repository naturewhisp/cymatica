// presence_stats_v2 (ADR-0009 D-M2-64): unit-level permutation test of a blind evaluator's presence claims
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "presence_stats_v2.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace cymatica::cacp;
using Catch::Matchers::WithinAbs;

namespace {

// One observation per unit: `pos` positive and `neg` negative super-groups for one role, claims from `claim`
std::vector<PresenceUnitObservation> role(const std::string& r, int pos, int neg, auto claim) {
    std::vector<PresenceUnitObservation> v;
    for (int i = 0; i < pos; ++i) v.push_back({"P" + std::to_string(i), r, true, claim(true, i), ""});
    for (int i = 0; i < neg; ++i) v.push_back({"N" + std::to_string(i), r, false, claim(false, i), "removal"});
    return v;
}

std::uint64_t splitmix(std::uint64_t& s) {
    std::uint64_t z = (s += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

} // namespace

TEST_CASE("presence_stats_v2: super-groups of t3-melody-v1 and binomials", "[presence_stats_v2]") {
    CHECK(t3SuperGroup(0) == "AA:S");
    CHECK(t3SuperGroup(16) == "AA:S");    // A' joins A
    CHECK(t3SuperGroup(8) == "B:S");
    CHECK(t3SuperGroup(13) == "B:F");
    CHECK(t3SuperGroup(23) == "AA:Z");
    CHECK(t3SuperGroup(7) == "AA:C");
    CHECK(t3SuperGroup(24).empty());
    CHECK(presenceV2Binomial(13, 4) == 715.0);
    CHECK(presenceV2Binomial(15, 7) == 6435.0);
    CHECK(presenceV2Binomial(3, 5) == 0.0);
}

TEST_CASE("presence_stats_v2: a perfect evaluator reaches the minimum p, exact below 1000 assignments", "[presence_stats_v2]") {
    const auto obs = role("corpo", 9, 4, [](bool t, int) { return t; });
    const auto s = computePresenceStatsV2(obs, 1, 2000);
    const auto& t = s.perRole.at("corpo");
    CHECK(t.status == "MEASURED");
    CHECK(t.exact);
    CHECK(t.distinctAssignments == 715.0);
    CHECK(t.permutations == 715);
    CHECK_THAT(t.balancedAccuracy, WithinAbs(1.0, 1e-12));
    CHECK_THAT(t.pValue, WithinAbs(1.0 / 715.0, 1e-12));
    CHECK(t.negativeUnitsRemovalOnly == 4);
    CHECK(s.globalStatus == "MEASURED");
    CHECK(s.globalRoles == 1);
    // Monte Carlo global test: a random permutation reaches BA = 1 with probability 1/715, so p is about 1/715
    CHECK(s.globalPValue > 0.0);
    CHECK(s.globalPValue <= 0.01);
}

TEST_CASE("presence_stats_v2: Monte Carlo above 1000 assignments, reproducible from the seed", "[presence_stats_v2]") {
    const auto obs = role("trama", 8, 7, [](bool t, int i) { return t ? i % 4 != 0 : i % 3 == 0; });
    const auto a = computePresenceStatsV2(obs, 42, 999);
    const auto b = computePresenceStatsV2(obs, 42, 999);
    const auto& t = a.perRole.at("trama");
    CHECK(t.status == "MEASURED");
    CHECK_FALSE(t.exact);
    CHECK(t.distinctAssignments == 6435.0);
    CHECK(t.permutations == 999);
    CHECK_THAT(t.pMinAchievable, WithinAbs(1.0 / 1000.0, 1e-12));
    CHECK(t.pValue == b.perRole.at("trama").pValue);
    CHECK(a.globalPValue == b.globalPValue);
}

TEST_CASE("presence_stats_v2: duplicates do not count twice", "[presence_stats_v2]") {
    auto obs = role("vettore", 9, 4, [](bool t, int i) { return t ? i != 0 : i == 1; });
    const auto base = computePresenceStatsV2(obs, 7, 500);
    // Duplicate every observation of the unit P3 and of N2: unit values and test unchanged
    const auto copy = obs;
    for (const auto& o : copy) {
        if (o.superGroup == "P3" || o.superGroup == "N2") obs.push_back(o);
    }
    const auto dup = computePresenceStatsV2(obs, 7, 500);
    CHECK(dup.perRole.at("vettore").positiveUnits == base.perRole.at("vettore").positiveUnits);
    CHECK(dup.perRole.at("vettore").observations == base.perRole.at("vettore").observations + 2);
    CHECK(dup.perRole.at("vettore").balancedAccuracy == base.perRole.at("vettore").balancedAccuracy);
    CHECK(dup.perRole.at("vettore").pValue == base.perRole.at("vettore").pValue);
}

TEST_CASE("presence_stats_v2: fewer than 4 units in a class is INSUFFICIENT_DATA and leaves the global mean", "[presence_stats_v2]") {
    auto obs = role("pulso", 9, 3, [](bool t, int) { return t; });
    const auto few = role("corpo", 9, 4, [](bool t, int) { return t; });
    obs.insert(obs.end(), few.begin(), few.end());
    const auto s = computePresenceStatsV2(obs, 3, 300);
    CHECK(s.perRole.at("pulso").status == "INSUFFICIENT_DATA");
    CHECK(s.perRole.at("corpo").status == "MEASURED");
    CHECK(s.globalRoles == 1);
    CHECK(computePresenceStatsV2({}, 3, 10).globalStatus == "NOT_RUN");
}

TEST_CASE("presence_stats_v2: claims independent of the truth give a uniform p", "[presence_stats_v2][slow_stat]") {
    // 400 random data sets, 9 positive and 4 negative units (exact test, 715 assignments), random claims
    std::uint64_t s = 2026;
    int below05 = 0;
    int below50 = 0;
    const int runs = 400;
    for (int r = 0; r < runs; ++r) {
        std::vector<PresenceUnitObservation> obs;
        for (int i = 0; i < 13; ++i) {
            for (int k = 0; k < 3; ++k) {   // three observations per unit, claims at random
                obs.push_back({"U" + std::to_string(i), "corpo", i < 9, (splitmix(s) & 1ULL) != 0, i < 9 ? "" : "removal"});
            }
        }
        const double p = computePresenceStatsV2(obs, static_cast<std::uint64_t>(r), 10).perRole.at("corpo").pValue;
        below05 += p <= 0.05 ? 1 : 0;
        below50 += p <= 0.50 ? 1 : 0;
    }
    // A valid test rejects at most at its level (discrete p: conservative); generous binomial bands for 400 runs
    CHECK(below05 <= 34);   // nominal 20, +3 sigma
    CHECK(below50 >= 150);
    CHECK(below50 <= 250);
}
