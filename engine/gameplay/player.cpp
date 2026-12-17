#include "player.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>

namespace cymatica::gameplay {

namespace {

constexpr double kPi = std::numbers::pi_v<double>;
constexpr double kTau = 2.0 * kPi;
constexpr double kContactEps = 1e-6;
constexpr double kGrazingEps = 5e-5;
constexpr double kTangencyCos = 1e-4;
constexpr double kDirEps = 1e-12;
constexpr int kMaxSlideIterations = 4;

// Conservative Lipschitz branch-and-bound parameters for non-linear sweeps (rotating bar, ring, arc).
constexpr double kSweepToleranceU = 1e-3;
constexpr std::size_t kMaxSweepEvaluations = 128;
constexpr std::size_t kMaxSweepQueue = 64;

struct SweepHit {
    bool hit{false};
    double t{1.0};
    double nx{0.0};
    double ny{0.0};
    double clearance{0.0};
};

void considerCandidate(SweepHit& best, double t, double nx, double ny, double clearance) noexcept {
    if (t < 0.0) t = 0.0;
    if (t > 1.0) return;
    if (!best.hit || t < best.t - 1e-12 || (std::abs(t - best.t) <= 1e-12 && clearance < best.clearance)) {
        best.hit = true;
        best.t = t;
        best.nx = nx;
        best.ny = ny;
        best.clearance = clearance;
    }
}

void sweepBorderPlane(SweepHit& best, double pos, double vel, double totalSpeed, double limit, double sign,
                      bool xAxis) noexcept {
    // Half-space constraint: sign * pos >= -limit  <=>  clearance = sign * pos + limit >= 0
    // Normal points inwards: (sign, 0) for xAxis, (0, sign) for yAxis.
    const double clearance = sign * pos + limit;
    const double vn = sign * vel;
    const double nx = xAxis ? sign : 0.0;
    const double ny = xAxis ? 0.0 : sign;

    if (clearance <= kContactEps) {
        if (vn < -kTangencyCos * totalSpeed || (clearance < -kGrazingEps && vn < -kDirEps)) {
            considerCandidate(best, 0.0, nx, ny, clearance);
        }
        return;
    }

    if (vn < -kDirEps) {
        const double nextClearance = clearance + vn;
        if (nextClearance <= 0.0) {
            const double t = clearance / (-vn);
            considerCandidate(best, t, nx, ny, 0.0);
        }
    }
}

void sweepSegment(SweepHit& best, double px, double py, double dx, double dy, double totalSpeed, double lineCoord,
                  double minOrtho, double maxOrtho, double nx, double ny, bool vertical) noexcept {
    const double posAlongNormal = vertical ? px : py;
    const double velAlongNormal = vertical ? dx : dy;
    const double posOrtho = vertical ? py : px;
    const double velOrtho = vertical ? dy : dx;

    // Approach from the outside along normal (vel · normal < 0); ignore near-tangent grazing motion.
    const double vn = velAlongNormal * (vertical ? nx : ny);
    if (vn >= -kTangencyCos * totalSpeed) return;

    const double distToPlane = (posAlongNormal - lineCoord) * (vertical ? nx : ny);
    if (distToPlane < -kContactEps) return;

    const double t = distToPlane <= 0.0 ? 0.0 : distToPlane / (-vn);
    if (t < 0.0 || t > 1.0) return;

    const double hitOrtho = posOrtho + t * velOrtho;
    if (hitOrtho >= minOrtho - 1e-9 && hitOrtho <= maxOrtho + 1e-9) {
        considerCandidate(best, t, nx, ny, 0.0);
    }
}

void sweepCornerCircle(SweepHit& best, double px, double py, double dx, double dy, double totalSpeed, double cx,
                       double cy, double radius) noexcept {
    if (radius <= 0.0 || totalSpeed <= kDirEps) return;
    const double ox = px - cx;
    const double oy = py - cy;
    const double a = dx * dx + dy * dy;
    if (a <= 1e-18) return;
    const double b = ox * dx + oy * dy;
    if (b >= 0.0) return; // moving away or tangent
    const double c = ox * ox + oy * oy - radius * radius;
    if (c <= 0.0) return; // already handled in initial-contact check

    // Ignore segments that merely graze the corner circle within kGrazingEps (DIF-M32a-02).
    const double cross = ox * dy - oy * dx;
    if (std::abs(cross) / totalSpeed >= radius - kGrazingEps) return;

    const double disc = b * b - a * c;
    if (disc < 0.0) return;

    const double t = (-b - std::sqrt(disc)) / a;
    if (t < 0.0 || t > 1.0) return;

    const double hx = ox + t * dx;
    const double hy = oy + t * dy;
    const double len = std::hypot(hx, hy);
    if (len <= kDirEps) return;
    const double nx = hx / len;
    const double ny = hy / len;
    if (dx * nx + dy * ny >= -kTangencyCos * totalSpeed) return;
    considerCandidate(best, t, nx, ny, 0.0);
}

void sweepWall(SweepHit& best, double px, double py, double dx, double dy, double totalSpeed, double radius,
               const Wall& wall) noexcept {
    const double cx = static_cast<double>(wall.centreX);
    const double cy = static_cast<double>(wall.centreY);
    const double hw = std::max(0.0, static_cast<double>(wall.halfWidth));
    const double hh = std::max(0.0, static_cast<double>(wall.halfHeight));
    const double minX = cx - hw;
    const double maxX = cx + hw;
    const double minY = cy - hh;
    const double maxY = cy + hh;

    // Signed clearance and outward normal from the wall rectangle to the circle centre.
    const double closestX = std::clamp(px, minX, maxX);
    const double closestY = std::clamp(py, minY, maxY);
    const double diffX = px - closestX;
    const double diffY = py - closestY;
    const double dist = std::hypot(diffX, diffY);

    double nx = 0.0;
    double ny = 0.0;
    double clearance = 0.0;
    if (dist > kDirEps) {
        nx = diffX / dist;
        ny = diffY / dist;
        clearance = dist - radius;
    } else {
        // Centre lies inside or on the rectangle: push out towards the nearest face.
        const double dLeft = px - minX;
        const double dRight = maxX - px;
        const double dTop = py - minY;
        const double dBottom = maxY - py;
        double minPen = dLeft;
        nx = -1.0;
        ny = 0.0;
        if (dRight < minPen) {
            minPen = dRight;
            nx = 1.0;
            ny = 0.0;
        }
        if (dTop < minPen) {
            minPen = dTop;
            nx = 0.0;
            ny = -1.0;
        }
        if (dBottom < minPen) {
            minPen = dBottom;
            nx = 0.0;
            ny = 1.0;
        }
        clearance = -radius - minPen;
    }

    // Because a rounded rectangle is convex, when starting in contact (clearance <= eps) and moving
    // parallel or outwards (v · n >= -kTangencyCos * speed), the segment cannot re-enter this wall.
    // Also ignore near-tangent grazing across a corner vertex even when starting within kContactEps.
    if (clearance <= kContactEps) {
        if (dist > kDirEps && std::abs(diffX) > kDirEps && std::abs(diffY) > kDirEps && totalSpeed > kDirEps) {
            const double minDistToCorner = std::abs(diffX * dy - diffY * dx) / totalSpeed;
            if (minDistToCorner >= radius - kGrazingEps) {
                return;
            }
        }
        const double vn = dx * nx + dy * ny;
        if (vn < -kTangencyCos * totalSpeed || (clearance < -kGrazingEps && vn < -kDirEps)) {
            considerCandidate(best, 0.0, nx, ny, clearance);
        }
        return;
    }

    // Strictly outside: sweep against the 4 offset faces and 4 corner circles of radius R.
    sweepSegment(best, px, py, dx, dy, totalSpeed, minX - radius, minY, maxY, -1.0, 0.0, true);
    sweepSegment(best, px, py, dx, dy, totalSpeed, maxX + radius, minY, maxY, 1.0, 0.0, true);
    sweepSegment(best, px, py, dx, dy, totalSpeed, minY - radius, minX, maxX, 0.0, -1.0, false);
    sweepSegment(best, px, py, dx, dy, totalSpeed, maxY + radius, minX, maxX, 0.0, 1.0, false);

    sweepCornerCircle(best, px, py, dx, dy, totalSpeed, minX, minY, radius);
    sweepCornerCircle(best, px, py, dx, dy, totalSpeed, maxX, minY, radius);
    sweepCornerCircle(best, px, py, dx, dy, totalSpeed, minX, maxY, radius);
    sweepCornerCircle(best, px, py, dx, dy, totalSpeed, maxX, maxY, radius);
}

SweepHit sweepCircle(double px, double py, double dx, double dy, double radius, double centreLimit,
                     std::span<const Wall> walls) noexcept {
    SweepHit best;
    const double totalSpeed = std::hypot(dx, dy);
    sweepBorderPlane(best, px, dx, totalSpeed, centreLimit, 1.0, true);   // x >= -L
    sweepBorderPlane(best, px, dx, totalSpeed, centreLimit, -1.0, true);  // x <= +L
    sweepBorderPlane(best, py, dy, totalSpeed, centreLimit, 1.0, false);  // y >= -L
    sweepBorderPlane(best, py, dy, totalSpeed, centreLimit, -1.0, false); // y <= +L
    for (const Wall& w : walls) {
        sweepWall(best, px, py, dx, dy, totalSpeed, radius, w);
    }
    return best;
}

[[nodiscard]] std::uint64_t saturatingAddU64(std::uint64_t a, std::uint64_t b) noexcept {
    return a <= (std::numeric_limits<std::uint64_t>::max)() - b ? a + b : (std::numeric_limits<std::uint64_t>::max)();
}

// Segment [p0, p0 + dp] vs axis-aligned box [-hx, hx] x [-hy, hy].
bool segmentIntersectsAabb(double p0x, double p0y, double dpx, double dpy, double hx, double hy) noexcept {
    if (hx < 0.0 || hy < 0.0) return false;
    double tMin = 0.0;
    double tMax = 1.0;

    const auto clipAxis = [&](double p, double d, double bound) -> bool {
        if (std::abs(d) <= kDirEps) {
            return std::abs(p) <= bound;
        }
        double t1 = (-bound - p) / d;
        double t2 = (bound - p) / d;
        if (t1 > t2) std::swap(t1, t2);
        tMin = (std::max)(tMin, t1);
        tMax = (std::min)(tMax, t2);
        return tMin <= tMax;
    };

    return clipAxis(p0x, dpx, hx) && clipAxis(p0y, dpy, hy);
}

bool segmentIntersectsCircle(double p0x, double p0y, double dpx, double dpy, double cx, double cy, double r) noexcept {
    const double ox = p0x - cx;
    const double oy = p0y - cy;
    const double r2 = r * r;
    const double a = dpx * dpx + dpy * dpy;
    if (a <= 1e-18) {
        return ox * ox + oy * oy <= r2;
    }
    const double s = std::clamp(-(ox * dpx + oy * dpy) / a, 0.0, 1.0);
    const double rx = ox + s * dpx;
    const double ry = oy + s * dpy;
    return rx * rx + ry * ry <= r2;
}

bool touchesDiscAnalytic(double rP, double fx, double fy, double tx, double ty, const core::HazardPose& a,
                         const core::HazardPose& b) noexcept {
    const double ra = static_cast<double>(a.radius);
    const double rb = static_cast<double>(b.radius);
    const double dr = rb - ra;

    double sLo = 0.0;
    double sHi = 1.0;
    if (std::abs(dr) <= kDirEps) {
        if (ra <= 0.0) return false;
    } else if (dr > 0.0) {
        sLo = (std::max)(0.0, -ra / dr);
        if (sLo >= sHi) return false;
    } else {
        sHi = (std::min)(1.0, -ra / dr);
        if (sLo >= sHi) return false;
    }

    const double dx0 = fx - static_cast<double>(a.x);
    const double dy0 = fy - static_cast<double>(a.y);
    const double ddx = (tx - fx) - (static_cast<double>(b.x) - static_cast<double>(a.x));
    const double ddy = (ty - fy) - (static_cast<double>(b.y) - static_cast<double>(a.y));
    const double sr0 = rP + ra;

    const double qa = ddx * ddx + ddy * ddy - dr * dr;
    const double qb = dx0 * ddx + dy0 * ddy - sr0 * dr;
    const double qc = dx0 * dx0 + dy0 * dy0 - sr0 * sr0;

    const auto eval = [&](double s) { return (qa * s + 2.0 * qb) * s + qc; };
    if (eval(sLo) <= 0.0 || eval(sHi) <= 0.0) return true;
    if (qa > 1e-18) {
        const double sMin = -qb / qa;
        if (sMin > sLo && sMin < sHi && eval(sMin) <= 0.0) return true;
    }
    return false;
}

bool touchesStationaryAngleBar(double rP, double fx, double fy, double tx, double ty, const core::HazardBody& body,
                               const core::HazardPose& a, const core::HazardPose& b) noexcept {
    const double hl = static_cast<double>(body.halfLength);
    const double ht = static_cast<double>(body.halfThickness);
    if (hl < 0.0 || ht < 0.0) return false;

    const double rel0x = fx - static_cast<double>(a.x);
    const double rel0y = fy - static_cast<double>(a.y);
    const double rel1x = tx - static_cast<double>(b.x);
    const double rel1y = ty - static_cast<double>(b.y);

    const double cosA = std::cos(static_cast<double>(a.angle));
    const double sinA = std::sin(static_cast<double>(a.angle));
    const double p0x = rel0x * cosA + rel0y * sinA;
    const double p0y = -rel0x * sinA + rel0y * cosA;
    const double p1x = rel1x * cosA + rel1y * sinA;
    const double p1y = -rel1x * sinA + rel1y * cosA;
    const double dpx = p1x - p0x;
    const double dpy = p1y - p0y;

    // Exact Minkowski sum of AABB [-hl, hl] x [-ht, ht] and circle of radius rP.
    if (segmentIntersectsAabb(p0x, p0y, dpx, dpy, hl + rP, ht)) return true;
    if (segmentIntersectsAabb(p0x, p0y, dpx, dpy, hl, ht + rP)) return true;
    if (rP > 0.0) {
        for (const double sx : {-hl, hl}) {
            for (const double sy : {-ht, ht}) {
                if (segmentIntersectsCircle(p0x, p0y, dpx, dpy, sx, sy, rP)) return true;
            }
        }
    }
    return false;
}

// Exact Euclidean distance from point (px, py) to the threat shape at `pose`, matching arena_renderer.cpp SDF.
double distancePointToShape(double px, double py, const core::HazardBody& body, double hx, double hy, double hAngle,
                            double hRadius) noexcept {
    const double dx = px - hx;
    const double dy = py - hy;

    if (body.shape == core::HazardShape::Bar) {
        const double cosA = std::cos(hAngle);
        const double sinA = std::sin(hAngle);
        const double lx = dx * cosA + dy * sinA;
        const double ly = -dx * sinA + dy * cosA;
        const double qx = (std::max)(std::abs(lx) - static_cast<double>(body.halfLength), 0.0);
        const double qy = (std::max)(std::abs(ly) - static_cast<double>(body.halfThickness), 0.0);
        return std::hypot(qx, qy);
    }

    // Ring or Arc: matches arena_renderer.cpp:101-161 (radial end caps, hole closes when radius <= halfThickness).
    const double halfThick = static_cast<double>(body.halfThickness);
    const double outer = hRadius + halfThick;
    if (outer <= 0.0) return (std::numeric_limits<double>::infinity)();

    const bool isRing = body.shape == core::HazardShape::Ring;
    const double halfSpan = static_cast<double>(body.halfSpan);
    const double halfAngle = isRing ? (halfSpan > 0.0 ? kPi - halfSpan : kTau) : halfSpan;
    if (halfAngle <= 0.0) return (std::numeric_limits<double>::infinity)();

    const double midAngle = isRing ? (hAngle + kPi) : hAngle;
    const double cosA = std::cos(midAngle);
    const double sinA = std::sin(midAngle);
    const double lx = dx * cosA + dy * sinA;
    const double ly = -dx * sinA + dy * cosA;

    const double rIn = (std::max)(0.0, hRadius - halfThick);
    const double rho = std::hypot(lx, ly);

    if (halfAngle >= kPi) {
        if (rho < rIn) return rIn - rho;
        if (rho > outer) return rho - outer;
        return 0.0;
    }

    const double theta = rho > 0.0 ? std::atan2(ly, lx) : 0.0;
    if (std::abs(theta) <= halfAngle || (rho == 0.0 && rIn == 0.0)) {
        if (rho < rIn) return rIn - rho;
        if (rho > outer) return rho - outer;
        return 0.0;
    }

    // Closest point on the radial end cap segment at angle +-halfAngle, radius in [rIn, outer].
    const double ay = std::abs(ly);
    const double ux = std::cos(halfAngle);
    const double uy = std::sin(halfAngle);
    const double proj = std::clamp(lx * ux + ay * uy, rIn, outer);
    return std::hypot(lx - proj * ux, ay - proj * uy);
}

// Angular-invariant bounding distance: closed annulus [r_in, r_out] for Ring/Arc, circumscribed disc for Bar.
double distancePointToAngularBound(double px, double py, const core::HazardBody& body, double hx, double hy,
                                   double hRadius) noexcept {
    const double rho = std::hypot(px - hx, py - hy);
    if (body.shape == core::HazardShape::Bar) {
        const double rMax = std::hypot(static_cast<double>(body.halfLength), static_cast<double>(body.halfThickness));
        return (std::max)(0.0, rho - rMax);
    }
    const double halfThick = static_cast<double>(body.halfThickness);
    const double outer = hRadius + halfThick;
    if (outer <= 0.0) return (std::numeric_limits<double>::infinity)();
    const double rIn = (std::max)(0.0, hRadius - halfThick);
    if (rho < rIn) return rIn - rho;
    if (rho > outer) return rho - outer;
    return 0.0;
}

struct SweepInterval {
    double a{0.0};
    double b{1.0};
    double lb{0.0};
};

} // namespace

PlayerStep stepPlayer(const PlayerProfile& profile, PlayerState& state, const core::PlayerCommand& command,
                      std::span<const Wall> walls) noexcept {
    PlayerStep step{.fromX = state.x, .fromY = state.y};

    const int mx = std::clamp<int>(command.moveX, -core::kAxisMax, core::kAxisMax);
    const int my = std::clamp<int>(command.moveY, -core::kAxisMax, core::kAxisMax);

    // ADR-0011 P-06: any non-null move command updates facing, even during a dash; wall contact does not.
    if (mx != 0 || my != 0) {
        const double len = std::hypot(static_cast<double>(mx), static_cast<double>(my));
        state.facingX = static_cast<float>(static_cast<double>(mx) / len);
        state.facingY = static_cast<float>(static_cast<double>(my) / len);
    }

    // Dash trigger and recharge (D-M3-05, M3_0_Decisions_Proposal §1.3).
    if (command.dashPressed) {
        if (state.dashTicksLeft == 0 && command.tick >= state.nextDashTick && profile.dashTicks > 0) {
            step.dashStarted = true;
            state.dashTicksLeft = profile.dashTicks;
            state.nextDashTick = saturatingAddU64(command.tick, profile.dashCooldownTicks);

            const double flen = std::hypot(static_cast<double>(state.facingX), static_cast<double>(state.facingY));
            if (flen > 1e-6) {
                state.dashX = static_cast<float>(static_cast<double>(state.facingX) / flen);
                state.dashY = static_cast<float>(static_cast<double>(state.facingY) / flen);
            } else {
                state.dashX = 0.0f;
                state.dashY = -1.0f;
            }
        } else {
            step.dashRefused = true;
        }
    }

    const bool dashing = state.dashTicksLeft > 0;
    // NT-22: true for every tick of the dash (including the final tick before dashTicksLeft reaches 0).
    step.invulnerable = dashing;

    double vx = 0.0;
    double vy = 0.0;
    if (dashing) {
        const double speed = static_cast<double>(profile.dashSpeedPerTick());
        vx = static_cast<double>(state.dashX) * speed;
        vy = static_cast<double>(state.dashY) * speed;
        --state.dashTicksLeft;
    } else if (mx != 0 || my != 0) {
        const double norm = std::hypot(static_cast<double>(mx), static_cast<double>(my));
        const double denom = (std::max)(static_cast<double>(core::kAxisMax), norm);
        const double speed = static_cast<double>(profile.maxSpeedPerTick);
        vx = (static_cast<double>(mx) / denom) * speed;
        vy = (static_cast<double>(my) / denom) * speed;
    }

    double px = static_cast<double>(state.x);
    double py = static_cast<double>(state.y);
    const double radius = (std::max)(0.0, static_cast<double>(profile.hitRadius));
    const double centreLimit = (std::max)(0.0, static_cast<double>(profile.centreLimit));

    if (dashing) {
        const SweepHit hit = sweepCircle(px, py, vx, vy, radius, centreLimit, walls);
        if (hit.hit) {
            px += hit.t * vx;
            py += hit.t * vy;
            if (hit.t == 0.0 && hit.clearance < 0.0) {
                px += (-hit.clearance) * hit.nx;
                py += (-hit.clearance) * hit.ny;
            }
        } else {
            px += vx;
            py += vy;
        }
    } else {
        double remX = vx;
        double remY = vy;
        std::array<std::array<double, 2>, kMaxSlideIterations> prevNormals{};
        int prevCount = 0;

        for (int iter = 0; iter < kMaxSlideIterations; ++iter) {
            if (std::hypot(remX, remY) <= 1e-9) break;

            const SweepHit hit = sweepCircle(px, py, remX, remY, radius, centreLimit, walls);
            if (!hit.hit) {
                px += remX;
                py += remY;
                break;
            }

            px += hit.t * remX;
            py += hit.t * remY;
            if (hit.t == 0.0 && hit.clearance < 0.0) {
                px += (-hit.clearance) * hit.nx;
                py += (-hit.clearance) * hit.ny;
            }

            double leftX = (1.0 - hit.t) * remX;
            double leftY = (1.0 - hit.t) * remY;
            const double vn = leftX * hit.nx + leftY * hit.ny;
            if (vn < 0.0) {
                leftX -= vn * hit.nx;
                leftY -= vn * hit.ny;
            }

            // Corner/wedge guard: if sliding along the new surface pushes into an already-hit surface, stop cleanly.
            bool blockedByCorner = false;
            for (int p = 0; p < prevCount; ++p) {
                if (leftX * prevNormals[p][0] + leftY * prevNormals[p][1] < -1e-9) {
                    blockedByCorner = true;
                    break;
                }
            }
            if (blockedByCorner) break;

            prevNormals[prevCount][0] = hit.nx;
            prevNormals[prevCount][1] = hit.ny;
            ++prevCount;
            remX = leftX;
            remY = leftY;
        }
    }

    state.x = std::clamp(static_cast<float>(px), -profile.centreLimit, profile.centreLimit);
    state.y = std::clamp(static_cast<float>(py), -profile.centreLimit, profile.centreLimit);
    return step;
}

bool touchesPlayer(const PlayerProfile& profile, const PlayerStep& step, const PlayerState& after,
                   const core::PlannedHazard& hazard, std::uint64_t tick) noexcept {
    if (!hazard.timing.activeAt(tick)) return false;

    const double rP = (std::max)(0.0, static_cast<double>(profile.hitRadius));
    const double fx = static_cast<double>(step.fromX);
    const double fy = static_cast<double>(step.fromY);
    const double tx = static_cast<double>(after.x);
    const double ty = static_cast<double>(after.y);

    const core::HazardPose a = hazard.poseAt(tick);
    const core::HazardPose b = hazard.poseAt(tick + 1);

    if (hazard.body.shape == core::HazardShape::Disc) {
        return touchesDiscAnalytic(rP, fx, fy, tx, ty, a, b);
    }

    if (hazard.body.shape == core::HazardShape::Bar &&
        std::abs(static_cast<double>(b.angle) - static_cast<double>(a.angle)) <= kDirEps) {
        return touchesStationaryAngleBar(rP, fx, fy, tx, ty, hazard.body, a, b);
    }

    // Validate shape parameters and restrict to [sLo, sHi] where outer radius > 0 for Ring/Arc.
    bool isClosedRound = false;
    if (hazard.body.shape == core::HazardShape::Bar) {
        if (hazard.body.halfLength < 0.0f || hazard.body.halfThickness < 0.0f) return false;
    } else {
        if (hazard.body.halfThickness < 0.0f) return false;
        const bool isRing = hazard.body.shape == core::HazardShape::Ring;
        const double halfSpan = static_cast<double>(hazard.body.halfSpan);
        const double halfAngle = isRing ? (halfSpan > 0.0 ? kPi - halfSpan : kTau) : halfSpan;
        if (halfAngle <= 0.0) return false;
        isClosedRound = (halfAngle >= kPi);
    }

    double sLo = 0.0;
    double sHi = 1.0;
    if (hazard.body.shape != core::HazardShape::Bar) {
        const double ht = static_cast<double>(hazard.body.halfThickness);
        const double outerA = static_cast<double>(a.radius) + ht;
        const double outerB = static_cast<double>(b.radius) + ht;
        const double dOuter = outerB - outerA;
        if (std::abs(dOuter) <= kDirEps) {
            if (outerA <= 0.0) return false;
        } else if (dOuter > 0.0) {
            sLo = (std::max)(0.0, -outerA / dOuter);
            if (sLo >= sHi) return false;
        } else {
            sHi = (std::min)(1.0, -outerA / dOuter);
            if (sLo >= sHi) return false;
        }
    }

    const double ax = static_cast<double>(a.x);
    const double ay = static_cast<double>(a.y);
    const double bx = static_cast<double>(b.x);
    const double by = static_cast<double>(b.y);
    const double aAngle = static_cast<double>(a.angle);
    const double bAngle = static_cast<double>(b.angle);
    const double aRadius = static_cast<double>(a.radius);
    const double bRadius = static_cast<double>(b.radius);

    const auto evalSignedDist = [&](double s) noexcept -> double {
        const double px = fx + (tx - fx) * s;
        const double py = fy + (ty - fy) * s;
        const double hx = ax + (bx - ax) * s;
        const double hy = ay + (by - ay) * s;
        const double ang = aAngle + (bAngle - aAngle) * s;
        const double rad = aRadius + (bRadius - aRadius) * s;
        return distancePointToShape(px, py, hazard.body, hx, hy, ang, rad) - rP;
    };

    const auto evalBoundSignedDist = [&](double s) noexcept -> double {
        const double px = fx + (tx - fx) * s;
        const double py = fy + (ty - fy) * s;
        const double hx = ax + (bx - ax) * s;
        const double hy = ay + (by - ay) * s;
        const double rad = aRadius + (bRadius - aRadius) * s;
        return distancePointToAngularBound(px, py, hazard.body, hx, hy, rad) - rP;
    };

    // Exact Lipschitz constants on [sLo, sHi]:
    // - L_bound ignores angularVelocity (radial annulus for Ring/Arc, circumscribed disc for Bar);
    // - L includes angular sweep (0 for closed rings, whose geometry is rotationally invariant).
    const double vp = std::hypot(tx - fx, ty - fy);
    const double vh = std::hypot(bx - ax, by - ay);
    const double vr = hazard.body.shape == core::HazardShape::Bar ? 0.0 : std::abs(bRadius - aRadius);
    const double dTheta = isClosedRound ? 0.0 : std::abs(bAngle - aAngle);
    const double rMax = hazard.body.shape == core::HazardShape::Bar
                            ? std::hypot(static_cast<double>(hazard.body.halfLength),
                                         static_cast<double>(hazard.body.halfThickness))
                            : (std::max)(0.0, (std::max)(aRadius, bRadius) + static_cast<double>(hazard.body.halfThickness));
    const double LBound = vp + vh + vr + 1e-9;
    const double L = LBound + dTheta * rMax;

    if (L <= 1e-8) {
        return evalSignedDist(0.5 * (sLo + sHi)) <= 0.0;
    }

    const double mid0 = 0.5 * (sLo + sHi);
    const double hw0 = 0.5 * (sHi - sLo);
    if (evalBoundSignedDist(mid0) - LBound * hw0 > 0.0) {
        return false; // Rotation-independent fast-path reject in 1 evaluation.
    }
    const double d0 = evalSignedDist(mid0);
    if (d0 <= 0.0) return true;
    const double lb0 = d0 - L * hw0;
    if (lb0 > 0.0) return false; // Fast-path reject.

    if (evalSignedDist(sLo) <= 0.0 || evalSignedDist(sHi) <= 0.0) return true;
    if (L * hw0 <= kSweepToleranceU) return true; // Conservative unresolved leaf.

    std::array<SweepInterval, kMaxSweepQueue> queue{};
    std::size_t queueSize = 1;
    queue[0] = {sLo, sHi, lb0};
    std::size_t evals = 3;

    while (queueSize > 0) {
        // Never silently return false if the fixed evaluation budget runs out with an unresolved interval.
        if (evals >= kMaxSweepEvaluations) {
            return true;
        }

        // Pop the interval with the smallest lower bound (best-first search).
        std::size_t bestIdx = 0;
        for (std::size_t i = 1; i < queueSize; ++i) {
            if (queue[i].lb < queue[bestIdx].lb) bestIdx = i;
        }
        const SweepInterval cur = queue[bestIdx];
        queue[bestIdx] = queue[--queueSize];

        if (cur.lb > 0.0) {
            return false; // Every remaining interval has lb >= cur.lb > 0.
        }

        const double mid = 0.5 * (cur.a + cur.b);
        const double childHw = 0.25 * (cur.b - cur.a);
        const std::array<std::pair<double, double>, 2> children{{{cur.a, mid}, {mid, cur.b}}};

        for (const auto& [ca, cb] : children) {
            if (evals >= kMaxSweepEvaluations) return true;
            const double cmid = 0.5 * (ca + cb);
            if (evalBoundSignedDist(cmid) - LBound * childHw > 0.0) {
                ++evals;
                continue; // Impossible to intersect on [ca, cb] regardless of angular velocity.
            }
            const double cd = evalSignedDist(cmid);
            ++evals;
            if (cd <= 0.0) return true;

            const double clb = cd - L * childHw;
            if (clb > 0.0) continue; // Mathematically impossible to intersect on [ca, cb].

            if (L * childHw <= kSweepToleranceU) {
                // Within 0.001 u of contact and cannot exclude: fail conservatively to touch.
                return true;
            }
            if (queueSize >= kMaxSweepQueue) {
                return true; // Conservative when fixed queue is full.
            }
            queue[queueSize++] = {ca, cb, clb};
        }
    }

    return false;
}

} // namespace cymatica::gameplay
