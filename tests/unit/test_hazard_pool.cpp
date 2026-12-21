#include <catch2/catch_test_macros.hpp>

#include "allocation_tracker.h"
#include "hazard_pool.h"
#include "player.h"

#include <set>
#include <tuple>
#include <vector>

// M3.2b: the pool of live threats (D-M3-06).
using namespace cymatica;
using namespace cymatica::gameplay;
using core::HazardPoolKind;
using core::HazardShape;

namespace {

core::PlannedHazard threat(std::uint64_t id, HazardShape shape = HazardShape::Disc, std::uint64_t activationTick = 100,
                           std::uint64_t endTick = 200, core::HazardMotion motion = {}) {
    const auto timing = core::HazardTiming::create((activationTick - 72) * core::kFramesPerTick,
                                                   activationTick * core::kFramesPerTick, endTick * core::kFramesPerTick);
    REQUIRE(timing);
    core::HazardBody body{.shape = shape, .radius = 10.0f};
    if (shape == HazardShape::Bar) body = {.shape = shape, .halfLength = 40.0f, .halfThickness = 6.0f};
    if (shape == HazardShape::Ring || shape == HazardShape::Arc) {
        body = {.shape = shape, .radius = 60.0f, .halfThickness = 6.0f, .halfSpan = 0.5f};
    }
    return {.eventId = id, .timing = *timing, .body = body, .motion = motion};
}

} // namespace

TEST_CASE("A claimed threat is found by its handle until it is released", "[gameplay]") {
    HazardPool pool;
    const auto disc = pool.claim(threat(7));
    const auto bar = pool.claim(threat(8, HazardShape::Bar));
    REQUIRE(disc);
    REQUIRE(bar);
    CHECK(disc->pool == HazardPoolKind::Disc);
    CHECK(bar->pool == HazardPoolKind::Extended);
    CHECK(disc->generation != 0);
    REQUIRE(pool.find(*disc) != nullptr);
    CHECK(pool.find(*disc)->eventId == 7);
    CHECK(pool.find(*bar)->eventId == 8);
    CHECK(pool.count(HazardPoolKind::Disc) == 1);
    CHECK(pool.count(HazardPoolKind::Extended) == 1);
    CHECK(pool.at(HazardPoolKind::Disc, disc->index) == disc);

    CHECK(pool.release(*disc));
    CHECK(pool.find(*disc) == nullptr);
    CHECK_FALSE(pool.release(*disc)); // twice
    CHECK_FALSE(pool.markHit(*disc));
    CHECK_FALSE(pool.at(HazardPoolKind::Disc, disc->index));
    CHECK(pool.count(HazardPoolKind::Disc) == 0);

    // The slot comes back with another generation: the old handle stays stale.
    const auto again = pool.claim(threat(9));
    REQUIRE(again);
    CHECK(again->index == disc->index);
    CHECK(again->generation != disc->generation);
    CHECK(pool.find(*disc) == nullptr);
    CHECK(pool.find(*again)->eventId == 9);

    // Handles that never were
    CHECK(pool.find({HazardPoolKind::Disc, again->index, 0}) == nullptr);
    CHECK(pool.find({HazardPoolKind::Extended, again->index, again->generation}) == nullptr);
    CHECK(pool.find({HazardPoolKind::Disc, UINT16_MAX, 1}) == nullptr);
    CHECK(pool.find({HazardPoolKind::Extended, static_cast<std::uint16_t>(core::kExtendedPoolCapacity), 1}) == nullptr);
    CHECK_FALSE(pool.at(HazardPoolKind::Disc, core::kDiscPoolCapacity));

    pool.clear();
    CHECK(pool.find(*again) == nullptr);
    CHECK(pool.find(*bar) == nullptr);
    CHECK(pool.count(HazardPoolKind::Disc) + pool.count(HazardPoolKind::Extended) == 0);
}

TEST_CASE("NT-04: with a full pool, the slot freed in a step is there for the telegraph of the same step", "[gameplay]") {
    HazardPool pool;
    for (const auto [kind, shape, capacity] : {std::tuple{HazardPoolKind::Disc, HazardShape::Disc, core::kDiscPoolCapacity},
                                               std::tuple{HazardPoolKind::Extended, HazardShape::Arc, core::kExtendedPoolCapacity}}) {
        CAPTURE(capacity);
        std::vector<HazardHandle> handles;
        std::set<std::uint16_t> indices;
        for (std::size_t i = 0; i < capacity; ++i) {
            const auto h = pool.claim(threat(1'000 + i, shape));
            REQUIRE(h);
            handles.push_back(*h);
            indices.insert(h->index);
        }
        CHECK(indices.size() == capacity); // every slot once
        CHECK(pool.count(kind) == capacity);
        CHECK_FALSE(pool.claim(threat(5'000, shape)));

        // One threat ends and another begins in the same step, at different audio frames: the end goes first (P-10).
        CHECK(pool.release(handles[capacity / 2]));
        const auto next = pool.claim(threat(5'001, shape));
        REQUIRE(next);
        CHECK(next->index == handles[capacity / 2].index);
        CHECK_FALSE(pool.claim(threat(5'002, shape)));
    }
}

TEST_CASE("NT-05: a threat crossing the Seme for several ticks hits once; the mark is cleared when the slot is reused",
          "[gameplay]") {
    HazardPool pool;
    // A disc of 10 u at 1 u per tick, through the player standing at the centre: touching for about 26 ticks.
    const auto disc = threat(1, HazardShape::Disc, 100, 400, {.x = -60.0f, .velocityX = 1.0f});
    const auto handle = pool.claim(disc);
    REQUIRE(handle);
    const PlayerState still{};
    const PlayerStep step{};
    std::size_t touching = 0, hits = 0;
    for (std::uint64_t tick = 100; tick < 200; ++tick) {
        if (!touchesPlayer(kPlayerProfileV1, step, still, *pool.find(*handle), tick)) continue;
        ++touching;
        hits += static_cast<std::size_t>(pool.markHit(*handle));
    }
    CHECK(touching > 10);
    CHECK(hits == 1);

    // Same slot, another threat: its mark starts clear.
    REQUIRE(pool.release(*handle));
    const auto reused = pool.claim(threat(2, HazardShape::Disc, 100, 400, {.x = -60.0f, .velocityX = 1.0f}));
    REQUIRE(reused);
    REQUIRE(reused->index == handle->index);
    CHECK(pool.markHit(*reused));
    CHECK_FALSE(pool.markHit(*reused));
    CHECK_FALSE(pool.markHit(*handle));
}

TEST_CASE("The same calls give the same slots", "[gameplay]") {
    const auto run = [] {
        HazardPool pool;
        std::vector<HazardHandle> live, all;
        for (std::uint64_t i = 0; i < 2'000; ++i) {
            if (i % 3 == 2 && !live.empty()) {
                const std::size_t k = (i * 7) % live.size();
                REQUIRE(pool.release(live[k]));
                live.erase(live.begin() + static_cast<std::ptrdiff_t>(k));
                continue;
            }
            const auto h = pool.claim(threat(i, i % 5 == 0 ? HazardShape::Ring : HazardShape::Disc));
            if (!h) continue;
            live.push_back(*h);
            all.push_back(*h);
        }
        return all;
    };
    CHECK(run() == run());
}

TEST_CASE("The pool takes no memory after construction", "[gameplay]") {
    HazardPool pool;
    const auto disc = threat(1);
    const auto ring = threat(2, HazardShape::Ring);
    test::gAllocationCount.store(0);
    test::gTrackAllocations.store(true);
    for (int round = 0; round < 3; ++round) {
        for (std::size_t i = 0; i < core::kDiscPoolCapacity; ++i) (void)pool.claim(disc);
        for (std::size_t i = 0; i < core::kExtendedPoolCapacity; ++i) (void)pool.claim(ring);
        for (std::size_t i = 0; i < core::kDiscPoolCapacity; ++i) {
            const auto h = pool.at(HazardPoolKind::Disc, i);
            (void)pool.markHit(*h);
            (void)pool.find(*h);
            if (i % 2 == 0) (void)pool.release(*h);
        }
        pool.clear();
    }
    test::gTrackAllocations.store(false);
    CHECK(test::gAllocationCount.load() == 0);
}
