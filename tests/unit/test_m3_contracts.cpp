#include <catch2/catch_test_macros.hpp>

#include "candidate_generator.h"
#include "fixed_step.h"
#include "hazard.h"
#include "hazard_pool.h"
#include "input_dispatcher.h"
#include "music_clock.h"
#include "music_pattern_bridge.h"
#include "pattern_buffer.h"
#include "plan_scheduler.h"
#include "player.h"
#include "player_command.h"
#include "run_record.h"
#include "sim_time.h"
#include "visual_invariants.h"
#include "visual_probe_manifest.h"

#include <algorithm>
#include <concepts>
#include <type_traits>

// M3.1: the frozen contracts of D-M3-01..07. The behaviour behind the interfaces is tested by the M3.2 tracks.
using namespace cymatica;

namespace {

core::PlannedHazard disc(std::uint64_t id, std::uint64_t telegraph, std::uint64_t activation, std::uint64_t end) {
    return {.eventId = id, .timing = *core::HazardTiming::create(telegraph, activation, end)};
}

} // namespace

TEST_CASE("M3 sim time agrees with the fixed step clock", "[m3_contracts][gameplay]") {
    const core::FixedStepAccumulator step;
    for (const std::uint64_t frame : {0ULL, 1ULL, 399ULL, 400ULL, 401ULL, 28'800ULL, 1'234'567ULL}) {
        CHECK(core::frameToTick(frame) == step.sampleFrameToTick(frame));
    }
    CHECK(core::audioCutFrame(1'000) == 17'800);
    CHECK(core::patternCutFrame(1'000) == 10'600);
}

TEST_CASE("M3 gameplay tempo range is 40 to 300 BPM, inclusive", "[m3_contracts][music_planner]") {
    CHECK(core::isGameplayTempo(40, 1));
    CHECK(core::isGameplayTempo(300, 1));
    CHECK(core::isGameplayTempo(241, 2));
    CHECK_FALSE(core::isGameplayTempo(39, 1));
    CHECK_FALSE(core::isGameplayTempo(301, 1));
    CHECK_FALSE(core::isGameplayTempo(79, 2));  // 39.5
    CHECK_FALSE(core::isGameplayTempo(601, 2)); // 300.5
    CHECK_FALSE(core::isGameplayTempo(120, 0));
    CHECK_FALSE(core::isGameplayTempo(UINT32_MAX, 1));
    CHECK_FALSE(core::isGameplayTempo(1, UINT32_MAX));
}

TEST_CASE("NT-01: a sixteenth is right in metres over 2, 4, 8 and 16", "[m3_contracts][patterns]") {
    // With BPM counted in quarter notes a sixteenth lasts 60 x 48000 / (4 x BPM) frames whatever the denominator.
    struct Metre { std::uint32_t num, den, expected; };
    for (const Metre m : {Metre{2, 2, 8}, Metre{4, 4, 4}, Metre{3, 4, 4}, Metre{3, 8, 2}, Metre{6, 8, 2},
                          Metre{5, 16, 1}, Metre{1, 16, 1}}) {
        CAPTURE(m.num, m.den);
        REQUIRE(core::sixteenthsPerBeat(m.den) == m.expected);
        audio::TempoMap map;
        map.timeSignatureNum = m.num;
        map.beatsPerBar = m.num;
        map.timeSignatureDen = m.den;
        const auto clock = audio::MusicClock::create(48'000, map);
        REQUIRE(clock);
        for (std::uint64_t s = 0; s <= 64; ++s) {
            CHECK(clock->frameAtBeatStep(0, s, core::sixteenthsPerBeat(m.den)) == 6'000 * s); // 120 BPM
        }
        // a bar is num x 16 / den sixteenths
        CHECK(clock->frameAtBar(1) == 6'000ULL * m.num * 16 / m.den);
    }
    for (const std::uint32_t den : {0u, 1u, 3u, 32u}) CHECK(core::sixteenthsPerBeat(den) == 0);
}

TEST_CASE("NT-01: at a tempo off the frame grid the sixteenth does not drift", "[m3_contracts][patterns]") {
    for (const std::uint32_t den : {2u, 4u, 8u, 16u}) {
        audio::TempoMap map;
        map.bpm = {140, 1};
        map.timeSignatureDen = den;
        const auto clock = audio::MusicClock::create(48'000, map);
        REQUIRE(clock);
        for (std::uint64_t s = 0; s < 2'000; ++s) {
            REQUIRE(clock->frameAtBeatStep(0, s, core::sixteenthsPerBeat(den)) == s * 60 * 48'000 / (4 * 140));
        }
    }
}

TEST_CASE("A threat cannot be built without a telegraph", "[m3_contracts][patterns]") {
    STATIC_CHECK_FALSE(std::is_default_constructible_v<core::HazardTiming>);
    STATIC_CHECK_FALSE(std::is_constructible_v<core::HazardTiming, std::uint64_t, std::uint64_t, std::uint64_t>);
    STATIC_CHECK_FALSE(std::is_default_constructible_v<core::PlannedHazard>);

    CHECK(core::HazardTiming::create(0, 28'800, 48'000));
    CHECK_FALSE(core::HazardTiming::create(0, 28'799, 48'000));      // under 0.6 s
    CHECK_FALSE(core::HazardTiming::create(48'000, 28'800, 96'000)); // backwards: no unsigned wrap
    CHECK_FALSE(core::HazardTiming::create(0, 28'800, 28'800));      // ends as it starts
    CHECK_FALSE(core::HazardTiming::create(0, 28'800, 10));
}

TEST_CASE("Telegraph, activation and end fall in three increasing ticks", "[m3_contracts][patterns]") {
    // Different frames, same tick: refused. Activation at tick 73, end one frame later still inside tick 73.
    CHECK_FALSE(core::HazardTiming::create(0, 28'801, 29'200));
    const auto t = core::HazardTiming::create(0, 28'801, 29'201);
    REQUIRE(t);
    CHECK(t->telegraphTick() == 0);
    CHECK(t->activationTick() == 73);
    CHECK(t->endTick() == 74);
    CHECK(t->occupiesAt(0));
    CHECK(t->occupiesAt(73));
    CHECK_FALSE(t->occupiesAt(74));
    CHECK_FALSE(t->activeAt(72));
    CHECK(t->activeAt(73));
    CHECK_FALSE(t->activeAt(74));
}

TEST_CASE("A threat stands still while announced and then moves by a closed formula", "[m3_contracts][patterns]") {
    auto h = disc(1, 0, 28'800, 480'000);
    h.motion = {.x = 10.0f, .y = -20.0f, .angle = 1.0f, .velocityX = 2.0f, .velocityY = 0.5f,
                .angularVelocity = 0.25f, .radialVelocity = 3.0f};
    CHECK(h.poseAt(0) == h.poseAt(72));
    CHECK(h.poseAt(72) == core::HazardPose{10.0f, -20.0f, 1.0f, 6.0f});
    CHECK(h.poseAt(76) == core::HazardPose{18.0f, -18.0f, 2.0f, 18.0f});
}

TEST_CASE("Plan events of one tick: end, then activation, then telegraph", "[m3_contracts][gameplay]") {
    using core::PlanEventKind;
    using gameplay::PlanEvent;
    std::vector<PlanEvent> events{
        {.kind = PlanEventKind::Telegraph, .sampleFrame = 401, .eventId = 1},
        {.kind = PlanEventKind::Activation, .sampleFrame = 500, .eventId = 9},
        {.kind = PlanEventKind::End, .sampleFrame = 800, .eventId = 7},
        {.kind = PlanEventKind::End, .sampleFrame = 800, .eventId = 6},
        {.kind = PlanEventKind::End, .sampleFrame = 700, .eventId = 8},
    };
    std::sort(events.begin(), events.end(), [](const PlanEvent& a, const PlanEvent& b) { return a.before(b); });
    std::vector<std::uint64_t> ids;
    for (const auto& e : events) ids.push_back(e.eventId);
    CHECK(ids == std::vector<std::uint64_t>{8, 6, 7, 9, 1});
}

TEST_CASE("Budgets leave a margin over the plan limits", "[m3_contracts][gameplay]") {
    STATIC_CHECK(core::kDiscPoolCapacity >= 2 * core::kMaxPlannedDiscs);
    STATIC_CHECK(core::kExtendedPoolCapacity >= 2 * core::kMaxPlannedExtended);
    STATIC_CHECK(core::poolOf(core::HazardShape::Disc) == core::HazardPoolKind::Disc);
    STATIC_CHECK(core::poolOf(core::HazardShape::Bar) == core::HazardPoolKind::Extended);
    STATIC_CHECK(core::poolOf(core::HazardShape::Ring) == core::HazardPoolKind::Extended);
    STATIC_CHECK(core::poolOf(core::HazardShape::Arc) == core::HazardPoolKind::Extended);

    generation::PatternBuffer buffer;
    CHECK(buffer.exposeFrame() == UINT64_MAX);
    for (std::size_t i = 0; i < generation::PatternBuffer::kCapacity; ++i) {
        REQUIRE(buffer.push(disc(i, 9'600 + 400 * (i % 7), 96'000, 192'000)));
    }
    CHECK(buffer.exposeFrame() == 9'600);
    CHECK_FALSE(buffer.overflowed());
    CHECK_FALSE(buffer.push(disc(999, 0, 28'800, 48'000)));
    CHECK(buffer.overflowed());
    CHECK(buffer.hazards().size() == generation::PatternBuffer::kCapacity);
    buffer.clear();
    CHECK_FALSE(buffer.overflowed());
}

TEST_CASE("PlayerProfile_v1 holds the values of the player contract", "[m3_contracts][gameplay]") {
    constexpr auto p = gameplay::kPlayerProfileV1;
    STATIC_CHECK(p.hitRadius == 3.0f);
    STATIC_CHECK(p.grazeRadius == 12.0f);
    STATIC_CHECK(p.maxSpeedPerTick == 2.0f);
    STATIC_CHECK(p.centreLimit == 380.0f);
    STATIC_CHECK(p.dashDistance == 96.0f);
    STATIC_CHECK(p.dashTicks == 6);
    STATIC_CHECK(p.dashCooldownTicks == 60);
    // the Seme touches where the border begins
    STATIC_CHECK(p.centreLimit + p.hitRadius == core::kArenaInnerEdgeU);
    STATIC_CHECK(core::kArenaInnerEdgeU == graphics::kBorderInnerU);
    STATIC_CHECK(core::worldFromNormalized(0.0f) == -400.0f);
    STATIC_CHECK(core::worldFromNormalized(1.0f) == 400.0f);
    const gameplay::PlayerState start;
    CHECK(start.facingY == -1.0f);
    CHECK_FALSE(start.invulnerable());
}

TEST_CASE("A player command keeps its axes in range", "[m3_contracts][gameplay][input]") {
    CHECK(core::isValid({.moveX = -127, .moveY = 127}));
    CHECK_FALSE(core::isValid({.moveX = -128}));
    CHECK_FALSE(core::isValid({.moveY = -128}));
}

TEST_CASE("The new actions leave the tone of M2 alone", "[m3_contracts][gameplay][input]") {
    core::InputDispatcher dispatcher;
    dispatcher.processPhysicalInput(core::InputAction::Dash, true, 5);
    dispatcher.processPhysicalInput(core::InputAction::MoveX, true, 5);
    CHECK_FALSE(dispatcher.isDown(core::InputAction::ToneShift));
    CHECK(core::NormalizedAction{}.value == 0);
    core::NormalizedAction left{.action = core::InputAction::MoveX, .value = -127};
    core::NormalizedAction right = left;
    right.value = 127;
    CHECK_FALSE(left == right);
}

TEST_CASE("The grid of a phrase context knows which entries are filled", "[m3_contracts][music_planner]") {
    core::PhraseMusicContext c;
    c.leadSixteenthCount = 4;
    c.phraseSixteenthCount = 64;
    CHECK_FALSE(c.hasGridIndex(11));
    CHECK(c.hasGridIndex(12));
    CHECK(c.hasGridIndex(16));
    CHECK(c.hasGridIndex(80));
    CHECK_FALSE(c.hasGridIndex(81));
    STATIC_CHECK(core::kGridSixteenthCount == 145);
    c.leadSixteenthCount = 0;
    CHECK_FALSE(c.hasGridIndex(15));
    c.phraseSixteenthCount = 128;
    CHECK(c.hasGridIndex(144));
    CHECK_FALSE(c.hasGridIndex(145));
    c.phraseSixteenthCount = 129; // out of contract: nothing is readable
    CHECK_FALSE(c.hasGridIndex(16));
    CHECK_FALSE(c.hasGridIndex(145));
    c.phraseSixteenthCount = 64;
    c.leadSixteenthCount = 17;
    CHECK_FALSE(c.hasGridIndex(0));
}

TEST_CASE("Pattern parameters step exactly from min to max", "[m3_contracts][patterns]") {
    const generation::ParameterRange r{"speed", 0.1, 0.7, 6};
    CHECK(r.valueAt(0) == 0.1);
    CHECK(r.valueAt(6) == 0.7);
    // 0 + 3 x 0.05 / 3 is one ULP above 0.05
    CHECK(generation::ParameterRange{"ulp", 0.0, 0.05, 3}.valueAt(3) == 0.05);
    CHECK(r.valueAt(7) == 0.7);
    CHECK(generation::ParameterRange{"fixed", 3.0, 9.0, 0}.valueAt(0) == 3.0);
}

TEST_CASE("Nodal figures: 1 <= n < m <= 8", "[m3_contracts][patterns]") {
    CHECK(core::ChladniFigure{1, 2}.valid());
    CHECK(core::ChladniFigure{7, 8}.valid());
    CHECK_FALSE(core::ChladniFigure{}.valid());
    CHECK_FALSE(core::ChladniFigure{3, 3}.valid());
    CHECK_FALSE(core::ChladniFigure{5, 3}.valid());
    CHECK_FALSE(core::ChladniFigure{0, 4}.valid());
    CHECK_FALSE(core::ChladniFigure{4, 9}.valid());
    generation::PatternBuffer buffer;
    buffer.figure = {2, 5};
    buffer.clear();
    CHECK(buffer.figure == core::ChladniFigure{});
}

TEST_CASE("Draws of different slots and candidates use different keys", "[m3_contracts][patterns]") {
    std::vector<std::uint32_t> slots;
    for (std::uint32_t s = 0; s < core::kMaxPhraseSlots; ++s) {
        slots.push_back(generation::tieBreakDecisionSlot(s));
        for (std::uint32_t c = 0; c < generation::kMaxPatternCandidatesPerSlot; ++c) {
            slots.push_back(generation::candidateDecisionSlot(s, c));
        }
    }
    std::sort(slots.begin(), slots.end());
    CHECK(std::adjacent_find(slots.begin(), slots.end()) == slots.end());
}

TEST_CASE("Lightness bands follow each other without overlap", "[m3_contracts][render]") {
    for (std::size_t i = 1; i < graphics::kLightness.size(); ++i) {
        CHECK(graphics::kLightness[i - 1].max < graphics::kLightness[i].min);
    }
    CHECK(graphics::lightnessOf(graphics::Layer::SemeCore).min == 100.0f);
    CHECK(graphics::lightnessOf(graphics::Layer::Telegraph).max == 60.0f);
}

TEST_CASE("RunRecord keeps the gameplay versions, and M2 records do not change", "[m3_contracts][replay]") {
    replay::RunRecord r;
    const std::string before = r.toJson();
    CHECK(before.find("mapping_mode") == std::string::npos);
    CHECK_FALSE(replay::RunRecord::fromJson(before).gameplay);

    r.gameplay = replay::GameplayVersions{.mappingMode = "roles", .catalogFingerprint = 0xfedcba9876543210ULL};
    r.recordIntervention(48'000, replay::kPlannerDeadlineMiss, 120);
    CHECK_FALSE(r.pureSeedEligible);
    const std::string json = r.toJson();
    CHECK(json.find("0xfedcba9876543210") != std::string::npos);
    CHECK(replay::RunRecord::fromJson(json) == r);

    r.gameplay->mappingMode = "colours";
    CHECK_FALSE(r.validate());
    CHECK_THROWS(r.toJson());

    // the three fields travel together
    std::string partial = json;
    const auto at = partial.find("\"mapping_mode\"");
    REQUIRE(at != std::string::npos);
    partial.replace(at, 14, "\"mapping_xxxx\"");
    CHECK_THROWS(replay::RunRecord::fromJson(partial));
    std::string badHex = json;
    badHex.replace(badHex.find("0xfedcba9876543210"), 18, "0xfedcba987654321g");
    CHECK_THROWS(replay::RunRecord::fromJson(badHex));
}

// The signatures the tracks build against.
static_assert(std::same_as<decltype(&gameplay::stepPlayer),
                           gameplay::PlayerStep (*)(const gameplay::PlayerProfile&, gameplay::PlayerState&,
                                                    const core::PlayerCommand&,
                                                    std::span<const gameplay::Wall>) noexcept>);
static_assert(std::same_as<decltype(&audio::buildPhraseMusicContext),
                           std::optional<core::PhraseMusicContext> (*)(const audio::PhraseContextInput&)>);
static_assert(std::same_as<decltype(&gameplay::PlanScheduler::occupancy),
                           std::span<const core::OccupancyInterval> (gameplay::PlanScheduler::*)() const noexcept>);
static_assert(!std::is_copy_constructible_v<gameplay::HazardPool>);
static_assert(!std::is_copy_constructible_v<gameplay::PlanScheduler>);
static_assert(cacp::kVisualProbeMaxTicks == 10 * core::kSimulationHz);
