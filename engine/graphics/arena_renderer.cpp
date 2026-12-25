#include "arena_renderer.h"

#include "scene.h"
#include "visual_palette.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

namespace cymatica::graphics {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTau = 2.0f * kPi;

// Every shape is one quad with an exact distance in the fragment shader, so the edge of a threat on screen is the
// edge of its collision, antialiased without multisampling. The parameters travel in the vertices, because a uniform
// would break the batch: texcoord = position inside the shape in u, normal = (a, b, c), z = kind + 8 x style.
enum class Kind : int {
    Disc = 1,   // a = radius
    Box = 2,    // a = half length, b = half thickness
    Sector = 3  // a = radius of the middle line, b = half thickness, c = half angle; c >= pi is a closed ring.
                // With a <= b there is no hole: a filled sector of radius a + b, and nothing when that is not positive
};
enum class Style : int {
    Fill = 0,
    Core = 1,     // inside the border of a threat
    Rising = 2,   // grows from the middle; the alpha of the colour is how much
    Dashes = 3,   // dashed outline, inside the edge, dark between the dashes
    Crumbs = 4,   // the same outline in sparse fragments
    Hairline = 5, // one pixel, inside the edge
    Grainy = 6    // fill with the fine grain of the walls
};

constexpr const char* kVertexShader = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
out vec2 local;
out vec3 shape;
out vec4 tint;
flat out int code;
void main() {
    local = vertexTexCoord;
    shape = vertexNormal;
    tint = vertexColor;
    code = int(vertexPosition.z + 0.5);
    gl_Position = mvp * vec4(vertexPosition.xy, 0.0, 1.0);
}
)";

constexpr const char* kFragmentShader = R"(#version 330
in vec2 local;
in vec3 shape;
in vec4 tint;
flat in int code;
out vec4 finalColor;
uniform float pixel;       // u per pixel
uniform float dangerBorder;
uniform vec3 grainDark;
uniform vec3 grainLight;
uniform vec3 betweenDashes;
const float PI = 3.141592653589793;

float cover(float d) { return clamp(0.5 - d / pixel, 0.0, 1.0); }

// Whole dashes along a contour of the given length, the first and the last half a gap from its ends.
float dashes(float run, float total, float pitch, float on) {
    float n = max(1.0, round(total / pitch));
    float period = total / n;
    float t = abs(fract(run / period) - 0.5) * period;
    return cover(t - 0.5 * on * period);
}

float hash(vec2 c) { return fract(sin(dot(c, vec2(127.1, 311.7))) * 43758.5453); }

void main() {
    int kind = code % 8;
    int style = code / 8;
    float d, halfSize, run, total;
    if (kind == 1) {
        d = length(local) - shape.x;
        halfSize = shape.x;
        total = 2.0 * PI * shape.x;
        run = (atan(local.y, local.x) / (2.0 * PI) + 0.5) * total;
    } else if (kind == 2) {
        vec2 q = abs(local) - shape.xy;
        d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
        halfSize = min(shape.x, shape.y);
        if (q.y > q.x) { run = local.x + shape.x; total = 2.0 * shape.x; }
        else { run = local.y + shape.y; total = 2.0 * shape.y; }
    } else {
        float rho = length(local);
        float theta = atan(local.y, local.x);
        bool filled = shape.x <= shape.y;
        float outer = shape.x + shape.y;
        float across = filled ? rho - outer : abs(rho - shape.x) - shape.y;
        bool closed = shape.z >= PI;
        float beyond = abs(theta) - shape.z;
        float ends = closed ? -1e6 : (beyond < -0.5 * PI ? -rho : rho * sin(min(beyond, 0.5 * PI)));
        d = max(across, ends);
        halfSize = filled ? outer : shape.y;
        if (across >= ends) {
            float edge = filled || rho > shape.x ? outer : shape.x - shape.y;
            float span = closed ? PI : shape.z;
            run = (theta + span) * edge;
            total = 2.0 * span * edge;
        } else if (filled) { run = rho; total = outer; }
        else { run = rho - shape.x + shape.y; total = 2.0 * shape.y; }
    }

    vec3 rgb = tint.rgb;
    float a = tint.a;
    float stroke = max(2.0, 1.6 * pixel);
    if (style == 0) a *= cover(d);
    else if (style == 1) a *= cover(d + min(dangerBorder, 0.5 * halfSize));
    else if (style == 2) a = a > 0.0 ? cover(d + halfSize * (1.0 - a)) : 0.0;
    else if (style == 3) {
        // Dark, not empty: over a live threat the dashes alone are nearly the colour of its border.
        a *= cover(d) * (1.0 - cover(d + stroke));
        rgb = mix(betweenDashes, rgb, dashes(run, total, 7.5, 0.58));
    }
    else if (style == 4) a *= cover(d) * (1.0 - cover(d + stroke)) * dashes(run, total, 11.0, 0.3);
    else if (style == 5) a *= cover(d) * (1.0 - cover(d + pixel));
    else {
        float h = hash(floor(local / 1.2));
        if (h < 0.10) rgb = grainDark; else if (h < 0.20) rgb = grainLight;
        a *= cover(d);
    }
    finalColor = vec4(rgb, a);
}
)";

struct Shape {
    Kind kind;
    float a;
    float b{0.0f};
    float c{0.0f};
    float x{0.0f};
    float y{0.0f};
    float angle{0.0f};
};

// The shape a threat has in this pose: its collision limit. The radius of a ring that closes goes below zero, and the
// ring is gone when the outer edge reaches the centre.
Shape shapeOf(const core::HazardBody& body, const core::HazardPose& pose) noexcept {
    switch (body.shape) {
        case core::HazardShape::Disc: return {Kind::Disc, pose.radius, 0.0f, 0.0f, pose.x, pose.y, 0.0f};
        case core::HazardShape::Bar:
            return {Kind::Box, body.halfLength, body.halfThickness, 0.0f, pose.x, pose.y, pose.angle};
        case core::HazardShape::Ring: // halfSpan is half of the gap, around the angle
            return {Kind::Sector, pose.radius, body.halfThickness, body.halfSpan > 0.0f ? kPi - body.halfSpan : kTau,
                    pose.x, pose.y, pose.angle + kPi};
        case core::HazardShape::Arc:
        default: return {Kind::Sector, pose.radius, body.halfThickness, body.halfSpan, pose.x, pose.y, pose.angle};
    }
}

// The same drawing, whatever the end it is seen from.
bool samePlace(const Shape& p, const Shape& q) noexcept {
    const auto near = [](float u, float v) { return std::abs(u - v) < 0.5f; };
    if (p.kind != q.kind || !near(p.x, q.x) || !near(p.y, q.y) || !near(p.a, q.a) || !near(p.b, q.b)) return false;
    if (p.kind == Kind::Disc) return true;
    if (p.kind == Kind::Sector) {
        if (p.c >= kPi && q.c >= kPi) return true;
        if (std::abs(p.c - q.c) > 0.01f) return false;
    }
    return std::abs(std::remainder(p.angle - q.angle, p.kind == Kind::Box ? kPi : kTau)) < 0.01f;
}

bool isRound(core::HazardShape shape) noexcept {
    return shape == core::HazardShape::Ring || shape == core::HazardShape::Arc;
}

Color solid(Rgb c, float alpha = 1.0f) noexcept {
    return {c.r, c.g, c.b, static_cast<unsigned char>(std::lround(std::clamp(alpha, 0.0f, 1.0f) * 255.0f))};
}

} // namespace

struct ArenaRenderer::Impl {
    Shader shader{};
    int pixelLoc{-1};
    ThreatScene threats;
    std::vector<core::PlannedHazard> live;
    core::ChladniFigure figure{};
    std::array<Grain, kGrainCount> grains{};
    PlateLayout layout{};

    Impl() {
        shader = LoadShaderFromMemory(kVertexShader, kFragmentShader);
        pixelLoc = GetShaderLocation(shader, "pixel");
        const auto setColour = [this](const char* name, Rgb c) {
            const float v[3]{c.r / 255.0f, c.g / 255.0f, c.b / 255.0f};
            SetShaderValue(shader, GetShaderLocation(shader, name), v, SHADER_UNIFORM_VEC3);
        };
        setColour("grainDark", colourOf(AuxLight::WallGrainDark));
        setColour("grainLight", colourOf(AuxLight::WallGrainLight));
        setColour("betweenDashes", colourOf(Layer::Background));
        SetShaderValue(shader, GetShaderLocation(shader, "dangerBorder"), &kDangerBorderU, SHADER_UNIFORM_FLOAT);
        live.reserve(ThreatScene::kCapacity);
        settleGrains(figure, grains);
    }
    ~Impl() { UnloadShader(shader); }
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    void put(const Shape& s, Style style, Color colour) const {
        if (s.kind == Kind::Disc && s.a <= 0.0f) return;
        if (s.kind == Kind::Sector && s.a + s.b <= 0.0f) return;
        const float pad = 1.5f / layout.scale;
        float hx = s.a + pad;
        float hy = hx;
        if (s.kind == Kind::Box) hy = s.b + pad;
        if (s.kind == Kind::Sector) hx = hy = s.a + s.b + pad;
        const float cosA = std::cos(s.angle);
        const float sinA = std::sin(s.angle);
        const float code = static_cast<float>(static_cast<int>(s.kind) + 8 * static_cast<int>(style));
        rlCheckRenderBatchLimit(4);
        rlBegin(RL_QUADS);
        rlColor4ub(colour.r, colour.g, colour.b, colour.a);
        rlNormal3f(s.a, s.b, s.c);
        constexpr std::array<std::array<float, 2>, 4> kCorners{{{-1, -1}, {-1, 1}, {1, 1}, {1, -1}}};
        for (const auto& corner : kCorners) {
            const float lx = corner[0] * hx;
            const float ly = corner[1] * hy;
            rlTexCoord2f(lx, ly);
            rlVertex3f(layout.x(s.x + lx * cosA - ly * sinA), layout.y(s.y + lx * sinA + ly * cosA), code);
        }
        rlEnd();
    }
    void disc(float x, float y, float radius, Color c) const {
        put({Kind::Disc, radius, 0.0f, 0.0f, x, y, 0.0f}, Style::Fill, c);
    }
    void box(float x, float y, float hx, float hy, Color c, Style style = Style::Fill) const {
        put({Kind::Box, hx, hy, 0.0f, x, y, 0.0f}, style, c);
    }
    void ring(float x, float y, float radius, float halfThickness, float middle, float halfAngle, Color c) const {
        put({Kind::Sector, radius, halfThickness, halfAngle, x, y, middle}, Style::Fill, c);
    }
    // Four bars around a square of half side `inner`, `width` outwards.
    void frame(float inner, float width, Color c, Style style) const {
        const float half = width * 0.5f;
        const float mid = inner + half;
        box(0, -mid, inner + width, half, c, style);
        box(0, mid, inner + width, half, c, style);
        box(-mid, 0, half, inner, c, style);
        box(mid, 0, half, inner, c, style);
    }

    void collect(const gameplay::HazardPool* pool) {
        live.clear();
        if (!pool) return;
        for (const auto& [kind, capacity] : {std::pair{core::HazardPoolKind::Disc, core::kDiscPoolCapacity},
                                             std::pair{core::HazardPoolKind::Extended, core::kExtendedPoolCapacity}}) {
            for (std::size_t i = 0; i < capacity; ++i) {
                const auto handle = pool->at(kind, i);
                if (!handle) continue;
                if (const core::PlannedHazard* h = pool->find(*handle)) live.push_back(*h);
            }
        }
    }

    void rays(const ThreatDraw& t) const;
    void seme(const SemeDraw& s, const gameplay::PlayerProfile& profile) const;
    void debugOverlay(const gameplay::SimulationView& view, std::span<const ThreatDraw> items) const;
};

// Where a telegraph will go: short dashed rays, only for the motion the threat really has.
void ArenaRenderer::Impl::rays(const ThreatDraw& t) const {
    constexpr float kAhead = 24.0f; // ticks shown: 0.2 s of motion
    constexpr float kHalfDash = 2.0f;
    constexpr float kPitch = 7.0f;
    constexpr float kClear = 3.0f;  // from the edge
    const Color colour = solid(colourOf(Layer::Telegraph));
    const float halfWidth = std::max(0.75f, 0.75f / layout.scale);
    const core::HazardBody& body = t.hazard.body;
    const core::HazardMotion& motion = t.hazard.motion;
    const auto ray = [&](float x, float y, float dx, float dy, float length) {
        const float angle = std::atan2(dy, dx);
        for (float s = kClear + kHalfDash; s + kHalfDash <= length + kClear; s += kPitch) {
            put({Kind::Box, kHalfDash, halfWidth, 0.0f, x + dx * s, y + dy * s, angle}, Style::Fill, colour);
        }
    };
    const auto lengthOf = [](float perTick) { return std::clamp(std::abs(perTick) * kAhead, 12.0f, 40.0f); };

    const float speed = std::hypot(motion.velocityX, motion.velocityY);
    if (speed > 1e-4f) {
        const float dx = motion.velocityX / speed;
        const float dy = motion.velocityY / speed;
        float edge = t.pose.radius; // disc
        if (isRound(body.shape)) edge += body.halfThickness;
        if (body.shape == core::HazardShape::Bar) {
            const float along = std::abs(dx * std::cos(t.pose.angle) + dy * std::sin(t.pose.angle));
            const float across = std::sqrt(std::max(0.0f, 1.0f - along * along));
            edge = std::min(along > 1e-4f ? body.halfLength / along : 1e9f, across > 1e-4f ? body.halfThickness / across : 1e9f);
        }
        ray(t.pose.x + dx * edge, t.pose.y + dy * edge, dx, dy, lengthOf(speed));
        // A bar moving sideways has one ray per stretch of its length.
        const float cosA = std::cos(t.pose.angle);
        const float sinA = std::sin(t.pose.angle);
        const float sideways = std::abs(dy * cosA - dx * sinA);
        if (body.shape == core::HazardShape::Bar && sideways > 0.7f) {
            const float reach = body.halfThickness / sideways;
            for (float s = 60.0f; s < body.halfLength - 10.0f; s += 60.0f) {
                for (const float at : {-s, s}) {
                    ray(t.pose.x + cosA * at + dx * reach, t.pose.y + sinA * at + dy * reach, dx, dy, lengthOf(speed));
                }
            }
        }
    }
    if (isRound(body.shape) && std::abs(motion.radialVelocity) > 1e-4f) {
        const float out = motion.radialVelocity > 0.0f ? 1.0f : -1.0f;
        const float edge = t.pose.radius + out * body.halfThickness;
        const Shape s = shapeOf(body, t.pose);
        const float span = std::min(s.c, kPi);
        const int count = std::max(1, static_cast<int>(std::lround(12.0f * span / kPi)));
        const float length = std::min(lengthOf(motion.radialVelocity), out < 0.0f ? std::max(edge - 2.0f * kClear, 0.0f) : 40.0f);
        for (int k = 0; k < count; ++k) {
            const float a = s.angle - span + 2.0f * span * (static_cast<float>(k) + 0.5f) / static_cast<float>(count);
            const float dx = std::cos(a);
            const float dy = std::sin(a);
            ray(s.x + dx * edge, s.y + dy * edge, out * dx, out * dy, length);
        }
    }
    if (std::abs(motion.angularVelocity) > 1e-5f && body.shape != core::HazardShape::Disc) {
        const float turn = motion.angularVelocity > 0.0f ? 1.0f : -1.0f;
        const auto sweep = [&](float radius, float from) { // a dashed piece of circle, ahead of `from`
            if (radius < 1.0f) return;
            const float length = lengthOf(motion.angularVelocity * radius);
            for (float s = kClear + kHalfDash; s + kHalfDash <= length + kClear; s += kPitch) {
                ring(t.pose.x, t.pose.y, radius, halfWidth, from + turn * s / radius, kHalfDash / radius, colour);
            }
        };
        if (body.shape == core::HazardShape::Bar) {
            sweep(body.halfLength, t.pose.angle);
            sweep(body.halfLength, t.pose.angle + kPi);
        } else if (body.shape == core::HazardShape::Arc) {
            sweep(t.pose.radius, t.pose.angle + turn * body.halfSpan);
        } else if (body.halfSpan > 0.0f) { // the edge of the gap that advances, into the gap
            sweep(t.pose.radius, t.pose.angle - turn * body.halfSpan);
        }
    }
}

void ArenaRenderer::Impl::seme(const SemeDraw& s, const gameplay::PlayerProfile& profile) const {
    const Color bright = solid(colourOf(AuxLight::SemeRing));
    const float r = profile.grazeRadius;
    if (!s.broken) { // one wave per beat; it would close a broken ring
        ring(s.x, s.y, r + 10.0f * s.beatPhase, 0.6f, 0.0f, kTau, solid(colourOf(AuxLight::SemeRing), 0.6f * (1.0f - s.beatPhase)));
    }
    if (s.broken) { // six fragments, pushed outwards
        for (int k = 0; k < 6; ++k) {
            ring(s.x, s.y, r + 2.0f, 1.0f, kTau * (static_cast<float>(k) + 0.5f) / 6.0f, 0.26f, bright);
        }
    } else if (s.dashing) {
        ring(s.x, s.y, r, 1.5f, 0.0f, kTau, bright);
    } else {
        ring(s.x, s.y, r, 1.0f, 0.0f, kTau, solid(colourOf(Layer::Structure)));
        if (s.ringCharge > 0.0f) ring(s.x, s.y, r, 1.0f, -0.5f * kPi + s.ringCharge * kPi, s.ringCharge >= 1.0f ? kTau : s.ringCharge * kPi, bright);
    }
    if (s.dashing) ring(s.x, s.y, 7.0f, 1.0f, 0.0f, kTau, bright); // the ring doubles: nothing can touch it
    disc(s.x, s.y, profile.hitRadius, solid(colourOf(Layer::SemeCore)));
}

void ArenaRenderer::Impl::debugOverlay(const gameplay::SimulationView& view, std::span<const ThreatDraw> items) const {
    BeginShaderMode(shader);
    for (const ThreatDraw& t : items) {
        if (t.phase == ThreatPhase::Dissolving) continue;
        put(shapeOf(t.hazard.body, t.pose), Style::Hairline, solid(t.phase == ThreatPhase::Active ? kDebugActive : kDebugTelegraph));
    }
    for (const gameplay::Wall& w : view.walls) {
        box(w.centreX, w.centreY, w.halfWidth, w.halfHeight, solid(kDebugText), Style::Hairline);
    }
    if (view.showPlayer) {
        const SemeDraw s = semeOf(view);
        put({Kind::Disc, view.profile->hitRadius, 0.0f, 0.0f, s.x, s.y, 0.0f}, Style::Hairline, solid(kDebugActive));
        put({Kind::Disc, view.profile->grazeRadius, 0.0f, 0.0f, s.x, s.y, 0.0f}, Style::Hairline, solid(kDebugText));
        box(0, 0, view.profile->centreLimit, view.profile->centreLimit, solid(kDebugText, 0.4f), Style::Hairline);
    }
    EndShaderMode();

    constexpr int kFont = 10;
    const auto u = [](std::uint64_t v) { return static_cast<unsigned long long>(v); };
    for (const ThreatDraw& t : items) {
        if (t.phase == ThreatPhase::Dissolving) continue;
        const auto& timing = t.hazard.timing;
        const bool active = t.phase == ThreatPhase::Active;
        const std::uint64_t until = (active ? timing.endTick() : timing.activationTick()) - view.tick;
        // A ring is labelled on its line, not in its empty centre.
        const Shape s = shapeOf(t.hazard.body, t.pose);
        const float off = s.kind == Kind::Sector ? s.a : 0.0f;
        DrawText(TextFormat("%llu %s%llu", u(t.hazard.eventId), active ? "end " : "on ", u(until)),
                 static_cast<int>(layout.x(s.x + off * std::cos(s.angle))) + 8,
                 static_cast<int>(layout.y(s.y + off * std::sin(s.angle))) - 12, kFont,
                 solid(active ? kDebugActive : kDebugTelegraph));
    }
    const auto count = [&](ThreatPhase p) {
        return static_cast<int>(std::count_if(items.begin(), items.end(), [p](const ThreatDraw& t) { return t.phase == p; }));
    };
    int line = 12;
    const auto say = [&](const char* text) {
        DrawText(text, 8, line, kFont, solid(kDebugText));
        line += 14;
    };
    say(TextFormat("tick %llu", u(view.tick)));
    say(TextFormat("alpha %.2f  beat %.2f", static_cast<double>(view.interpolation), static_cast<double>(view.beatPhase)));
    say(TextFormat("telegraphs %d", count(ThreatPhase::Telegraph)));
    say(TextFormat("active %d", count(ThreatPhase::Active)));
    say(TextFormat("walls %d", static_cast<int>(view.walls.size())));
    say(view.figure.valid() ? TextFormat("figure %d,%d", view.figure.n, view.figure.m) : "figure none");
    if (view.showPlayer) {
        const std::uint64_t wait = view.player.nextDashTick > view.tick ? view.player.nextDashTick - view.tick : 0;
        say(TextFormat("seme %.1f, %.1f", static_cast<double>(view.player.x), static_cast<double>(view.player.y)));
        say(TextFormat("dash in %llu%s", u(wait), view.invulnerable ? "  INVULNERABLE" : ""));
        if (view.ticksSinceHit != UINT32_MAX) say(TextFormat("hit %u ticks ago", view.ticksSinceHit));
    }
}

ArenaRenderer::ArenaRenderer() : impl_(std::make_unique<Impl>()) {}
ArenaRenderer::~ArenaRenderer() = default;

void ArenaRenderer::draw(const gameplay::SimulationView& view, ViewMode mode, int width, int height) {
    if (width <= 0 || height <= 0) return; // a minimised window
    Impl& r = *impl_;
    r.layout = layoutFor(width, height);
    if (view.figure != r.figure) {
        r.figure = view.figure;
        settleGrains(r.figure, r.grains);
    }
    r.collect(view.hazards);
    const std::span<const ThreatDraw> items = r.threats.update(r.live, view.tick, view.interpolation);
    const SemeDraw seme = semeOf(view);

    const float pixel = 1.0f / r.layout.scale;
    ClearBackground(solid(kOutsideColour));
    SetShaderValue(r.shader, r.pixelLoc, &pixel, SHADER_UNIFORM_FLOAT);
    BeginShaderMode(r.shader);

    // Plate and field. The dark halo of the Seme covers the field and nothing else.
    const Color structure = solid(colourOf(Layer::Structure));
    r.box(0, 0, kBorderOuterU, kBorderOuterU, solid(colourOf(Layer::Background)));
    for (const Grain& g : r.grains) r.disc(g.x, g.y, kMaxGrainRadiusU, solid(colourOf(Layer::Context)));
    if (view.showPlayer) r.disc(seme.x, seme.y, kSemeHaloRadiusU, solid(colourOf(Layer::Background), 0.85f));

    // Walls and border, under the threats so that they hide no telegraph (NT-07). The inner edge of the border, where
    // the Seme stops, never moves; only the outer line does, with the beat.
    for (const gameplay::Wall& w : view.walls) r.box(w.centreX, w.centreY, w.halfWidth, w.halfHeight, structure, Style::Grainy);
    r.frame(kBorderInnerU, kBorderOuterU - kBorderInnerU, structure, Style::Grainy);
    r.frame(kOuterLineU - 1.0f + kBorderVibrationU * std::sin(kTau * view.beatPhase), 2.0f, structure, Style::Fill);
    EndShaderMode();

    // Threats stay on the plate.
    const int clipX = static_cast<int>(std::floor(r.layout.x(-kBorderOuterU)));
    const int clipY = static_cast<int>(std::floor(r.layout.y(-kBorderOuterU)));
    const int clipRight = static_cast<int>(std::ceil(r.layout.x(kBorderOuterU)));
    const int clipBottom = static_cast<int>(std::ceil(r.layout.y(kBorderOuterU)));
    BeginScissorMode(clipX, clipY, clipRight - clipX, clipBottom - clipY);
    BeginShaderMode(r.shader);
    for (const ThreatDraw& t : items) {
        if (t.phase == ThreatPhase::Dissolving) {
            r.put(shapeOf(t.hazard.body, t.pose), Style::Crumbs, solid(colourOf(Layer::Context), 1.0f - t.progress));
        } else if (t.phase == ThreatPhase::Telegraph) {
            r.put(shapeOf(t.hazard.body, t.pose), Style::Rising, solid(colourOf(AuxLight::TelegraphFill), t.progress));
        }
    }
    for (const ThreatDraw& t : items) {
        if (t.phase != ThreatPhase::Active) continue;
        const Shape s = shapeOf(t.hazard.body, t.pose);
        r.put(s, Style::Fill, solid(colourOf(AuxLight::DangerBorder)));
        r.put(s, Style::Core, solid(colourOf(Layer::DangerCore)));
    }
    // Over the live threats: what comes next is never hidden by what is lit now (DIF-M35-01). The filling stays under
    // them, except where a threat is about to light again in its own place: there the outline alone is hardly noticed,
    // so the filling shows too, up to half, because what is lit still hurts and must look lit (SEM-58).
    constexpr float kFillOverLive = 0.5f;
    for (const ThreatDraw& t : items) {
        if (t.phase != ThreatPhase::Telegraph) continue;
        const Shape s = shapeOf(t.hazard.body, t.pose);
        if (std::any_of(items.begin(), items.end(), [&s](const ThreatDraw& live) {
                return live.phase == ThreatPhase::Active && samePlace(s, shapeOf(live.hazard.body, live.pose));
            })) {
            r.put(s, Style::Rising, solid(colourOf(AuxLight::TelegraphFill), std::min(t.progress, kFillOverLive)));
        }
        r.put(s, Style::Dashes, solid(colourOf(Layer::Telegraph)));
        r.rays(t);
    }
    EndShaderMode();
    EndScissorMode();

    if (view.showPlayer) {
        BeginShaderMode(r.shader);
        r.seme(seme, *view.profile);
        EndShaderMode();
    }
    if (mode == ViewMode::Debug) r.debugOverlay(view, items);
}

} // namespace cymatica::graphics
