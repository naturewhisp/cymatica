#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "allocation_tracker.h"
#include "player.h"
#include "stable_random.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>
#include <vector>

using namespace cymatica;
using namespace cymatica::gameplay;
using Catch::Matchers::WithinAbs;

namespace {

constexpr double kPi = std::numbers::pi_v<double>;

core::PlannedHazard makeHazard(std::uint64_t id, std::uint64_t telegraphTick, std::uint64_t activationTick,
                               std::uint64_t endTick, core::HazardBody body, core::HazardMotion motion) {
    const auto timing = core::HazardTiming::create(
        telegraphTick * core::kFramesPerTick,
        activationTick * core::kFramesPerTick,
        endTick * core::kFramesPerTick);
    REQUIRE(timing.has_value());
    return core::PlannedHazard{
        .eventId = id,
        .timing = *timing,
        .body = body,
        .motion = motion
    };
}

// Independent dense-sampling oracle (2001 points on [0, 1]) used to audit touchesPlayer against rotational/radial sweep.
double denseMinDistance(const PlayerProfile& profile, const PlayerStep& step, const PlayerState& after,
                        const core::PlannedHazard& hazard, std::uint64_t tick) noexcept {
    constexpr int kSamples = 2000;
    const core::HazardPose a = hazard.poseAt(tick);
    const core::HazardPose b = hazard.poseAt(tick + 1);
    double minSigned = (std::numeric_limits<double>::infinity)();

    for (int i = 0; i <= kSamples; ++i) {
        const double s = static_cast<double>(i) / static_cast<double>(kSamples);
        const double px = static_cast<double>(step.fromX) + static_cast<double>(after.x - step.fromX) * s;
        const double py = static_cast<double>(step.fromY) + static_cast<double>(after.y - step.fromY) * s;
        const double hx = static_cast<double>(a.x) + static_cast<double>(b.x - a.x) * s;
        const double hy = static_cast<double>(a.y) + static_cast<double>(b.y - a.y) * s;
        const double ang = static_cast<double>(a.angle) + static_cast<double>(b.angle - a.angle) * s;
        const double rad = static_cast<double>(a.radius) + static_cast<double>(b.radius - a.radius) * s;

        double dist = (std::numeric_limits<double>::infinity)();
        const double dx = px - hx;
        const double dy = py - hy;
        if (hazard.body.shape == core::HazardShape::Disc) {
            if (rad > 0.0) {
                dist = std::hypot(dx, dy) - rad;
            }
        } else if (hazard.body.shape == core::HazardShape::Bar) {
            const double c = std::cos(ang);
            const double sn = std::sin(ang);
            const double lx = dx * c + dy * sn;
            const double ly = -dx * sn + dy * c;
            dist = std::hypot((std::max)(std::abs(lx) - static_cast<double>(hazard.body.halfLength), 0.0),
                              (std::max)(std::abs(ly) - static_cast<double>(hazard.body.halfThickness), 0.0));
        } else {
            const double ht = static_cast<double>(hazard.body.halfThickness);
            if (rad + ht > 0.0) {
                const bool isRing = hazard.body.shape == core::HazardShape::Ring;
                const double halfAngle = isRing
                                             ? (hazard.body.halfSpan > 0.0f ? kPi - hazard.body.halfSpan : 2.0 * kPi)
                                             : static_cast<double>(hazard.body.halfSpan);
                const double mid = isRing ? (ang + kPi) : ang;
                const double c = std::cos(mid);
                const double sn = std::sin(mid);
                const double lx = dx * c + dy * sn;
                const double ly = -dx * sn + dy * c;
                const double rIn = (std::max)(0.0, rad - ht);
                const double rOut = rad + ht;
                const double rho = std::hypot(lx, ly);
                const double theta = rho > 0.0 ? std::atan2(ly, lx) : 0.0;
                if (halfAngle >= kPi || std::abs(theta) <= halfAngle || (rho == 0.0 && rIn == 0.0)) {
                    dist = rho < rIn ? (rIn - rho) : (rho > rOut ? (rho - rOut) : 0.0);
                } else {
                    const double ay = std::abs(ly);
                    const double ux = std::cos(halfAngle);
                    const double uy = std::sin(halfAngle);
                    const double proj = std::clamp(lx * ux + ay * uy, rIn, rOut);
                    dist = std::hypot(lx - proj * ux, ay - proj * uy);
                }
            }
        }
        minSigned = (std::min)(minSigned, dist - static_cast<double>(profile.hitRadius));
    }
    return minSigned;
}

float randFloat(std::uint64_t seed, std::uint32_t idx, float lo, float hi) {
    const std::uint64_t h = core::stableMix3(seed, idx, 0x9E3779B97F4A7C15ULL);
    const double u = static_cast<double>(h >> 11) / static_cast<double>(1ULL << 53);
    return static_cast<float>(lo + (hi - lo) * u);
}

} // namespace

TEST_CASE("Player walking speed is capped, diagonal-normalized, and inertia-free", "[gameplay]") {
    PlayerState state{};
    const auto& p = kPlayerProfileV1;

    // Cardinal move
    auto step = stepPlayer(p, state, {.tick = 0, .moveX = 127, .moveY = 0}, {});
    CHECK_THAT(state.x, WithinAbs(2.0f, 1e-5f));
    CHECK_THAT(state.y, WithinAbs(0.0f, 1e-5f));
    CHECK_THAT(step.fromX, WithinAbs(0.0f, 1e-5f));

    // Diagonal move must not exceed maxSpeedPerTick (2.0 u/tick)
    state = PlayerState{};
    stepPlayer(p, state, {.tick = 0, .moveX = 127, .moveY = -127}, {});
    const float expectedDiag = std::sqrt(2.0f);
    CHECK_THAT(state.x, WithinAbs(expectedDiag, 1e-4f));
    CHECK_THAT(state.y, WithinAbs(-expectedDiag, 1e-4f));
    CHECK_THAT(std::hypot(state.x, state.y), WithinAbs(2.0f, 1e-5f));

    // Proportional stick-like input
    state = PlayerState{};
    stepPlayer(p, state, {.tick = 0, .moveX = 63, .moveY = 0}, {});
    CHECK_THAT(state.x, WithinAbs(2.0f * (63.0f / 127.0f), 1e-5f));

    // Invalid -128 axis is defensively clamped and never exceeds 2.0 u/tick
    state = PlayerState{};
    stepPlayer(p, state, {.tick = 0, .moveX = -128, .moveY = -128}, {});
    CHECK_THAT(std::hypot(state.x, state.y), WithinAbs(2.0f, 1e-5f));

    // Zero inertia: immediate stop when command becomes (0, 0)
    const PlayerState beforeStop = state;
    stepPlayer(p, state, {.tick = 1, .moveX = 0, .moveY = 0}, {});
    CHECK(state.x == beforeStop.x);
    CHECK(state.y == beforeStop.y);
}

TEST_CASE("Player slides cleanly on borders, walls, corners, and starting in contact", "[gameplay]") {
    const auto& p = kPlayerProfileV1;

    // 1. Diagonal walk against all 4 borders (+-380): slides cleanly without crossing border.
    PlayerState state{.x = 379.5f, .y = 0.0f};
    stepPlayer(p, state, {.tick = 0, .moveX = 127, .moveY = 127}, {});
    CHECK_THAT(state.x, WithinAbs(380.0f, 1e-5f));
    CHECK(state.y > 0.9f);

    state = PlayerState{.x = -379.5f, .y = 0.0f};
    stepPlayer(p, state, {.tick = 0, .moveX = -127, .moveY = -127}, {});
    CHECK_THAT(state.x, WithinAbs(-380.0f, 1e-5f));
    CHECK(state.y < -0.9f);

    state = PlayerState{.x = 0.0f, .y = 379.5f};
    stepPlayer(p, state, {.tick = 0, .moveX = 127, .moveY = 127}, {});
    CHECK_THAT(state.y, WithinAbs(380.0f, 1e-5f));
    CHECK(state.x > 0.9f);

    state = PlayerState{.x = 0.0f, .y = -379.5f};
    stepPlayer(p, state, {.tick = 0, .moveX = -127, .moveY = -127}, {});
    CHECK_THAT(state.y, WithinAbs(-380.0f, 1e-5f));
    CHECK(state.x < -0.9f);

    // 2. Starting already in contact with a wall:
    // Wall centred at (0, 0) with half-size 20x20 -> surface for circle centre (R=3) is at +-23.
    const std::array<Wall, 1> walls{{{.centreX = 0.0f, .centreY = 0.0f, .halfWidth = 20.0f, .halfHeight = 20.0f}}};

    // 2a. Parallel walk while touching wall surface at x = -23: must slide full 2.0 u, never stick!
    state = PlayerState{.x = -23.0f, .y = 0.0f};
    stepPlayer(p, state, {.tick = 0, .moveX = 0, .moveY = 127}, walls);
    CHECK_THAT(state.x, WithinAbs(-23.0f, 1e-5f));
    CHECK_THAT(state.y, WithinAbs(2.0f, 1e-5f));

    // 2b. Diagonal push into wall while already touching at x = -23: slides along y, stays outside x <= -23.
    state = PlayerState{.x = -23.0f, .y = 0.0f};
    stepPlayer(p, state, {.tick = 0, .moveX = 127, .moveY = 127}, walls);
    CHECK_THAT(state.x, WithinAbs(-23.0f, 1e-5f));
    CHECK_THAT(state.y, WithinAbs(std::sqrt(2.0f), 1e-4f));

    // 2c. Direct push into wall while touching: stays at x = -23, does not penetrate.
    state = PlayerState{.x = -23.0f, .y = 0.0f};
    stepPlayer(p, state, {.tick = 0, .moveX = 127, .moveY = 0}, walls);
    CHECK_THAT(state.x, WithinAbs(-23.0f, 1e-5f));
    CHECK_THAT(state.y, WithinAbs(0.0f, 1e-5f));

    // 2d. Walk away from wall while touching: detaches cleanly.
    state = PlayerState{.x = -23.0f, .y = 0.0f};
    stepPlayer(p, state, {.tick = 0, .moveX = -127, .moveY = 0}, walls);
    CHECK_THAT(state.x, WithinAbs(-25.0f, 1e-5f));

    // 3. Wedge/corner between two perpendicular walls (L-corner): fixed iterations, never penetrates either wall.
    const std::array<Wall, 2> cornerWalls{{
        {.centreX = 20.0f, .centreY = 0.0f, .halfWidth = 10.0f, .halfHeight = 50.0f},  // left face for centre at x = 7
        {.centreX = 0.0f, .centreY = 20.0f, .halfWidth = 50.0f, .halfHeight = 10.0f}   // top face for centre at y = 7
    }};
    state = PlayerState{.x = 5.5f, .y = 6.0f};
    for (std::uint64_t t = 0; t < 10; ++t) {
        stepPlayer(p, state, {.tick = t, .moveX = 127, .moveY = 127}, cornerWalls);
        CHECK(state.x <= 7.0f + 1e-4f);
        CHECK(state.y <= 7.0f + 1e-4f);
    }
    CHECK_THAT(state.x, WithinAbs(7.0f, 1e-4f));
    CHECK_THAT(state.y, WithinAbs(7.0f, 1e-4f));

    // 4. Rounded convex corner of a wall: wall [0, 20] x [0, 20] has corner at (0, 0).
    // Walking and dashing directly towards (0, 0) from (-10, -10) must stop on the circle of radius R=3 at (-3/sqrt(2), -3/sqrt(2)),
    // NOT at the unrounded corner (-3, -3). Sliding obliquely around the corner keeps dist >= R.
    const std::array<Wall, 1> cornerBox{{{.centreX = 10.0f, .centreY = 10.0f, .halfWidth = 10.0f, .halfHeight = 10.0f}}};
    const float expectedCorner = -3.0f / std::sqrt(2.0f);
    state = PlayerState{.x = -10.0f, .y = -10.0f};
    for (std::uint64_t t = 0; t < 10; ++t) {
        stepPlayer(p, state, {.tick = t, .moveX = 127, .moveY = 127}, cornerBox);
    }
    CHECK_THAT(state.x, WithinAbs(expectedCorner, 1e-3f));
    CHECK_THAT(state.y, WithinAbs(expectedCorner, 1e-3f));
    CHECK_THAT(std::hypot(state.x, state.y), WithinAbs(3.0f, 1e-3f));

    // Asymmetric slide around the rounded corner
    state = PlayerState{.x = -3.0f, .y = -2.2f};
    for (std::uint64_t t = 0; t < 8; ++t) {
        stepPlayer(p, state, {.tick = t, .moveX = 127, .moveY = 60}, cornerBox);
        const float cx = std::clamp(state.x, 0.0f, 20.0f);
        const float cy = std::clamp(state.y, 0.0f, 20.0f);
        CHECK(std::hypot(state.x - cx, state.y - cy) >= 3.0f - 1e-4f);
    }
}

TEST_CASE("Quantum dash kinematics, wall stop, cooldown, facing rules, and NT-22 boundaries", "[gameplay]") {
    const auto& p = kPlayerProfileV1;

    // 1. Dash from standstill at match start goes upwards (0, -1) for 96 u in 6 ticks; NT-22 boundary check.
    PlayerState state{};
    REQUIRE_FALSE(state.invulnerable()); // before step 0: false

    for (std::uint64_t t = 0; t < 6; ++t) {
        const PlayerStep s = stepPlayer(p, state, {.tick = t, .dashPressed = (t == 0)}, {});
        CHECK(s.invulnerable); // NT-22: true during all 6 ticks, including tick 5
        CHECK(s.dashStarted == (t == 0));
        CHECK_FALSE(s.dashRefused);
        if (t < 5) {
            CHECK(state.invulnerable());
        } else {
            CHECK_FALSE(state.invulnerable()); // NT-22: after final dash tick, state.invulnerable() is false
        }
    }
    CHECK_THAT(state.x, WithinAbs(0.0f, 1e-4f));
    CHECK_THAT(state.y, WithinAbs(-96.0f, 1e-4f));

    // Step 6: no longer invulnerable
    const PlayerStep afterDash = stepPlayer(p, state, {.tick = 6}, {});
    CHECK_FALSE(afterDash.invulnerable);

    // 2. Cooldown = 60 ticks from start (tick 0 -> tick 59 refused and NOT buffered; tick 60 succeeds).
    const PlayerStep early = stepPlayer(p, state, {.tick = 59, .dashPressed = true}, {});
    CHECK(early.dashRefused);
    CHECK_FALSE(early.dashStarted);
    CHECK_FALSE(early.invulnerable);

    const PlayerStep tick60NoPress = stepPlayer(p, state, {.tick = 60, .dashPressed = false}, {});
    CHECK_FALSE(tick60NoPress.dashStarted); // Not stored!

    const PlayerStep tick60Press = stepPlayer(p, state, {.tick = 60, .dashPressed = true}, {});
    CHECK(tick60Press.dashStarted);
    CHECK(tick60Press.invulnerable);

    // 3. ADR-0011 P-06 & PlayerProfile_v1 §6:
    //    - At the dash start tick, a non-null move command sets the dash direction;
    //    - From standstill, it uses the last non-null facing;
    //    - During the remaining dash ticks, move commands do not steer the active dash,
    //      update facing for the next dash, and take effect from tick 7 onwards.
    state = PlayerState{};
    stepPlayer(p, state, {.tick = 0, .moveX = 127, .moveY = 0}, {}); // facing = (+1, 0)
    CHECK_THAT(state.facingX, WithinAbs(1.0f, 1e-5f));
    CHECK_THAT(state.facingY, WithinAbs(0.0f, 1e-5f));
    const float startX = state.x;
    const float startY = state.y;

    for (std::uint64_t t = 1; t <= 6; ++t) {
        // Start from standstill at t==1 (uses facing (+1, 0)), then hold down (0, +127) during ticks 2..6.
        // Pressing dash mid-dash at t==3 must be refused and not buffered.
        const PlayerStep s = stepPlayer(
            p, state,
            {.tick = t, .moveX = 0, .moveY = static_cast<std::int8_t>(t >= 2 ? 127 : 0), .dashPressed = (t == 1 || t == 3)},
            {});
        CHECK(s.invulnerable);
        if (t == 3) {
            CHECK(s.dashRefused);
            CHECK_FALSE(s.dashStarted);
        }
    }
    CHECK_THAT(state.x - startX, WithinAbs(96.0f, 1e-4f));
    CHECK_THAT(state.y - startY, WithinAbs(0.0f, 1e-4f));
    CHECK_THAT(state.facingX, WithinAbs(0.0f, 1e-5f));
    CHECK_THAT(state.facingY, WithinAbs(1.0f, 1e-5f));

    // Tick 7: walking down takes effect immediately
    stepPlayer(p, state, {.tick = 7, .moveX = 0, .moveY = 127}, {});
    CHECK_THAT(state.y - startY, WithinAbs(2.0f, 1e-4f));

    // A non-null direction on the exact dash-start tick overrides previous facing (PlayerProfile_v1 §6).
    state = PlayerState{.facingX = 1.0f, .facingY = 0.0f};
    const PlayerStep dirStart = stepPlayer(p, state, {.tick = 0, .moveX = 0, .moveY = 127, .dashPressed = true}, {});
    CHECK(dirStart.dashStarted);
    CHECK_THAT(state.y, WithinAbs(16.0f, 1e-4f));
    CHECK_THAT(state.x, WithinAbs(0.0f, 1e-4f));

    // 4. Sliding against a border does NOT change facing (P-06).
    state = PlayerState{.x = 380.0f, .y = 0.0f};
    stepPlayer(p, state, {.tick = 0, .moveX = 127, .moveY = 127}, {});
    CHECK_THAT(state.facingX, WithinAbs(std::sqrt(0.5f), 1e-4f));
    CHECK_THAT(state.facingY, WithinAbs(std::sqrt(0.5f), 1e-4f));

    // 5. Dash into a solid wall: stops at contact, still runs all 6 ticks and stays invulnerable.
    const std::array<Wall, 1> wall{{{.centreX = 25.0f, .centreY = 0.0f, .halfWidth = 5.0f, .halfHeight = 50.0f}}};
    // Wall left face at x = 20 -> circle centre stops at x = 17.
    state = PlayerState{.x = 0.0f, .y = 0.0f, .facingX = 1.0f, .facingY = 0.0f};
    for (std::uint64_t t = 0; t < 6; ++t) {
        const PlayerStep s = stepPlayer(p, state, {.tick = t, .dashPressed = (t == 0)}, wall);
        CHECK(s.invulnerable);
        CHECK(state.x <= 17.0f + 1e-4f);
    }
    CHECK_THAT(state.x, WithinAbs(17.0f, 1e-4f));

    // 6. Oblique 45-degree dash into all 4 borders stops at the border plane (no clamp-masked sliding).
    // Starting 30 u from each border, a 45-degree dash covers 30 u on both axes (42.426 u total),
    // NOT 96/sqrt(2) = 67.882 u along the border.
    for (const auto [sx, sy, fx, fy, ex, ey] : {
             std::array<float, 6>{0.0f, 350.0f, 1.0f, 1.0f, 30.0f, 380.0f},
             std::array<float, 6>{0.0f, -350.0f, -1.0f, -1.0f, -30.0f, -380.0f},
             std::array<float, 6>{350.0f, 0.0f, 1.0f, 1.0f, 380.0f, 30.0f},
             std::array<float, 6>{-350.0f, 0.0f, -1.0f, -1.0f, -380.0f, -30.0f}}) {
        state = PlayerState{.x = sx, .y = sy, .facingX = fx, .facingY = fy};
        for (std::uint64_t t = 0; t < 6; ++t) {
            const PlayerStep s = stepPlayer(p, state, {.tick = t, .dashPressed = (t == 0)}, {});
            CHECK(s.invulnerable);
        }
        CHECK_THAT(state.x, WithinAbs(ex, 1e-3f));
        CHECK_THAT(state.y, WithinAbs(ey, 1e-3f));
    }

    // 7. DIF-M32a-02: parallel dash grazing a wall corner or running along adjacent walls travels full 96 u,
    //    even when a tick ends within 0.002 u of a wall-to-wall junction (y = 28.3358f, x0 = 3.998f).
    for (const float wallLeft : {10.0f, 32.0f, 64.0f, 80.0f}) {
        const std::array<Wall, 1> sideWall{
            {{.centreX = wallLeft + 15.0f, .centreY = 20.0f, .halfWidth = 15.0f, .halfHeight = 10.0f}}};
        state = PlayerState{.x = 0.0f, .y = 7.0f, .facingX = 1.0f, .facingY = 0.0f};
        for (std::uint64_t t = 0; t < 6; ++t) {
            stepPlayer(p, state, {.tick = t, .dashPressed = (t == 0)}, sideWall);
        }
        CHECK_THAT(state.x, WithinAbs(96.0f, 1e-3f));
        CHECK_THAT(state.y, WithinAbs(7.0f, 1e-4f));
    }

    // Two adjacent walls touching at x = 40, starting already in contact (including float micro-rounding).
    const std::array<Wall, 2> adjacentWalls{{
        {.centreX = 25.0f, .centreY = 20.0f, .halfWidth = 15.0f, .halfHeight = 10.0f},
        {.centreX = 60.0f, .centreY = 20.0f, .halfWidth = 20.0f, .halfHeight = 10.0f}
    }};
    for (const float y0 : {7.0f, 7.0f + 1e-5f}) {
        state = PlayerState{.x = 15.0f, .y = y0, .facingX = 1.0f, .facingY = 0.0f};
        for (std::uint64_t t = 0; t < 6; ++t) {
            stepPlayer(p, state, {.tick = t, .dashPressed = (t == 0)}, adjacentWalls);
        }
        CHECK_THAT(state.x - 15.0f, WithinAbs(96.0f, 1e-3f));
    }

    // Explicit junction grazing regression: wall face at y = 28.3358f, junction at x = 20.0f, starting near x = 3.998f.
    const std::array<Wall, 2> junctionWalls{{
        {.centreX = 15.0f, .centreY = 38.3358f, .halfWidth = 5.0f, .halfHeight = 10.0f},
        {.centreX = 70.0f, .centreY = 38.3358f, .halfWidth = 50.0f, .halfHeight = 10.0f}
    }};
    for (const float x0 : {3.996f, 3.998f, 4.000f, 4.002f}) {
        state = PlayerState{.x = x0, .y = 25.3358f, .facingX = 1.0f, .facingY = 0.0f};
        for (std::uint64_t t = 0; t < 6; ++t) {
            stepPlayer(p, state, {.tick = t, .dashPressed = (t == 0)}, junctionWalls);
        }
        CHECK_THAT(state.x - x0, WithinAbs(96.0f, 1e-3f));
    }

    // Giro 3 Obs 1: near-parallel (127, 1) motion (dash and walk) passing within < 0.001 u of a corner must never penetrate
    // the wall on any single tick (neither approaching nor starting in contact).
    const std::array<Wall, 1> cornerObsWall{
        {{.centreX = 30.0f, .centreY = 20.0f, .halfWidth = 10.0f, .halfHeight = 10.0f}}};
    const auto distToObsWall = [&](const PlayerState& st) {
        const float cx = std::clamp(st.x, 20.0f, 40.0f);
        const float cy = std::clamp(st.y, 10.0f, 30.0f);
        return std::hypot(st.x - cx, st.y - cy);
    };
    for (const auto [sx, sy] : {
             std::pair{12.0f, 6.9995f},
             std::pair{18.0f, 6.9995f},
             std::pair{19.9995f, 7.0f},
             std::pair{20.0005f, 7.0f}}) {
        // Dash with (127, 1)
        state = PlayerState{.x = sx, .y = sy};
        for (std::uint64_t t = 0; t < 6; ++t) {
            stepPlayer(p, state, {.tick = t, .moveX = 127, .moveY = 1, .dashPressed = (t == 0)}, cornerObsWall);
            CHECK(distToObsWall(state) >= p.hitRadius - 1e-4f);
        }
        // Walk with (127, 1)
        state = PlayerState{.x = sx, .y = sy};
        for (std::uint64_t t = 0; t < 20; ++t) {
            stepPlayer(p, state, {.tick = t, .moveX = 127, .moveY = 1}, cornerObsWall);
            CHECK(distToObsWall(state) >= p.hitRadius - 1e-4f);
        }
    }
}

TEST_CASE("touchesPlayer honours timing window, ignores invulnerability, and catches dash tunneling", "[gameplay]") {
    const auto& p = kPlayerProfileV1;
    const auto smallDisc = makeHazard(
        1, 10, 100, 120,
        {.shape = core::HazardShape::Disc, .radius = 6.0f},
        {.x = 0.0f, .y = 0.0f});

    // Activation and end boundaries: active in [100, 120), last hitting tick is 119.
    const PlayerState atOrigin{.x = 0.0f, .y = 0.0f};
    const PlayerStep stillAtOrigin{.fromX = 0.0f, .fromY = 0.0f, .invulnerable = true};
    CHECK_FALSE(touchesPlayer(p, stillAtOrigin, atOrigin, smallDisc, 99));
    CHECK(touchesPlayer(p, stillAtOrigin, atOrigin, smallDisc, 100)); // ignores invulnerable (ADR-0011 P-07)
    CHECK(touchesPlayer(p, stillAtOrigin, atOrigin, smallDisc, 119));
    CHECK_FALSE(touchesPlayer(p, stillAtOrigin, atOrigin, smallDisc, 120));

    // Tunneling during dash (16 u/tick): from x = -12 to x = +4 crosses disc at origin (r=6, rP=3 -> sum=9).
    // Note: at x = -12 dist=12 > 9 (miss); at x = +4? Let's use from x=-12 to x=+12 (24 u or from x=-10 to x=+10)
    // With 16 u/tick: from x = -10.0 to x = +6.0? At +6 dist=6 <= 9. Use a thin bar (halfThickness = 1.0) at x=0:
    // from x=-8 to x=+8 (16 u dash!): at x=-8 dist=7 > 3; at x=+8 dist=7 > 3; crosses x=0!
    const auto thinBar = makeHazard(
        2, 10, 100, 120,
        {.shape = core::HazardShape::Bar, .radius = 6.0f, .halfLength = 40.0f, .halfThickness = 1.0f},
        {.x = 0.0f, .y = 0.0f, .angle = static_cast<float>(kPi * 0.5)});
    const PlayerStep dashStep{.fromX = -8.0f, .fromY = 0.0f, .invulnerable = true};
    const PlayerState dashAfter{.x = 8.0f, .y = 0.0f};
    CHECK(touchesPlayer(p, dashStep, dashAfter, thinBar, 100));
}

TEST_CASE("NT-23: Arc and gapped ring collision matches radial end caps and closing-ring fill", "[gameplay]") {
    const auto& p = kPlayerProfileV1; // hitRadius = 3.0

    // Arc centred at origin, middle line radius = 100, halfThickness = 10 -> r_in = 90, r_out = 110.
    // Middle angle = 0, halfSpan = pi / 4 -> radial end cap at angle +45 deg from r=90 to r=110.
    const auto arc = makeHazard(
        3, 0, 80, 120,
        {.shape = core::HazardShape::Arc, .radius = 100.0f, .halfThickness = 10.0f, .halfSpan = static_cast<float>(kPi * 0.25)},
        {.x = 0.0f, .y = 0.0f, .angle = 0.0f});

    // Point just outside the radial end cap at angle 45 deg, distance along tangent 2.9 u (touch) vs 3.1 u (miss).
    // At angle pi/4, radial unit vector is u=(cos(pi/4), sin(pi/4)), outward tangent is n=(-sin(pi/4), cos(pi/4)).
    const double u = std::cos(kPi * 0.25);
    const double nx = -u;
    const double ny = u;
    const auto checkPoint = [&](float x, float y) {
        const PlayerState s{.x = x, .y = y};
        return touchesPlayer(p, {.fromX = x, .fromY = y}, s, arc, 80);
    };

    // Along radial cut at rho = 100 (mid-thickness)
    CHECK(checkPoint(static_cast<float>(100.0 * u + 2.9 * nx), static_cast<float>(100.0 * u + 2.9 * ny)));
    CHECK_FALSE(checkPoint(static_cast<float>(100.0 * u + 3.1 * nx), static_cast<float>(100.0 * u + 3.1 * ny)));

    // Past the outer corner (rho = 110, angle = pi/4): radial corner is sharp, NOT a polar bounding box!
    // At (110*u + 2.2*u + 2.2*nx): distance to corner (110*u, 110*u) is hypot(2.2, 2.2) = 3.111 > 3.0 -> MUST NOT touch!
    CHECK_FALSE(checkPoint(static_cast<float>(112.2 * u + 2.2 * nx), static_cast<float>(112.2 * u + 2.2 * ny)));
    // At distance hypot(2.0, 2.0) = 2.828 < 3.0 -> MUST touch!
    CHECK(checkPoint(static_cast<float>(112.0 * u + 2.0 * nx), static_cast<float>(112.0 * u + 2.0 * ny)));

    // Gapped ring: gap centred at angle 0 with halfSpan = pi/6 (gap covers [-30, +30] deg).
    const auto gappedRing = makeHazard(
        4, 0, 80, 120,
        {.shape = core::HazardShape::Ring, .radius = 100.0f, .halfThickness = 10.0f, .halfSpan = static_cast<float>(kPi / 6.0)},
        {.x = 0.0f, .y = 0.0f, .angle = 0.0f});
    // Right in the middle of the gap at (100, 0): must NOT touch.
    CHECK_FALSE(touchesPlayer(p, {.fromX = 100.0f, .fromY = 0.0f}, {.x = 100.0f, .y = 0.0f}, gappedRing, 80));
    // Opposite the gap at (-100, 0): must touch.
    CHECK(touchesPlayer(p, {.fromX = -100.0f, .fromY = 0.0f}, {.x = -100.0f, .y = 0.0f}, gappedRing, 80));
    // Just past the radial edge of the gap at angle = +pi/6, rho = 100: distance 2.9 into gap touches, 3.1 misses.
    const double gAng = kPi / 6.0;
    const double gx = std::cos(gAng);
    const double gy = std::sin(gAng);
    // Inward into gap is towards angle 0: tangent (+sin(gAng), -cos(gAng))
    CHECK(touchesPlayer(p, {.fromX = static_cast<float>(100.0 * gx + 2.9 * gy), .fromY = static_cast<float>(100.0 * gy - 2.9 * gx)},
                        {.x = static_cast<float>(100.0 * gx + 2.9 * gy), .y = static_cast<float>(100.0 * gy - 2.9 * gx)},
                        gappedRing, 80));
    CHECK_FALSE(touchesPlayer(p, {.fromX = static_cast<float>(100.0 * gx + 3.1 * gy), .fromY = static_cast<float>(100.0 * gy - 3.1 * gx)},
                              {.x = static_cast<float>(100.0 * gx + 3.1 * gy), .y = static_cast<float>(100.0 * gy - 3.1 * gx)},
                              gappedRing, 80));

    // Closing ring (matches arena_renderer.cpp DIF-M32d-02):
    // When radius <= halfThickness (e.g. radius = 5, halfThickness = 10), the inner hole disappears and origin is hit.
    const auto closingRing = makeHazard(
        5, 0, 80, 120,
        {.shape = core::HazardShape::Ring, .radius = 5.0f, .halfThickness = 10.0f, .halfSpan = 0.0f},
        {.x = 0.0f, .y = 0.0f});
    CHECK(touchesPlayer(p, {.fromX = 0.0f, .fromY = 0.0f}, {.x = 0.0f, .y = 0.0f}, closingRing, 80));

    // Once radius + halfThickness <= 0 for the whole step, the ring is gone and never hits.
    const auto vanishedRing = makeHazard(
        6, 0, 80, 120,
        {.shape = core::HazardShape::Ring, .radius = -12.0f, .halfThickness = 10.0f, .halfSpan = 0.0f},
        {.x = 0.0f, .y = 0.0f, .radialVelocity = -1.0f});
    CHECK_FALSE(touchesPlayer(p, {.fromX = 0.0f, .fromY = 0.0f}, {.x = 0.0f, .y = 0.0f}, vanishedRing, 80));

    // Obs 4: bidirectional independent check against the exact SDF formula of arena_renderer.cpp:101-161
    // using hitRadius = 0 so both interior (touch) and exterior (miss) must agree with the drawn shape.
    const auto shaderSignedSdf = [](double px, double py, const core::HazardBody& body, const core::HazardPose& pose) {
        const bool isRing = body.shape == core::HazardShape::Ring;
        const double mid = isRing ? (pose.angle + kPi) : pose.angle;
        const double c = std::cos(mid);
        const double s = std::sin(mid);
        const double dx = px - pose.x;
        const double dy = py - pose.y;
        const double lx = dx * c + dy * s;
        const double ly = -dx * s + dy * c;
        const double rho = std::hypot(lx, ly);
        const double theta = std::atan2(ly, lx);
        const double z = isRing ? (body.halfSpan > 0.0f ? kPi - body.halfSpan : 2.0 * kPi) : body.halfSpan;
        const bool filled = pose.radius <= body.halfThickness;
        const double outer = pose.radius + body.halfThickness;
        const double across = filled ? (rho - outer) : (std::abs(rho - pose.radius) - body.halfThickness);
        const bool closed = z >= kPi;
        const double beyond = std::abs(theta) - z;
        const double ends = closed ? -1e6 : (beyond < -0.5 * kPi ? -rho : rho * std::sin((std::min)(beyond, 0.5 * kPi)));
        return (std::max)(across, ends);
    };
    PlayerProfile zeroHit = p;
    zeroHit.hitRadius = 0.0f;
    const core::HazardPose arcPose = arc.poseAt(80);
    for (int ix = -15; ix <= 15; ++ix) {
        for (int iy = -15; iy <= 15; ++iy) {
            const float cx = static_cast<float>(100.0 * u + static_cast<double>(ix) * 1.2);
            const float cy = static_cast<float>(100.0 * u + static_cast<double>(iy) * 1.2);
            const double sdf = shaderSignedSdf(cx, cy, arc.body, arcPose);
            if (std::abs(sdf) > 1e-4) {
                const PlayerState s{.x = cx, .y = cy};
                CHECK(touchesPlayer(zeroHit, {.fromX = cx, .fromY = cy}, s, arc, 80) == (sdf <= 0.0));
            }
        }
    }
    const core::HazardPose ringPose = gappedRing.poseAt(80);
    for (int ix = -15; ix <= 15; ++ix) {
        for (int iy = -15; iy <= 15; ++iy) {
            const float cx = static_cast<float>(100.0 * gx + static_cast<double>(ix) * 1.2);
            const float cy = static_cast<float>(100.0 * gy + static_cast<double>(iy) * 1.2);
            const double sdf = shaderSignedSdf(cx, cy, gappedRing.body, ringPose);
            if (std::abs(sdf) > 1e-4) {
                const PlayerState s{.x = cx, .y = cy};
                CHECK(touchesPlayer(zeroHit, {.fromX = cx, .fromY = cy}, s, gappedRing, 80) == (sdf <= 0.0));
            }
        }
    }
}

TEST_CASE("touchesPlayer matches dense independent oracle across randomized rotating/radial hazards (seed >= 100)",
          "[gameplay]") {
    const auto& p = kPlayerProfileV1;
    int totalCases = 0;
    int trueCases = 0;

    for (std::uint64_t seed : {100ULL, 101ULL, 102ULL, 103ULL}) {
        for (int i = 0; i < 120; ++i) {
            const std::uint32_t base = static_cast<std::uint32_t>(i * 16);
            const auto shape = static_cast<core::HazardShape>(i % 4);
            core::HazardBody body{};
            body.shape = shape;
            if (shape == core::HazardShape::Disc) {
                body.radius = randFloat(seed, base + 0, 6.0f, 32.0f);
            } else if (shape == core::HazardShape::Bar) {
                body.halfLength = randFloat(seed, base + 0, 20.0f, 160.0f);
                body.halfThickness = randFloat(seed, base + 1, 3.0f, 14.0f);
            } else {
                body.radius = randFloat(seed, base + 0, 15.0f, 180.0f);
                body.halfThickness = randFloat(seed, base + 1, 3.0f, 14.0f);
                body.halfSpan = shape == core::HazardShape::Ring ? randFloat(seed, base + 2, 0.0f, 0.8f)
                                                                 : randFloat(seed, base + 2, 0.25f, 2.5f);
            }

            const core::HazardMotion motion{
                .x = randFloat(seed, base + 3, -160.0f, 160.0f),
                .y = randFloat(seed, base + 4, -160.0f, 160.0f),
                .angle = randFloat(seed, base + 5, -3.14f, 3.14f),
                .velocityX = randFloat(seed, base + 6, -4.0f, 4.0f),
                .velocityY = randFloat(seed, base + 7, -4.0f, 4.0f),
                .angularVelocity = randFloat(seed, base + 8, -0.35f, 0.35f),
                .radialVelocity = shape == core::HazardShape::Bar ? 0.0f : randFloat(seed, base + 9, -6.0f, 6.0f)
            };

            const auto h = makeHazard(static_cast<std::uint64_t>(i + 1), 0, 80, 160, body, motion);
            const bool isDash = (i % 3 == 0);
            const float fx = randFloat(seed, base + 10, -180.0f, 180.0f);
            const float fy = randFloat(seed, base + 11, -180.0f, 180.0f);
            const float moveAngle = randFloat(seed, base + 12, -3.14f, 3.14f);
            const float speed = isDash ? 16.0f : 2.0f;
            const PlayerStep step{.fromX = fx, .fromY = fy, .invulnerable = isDash};
            const PlayerState after{.x = fx + speed * std::cos(moveAngle), .y = fy + speed * std::sin(moveAngle)};

            const std::uint64_t tick = 80ULL + static_cast<std::uint64_t>(i % 15);
            const bool got = touchesPlayer(p, step, after, h, tick);
            const double oracleSigned = denseMinDistance(p, step, after, h, tick);

            if (oracleSigned <= -1e-4) {
                INFO("seed=" << seed << " i=" << i << " shape=" << static_cast<int>(shape) << " oracle=" << oracleSigned);
                CHECK(got); // Zero false negatives!
            }
            if (oracleSigned >= 0.01) {
                INFO("seed=" << seed << " i=" << i << " shape=" << static_cast<int>(shape) << " oracle=" << oracleSigned);
                CHECK_FALSE(got); // Zero false positives outside 0.01 u margin
            }
            ++totalCases;
            if (got) ++trueCases;
        }
    }
    CHECK(totalCases == 480);
    CHECK(trueCases > 0);
    CHECK(trueCases < totalCases);
}

TEST_CASE("touchesPlayer fails conservatively to true when budget exhausts on a non-touching rotating arc, and includes player speed in L",
          "[gameplay]") {
    const auto& p = kPlayerProfileV1;

    // 1. DIF-M32a-03 row 9: L must include player velocity vp!
    // Thin arc at r = 100.5, halfThickness = 0.5 -> [100, 101]. Player dashes radially from x=104.5 to x=88.5.
    // At s=0 (d=3.5), s=0.5 (x=96.5, d=3.5) and s=1 (d=11.5) the player is outside rP=3,
    // yet at s=0.25 (x=100.5) the player crosses straight through the arc!
    const auto thinArc = makeHazard(
        98, 0, 80, 120,
        {.shape = core::HazardShape::Arc, .radius = 100.5f, .halfThickness = 0.5f, .halfSpan = 1.0f},
        {.x = 0.0f, .y = 0.0f, .angle = 0.0f, .angularVelocity = 0.001f});
    const PlayerStep dashAcross{.fromX = 104.5f, .fromY = 0.0f, .invulnerable = true};
    const PlayerState afterAcross{.x = 88.5f, .y = 0.0f};
    CHECK(touchesPlayer(p, dashAcross, afterAcross, thinArc, 80));

    // 2. DIF-M32a-03 row 1: rotating arc + player tracking just outside its radial end cap (~0.03 u clearance across [0, 1]).
    // Because d(s) stays nearly flat around +0.03 u while L ~= 16.5 u/tick, every sub-interval has lb < 0 until
    // hw < 0.03/16.5, so the 128-evaluation budget MUST exhaust and conservatively return true (never silent false).
    const auto fastArc = makeHazard(
        99, 0, 80, 120,
        {.shape = core::HazardShape::Arc, .radius = 200.0f, .halfThickness = 12.0f, .halfSpan = 0.5f},
        {.x = 0.0f, .y = 0.0f, .angle = 0.0f, .angularVelocity = 0.04f});
    // End cap rotates from angle 0.50 to 0.54; offset radially by +3.035 u (just outside hitRadius=3.0) along mid-angle 0.52.
    const double nAng = 0.52 + kPi * 0.5;
    const double offX = 3.035 * std::cos(nAng);
    const double offY = 3.035 * std::sin(nAng);
    const PlayerStep trackNear{.fromX = static_cast<float>(200.0 * std::cos(0.50) + offX),
                               .fromY = static_cast<float>(200.0 * std::sin(0.50) + offY)};
    const PlayerState trackAfter{.x = static_cast<float>(200.0 * std::cos(0.54) + offX),
                                 .y = static_cast<float>(200.0 * std::sin(0.54) + offY)};
    REQUIRE(denseMinDistance(p, trackNear, trackAfter, fastArc, 80) > 0.015);
    CHECK(touchesPlayer(p, trackNear, trackAfter, fastArc, 80));

    // 3. DIF-M32a-07: targeted hand-crafted falsification cases for rotation, gapped ring, and threat velocity in L:
    // 3a. Rotating bar that misses at s = 0, 0.5, 1 but sweeps straight across the player at s = 0.25.
    const auto rotBar = makeHazard(
        101, 0, 80, 120,
        {.shape = core::HazardShape::Bar, .halfLength = 100.0f, .halfThickness = 1.0f},
        {.x = 0.0f, .y = 0.0f, .angle = 0.0f, .angularVelocity = 0.8f});
    const float rbx = static_cast<float>(80.0 * std::cos(0.20));
    const float rby = static_cast<float>(80.0 * std::sin(0.20));
    CHECK(touchesPlayer(p, {.fromX = rbx, .fromY = rby}, {.x = rbx, .y = rby}, rotBar, 80));

    // 3b. Gapped ring rotating with the player sitting inside the gap for the whole step (must NOT treat as closed ring).
    const auto gapStayRing = makeHazard(
        102, 0, 80, 120,
        {.shape = core::HazardShape::Ring, .radius = 100.0f, .halfThickness = 4.0f, .halfSpan = 0.30f},
        {.x = 0.0f, .y = 0.0f, .angle = 0.0f, .angularVelocity = 0.20f});
    const float gsx = static_cast<float>(100.0 * std::cos(0.10));
    const float gsy = static_cast<float>(100.0 * std::sin(0.10));
    CHECK_FALSE(touchesPlayer(p, {.fromX = gsx, .fromY = gsy}, {.x = gsx, .y = gsy}, gapStayRing, 80));

    // 3c. Gapped ring with a wide gap whose solid band sweeps over the player only at s = 0.25 (fails if dTheta omitted).
    const auto rotGapRing = makeHazard(
        103, 0, 80, 120,
        {.shape = core::HazardShape::Ring, .radius = 100.0f, .halfThickness = 4.0f, .halfSpan = 3.00f},
        {.x = 0.0f, .y = 0.0f, .angle = 0.0f, .angularVelocity = 1.6f});
    const float rgx = static_cast<float>(100.0 * std::cos(kPi + 0.40));
    const float rgy = static_cast<float>(100.0 * std::sin(kPi + 0.40));
    CHECK(touchesPlayer(p, {.fromX = rgx, .fromY = rgy}, {.x = rgx, .y = rgy}, rotGapRing, 80));

    // 3d. Fast-translating arc that misses at s = 0, 0.5, 1 but sweeps past the origin at s = 0.225 (fails if vh omitted).
    const auto fastTransArc = makeHazard(
        104, 0, 80, 120,
        {.shape = core::HazardShape::Arc, .radius = 20.0f, .halfThickness = 1.0f, .halfSpan = 1.0f},
        {.x = -24.5f, .y = 0.0f, .angle = 0.0f, .velocityX = 20.0f, .angularVelocity = 0.001f});
    CHECK(touchesPlayer(p, {.fromX = 0.0f, .fromY = 0.0f}, {.x = 0.0f, .y = 0.0f}, fastTransArc, 80));

    // 3e. Extreme angular velocity bar from Giro 1 (80 rad/tick): crosses and actually hits the Seme
    // (budget exhaustion on a non-touching case is covered by fastArc above).
    const auto extremeBar = makeHazard(
        105, 0, 80, 120,
        {.shape = core::HazardShape::Bar, .halfLength = 150.0f, .halfThickness = 4.0f},
        {.x = 0.0f, .y = 0.0f, .angle = 0.0f, .angularVelocity = 80.0f});
    CHECK(touchesPlayer(p, {.fromX = 0.0f, .fromY = 100.0f}, {.x = 0.0f, .y = 100.0f}, extremeBar, 80));
}

TEST_CASE("stepPlayer and touchesPlayer perform zero heap allocations", "[gameplay]") {
    const auto& p = kPlayerProfileV1;
    const std::array<Wall, 2> walls{{
        {.centreX = 20.0f, .centreY = 0.0f, .halfWidth = 8.0f, .halfHeight = 40.0f},
        {.centreX = -40.0f, .centreY = 30.0f, .halfWidth = 15.0f, .halfHeight = 15.0f}
    }};
    const auto rotatingArc = makeHazard(
        7, 0, 80, 200,
        {.shape = core::HazardShape::Arc, .radius = 80.0f, .halfThickness = 6.0f, .halfSpan = 0.8f},
        {.x = 0.0f, .y = 0.0f, .angularVelocity = 0.15f, .radialVelocity = 0.5f});
    const auto movingDisc = makeHazard(
        8, 0, 80, 200,
        {.shape = core::HazardShape::Disc, .radius = 8.0f},
        {.x = -20.0f, .y = 10.0f, .velocityX = 1.5f, .velocityY = -0.5f});

    PlayerState state{.x = 8.0f, .y = 0.0f};
    test::AllocationScope allocs;
    for (std::uint64_t t = 80; t < 100; ++t) {
        const PlayerStep step = stepPlayer(p, state, {.tick = t, .moveX = 127, .moveY = 90, .dashPressed = (t == 85)}, walls);
        (void)touchesPlayer(p, step, state, rotatingArc, t);
        (void)touchesPlayer(p, step, state, movingDisc, t);
    }
    CHECK(allocs.count() == 0);
}

TEST_CASE("Full-pool collision + player step benchmark stays well below 1 ms per tick", "[gameplay][perf]") {
    const auto& p = kPlayerProfileV1;
    std::vector<core::PlannedHazard> hazards;
    hazards.reserve(core::kDiscPoolCapacity + core::kExtendedPoolCapacity);

    constexpr std::uint64_t kSeed = 110; // >= 100
    for (std::size_t i = 0; i < core::kDiscPoolCapacity; ++i) {
        const auto b = static_cast<std::uint32_t>(i * 8);
        hazards.push_back(makeHazard(
            static_cast<std::uint64_t>(i + 1), 0, 80, 500,
            {.shape = core::HazardShape::Disc, .radius = randFloat(kSeed, b, 6.0f, 18.0f)},
            {.x = randFloat(kSeed, b + 1, -340.0f, 340.0f),
             .y = randFloat(kSeed, b + 2, -340.0f, 340.0f),
             .velocityX = randFloat(kSeed, b + 3, -2.5f, 2.5f),
             .velocityY = randFloat(kSeed, b + 4, -2.5f, 2.5f)}));
    }
    for (std::size_t i = 0; i < core::kExtendedPoolCapacity; ++i) {
        const auto b = static_cast<std::uint32_t>(10'000 + i * 8);
        const core::HazardShape sh = (i % 3 == 0) ? core::HazardShape::Bar
                                                  : ((i % 3 == 1) ? core::HazardShape::Ring : core::HazardShape::Arc);
        core::HazardBody body{.shape = sh};
        if (sh == core::HazardShape::Bar) {
            body.halfLength = randFloat(kSeed, b, 30.0f, 120.0f);
            body.halfThickness = randFloat(kSeed, b + 1, 4.0f, 10.0f);
        } else {
            body.radius = randFloat(kSeed, b, 40.0f, 220.0f);
            body.halfThickness = randFloat(kSeed, b + 1, 4.0f, 10.0f);
            body.halfSpan = sh == core::HazardShape::Ring ? randFloat(kSeed, b + 2, 0.0f, 0.6f)
                                                          : randFloat(kSeed, b + 2, 0.3f, 1.8f);
        }
        hazards.push_back(makeHazard(
            static_cast<std::uint64_t>(core::kDiscPoolCapacity + i + 1), 0, 80, 500, body,
            {.x = randFloat(kSeed, b + 3, -200.0f, 200.0f),
             .y = randFloat(kSeed, b + 4, -200.0f, 200.0f),
             .angle = randFloat(kSeed, b + 5, -3.14f, 3.14f),
             .velocityX = randFloat(kSeed, b + 6, -1.5f, 1.5f),
             .velocityY = randFloat(kSeed, b + 7, -1.5f, 1.5f),
             .angularVelocity = randFloat(kSeed, b + 8, -0.05f, 0.05f),
             .radialVelocity = sh == core::HazardShape::Bar ? 0.0f : randFloat(kSeed, b + 9, -1.5f, 1.5f)}));
    }

    const std::array<Wall, 16> walls{{
        {-300, -300, 10, 10}, {-100, -300, 10, 10}, {100, -300, 10, 10}, {300, -300, 10, 10},
        {-300, -100, 10, 10}, {-100, -100, 10, 10}, {100, -100, 10, 10}, {300, -100, 10, 10},
        {-300, 100, 10, 10},  {-100, 100, 10, 10},  {100, 100, 10, 10},  {300, 100, 10, 10},
        {-300, 300, 10, 10},  {-100, 300, 10, 10},  {100, 300, 10, 10},  {300, 300, 10, 10},
    }};

    PlayerState state{};
    std::size_t hitCount = 0;
    // Warmup
    for (std::uint64_t t = 80; t < 100; ++t) {
        const PlayerStep s = stepPlayer(p, state, {.tick = t, .moveX = 127, .moveY = 64, .dashPressed = (t == 80)}, walls);
        for (const auto& h : hazards) {
            if (touchesPlayer(p, s, state, h, t)) ++hitCount;
        }
    }

    constexpr std::size_t kMeasuredTicks = 200;
    std::vector<double> tickMs;
    tickMs.reserve(kMeasuredTicks);
    for (std::uint64_t t = 100; t < 100 + kMeasuredTicks; ++t) {
        const auto t0 = std::chrono::steady_clock::now();
        const PlayerStep s = stepPlayer(p, state, {.tick = t, .moveX = 127, .moveY = -80, .dashPressed = (t == 150)}, walls);
        for (const auto& h : hazards) {
            if (touchesPlayer(p, s, state, h, t)) ++hitCount;
        }
        const auto t1 = std::chrono::steady_clock::now();
        tickMs.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
    }

    std::sort(tickMs.begin(), tickMs.end());
    const double medianMs = tickMs[kMeasuredTicks / 2];
    const double p95Ms = tickMs[(kMeasuredTicks * 95) / 100];
    const double maxMs = tickMs.back();
    std::printf("[perf] full-pool stepPlayer + 640 touchesPlayer (512 discs + 128 extended, 16 walls): "
                "median=%.4f ms, p95=%.4f ms, max=%.4f ms (hits=%zu)\n",
                medianMs, p95Ms, maxMs, hitCount);

    CHECK(hitCount < kMeasuredTicks * hazards.size());
    CHECK(p95Ms < 1.0);

    // Obs 3: 128 rotating arcs inside the radial band with angular end cap 0.01 u outside contact at s=1 of tick 80
    // (resolved within the angular branch-and-bound without radial pruning, before budget exhaustion).
    std::vector<core::PlannedHazard> nearArcs;
    nearArcs.reserve(core::kExtendedPoolCapacity);
    for (std::size_t i = 0; i < core::kExtendedPoolCapacity; ++i) {
        nearArcs.push_back(makeHazard(
            static_cast<std::uint64_t>(2000 + i), 0, 80, 500,
            {.shape = core::HazardShape::Arc, .radius = 100.0f, .halfThickness = 8.0f, .halfSpan = 0.4f},
            {.x = 0.0f, .y = 0.0f, .angle = -0.4f - 0.015f - 0.0301f, .angularVelocity = 0.015f}));
    }
    const PlayerStep nearStep{.fromX = 100.0f, .fromY = 0.0f};
    const PlayerState nearAfter{.x = 100.0f, .y = 0.0f};
    std::vector<double> nearMs;
    nearMs.reserve(100);
    std::size_t nearHits = 0;
    for (int iter = 0; iter < 100; ++iter) {
        const auto t0 = std::chrono::steady_clock::now();
        for (const auto& h : nearArcs) {
            if (touchesPlayer(p, nearStep, nearAfter, h, 80)) ++nearHits;
        }
        const auto t1 = std::chrono::steady_clock::now();
        nearMs.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
    }
    std::sort(nearMs.begin(), nearMs.end());
    const double nearP95 = nearMs[95];
    std::printf("[perf] adversarial 128 near-contact rotating arcs: median=%.4f ms, p95=%.4f ms, max=%.4f ms (hits=%zu)\n",
                nearMs[50], nearP95, nearMs.back(), nearHits);
    CHECK(nearP95 < 1.0);
}
