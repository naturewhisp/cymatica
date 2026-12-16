#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "allocation_tracker.h"
#include "scene.h"
#include "visual_invariants.h"
#include "visual_palette.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// M3.2d: what the renderer decides without a GPU.
using namespace cymatica;
using Catch::Approx;
using graphics::ThreatPhase;

namespace {

// Telegraph, activation and end in ticks.
core::PlannedHazard threat(std::uint64_t id, std::uint64_t telegraph, std::uint64_t activation, std::uint64_t end) {
    return {.eventId = id, .timing = core::HazardTiming::create(400 * telegraph, 400 * activation, 400 * end).value()};
}

bool inside(float l, graphics::LightnessBand band) { return l >= band.min - 0.05f && l <= band.max + 0.05f; }

} // namespace

TEST_CASE("Lightness is CIE L*", "[render]") {
    CHECK(graphics::lightness({0, 0, 0}) == Approx(0.0f).margin(0.01));
    CHECK(graphics::lightness({255, 255, 255}) == Approx(100.0f).margin(0.01));
    CHECK(graphics::lightness({119, 119, 119}) == Approx(50.03f).margin(0.05)); // the middle grey of CIE L*
}

TEST_CASE("NT-08: every colour sits in its band, auxiliary lights in their own", "[render]") {
    for (std::size_t i = 0; i < graphics::kLayerColour.size(); ++i) {
        CAPTURE(i);
        CHECK(inside(graphics::lightness(graphics::kLayerColour[i]), graphics::kLightness[i]));
    }
    for (std::size_t i = 0; i < graphics::kAuxColour.size(); ++i) {
        CAPTURE(i);
        CHECK(inside(graphics::lightness(graphics::kAuxColour[i]), graphics::kAuxLightness[i]));
    }
    // The lights of a sign that moves never look like another sign: their bands touch no band of kLightness.
    for (const auto aux : {graphics::AuxLight::TelegraphFill, graphics::AuxLight::DangerBorder, graphics::AuxLight::SemeRing}) {
        for (const graphics::LightnessBand layer : graphics::kLightness) {
            const auto a = graphics::lightnessOf(aux);
            CHECK((a.max < layer.min || a.min > layer.max));
        }
    }
    CHECK(graphics::lightness(graphics::kOutsideColour) <= graphics::lightnessOf(graphics::Layer::Background).max);
    // The check can fail: a telegraph as dark as a wall, a white danger.
    CHECK_FALSE(inside(graphics::lightness(graphics::colourOf(graphics::Layer::Structure)),
                       graphics::lightnessOf(graphics::Layer::Telegraph)));
    CHECK_FALSE(inside(graphics::lightness({255, 255, 255}), graphics::lightnessOf(graphics::Layer::DangerCore)));
}

TEST_CASE("Debug colours are warm, the player palette never is", "[render]") {
    for (const graphics::Rgb c : {graphics::kDebugActive, graphics::kDebugTelegraph, graphics::kDebugText}) CHECK(c.r > c.g + 30);
    for (const graphics::Rgb c : graphics::kLayerColour) CHECK(c.r <= c.g);
    for (const graphics::Rgb c : graphics::kAuxColour) CHECK(c.r <= c.g);
    CHECK(graphics::kOutsideColour.r <= graphics::kOutsideColour.g);
}

TEST_CASE("The plate is centred, whole and square in any window", "[render]") {
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{720, 1280}, std::pair{1000, 1000}}) {
        CAPTURE(w, h);
        const auto l = graphics::layoutFor(w, h);
        CHECK(l.x(0.0f) == Approx(w * 0.5f));
        CHECK(l.y(0.0f) == Approx(h * 0.5f));
        CHECK(l.x(100.0f) - l.x(0.0f) == Approx(l.y(100.0f) - l.y(0.0f)));
        const float extreme = graphics::kOuterLineU + 1.0f + graphics::kBorderVibrationU;
        CHECK(l.x(-extreme) >= 0.0f);
        CHECK(l.y(-extreme) >= 0.0f);
        CHECK(l.x(extreme) <= static_cast<float>(w));
        CHECK(l.y(extreme) <= static_cast<float>(h));
    }
}

TEST_CASE("A telegraph fills linearly over its ticks and becomes danger in the activation tick", "[render]") {
    graphics::ThreatScene scene;
    const std::array live{threat(1, 100, 200, 260)};
    CHECK(scene.update(live, 99, 0.0f).empty());
    for (const std::uint64_t tick : {100ULL, 125ULL, 150ULL, 199ULL}) {
        const auto items = scene.update(live, tick, 0.0f);
        REQUIRE(items.size() == 1);
        CHECK(items[0].phase == ThreatPhase::Telegraph);
        CHECK(items[0].progress == Approx(static_cast<float>(tick - 100) / 100.0f));
    }
    CHECK(scene.update(live, 199, 0.5f)[0].progress == Approx(0.995f));
    const auto items = scene.update(live, 200, 0.0f);
    REQUIRE(items.size() == 1);
    CHECK(items[0].phase == ThreatPhase::Active);
}

TEST_CASE("A threat moves between two ticks as the step does", "[render]") {
    graphics::ThreatScene scene;
    auto h = threat(1, 0, 100, 200);
    h.motion = {.x = 10.0f, .velocityX = 2.0f};
    const std::array live{h};
    CHECK(scene.update(live, 99, 0.9f)[0].pose.x == 10.0f); // still while announced
    CHECK(scene.update(live, 100, 0.0f)[0].pose.x == 10.0f);
    CHECK(scene.update(live, 100, 0.5f)[0].pose.x == Approx(11.0f));
    CHECK(scene.update(live, 101, 0.0f)[0].pose.x == Approx(12.0f));
}

TEST_CASE("The sign breaks in the very tick of the end", "[render]") {
    graphics::ThreatScene scene;
    auto h = threat(7, 0, 100, 160);
    h.motion = {.velocityX = 1.0f};
    const std::array live{h};
    REQUIRE(scene.update(live, 159, 0.0f)[0].phase == ThreatPhase::Active);

    SECTION("the pool has already freed the slot") {
        const auto items = scene.update({}, 160, 0.0f);
        REQUIRE(items.size() == 1);
        CHECK(items[0].phase == ThreatPhase::Dissolving);
        CHECK(items[0].progress == 0.0f);
        CHECK(items[0].pose.x == 60.0f); // where it ended, and there it stays
        CHECK(scene.update({}, 160, 0.0f).size() == 1); // the debug view of the same tick
        CHECK(scene.update({}, 169, 0.0f)[0].pose.x == 60.0f);
        CHECK(scene.update({}, 160 + graphics::kDissolveTicks - 1, 0.0f).size() == 1);
        CHECK(scene.update({}, 160 + graphics::kDissolveTicks, 0.0f).empty());
    }
    SECTION("the pool has not freed it yet: never drawn as danger after its end") {
        const auto items = scene.update(live, 160, 0.0f);
        REQUIRE(items.size() == 1);
        CHECK(items[0].phase == ThreatPhase::Dissolving);
    }
    SECTION("captures skip ticks") {
        const auto items = scene.update({}, 163, 0.0f);
        REQUIRE(items.size() == 1);
        CHECK(items[0].progress == Approx(3.0f / static_cast<float>(graphics::kDissolveTicks)));
    }
    SECTION("a threat that leaves before its end is forgotten") {
        CHECK(scene.update({}, 159, 0.0f).empty());
        CHECK(scene.update({}, 160, 0.0f).empty());
    }
    SECTION("a new run starts over") {
        CHECK(scene.update({}, 0, 0.0f).empty());
        CHECK(scene.update({}, 160, 0.0f).empty());
    }
}

TEST_CASE("Full pools: nothing is left out and nothing is allocated", "[render]") {
    graphics::ThreatScene scene;
    std::vector<core::PlannedHazard> live;
    for (std::uint64_t i = 0; i < graphics::ThreatScene::kCapacity; ++i) live.push_back(threat(i, 0, 100, 160));
    REQUIRE(scene.update(live, 159, 0.0f).size() == graphics::ThreatScene::kCapacity);
    std::vector<core::PlannedHazard> next;
    for (std::uint64_t i = 0; i < graphics::ThreatScene::kCapacity; ++i) next.push_back(threat(9'000 + i, 160, 260, 300));
    std::size_t drawn = 0;
    std::size_t allocations = 0;
    {
        const test::AllocationScope scope;
        drawn = scene.update(next, 160, 0.0f).size();
        allocations = scope.count();
    }
    CHECK(drawn == 2 * graphics::ThreatScene::kCapacity); // all ending, all starting
    CHECK(allocations == 0);
    // No frame until the second wave ends: the first one, long dissolved, takes no place from it.
    CHECK(scene.update({}, 300, 0.0f).size() == graphics::ThreatScene::kCapacity);
}

TEST_CASE("NT-22: the sign of the dash lasts its 6 ticks, the ring recharges from its start", "[render]") {
    // A dash pressed in step 100, as PlayerStep and PlayerState tell it: S(100) does not know it yet.
    gameplay::SimulationView view;
    int dashing = 0;
    for (std::uint64_t tick = 98; tick <= 162; ++tick) {
        view.tick = tick;
        view.invulnerable = tick >= 100 && tick < 106;
        view.player.nextDashTick = tick > 100 ? 160 : 0;
        view.player.dashTicksLeft = tick > 100 && tick < 106 ? static_cast<std::uint32_t>(106 - tick) : 0;
        const auto s = graphics::semeOf(view);
        CAPTURE(tick);
        CHECK(s.dashing == view.invulnerable);
        dashing += s.dashing;
        if (tick < 100 || tick >= 160) CHECK(s.ringCharge == 1.0f);
        else CHECK(s.ringCharge == Approx(static_cast<float>(tick - 100) / 60.0f).margin(1e-6));
    }
    CHECK(dashing == 6);
}

TEST_CASE("The Seme moves between two ticks and its ring breaks for a quarter of a second", "[render]") {
    gameplay::SimulationView view;
    view.player.x = 10.0f;
    view.nextPlayerX = 12.0f;
    CHECK(graphics::semeOf(view).x == 10.0f);
    CHECK_FALSE(graphics::semeOf(view).broken);
    view.interpolation = 0.5f;
    CHECK(graphics::semeOf(view).x == Approx(11.0f));
    view.ticksSinceHit = 0;
    CHECK(graphics::semeOf(view).broken);
    view.ticksSinceHit = 29;
    CHECK(graphics::semeOf(view).broken);
    view.ticksSinceHit = 30;
    CHECK_FALSE(graphics::semeOf(view).broken);
}

TEST_CASE("Grains settle on the nodal lines of every figure, inside the border", "[render]") {
    const auto settled = [](core::ChladniFigure figure) {
        std::vector<graphics::Grain> grains(graphics::kGrainCount);
        graphics::settleGrains(figure, std::span<graphics::Grain, graphics::kGrainCount>(grains));
        for (const auto& g : grains) {
            REQUIRE(std::abs(g.x) <= graphics::kBorderInnerU - graphics::kMaxGrainRadiusU);
            REQUIRE(std::abs(g.y) <= graphics::kBorderInnerU - graphics::kMaxGrainRadiusU);
        }
        return grains;
    };
    const auto onLines = [](const std::vector<graphics::Grain>& grains, core::ChladniFigure figure) {
        const auto n = std::count_if(grains.begin(), grains.end(), [figure](const graphics::Grain& g) {
            return std::abs(graphics::chladniValue(figure, g.x, g.y)) < 0.12f;
        });
        return static_cast<double>(n) / static_cast<double>(grains.size());
    };
    const auto rest = settled({});
    for (std::uint8_t n = 1; n < 8; ++n) {
        for (std::uint8_t m = n + 1; m <= 8; ++m) {
            CAPTURE(int{n}, int{m});
            CHECK(onLines(settled({n, m}), {n, m}) > 0.95);
            CHECK(onLines(rest, {n, m}) < 0.3); // scattered: the check above can fail
        }
    }
    const auto a = settled({3, 5});
    const auto b = settled({3, 5});
    CHECK(std::equal(a.begin(), a.end(), b.begin(), [](auto p, auto q) { return p.x == q.x && p.y == q.y; }));
}
