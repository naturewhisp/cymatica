// M3.5, step 4: the levels of D-M3-10, wave by wave. Uses the search of tools/escape_routes as it is.
#include "level_play.h"
#include "pattern_catalog.h"
#include "play_record.h"
#include "player.h"
#include "playtest.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#define private public
#define main escapeRoutesMain
#include "escape_routes.cpp"
#undef main
#undef private

struct Count { int free{0}, foot{0}, ready{0}, used{0}; };
static Count countAt(const Search& s, int k) {
    Count c;
    for (std::size_t i = 0; i < kCells; ++i) {
        if (!s.free_[static_cast<std::size_t>(k)][i]) continue;
        ++c.free;
        c.foot += s.foot_[static_cast<std::size_t>(k)][i] == 0;
        c.ready += s.wait_[static_cast<std::size_t>(k)][i] < 0;
        c.used += s.wait_[static_cast<std::size_t>(k)][i] < kFullWait - kDashSteps;
    }
    return c;
}
int main(int argc, char** argv) {
    const std::string data = std::string(CYMATICA_SOURCE_DIR) + "/data";
    const auto loaded = generation::loadPatternCatalog(data + "/patterns");
    std::string why;
    const auto test = session::loadPlaytest(data + "/playtest/d_m3_10.json", why);
    if (!loaded.ok() || !test || argc < 2) return 2;
    core::InputTrace script; script.closed = true; script.closedAtTick = 1;
    const session::LevelConfig config{.seed = std::stoull(argv[1]), .mapping = generation::MappingMode::Structural, .walls = {}, .playtest = test->key};
    const auto play = std::make_unique<session::LevelPlay>(config, loaded.catalog, script);
    const std::uint64_t end = core::frameToTick(play->level().endFrame());
    play->stepTo(end - 1);
    const auto v = play->level().validity();
    std::printf("LEVEL %s: %.2f s, validity: %s\n", argv[1], secondsOf(end), v.summary.c_str());
    Hazards hazards;
    struct Wave { std::string id; int n{0}; std::uint64_t end{0}; core::HazardShape shape{}; float radial{0}; };
    std::map<std::tuple<std::uint64_t, std::uint64_t, std::string>, Wave> waves;
    for (const auto& slot : play->level().slots()) {
        std::printf("SLOT %u phrase %u first %.2f end %.2f %s\n", slot.slotIndex, slot.phrase, secondsOf(slot.firstTick), secondsOf(slot.endTick), slot.hazards.empty() ? "pause" : slot.decision.patternId.c_str());
        for (const auto& h : slot.hazards) {
            hazards.emplace(h.eventId, h);
            auto& w = waves[{h.timing.telegraphTick(), h.timing.activationTick(), slot.decision.patternId}];
            ++w.n; w.end = std::max(w.end, h.timing.endTick()); w.shape = h.body.shape; w.radial = h.motion.radialVelocity;
        }
    }
    if (argc > 2 && std::string_view(argv[2]) == "--waves") {
        for (const auto& [key, w] : waves) std::printf("WAVE %-16s telegraph %.2f lit %.2f end %.2f n %d shape %d radial %.2f\n", std::get<2>(key).c_str(), secondsOf(std::get<0>(key)), secondsOf(std::get<1>(key)), secondsOf(w.end), w.n, static_cast<int>(w.shape), w.radial);
        return 0;
    }
    if (argc > 2 && std::string_view(argv[2]) == "--kick") { // waves that light up on a note of the kick (Pulso), within one tick
        std::vector<std::uint64_t> kicks;
        for (const auto& phrase : play->level().music().intentsPerPhrase) for (const auto& e : phrase) if (e.role == audio::MusicRole::Pulso) kicks.push_back(e.sampleFrame);
        std::sort(kicks.begin(), kicks.end());
        std::map<std::string, std::pair<int, int>> tally;
        for (const auto& [key, w] : waves) {
            const std::uint64_t frame = std::get<1>(key) * 400;
            std::uint64_t best = UINT64_MAX;
            for (const auto k : kicks) best = std::min(best, k > frame ? k - frame : frame - k);
            auto& t = tally[std::get<2>(key)];
            ++t.second; t.first += best <= 400;
        }
        std::printf("KICKS %zu\n", kicks.size());
        for (const auto& [id, t] : tally) std::printf("KICK %-16s %d of %d waves\n", id.c_str(), t.first, t.second);
        return 0;
    }
    if (argc > 4 && std::string_view(argv[2]) == "--fine") { // on foot only, on a grid of 1 u, from the second argv[4] back to argv[3]
        constexpr int half = 380, side = 2 * half + 1, reach = 8;
        const auto pos = [](int i) { return static_cast<float>(i - half); };
        std::vector<Move> walks;
        for (int y = -reach; y <= reach; ++y) for (int x = -reach; x <= reach; ++x) if (x * x + y * y <= reach * reach) walks.push_back({x, y});
        std::sort(walks.begin(), walks.end(), [](Move a, Move b) { return a.first * a.first + a.second * a.second > b.first * b.first + b.second * b.second; });
        std::vector<char> next(static_cast<std::size_t>(side) * side, 1), now = next, free = next;
        double worst = 0; int worstAt = 0;
        const int from = static_cast<int>(std::stod(argv[3]) * 30);
        for (int k = static_cast<int>(std::stod(argv[4]) * 30); k >= from; --k) {
            const auto tick = static_cast<std::uint64_t>(k) * kStep;
            std::vector<const core::PlannedHazard*> active;
            for (const auto& [id, h] : hazards) if (h.timing.activationTick() < tick + kStep && h.timing.endTick() > tick) active.push_back(&h);
            const auto idx = [&](int x, int y) { return static_cast<std::size_t>(y) * side + static_cast<std::size_t>(x); };
            inParallel(side, [&](int y) { for (int x = 0; x < side; ++x) { bool hit = false; for (const auto* h : active) for (int t = 0; t < kStep && !hit; ++t) hit = touches(pos(x), pos(y), pos(x), pos(y), *h, tick + static_cast<std::uint64_t>(t)); free[idx(x, y)] = !hit; } });
            inParallel(side, [&](int y) { for (int x = 0; x < side; ++x) { now[idx(x, y)] = free[idx(x, y)] && std::any_of(walks.begin(), walks.end(), [&](Move m) { const int tx = x + m.first, ty = y + m.second; return tx >= 0 && ty >= 0 && tx < side && ty < side && next[idx(tx, ty)] && free[idx(tx, ty)]; }); } });
            int nFree = 0, nLost = 0;
            for (std::size_t i = 0; i < free.size(); ++i) { nFree += free[i]; nLost += free[i] && !now[i]; }
            const double share = 100.0 * nLost / nFree;
            if (share > worst) { worst = share; worstAt = k; }
            std::swap(now, next);
        }
        std::printf("FINE 1 u, %s-%s s: worst lost on foot %.1f%% at %.2f s\n", argv[3], argv[4], worst, secondsOfStep(worstAt));
        return 0;
    }
    const Search s(hazards, end);
    for (const auto& [key, w] : waves) {
        const int k0 = static_cast<int>((std::get<0>(key) + kStep - 1) / kStep), k1 = static_cast<int>(std::get<1>(key) / kStep), k2 = std::min(s.steps() - 1, static_cast<int>(w.end / kStep));
        const Count a = countAt(s, k0);
        double worst = 0; int at = k0, ready = 0, readyAt = 0;
        for (int k = k0; k <= k2; ++k) { const Count c = countAt(s, k); if (!c.free) continue; const double p = 100.0 * c.foot / c.free; if (p > worst) { worst = p; at = k; } if (c.ready > ready) { ready = c.ready; readyAt = k; } }
        const Count b = countAt(s, k1);
        std::printf("WAVE %-16s telegraph %.2f lit %.2f end %.2f n %d shape %d radial %.2f | lost on foot: at the telegraph %d of %d (%.2f%%), when lit %.2f%%, worst %.2f%% at %.2f | dash ready: worst %d places (%.2f)\n",
                    std::get<2>(key).c_str(), secondsOf(std::get<0>(key)), secondsOf(std::get<1>(key)), secondsOf(w.end), w.n, static_cast<int>(w.shape), w.radial, a.foot, a.free, 100.0 * a.foot / std::max(1, a.free),
                    100.0 * b.foot / std::max(1, b.free), worst, secondsOfStep(at), ready, secondsOfStep(readyAt));
    }
    for (int i = 2; i + 1 < argc; i += 2) { // windows, in seconds
        std::printf("WINDOW %s-%s\n", argv[i], argv[i + 1]);
        for (int k = static_cast<int>(std::stod(argv[i]) * 30); k <= static_cast<int>(std::stod(argv[i + 1]) * 30); k += 3) {
            const Count c = countAt(s, k);
            std::printf("  %.2f s: free %d, lost on foot %d (%.1f%%), with the dash ready %d, dash just used %.1f%%\n", secondsOfStep(k), c.free, c.foot, 100.0 * c.foot / std::max(1, c.free), c.ready, 100.0 * c.used / std::max(1, c.free));
        }
    }
}
