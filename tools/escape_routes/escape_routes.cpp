// Can a level be crossed without hits, on foot or with the dash? When did a recorded player lose the last way out?
// Grid of 2 u, steps of 4 ticks, the collisions of the game, search backwards from the end of the level. README.md
// says what the answers are worth.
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
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace cymatica;

namespace {

constexpr auto kProfile = gameplay::kPlayerProfileV1;
constexpr int kHalf = 190, kSide = 2 * kHalf + 1; // cells, from -centreLimit to +centreLimit
constexpr std::size_t kCells = static_cast<std::size_t>(kSide) * kSide;
constexpr float kCell = 2.0f;
constexpr int kStep = 4;        // ticks
constexpr int kWalkCells = 4;   // in one step
constexpr int kDashCells = 48;
constexpr int kFullWait = 15;   // steps from the start of a dash to the next one
constexpr int kDashSteps = 2;   // 6 ticks untouchable and 2 standing
constexpr unsigned kThreads = 12;
constexpr std::size_t kMaxFine = 24; // starts of the fine search
constexpr long long kMaxVisited = 3'000'000;
static_assert(kHalf * kCell == kProfile.centreLimit);
static_assert(kWalkCells * kCell == kStep * kProfile.maxSpeedPerTick);
static_assert(kDashCells * kCell == kProfile.dashDistance);
static_assert(kFullWait * kStep == kProfile.dashCooldownTicks);
static_assert(kDashSteps * kStep >= kProfile.dashTicks);

using Hazards = std::map<std::uint64_t, core::PlannedHazard>;
using Move = std::pair<int, int>;

float posOf(int i) { return static_cast<float>(i - kHalf) * kCell; }
int cellOf(float v) { return std::clamp(static_cast<int>(std::lround(v / kCell)) + kHalf, 0, kSide - 1); }
std::size_t at(int x, int y) { return static_cast<std::size_t>(y) * kSide + static_cast<std::size_t>(x); }
bool inside(int x, int y) { return x >= 0 && y >= 0 && x < kSide && y < kSide; }
double secondsOf(std::uint64_t tick) { return static_cast<double>(tick) / core::kSimulationHz; }
double secondsOfStep(int k) { return secondsOf(static_cast<std::uint64_t>(k) * kStep); }

bool touches(float x0, float y0, float x1, float y1, const core::PlannedHazard& h, std::uint64_t tick) {
    gameplay::PlayerStep step;
    step.fromX = x0;
    step.fromY = y0;
    gameplay::PlayerState after;
    after.x = x1;
    after.y = y1;
    return gameplay::touchesPlayer(kProfile, step, after, h, tick);
}

template <typename Body> void inParallel(int count, const Body& body) {
    std::vector<std::thread> team;
    for (unsigned w = 0; w < kThreads; ++w) {
        team.emplace_back([&, w] {
            for (int i = static_cast<int>(w); i < count; i += static_cast<int>(kThreads)) body(i);
        });
    }
    for (auto& t : team) t.join();
}

// As stepPlayer: walking slides on the border, a dash stops where it meets it.
Move dashFrom(int x, int y, Move leap) {
    double t = 1.0;
    const auto limit = [&](int from, int by) {
        if (by > 0) t = std::min(t, static_cast<double>(kSide - 1 - from) / by);
        if (by < 0) t = std::min(t, static_cast<double>(from) / -by);
    };
    limit(x, leap.first);
    limit(y, leap.second);
    return {std::clamp(x + static_cast<int>(std::lround(t * leap.first)), 0, kSide - 1),
            std::clamp(y + static_cast<int>(std::lround(t * leap.second)), 0, kSide - 1)};
}

struct Worst {
    double share{0.0};
    int step{0};
    void see(int lost, int free, int k) {
        const double s = static_cast<double>(lost) / free;
        if (s > share) {
            share = s;
            step = k;
        }
    }
};

class Search {
public:
    Search(const Hazards& hazards, std::uint64_t endTick) : hazards_(hazards), steps_(static_cast<int>((endTick + kStep - 1) / kStep)) {
        for (int y = -kWalkCells; y <= kWalkCells; ++y) {
            for (int x = -kWalkCells; x <= kWalkCells; ++x) {
                if (x * x + y * y <= kWalkCells * kWalkCells) walks_.push_back({x, y});
            }
        }
        for (int d = 0; d < 32; ++d) {
            const double angle = d * 6.283185307179586 / 32;
            leaps_.push_back({static_cast<int>(std::lround(kDashCells * std::cos(angle))), static_cast<int>(std::lround(kDashCells * std::sin(angle)))});
        }
        findFree();
        findOnFoot();
        findWithDash();
    }

    [[nodiscard]] int steps() const { return steps_; }
    [[nodiscard]] bool startOnFoot() const { return foot_[0][at(kHalf, kHalf)] != 0; }
    [[nodiscard]] bool startWithDash() const { return wait_[0][at(kHalf, kHalf)] >= 0; }

    // '+' a way out on foot, 'd' with the dash as it is, 'w' only if the dash were ready, 'x' none.
    [[nodiscard]] char stateAt(std::uint64_t tick, float x, float y, int stepsToDash) const {
        const auto k = static_cast<std::size_t>(std::min<std::uint64_t>(tick / kStep, static_cast<std::uint64_t>(steps_)));
        bool foot = false, dash = false, ready = false;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const std::size_t c = at(std::clamp(cellOf(x) + dx, 0, kSide - 1), std::clamp(cellOf(y) + dy, 0, kSide - 1));
                foot |= foot_[k][c] != 0;
                dash |= wait_[k][c] >= stepsToDash;
                ready |= wait_[k][c] >= 0;
            }
        }
        return foot ? '+' : dash ? 'd' : ready ? 'w' : 'x';
    }

    void printLost() const {
        Worst foot, ready, used;
        int stepsLost = 0, firstLost = -1, lastLost = -1;
        for (int k = 0; k < steps_; ++k) {
            const auto ks = static_cast<std::size_t>(k);
            int free = 0, lostFoot = 0, lostReady = 0, lostUsed = 0;
            for (std::size_t c = 0; c < kCells; ++c) {
                if (!free_[ks][c]) continue;
                ++free;
                lostFoot += foot_[ks][c] == 0;
                lostReady += wait_[ks][c] < 0;
                lostUsed += wait_[ks][c] < kFullWait - kDashSteps;
            }
            if (free == 0) {
                std::printf("   no free place at all at %.2f s\n", secondsOfStep(k));
                continue;
            }
            foot.see(lostFoot, free, k);
            ready.see(lostReady, free, k);
            used.see(lostUsed, free, k);
            if (lostReady > 0) {
                ++stepsLost;
                if (firstLost < 0) firstLost = k;
                lastLost = k;
            }
        }
        std::printf("   free places already lost, worst instant: on foot %.1f%% (%.2f s); dash ready %.3f%% (%.2f s); dash just used %.1f%% (%.2f s)\n",
                    100 * foot.share, secondsOfStep(foot.step), 100 * ready.share, secondsOfStep(ready.step), 100 * used.share, secondsOfStep(used.step));
        if (stepsLost > 0) {
            std::printf("   CLOSED EVEN WITH THE DASH READY somewhere for %.2f s in all, between %.2f and %.2f s\n", secondsOfStep(stepsLost),
                        secondsOfStep(firstLost), secondsOfStep(lastLost + 1));
        }
        anyClosed_ = stepsLost > 0;
    }
    [[nodiscard]] bool anyClosed() const { return anyClosed_; }

    // From the centre at `tick`, with the movement of the game and the dash ready: is there a way to the end?
    [[nodiscard]] bool playedFrom(std::uint64_t tick) const {
        Memory memory;
        return escape(tick, 0.0f, 0.0f, memory) >= 0;
    }

    // How long the signal leaves to act. Somebody stands on a place, a threat announces itself and, if nobody moves, hits
    // there: seconds from its telegraph to the last step with a way out, on foot and with the dash ready. Below 0 the place
    // was lost before the signal. One place each 16 u; only who was already there, unhurt, when the telegraph began.
    void printReaction() const {
        constexpr int kEvery = 8;
        std::vector<double> foot, dash, hit;
        for (int y = kHalf % kEvery; y < kSide; y += kEvery) {
            for (int x = kHalf % kEvery; x < kSide; x += kEvery) {
                int since = 0;
                for (int k = 0; k < steps_; ++k) {
                    const auto ks = static_cast<std::size_t>(k);
                    if (free_[ks][at(x, y)]) continue;
                    if (k > since) { // free in [since, k), hit in k
                        std::uint64_t onset = 0, first = UINT64_MAX;
                        for (const auto* h : activeIn(k)) {
                            for (int t = 0; t < kStep; ++t) {
                                const std::uint64_t tick = static_cast<std::uint64_t>(k) * kStep + static_cast<std::uint64_t>(t);
                                if (tick >= first || !touches(posOf(x), posOf(y), posOf(x), posOf(y), *h, tick)) continue;
                                first = tick;
                                onset = h->timing.telegraphTick();
                            }
                        }
                        if (onset >= static_cast<std::uint64_t>(since) * kStep) {
                            const auto last = [&](const auto& open) {
                                int j = k - 1;
                                while (j >= since && !open(static_cast<std::size_t>(j))) --j;
                                return secondsOfStep(j) - secondsOf(onset);
                            };
                            foot.push_back(last([&](std::size_t j) { return foot_[j][at(x, y)] != 0; }));
                            dash.push_back(last([&](std::size_t j) { return wait_[j][at(x, y)] >= 0; }));
                            hit.push_back(secondsOf(first) - secondsOf(onset));
                        }
                    }
                    since = k + 1;
                }
            }
        }
        const auto line = [](const char* name, std::vector<double>& v) {
            if (v.empty()) return;
            std::sort(v.begin(), v.end());
            const auto q = [&](double p) { return v[static_cast<std::size_t>(p * static_cast<double>(v.size() - 1))]; };
            std::printf("   REACTION %s: n %zu, min %.2f, 1%% %.2f, 5%% %.2f, median %.2f s; share below", name, v.size(), v.front(), q(0.01), q(0.05), q(0.5));
            for (const double limit : {0.0, 0.25, 0.35, 0.5, 0.6, 0.7, 0.8, 1.0}) {
                std::printf(" %.2f: %.2f%%", limit, 100.0 * static_cast<double>(std::lower_bound(v.begin(), v.end(), limit - 1e-9) - v.begin()) / static_cast<double>(v.size()));
            }
            std::printf("\n");
        };
        line("signal to hit", hit);
        line("signal to last way out on foot", foot);
        line("signal to last way out, dash ready", dash);
    }

    // One route on foot from the centre to the end, every move checked by sweeping it: the grid alone is not enough.
    [[nodiscard]] bool walkRoute() const {
        struct Node {
            int k;
            std::size_t cell;
        };
        std::vector<std::vector<bool>> seen(static_cast<std::size_t>(steps_) + 1, std::vector<bool>(kCells));
        std::vector<Node> stack;
        if (startOnFoot()) stack.push_back({0, at(kHalf, kHalf)});
        long long visited = 0;
        int deepest = 0;
        bool arrived = false;
        std::vector<std::pair<double, std::size_t>> next;
        while (!stack.empty() && visited < kMaxVisited) {
            const Node n = stack.back();
            stack.pop_back();
            const auto k = static_cast<std::size_t>(n.k);
            if (seen[k][n.cell]) continue;
            seen[k][n.cell] = true;
            ++visited;
            deepest = std::max(deepest, n.k);
            if (n.k == steps_) {
                arrived = true;
                break;
            }
            const int x = static_cast<int>(n.cell % kSide), y = static_cast<int>(n.cell / kSide);
            next.clear();
            for (const auto& [dx, dy] : walks_) {
                const int tx = x + dx, ty = y + dy;
                if (!inside(tx, ty) || !foot_[k + 1][at(tx, ty)] || seen[k + 1][at(tx, ty)] || !clear(n.k, x, y, tx, ty)) continue;
                next.push_back({std::hypot(posOf(tx), posOf(ty)) + 0.01 * std::hypot(dx, dy), at(tx, ty)});
            }
            std::sort(next.rbegin(), next.rend());
            for (const auto& [cost, cell] : next) stack.push_back({n.k + 1, cell});
        }
        std::printf("   route on foot, every move swept: %s (%lld places tried, reached %.2f s of %.2f)\n",
                    arrived ? "yes, 0 hits, no dash" : visited >= kMaxVisited ? "NOT FOUND, search given up" : "NONE", visited, secondsOfStep(deepest),
                    secondsOfStep(steps_));
        return arrived;
    }

    // What the grid calls closed, tried again with the movement of the game (stepPlayer), tick by tick: around every such
    // place, each 0.5 u and in every tick near it, a dash in 256 directions, now or after a short walk, then a route to
    // the end, with other dashes when they are back. Finding none proves nothing; finding one is a real way out. Returns the starts left without one.
    [[nodiscard]] int verifyClosed() const {
        std::map<std::uint64_t, std::vector<std::pair<float, float>>> starts;
        int places = 0;
        for (int k = 0; k < steps_; ++k) {
            const auto ks = static_cast<std::size_t>(k);
            for (std::size_t c = 0; c < kCells; ++c) {
                if (!free_[ks][c] || wait_[ks][c] >= 0) continue;
                ++places;
                const float x = posOf(static_cast<int>(c % kSide)), y = posOf(static_cast<int>(c / kSide));
                std::printf("   closed for the grid: %.2f s, place (%.0f, %.0f)\n", secondsOfStep(k), x, y);
                const auto first = static_cast<std::uint64_t>(k) * kStep;
                for (std::uint64_t tick = first - std::min<std::uint64_t>(first, kStep); tick < first + 2 * kStep; ++tick) {
                    for (int dy = -4; dy <= 4; ++dy) {
                        for (int dx = -4; dx <= 4; ++dx) {
                            const std::pair p{x + 0.5f * static_cast<float>(dx), y + 0.5f * static_cast<float>(dy)};
                            if (std::max(std::abs(p.first), std::abs(p.second)) > kProfile.centreLimit) continue;
                            starts[tick].push_back(p);
                        }
                    }
                }
            }
        }
        if (places == 0) return 0;
        struct Start {
            std::uint64_t tick;
            float x, y;
            int delay;
        };
        std::vector<Start> all;
        int hitAlready = 0;
        for (auto& [tick, list] : starts) {
            std::sort(list.begin(), list.end());
            list.erase(std::unique(list.begin(), list.end()), list.end());
            for (const auto& [x, y] : list) {
                // Who stood there one tick ago and was touched is hit already: nothing to escape from.
                if (tick > 0 && touchedAt(x, y, x, y, tick - 1)) ++hitAlready;
                else all.push_back({tick, x, y, -1});
            }
        }
        inParallel(static_cast<int>(kThreads), [&](int w) {
            Memory memory;
            for (std::size_t i = static_cast<std::size_t>(w); i < all.size(); i += kThreads) all[i].delay = escape(all[i].tick, all[i].x, all[i].y, memory);
        });
        const int tried = static_cast<int>(all.size());
        int now = 0, later = 0, none = 0;
        std::vector<Start> left, open;
        for (const Start& start : all) {
            if (start.delay == 0) ++now;
            else if (start.delay > 0) ++later;
            if (start.delay >= 0) open.push_back(start);
            else {
                ++none;
                left.push_back(start);
            }
        }
        // All of these, unless they are many: then as many as fit, evenly spread.
        const std::size_t every = std::max<std::size_t>(1, left.size() / kMaxFine);
        std::vector<Fine> fine(std::min(left.size(), kMaxFine));
        // Beside them, a few starts with a known way out: the fine search must find it too.
        std::vector<Fine> control(left.empty() ? 0 : std::min<std::size_t>(open.size(), 12));
        const std::size_t apart = std::max<std::size_t>(1, open.size() / std::max<std::size_t>(1, control.size()));
        std::atomic<int> nextOne{0};
        inParallel(static_cast<int>(kThreads), [&](int) {
            Memory memory;
            for (auto i = static_cast<std::size_t>(nextOne++); i < fine.size() + control.size(); i = static_cast<std::size_t>(nextOne++)) {
                if (i >= fine.size()) {
                    const Start& known = open[(i - fine.size()) * apart];
                    control[i - fine.size()] = fineEscape(known.tick, known.x, known.y, memory);
                    continue;
                }
                fine[i] = fineEscape(left[i * every].tick, left[i * every].x, left[i * every].y, memory);
            }
        });
        std::printf("   fine search on %zu starts with a known way out: found in %td\n", control.size(),
                    std::count_if(control.begin(), control.end(), [](const Fine& f) { return f.answer == 'y'; }));
        for (std::size_t i = 0; i < fine.size(); ++i) {
            const Start& start = left[i * every];
            std::printf("   fine search, tick %llu (%.1f, %.1f): %s (dash at %llu, tick %llu)\n", static_cast<unsigned long long>(start.tick), start.x, start.y,
                        fine[i].answer == 'y' ? "way out" : fine[i].answer == 'n' ? "CLOSED" : "undecided", static_cast<unsigned long long>(fine[i].dashAt),
                        static_cast<unsigned long long>(fine[i].until));
        }
        std::printf("   with the movement of the game: %d starts (%d more already hit); way out with a dash at once %d, after a short walk %d, none found %d\n", tried,
                    hitAlready, now, later, none);
        return none;
    }

private:
    [[nodiscard]] bool touchedAt(float x0, float y0, float x1, float y1, std::uint64_t tick) const {
        const auto k = static_cast<int>(tick / kStep);
        for (const auto* h : activeIn(k)) {
            if (touches(x0, y0, x1, y1, *h, tick)) return true;
        }
        return false;
    }

    // One tick of the game. False when it is a hit.
    [[nodiscard]] bool tickOf(gameplay::PlayerState& s, std::uint64_t tick, double vx, double vy, bool dash) const {
        core::PlayerCommand c{.tick = tick};
        c.moveX = static_cast<decltype(c.moveX)>(std::lround(vx * core::kAxisMax));
        c.moveY = static_cast<decltype(c.moveY)>(std::lround(vy * core::kAxisMax));
        c.dashPressed = dash;
        const auto step = gameplay::stepPlayer(kProfile, s, c, {});
        return step.invulnerable || !touchedAt(step.fromX, step.fromY, s.x, s.y, tick);
    }

    // Walks to a point, arriving at `until`.
    [[nodiscard]] bool walkTo(gameplay::PlayerState& s, std::uint64_t tick, std::uint64_t until, float x, float y) const {
        for (; tick < until; ++tick) {
            const double left = static_cast<double>(until - tick) * kProfile.maxSpeedPerTick;
            double vx = (x - s.x) / left, vy = (y - s.y) / left;
            if (const double n = std::hypot(vx, vy); n > 1.0) {
                vx /= n;
                vy /= n;
            }
            if (!tickOf(s, tick, vx, vy, false)) return false;
        }
        return std::hypot(s.x - x, s.y - y) < 0.25;
    }

    // One move of a route: a walk of one step, or a dash of two (`leap` >= 0) from place to place.
    struct Leg {
        int k;      // where it arrives
        std::size_t cell;
        int wait;   // steps to the next dash, on arrival
        int leap;
    };

    // Dash and the two ticks after it, from place to place, with the movement of the game.
    [[nodiscard]] bool dashTo(gameplay::PlayerState& s, std::uint64_t tick, int leap, std::size_t cell) const {
        const double a = leap * 6.283185307179586 / 32;
        if (!tickOf(s, tick, std::cos(a), std::sin(a), true) || s.dashTicksLeft == 0) return false; // refused: still recharging
        for (std::uint64_t t = tick + 1; t < tick + kProfile.dashTicks; ++t) (void)tickOf(s, t, 0.0, 0.0, false);
        return walkTo(s, tick + kProfile.dashTicks, tick + kDashSteps * kStep, posOf(static_cast<int>(cell % kSide)), posOf(static_cast<int>(cell / kSide)));
    }

    // What is already known of a place of the grid: the shortest wait that failed, the longest that reached the end.
    struct Known {
        int failed{127}, good{-1};
    };
    using Memory = std::unordered_map<std::uint64_t, Known>; // one per thread
    [[nodiscard]] static std::uint64_t keyOf(int k, std::size_t cell) { return static_cast<std::uint64_t>(k) * kCells + cell; }

    // The whole rest of the level from a place of the grid, dashing again whenever it is ready and needed. Empty when
    // there is none. It stops early where an earlier route already went on to the end.
    [[nodiscard]] std::vector<Leg> routeFrom(int k0, std::size_t cell0, int wait0, Memory& memory) const {
        const auto open = [&](int k, std::size_t c, int wait) {
            if (wait_[static_cast<std::size_t>(k)][c] < wait) return false;
            const auto known = memory.find(keyOf(k, c));
            return known == memory.end() || known->second.failed > wait;
        };
        const auto arrived = [&](const Leg& leg) {
            if (leg.k >= steps_) return true;
            const auto known = memory.find(keyOf(leg.k, leg.cell));
            return known != memory.end() && known->second.good >= leg.wait;
        };
        const auto movesFrom = [&](const Leg& from) {
            std::vector<Leg> out;
            if (arrived(from)) return out;
            const int x = static_cast<int>(from.cell % kSide), y = static_cast<int>(from.cell / kSide);
            if (from.wait == 0 && from.k + kDashSteps <= steps_) { // taken last: the back is tried first
                for (int d = 0; d < static_cast<int>(leaps_.size()); ++d) {
                    const auto [tx, ty] = dashFrom(x, y, leaps_[static_cast<std::size_t>(d)]);
                    if (!open(from.k + kDashSteps, at(tx, ty), kFullWait - kDashSteps)) continue;
                    gameplay::PlayerState s;
                    s.x = posOf(x);
                    s.y = posOf(y);
                    if (dashTo(s, static_cast<std::uint64_t>(from.k) * kStep, d, at(tx, ty))) out.push_back({from.k + kDashSteps, at(tx, ty), kFullWait - kDashSteps, d});
                }
            }
            std::vector<std::pair<double, std::size_t>> found;
            const int wait = std::max(from.wait - 1, 0);
            for (const auto& [dx, dy] : walks_) {
                const int tx = x + dx, ty = y + dy;
                if (!inside(tx, ty) || !open(from.k + 1, at(tx, ty), wait) || !clear(from.k, x, y, tx, ty)) continue;
                found.push_back({std::hypot(posOf(tx), posOf(ty)) + 0.01 * std::hypot(dx, dy), at(tx, ty)});
            }
            std::sort(found.rbegin(), found.rend());
            for (const auto& f : found) out.push_back({from.k + 1, f.second, wait, -1});
            return out;
        };
        const Leg start{k0, cell0, wait0, -1};
        if (!open(k0, cell0, wait0)) return {};
        std::vector<std::pair<Leg, std::vector<Leg>>> path{{start, movesFrom(start)}};
        while (!path.empty() && !arrived(path.back().first)) {
            auto& [leg, next] = path.back();
            if (next.empty()) {
                int& failed = memory[keyOf(leg.k, leg.cell)].failed;
                failed = std::min(failed, leg.wait);
                path.pop_back();
                continue;
            }
            const Leg to = next.back();
            next.pop_back();
            if (open(to.k, to.cell, to.wait)) path.push_back({to, movesFrom(to)});
        }
        std::vector<Leg> legs;
        for (const auto& [leg, next] : path) legs.push_back(leg);
        return legs;
    }

    // Every position still alive, each 0.5 u and in every tick, walking or dashing at any moment: 'y' when one of them
    // meets a place of the grid from which the end is reached, 'n' when none is left alive, '?' when neither came in time.
    struct Fine {
        char answer{'?'};
        std::uint64_t dashAt{0}, until{0};
    };
    [[nodiscard]] Fine fineEscape(std::uint64_t tick0, float x0, float y0, Memory& memory) const {
        constexpr int kFine = 4 * kHalf; // 0.5 u from the centre to the border
        constexpr int kWide = 2 * kFine + 1;
        const auto cell = [](int ix, int iy) { return (iy + kFine) * kWide + ix + kFine; };
        const auto coordinate = [](int i) { return 0.5f * static_cast<float>(i); };
        std::vector<Move> moves;
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                if (dx * dx + dy * dy <= 16) moves.push_back({dx, dy});
            }
        }
        struct Group {
            std::uint64_t ready; // tick in which the dash is back; 0 = never used
            std::unordered_set<int> places;
        };
        const auto start = cell(static_cast<int>(std::lround(2 * x0)), static_cast<int>(std::lround(2 * y0)));
        std::vector<Group> groups{{0, {start}}};
        std::map<std::uint64_t, std::vector<std::pair<std::uint64_t, std::pair<float, float>>>> landings; // by tick: when back, where
        for (std::uint64_t tick = tick0; tick < tick0 + 90 && tick / kStep < static_cast<std::uint64_t>(steps_); ++tick) {
            if (tick % kStep == 0) {
                const auto k = static_cast<int>(tick / kStep);
                for (const Group& g : groups) {
                    const int wait = g.ready > tick ? static_cast<int>((g.ready - tick + kStep - 1) / kStep) : 0;
                    for (const int c : g.places) {
                        const int ix = c % kWide, iy = c / kWide; // from the corner; the grid has one place in four
                        if (ix % 4 != 0 || iy % 4 != 0) continue;
                        if (!routeFrom(k, at(ix / 4, iy / 4), wait, memory).empty()) return {'y', g.ready == 0 ? 0 : g.ready - kProfile.dashCooldownTicks, tick};
                    }
                }
            }
            // The first dash, from every place not used yet. A second one is left to the routes of the grid.
            for (const int c : groups.front().places) {
                for (int d = 0; d < 256; ++d) {
                    gameplay::PlayerState s;
                    s.x = coordinate(c % kWide - kFine);
                    s.y = coordinate(c / kWide - kFine);
                    const double a = d * 6.283185307179586 / 256;
                    for (std::uint64_t i = 0; i < kProfile.dashTicks; ++i) (void)tickOf(s, tick + i, std::cos(a), std::sin(a), i == 0);
                    landings[tick + kProfile.dashTicks].push_back({s.nextDashTick, {s.x, s.y}});
                }
            }
            bool alive = false;
            const auto active = activeIn(static_cast<int>(tick / kStep));
            const auto safe = [&](float ax, float ay, float bx, float by) {
                return std::none_of(active.begin(), active.end(), [&](const auto* h) { return touches(ax, ay, bx, by, *h, tick); });
            };
            const auto spread = [&](float ax, float ay, std::unordered_set<int>& out) {
                const int cx = static_cast<int>(std::lround(2 * ax)), cy = static_cast<int>(std::lround(2 * ay));
                for (const auto& [dx, dy] : moves) {
                    const int ix = cx + dx, iy = cy + dy;
                    if (std::max(std::abs(ix), std::abs(iy)) > kFine || out.contains(cell(ix, iy))) continue;
                    const float bx = coordinate(ix), by = coordinate(iy);
                    if (std::hypot(bx - ax, by - ay) <= kProfile.maxSpeedPerTick + 1e-4f && safe(ax, ay, bx, by)) out.insert(cell(ix, iy));
                }
            };
            for (Group& g : groups) {
                std::unordered_set<int> next;
                for (const int c : g.places) spread(coordinate(c % kWide - kFine), coordinate(c / kWide - kFine), next);
                g.places = std::move(next);
                alive |= !g.places.empty();
            }
            if (const auto now = landings.find(tick); now != landings.end()) {
                Group g{now->second.front().first, {}};
                for (const auto& [ready, p] : now->second) spread(p.first, p.second, g.places);
                alive |= !g.places.empty();
                groups.push_back(std::move(g));
                landings.erase(now);
            }
            if (!alive && landings.empty()) return {'n', 0, tick + 1};
        }
        return {'?', 0, tick0 + 90};
    }

    // Ticks walked before a dash that leads out; -1 when none was found.
    [[nodiscard]] int escape(std::uint64_t tick, float x, float y, Memory& memory) const {
        for (const int delay : {0, 1, 2, 3, 4, 6, 8, 12}) {
            for (int w = 0; w < (delay == 0 ? 1 : 17); ++w) {
                gameplay::PlayerState walked;
                walked.x = x;
                walked.y = y;
                bool good = true;
                const double angle = w * 6.283185307179586 / 16;
                for (int i = 0; i < delay && good; ++i) {
                    good = tickOf(walked, tick + static_cast<std::uint64_t>(i), w == 16 ? 0.0 : std::cos(angle), w == 16 ? 0.0 : std::sin(angle), false);
                }
                for (int d = 0; d < 256 && good; ++d) {
                    gameplay::PlayerState s = walked;
                    const double a = d * 6.283185307179586 / 256;
                    std::uint64_t t = tick + static_cast<std::uint64_t>(delay);
                    bool alive = tickOf(s, t++, std::cos(a), std::sin(a), true);
                    while (alive && s.dashTicksLeft > 0) alive = tickOf(s, t++, 0.0, 0.0, false);
                    if (alive && leadsOut(s, t, memory)) return delay;
                }
            }
        }
        return -1;
    }

    // From a landing to the grid, then along a route to the end: all of it with stepPlayer.
    [[nodiscard]] bool leadsOut(const gameplay::PlayerState& landed, std::uint64_t tick, Memory& memory) const {
        const auto k = static_cast<int>((tick + kStep) / kStep); // 1 to 4 ticks from now
        if (k >= steps_) return false;
        const auto boundary = static_cast<std::uint64_t>(k) * kStep;
        const int wait = landed.nextDashTick > boundary ? static_cast<int>((landed.nextDashTick - boundary + kStep - 1) / kStep) : 0;
        const int reach = static_cast<int>(static_cast<float>(boundary - tick) * kProfile.maxSpeedPerTick / kCell);
        for (int dy = -reach; dy <= reach; ++dy) {
            for (int dx = -reach; dx <= reach; ++dx) {
                const int cx = cellOf(landed.x) + dx, cy = cellOf(landed.y) + dy;
                if (!inside(cx, cy) || wait_[static_cast<std::size_t>(k)][at(cx, cy)] < wait) continue;
                gameplay::PlayerState s = landed;
                if (!walkTo(s, tick, boundary, posOf(cx), posOf(cy))) continue;
                const auto route = routeFrom(k, at(cx, cy), wait, memory);
                bool good = !route.empty();
                for (std::size_t i = 1; i < route.size() && good; ++i) {
                    const Leg& leg = route[i];
                    const auto from = static_cast<std::uint64_t>(route[i - 1].k) * kStep;
                    good = leg.leap >= 0 ? dashTo(s, from, leg.leap, leg.cell)
                                         : walkTo(s, from, from + kStep, posOf(static_cast<int>(leg.cell % kSide)), posOf(static_cast<int>(leg.cell / kSide)));
                }
                if (!good) continue;
                for (const Leg& leg : route) {
                    int& known = memory[keyOf(leg.k, leg.cell)].good;
                    known = std::max(known, leg.wait);
                }
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] std::vector<const core::PlannedHazard*> activeIn(int k) const {
        std::vector<const core::PlannedHazard*> out;
        const auto from = static_cast<std::uint64_t>(k) * kStep;
        for (const auto& [id, h] : hazards_) {
            if (h.timing.activationTick() < from + kStep && h.timing.endTick() > from) out.push_back(&h);
        }
        return out;
    }

    // Free: standing there for the whole step touches nothing.
    void findFree() {
        free_.assign(static_cast<std::size_t>(steps_), std::vector<char>(kCells, 1));
        inParallel(steps_, [&](int k) {
            const auto active = activeIn(k);
            for (int y = 0; y < kSide; ++y) {
                for (int x = 0; x < kSide; ++x) {
                    const bool hit = std::any_of(active.begin(), active.end(), [&](const auto* h) {
                        for (int t = 0; t < kStep; ++t) {
                            if (touches(posOf(x), posOf(y), posOf(x), posOf(y), *h, static_cast<std::uint64_t>(k) * kStep + static_cast<std::uint64_t>(t))) return true;
                        }
                        return false;
                    });
                    if (hit) free_[static_cast<std::size_t>(k)][at(x, y)] = 0;
                }
            }
        });
    }

    void findOnFoot() {
        foot_.assign(static_cast<std::size_t>(steps_) + 1, std::vector<char>(kCells, 1));
        for (int k = steps_ - 1; k >= 0; --k) {
            const auto ks = static_cast<std::size_t>(k);
            inParallel(kSide, [&](int y) {
                for (int x = 0; x < kSide; ++x) {
                    foot_[ks][at(x, y)] = free_[ks][at(x, y)] && std::any_of(walks_.begin(), walks_.end(), [&](Move m) {
                        const int tx = x + m.first, ty = y + m.second;
                        return inside(tx, ty) && foot_[ks + 1][at(tx, ty)] && free_[ks][at(tx, ty)];
                    });
                }
            });
        }
    }

    // wait_[k][cell]: the longest wait for the dash, in steps, with which one still reaches the end untouched; 0 = only
    // with the dash ready, -1 = lost all the same.
    void findWithDash() {
        wait_.assign(static_cast<std::size_t>(steps_) + 1, std::vector<signed char>(kCells, static_cast<signed char>(kFullWait)));
        for (int k = steps_ - 1; k >= 0; --k) {
            const auto ks = static_cast<std::size_t>(k);
            const auto landed = static_cast<std::size_t>(std::min(k + kDashSteps, steps_));
            inParallel(kSide, [&](int y) {
                for (int x = 0; x < kSide; ++x) {
                    int best = -1;
                    if (free_[ks][at(x, y)]) {
                        for (const auto& [dx, dy] : walks_) {
                            const int tx = x + dx, ty = y + dy;
                            if (inside(tx, ty) && free_[ks][at(tx, ty)]) best = std::max<int>(best, wait_[ks + 1][at(tx, ty)]);
                            if (best == kFullWait) break;
                        }
                    }
                    int value = best >= 0 ? std::min(best + 1, kFullWait) : -1;
                    if (value < 0) {
                        for (const Move leap : leaps_) {
                            const auto [tx, ty] = dashFrom(x, y, leap);
                            if ((k + 1 >= steps_ || free_[ks + 1][at(tx, ty)]) && wait_[landed][at(tx, ty)] >= kFullWait - kDashSteps) {
                                value = 0;
                                break;
                            }
                        }
                    }
                    wait_[ks][at(x, y)] = static_cast<signed char>(value);
                }
            });
        }
    }

    [[nodiscard]] bool clear(int k, int x, int y, int tx, int ty) const {
        for (const auto* h : activeIn(k)) {
            for (int t = 0; t < kStep; ++t) {
                const float u = static_cast<float>(t) / kStep, v = static_cast<float>(t + 1) / kStep;
                const auto along = [](float a, float b, float s) { return a + (b - a) * s; };
                if (touches(along(posOf(x), posOf(tx), u), along(posOf(y), posOf(ty), u), along(posOf(x), posOf(tx), v), along(posOf(y), posOf(ty), v), *h,
                            static_cast<std::uint64_t>(k) * kStep + static_cast<std::uint64_t>(t))) {
                    return false;
                }
            }
        }
        return true;
    }

    const Hazards& hazards_;
    int steps_;
    std::vector<Move> walks_, leaps_;
    std::vector<std::vector<char>> free_, foot_;
    std::vector<std::vector<signed char>> wait_;
    mutable bool anyClosed_{false};
};

void printTimes(const char* name, std::vector<double> v, std::size_t of) {
    std::sort(v.begin(), v.end());
    std::printf("   RESPONSE %s: %zu of %zu", name, v.size(), of);
    if (!v.empty()) {
        const auto q = [&](double p) { return v[static_cast<std::size_t>(p * static_cast<double>(v.size() - 1))]; };
        std::printf(", 10%% %.2f, quarter %.2f, median %.2f, three quarters %.2f s", q(0.1), q(0.25), q(0.5), q(0.75));
    }
    std::printf("\n");
}

// From a telegraph to what the player did. A threat concerns the player when it would hit the place taken as its telegraph
// began. "First change": a dash, a start, a stop or a turn of more than 45 degrees. The same is measured on the threats
// that did not concern the player: who changes direction all the time gives the same times on both, and then they do not
// speak of reactions. "Out of danger": the first tick after which the threat no longer hits the places taken.
void printResponse(const Hazards& hazards, const std::vector<std::pair<float, float>>& path, const core::InputTrace& input, std::uint64_t played) {
    std::vector<core::PlayerCommand> commands;
    for (std::uint64_t tick = 0; tick < played; ++tick) commands.push_back(core::replayTraceCommandAt(input, tick));
    const auto changed = [&](std::uint64_t tick) {
        const auto& before = commands[tick - 1];
        const auto& now = commands[tick];
        if (now.dashPressed) return true;
        const double a = std::hypot(before.moveX, before.moveY), b = std::hypot(now.moveX, now.moveY);
        constexpr double kStill = 0.2 * core::kAxisMax;
        if ((a < kStill) != (b < kStill)) return true;
        return a >= kStill && b >= kStill && (before.moveX * now.moveX + before.moveY * now.moveY) / (a * b) < 0.7071;
    };
    std::vector<double> mine, others, out;
    std::size_t concerned = 0, notConcerned = 0;
    for (const auto& [id, h] : hazards) {
        const std::uint64_t onset = h.timing.telegraphTick();
        if (onset == 0 || h.timing.endTick() >= played) continue;
        const auto hitsFrom = [&](std::pair<float, float> p) {
            for (std::uint64_t t = h.timing.activationTick(); t < h.timing.endTick(); ++t) {
                if (touches(p.first, p.second, p.first, p.second, h, t)) return true;
            }
            return false;
        };
        const bool concerns = hitsFrom(path[onset]);
        ++(concerns ? concerned : notConcerned);
        for (std::uint64_t t = onset + 1; t < std::min(played, onset + 2 * core::kSimulationHz); ++t) {
            if (!changed(t)) continue;
            (concerns ? mine : others).push_back(secondsOf(t - onset));
            break;
        }
        if (!concerns) continue;
        for (std::uint64_t t = onset + 1; t < h.timing.activationTick(); ++t) {
            if (hitsFrom(path[t])) continue;
            out.push_back(secondsOf(t - onset));
            break;
        }
    }
    printTimes("first change, threats on the player", mine, concerned);
    printTimes("first change, all the other threats", others, notConcerned);
    printTimes("out of danger before the activation", out, concerned);
}

// Cases whose answer is known by construction: a search that never says "closed" would prove nothing.
int selfTest() {
    const auto cover = [](std::uint64_t id, std::uint64_t fromTick, std::uint64_t ticks) { // the whole arena
        const auto timing = core::HazardTiming::create((fromTick - 100) * core::kFramesPerTick, fromTick * core::kFramesPerTick,
                                                       (fromTick + ticks) * core::kFramesPerTick);
        core::PlannedHazard h{.eventId = id, .timing = *timing};
        h.body.radius = 700.0f;
        return std::pair{id, h};
    };
    const auto small = [&] {
        auto h = cover(1, 400, 60);
        h.second.body.radius = 100.0f;
        return h;
    };
    struct Case {
        const char* name;
        Hazards hazards;
        bool foot, dash;
    };
    const std::vector<Case> cases{
        {"no threats", {}, true, true},
        {"a disc on the centre", {small()}, true, true},
        {"everything covered for 4 ticks", {cover(1, 400, 4)}, false, true},
        {"everything covered for 60 ticks", {cover(1, 400, 60)}, false, false},
        {"covered twice, 80 ticks apart", {cover(1, 400, 4), cover(2, 480, 4)}, false, true},
        {"covered twice, 32 ticks apart: the dash is not back", {cover(1, 400, 4), cover(2, 432, 4)}, false, false},
    };
    bool good = true;
    for (const Case& c : cases) {
        const Search s(c.hazards, 600);
        // With the movement of the game a lone place must agree: at the centre, 4 ticks before the first threat.
        const bool ok = s.startOnFoot() == c.foot && s.walkRoute() == c.foot && s.startWithDash() == c.dash && s.playedFrom(396) == c.dash;
        std::printf("%s: %s, on foot %s, with the dash %s\n", ok ? "ok" : "WRONG", c.name, s.startOnFoot() ? "yes" : "no", s.startWithDash() ? "yes" : "no");
        good &= ok;
    }
    return good ? 0 : 1;
}

struct Options {
    double from{0.0}, to{0.0}; // seconds printed one 0.1 s at a time; empty = none
    std::uint64_t untilTick{UINT64_MAX};
    bool reaction{false}; // how long the signals leave to act
    bool verify{false}; // the closed places again, with the movement of the game
    generation::MappingMode mapping{generation::MappingMode::Structural};
};

// 0 = crossed on foot and never closed with the dash ready; 3 = one of the two fails; 1 = refused.
int study(const std::string& what, const Options& options, const generation::PatternCatalog& catalog, const std::optional<session::PlaytestKey>& key) {
    const auto refuse = [&](const std::string& why) {
        std::printf("== %s: REFUSED, %s\n", what.c_str(), why.c_str());
        return 1;
    };
    std::optional<replay::PlayRecord> record;
    session::LevelConfig config{.seed = 0, .mapping = options.mapping, .walls = {}, .playtest = key};
    core::InputTrace script;
    if (what.ends_with(".json")) {
        std::ifstream in(what, std::ios::binary);
        if (!in) return refuse("cannot read it");
        try {
            record = replay::PlayRecord::fromJson(std::string(std::istreambuf_iterator<char>(in), {}));
        } catch (const std::exception& e) {
            return refuse(e.what());
        }
        if (const std::string why = session::checkRecording(*record, catalog, key); !why.empty()) return refuse(why);
        std::string why;
        const auto level = session::levelOf(*record, catalog, why, key);
        if (!level) return refuse(why);
        config = *level;
        script = record->input;
    } else {
        if (what.empty() || what.size() > 18 || what.find_first_not_of("0123456789") != std::string::npos) return refuse("neither a seed nor a .json recording");
        config.seed = std::stoull(what);
        script.closed = true; // nobody plays
        script.closedAtTick = 1;
    }
    const auto play = std::make_unique<session::LevelPlay>(config, catalog, script);
    if (!play->level().problem().empty()) return refuse(play->level().problem());

    const std::uint64_t end = std::min(options.untilTick, core::frameToTick(play->level().endFrame()));
    Hazards hazards;
    std::vector<std::pair<float, float>> path{{play->player().x, play->player().y}};
    while (play->level().nextTick() < end) {
        play->step();
        path.push_back({play->player().x, play->player().y});
        for (const auto [kind, capacity] : {std::pair{core::HazardPoolKind::Disc, core::kDiscPoolCapacity}, std::pair{core::HazardPoolKind::Extended, core::kExtendedPoolCapacity}}) {
            for (std::size_t i = 0; i < capacity; ++i) {
                const auto handle = play->level().pool().at(kind, i);
                if (const auto* h = handle ? play->level().pool().find(*handle) : nullptr) hazards.emplace(h->eventId, *h);
            }
        }
    }
    if (!play->level().problem().empty()) return refuse(play->level().problem());
    // The plan and the pool must speak of the same threats.
    std::size_t planned = 0;
    for (const auto& slot : play->level().slots()) {
        for (const auto& h : slot.hazards) {
            if (h.timing.telegraphTick() >= end) continue;
            ++planned;
            const auto found = hazards.find(h.eventId);
            if (found == hazards.end() || found->second != h) return refuse("a planned threat never came, or came different");
        }
    }
    if (planned != hazards.size()) return refuse("a threat nobody planned");

    std::printf("== %s: seed %llu, %s, %zu threats, %.2f s\n", what.c_str(), static_cast<unsigned long long>(config.seed),
                std::string(generation::kMappingModeNames[static_cast<std::size_t>(config.mapping)]).c_str(), hazards.size(), secondsOf(end));
    const Search search(hazards, end);
    search.printLost();
    if (options.reaction) search.printReaction();
    if (options.verify && search.verifyClosed() == 0 && search.anyClosed()) std::printf("   every closed place of the grid has a way out in the game\n");
    const bool route = search.walkRoute();

    if (record) {
        const auto dashes = play->dashTicks();
        const std::uint64_t played = std::min(end, record->input.closedAtTick);
        const auto stateAt = [&](std::uint64_t tick) {
            std::uint64_t ready = 0;
            for (const std::uint64_t d : dashes) {
                if (d <= tick) ready = d + kProfile.dashCooldownTicks;
            }
            const auto [x, y] = path[tick - tick % kStep];
            return search.stateAt(tick, x, y, ready > tick ? static_cast<int>((ready - tick + kStep - 1) / kStep) : 0);
        };
        std::printf("   the player, each 0.1 s: + way out on foot, d with the dash as it was, w only if the dash were ready, x none\n");
        std::map<char, int> share;
        int count = 0;
        char previous = '+';
        std::uint64_t since = 0;
        const auto closeSpan = [&](std::uint64_t tick) {
            if (previous == 'w' || previous == 'x') std::printf("   %c from %.1f to %.1f s\n", previous, secondsOf(since), secondsOf(tick));
        };
        for (std::uint64_t tick = 0; tick < played; tick += 12) {
            const char now = stateAt(tick);
            ++share[now];
            ++count;
            if (now != previous) {
                closeSpan(tick);
                since = tick;
                previous = now;
            }
        }
        closeSpan(played);
        std::printf("   share of the game:");
        for (const auto& [state, n] : share) std::printf(" %c %.1f%%", state, 100.0 * n / count);
        std::printf("\n");
        if (options.to > options.from) {
            std::printf("   %.1f-%.1f s: ", options.from, options.to);
            for (auto tick = static_cast<std::uint64_t>(std::llround(options.from * 10)) * 12; tick < std::min(played, static_cast<std::uint64_t>(std::llround(options.to * 10)) * 12); tick += 12) {
                std::printf("%c", stateAt(tick));
            }
            std::printf("\n");
        }
        if (options.reaction) {
            printResponse(hazards, path, record->input, played);
            // Each hit: how long its threat had been announced, and how long after the telegraph there still was a way
            // out from where the player was. Below 0: none any more when the threat was announced.
            for (const auto& hit : play->hits()) {
                if (hit.tick >= end) continue;
                const std::uint64_t onset = hazards.at(hit.eventId).timing.telegraphTick();
                const auto last = [&](std::string_view states) {
                    std::uint64_t t = hit.tick;
                    while (t > 0 && states.find(stateAt(t)) == std::string_view::npos) --t;
                    return secondsOf(t) - secondsOf(onset);
                };
                std::printf("   HIT at %.2f s: announced %.2f s before; way out on foot until %.2f s after the signal, with the dash as it was until %.2f s\n", secondsOf(hit.tick),
                            secondsOf(hit.tick - onset), last("+"), last("+d"));
            }
        }
    }
    std::fflush(stdout);
    return route && !search.anyClosed() ? 0 : 3;
}

} // namespace

int main(int argc, char** argv) try {
    const std::string data = std::string(CYMATICA_SOURCE_DIR) + "/data";
    Options options;
    std::vector<std::string> what;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        const bool more = i + 1 < argc;
        if (arg == "--self-test" && argc == 2) return selfTest();
        if (arg == "--from" && more) options.from = std::stod(argv[++i]);
        else if (arg == "--to" && more) options.to = std::stod(argv[++i]);
        else if (arg == "--reaction") options.reaction = true;
        else if (arg == "--verify") options.verify = true;
        else if (arg == "--until-tick" && more) options.untilTick = std::stoull(argv[++i]);
        else if (arg == "--mapping" && more) {
            const auto& names = generation::kMappingModeNames;
            const auto name = std::find(names.begin(), names.end(), std::string_view(argv[++i]));
            if (name == names.end()) throw std::invalid_argument("unknown mapping mode");
            options.mapping = static_cast<generation::MappingMode>(name - names.begin());
        } else if (arg.starts_with("--")) {
            throw std::invalid_argument("unknown option " + std::string(arg));
        } else what.emplace_back(arg);
    }
    if (what.empty() || options.from < 0 || options.to < 0) {
        std::fprintf(stderr, "escape_routes [--mapping m] [--from s --to s] [--until-tick t] [--reaction] [--verify] <seed or recording.json>... | --self-test\n");
        return 2;
    }
    const auto loaded = generation::loadPatternCatalog(data + "/patterns");
    if (!loaded.ok()) throw std::runtime_error("the patterns do not load");
    // Only the versioned file of the playtest opens its seeds; there is no option for another one.
    std::string why;
    const auto test = session::loadPlaytest(data + "/playtest/d_m3_10.json", why);
    if (!test) throw std::runtime_error(why);
    int worst = 0;
    for (const auto& w : what) worst = std::max(worst, study(w, options, loaded.catalog, test->key));
    return worst;
} catch (const std::exception& e) {
    std::fprintf(stderr, "ERROR: %s\n", e.what());
    return 2;
}
