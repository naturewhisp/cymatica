#pragma once

#include "music_clock.h"
#include "phrase_music_context.h"
#include "sim_time.h"
#include "unsigned_math.h"

#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>

// Planning horizons, gameplay clock/meter validation, and commit/revoke partitions (D-M3-07).
namespace cymatica::audio {

inline constexpr std::uint32_t kTwoBarSlotMinSixteenthsPerBar = 8U;

[[nodiscard]] constexpr std::uint8_t barsPerSlotForSixteenths(std::uint32_t minSixteenthsPerBar) noexcept {
    return (minSixteenthsPerBar >= kTwoBarSlotMinSixteenthsPerBar) ? 2U : 4U;
}

struct BarBeatAnchor {
    std::uint64_t beat{0};
    TempoMap tempoMap{};
};

[[nodiscard]] BarBeatAnchor barBeatAnchor(const MusicClock& clock, std::uint64_t bar) noexcept;

enum class GameplayClockStatus : std::uint8_t {
    Ok = 0,
    UnsupportedGameplayTempo,
    UnsupportedMeter,
    InvalidClock
};

[[nodiscard]] GameplayClockStatus validateGameplayTempoMap(const TempoMap& map) noexcept;
[[nodiscard]] GameplayClockStatus validateGameplayClock(const MusicClock& clock) noexcept;

// Returns the frame `min(maxLeadSixteenths, available)` sixteenths before `startBar` on `clock` (0 if `startBar == 0`).
// Returns nullopt if the clock or touched bars/segments fail `validateGameplayTempoMap`.
[[nodiscard]] std::optional<std::uint64_t> frameSixteenthsBefore(
    const MusicClock& clock,
    std::uint32_t startBar,
    std::uint32_t maxLeadSixteenths = static_cast<std::uint32_t>(core::kLeadSixteenths)
) noexcept;

struct PhraseSlotMetrics {
    std::uint32_t startBar{0};
    std::uint32_t barCount{0};
    std::uint8_t barsPerSlot{0};
    std::uint8_t slotCount{0};
    std::uint64_t startFrame{0};
    std::uint64_t endFrame{0};
    std::uint64_t phraseDurationFrames{0};
    std::uint64_t maxSlotDurationFrames{0};
    std::uint64_t leadSixteenthsStartFrame{0};
    std::uint64_t firstLockFrame{0};

    [[nodiscard]] constexpr bool operator==(const PhraseSlotMetrics&) const noexcept = default;
};

[[nodiscard]] std::optional<PhraseSlotMetrics> computePhraseSlotMetrics(
    const MusicClock& clock,
    std::uint32_t startBar,
    std::uint32_t barCount = static_cast<std::uint32_t>(core::kPhraseBars)
) noexcept;

[[nodiscard]] std::uint64_t minMutableHorizonFrames(
    std::uint64_t phraseDurationFrames,
    std::uint64_t maxQueuedSlotDurationFrames
) noexcept;

[[nodiscard]] bool shouldPlanPhrase(
    std::uint64_t nowFrame,
    const PhraseSlotMetrics& nextPhrase,
    std::uint64_t maxActiveQueuedSlotDurationFrames
) noexcept;

[[nodiscard]] constexpr std::uint64_t saturatingAudioCutFrame(std::uint64_t nowFrame) noexcept {
    constexpr std::uint64_t lead = core::audioCutFrame(0);
    if (std::is_constant_evaluated()) {
        return lead > (std::numeric_limits<std::uint64_t>::max)() - nowFrame
            ? (std::numeric_limits<std::uint64_t>::max)()
            : nowFrame + lead;
    }
    return core::saturatingAdd(nowFrame, lead);
}

[[nodiscard]] constexpr std::uint64_t saturatingPatternCutFrame(std::uint64_t nowFrame) noexcept {
    constexpr std::uint64_t lead = core::patternCutFrame(0);
    if (std::is_constant_evaluated()) {
        return lead > (std::numeric_limits<std::uint64_t>::max)() - nowFrame
            ? (std::numeric_limits<std::uint64_t>::max)()
            : nowFrame + lead;
    }
    return core::saturatingAdd(nowFrame, lead);
}

// Complementary commit/revoke partitions with no grey zone (D-M3-07, spec §14.1).
[[nodiscard]] constexpr bool isAudioEventCommitted(std::uint64_t sampleFrame, std::uint64_t nowFrame) noexcept {
    return sampleFrame < saturatingAudioCutFrame(nowFrame);
}

[[nodiscard]] constexpr bool isAudioEventRevocable(std::uint64_t sampleFrame, std::uint64_t nowFrame) noexcept {
    return !isAudioEventCommitted(sampleFrame, nowFrame);
}

[[nodiscard]] constexpr bool isPatternCommitted(std::uint64_t exposeFrame, std::uint64_t nowFrame) noexcept {
    return exposeFrame < saturatingPatternCutFrame(nowFrame);
}

[[nodiscard]] constexpr bool isPatternRevocable(std::uint64_t exposeFrame, std::uint64_t nowFrame) noexcept {
    return !isPatternCommitted(exposeFrame, nowFrame);
}

[[nodiscard]] std::uint64_t commitHorizonActivationEnd(
    std::uint64_t nowFrame,
    std::uint64_t maxLeadFrames,
    std::uint64_t activeSlotDurationFrames
) noexcept;

[[nodiscard]] std::uint64_t tempoMapDispatchLeadFrames(
    const MusicClock& clock,
    std::uint32_t boundaryBar
) noexcept;

} // namespace cymatica::audio
