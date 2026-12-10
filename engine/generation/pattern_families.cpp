#include "chladni.h"
#include "pattern_emitter.h"
#include "pattern_family.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <numbers>

namespace cymatica::generation {

namespace {

constexpr double kTurn = 2.0 * std::numbers::pi;
constexpr double kArena = static_cast<double>(core::kArenaSizeU);
constexpr double kEdge = static_cast<double>(core::kArenaInnerEdgeU);
constexpr double kBirthRadius = 48.0; // u: discs and rings start this far from their centre, not on one point

double world(double normalized) noexcept { return (normalized - 0.5) * kArena; }

// --- RadialPulse: bursts of discs from a point ---
namespace radial {
enum : std::size_t { kArms, kCx, kCy, kRadius, kSpeed, kTurnPerWave, kWaves };
constexpr std::array kParameters{
    ParameterSpec{"arms", 3, 24, true, true},       ParameterSpec{"cx", 0.1, 0.9, false, false},
    ParameterSpec{"cy", 0.1, 0.9, false, false},    ParameterSpec{"radius", 0.0075, 0.05, false, false},
    ParameterSpec{"speed", 0.05, 1.0, false, true}, ParameterSpec{"turn", -1.0, 1.0, false, false},
    ParameterSpec{"waves", 1, 12, true, false}};

GenerateResult generate(const PatternDefinition& d, const PatternParameters& p, const GenerationContext& c,
                        PatternBuffer& out) {
    PatternEmitter e(d, p, c, out);
    const std::uint32_t arms = e.count(kArms);
    const std::uint32_t waves = e.count(kWaves);
    const double speed = e.value(kSpeed) * kArena;
    for (std::uint32_t w = 0; w < waves && e.beginWave(w, waves); ++w) {
        for (std::uint32_t k = 0; k < arms; ++k) {
            // "turn" is a fraction of the angle between two arms, added at every wave
            const double angle = kTurn * (k + w * e.value(kTurnPerWave)) / arms;
            e.emit({.x = world(e.value(kCx)) + kBirthRadius * std::cos(angle),
                    .y = world(e.value(kCy)) + kBirthRadius * std::sin(angle),
                    .velocityX = speed * std::cos(angle),
                    .velocityY = speed * std::sin(angle),
                    .radius = e.value(kRadius) * kArena});
        }
    }
    return e.finish();
}
} // namespace radial

// --- CartesianCrossfire: rows of discs across the arena, from the four sides in turn ---
namespace cross {
enum : std::size_t { kLanes, kOffset, kRadius, kSpeed, kWaves };
constexpr std::array kParameters{
    ParameterSpec{"lanes", 2, 12, true, true}, ParameterSpec{"offset", -0.5, 0.5, false, false},
    ParameterSpec{"radius", 0.0075, 0.05, false, false}, ParameterSpec{"speed", 0.05, 1.0, false, true},
    ParameterSpec{"waves", 1, 12, true, false}};

GenerateResult generate(const PatternDefinition& d, const PatternParameters& p, const GenerationContext& c,
                        PatternBuffer& out) {
    PatternEmitter e(d, p, c, out);
    const std::uint32_t lanes = e.count(kLanes);
    const std::uint32_t waves = e.count(kWaves);
    const double radius = e.value(kRadius) * kArena;
    const double side = kEdge - 1.0 - radius;
    const double speed = e.value(kSpeed) * kArena;
    for (std::uint32_t w = 0; w < waves && e.beginWave(w, waves); ++w) {
        // left, top, right, bottom; "offset" is a fraction of a lane, and the opposite side takes it the other way
        const bool vertical = w % 2 == 1;
        const double direction = w % 4 < 2 ? 1.0 : -1.0;
        for (std::uint32_t k = 0; k < lanes; ++k) {
            const double lane = -side + 2.0 * side * (k + 0.5 + direction * e.value(kOffset)) / lanes;
            const double start = -direction * side;
            e.emit({.x = vertical ? lane : start,
                    .y = vertical ? start : lane,
                    .velocityX = vertical ? 0.0 : direction * speed,
                    .velocityY = vertical ? direction * speed : 0.0,
                    .radius = radius});
        }
    }
    return e.finish();
}
} // namespace cross

// --- ExpandingRing: waves with a gap ---
namespace ring {
enum : std::size_t { kCx, kCy, kGap, kGapAngle, kSpeed, kThickness, kTurnPerWave, kWaves };
constexpr std::array kParameters{
    ParameterSpec{"cx", 0.0, 1.0, false, false},    ParameterSpec{"cy", 0.0, 1.0, false, false},
    ParameterSpec{"gap", 0.05, 0.5, false, false},  ParameterSpec{"gap_angle", 0.0, 1.0, false, false},
    ParameterSpec{"speed", 0.05, 1.0, false, true}, ParameterSpec{"thickness", 0.015, 0.1, false, false},
    ParameterSpec{"turn", -0.5, 0.5, false, false}, ParameterSpec{"waves", 1, 6, true, false}};

GenerateResult generate(const PatternDefinition& d, const PatternParameters& p, const GenerationContext& c,
                        PatternBuffer& out) {
    PatternEmitter e(d, p, c, out);
    const std::uint32_t waves = e.count(kWaves);
    for (std::uint32_t w = 0; w < waves && e.beginWave(w, waves); ++w) {
        e.emit({.shape = core::HazardShape::Ring,
                .x = world(e.value(kCx)),
                .y = world(e.value(kCy)),
                .angle = kTurn * (e.value(kGapAngle) + w * e.value(kTurnPerWave)),
                .radialSpeed = e.value(kSpeed) * kArena,
                .radius = kBirthRadius,
                .halfThickness = e.value(kThickness) * kArena / 2.0,
                .halfSpan = e.value(kGap) * kTurn / 2.0});
    }
    return e.finish();
}
} // namespace ring

// --- RotatingArc: arcs turning around the centre while they widen, each wave the other way ---
namespace arc {
enum : std::size_t { kAngle, kArms, kDrift, kLife, kRadius, kSpan, kSpin, kThickness, kWaves };
constexpr std::array kParameters{
    ParameterSpec{"angle", 0.0, 1.0, false, false}, ParameterSpec{"arms", 1, 6, true, false},
    ParameterSpec{"drift", 0.0, 0.5, false, true},  ParameterSpec{"life", 2, 32, true, false},
    ParameterSpec{"radius", 0.05, 0.45, false, false}, ParameterSpec{"span", 0.02, 0.7, false, false},
    ParameterSpec{"spin", 0.02, 0.5, false, true},  ParameterSpec{"thickness", 0.015, 0.1, false, false},
    ParameterSpec{"waves", 1, 4, true, false}};

GenerateResult generate(const PatternDefinition& d, const PatternParameters& p, const GenerationContext& c,
                        PatternBuffer& out) {
    PatternEmitter e(d, p, c, out);
    const std::uint32_t arms = e.count(kArms);
    const std::uint32_t waves = e.count(kWaves);
    for (std::uint32_t w = 0; w < waves && e.beginWave(w, waves); ++w) {
        for (std::uint32_t k = 0; k < arms; ++k) {
            e.emit({.shape = core::HazardShape::Arc,
                    .angle = kTurn * (e.value(kAngle) + static_cast<double>(k) / arms),
                    .spin = (w % 2 == 0 ? kTurn : -kTurn) * e.value(kSpin),
                    .radialSpeed = e.value(kDrift) * kArena,
                    .radius = e.value(kRadius) * kArena,
                    .halfThickness = e.value(kThickness) * kArena / 2.0,
                    .halfSpan = e.value(kSpan) * kTurn / 2.0,
                    .lifeSixteenths = e.count(kLife)});
        }
    }
    return e.finish();
}
} // namespace arc

// --- NodalCorridor: bars on the antinodes of a figure, one sign of the field per wave; the nodal lines stay free ---
namespace nodal {
enum : std::size_t { kLife, kM, kN, kThickness, kWaves };
constexpr std::array kParameters{
    ParameterSpec{"life", 2, 32, true, false}, ParameterSpec{"m", 2, 8, true, false},
    ParameterSpec{"n", 1, 7, true, false}, ParameterSpec{"thickness", 0.015, 0.1, false, false},
    ParameterSpec{"waves", 1, 4, true, false}};

GenerateResult generate(const PatternDefinition& d, const PatternParameters& p, const GenerationContext& c,
                        PatternBuffer& out) {
    PatternEmitter e(d, p, c, out);
    const std::uint32_t waves = e.count(kWaves);
    const core::ChladniFigure figure{static_cast<std::uint8_t>(e.count(kN)), static_cast<std::uint8_t>(e.count(kM))};
    if (!figure.valid()) e.fail(GenerateResult::InvalidParameters);
    const double halfThickness = e.value(kThickness) * kArena / 2.0;
    std::array<AntinodeBars, 2> signs;
    if (e.ok()) signs = {antinodeBars(figure, true, halfThickness), antinodeBars(figure, false, halfThickness)};
    for (std::uint32_t w = 0; w < waves && e.beginWave(w, waves); ++w) {
        const AntinodeBars& found = signs[w % 2];
        if (found.overflow) e.fail(GenerateResult::TooManyHazards);
        for (std::size_t k = 0; k < found.count; ++k) {
            const AntinodeBar& bar = found.bars[k];
            e.emit({.shape = core::HazardShape::Bar,
                    .x = bar.x,
                    .y = bar.y,
                    .angle = bar.angle,
                    .halfLength = bar.halfLength,
                    .halfThickness = halfThickness,
                    .lifeSixteenths = e.count(kLife)});
        }
    }
    out.figure = figure;
    return e.finish();
}

// Rules on n, m and thickness together.
void check(const PatternDefinition& d, std::vector<FamilyProblem>& problems) {
    const bool turned = std::any_of(d.transforms.begin(), d.transforms.end(), [](const TransformRule& t) {
        return t.kind == TransformKind::Rotate90 || t.kind == TransformKind::Mirror;
    });
    const ParameterRange& n = d.parameters[kN];
    const ParameterRange& m = d.parameters[kM];
    const ParameterRange& thickness = d.parameters[kThickness];
    bool ordered = true, parity = true, bars = true;
    for (std::uint32_t i = 0; i <= n.steps; ++i) {
        for (std::uint32_t j = 0; j <= m.steps; ++j) {
            const core::ChladniFigure f{static_cast<std::uint8_t>(std::lround(n.valueAt(i))),
                                        static_cast<std::uint8_t>(std::lround(m.valueAt(j)))};
            if (!f.valid()) {
                ordered = false;
                continue;
            }
            parity = parity && (!turned || (f.n + f.m) % 2 == 0);
            for (std::uint32_t k = 0; bars && k <= thickness.steps; ++k) {
                for (const bool positive : {true, false}) {
                    const AntinodeBars found = antinodeBars(f, positive, thickness.valueAt(k) * kArena / 2.0);
                    bars = bars && found.count > 0 && !found.overflow;
                }
            }
        }
    }
    if (!ordered) problems.push_back({"n", "every n must be lower than every m, and m at most 8"});
    // Turned or mirrored, a figure with n + m odd becomes another figure: the plate would show the wrong lines.
    if (!parity) problems.push_back({"n", "rotate_90 and mirror need n + m even"});
    if (!bars) {
        problems.push_back({"thickness", "a figure has no bar, or more than " + std::to_string(kMaxAntinodeBars) +
                                             ", on one sign of the field"});
    }
}
} // namespace nodal

constexpr std::uint8_t mask(std::initializer_list<TransformKind> kinds) noexcept {
    unsigned bits = 0;
    for (const TransformKind k : kinds) bits |= 1u << static_cast<unsigned>(k);
    return static_cast<std::uint8_t>(bits);
}
constexpr std::uint8_t kAll =
    mask({TransformKind::Rotate90, TransformKind::Mirror, TransformKind::ShiftSixteenths, TransformKind::Scale});
// Scaling would take the rows off the sides of the arena, and the bars off the antinodes of the figure the plate shows.
constexpr std::uint8_t kNoScale = mask({TransformKind::Rotate90, TransformKind::Mirror, TransformKind::ShiftSixteenths});

constexpr std::array<FamilySpec, kPatternFamilyCount> kSpecs{{
    {radial::kParameters, kAll, radial::generate},
    {cross::kParameters, kNoScale, cross::generate},
    {ring::kParameters, kAll, ring::generate},
    {arc::kParameters, kAll, arc::generate},
    {nodal::kParameters, kNoScale, nodal::generate},
}};

std::uint32_t highest(const PatternDefinition& d, std::size_t parameter) noexcept {
    return static_cast<std::uint32_t>(std::lround(d.parameters[parameter].max));
}

} // namespace

const FamilySpec& familySpec(PatternFamily family) noexcept { return kSpecs[static_cast<std::size_t>(family)]; }

PatternGeneratorFn findGenerator(std::string_view name) noexcept {
    for (std::size_t i = 0; i < kPatternFamilyCount; ++i) {
        if (kGeneratorNames[i] == name) return kSpecs[i].generate;
    }
    return nullptr;
}

PatternCost patternCost(const PatternDefinition& d) noexcept {
    switch (d.family) {
    case PatternFamily::RadialPulse:
        return {.discs = highest(d, radial::kArms) * highest(d, radial::kWaves)};
    case PatternFamily::CartesianCrossfire:
        return {.discs = highest(d, cross::kLanes) * highest(d, cross::kWaves)};
    case PatternFamily::ExpandingRing: return {.extended = highest(d, ring::kWaves)};
    case PatternFamily::RotatingArc: return {.extended = highest(d, arc::kArms) * highest(d, arc::kWaves)};
    case PatternFamily::NodalCorridor:
        return {.extended = static_cast<std::uint32_t>(kMaxAntinodeBars) * highest(d, nodal::kWaves)};
    }
    return {};
}

std::vector<FamilyProblem> familyProblems(const PatternDefinition& d) {
    std::vector<FamilyProblem> problems;
    for (const ParameterRange& r : d.parameters) {
        if (r.name == "waves" && r.max > d.durationSixteenths) {
            problems.push_back({r.name, "more waves than sixteenths of duration"});
        }
    }
    if (d.family == PatternFamily::RotatingArc &&
        d.parameters[arc::kArms].max * d.parameters[arc::kSpan].max > 0.8) {
        problems.push_back({"span", "arms x span may cover more than 0.8 of the turn"});
    }
    if (d.family == PatternFamily::NodalCorridor) nodal::check(d, problems);
    return problems;
}

std::string_view toString(GenerateResult result) noexcept {
    switch (result) {
    case GenerateResult::Ok: return "ok";
    case GenerateResult::TelegraphTooShort: return "telegraph too short";
    case GenerateResult::InvalidTiming: return "invalid timing";
    case GenerateResult::OutsideArena: return "outside the arena";
    case GenerateResult::TooManyHazards: return "too many threats";
    case GenerateResult::OutsideSlot: return "activation outside the slot";
    case GenerateResult::InvalidParameters: return "invalid parameters";
    }
    return "unknown";
}

bool isValidAmount(TransformKind kind, std::int32_t amount) noexcept {
    switch (kind) {
    case TransformKind::Rotate90: return amount >= 1 && amount <= 3;
    case TransformKind::Mirror: return amount == 0 || amount == 1;
    case TransformKind::ShiftSixteenths:
        return amount != 0 && amount >= -kMaxShiftSixteenths && amount <= kMaxShiftSixteenths;
    case TransformKind::Scale: return amount != 0 && amount >= -2 && amount <= 2;
    }
    return false;
}

std::span<const std::int32_t> drawableAmounts(TransformKind kind) noexcept {
    static constexpr std::array<std::int32_t, 3> kRotate{1, 2, 3};
    static constexpr std::array<std::int32_t, 2> kMirror{0, 1};
    static constexpr std::array<std::int32_t, 4> kShift{1, 2, 3, 4};
    static constexpr std::array<std::int32_t, 4> kScale{-2, -1, 1, 2};
    switch (kind) {
    case TransformKind::Rotate90: return kRotate;
    case TransformKind::Mirror: return kMirror;
    case TransformKind::ShiftSixteenths: return kShift;
    case TransformKind::Scale: return kScale;
    }
    return {};
}

} // namespace cymatica::generation
