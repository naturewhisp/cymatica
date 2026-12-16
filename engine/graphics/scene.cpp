#include "scene.h"

#include "visual_invariants.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cymatica::graphics {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// Between P(tick) and P(tick + 1): the path step `tick` sweeps, as for the Seme.
core::HazardPose poseBetween(const core::PlannedHazard& hazard, std::uint64_t tick, float interpolation) noexcept {
    const core::HazardPose a = hazard.poseAt(tick);
    if (!(interpolation > 0.0f)) return a;
    const core::HazardPose b = hazard.poseAt(tick + 1);
    const auto mix = [interpolation](float from, float to) { return from + (to - from) * interpolation; };
    return {mix(a.x, b.x), mix(a.y, b.y), mix(a.angle, b.angle), mix(a.radius, b.radius)};
}

std::uint32_t hash(std::uint32_t v) noexcept {
    v ^= v >> 16;
    v *= 0x7feb352dU;
    v ^= v >> 15;
    v *= 0x846ca68bU;
    return v ^ (v >> 16);
}
float unitHash(std::uint32_t v) noexcept { return static_cast<float>(hash(v) >> 8) / 16777216.0f; }

struct Field {
    float value;
    float dx; // per u
    float dy;
};
Field fieldAt(core::ChladniFigure figure, float worldX, float worldY) noexcept {
    const float x = (worldX / core::kArenaSizeU + 0.5f) * kPi;
    const float y = (worldY / core::kArenaSizeU + 0.5f) * kPi;
    const float n = figure.n;
    const float m = figure.m;
    const float cnx = std::cos(n * x), cmx = std::cos(m * x), cny = std::cos(n * y), cmy = std::cos(m * y);
    const float perU = kPi / core::kArenaSizeU;
    return {cnx * cmy - cmx * cny, perU * (m * std::sin(m * x) * cny - n * std::sin(n * x) * cmy),
            perU * (n * cmx * std::sin(n * y) - m * cnx * std::sin(m * y))};
}

} // namespace

PlateLayout layoutFor(int width, int height) noexcept {
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    return {std::min(w, h) / kViewSizeU, w * 0.5f, h * 0.5f};
}

ThreatScene::ThreatScene() {
    items_.reserve(2 * kCapacity);
    seen_.reserve(kCapacity);
    ended_.reserve(kCapacity);
}

std::span<const ThreatDraw> ThreatScene::update(std::span<const core::PlannedHazard> live, std::uint64_t tick,
                                                float interpolation) {
    if (tick < lastTick_) {
        seen_.clear();
        ended_.clear();
    }
    lastTick_ = tick;
    live = live.first(std::min(live.size(), kCapacity));

    // Threats seen before their end, whose end has come; the dissolved ones leave their place first. One that left the
    // pool early is simply forgotten.
    const auto dissolved = [tick](const core::PlannedHazard& h) { return tick - h.timing.endTick() >= kDissolveTicks; };
    std::erase_if(ended_, dissolved);
    for (const core::PlannedHazard& h : seen_) {
        if (tick >= h.timing.endTick() && !dissolved(h) && ended_.size() < kCapacity) ended_.push_back(h);
    }

    items_.clear();
    for (const core::PlannedHazard& h : ended_) {
        const float elapsed = static_cast<float>(tick - h.timing.endTick()) + interpolation;
        items_.push_back({h, h.poseAt(h.timing.endTick()), ThreatPhase::Dissolving,
                          std::clamp(elapsed / static_cast<float>(kDissolveTicks), 0.0f, 1.0f)});
    }
    seen_.clear();
    for (const core::PlannedHazard& h : live) {
        if (!h.timing.occupiesAt(tick)) continue;
        seen_.push_back(h);
        if (h.timing.activeAt(tick)) {
            items_.push_back({h, poseBetween(h, tick, interpolation), ThreatPhase::Active, 1.0f});
            continue;
        }
        const float elapsed = static_cast<float>(tick - h.timing.telegraphTick()) + interpolation;
        const float length = static_cast<float>(h.timing.activationTick() - h.timing.telegraphTick());
        items_.push_back({h, h.poseAt(tick), ThreatPhase::Telegraph, std::clamp(elapsed / length, 0.0f, 1.0f)});
    }
    return items_;
}

SemeDraw semeOf(const gameplay::SimulationView& view) noexcept {
    SemeDraw s;
    s.x = view.player.x;
    s.y = view.player.y;
    if (view.interpolation > 0.0f) {
        s.x += (view.nextPlayerX - view.player.x) * view.interpolation;
        s.y += (view.nextPlayerY - view.player.y) * view.interpolation;
    }
    s.dashing = view.invulnerable;
    s.broken = view.ticksSinceHit < kHitTicks;
    s.beatPhase = view.beatPhase;
    if (view.player.nextDashTick > view.tick) {
        const float left = static_cast<float>(view.player.nextDashTick - view.tick) - view.interpolation;
        const float cooldown = static_cast<float>(view.profile->dashCooldownTicks);
        s.ringCharge = std::clamp(1.0f - left / cooldown, 0.0f, 1.0f);
    } else if (view.invulnerable) {
        s.ringCharge = 0.0f; // first tick of a dash: S(tick) does not know it yet
    }
    return s;
}

float chladniValue(core::ChladniFigure figure, float worldX, float worldY) noexcept {
    return fieldAt(figure, worldX, worldY).value;
}

void settleGrains(core::ChladniFigure figure, std::span<Grain, kGrainCount> grains) noexcept {
    constexpr float kLimit = kBorderInnerU - 2.0f * kMaxGrainRadiusU;
    constexpr float kMaxMove = 24.0f;
    for (std::uint32_t i = 0; i < kGrainCount; ++i) {
        Grain g{(2.0f * unitHash(3 * i + 1) - 1.0f) * kLimit, (2.0f * unitHash(3 * i + 2) - 1.0f) * kLimit};
        if (figure.valid()) {
            // Each grain slides down to the nearest nodal line, with a little scatter as sand has.
            const float target = 0.08f * (2.0f * unitHash(3 * i + 3) - 1.0f);
            for (int k = 0; k < 8; ++k) {
                const Field field = fieldAt(figure, g.x, g.y);
                const float slope = std::hypot(field.dx, field.dy);
                if (slope < 1e-5f) break;
                const float f = field.value - target;
                const float along = std::copysign(std::min(std::abs(f) / slope, kMaxMove), f) / slope;
                g.x = std::clamp(g.x - field.dx * along, -kLimit, kLimit);
                g.y = std::clamp(g.y - field.dy * along, -kLimit, kLimit);
            }
        }
        grains[i] = g;
    }
}

} // namespace cymatica::graphics
