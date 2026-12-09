#include "acao02_thresholds.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include <limits>

using namespace cymatica::cacp;

namespace {

RoleSetEvaluation measured(double recall, double precision, double exclReleases) {
    RoleSetEvaluation e;
    e.status = "MEASURED";
    e.recall50 = recall;
    e.precision50 = precision;
    e.precisionExclReleases = exclReleases;
    return e;
}

// Every role exactly at its ratified thresholds
std::array<RoleSetEvaluation, kRoleCount> atThresholds() {
    std::array<RoleSetEvaluation, kRoleCount> roles{};
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        const auto& t = kAcao02ThresholdsCp5[r];
        roles[r] = measured(t.recall, t.precision, t.precisionExclReleases);
    }
    return roles;
}

} // namespace

TEST_CASE("acao02 thresholds: the values ratified at CP-5 (ADR-0010 D-M2-65, D-M2-66)", "[acao02_thresholds]") {
    const auto& t = kAcao02ThresholdsCp5;
    CHECK((t[0].recall == 0.90 && t[0].precision == 0.95));   // Pulso
    CHECK((t[1].recall == 0.75 && t[1].precision == 0.50));   // Corpo
    CHECK((t[2].recall == 0.90 && t[2].precision == 0.95));   // Trama, the stricter value
    CHECK((t[3].recall == 0.90 && t[3].precision == 0.45));   // Vettore
    for (const auto& x : t) CHECK(x.precisionExclReleases == 0.95);
}

TEST_CASE("acao02 thresholds: equal passes, below fails, unmeasured is inconclusive", "[acao02_thresholds]") {
    auto roles = atThresholds();
    const auto equal = acao02ThresholdVerdict(roles);
    CHECK(equal.status == "PASS");
    for (const auto& r : equal.roles) CHECK(r.status == "PASS");

    // Each measure just below its threshold fails only that role, and only that check
    for (std::size_t role = 0; role < kRoleCount; ++role) {
        for (int measure = 0; measure < 3; ++measure) {
            auto below = atThresholds();
            auto& e = below[role];
            if (measure == 0) e.recall50 -= 1e-6;
            if (measure == 1) e.precision50 -= 1e-6;
            if (measure == 2) e.precisionExclReleases -= 1e-6;
            const auto v = acao02ThresholdVerdict(below);
            CHECK(v.status == "FAIL");
            CHECK(v.roles[role].status == "FAIL");
            CHECK(v.roles[role].recallOk == (measure != 0));
            CHECK(v.roles[role].precisionOk == (measure != 1));
            CHECK(v.roles[role].precisionExclReleasesOk == (measure != 2));
            for (std::size_t other = 0; other < kRoleCount; ++other) {
                if (other != role) CHECK(v.roles[other].status == "PASS");
            }
        }
    }

    // A role not MEASURED: no PASS overall, but no FAIL either
    roles[2].status = "NO_REFERENCES";
    const auto missing = acao02ThresholdVerdict(roles);
    CHECK(missing.status == "INCONCLUSIVE");
    CHECK(missing.roles[2].status == "NOT_MEASURED");
    // A FAIL elsewhere wins over the missing role
    roles[0].recall50 = 0.5;
    CHECK(acao02ThresholdVerdict(roles).status == "FAIL");
}

TEST_CASE("acao02 thresholds: a non-finite measure fails closed (DIF-M256-05)", "[acao02_thresholds]") {
    const double bad[] = {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
                          -std::numeric_limits<double>::infinity()};
    for (const double x : bad) {
        for (int measure = 0; measure < 3; ++measure) {
            auto roles = atThresholds();
            auto& e = roles[1];
            if (measure == 0) e.recall50 = x;
            if (measure == 1) e.precision50 = x;
            if (measure == 2) e.precisionExclReleases = x;
            const auto v = acao02ThresholdVerdict(roles);
            CHECK(v.status == "FAIL");
            CHECK(v.roles[1].status == "FAIL");
            CHECK(v.roles[1].recallOk == (measure != 0));
            CHECK(v.roles[1].precisionOk == (measure != 1));
            CHECK(v.roles[1].precisionExclReleasesOk == (measure != 2));
        }
    }
}

TEST_CASE("acao02 thresholds: the manifest records the build (M3.0a)", "[acao02_thresholds]") {
    const Acao02ThresholdCheck c{};
    const auto j = nlohmann::json::parse(c.toJson());
    REQUIRE(j.contains("build_id"));
    CHECK(j["build_id"].is_string());
    CHECK_FALSE(j["build_id"].get<std::string>().empty());
}
