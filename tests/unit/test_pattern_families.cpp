#include <catch2/catch_test_macros.hpp>

#include "allocation_tracker.h"
#include "candidate_generator.h"
#include "chladni.h"
#include "music_clock.h"
#include "pattern_catalog.h"
#include "pattern_emitter.h"
#include "pattern_family.h"
#include "stable_random.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <map>
#include <numbers>
#include <set>
#include <tuple>
#include <vector>

// M3.2c: the five families and the transforms, on the shipped catalog. Seeds from 100 up (ADR-0011 P-04).
using namespace cymatica;
using core::HazardShape;
using generation::AppliedTransform;
using generation::GenerateResult;
using generation::PatternBuffer;
using generation::PatternDefinition;
using generation::PatternFamily;
using generation::TransformKind;

namespace {

const generation::PatternCatalog& catalog() {
    static const auto loaded =
        generation::loadPatternCatalog(std::filesystem::path(CYMATICA_SOURCE_DIR) / "data" / "patterns");
    return loaded.catalog;
}

const PatternDefinition& pattern(std::string_view id) {
    const auto* p = catalog().find(id);
    REQUIRE(p != nullptr);
    return *p;
}

audio::TempoMap tempo(std::uint32_t bpm) {
    audio::TempoMap map;
    map.bpm = {bpm, 1};
    return map;
}

audio::MusicClock constantClock(std::uint32_t bpm) {
    const auto clock = audio::MusicClock::create(48'000, tempo(bpm));
    REQUIRE(clock);
    return *clock;
}

// The level of D-M3-04: 12 bars, 16 bars at another tempo, 12 bars.
audio::MusicClock levelClock(std::uint32_t bpmA, std::uint32_t bpmB) {
    auto clock = constantClock(bpmA);
    REQUIRE(clock.setTempoMap(tempo(bpmB), clock.frameAtBar(12)));
    REQUIRE(clock.setTempoMap(tempo(bpmA), clock.frameAtBar(28)));
    return clock;
}

constexpr std::array<std::pair<std::uint32_t, std::uint32_t>, 4> kLevelTempos{
    {{112, 132}, {120, 140}, {126, 144}, {132, 150}}};
constexpr std::uint32_t kLevelPhrases = 10;

// A phrase of 4/4, four bars, as M3.2e will fill it; the onsets of every role are `mask` on every bar.
core::PhraseMusicContext phraseAt(const audio::MusicClock& clock, std::uint32_t phrase, std::uint32_t mask = 0) {
    core::PhraseMusicContext music;
    music.globalPhraseIndex = phrase;
    music.startBar = phrase * 4;
    music.slotCount = 2;
    music.barsPerSlot = 2;
    music.leadSixteenthCount = phrase == 0 ? 0 : 16;
    music.phraseSixteenthCount = 64;
    music.sixteenthsPerBar.fill(16);
    for (std::size_t i = 16 - music.leadSixteenthCount; i <= 80; ++i) {
        const std::uint64_t sixteenth = phrase * 64ULL + i - 16;
        music.gridSixteenthFrames[i] = clock.frameAtBeatStep(sixteenth / 4, sixteenth % 4, 4);
    }
    music.startFrame = music.gridSixteenthFrames[16];
    music.endFrame = music.gridSixteenthFrames[80];
    for (std::size_t b = 0; b <= 4; ++b) music.barStartFrames[b] = music.gridSixteenthFrames[16 + 16 * b];
    for (auto& role : music.sixteenthOnsetMask) role.fill(mask);
    return music;
}

generation::GenerationContext slotOf(const core::PhraseMusicContext& music, std::uint32_t slot) {
    return {.music = music, .slot = slot, .anchorSixteenth = 32 * slot, .endSixteenth = 32 * (slot + 1),
            .lastEndFrame = UINT64_MAX, .firstEventId = 1'000};
}

struct Draw {
    std::vector<std::uint32_t> steps;
    std::array<AppliedTransform, generation::kMaxTransforms> transforms{};
    std::size_t transformCount{0};

    [[nodiscard]] generation::PatternParameters parameters() const {
        return {.steps = steps, .transforms = transforms, .transformCount = transformCount};
    }
};

Draw baseline(const PatternDefinition& p, std::vector<AppliedTransform> transforms = {}) {
    Draw d{.steps = p.safeBaseline};
    for (const auto& t : transforms) d.transforms[d.transformCount++] = t;
    return d;
}

// A candidate drawn as M3.3 will: the keys of the Pattern stream.
Draw drawn(const PatternDefinition& p, std::uint64_t seed, std::uint32_t phrase, std::uint32_t slot, std::uint32_t candidate) {
    const auto policy = core::GAMEPLAY_POLICY_VERSION_ID.toU32();
    core::RandomKey key{.runSeed = seed, .streamId = static_cast<std::uint32_t>(core::StreamId::Pattern),
                        .decisionId = core::deriveDecisionId(0, phrase, phrase * 4,
                                                             generation::candidateDecisionSlot(slot, candidate), policy)};
    const auto next = [&](std::size_t count) {
        const auto k = core::randomRangeI32(key, 0, static_cast<std::int32_t>(count), policy);
        ++key.sampleIndex;
        return static_cast<std::uint32_t>(k);
    };
    Draw d;
    for (const auto& r : p.parameters) d.steps.push_back(next(r.steps + 1));
    for (const auto& rule : p.transforms) {
        if (d.transformCount == generation::kMaxTransforms) break;
        const auto amounts = generation::drawableAmounts(rule.kind);
        const auto k = next(amounts.size() + 1);
        if (k > 0) d.transforms[d.transformCount++] = {rule.kind, amounts[k - 1]};
    }
    return d;
}

GenerateResult generate(const PatternDefinition& p, const Draw& d, const generation::GenerationContext& c, PatternBuffer& out) {
    return generation::familySpec(p.family).generate(p, d.parameters(), c, out);
}

std::vector<core::PlannedHazard> threats(const PatternDefinition& p, const Draw& d, const generation::GenerationContext& c) {
    PatternBuffer out;
    REQUIRE(generate(p, d, c, out) == GenerateResult::Ok);
    return {out.hazards().begin(), out.hazards().end()};
}

bool sameThreats(const PatternBuffer& a, const PatternBuffer& b) {
    return a.figure == b.figure && std::equal(a.hazards().begin(), a.hazards().end(), b.hazards().begin(), b.hazards().end());
}

// Independent of the check in the generator, and stricter: but for the rings, whose waves may start on the border, the
// whole threat is inside.
bool whollyInside(const core::PlannedHazard& h) {
    constexpr double kEdge = 383.0 + 1e-3;
    const auto inside = [](double x, double y) { return std::abs(x) <= kEdge && std::abs(y) <= kEdge; };
    const double x = h.motion.x, y = h.motion.y;
    switch (h.body.shape) {
    case HazardShape::Disc: {
        const double r = h.body.radius;
        return r >= 6.0 && std::abs(h.motion.x) + h.body.radius <= 383.0f && std::abs(h.motion.y) + h.body.radius <= 383.0f;
    }
    case HazardShape::Bar: {
        const double ux = std::cos(h.motion.angle), uy = std::sin(h.motion.angle);
        const double l = h.body.halfLength, t = h.body.halfThickness;
        bool ok = t >= 6.0;
        for (const double a : {-l, l}) {
            for (const double b : {-t, t}) ok = ok && inside(x + ux * a - uy * b, y + uy * a + ux * b);
        }
        return ok;
    }
    case HazardShape::Ring: return h.body.halfThickness >= 6.0f && h.body.radius >= 6.0f && inside(x, y);
    case HazardShape::Arc: {
        const double reach = static_cast<double>(h.body.radius) + h.body.halfThickness;
        return h.body.halfThickness >= 6.0f && h.body.radius >= 6.0f && inside(x + reach, y + reach) && inside(x - reach, y - reach);
    }
    }
    return false;
}

// Every chain of at most three accepted transforms; of the shifts only the first and the last, which move no geometry.
std::vector<Draw> everyChain(const PatternDefinition& p) {
    std::vector<Draw> chains{Draw{}};
    for (const auto& rule : p.transforms) {
        const std::size_t before = chains.size();
        for (std::size_t i = 0; i < before; ++i) {
            if (chains[i].transformCount == generation::kMaxTransforms) continue;
            const auto amounts = generation::drawableAmounts(rule.kind);
            for (const auto amount : amounts) {
                if (rule.kind == TransformKind::ShiftSixteenths && amount != amounts.front() && amount != amounts.back()) continue;
                Draw next = chains[i];
                next.transforms[next.transformCount++] = {rule.kind, amount};
                chains.push_back(next);
            }
        }
    }
    return chains;
}

// The chains that change when a threat starts or ends: no shift or the longest one, and every scale.
std::vector<Draw> timingChains(const PatternDefinition& p) {
    std::vector<Draw> chains{Draw{}};
    for (const auto& rule : p.transforms) {
        if (rule.kind == TransformKind::Rotate90 || rule.kind == TransformKind::Mirror) continue;
        auto amounts = generation::drawableAmounts(rule.kind);
        if (rule.kind == TransformKind::ShiftSixteenths) amounts = amounts.last(1);
        const std::size_t before = chains.size();
        for (std::size_t i = 0; i < before; ++i) {
            for (const auto amount : amounts) {
                Draw next = chains[i];
                next.transforms[next.transformCount++] = {rule.kind, amount};
                chains.push_back(next);
            }
        }
    }
    return chains;
}

// Calls `visit` with every combination of parameter steps.
template <class Visit>
void everyStep(const PatternDefinition& p, Visit visit) {
    std::vector<std::uint32_t> steps(p.parameters.size(), 0);
    for (;;) {
        visit(steps);
        std::size_t i = 0;
        while (i < steps.size() && steps[i] == p.parameters[i].steps) steps[i++] = 0;
        if (i == steps.size()) return;
        ++steps[i];
    }
}

// Share of the slot's ticks in which some threat is announced or active.
double coverage(const PatternBuffer& out, const core::PhraseMusicContext& music, std::uint32_t slot) {
    const std::uint64_t first = core::frameToTick(music.gridSixteenthFrames[16 + 32 * slot]);
    const std::uint64_t last = core::frameToTick(music.gridSixteenthFrames[48 + 32 * slot]);
    std::vector<char> busy(static_cast<std::size_t>(last - first), 0);
    for (const auto& h : out.hazards()) {
        for (auto t = std::max(first, h.timing.telegraphTick()); t < std::min(last, h.timing.endTick()); ++t) {
            busy[static_cast<std::size_t>(t - first)] = 1;
        }
    }
    return static_cast<double>(std::count(busy.begin(), busy.end(), 1)) / static_cast<double>(busy.size());
}

} // namespace

TEST_CASE("1000 seeds per family: same seed, same threats, all announced on the grid", "[patterns]") {
    REQUIRE(catalog().patterns.size() == 10);
    const auto clock = levelClock(120, 140);
    std::vector<core::PhraseMusicContext> phrases;
    for (std::uint32_t i = 0; i < kLevelPhrases; ++i) phrases.push_back(phraseAt(clock, i));

    std::array<int, generation::kPatternFamilyCount> seedsPerFamily{};
    PatternBuffer out, again;
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        for (std::uint64_t seed = 100; seed < 1'100; ++seed) {
            CAPTURE(seed);
            const auto slot = static_cast<std::uint32_t>(seed % 2);
            core::PhraseMusicContext music = phrases[1 + seed % (kLevelPhrases - 1)]; // the first phrase has its own test
            for (std::size_t role = 0; role < 4; ++role) {
                for (std::size_t bar = 0; bar < 4; ++bar) {
                    music.sixteenthOnsetMask[role][bar] =
                        static_cast<std::uint32_t>(core::randomU64({seed, 99, role, static_cast<std::uint32_t>(bar)}) & 0xFFFF);
                }
            }
            const auto context = slotOf(music, slot);
            const Draw d = drawn(p, seed, music.globalPhraseIndex, slot, static_cast<std::uint32_t>(seed % 16));
            REQUIRE(generate(p, d, context, out) == GenerateResult::Ok);
            REQUIRE(generate(p, d, context, again) == GenerateResult::Ok);
            REQUIRE(sameThreats(out, again));

            const auto gridBegin = music.gridSixteenthFrames.begin();
            std::uint32_t discs = 0, extended = 0;
            std::uint64_t id = 1'000;
            bool good = true;
            for (const auto& h : out.hazards()) {
                const auto& t = h.timing;
                good = good && h.eventId == id++;
                good = good && t.activationFrame() - t.telegraphFrame() >= core::kMinTelegraphFrames;
                good = good && t.telegraphTick() < t.activationTick() && t.activationTick() < t.endTick();
                good = good && std::binary_search(gridBegin + 16 + 32 * slot, gridBegin + 48 + 32 * slot, t.activationFrame());
                good = good && std::binary_search(gridBegin, gridBegin + 80, t.telegraphFrame());
                (h.body.shape == HazardShape::Disc ? discs : extended) += 1;
            }
            REQUIRE(good);
            REQUIRE(discs <= p.cost.discs);
            REQUIRE(extended <= p.cost.extended);
            ++seedsPerFamily[static_cast<std::size_t>(p.family)];
        }
    }
    for (const int n : seedsPerFamily) CHECK(n >= 1'000);
}

TEST_CASE("Different seeds, different threats", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 2);
    const auto context = slotOf(music, 0);
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        std::set<std::vector<float>> shapes;
        PatternBuffer out;
        for (std::uint64_t seed = 100; seed < 300; ++seed) {
            REQUIRE(generate(p, drawn(p, seed, 2, 0, 0), context, out) == GenerateResult::Ok);
            std::vector<float> key;
            for (const auto& h : out.hazards()) {
                key.insert(key.end(), {static_cast<float>(h.timing.activationFrame()), static_cast<float>(h.timing.endFrame()),
                                       h.motion.x, h.motion.y, h.motion.angle, h.motion.velocityX, h.motion.velocityY,
                                       h.motion.angularVelocity, h.motion.radialVelocity, h.body.radius,
                                       h.body.halfLength, h.body.halfThickness, h.body.halfSpan});
            }
            shapes.insert(std::move(key));
        }
        CHECK(shapes.size() >= 100); // of 200
    }
}

TEST_CASE("NT-06: no threat is born under the border, in any pattern, with any parameters and transforms", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 1);
    const auto context = slotOf(music, 0);
    std::set<HazardShape> shapes;
    PatternBuffer out;
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        const auto chains = everyChain(p);
        std::size_t built = 0, refused = 0, outside = 0;
        everyStep(p, [&](const std::vector<std::uint32_t>& steps) {
            for (Draw d : chains) {
                d.steps = steps;
                if (generate(p, d, context, out) != GenerateResult::Ok) {
                    ++refused;
                    continue;
                }
                ++built;
                for (const auto& h : out.hazards()) {
                    if (!whollyInside(h)) ++outside;
                }
            }
        });
        for (const auto& h : out.hazards()) shapes.insert(h.body.shape);
        CHECK(outside == 0);
        CHECK(refused == 0); // the shipped files never ask for a place that does not exist
        CHECK(built >= 100);
    }
    CHECK(shapes.size() == 4); // all the shapes of D-M3-03
}

TEST_CASE("NT-06: the limit itself", "[patterns]") {
    core::HazardBody disc{.shape = HazardShape::Disc, .radius = 6.0f};
    CHECK(generation::bornInsideArena(disc, {.x = 377.0f, .y = -377.0f}));
    CHECK_FALSE(generation::bornInsideArena(disc, {.x = 377.1f}));
    CHECK_FALSE(generation::bornInsideArena(disc, {.y = -377.1f}));
    CHECK_FALSE(generation::bornInsideArena(disc, {.x = std::nanf("")}));
    disc.radius = 5.9f;
    CHECK_FALSE(generation::bornInsideArena(disc, {}));

    core::HazardBody ring{.shape = HazardShape::Ring, .radius = 48.0f, .halfThickness = 6.0f};
    CHECK(generation::bornInsideArena(ring, {.x = 383.0f, .y = 383.0f})); // a wave may start on the border
    CHECK_FALSE(generation::bornInsideArena(ring, {.x = 383.1f}));
    ring.halfThickness = 5.9f;
    CHECK_FALSE(generation::bornInsideArena(ring, {}));
    CHECK_FALSE(generation::bornInsideArena({.shape = HazardShape::Bar, .radius = 6.0f, .halfLength = 5.0f, .halfThickness = 6.0f}, {}));
}

TEST_CASE("NT-06: a pattern pushed out by a transform is refused whole", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 1);
    const auto context = slotOf(music, 0);
    PatternBuffer out;
    auto p = pattern("radial.spiral");
    p.parameters[1] = {"cx", 0.85, 0.85, 0}; // 280 u: the first disc at 328, 338 with its radius
    CHECK(generate(p, baseline(p), context, out) == GenerateResult::Ok);
    CHECK(generate(p, baseline(p, {{TransformKind::Scale, 1}}), context, out) == GenerateResult::Ok);
    CHECK(generate(p, baseline(p, {{TransformKind::Scale, 2}}), context, out) == GenerateResult::OutsideArena);

    p = pattern("radial.spiral");
    p.parameters[3] = {"radius", 0.0075, 0.0075, 0}; // 6 u, the minimum
    CHECK(generate(p, baseline(p), context, out) == GenerateResult::Ok);
    CHECK(generate(p, baseline(p, {{TransformKind::Scale, -1}}), context, out) == GenerateResult::OutsideArena);
}

TEST_CASE("Rotation, mirror and scale move the threats as they say", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 1);
    const auto context = slotOf(music, 0);
    const auto close = [](float a, double b) { return std::abs(static_cast<double>(a) - b) < 1e-3; };
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        const auto base = threats(p, baseline(p), context);
        const auto with = [&](std::vector<AppliedTransform> t) { return threats(p, baseline(p, std::move(t)), context); };
        const auto quarter = with({{TransformKind::Rotate90, 1}});
        const auto three = with({{TransformKind::Rotate90, 3}});
        const auto leftRight = with({{TransformKind::Mirror, 0}});
        const auto upDown = with({{TransformKind::Mirror, 1}});
        const auto both = with({{TransformKind::Rotate90, 1}, {TransformKind::Mirror, 0}});
        for (const auto* v : {&quarter, &three, &leftRight, &upDown, &both}) REQUIRE(v->size() == base.size());
        for (std::size_t i = 0; i < base.size(); ++i) {
            const auto& m = base[i].motion;
            CHECK((close(quarter[i].motion.x, -m.y) && close(quarter[i].motion.y, m.x)));
            CHECK((close(quarter[i].motion.velocityX, -m.velocityY) && close(quarter[i].motion.velocityY, m.velocityX)));
            CHECK(close(quarter[i].motion.angle, m.angle + std::numbers::pi / 2));
            CHECK(quarter[i].motion.angularVelocity == m.angularVelocity);
            CHECK((close(three[i].motion.x, m.y) && close(three[i].motion.y, -m.x)));
            CHECK((close(leftRight[i].motion.x, -m.x) && close(leftRight[i].motion.y, m.y)));
            CHECK((close(leftRight[i].motion.velocityX, -m.velocityX) && close(leftRight[i].motion.velocityY, m.velocityY)));
            CHECK(close(std::cos(leftRight[i].motion.angle), -std::cos(m.angle)));
            CHECK(close(std::sin(leftRight[i].motion.angle), std::sin(m.angle)));
            CHECK(leftRight[i].motion.angularVelocity == -m.angularVelocity);
            CHECK((close(upDown[i].motion.x, m.x) && close(upDown[i].motion.y, -m.y)));
            CHECK((close(upDown[i].motion.velocityX, m.velocityX) && close(upDown[i].motion.velocityY, -m.velocityY)));
            CHECK(close(std::cos(upDown[i].motion.angle), std::cos(m.angle)));
            CHECK(close(std::sin(upDown[i].motion.angle), -std::sin(m.angle)));
            CHECK(upDown[i].motion.angularVelocity == -m.angularVelocity);
            CHECK((close(both[i].motion.x, m.y) && close(both[i].motion.y, m.x))); // first the rotation
            CHECK(quarter[i].timing.activationFrame() == base[i].timing.activationFrame());
            CHECK(quarter[i].body == base[i].body);
        }
        if (!generation::familySpec(p.family).accepts(TransformKind::Scale) ||
            std::none_of(p.transforms.begin(), p.transforms.end(), [](const auto& r) { return r.kind == TransformKind::Scale; })) {
            continue;
        }
        const auto larger = with({{TransformKind::Scale, 2}});
        REQUIRE(larger.size() == base.size());
        for (std::size_t i = 0; i < base.size(); ++i) {
            const auto& m = base[i].motion;
            CHECK((close(larger[i].motion.x, 1.25 * m.x) && close(larger[i].motion.y, 1.25 * m.y)));
            CHECK((close(larger[i].motion.velocityX, 1.25 * m.velocityX) && close(larger[i].motion.radialVelocity, 1.25 * m.radialVelocity)));
            CHECK((close(larger[i].body.radius, 1.25 * base[i].body.radius) && close(larger[i].body.halfThickness, 1.25 * base[i].body.halfThickness)));
            CHECK(larger[i].motion.angularVelocity == m.angularVelocity);
            CHECK(larger[i].body.halfSpan == base[i].body.halfSpan);
        }
    }
}

TEST_CASE("The shift moves every activation by whole sixteenths and stays in the slot", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 1);
    const auto context = slotOf(music, 0);
    PatternBuffer out;
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        const auto base = threats(p, baseline(p), context);
        const auto moved = threats(p, baseline(p, {{TransformKind::ShiftSixteenths, 3}}), context);
        REQUIRE(moved.size() == base.size());
        for (std::size_t i = 0; i < base.size(); ++i) {
            CHECK(moved[i].timing.activationFrame() == base[i].timing.activationFrame() + 3 * 6'000);
            CHECK(moved[i].motion == base[i].motion);
        }
        CHECK(generate(p, baseline(p, {{TransformKind::ShiftSixteenths, -1}}), context, out) == GenerateResult::OutsideSlot);
        CHECK(generate(p, baseline(p, {{TransformKind::ShiftSixteenths, 16}}), slotOf(music, 1), out) ==
              (p.durationSixteenths > 16 ? GenerateResult::OutsideSlot : GenerateResult::Ok));
    }
}

TEST_CASE("Wrong parameters and wrong chains are refused", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 1);
    const auto context = slotOf(music, 0);
    PatternBuffer out;
    const auto& p = pattern("ring.pulse"); // accepts all four
    const auto refused = [&](const Draw& d) { return generate(p, d, context, out) == GenerateResult::InvalidParameters; };
    using enum TransformKind;

    Draw d = baseline(p);
    d.steps.pop_back();
    CHECK(refused(d));
    d = baseline(p);
    d.steps[0] = p.parameters[0].steps + 1;
    CHECK(refused(d));
    CHECK(refused(baseline(p, {{Mirror, 0}, {Rotate90, 1}})));         // out of order
    CHECK(refused(baseline(p, {{Rotate90, 1}, {Rotate90, 1}})));       // repeated
    const std::vector<AppliedTransform> wrong{{Rotate90, 0}, {Rotate90, 4}, {Rotate90, -1}, {Mirror, 2}, {ShiftSixteenths, 0},
                                              {ShiftSixteenths, 17}, {Scale, 0}, {Scale, 3}, {Scale, -3}, {Scale, INT32_MIN}};
    for (const auto& t : wrong) {
        CAPTURE(static_cast<int>(t.kind), t.amount);
        CHECK(refused(baseline(p, {t})));
    }
    auto params = baseline(p, {{Rotate90, 1}, {Mirror, 0}, {ShiftSixteenths, 1}}).parameters();
    params.transformCount = 4;
    const auto steps = p.safeBaseline;
    params.steps = steps;
    CHECK(generation::familySpec(p.family).generate(p, params, context, out) == GenerateResult::InvalidParameters);

    const auto& q = pattern("nodal.breath"); // does not declare the scale
    CHECK(generate(q, baseline(q, {{Scale, 1}}), context, out) == GenerateResult::InvalidParameters);

    // the generator of one family with the definition of another
    const auto ring = generation::findGenerator("expanding_ring");
    auto mixed = q;
    mixed.family = PatternFamily::ExpandingRing;
    CHECK(ring(mixed, baseline(q).parameters(), context, out) == GenerateResult::InvalidParameters);

    // past the end of the phrase
    auto beyond = slotOf(music, 1);
    beyond.endSixteenth = 65;
    CHECK(generate(p, baseline(p), beyond, out) == GenerateResult::InvalidParameters);
}

TEST_CASE("The telegraph grows backwards until it lasts 0.6 s, to sixteen sixteenths at most", "[patterns]") {
    PatternBuffer out;
    auto p = pattern("ring.echo");
    p.telegraphSixteenths = 6;
    const auto lead = [&](std::uint32_t bpm) {
        const auto music = phraseAt(constantClock(bpm), 1);
        REQUIRE(generate(p, baseline(p), slotOf(music, 0), out) == GenerateResult::Ok);
        const auto& t = out.hazards()[0].timing;
        const auto& g = music.gridSixteenthFrames;
        return std::find(g.begin(), g.end(), t.activationFrame()) - std::find(g.begin(), g.end(), t.telegraphFrame());
    };
    CHECK(lead(120) == 6);  // 0.75 s
    CHECK(lead(150) == 6);  // 0.6 s exactly
    CHECK(lead(151) == 7);
    CHECK(lead(300) == 12); // 0.6 s exactly
    CHECK(lead(400) == 16); // the last tempo that fits
    const auto fast = phraseAt(constantClock(401), 1);
    CHECK(generate(p, baseline(p), slotOf(fast, 0), out) == GenerateResult::TelegraphTooShort);

    // Before the first frame of the piece there is no telegraph
    const auto first = phraseAt(constantClock(120), 0);
    CHECK(generate(p, baseline(p), slotOf(first, 0), out) == GenerateResult::TelegraphTooShort);
    auto later = slotOf(first, 0);
    later.anchorSixteenth = 5;
    CHECK(generate(p, baseline(p), later, out) == GenerateResult::TelegraphTooShort);
    later.anchorSixteenth = 6;
    CHECK(generate(p, baseline(p), later, out) == GenerateResult::Ok);
    CHECK(out.hazards()[0].timing.telegraphFrame() == 0);

    // Across a tempo change the sixteenths of the telegraph are the ones that sound: from 60 to 150 BPM
    auto clock = constantClock(60);
    REQUIRE(clock.setTempoMap(tempo(150), clock.frameAtBar(4)));
    const auto music = phraseAt(clock, 1);
    auto one = p;
    one.telegraphSixteenths = 1;
    REQUIRE(generate(one, baseline(one), slotOf(music, 0), out) == GenerateResult::Ok);
    CHECK(out.hazards()[0].timing.activationFrame() == music.startFrame);
    CHECK(out.hazards()[0].timing.telegraphFrame() == music.startFrame - 3 * 12'000); // three slow sixteenths
    auto inside = slotOf(music, 0);
    inside.anchorSixteenth = 2; // two fast sixteenths, then two slow ones
    REQUIRE(generate(one, baseline(one), inside, out) == GenerateResult::Ok);
    CHECK(out.hazards()[0].timing.activationFrame() == music.startFrame + 2 * 4'800);
    CHECK(out.hazards()[0].timing.telegraphFrame() == music.startFrame - 2 * 12'000);
}

TEST_CASE("Waves fall on the onsets of the lead role, or on the grid when it is silent", "[patterns]") {
    PatternBuffer out;
    const auto activations = [&](const PatternDefinition& p, const core::PhraseMusicContext& music, std::uint32_t slot) {
        std::vector<std::ptrdiff_t> sixteenths;
        REQUIRE(generate(p, baseline(p), slotOf(music, slot), out) == GenerateResult::Ok);
        for (const auto& h : out.hazards()) {
            const auto& g = music.gridSixteenthFrames;
            const auto s = std::find(g.begin(), g.end(), h.timing.activationFrame()) - g.begin() - 16;
            if (sixteenths.empty() || sixteenths.back() != s) sixteenths.push_back(s);
        }
        return sixteenths;
    };
    using Sixteenths = std::vector<std::ptrdiff_t>;
    const auto& p = pattern("ring.pulse"); // three windows of 9, 9 and 10 sixteenths; leads Pulso
    auto music = phraseAt(constantClock(120), 1);
    CHECK(activations(p, music, 0) == Sixteenths{0, 9, 18});
    CHECK(activations(p, music, 1) == Sixteenths{32, 41, 50});

    // Bit k of a bar is its sixteenth k. Kicks on 2 and 4 of bar 0, 11 of bar 0, 8 of bar 1 (24, past half the window).
    music.sixteenthOnsetMask[0][0] = 1u << 2 | 1u << 4 | 1u << 11;
    music.sixteenthOnsetMask[0][1] = 1u << 8;
    CHECK(activations(p, music, 0) == Sixteenths{2, 11, 18});
    CHECK(activations(p, music, 1) == Sixteenths{32, 41, 50});
    music.sixteenthOnsetMask[0][2] = 1u << 1; // 33
    CHECK(activations(p, music, 1) == Sixteenths{33, 41, 50});
    // The other roles do not lead this family
    for (const std::size_t role : {1, 2, 3}) music.sixteenthOnsetMask[role].fill(0xFFFF);
    CHECK(activations(p, music, 0) == Sixteenths{2, 11, 18});
    // ...but Vettore leads the arcs
    music = phraseAt(constantClock(120), 1);
    music.sixteenthOnsetMask[3][0] = 1u << 3;
    CHECK(activations(pattern("arc.orbit"), music, 0) == Sixteenths{3, 9, 18});
    CHECK(activations(p, music, 0) == Sixteenths{0, 9, 18});
}

TEST_CASE("Each pattern fills at least 75 % of its slot, and 50 % of the first", "[patterns]") {
    PatternBuffer out;
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        const auto chains = timingChains(p);
        double worst = 1.0, worstIntro = 1.0;
        bool intro = true;
        for (const auto& [bpmA, bpmB] : kLevelTempos) {
            const auto clock = levelClock(bpmA, bpmB);
            for (std::uint32_t phrase = 0; phrase < kLevelPhrases; ++phrase) {
                for (const std::uint32_t mask : {0x0000u, 0xFFFFu, 0x1111u, 0x4444u, 0x8888u, 0x0440u}) {
                    const auto music = phraseAt(clock, phrase, mask);
                    for (std::uint32_t slot = 0; slot < 2; ++slot) {
                        for (std::size_t n = 0; n < chains.size(); ++n) {
                            Draw d = drawn(p, 100 + n, phrase, slot, 0);
                            d.transforms = chains[n].transforms;
                            d.transformCount = chains[n].transformCount;
                            if (phrase == 0 && slot == 0) {
                                auto context = slotOf(music, 0);
                                context.anchorSixteenth = 16; // the first activation of the level is on bar 1
                                const auto result = generate(p, d, context, out);
                                if (result != GenerateResult::Ok) {
                                    REQUIRE(result == GenerateResult::OutsideSlot);
                                    intro = false;
                                    continue;
                                }
                                worstIntro = std::min(worstIntro, coverage(out, music, 0));
                            } else {
                                REQUIRE(generate(p, d, slotOf(music, slot), out) == GenerateResult::Ok);
                                worst = std::min(worst, coverage(out, music, slot));
                            }
                        }
                    }
                }
            }
        }
        CAPTURE(worst, worstIntro);
        CHECK(worst >= 0.75);
        CHECK(intro == (p.durationSixteenths <= 12)); // the short one of each family
        if (intro) CHECK(worstIntro >= 0.50);
    }
}

// The share left empty grows with the distance between one wave and the next, so the worst case has each wave on the
// first or on the last sixteenth it may take, and the shift at one of its ends: all of them are tried.
TEST_CASE("The coverage holds with any parameters, transforms and onsets", "[patterns]") {
    PatternBuffer out;
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        const auto chains = timingChains(p);
        const auto waveRange = std::find_if(p.parameters.begin(), p.parameters.end(), [](const auto& r) { return r.name == "waves"; });
        REQUIRE(waveRange != p.parameters.end());
        const auto waveIndex = static_cast<std::size_t>(waveRange - p.parameters.begin());

        const auto worstOf = [&](core::PhraseMusicContext music, std::uint32_t slot, std::uint32_t anchor) {
            double worst = 1.0;
            std::size_t refused = 0;
            everyStep(p, [&](const std::vector<std::uint32_t>& steps) {
                const auto waves = static_cast<std::uint32_t>(std::lround(waveRange->valueAt(steps[waveIndex])));
                for (std::uint32_t late = 0; late < (1u << waves); ++late) { // bit w: the last sixteenth for wave w
                    std::array<std::uint32_t, 4> bars{};
                    for (std::uint32_t w = 0; w < waves; ++w) {
                        const std::uint32_t first = anchor + p.durationSixteenths * w / waves;
                        const std::uint32_t next = anchor + p.durationSixteenths * (w + 1) / waves;
                        const std::uint32_t at = (late >> w & 1u) != 0 ? first + (next - first + 1) / 2 - 1 : first;
                        bars[at / 16] |= 1u << at % 16;
                    }
                    music.sixteenthOnsetMask.fill(bars);
                    for (Draw d : chains) {
                        d.steps = steps;
                        auto context = slotOf(music, slot);
                        context.anchorSixteenth = anchor;
                        if (generate(p, d, context, out) != GenerateResult::Ok) ++refused;
                        else worst = std::min(worst, coverage(out, music, slot));
                    }
                }
            });
            CHECK(refused == 0);
            return worst;
        };
        for (const std::uint32_t bpm : {112u, 150u}) { // the slowest and the fastest of the level
            CAPTURE(bpm);
            CHECK(worstOf(phraseAt(constantClock(bpm), 1), 1, 32) >= 0.75);
        }
        if (p.durationSixteenths > 12) continue;
        for (const auto& tempos : kLevelTempos) {
            CAPTURE(tempos.first);
            CHECK(worstOf(phraseAt(constantClock(tempos.first), 0), 0, 16) >= 0.50);
        }
    }
}

TEST_CASE("A broken musical context is refused", "[patterns]") {
    PatternBuffer out;
    const auto good = phraseAt(constantClock(120), 1, 0xFFFF);
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        const auto with = [&](auto change) {
            auto music = good;
            change(music);
            return generate(p, baseline(p), slotOf(music, 1), out);
        };
        CHECK(with([](auto&) {}) == GenerateResult::Ok);
        CHECK(with([](auto& m) { m.leadSixteenthCount = 17; }) == GenerateResult::InvalidParameters);
        CHECK(with([](auto& m) { m.phraseSixteenthCount = 129; }) == GenerateResult::InvalidParameters);
        CHECK(with([](auto& m) { m.phraseSixteenthCount = 63; }) == GenerateResult::InvalidParameters);
        // the grid must grow, wherever the pattern reads it
        for (const std::size_t i : {0, 40, 49, 60, 80}) {
            CAPTURE(i);
            CHECK(with([i](auto& m) { m.gridSixteenthFrames[i] = i == 0 ? m.startFrame : 0; }) == GenerateResult::InvalidParameters);
        }
        CHECK(with([](auto& m) { m.gridSixteenthFrames[50] = m.gridSixteenthFrames[49]; }) == GenerateResult::InvalidParameters);
        CHECK(with([](auto& m) { m.gridSixteenthFrames[80] = UINT64_MAX; }) == GenerateResult::InvalidParameters);
        // bars longer than a mask, or as long as a number can be
        for (const std::uint32_t length : {33u, 64u, UINT32_MAX}) {
            CHECK(with([length](auto& m) { m.sixteenthsPerBar.fill(length); }) == GenerateResult::Ok);
        }
        for (const std::uint32_t anchor : {65u, UINT32_MAX - 8, UINT32_MAX}) {
            auto context = slotOf(good, 1);
            context.anchorSixteenth = anchor;
            CHECK(generate(p, baseline(p), context, out) == GenerateResult::InvalidParameters);
        }
    }
}

TEST_CASE("Building a pattern takes no memory", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 1);
    PatternBuffer out;
    for (const auto& p : catalog().patterns) {
        const Draw d = baseline(p);
        const auto context = slotOf(music, 0);
        test::gAllocationCount.store(0);
        test::gTrackAllocations.store(true);
        const auto result = generate(p, d, context, out);
        test::gTrackAllocations.store(false);
        CAPTURE(p.id);
        CHECK(result == GenerateResult::Ok);
        CHECK(test::gAllocationCount.load() == 0);
    }
}

TEST_CASE("The thickest bar of every figure stays on its antinode", "[patterns]") {
    std::size_t bars = 0, wrong = 0;
    for (std::uint8_t m = 2; m <= 8; ++m) {
        for (std::uint8_t n = 1; n < m; ++n) {
            for (const bool positive : {true, false}) {
                for (const double halfThickness : {6.0, 12.0, 25.0, 40.0}) { // 40 u, the most the family allows
                    const auto found = generation::antinodeBars({n, m}, positive, halfThickness);
                    for (std::size_t k = 0; k < found.count; ++k) {
                        ++bars;
                        const auto& bar = found.bars[k];
                        const double ux = std::cos(bar.angle), uy = std::sin(bar.angle);
                        for (int i = -40; i <= 40; ++i) {
                            for (int j = -40; j <= 40; ++j) {
                                const double a = bar.halfLength * i / 40, b = halfThickness * j / 40;
                                const double f = generation::chladniField({n, m}, bar.x + ux * a - uy * b, bar.y + uy * a + ux * b);
                                if ((positive ? f : -f) <= 0.25) ++wrong;
                            }
                        }
                    }
                }
            }
        }
    }
    CHECK(bars >= 100);
    CHECK(wrong == 0);
}

TEST_CASE("A disc ends when all of it has left", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 1);
    for (const auto* id : {"radial.bloom", "radial.spiral", "crossfire.weave", "crossfire.grid"}) {
        const auto& p = pattern(id);
        for (const auto& h : threats(p, baseline(p), slotOf(music, 0))) {
            const auto outside = [&](std::uint64_t tick) {
                const auto pose = h.poseAt(tick);
                return std::max(std::abs(pose.x), std::abs(pose.y)) - h.body.radius;
            };
            CHECK(outside(h.timing.endTick()) >= 383.0f);
            CHECK(outside(h.timing.endTick() - 2) < 383.0f);
        }
    }
}

TEST_CASE("No threat outlives the level", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 1);
    PatternBuffer out;
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        auto context = slotOf(music, 1);
        context.lastEndFrame = music.endFrame;
        REQUIRE(generate(p, baseline(p), context, out) == GenerateResult::Ok);
        for (const auto& h : out.hazards()) CHECK(h.timing.endFrame() <= music.endFrame);
        context.lastEndFrame = music.gridSixteenthFrames[16 + 32];
        CHECK(generate(p, baseline(p), context, out) == GenerateResult::InvalidTiming);
    }
}

TEST_CASE("A pattern alone respects the budgets of D-M3-06 in every tick", "[patterns]") {
    const auto music = phraseAt(levelClock(132, 150), 3); // the telegraphs cross the tempo change
    PatternBuffer out;
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        std::size_t discs = 0, extended = 0, spawns = 0;
        for (std::uint64_t seed = 100; seed < 300; ++seed) {
            REQUIRE(generate(p, drawn(p, seed, 3, 0, 1), slotOf(music, 0), out) == GenerateResult::Ok);
            std::map<std::uint64_t, std::size_t> born;
            for (const auto& h : out.hazards()) spawns = std::max(spawns, ++born[h.timing.telegraphTick()]);
            for (const auto& [tick, count] : born) {
                std::size_t nowDiscs = 0, nowExtended = 0;
                for (const auto& h : out.hazards()) {
                    if (h.timing.occupiesAt(tick)) ++(h.body.shape == HazardShape::Disc ? nowDiscs : nowExtended);
                }
                discs = std::max(discs, nowDiscs);
                extended = std::max(extended, nowExtended);
            }
        }
        CHECK(discs <= core::kMaxPlannedDiscs);
        CHECK(extended <= core::kMaxPlannedExtended);
        CHECK(spawns <= core::kMaxSpawnsPerTick);
    }
}

TEST_CASE("NodalCorridor leaves the nodal lines free, also turned and mirrored", "[patterns]") {
    const auto music = phraseAt(constantClock(120), 1);
    const auto context = slotOf(music, 0);
    PatternBuffer out;
    std::set<std::pair<int, int>> figures;
    for (const auto& p : catalog().patterns) {
        CAPTURE(p.id);
        if (p.family != PatternFamily::NodalCorridor) {
            REQUIRE(generate(p, baseline(p), context, out) == GenerateResult::Ok);
            CHECK(out.figure == core::ChladniFigure{});
            continue;
        }
        const auto chains = everyChain(p);
        everyStep(p, [&](const std::vector<std::uint32_t>& steps) {
            for (Draw d : chains) {
                d.steps = steps;
                REQUIRE(generate(p, d, context, out) == GenerateResult::Ok);
                REQUIRE(out.figure.valid());
                figures.emplace(out.figure.n, out.figure.m);
                double lowest = 2.0;
                bool oneSign = true;
                for (const auto& h : out.hazards()) {
                    const double ux = std::cos(h.motion.angle), uy = std::sin(h.motion.angle);
                    const double centre = generation::chladniField(out.figure, h.motion.x, h.motion.y);
                    for (int a = -20; a <= 20; ++a) {
                        for (int b = -4; b <= 4; ++b) {
                            const double l = h.body.halfLength * a / 20.0, t = h.body.halfThickness * b / 4.0;
                            const double f = generation::chladniField(out.figure, h.motion.x + ux * l - uy * t, h.motion.y + uy * l + ux * t);
                            lowest = std::min(lowest, std::abs(f));
                            oneSign = oneSign && f * centre > 0.0;
                        }
                    }
                }
                REQUIRE(lowest > 0.25); // the plate draws its lines where |F| < 0.07
                REQUIRE(oneSign);
            }
        });
    }
    CHECK(figures.size() == 6);
}

TEST_CASE("Antinode bars of every figure: both signs, symmetric in number, at most the limit or declared over it", "[patterns]") {
    for (std::uint8_t n = 1; n < 8; ++n) {
        for (std::uint8_t m = static_cast<std::uint8_t>(n + 1); m <= 8; ++m) {
            CAPTURE(static_cast<int>(n), static_cast<int>(m));
            const auto plus = generation::antinodeBars({n, m}, true, 10.0);
            const auto minus = generation::antinodeBars({n, m}, false, 10.0);
            CHECK(plus.count > 0);
            CHECK(plus.count == minus.count);
            CHECK(plus.overflow == minus.overflow);
        }
    }
    CHECK(generation::antinodeBars({3, 3}, true, 10.0).count == 0);
}
