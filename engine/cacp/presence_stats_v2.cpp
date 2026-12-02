#include "presence_stats_v2.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <set>
#include <utility>

namespace cymatica::cacp {

namespace {

constexpr double kTieEpsilon = 1e-12;

// SplitMix64: a small deterministic stream for the Monte Carlo permutations (seed declared in the manifest)
struct SplitMix64 {
    std::uint64_t state{0};
    std::uint64_t next() noexcept {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    std::size_t below(std::size_t n) noexcept { return static_cast<std::size_t>(next() % n); }
};

struct Unit {
    double value{0.0};   // share of "present" claims
    bool truth{false};
};

// Unweighted balanced accuracy of the units given a truth assignment
double balancedAccuracy(const std::vector<double>& values, const std::vector<bool>& truth) noexcept {
    double pos = 0.0;
    double neg = 0.0;
    std::size_t np = 0;
    std::size_t nn = 0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (truth[i]) {
            pos += values[i];
            ++np;
        } else {
            neg += 1.0 - values[i];
            ++nn;
        }
    }
    if (np == 0 || nn == 0) return std::numeric_limits<double>::quiet_NaN();
    return 0.5 * (pos / static_cast<double>(np) + neg / static_cast<double>(nn));
}

// FNV-1a of the role name: a portable per-role stream offset (std::hash is implementation-defined)
std::uint64_t roleKey(const std::string& role) noexcept {
    std::uint64_t h = 0xcbf29ce484222325ULL;
    for (const unsigned char c : role) {
        h ^= c;
        h *= 0x100000001b3ULL;
    }
    return h;
}

void shuffle(std::vector<bool>& v, SplitMix64& rng) {
    for (std::size_t i = v.size(); i > 1; --i) {
        const std::size_t j = rng.below(i);
        const bool tmp = v[i - 1];
        v[i - 1] = v[j];
        v[j] = tmp;
    }
}

} // namespace

std::string t3SuperGroup(int phrase) {
    if (phrase < 0 || phrase > 23) return {};
    static constexpr std::array<const char*, 8> kForms{"S", "SP", "V", "SP", "S", "F", "V", "C"};
    const char* form = (phrase == 23) ? "Z" : kForms[static_cast<std::size_t>(phrase % 8)];
    return std::string(phrase >= 8 && phrase < 16 ? "B:" : "AA:") + form;
}

double presenceV2Binomial(std::size_t n, std::size_t k) noexcept {
    if (k > n) return 0.0;
    k = std::min(k, n - k);
    double r = 1.0;
    for (std::size_t i = 1; i <= k; ++i) r = r * static_cast<double>(n - k + i) / static_cast<double>(i);
    return std::round(r);
}

PresenceStatsV2 computePresenceStatsV2(const std::vector<PresenceUnitObservation>& observations, std::uint64_t seed,
                                       std::size_t permutations) {
    PresenceStatsV2 out;
    out.seed = seed;
    out.permutations = permutations;

    // Collapse: (role) -> (super-group, truth) -> (claims present, observations, negative kinds)
    struct Acc {
        std::size_t present{0};
        std::size_t total{0};
        std::set<std::string> negativeKinds{};
    };
    std::map<std::string, std::map<std::pair<std::string, bool>, Acc>> byRole;
    for (const auto& o : observations) {
        Acc& a = byRole[o.role][{o.superGroup, o.truthPresent}];
        a.present += o.claimedPresent ? 1 : 0;
        ++a.total;
        if (!o.truthPresent) a.negativeKinds.insert(o.negativeKind);
    }

    std::map<std::string, std::vector<Unit>> units;
    for (const auto& [role, cells] : byRole) {
        RoleUnitTest t;
        auto& us = units[role];
        for (const auto& [key, a] : cells) {
            t.observations += a.total;
            us.push_back({static_cast<double>(a.present) / static_cast<double>(a.total), key.second});
            if (key.second) {
                ++t.positiveUnits;
            } else {
                ++t.negativeUnits;
                if (a.negativeKinds.contains("natural")) {
                    ++t.negativeUnitsWithNatural;
                } else {
                    ++t.negativeUnitsRemovalOnly;
                }
            }
        }
        const std::size_t n = us.size();
        t.distinctAssignments = presenceV2Binomial(n, t.positiveUnits);
        if (t.positiveUnits < kPresenceV2MinUnitsPerClass || t.negativeUnits < kPresenceV2MinUnitsPerClass) {
            t.status = "INSUFFICIENT_DATA";
            out.perRole[role] = t;
            continue;
        }
        std::vector<double> values;
        std::vector<bool> truth;
        for (const auto& u : us) {
            values.push_back(u.value);
            truth.push_back(u.truth);
        }
        t.balancedAccuracy = balancedAccuracy(values, truth);
        if (t.distinctAssignments < kPresenceV2ExactLimit) {
            // Exact: every choice of the positive units (the observed one included)
            t.exact = true;
            std::vector<bool> mask(n, false);
            std::fill(mask.begin(), mask.begin() + static_cast<std::ptrdiff_t>(t.positiveUnits), true);
            std::sort(mask.begin(), mask.end());
            std::size_t ge = 0;
            std::size_t count = 0;
            do {
                ++count;
                if (balancedAccuracy(values, mask) >= t.balancedAccuracy - kTieEpsilon) ++ge;
            } while (std::next_permutation(mask.begin(), mask.end()));
            t.permutations = count;
            t.pValue = static_cast<double>(ge) / static_cast<double>(count);
            t.pMinAchievable = 1.0 / static_cast<double>(count);
        } else {
            SplitMix64 rng{seed ^ roleKey(role)};
            std::vector<bool> perm = truth;
            std::size_t ge = 0;
            for (std::size_t b = 0; b < permutations; ++b) {
                shuffle(perm, rng);
                if (balancedAccuracy(values, perm) >= t.balancedAccuracy - kTieEpsilon) ++ge;
            }
            t.permutations = permutations;
            t.pValue = (1.0 + static_cast<double>(ge)) / (1.0 + static_cast<double>(permutations));
            t.pMinAchievable = 1.0 / (1.0 + static_cast<double>(permutations));
        }
        t.status = "MEASURED";
        out.perRole[role] = t;
    }

    // Global: mean BA_u over the MEASURED roles, independent per-role permutations
    std::vector<std::string> measured;
    for (const auto& [role, t] : out.perRole) {
        if (t.status == "MEASURED") measured.push_back(role);
    }
    out.globalRoles = measured.size();
    if (measured.empty()) {
        out.globalStatus = out.perRole.empty() ? "NOT_RUN" : "INSUFFICIENT_DATA";
        return out;
    }
    double observed = 0.0;
    for (const auto& r : measured) observed += out.perRole[r].balancedAccuracy;
    observed /= static_cast<double>(measured.size());
    SplitMix64 rng{seed ^ 0xC0FFEE0DDF00DULL};
    std::map<std::string, std::vector<double>> values;
    std::map<std::string, std::vector<bool>> perms;
    for (const auto& r : measured) {
        for (const auto& u : units[r]) {
            values[r].push_back(u.value);
            perms[r].push_back(u.truth);
        }
    }
    std::size_t ge = 0;
    for (std::size_t b = 0; b < permutations; ++b) {
        double sum = 0.0;
        for (const auto& r : measured) {
            shuffle(perms[r], rng);
            sum += balancedAccuracy(values[r], perms[r]);
        }
        if (sum / static_cast<double>(measured.size()) >= observed - kTieEpsilon) ++ge;
    }
    out.globalStatus = "MEASURED";
    out.globalBalancedAccuracy = observed;
    out.globalPValue = (1.0 + static_cast<double>(ge)) / (1.0 + static_cast<double>(permutations));
    return out;
}

} // namespace cymatica::cacp
