#pragma once

#include <cstdint>

namespace cymatica::core {

// The authoritative grid of M3 (spec 7.5, M3_0_Decisions_Proposal 1.1): 48 kHz logical audio frames, 120 Hz ticks.
// S(k) is the state at the boundary of tick k, frame 400 k; step k leads from S(k) to S(k+1).
inline constexpr std::uint64_t kSampleRate = 48'000;
inline constexpr std::uint64_t kSimulationHz = 120;
inline constexpr std::uint64_t kFramesPerTick = kSampleRate / kSimulationHz;

// The step an event enters: the first tick boundary at or after its frame, so never before its sound.
// Same result as FixedStepAccumulator::sampleFrameToTick.
[[nodiscard]] constexpr std::uint64_t frameToTick(std::uint64_t frame) noexcept {
    return frame / kFramesPerTick + static_cast<std::uint64_t>(frame % kFramesPerTick != 0);
}

// D-M3-07 planning horizons. One inequality per side: below the cut is committed, at or above it is revocable.
inline constexpr std::uint64_t kAudioLookaheadFrames = 7'200;
inline constexpr std::uint64_t kOperationalMarginFrames = 9'600;
inline constexpr std::uint64_t kMinMutableBeyondSlotFrames = 48'000;
[[nodiscard]] constexpr std::uint64_t audioCutFrame(std::uint64_t now) noexcept {
    return now + kAudioLookaheadFrames + kOperationalMarginFrames;
}
[[nodiscard]] constexpr std::uint64_t patternCutFrame(std::uint64_t now) noexcept {
    return now + kOperationalMarginFrames;
}

// Gameplay tempo range of M3 as numerator / denominator, without floats.
inline constexpr std::uint32_t kMinGameplayBpm = 40;
inline constexpr std::uint32_t kMaxGameplayBpm = 300;
[[nodiscard]] constexpr bool isGameplayTempo(std::uint32_t numerator, std::uint32_t denominator) noexcept {
    const std::uint64_t n = numerator;
    const std::uint64_t d = denominator;
    return d != 0 && n >= kMinGameplayBpm * d && n <= kMaxGameplayBpm * d;
}

// D-M3-03: a pattern sixteenth is a sixteenth of a whole note, so 16 / denominator of them make one MusicClock beat.
// 0 for a denominator MusicClock does not support.
[[nodiscard]] constexpr std::uint32_t sixteenthsPerBeat(std::uint32_t timeSignatureDenominator) noexcept {
    switch (timeSignatureDenominator) {
        case 2: case 4: case 8: case 16: return 16 / timeSignatureDenominator;
        default: return 0;
    }
}

} // namespace cymatica::core
