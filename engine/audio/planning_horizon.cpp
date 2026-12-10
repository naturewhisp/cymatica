#include "planning_horizon.h"

#include "music_planner.h"
#include "unsigned_math.h"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace cymatica::audio {

namespace {

static_assert(kMaxPhraseBars * kMaxStepsPerBar <= core::kMaxPhraseSixteenths,
              "Max phrase sixteenths must cover kMaxPhraseBars * kMaxStepsPerBar");

std::size_t segmentIndexForBar(const MusicClock& clock, std::uint64_t bar) noexcept {
    std::size_t segIdx = 0;
    const std::size_t count = clock.segmentCount();
    for (std::size_t i = 1; i < count; ++i) {
        if (clock.segment(i).startBar <= bar) {
            segIdx = i;
        } else {
            break;
        }
    }
    while (segIdx > 0 && clock.segment(segIdx).startBar == bar &&
           clock.segment(segIdx).beatOffsetInBar != 0) {
        --segIdx;
    }
    return segIdx;
}

std::size_t segmentIndexForBeat(const MusicClock& clock, std::uint64_t beat) noexcept {
    std::size_t segIdx = 0;
    const std::size_t count = clock.segmentCount();
    for (std::size_t i = 1; i < count; ++i) {
        if (clock.segment(i).startBeat <= beat) {
            segIdx = i;
        } else {
            break;
        }
    }
    return segIdx;
}

std::uint64_t beatAtBar(const MusicClock& clock, std::uint64_t bar) noexcept {
    const auto& seg = clock.segment(segmentIndexForBar(clock, bar));
    const std::uint64_t beatsPerBar = seg.tempoMap.beatsPerBar;
    if (beatsPerBar == 0) {
        return seg.startBeat;
    }
    const std::uint64_t deltaBars = (bar >= seg.startBar) ? (bar - seg.startBar) : 0ULL;
    const std::uint64_t beatsToNextBar =
        (seg.beatOffsetInBar == 0 || seg.beatOffsetInBar >= beatsPerBar) ? 0ULL : (beatsPerBar - seg.beatOffsetInBar);
    const std::uint64_t remainingBars =
        (deltaBars == 0) ? 0ULL : (deltaBars - (seg.beatOffsetInBar == 0 ? 0ULL : 1ULL));
    const std::uint64_t deltaBeats = (deltaBars == 0)
        ? 0ULL
        : core::saturatingAdd(beatsToNextBar, core::saturatingMul(remainingBars, beatsPerBar));
    return core::saturatingAdd(seg.startBeat, deltaBeats);
}

std::uint64_t saturatingPatternCutFrame(std::uint64_t nowFrame) noexcept {
    if (nowFrame > (std::numeric_limits<std::uint64_t>::max)() - core::kOperationalMarginFrames) {
        return (std::numeric_limits<std::uint64_t>::max)();
    }
    return core::patternCutFrame(nowFrame);
}

} // namespace

GameplayClockStatus validateGameplayTempoMap(const TempoMap& map) noexcept {
    if (!MusicClock::isSupportedTempoMap(map, core::kSampleRate)) {
        return GameplayClockStatus::InvalidClock;
    }
    if (!core::isGameplayTempo(map.bpm.numerator, map.bpm.denominator)) {
        return GameplayClockStatus::UnsupportedGameplayTempo;
    }
    const std::uint32_t spb = core::sixteenthsPerBeat(map.timeSignatureDen);
    const std::uint64_t sixteenthsPerBar = static_cast<std::uint64_t>(map.beatsPerBar) * spb;
    if (spb == 0 || sixteenthsPerBar == 0 || sixteenthsPerBar > kMaxStepsPerBar) {
        return GameplayClockStatus::UnsupportedMeter;
    }
    return GameplayClockStatus::Ok;
}

GameplayClockStatus validateGameplayClock(const MusicClock& clock) noexcept {
    if (clock.internalSampleRate() != core::kSampleRate) {
        return GameplayClockStatus::InvalidClock;
    }
    const std::size_t count = clock.segmentCount();
    if (count == 0 || count > MusicClock::kMaxTempoSegments) {
        return GameplayClockStatus::InvalidClock;
    }
    for (std::size_t i = 0; i < count; ++i) {
        const auto& seg = clock.segment(i);
        if (i > 0) {
            const auto& prev = clock.segment(i - 1);
            if (seg.startBeat <= prev.startBeat || seg.startFrame <= prev.startFrame) {
                return GameplayClockStatus::InvalidClock;
            }
        }
        const GameplayClockStatus status = validateGameplayTempoMap(seg.tempoMap);
        if (status != GameplayClockStatus::Ok) {
            return status;
        }
    }
    return GameplayClockStatus::Ok;
}

std::optional<std::uint64_t> frameSixteenthsBefore(const MusicClock& clock,
                                                 std::uint32_t startBar,
                                                 std::uint32_t maxLeadSixteenths) noexcept {
    if (validateGameplayClock(clock) != GameplayClockStatus::Ok) {
        return std::nullopt;
    }
    if (startBar == 0) {
        return 0ULL;
    }
    if (maxLeadSixteenths == 0) {
        return clock.frameAtBar(startBar);
    }

    std::uint64_t curBeat = beatAtBar(clock, startBar);
    std::uint64_t remaining = maxLeadSixteenths;
    while (remaining > 0 && curBeat > 0) {
        const std::size_t segIdx = segmentIndexForBeat(clock, curBeat - 1ULL);
        const auto& seg = clock.segment(segIdx);
        if (validateGameplayTempoMap(seg.tempoMap) != GameplayClockStatus::Ok) {
            return std::nullopt;
        }
        const std::uint32_t spb = core::sixteenthsPerBeat(seg.tempoMap.timeSignatureDen);
        if (spb == 0 || curBeat <= seg.startBeat) {
            return std::nullopt;
        }
        const std::uint64_t beatsInSeg = curBeat - seg.startBeat;
        const std::uint64_t availSixteenths = core::saturatingMul(beatsInSeg, spb);
        if (remaining <= availSixteenths) {
            if (beatsInSeg > (std::numeric_limits<std::uint64_t>::max)() / spb) {
                return std::nullopt;
            }
            const std::uint64_t exactAvail = beatsInSeg * spb;
            const std::uint64_t sixteenthsFromSegStart = exactAvail - remaining;
            const std::uint64_t targetBeat = seg.startBeat + (sixteenthsFromSegStart / spb);
            const auto targetStep = static_cast<std::uint32_t>(sixteenthsFromSegStart % spb);
            return clock.frameAtBeatStep(targetBeat, targetStep, spb);
        }
        remaining -= availSixteenths;
        curBeat = seg.startBeat;
    }
    return 0ULL;
}

std::optional<PhraseSlotMetrics> computePhraseSlotMetrics(const MusicClock& clock,
                                                          std::uint32_t startBar,
                                                          std::uint32_t barCount) noexcept {
    if (validateGameplayClock(clock) != GameplayClockStatus::Ok) {
        return std::nullopt;
    }
    if (barCount == 0 || barCount > kMaxPhraseBars) {
        return std::nullopt;
    }

    std::uint32_t minSixteenthsPerBar = kMaxStepsPerBar + 1U;
    std::uint32_t totalSixteenths = 0;
    for (std::uint32_t b = 0; b < barCount; ++b) {
        const std::uint64_t bar = static_cast<std::uint64_t>(startBar) + b;
        const std::size_t segIdx = segmentIndexForBar(clock, bar);
        const auto& map = clock.segment(segIdx).tempoMap;
        if (validateGameplayTempoMap(map) != GameplayClockStatus::Ok) {
            return std::nullopt;
        }
        const std::uint32_t spb = core::sixteenthsPerBeat(map.timeSignatureDen);
        const std::uint32_t sixteenthsInBar = map.beatsPerBar * spb;
        if (sixteenthsInBar == 0 || sixteenthsInBar > kMaxStepsPerBar) {
            return std::nullopt;
        }
        minSixteenthsPerBar = std::min(minSixteenthsPerBar, sixteenthsInBar);
        totalSixteenths += sixteenthsInBar;
    }
    if (totalSixteenths == 0 || totalSixteenths > core::kMaxPhraseSixteenths) {
        return std::nullopt;
    }

    const std::uint8_t barsPerSlot = (minSixteenthsPerBar >= 8U) ? 2U : 4U;
    if (barCount % barsPerSlot != 0U) {
        return std::nullopt;
    }
    const auto slotCount = static_cast<std::uint8_t>(barCount / barsPerSlot);

    const std::uint64_t startFrame = clock.frameAtBar(startBar);
    const std::uint64_t endFrame = clock.frameAtBar(static_cast<std::uint64_t>(startBar) + barCount);
    if (endFrame <= startFrame) {
        return std::nullopt;
    }

    std::uint64_t maxSlotDurationFrames = 0;
    for (std::uint8_t s = 0; s < slotCount; ++s) {
        const std::uint64_t slotStartBar =
            static_cast<std::uint64_t>(startBar) + static_cast<std::uint64_t>(s) * barsPerSlot;
        const std::uint64_t slotEndBar = slotStartBar + barsPerSlot;
        const std::uint64_t slotStart = clock.frameAtBar(slotStartBar);
        const std::uint64_t slotEnd = clock.frameAtBar(slotEndBar);
        if (slotEnd <= slotStart) {
            return std::nullopt;
        }
        maxSlotDurationFrames = std::max(maxSlotDurationFrames, slotEnd - slotStart);
    }

    const auto leadStartOpt = frameSixteenthsBefore(
        clock, startBar, static_cast<std::uint32_t>(core::kLeadSixteenths));
    if (!leadStartOpt.has_value()) {
        return std::nullopt;
    }
    const std::uint64_t leadSixteenthsStartFrame = *leadStartOpt;
    const std::uint64_t audioLockFrame =
        startFrame > core::kAudioLookaheadFrames ? startFrame - core::kAudioLookaheadFrames : 0ULL;
    const std::uint64_t firstLockFrame = std::min(audioLockFrame, leadSixteenthsStartFrame);

    return PhraseSlotMetrics{
        .startBar = startBar,
        .barCount = barCount,
        .barsPerSlot = barsPerSlot,
        .slotCount = slotCount,
        .startFrame = startFrame,
        .endFrame = endFrame,
        .phraseDurationFrames = endFrame - startFrame,
        .maxSlotDurationFrames = maxSlotDurationFrames,
        .leadSixteenthsStartFrame = leadSixteenthsStartFrame,
        .firstLockFrame = firstLockFrame,
    };
}

std::uint64_t minMutableHorizonFrames(std::uint64_t phraseDurationFrames,
                                        std::uint64_t maxQueuedSlotDurationFrames) noexcept {
    return std::max(
        phraseDurationFrames,
        core::saturatingAdd(maxQueuedSlotDurationFrames, core::kMinMutableBeyondSlotFrames));
}

bool shouldPlanPhrase(std::uint64_t nowFrame,
                      const PhraseSlotMetrics& nextPhrase,
                      std::uint64_t maxActiveQueuedSlotDurationFrames) noexcept {
    const std::uint64_t maxSlotDuration =
        std::max(maxActiveQueuedSlotDurationFrames, nextPhrase.maxSlotDurationFrames);
    const std::uint64_t horizon =
        minMutableHorizonFrames(nextPhrase.phraseDurationFrames, maxSlotDuration);
    const std::uint64_t cutoff = core::saturatingAdd(saturatingPatternCutFrame(nowFrame), horizon);
    return nextPhrase.firstLockFrame <= cutoff;
}

std::uint64_t commitHorizonActivationEnd(std::uint64_t nowFrame,
                                           std::uint64_t maxLeadFrames,
                                           std::uint64_t activeSlotDurationFrames) noexcept {
    return core::saturatingAdd(
        core::saturatingAdd(saturatingPatternCutFrame(nowFrame), maxLeadFrames),
        activeSlotDurationFrames);
}

std::uint64_t tempoMapDispatchLeadFrames(const MusicClock& clock, std::uint32_t boundaryBar) noexcept {
    std::uint64_t prevBarDuration = 0;
    if (boundaryBar > 0 && clock.internalSampleRate() != 0 && clock.segmentCount() > 0) {
        const std::uint64_t prevBarStart = clock.frameAtBar(static_cast<std::uint64_t>(boundaryBar) - 1ULL);
        const std::uint64_t boundaryFrame = clock.frameAtBar(boundaryBar);
        if (boundaryFrame > prevBarStart) {
            prevBarDuration = boundaryFrame - prevBarStart;
        }
    }
    return std::max(prevBarDuration, core::audioCutFrame(0));
}

} // namespace cymatica::audio
