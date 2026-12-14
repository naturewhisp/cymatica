#include "chladni.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>
#include <tuple>

namespace cymatica::generation {

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kEdge = static_cast<double>(core::kArenaInnerEdgeU);
constexpr int kLattice = 49;            // points per side; odd, so the axes of symmetry are on it
constexpr double kPeak = 0.8;           // weaker maxima are not worth a bar
constexpr double kMaxHalfLength = 96.0; // u
constexpr double kGrowth = 4.0;         // u
constexpr double kQuantum = 65'536.0;   // the search compares integers, so ties by symmetry are exact

double normalized(double world) noexcept { return world / static_cast<double>(core::kArenaSizeU) + 0.5; }

// Half length of the longest bar centred in (x, y) along (ux, uy), up to kMaxHalfLength.
double longestBar(core::ChladniFigure figure, double sign, double x, double y, double ux, double uy,
                  double halfThickness) noexcept {
    double half = 0.0;
    while (half + kGrowth <= kMaxHalfLength) {
        for (const double along : {half + kGrowth, -half - kGrowth}) {
            for (const double across : {-halfThickness, 0.0, halfThickness}) {
                const double px = x + ux * along - uy * across;
                const double py = y + uy * along + ux * across;
                if (std::abs(px) > kEdge || std::abs(py) > kEdge) return half;
                if (sign * chladniField(figure, px, py) < kAntinodeFloor) return half;
            }
        }
        half += kGrowth;
    }
    return half;
}

} // namespace

double chladniField(core::ChladniFigure figure, double worldX, double worldY) noexcept {
    const double x = normalized(worldX) * kPi;
    const double y = normalized(worldY) * kPi;
    const double n = figure.n;
    const double m = figure.m;
    return std::cos(n * x) * std::cos(m * y) - std::cos(m * x) * std::cos(n * y);
}

AntinodeBars antinodeBars(core::ChladniFigure figure, bool positive, double halfThickness) {
    AntinodeBars result;
    if (!figure.valid()) return result;
    const double sign = positive ? 1.0 : -1.0;
    // The centre of a bar keeps its thickness away from the border, with a little slack for rounding.
    const double reach = kEdge - halfThickness - 0.5;
    const auto at = [reach](int i) { return -reach + 2.0 * reach * i / (kLattice - 1); };

    std::array<std::int64_t, static_cast<std::size_t>(kLattice) * kLattice> field{}; // no memory is taken: it runs in game
    const auto cell = [&field](int i, int j) -> std::int64_t& {
        return field[static_cast<std::size_t>(j) * kLattice + static_cast<std::size_t>(i)];
    };
    std::array<double, kLattice> cosN{};
    std::array<double, kLattice> cosM{};
    for (int i = 0; i < kLattice; ++i) {
        cosN[static_cast<std::size_t>(i)] = std::cos(figure.n * kPi * normalized(at(i)));
        cosM[static_cast<std::size_t>(i)] = std::cos(figure.m * kPi * normalized(at(i)));
    }
    for (int j = 0; j < kLattice; ++j) {
        for (int i = 0; i < kLattice; ++i) {
            const auto a = static_cast<std::size_t>(i);
            const auto b = static_cast<std::size_t>(j);
            cell(i, j) = std::llround(sign * (cosN[a] * cosM[b] - cosM[a] * cosN[b]) * kQuantum);
        }
    }

    const auto isPeak = [&cell](int i, int j) {
        for (int dj = -1; dj <= 1; ++dj) {
            for (int di = -1; di <= 1; ++di) {
                const int a = i + di;
                const int b = j + dj;
                if ((di == 0 && dj == 0) || a < 0 || b < 0 || a >= kLattice || b >= kLattice) continue;
                const bool earlier = dj < 0 || (dj == 0 && di < 0); // the first of a flat top wins
                if (cell(a, b) > cell(i, j) || (earlier && cell(a, b) == cell(i, j))) return false;
            }
        }
        return true;
    };
    struct Peak {
        std::int64_t value;
        int i;
        int j;
    };
    // Two peaks never touch, so there is at most one every two points of the lattice.
    std::array<Peak, static_cast<std::size_t>((kLattice + 1) / 2) * ((kLattice + 1) / 2)> peaks;
    std::size_t peakCount = 0;
    const std::int64_t threshold = std::llround(kPeak * kQuantum);
    for (int j = 0; j < kLattice; ++j) {
        for (int i = 0; i < kLattice; ++i) {
            if (cell(i, j) >= threshold && isPeak(i, j)) peaks[peakCount++] = {cell(i, j), i, j};
        }
    }
    const std::span found(peaks.data(), peakCount);
    std::sort(found.begin(), found.end(), [](const Peak& a, const Peak& b) {
        return std::tie(b.value, a.j, a.i) < std::tie(a.value, b.j, b.i);
    });

    for (const Peak& p : found) {
        AntinodeBar best{.x = at(p.i), .y = at(p.j)};
        for (const double angle : {0.0, kPi / 2.0, kPi / 4.0, 3.0 * kPi / 4.0}) { // of equal lengths, along an axis
            const double half =
                longestBar(figure, sign, best.x, best.y, std::cos(angle), std::sin(angle), halfThickness);
            if (half > best.halfLength) {
                best.halfLength = half;
                best.angle = angle;
            }
        }
        if (best.halfLength < 2.0 * halfThickness) continue; // too stubby to read as a bar
        if (result.count == kMaxAntinodeBars) {
            result.overflow = true;
            break;
        }
        result.bars[result.count++] = best;
    }
    return result;
}

} // namespace cymatica::generation
