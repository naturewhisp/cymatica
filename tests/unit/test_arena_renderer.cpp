#include <catch2/catch_test_macros.hpp>

#include "arena_renderer.h"
#include "frame_capture.h"
#include "hazard_pool.h"
#include "scene.h"
#include "visual_invariants.h"
#include "visual_palette.h"
#include "visual_probe.h"
#include "visual_probe_session.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <numbers>
#include <optional>
#include <random>
#include <string>
#include <vector>

// M3.2d: the pixels. These tests need a GPU (label gpu): mandatory here before M3 closes, excluded from the CI (NT-12).
// The pool of the threats is the one of the game (engine/gameplay/hazard_pool.h).
using namespace cymatica;
using graphics::AuxLight;
using graphics::Layer;
using graphics::Rgb;
using graphics::ViewMode;

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

core::PlannedHazard threat(std::uint64_t id, std::uint64_t telegraph, std::uint64_t activation, std::uint64_t end,
                           core::HazardBody body = {}, core::HazardMotion motion = {}) {
    return {.eventId = id, .timing = core::HazardTiming::create(400 * telegraph, 400 * activation, 400 * end).value(),
            .body = body, .motion = motion};
}
core::HazardBody discOf(float radius) { return {.shape = core::HazardShape::Disc, .radius = radius}; }
core::HazardBody barOf(float halfLength, float halfThickness) {
    return {.shape = core::HazardShape::Bar, .halfLength = halfLength, .halfThickness = halfThickness};
}
core::HazardBody ringOf(float radius, float halfThickness, float halfGap = 0.0f) {
    return {.shape = core::HazardShape::Ring, .radius = radius, .halfThickness = halfThickness, .halfSpan = halfGap};
}
core::HazardBody arcOf(float radius, float halfThickness, float halfSpan) {
    return {.shape = core::HazardShape::Arc, .radius = radius, .halfThickness = halfThickness, .halfSpan = halfSpan};
}

bool inside(float l, graphics::LightnessBand band) { return l >= band.min - 0.5f && l <= band.max + 0.5f; }

// A captured frame, read in world units.
struct Shot {
    graphics::FrameRgb frame;
    graphics::PlateLayout layout;

    [[nodiscard]] float pixel() const { return 1.0f / layout.scale; } // u per pixel
    [[nodiscard]] Rgb rgb(int x, int y) const {
        const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.width) + static_cast<std::size_t>(x)) * 3;
        return {frame.rgb[i], frame.rgb[i + 1], frame.rgb[i + 2]};
    }
    [[nodiscard]] float at(float worldX, float worldY) const {
        return graphics::lightness(rgb(static_cast<int>(std::floor(layout.x(worldX))), static_cast<int>(std::floor(layout.y(worldY)))));
    }
    // fn(world x, world y, lightness, colour), at the centre of each pixel of a square of the world.
    template <typename Fn>
    void each(float centreX, float centreY, float half, Fn&& fn) const {
        const int x0 = std::max(0, static_cast<int>(layout.x(centreX - half)));
        const int x1 = std::min(frame.width - 1, static_cast<int>(layout.x(centreX + half)));
        const int y0 = std::max(0, static_cast<int>(layout.y(centreY - half)));
        const int y1 = std::min(frame.height - 1, static_cast<int>(layout.y(centreY + half)));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const Rgb c = rgb(x, y);
                fn((static_cast<float>(x) + 0.5f - layout.centreX) / layout.scale,
                   (static_cast<float>(y) + 0.5f - layout.centreY) / layout.scale, graphics::lightness(c), c);
            }
        }
    }
    template <typename Fn>
    void all(Fn&& fn) const { each(0.0f, 0.0f, 10'000.0f, fn); }
    // Pixels at least this light in a square.
    [[nodiscard]] int bright(float x, float y, float half, float threshold) const {
        int n = 0;
        each(x, y, half, [&](float, float, float l, Rgb) { n += l >= threshold; });
        return n;
    }
};

struct Stage {
    graphics::HiddenWindow window;
    std::optional<graphics::ArenaRenderer> renderer;
    gameplay::HazardPool pool;
    gameplay::SimulationView view;

    Stage() {
        REQUIRE(window.ready());
        renderer.emplace();
        view.hazards = &pool;
        view.showPlayer = false;
        view.beatPhase = 0.25f;
    }
    void add(const core::PlannedHazard& h) { REQUIRE(pool.claim(h)); }
    Shot shot(ViewMode mode = ViewMode::Player, int width = 1280, int height = 720) {
        auto frame = graphics::captureFrame(*renderer, view, mode, width, height);
        REQUIRE(frame);
        return {std::move(*frame), graphics::layoutFor(width, height)};
    }
};

float discDistance(float x, float y, float cx, float cy, float r) { return std::hypot(x - cx, y - cy) - r; }
float boxDistance(float x, float y, float cx, float cy, float angle, float hx, float hy) {
    const float c = std::cos(angle), s = std::sin(angle);
    const float qx = std::abs((x - cx) * c + (y - cy) * s) - hx;
    const float qy = std::abs(-(x - cx) * s + (y - cy) * c) - hy;
    return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f);
}

} // namespace

TEST_CASE("NT-10: the plate is dark, with a border, and its nodal lines are quiet", "[render][gpu]") {
    Stage stage;
    for (const core::ChladniFigure figure : {core::ChladniFigure{}, core::ChladniFigure{3, 5}}) {
        CAPTURE(int{figure.n}, int{figure.m});
        stage.view.figure = figure;
        const Shot s = stage.shot();
        int tooLight = 0, border = 0, borderWrong = 0, grains = 0;
        s.all([&](float x, float y, float l, Rgb) {
            const float edge = std::max(std::abs(x), std::abs(y));
            if (edge < graphics::kBorderInnerU - 1.0f) {
                tooLight += l > graphics::lightnessOf(Layer::Context).max + 0.5f;
                grains += l > graphics::lightnessOf(Layer::Context).min;
            } else if (edge > graphics::kBorderInnerU + 1.0f && edge < graphics::kBorderOuterU - 1.0f) {
                ++border;
                borderWrong += !inside(l, graphics::lightnessOf(Layer::Structure));
            } else {
                tooLight += l > graphics::lightnessOf(Layer::Structure).max + 0.5f;
            }
        });
        CHECK(tooLight == 0);
        CHECK(border > 10'000);
        CHECK(borderWrong == 0);
        CHECK(grains > 1'000);
    }
    // The same measure sees a threat: it can fail.
    stage.add(threat(1, 0, 72, 200, discOf(20.0f)));
    stage.view.tick = 100;
    CHECK(stage.shot().bright(0.0f, 0.0f, 100.0f, graphics::lightnessOf(Layer::Context).max + 0.5f) > 100);
}

TEST_CASE("The outer line of the border vibrates with the beat, its inner edge never moves", "[render][gpu]") {
    Stage stage;
    stage.view.beatPhase = 0.25f;
    const Shot a = stage.shot();
    stage.view.beatPhase = 0.75f;
    const Shot b = stage.shot();
    int moved = 0, movedInside = 0;
    for (int y = 0; y < a.frame.height; ++y) {
        for (int x = 0; x < a.frame.width; ++x) {
            if (a.rgb(x, y) == b.rgb(x, y)) continue;
            ++moved;
            const float wx = std::abs((static_cast<float>(x) + 0.5f - a.layout.centreX) / a.layout.scale);
            const float wy = std::abs((static_cast<float>(y) + 0.5f - a.layout.centreY) / a.layout.scale);
            movedInside += std::max(wx, wy) < graphics::kBorderOuterU - 1.0f;
        }
    }
    CHECK(moved > 500);
    CHECK(movedInside == 0);
}

TEST_CASE("NT-08: danger core and border in their bands up to the collision limit, nothing beyond", "[render][gpu]") {
    Stage stage;
    stage.add(threat(1, 0, 72, 200, discOf(20.0f), {.x = -150.0f, .y = -150.0f}));
    stage.add(threat(2, 0, 72, 200, discOf(6.0f), {.x = -60.0f, .y = -60.0f}));
    stage.add(threat(3, 0, 72, 200, barOf(80.0f, 10.0f), {.x = 150.0f, .y = -120.0f, .angle = 0.6f}));
    stage.add(threat(4, 0, 72, 200, ringOf(60.0f, 8.0f), {.x = -100.0f, .y = 180.0f}));
    stage.add(threat(5, 0, 72, 200, arcOf(60.0f, 8.0f, 0.8f), {.x = 150.0f, .y = 180.0f}));
    stage.view.tick = 72;
    const auto distance = [](float x, float y) {
        float d = std::min(discDistance(x, y, -150, -150, 20), discDistance(x, y, -60, -60, 6));
        d = std::min(d, boxDistance(x, y, 150, -120, 0.6f, 80, 10));
        d = std::min(d, std::abs(std::hypot(x + 100, y - 180)  - 60) - 8);
        // The arc, from its definition: the band where the direction is within the half angle.
        const float rho = std::hypot(x - 150, y - 180);
        const float beyond = std::abs(std::atan2(y - 180, x - 150)) - 0.8f;
        const float ends = beyond > -kPi / 2 ? rho * std::sin(std::min(beyond, kPi / 2)) : -rho;
        return std::min(d, std::max(std::abs(rho - 60) - 8, ends));
    };
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{2560, 1440}}) {
        CAPTURE(w, h);
        const Shot s = stage.shot(ViewMode::Player, w, h);
        const float clear = 0.6f * s.pixel(); // beyond antialiasing
        int core = 0, coreWrong = 0, border = 0, borderWrong = 0, glow = 0;
        s.each(0, 0, 380, [&](float x, float y, float l, Rgb) {
            const float d = distance(x, y);
            if (d < -graphics::kDangerBorderU - clear) {
                ++core;
                coreWrong += !inside(l, graphics::lightnessOf(Layer::DangerCore));
            } else if (d > -graphics::kDangerBorderU + clear && d < -clear) {
                ++border;
                borderWrong += !inside(l, graphics::lightnessOf(AuxLight::DangerBorder));
            } else if (d > clear) {
                glow += l > graphics::lightnessOf(Layer::Context).max + 0.5f;
            }
        });
        CHECK(core > 5'000);
        CHECK(coreWrong == 0);
        CHECK(border > 300);
        CHECK(borderWrong == 0);
        CHECK(glow == 0);
    }
}

TEST_CASE("NT-08: rings and arcs that open, turn or close are drawn as they collide", "[render][gpu]") {
    // Radius of the middle line reached in tick 82, ten ticks after the activation.
    struct Case {
        float x, y, radius, halfThickness, halfSpan, angle;
        bool arc;
    };
    const std::vector<Case> cases{
        {-250, -250, 60, 8, 0.5f, 2.5f, false}, // with a gap
        {0, -250, 60, 8, 2.4f, 1.0f, true},     // more than half a turn
        {250, -250, 60, 8, 1.5f, -2.0f, true},
        {-250, 0, 5.5f, 6, 0.0f, 0.0f, false},  // closing: the hole is gone
        {0, 0, 6, 6, 0.0f, 0.0f, false},
        {250, 0, -2, 8, 0.0f, 0.0f, false},     // past its centre, still a small disc
        {-250, 250, -9, 8, 0.0f, 0.0f, false},  // nothing left
        {0, 250, 5, 12, 0.6f, 0.7f, false},     // a gap in a filled ring
        {250, 250, 4, 12, 0.8f, 0.4f, true},
    };
    // Straight from the definition in hazard.h, with no distance formula.
    const auto touches = [](const Case& c, float x, float y) {
        if (std::abs(std::hypot(x, y) - c.radius) > c.halfThickness) return false;
        const float off = std::abs(std::remainder(std::atan2(y, x) - c.angle, 2.0f * kPi));
        if (c.arc) return off <= c.halfSpan;
        return c.halfSpan == 0.0f || off >= c.halfSpan;
    };
    // How many of the points within `reach` belong to the shape: all, none or some.
    const auto around = [&](const Case& c, float x, float y, float reach) {
        int in = touches(c, x, y), points = 1;
        for (const float r : {reach / 3, reach * 2 / 3, reach}) {
            for (int k = 0; k < 24; ++k) {
                const float a = 2.0f * kPi * static_cast<float>(k) / 24.0f;
                in += touches(c, x + r * std::cos(a), y + r * std::sin(a));
                ++points;
            }
        }
        return in == points ? 1 : in == 0 ? 0 : -1;
    };
    Stage stage;
    std::uint64_t id = 1;
    for (const Case& c : cases) {
        const auto body = c.arc ? arcOf(20.0f, c.halfThickness, c.halfSpan) : ringOf(20.0f, c.halfThickness, c.halfSpan);
        stage.add(threat(id++, 0, 72, 200, body, {.x = c.x, .y = c.y, .angle = c.angle, .radialVelocity = (c.radius - 20.0f) / 10.0f}));
    }
    stage.view.tick = 82;
    const Shot s = stage.shot();
    const Shot debug = stage.shot(ViewMode::Debug);
    const float px = s.pixel();
    for (std::size_t i = 0; i < cases.size(); ++i) {
        const Case& c = cases[i];
        CAPTURE(i);
        int core = 0, coreWrong = 0, glow = 0, lineInside = 0;
        s.each(c.x, c.y, 80, [&](float wx, float wy, float l, Rgb) {
            const float x = wx - c.x, y = wy - c.y;
            if (around(c, x, y, graphics::kDangerBorderU + 0.6f * px) == 1) {
                ++core;
                coreWrong += !inside(l, graphics::lightnessOf(Layer::DangerCore));
            } else if (around(c, x, y, px) == 0) {
                glow += l > graphics::lightnessOf(Layer::Context).max + 0.5f;
            }
        });
        const float middle = c.angle + (c.arc ? 0.0f : kPi); // the label of the debug view starts here
        const float labelX = c.x + c.radius * std::cos(middle), labelY = c.y + c.radius * std::sin(middle);
        debug.each(c.x, c.y, 80, [&](float wx, float wy, float, Rgb colour) {
            const float right = (wx - labelX) / px, down = (wy - labelY) / px;
            if (right > 6.0f && right < 80.0f && down > -14.0f && down < 0.0f) return;
            lineInside += around(c, wx - c.x, wy - c.y, 2.0f * px) == 1 && colour.r > colour.g + 8;
        });
        CHECK((core > 0) == (c.radius + c.halfThickness > 0.0f));
        CHECK(coreWrong == 0);
        CHECK(glow == 0);
        CHECK(lineInside == 0); // no collision limit drawn where there is none
    }
    // The telegraph of a ring without a hole has no dashes in its middle.
    stage.pool.clear();
    stage.add(threat(50, 0, 72, 200, ringOf(5.5f, 6.0f)));
    stage.view.tick = 0;
    const Shot telegraph = stage.shot();
    CHECK(telegraph.bright(0.0f, 0.0f, 13.0f, 45.0f) > 20);
    CHECK(telegraph.bright(0.0f, 0.0f, 4.0f, 45.0f) == 0);
}

TEST_CASE("writePng refuses a frame whose size does not match its pixels", "[render]") {
    const auto png = std::filesystem::temp_directory_path() / ("cymatica_write_png_" + std::to_string(std::random_device{}()) + ".png");
    const std::vector<std::uint8_t> pixels(4 * 2 * 3, 128);
    for (const auto& [w, h] : {std::pair{4, 3}, std::pair{400, 200}, std::pair{4, 1}, std::pair{0, 2}, std::pair{-4, -2}}) {
        CAPTURE(w, h);
        CHECK_FALSE(graphics::writePng({w, h, pixels}, png));
        CHECK_FALSE(std::filesystem::exists(png));
    }
    CHECK(graphics::writePng({4, 2, pixels}, png));
    std::filesystem::remove(png);
}

TEST_CASE("NT-08: a telegraph has a dashed outline in its band and a darker filling", "[render][gpu]") {
    Stage stage;
    stage.add(threat(1, 0, 100, 200, discOf(30.0f)));
    stage.view.tick = 50; // half full
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{2560, 1440}}) {
        CAPTURE(w, h);
        const Shot s = stage.shot(ViewMode::Player, w, h);
        const float px = s.pixel();
        int fill = 0, fillWrong = 0, hollowWrong = 0, outline = 0, dash = 0, gap = 0, tooLight = 0;
        s.each(0, 0, 60, [&](float x, float y, float l, Rgb) {
            const float rho = std::hypot(x, y);
            tooLight += l > graphics::lightnessOf(Layer::Telegraph).max + 0.5f;
            if (rho < 15.0f - 0.6f * px) {
                ++fill;
                fillWrong += !inside(l, graphics::lightnessOf(AuxLight::TelegraphFill));
            } else if (rho > 15.0f + 0.6f * px && rho < 27.0f) {
                hollowWrong += l > graphics::lightnessOf(Layer::Context).max + 0.5f;
            } else if (std::abs(rho - 29.0f) < 1.0f - 0.6f * px) {
                ++outline;
                dash += inside(l, graphics::lightnessOf(Layer::Telegraph));
                gap += l < graphics::lightnessOf(Layer::Context).max + 0.5f;
            }
        });
        CHECK(fill > 400);
        CHECK(fillWrong == 0);
        CHECK(hollowWrong == 0);
        CHECK(tooLight == 0);
        REQUIRE(outline > 40);
        CHECK(dash > outline * 40 / 100);
        CHECK(gap > outline * 15 / 100);
    }
}

TEST_CASE("SEM-58: a threat about to light again where one is still lit fills in the dark from the middle", "[render][gpu]") {
    // Dark pixels along the short axis of a lit bar, half thickness 12 u, from the middle outwards.
    const auto dark = [](std::uint64_t tick, const core::HazardBody& body, const core::HazardMotion& place) {
        Stage stage;
        stage.add(threat(1, 0, 100, 300, barOf(90.0f, 12.0f)));
        stage.add(threat(2, 200, 320, 400, body, place));
        stage.view.tick = tick;
        const Shot s = stage.shot(ViewMode::Player, 2560, 1440);
        float reach = 0.0f;
        s.each(0, 0, 9, [&](float, float y, float l, Rgb) {
            if (inside(l, graphics::lightnessOf(graphics::AuxLight::TelegraphFill))) reach = std::max(reach, std::abs(y));
        });
        return reach;
    };
    // The last whole dark pixel is up to a pixel and a half inside the edge of the filling, which is blended.
    const auto reaches = [](float u, float edge) { return u <= edge && u > edge - 1.5f * 800.0f / 1440.0f; };
    const auto bar = barOf(90.0f, 12.0f);
    CHECK(reaches(dark(230, bar, {}), 3.0f)); // a quarter of the telegraph
    CHECK(reaches(dark(260, bar, {}), 6.0f)); // half
    CHECK(reaches(dark(290, bar, {}), 6.0f)); // never more than half: the bar still hurts and must look lit
    CHECK(reaches(dark(260, bar, {.angle = kPi}), 6.0f)); // the same bar, seen from the other end
    // Another place, direction or size is another threat: nothing changes on the lit one.
    CHECK(dark(260, bar, {.x = 4.0f}) == 0.0f);
    CHECK(dark(260, bar, {.angle = 0.2f}) == 0.0f);
    CHECK(dark(260, barOf(80.0f, 12.0f), {}) == 0.0f);
}

TEST_CASE("DIF-M35-01: a live threat hides neither the outline nor the rays of a telegraph", "[render][gpu]") {
    // As in nodal.breath: the same bar announced again while it is still lit. The border of a live bar and the dashes
    // share the same 2 u and nearly the same light, so the dark between the dashes is what tells them apart.
    const auto bar = barOf(90.0f, 12.0f);
    const core::HazardMotion place{.x = 20.0f, .y = -30.0f, .angle = 0.3f};
    const auto live = threat(1, 0, 100, 300, bar, place);
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{2560, 1440}}) {
        for (const bool announced : {true, false}) { // without a telegraph the measure must find none
            CAPTURE(w, h, announced);
            Stage stage;
            stage.add(live);
            if (announced) stage.add(threat(2, 200, 320, 400, bar, place));
            stage.view.tick = 260;
            const Shot s = stage.shot(ViewMode::Player, w, h);
            const float px = s.pixel();
            int outline = 0, dash = 0, gap = 0, core = 0, coreWrong = 0, middle = 0, middleDark = 0;
            s.each(20, -30, 100, [&](float x, float y, float l, Rgb) {
                const float d = boxDistance(x, y, 20, -30, 0.3f, 90, 12);
                if (std::abs(d + 1.0f) < 1.0f - 0.6f * px) {
                    ++outline;
                    dash += inside(l, graphics::lightnessOf(Layer::Telegraph));
                    gap += l < graphics::lightnessOf(Layer::Context).max + 0.5f;
                } else if (d < -2.0f - 0.8f * px && d > -6.0f + 0.8f * px) { // the bar still looks lit
                    ++core;
                    coreWrong += !inside(l, graphics::lightnessOf(Layer::DangerCore));
                } else if (d < -6.0f - 0.8f * px) { // half filled: the middle is the filling of the telegraph (SEM-58)
                    ++middle;
                    middleDark += inside(l, graphics::lightnessOf(graphics::AuxLight::TelegraphFill));
                }
            });
            REQUIRE(outline > 100);
            REQUIRE(core > 500);
            REQUIRE(middle > 500);
            CHECK(coreWrong == 0);
            CHECK(middleDark == (announced ? middle : 0));
            if (announced) {
                CHECK(dash > outline * 40 / 100);
                CHECK(gap > outline * 15 / 100);
            } else {
                CHECK(dash + gap == 0);
            }
        }
    }

    // The same for the round shapes, a ring announced under a lit one.
    for (const bool announced : {true, false}) {
        CAPTURE(announced);
        Stage stage;
        stage.add(threat(1, 0, 100, 300, ringOf(80.0f, 10.0f)));
        if (announced) stage.add(threat(2, 200, 320, 400, ringOf(80.0f, 10.0f)));
        stage.view.tick = 260;
        const Shot s = stage.shot();
        const float px = s.pixel();
        int outline = 0, dash = 0, gap = 0, middle = 0, middleDark = 0;
        s.each(0, 0, 95, [&](float x, float y, float l, Rgb) {
            const float across = std::abs(std::hypot(x, y) - 80.0f);
            if (across < 5.0f - 0.8f * px) {
                ++middle;
                middleDark += inside(l, graphics::lightnessOf(graphics::AuxLight::TelegraphFill));
            }
            if (std::abs(across - 9.0f) >= 1.0f - 0.6f * px) return;
            ++outline;
            dash += inside(l, graphics::lightnessOf(Layer::Telegraph));
            gap += l < graphics::lightnessOf(Layer::Context).max + 0.5f;
        });
        REQUIRE(outline > 100);
        REQUIRE(middle > 500);
        CHECK(middleDark == (announced ? middle : 0));
        CHECK((announced ? dash > outline * 40 / 100 : dash == 0));
        CHECK((announced ? gap > outline * 15 / 100 : gap == 0));
    }

    // A small disc announced under a wide lit bar: its outline and its ray cross the core.
    Stage stage;
    stage.add(threat(1, 0, 100, 300, barOf(120.0f, 40.0f)));
    stage.view.tick = 260;
    const auto signs = [&] {
        int outline = 0, ray = 0;
        const Shot s = stage.shot();
        s.each(0, 0, 36, [&](float x, float y, float l, Rgb) {
            const float d = discDistance(x, y, 0, 0, 10);
            outline += d > -2.0f && d < 0.0f && l < 65.0f;
            ray += d > 2.0f && std::abs(y) < 1.5f && x > 0 && l < 75.0f;
        });
        return std::pair{outline, ray};
    };
    CHECK(signs() == std::pair{0, 0});
    stage.add(threat(2, 200, 320, 400, discOf(10.0f), {.velocityX = 1.0f}));
    const auto [outline, ray] = signs();
    CHECK(outline > 30);
    CHECK(ray > 8);
}

TEST_CASE("A telegraph turns into danger, and danger breaks, in the exact tick", "[render][gpu]") {
    Stage stage;
    const auto h = threat(1, 0, 100, 160, discOf(20.0f), {.x = 40.0f, .y = 60.0f});
    const auto handle = stage.pool.claim(h);
    REQUIRE(handle);
    const auto look = [&](std::uint64_t tick) {
        stage.view.tick = tick;
        return stage.shot();
    };
    const float danger = graphics::lightnessOf(Layer::DangerCore).min;
    CHECK(look(99).bright(40, 60, 25, danger) == 0);
    CHECK(look(100).bright(40, 60, 25, danger) > 500);
    CHECK(look(159).bright(40, 60, 25, danger) > 500);
    REQUIRE(stage.pool.release(*handle)); // as the scheduler does in step 160
    const Shot end = look(160);
    CHECK(end.bright(40, 60, 25, graphics::lightnessOf(Layer::Context).max + 0.5f) == 0);
    int crumbs = 0;
    end.each(40, 60, 22, [&](float x, float y, float l, Rgb) {
        crumbs += l > 14.0f && std::abs(std::hypot(x - 40, y - 60) - 19.0f) < 1.5f;
    });
    CHECK(crumbs > 10);
    crumbs = 0;
    look(160 + graphics::kDissolveTicks).each(40, 60, 22, [&](float x, float y, float l, Rgb) {
        crumbs += l > 14.0f && std::abs(std::hypot(x - 40, y - 60) - 19.0f) < 1.5f;
    });
    CHECK(crumbs < 10); // only the field
}

TEST_CASE("NT-07: telegraphs near the border are whole", "[render][gpu]") {
    const auto outlineAt = [](float x, float y) {
        Stage stage;
        stage.add(threat(1, 0, 100, 200, discOf(7.0f), {.x = x, .y = y}));
        stage.view.tick = 10;
        return stage.shot().bright(x, y, 9.0f, 45.0f);
    };
    const int reference = outlineAt(0.0f, 0.0f);
    REQUIRE(reference > 20);
    const float limit = graphics::kBorderInnerU - 7.0f;
    for (const auto& [x, y] : {std::pair{limit, 0.0f}, std::pair{-limit, 0.0f}, std::pair{0.0f, limit}, std::pair{0.0f, -limit},
                               std::pair{limit, limit}, std::pair{-limit, -limit}, std::pair{limit, -limit}, std::pair{-limit, limit}}) {
        CAPTURE(x, y);
        CHECK(outlineAt(x, y) >= reference * 80 / 100);
    }
    CHECK(outlineAt(graphics::kBorderOuterU, 0.0f) < reference * 80 / 100); // half off the plate: the check can fail

    // A wave or a bar may start on the line itself: the half under the border is drawn as well as the other.
    Stage stage;
    stage.add(threat(1, 0, 100, 200, barOf(200.0f, 10.0f), {.x = 0.0f, .y = -graphics::kBorderInnerU}));
    stage.add(threat(2, 0, 100, 200, ringOf(40.0f, 6.0f), {.x = graphics::kBorderInnerU, .y = 200.0f}));
    stage.view.tick = 10;
    const Shot s = stage.shot();
    const auto line = [&](float y) {
        int n = 0;
        s.each(0, y, 190, [&](float, float wy, float l, Rgb) { n += std::abs(wy - y) < 1.2f && l >= 45.0f; });
        return n;
    };
    CHECK(line(-graphics::kBorderInnerU + 9.0f) > 100);
    CHECK(line(-graphics::kBorderInnerU - 9.0f) >= line(-graphics::kBorderInnerU + 9.0f) * 80 / 100);
    int overBorder = 0;
    s.each(391, 200, 60, [&](float x, float, float l, Rgb) { overBorder += x > 384.0f && x < 399.0f && l >= 45.0f; });
    CHECK(overBorder > 20);
}

TEST_CASE("NT-09: at 720p the smallest telegraph is dashed and its rays are no grains", "[render][gpu]") {
    Stage stage;
    stage.view.figure = {3, 5};
    stage.view.tick = 30;
    // On the main diagonal, a nodal line of every figure, moving along it.
    stage.add(threat(1, 0, 100, 200, discOf(core::kMinHazardRadiusU), {.x = 100.0f, .y = 100.0f, .velocityX = 1.0f, .velocityY = 1.0f}));
    const Shot s = stage.shot();

    int changes = 0;
    float lightest = 0.0f, darkest = 100.0f;
    std::optional<bool> last, first;
    for (int k = 0; k < 360; ++k) {
        const float a = static_cast<float>(k) * kPi / 180.0f;
        const float l = s.at(100 + 5.0f * std::cos(a), 100 + 5.0f * std::sin(a));
        lightest = std::max(lightest, l);
        darkest = std::min(darkest, l);
        const bool on = l > 42.0f;
        if (last && *last != on) ++changes;
        if (!first) first = on;
        last = on;
    }
    changes += *first != *last;
    CAPTURE(lightest, darkest);
    CHECK(changes >= 8); // at least four dashes
    CHECK(lightest >= 52.0f);
    CHECK(darkest <= 32.0f);

    // The ray: pixels along the diagonal ahead of the disc, all far lighter than the lightest grain.
    int ray = 0;
    s.each(115, 115, 14, [&](float x, float y, float l, Rgb) {
        ray += std::abs(x - y) < 2.0f && std::hypot(x - 100, y - 100) > 8.0f && l >= 45.0f;
    });
    CHECK(ray >= 8);
    stage.pool.clear();
    stage.view.tick = 0;
    CHECK(stage.shot().bright(115, 115, 14, graphics::lightnessOf(Layer::Context).max + 0.5f) == 0); // grains alone
}

TEST_CASE("The Seme is the only white, its core is the hitbox and it wears a dark halo", "[render][gpu]") {
    Stage stage;
    stage.view.showPlayer = true;
    stage.view.player.x = 50.0f;
    stage.view.player.y = -30.0f;
    stage.view.beatPhase = 0.5f; // the wave is at 17 u
    stage.add(threat(1, 0, 72, 300, discOf(12.0f), {.x = 76.0f, .y = -30.0f})); // a danger over the halo
    stage.add(threat(2, 0, 72, 300, barOf(100.0f, 12.0f), {.x = 0.0f, .y = 200.0f}));
    stage.view.tick = 100;
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{2560, 1440}}) {
        CAPTURE(w, h);
        const Shot s = stage.shot(ViewMode::Player, w, h);
        const float px = s.pixel();
        int core = 0, coreWrong = 0, white = 0, ring = 0, ringWrong = 0, halo = 0;
        s.all([&](float x, float y, float l, Rgb) {
            const float rho = std::hypot(x - 50, y + 30);
            if (rho < 3.0f - 0.6f * px) {
                ++core;
                coreWrong += l < 99.9f;
            } else if (rho > 3.0f + 0.6f * px) {
                white += l > graphics::lightnessOf(Layer::DangerCore).max + 0.5f;
            }
            if (std::abs(rho - 12.0f) < 1.0f - 0.6f * px) {
                ++ring;
                ringWrong += !inside(l, graphics::lightnessOf(AuxLight::SemeRing));
            }
            if (rho > 18.5f && rho < 21.0f && discDistance(x, y, 76, -30, 12) > 1.0f) {
                halo += l > graphics::lightnessOf(Layer::Background).max;
            }
        });
        CHECK(core > 5);
        CHECK(coreWrong == 0);
        CHECK(white == 0);
        CHECK(ring > 10);
        CHECK(ringWrong == 0);
        CHECK(halo == 0);
        CHECK(inside(s.at(70, -30), graphics::lightnessOf(Layer::DangerCore))); // inside the halo and still danger
    }
}

TEST_CASE("NT-22: the ring doubles while the dash makes the Seme invulnerable", "[render][gpu]") {
    Stage stage;
    stage.view.showPlayer = true;
    const auto innerRing = [&] {
        const Shot s = stage.shot();
        int n = 0;
        s.each(0, 0, 10, [&](float x, float y, float l, Rgb) {
            n += std::abs(std::hypot(x, y) - 7.0f) < 0.5f && inside(l, graphics::lightnessOf(AuxLight::SemeRing));
        });
        return n;
    };
    for (std::uint64_t tick = 98; tick < 110; ++tick) {
        CAPTURE(tick);
        stage.view.tick = tick;
        stage.view.invulnerable = tick >= 100 && tick < 106;
        stage.view.player.nextDashTick = tick > 100 ? 160 : 0;
        CHECK((innerRing() > 8) == stage.view.invulnerable);
    }
}

TEST_CASE("The ring shows the recharge of the dash and breaks after a hit", "[render][gpu]") {
    Stage stage;
    stage.view.showPlayer = true;
    stage.view.tick = 130;
    const auto lit = [&] {
        const Shot s = stage.shot();
        int n = 0;
        for (int k = 0; k < 360; ++k) {
            const float a = static_cast<float>(k) * kPi / 180.0f;
            float best = 0.0f;
            for (float r = 11.0f; r <= 15.0f; r += 0.5f) best = std::max(best, s.at(r * std::cos(a), r * std::sin(a)));
            n += best > 65.0f;
        }
        return n;
    };
    stage.view.beatPhase = 0.95f; // the wave is out of the way
    CHECK(lit() > 340);
    stage.view.player.nextDashTick = 160; // half way
    const int half = lit();
    CHECK(half > 150);
    CHECK(half < 220);
    stage.view.player.nextDashTick = 0;
    stage.view.ticksSinceHit = 3;
    stage.view.beatPhase = 0.05f; // the wave, when there is one, lies on the ring
    const int broken = lit();
    CHECK(broken > 100);
    CHECK(broken < 300);
}

TEST_CASE("Walls are opaque, in the band of the structure, under the threats", "[render][gpu]") {
    Stage stage;
    const std::vector<gameplay::Wall> walls{{-100.0f, 50.0f, 60.0f, 30.0f}};
    stage.view.walls = walls;
    stage.add(threat(1, 0, 72, 200, discOf(10.0f), {.x = -100.0f, .y = 50.0f}));
    stage.view.tick = 100;
    const Shot s = stage.shot();
    int wall = 0, wrong = 0;
    s.each(-100, 50, 59, [&](float x, float y, float l, Rgb) {
        if (std::abs(y - 50) > 29 || discDistance(x, y, -100, 50, 10) < 1.0f) return;
        ++wall;
        wrong += !inside(l, graphics::lightnessOf(Layer::Structure));
    });
    CHECK(wall > 2'000);
    CHECK(wrong == 0);
    CHECK(inside(s.at(-100, 50), graphics::lightnessOf(Layer::DangerCore)));
}

TEST_CASE("Debug colours appear in the debug view and never in the player view", "[render][gpu]") {
    Stage stage;
    stage.view.showPlayer = true;
    stage.view.invulnerable = true;
    stage.view.ticksSinceHit = 2;
    stage.view.figure = {2, 7};
    const std::vector<gameplay::Wall> walls{{-100.0f, 50.0f, 60.0f, 30.0f}};
    stage.view.walls = walls;
    stage.add(threat(1, 0, 72, 200, ringOf(80.0f, 8.0f, 0.4f), {.x = 100.0f}));
    stage.add(threat(2, 50, 172, 200, arcOf(80.0f, 8.0f, 0.7f), {.x = -200.0f, .angularVelocity = 0.02f}));
    stage.add(threat(3, 50, 172, 200, barOf(90.0f, 8.0f), {.y = 250.0f, .velocityY = -1.0f}));
    stage.view.tick = 100;
    const auto warm = [](const Shot& s) {
        int n = 0;
        s.all([&](float, float, float, Rgb c) { n += c.r > c.g + 8; });
        return n;
    };
    CHECK(warm(stage.shot(ViewMode::Player)) == 0);
    CHECK(warm(stage.shot(ViewMode::Debug)) > 500);
    CHECK(warm(stage.shot(ViewMode::Player)) == 0); // nothing left over from the debug view
}

TEST_CASE("captureView writes a 1280 x 720 PNG, only on a tick boundary", "[render][gpu]") {
    Stage stage;
    const auto png = std::filesystem::temp_directory_path() / ("cymatica_capture_view_" + std::to_string(std::random_device{}()) + ".png");
    const auto size = graphics::captureView(*stage.renderer, stage.view, ViewMode::Player, png);
    REQUIRE(size);
    CHECK(std::filesystem::file_size(png) == *size);
    std::ifstream in(png, std::ios::binary);
    std::vector<unsigned char> head(24);
    in.read(reinterpret_cast<char*>(head.data()), 24);
    in.close();
    CHECK(std::string(head.begin() + 1, head.begin() + 4) == "PNG");
    CHECK(head[18] * 256 + head[19] == 1280);
    CHECK(head[22] * 256 + head[23] == 720);
    std::filesystem::remove(png);
    stage.view.interpolation = 0.5f;
    CHECK_FALSE(graphics::captureView(*stage.renderer, stage.view, ViewMode::Player, png));
    CHECK_FALSE(std::filesystem::exists(png));
}

TEST_CASE("The same view always gives the same pixels", "[render][gpu]") {
    Stage stage;
    stage.view.showPlayer = true;
    stage.view.figure = {4, 7};
    stage.add(threat(1, 0, 72, 200, arcOf(80.0f, 8.0f, 0.7f), {.angularVelocity = 0.02f}));
    stage.view.tick = 100;
    const auto first = stage.shot().frame.rgb;
    stage.view.figure = {1, 2};
    (void)stage.shot();
    stage.view.figure = {4, 7};
    CHECK(stage.shot().frame.rgb == first);
}

TEST_CASE("Full pools draw in time", "[render][gpu][perf]") {
    Stage stage;
    stage.view.showPlayer = true;
    stage.view.figure = {5, 8};
    for (std::uint64_t i = 0; i < core::kDiscPoolCapacity; ++i) {
        const float a = static_cast<float>(i) * 2.4f;
        const float r = 15.0f * std::sqrt(static_cast<float>(i));
        stage.add(threat(i, 0, i % 2 ? 72 : 172, 300, discOf(6.0f), {.x = r * std::cos(a), .y = r * std::sin(a), .velocityX = 1.0f}));
    }
    for (std::uint64_t i = 0; i < core::kExtendedPoolCapacity; ++i) {
        stage.add(threat(1'000 + i, 0, i % 2 ? 72 : 172, 300, ringOf(20.0f + 2.5f * static_cast<float>(i), 6.0f), {.radialVelocity = 0.5f}));
    }
    stage.view.tick = 100;
    (void)stage.shot();
    const auto start = std::chrono::steady_clock::now();
    constexpr int kFrames = 30;
    for (int k = 0; k < kFrames; ++k) (void)stage.shot();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / kFrames;
    WARN("full pools, drawing plus reading the pixels back: " << ms << " ms per frame");
    CHECK(ms < 33.0);
}

TEST_CASE("VisualProbe records a hand-made scene from telegraph to end", "[render][gpu]") {
    // Test data, not a generated level: the patterns of M3.2c and the pool of M3.2b are other tracks.
    struct Entry {
        core::PlannedHazard hazard;
        const char* pattern;
        std::optional<gameplay::HazardHandle> handle;
    };
    std::vector<Entry> entries;
    std::uint64_t id = 100;
    const auto plan = [&](const char* pattern, std::uint64_t telegraph, std::uint64_t activation, std::uint64_t end,
                          core::HazardBody body, core::HazardMotion motion) {
        entries.push_back({threat(id++, telegraph, activation, end, body, motion), pattern, std::nullopt});
    };
    for (int k = 0; k < 12; ++k) {
        const float a = 2.0f * kPi * static_cast<float>(k) / 12.0f;
        plan("fixture_radial", 10, 90, 230, discOf(7.0f), {.x = 60 + 30 * std::cos(a), .y = -150 + 30 * std::sin(a),
                                                           .velocityX = std::cos(a), .velocityY = std::sin(a)});
    }
    for (int k = 0; k < 8; ++k) {
        const float a = 2.0f * kPi * (static_cast<float>(k) + 0.3f) / 8.0f;
        plan("fixture_small", 60, 140, 260, discOf(6.0f), {.x = 290 + 24 * std::cos(a), .y = 24 * std::sin(a),
                                                           .velocityX = -0.8f + 0.3f * std::cos(a), .velocityY = 0.3f * std::sin(a)});
    }
    plan("fixture_ring", 30, 120, 280, ringOf(60.0f, 8.0f), {.x = -383.0f, .y = -383.0f, .radialVelocity = 1.4f});
    plan("fixture_gap", 100, 190, 270, ringOf(40.0f, 7.0f, 0.5f), {.x = -120.0f, .y = 180.0f, .angle = -kPi / 2,
                                                                  .angularVelocity = 0.01f, .radialVelocity = 0.8f});
    plan("fixture_bar", 20, 130, 210, barOf(383.0f, 11.0f), {.x = 0.0f, .y = 300.0f});
    plan("fixture_sweep", 120, 200, 290, barOf(150.0f, 8.0f), {.x = -383.0f, .y = 60.0f, .angle = kPi / 2, .velocityX = 1.5f});
    plan("fixture_arc", 38, 110, 250, arcOf(90.0f, 7.0f, 0.6f), {.x = 150.0f, .y = 150.0f, .angle = 0.5f, .angularVelocity = 0.02f});
    for (const auto& [x, y] : {std::pair{377.0f, -377.0f}, std::pair{377.0f, 377.0f}, std::pair{-377.0f, 377.0f}}) {
        plan("fixture_corner", 80, 180, 240, discOf(6.0f), {.x = x, .y = y, .velocityX = -x / 377.0f, .velocityY = -y / 377.0f});
    }
    const std::vector<gameplay::Wall> walls{{-230.0f, -20.0f, 75.0f, 22.0f}, {250.0f, -250.0f, 22.0f, 60.0f}};

    Stage stage;
    stage.view.showPlayer = true;
    stage.view.walls = walls;
    stage.view.figure = {3, 5};

    cacp::VisualProbeManifest m;
    m.buildId = CYMATICA_BUILD_ID;
    m.runSeed = 100; // nothing is drawn at random here
    m.playerProfileVersion = stage.view.profile->version;
    m.visualInvariantsVersion = graphics::kVisualInvariantsVersion;
    m.mappingMode = "fixture";
    m.firstTick = 0;
    m.lastTick = 320;
    for (const Entry& e : entries) m.hazards.push_back(cacp::describeHazard(e.hazard, e.pattern));

    cacp::VisualProbeHooks hooks;
    hooks.advanceTo = [&](std::uint64_t tick, cacp::VisualProbeScene& scene) {
        for (Entry& e : entries) { // ends before starts, as P-10
            if (e.handle && tick >= e.hazard.timing.endTick()) {
                (void)stage.pool.release(*e.handle);
                e.handle.reset();
            }
        }
        for (Entry& e : entries) {
            if (!e.handle && e.hazard.timing.occupiesAt(tick)) e.handle = stage.pool.claim(e.hazard);
            if (!e.hazard.timing.occupiesAt(tick)) continue;
            if (e.hazard.timing.activeAt(tick)) ++scene.activeHazards;
            else ++scene.telegraphs;
        }
        scene.walls = static_cast<std::uint32_t>(walls.size());
        auto& v = stage.view;
        v.tick = tick;
        v.beatPhase = static_cast<float>(tick % 60) / 60.0f; // 120 BPM
        const float t = static_cast<float>(tick);
        v.player.x = -20.0f + 60.0f * std::sin(t * 0.02f);
        v.player.y = 60.0f + 40.0f * std::cos(t * 0.027f);
        v.invulnerable = tick >= 152 && tick < 158;
        v.player.nextDashTick = tick > 152 ? 212 : 0;
        v.ticksSinceHit = tick >= 240 ? static_cast<std::uint32_t>(tick - 240) : UINT32_MAX;
        return true;
    };
    hooks.capture = [&](const std::string& view, const std::filesystem::path& png) {
        return graphics::captureView(*stage.renderer, stage.view, view == "debug" ? ViewMode::Debug : ViewMode::Player, png);
    };

    const std::filesystem::path out = std::filesystem::path(CYMATICA_SOURCE_DIR) / "artifacts/cacp/visual_probe_m3_2d";
    REQUIRE(cacp::runVisualProbe(m, out, hooks));
    CHECK(m.complete);
    CHECK(m.missingTicks.empty());
    CHECK(m.frames.size() == 2 * cacp::visualProbeTicks(0, 320, m.hazards).size());

    for (const auto& [event, view] : {std::pair{100ULL, "player"}, std::pair{100ULL, "debug"}, std::pair{123ULL, "player"}}) {
        const auto h = std::find_if(m.hazards.begin(), m.hazards.end(), [e = event](const auto& x) { return x.eventId == e; });
        REQUIRE(h != m.hazards.end());
        std::vector<graphics::SheetCell> cells;
        for (const auto& k : cacp::keyMoments(m, *h, view)) cells.push_back({out / m.frames[k.frame].file, k.label});
        CHECK(cells.size() == 6);
        const auto name = "sheet_" + std::to_string(event) + "_" + view + ".png";
        CHECK(graphics::writeSheet(cells, out / name));
    }
}
