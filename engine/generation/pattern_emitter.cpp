#include "pattern_emitter.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace cymatica::generation {

namespace {

constexpr double kTicksPerSecond = static_cast<double>(core::kSimulationHz);
constexpr double kEdge = static_cast<double>(core::kArenaInnerEdgeU);

// Ticks until a threat has wholly crossed the inner line of the border; 0 when it never does. `reach` is its size
// around its centre.
std::uint64_t ticksToLeave(const core::HazardMotion& m, double reach) noexcept {
    constexpr double kNever = std::numeric_limits<double>::infinity();
    double ticks = kNever;
    const auto axis = [&](double p, double v) {
        if (v > 0.0) ticks = std::min(ticks, (kEdge + reach - p) / v);
        if (v < 0.0) ticks = std::min(ticks, (-kEdge - reach - p) / v);
    };
    axis(m.x, m.velocityX);
    axis(m.y, m.velocityY);
    return ticks == kNever ? 0 : static_cast<std::uint64_t>(std::max(ticks, 0.0)) + 1;
}

// Ticks until a growing ring or arc has passed the farthest corner; 0 when it never does.
std::uint64_t ticksToPassCorners(const core::HazardBody& b, const core::HazardMotion& m) noexcept {
    if (!(m.radialVelocity > 0.0f)) return 0;
    const double dx = kEdge + std::abs(static_cast<double>(m.x));
    const double dy = kEdge + std::abs(static_cast<double>(m.y));
    const double reach = std::sqrt(dx * dx + dy * dy) + static_cast<double>(b.halfThickness) - static_cast<double>(b.radius);
    return static_cast<std::uint64_t>(std::max(reach / static_cast<double>(m.radialVelocity), 0.0)) + 1;
}

// The frames of the grid grow, and stay so far from the largest number that no sum below overflows.
bool soundGrid(const core::PhraseMusicContext& music) noexcept {
    constexpr std::uint64_t kLastFrame = 1ULL << 48; // at 48 kHz, 185 years
    const std::size_t last = core::kLeadSixteenths + music.phraseSixteenthCount;
    if (!music.hasGridIndex(last) || music.gridSixteenthFrames[last] > kLastFrame) return false;
    for (std::size_t i = core::kLeadSixteenths - music.leadSixteenthCount; i < last; ++i) {
        if (music.gridSixteenthFrames[i] >= music.gridSixteenthFrames[i + 1]) return false;
    }
    return true;
}

} // namespace

bool bornInsideArena(const core::HazardBody& body, const core::HazardMotion& motion) noexcept {
    const bool disc = body.shape == core::HazardShape::Disc;
    const bool bar = body.shape == core::HazardShape::Bar;
    const float reach = disc ? body.radius : 0.0f;
    // Written so that a NaN is refused.
    if (!(std::abs(motion.x) + reach <= core::kArenaInnerEdgeU)) return false;
    if (!(std::abs(motion.y) + reach <= core::kArenaInnerEdgeU)) return false;
    if (!((bar ? body.halfLength : body.radius) >= core::kMinHazardRadiusU)) return false;
    return disc || body.halfThickness >= core::kMinHazardRadiusU;
}

PatternEmitter::PatternEmitter(const PatternDefinition& definition, const PatternParameters& parameters,
                               const GenerationContext& context, PatternBuffer& out)
    : definition_(definition), parameters_(parameters), context_(context), out_(out) {
    out_.clear();
    const auto specs = familySpec(definition.family).parameters;
    bool good = definition.parameters.size() == specs.size() && parameters.steps.size() == specs.size();
    for (std::size_t i = 0; good && i < specs.size(); ++i) {
        good = definition.parameters[i].name == specs[i].name && parameters.steps[i] <= definition.parameters[i].steps;
    }
    good = good && context.anchorSixteenth <= context.endSixteenth &&
           context.endSixteenth <= context.music.phraseSixteenthCount && soundGrid(context.music);
    if (!good || !readTransforms()) fail(GenerateResult::InvalidParameters);
}

bool PatternEmitter::readTransforms() noexcept {
    if (parameters_.transformCount > kMaxTransforms) return false;
    for (std::size_t i = 0; i < parameters_.transformCount; ++i) {
        const auto [kind, amount] = parameters_.transforms[i];
        if (i > 0 && kind <= parameters_.transforms[i - 1].kind) return false; // the order of TransformKind, no repeats
        if (!isValidAmount(kind, amount)) return false;
        const bool accepted = std::any_of(definition_.transforms.begin(), definition_.transforms.end(),
                                          [k = kind](const TransformRule& r) { return r.kind == k; });
        if (!accepted) return false;
        switch (kind) {
        case TransformKind::Rotate90: quarterTurns_ = amount; break;
        case TransformKind::Mirror: (amount == 0 ? mirrorX_ : mirrorY_) = true; break;
        case TransformKind::ShiftSixteenths: shift_ = amount; break;
        case TransformKind::Scale: scale_ = 1.0 + static_cast<double>(amount) / 8.0; break;
        }
    }
    return true;
}

GenerateResult PatternEmitter::finish() noexcept {
    if (ok() && out_.hazards().empty()) fail(GenerateResult::InvalidParameters);
    return status_;
}

double PatternEmitter::value(std::size_t parameter) const noexcept {
    return ok() ? definition_.parameters[parameter].valueAt(parameters_.steps[parameter]) : 0.0;
}

std::uint32_t PatternEmitter::count(std::size_t parameter) const noexcept {
    return static_cast<std::uint32_t>(std::max(0L, std::lround(value(parameter))));
}

bool PatternEmitter::leadRoleOnset(std::uint32_t phraseSixteenth) const noexcept {
    // Bit k of a bar mask is sixteenth k of the bar.
    const auto& masks = context_.music.sixteenthOnsetMask[kLeadRole[static_cast<std::size_t>(definition_.family)]];
    for (std::size_t bar = 0; bar < core::kPhraseBars; ++bar) {
        const std::uint32_t length = context_.music.sixteenthsPerBar[bar];
        if (phraseSixteenth < length) return phraseSixteenth < 32 && ((masks[bar] >> phraseSixteenth) & 1u) != 0;
        phraseSixteenth -= length;
    }
    return false;
}

bool PatternEmitter::beginWave(std::uint32_t wave, std::uint32_t waves) noexcept {
    if (!ok()) return false;
    const std::uint32_t duration = definition_.durationSixteenths;
    if (wave >= waves || waves > duration) return fail(GenerateResult::InvalidParameters);
    const std::uint32_t first = context_.anchorSixteenth + duration * wave / waves;
    const std::uint32_t next = context_.anchorSixteenth + duration * (wave + 1) / waves;
    std::uint32_t chosen = first;
    for (std::uint32_t s = first; s < first + (next - first + 1) / 2; ++s) {
        if (leadRoleOnset(s)) {
            chosen = s;
            break;
        }
    }
    const std::int64_t shifted = static_cast<std::int64_t>(chosen) + shift_;
    if (shifted < context_.anchorSixteenth || shifted >= context_.endSixteenth) {
        return fail(GenerateResult::OutsideSlot);
    }

    // The telegraph grows backwards, a sixteenth at a time (D-M3-03).
    const auto& grid = context_.music.gridSixteenthFrames;
    activationSixteenth_ = static_cast<std::uint32_t>(shifted);
    const std::size_t index = core::kLeadSixteenths + activationSixteenth_;
    activationFrame_ = grid[index];
    for (std::uint32_t lead = definition_.telegraphSixteenths; lead <= core::kMaxTelegraphSixteenths; ++lead) {
        if (lead > index || !context_.music.hasGridIndex(index - lead)) break;
        telegraphFrame_ = grid[index - lead];
        if (telegraphFrame_ <= activationFrame_ && activationFrame_ - telegraphFrame_ >= core::kMinTelegraphFrames) {
            return true;
        }
    }
    return fail(GenerateResult::TelegraphTooShort);
}

bool PatternEmitter::emit(const Threat& t) noexcept {
    if (!ok()) return false;
    const core::HazardBody body{.shape = t.shape,
                                .radius = static_cast<float>(t.radius * scale_),
                                .halfLength = static_cast<float>(t.halfLength * scale_),
                                .halfThickness = static_cast<float>(t.halfThickness * scale_),
                                .halfSpan = static_cast<float>(t.halfSpan)};

    double x = t.x, y = t.y, vx = t.velocityX, vy = t.velocityY, angle = t.angle, spin = t.spin;
    for (std::int32_t q = 0; q < quarterTurns_; ++q) {
        const double oldX = x, oldVx = vx;
        x = -y;
        y = oldX;
        vx = -vy;
        vy = oldVx;
        angle += std::numbers::pi / 2.0;
    }
    if (mirrorX_) {
        x = -x;
        vx = -vx;
        angle = std::numbers::pi - angle;
        spin = -spin;
    }
    if (mirrorY_) {
        y = -y;
        vy = -vy;
        angle = -angle;
        spin = -spin;
    }
    const double perTick = scale_ / kTicksPerSecond;
    const core::HazardMotion motion{.x = static_cast<float>(x * scale_),
                                    .y = static_cast<float>(y * scale_),
                                    .angle = static_cast<float>(angle),
                                    .velocityX = static_cast<float>(vx * perTick),
                                    .velocityY = static_cast<float>(vy * perTick),
                                    .angularVelocity = static_cast<float>(spin / kTicksPerSecond),
                                    .radialVelocity = static_cast<float>(t.radialSpeed * perTick)};
    if (!bornInsideArena(body, motion)) return fail(GenerateResult::OutsideArena);

    std::uint64_t end = 0;
    if (t.lifeSixteenths > 0) {
        const auto& grid = context_.music.gridSixteenthFrames;
        const std::size_t index = core::kLeadSixteenths + activationSixteenth_;
        // Past the end of the phrase the grid is not known: the sixteenths go on at the pace of the activation.
        end = context_.music.hasGridIndex(index + t.lifeSixteenths)
                  ? grid[index + t.lifeSixteenths]
                  : activationFrame_ + t.lifeSixteenths * (grid[index + 1] - grid[index]);
    } else {
        const bool straight = t.shape == core::HazardShape::Disc || t.shape == core::HazardShape::Bar;
        const std::uint64_t ticks = straight ? ticksToLeave(motion, t.shape == core::HazardShape::Disc ? body.radius
                                                                                    : std::hypot(body.halfLength, body.halfThickness)) : ticksToPassCorners(body, motion);
        if (ticks == 0) return fail(GenerateResult::InvalidParameters); // it would never leave
        end = (core::frameToTick(activationFrame_) + ticks) * core::kFramesPerTick;
    }
    const auto timing =
        core::HazardTiming::create(telegraphFrame_, activationFrame_, std::min(end, context_.lastEndFrame));
    if (!timing) return fail(GenerateResult::InvalidTiming);
    if (!out_.push({.eventId = context_.firstEventId + out_.hazards().size(),
                    .timing = *timing, .body = body, .motion = motion})) {
        return fail(GenerateResult::TooManyHazards);
    }
    return true;
}

} // namespace cymatica::generation
