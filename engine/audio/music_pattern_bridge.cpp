#include "music_pattern_bridge.h"

#include "sim_time.h"
#include "unsigned_math.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace cymatica::audio {

namespace {

struct BarAnchor {
    std::uint64_t beat{0};
    TempoMap tempoMap{};
};

[[nodiscard]] bool isValidTempoMapForBridge(const TempoMap& tm,
                                            std::uint32_t& outSpb,
                                            std::uint32_t& outBarSteps) noexcept {
    if (!core::isGameplayTempo(tm.bpm.numerator, tm.bpm.denominator)) {
        return false;
    }
    const std::uint32_t spb = core::sixteenthsPerBeat(tm.timeSignatureDen);
    if (spb == 0U) {
        return false;
    }
    if (tm.beatsPerBar == 0U || tm.beatsPerBar != tm.timeSignatureNum) {
        return false;
    }
    const std::uint64_t barSteps = static_cast<std::uint64_t>(tm.beatsPerBar) * spb;
    if (barSteps == 0ULL || barSteps > kMaxStepsPerBar) {
        return false;
    }
    outSpb = spb;
    outBarSteps = static_cast<std::uint32_t>(barSteps);
    return true;
}

[[nodiscard]] std::optional<BarAnchor> beatAtBar(const MusicClock& clock, std::uint64_t bar) noexcept {
    const std::size_t segCount = clock.segmentCount();
    if (segCount == 0U) {
        return std::nullopt;
    }
    std::size_t segIdx = 0;
    for (std::size_t i = 1; i < segCount; ++i) {
        if (clock.segment(i).startBar <= bar) {
            segIdx = i;
        } else {
            break;
        }
    }
    while (segIdx > 0U && clock.segment(segIdx).startBar == bar && clock.segment(segIdx).beatOffsetInBar != 0U) {
        --segIdx;
    }
    const auto& seg = clock.segment(segIdx);
    const std::uint64_t beatsPerBar = seg.tempoMap.beatsPerBar;
    if (beatsPerBar == 0ULL || seg.beatOffsetInBar >= beatsPerBar) {
        return std::nullopt;
    }
    const std::uint64_t deltaBars = (bar >= seg.startBar) ? (bar - seg.startBar) : 0ULL;
    const std::uint64_t beatsToNextBar = (seg.beatOffsetInBar == 0U) ? 0ULL : (beatsPerBar - seg.beatOffsetInBar);
    const std::uint64_t remainingBars =
        (deltaBars == 0ULL) ? 0ULL : (deltaBars - (seg.beatOffsetInBar == 0U ? 0ULL : 1ULL));
    const std::uint64_t deltaBeats = (deltaBars == 0ULL)
        ? 0ULL
        : core::saturatingAdd(beatsToNextBar, core::saturatingMul(remainingBars, beatsPerBar));
    return BarAnchor{.beat = core::saturatingAdd(seg.startBeat, deltaBeats), .tempoMap = seg.tempoMap};
}

struct ValidatedBar {
    std::uint64_t barBeat{0};
    std::uint32_t spb{0};
    std::uint32_t barSteps{0};
    std::uint64_t startFrame{0};
    std::uint64_t endFrame{0};
};

[[nodiscard]] std::optional<ValidatedBar> validateBar(const MusicClock& clock, std::uint64_t absBar) noexcept {
    const std::size_t segCount = clock.segmentCount();
    if (segCount == 0U) {
        return std::nullopt;
    }
    const std::uint64_t barStart = clock.frameAtBar(absBar);
    const std::uint64_t barEnd = clock.frameAtBar(absBar + 1ULL);
    if (barEnd <= barStart) {
        return std::nullopt;
    }

    bool anyActiveSegment = false;
    for (std::size_t i = 0; i < segCount; ++i) {
        const auto& seg = clock.segment(i);
        const std::uint64_t segStart = seg.startFrame;
        const std::uint64_t segEnd = (i + 1U < segCount)
            ? clock.segment(i + 1U).startFrame
            : (std::numeric_limits<std::uint64_t>::max)();
        if (segEnd < segStart) {
            return std::nullopt;
        }
        if (segStart < barEnd && segEnd > barStart) {
            anyActiveSegment = true;
            std::uint32_t segSpb = 0;
            std::uint32_t segBarSteps = 0;
            if (!isValidTempoMapForBridge(seg.tempoMap, segSpb, segBarSteps)) {
                return std::nullopt;
            }
        }
    }
    if (!anyActiveSegment) {
        return std::nullopt;
    }

    const auto anchor = beatAtBar(clock, absBar);
    if (!anchor.has_value()) {
        return std::nullopt;
    }
    std::uint32_t spb = 0;
    std::uint32_t barSteps = 0;
    if (!isValidTempoMapForBridge(anchor->tempoMap, spb, barSteps)) {
        return std::nullopt;
    }
    if (clock.frameAtBeat(anchor->beat) != barStart) {
        return std::nullopt;
    }
    if (clock.frameAtBeatStep(anchor->beat, barSteps, spb) != barEnd) {
        return std::nullopt;
    }
    return ValidatedBar{
        .barBeat = anchor->beat,
        .spb = spb,
        .barSteps = barSteps,
        .startFrame = barStart,
        .endFrame = barEnd,
    };
}

[[nodiscard]] std::int32_t pitchHzToMidi(float pitchHz) noexcept {
    const double semitones = 69.0 + 12.0 * std::log2(static_cast<double>(pitchHz) / 440.0);
    return static_cast<std::int32_t>(std::lround(semitones));
}

[[nodiscard]] std::array<std::int32_t, 3> sortedTriadPitchClasses(const ModalScale& scale,
                                                                 const ChordSpec& chord) noexcept {
    const auto normPc = [](std::int32_t midi) noexcept -> std::int32_t {
        return ((midi % 12) + 12) % 12;
    };
    std::array<std::int32_t, 3> pcs{
        normPc(chordToneMidi(scale, chord, chord.rootDegree)),
        normPc(chordToneMidi(scale, chord, chord.thirdDegree)),
        normPc(chordToneMidi(scale, chord, chord.fifthDegree)),
    };
    std::sort(pcs.begin(), pcs.end());
    return pcs;
}

struct AuthoredT3Shape {
    core::PhraseMotifTransform transform{core::PhraseMotifTransform::Identity};
    core::PhraseMotifOrigin origin{core::PhraseMotifOrigin::SectionBase};
};

[[nodiscard]] AuthoredT3Shape authoredT3Shape(std::uint32_t sectionIndex,
                                              std::uint32_t phraseIndex,
                                              std::uint32_t melodyTablePhrase) noexcept {
    if (sectionIndex == 1U) {
        return AuthoredT3Shape{
            .transform = core::PhraseMotifTransform::ContourInversion,
            .origin = (phraseIndex == 0U)
                ? core::PhraseMotifOrigin::SectionBase
                : core::PhraseMotifOrigin::PreviousWinner,
        };
    }
    switch (melodyTablePhrase) {
        case 0U:
            return {core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::SectionBase};
        case 16U:
            return {core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::RecallSectionOpening};
        case 1U:
        case 2U:
        case 3U:
        case 6U:
        case 17U:
        case 18U:
        case 19U:
        case 22U:
            return {core::PhraseMotifTransform::PassingOrnament, core::PhraseMotifOrigin::PreviousWinner};
        case 4U:
        case 20U:
            return {core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::PreviousWinner};
        case 5U:
        case 21U:
            return {core::PhraseMotifTransform::ModalTranspose, core::PhraseMotifOrigin::PreviousWinner};
        case 7U:
        case 23U:
            return {core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::SectionBase};
        default:
            return {core::PhraseMotifTransform::Identity, core::PhraseMotifOrigin::SectionBase};
    }
}

} // namespace

std::optional<core::PhraseMusicContext> buildPhraseMusicContext(const PhraseContextInput& input) {
    const auto& phrase = input.phrase;
    const auto& clock = input.clock;
    const auto& trace = input.trace;

    if (phrase.barCount != core::kPhraseBars) {
        return std::nullopt;
    }
    if (clock.internalSampleRate() != core::kSampleRate) {
        return std::nullopt;
    }

    const std::uint64_t expectedStart = clock.frameAtBar(phrase.startBar);
    const std::uint64_t expectedEnd =
        clock.frameAtBar(static_cast<std::uint64_t>(phrase.startBar) + core::kPhraseBars);
    if (phrase.startFrame != expectedStart || phrase.endFrame != expectedEnd ||
        phrase.endFrame <= phrase.startFrame) {
        return std::nullopt;
    }

    std::array<ValidatedBar, core::kPhraseBars> bars{};
    std::uint32_t phraseSixteenthCount = 0;
    std::uint32_t minSixteenths = (std::numeric_limits<std::uint32_t>::max)();
    for (std::size_t b = 0; b < core::kPhraseBars; ++b) {
        const std::uint64_t absBar = static_cast<std::uint64_t>(phrase.startBar) + b;
        const auto validated = validateBar(clock, absBar);
        if (!validated.has_value()) {
            return std::nullopt;
        }
        bars[b] = *validated;
        phraseSixteenthCount += validated->barSteps;
        minSixteenths = (std::min)(minSixteenths, validated->barSteps);
    }
    if (phraseSixteenthCount == 0U || phraseSixteenthCount > core::kMaxPhraseSixteenths) {
        return std::nullopt;
    }

    core::PhraseMusicContext ctx{};
    ctx.schemaVersion = core::kPhraseMusicContextSchemaVersion;
    ctx.sectionIndex = phrase.sectionIndex;
    ctx.phraseIndex = phrase.phraseIndex;
    ctx.globalPhraseIndex = input.globalPhraseIndex;
    ctx.startBar = phrase.startBar;
    ctx.barCount = static_cast<std::uint32_t>(core::kPhraseBars);
    ctx.barsPerSlot = static_cast<std::uint8_t>((minSixteenths >= 8U) ? 2U : 4U);
    ctx.slotCount = static_cast<std::uint8_t>(core::kPhraseBars / ctx.barsPerSlot);
    ctx.phraseSixteenthCount = phraseSixteenthCount;
    ctx.startFrame = phrase.startFrame;
    ctx.endFrame = phrase.endFrame;
    ctx.transportEpoch = input.transportEpoch;

    std::array<std::size_t, core::kPhraseBars> barGridOffsets{};
    std::size_t gridWrite = core::kLeadSixteenths;
    for (std::size_t b = 0; b < core::kPhraseBars; ++b) {
        ctx.sixteenthsPerBar[b] = bars[b].barSteps;
        ctx.barStartFrames[b] = bars[b].startFrame;
        barGridOffsets[b] = gridWrite;
        for (std::uint32_t s = 0; s < bars[b].barSteps; ++s) {
            ctx.gridSixteenthFrames[gridWrite++] = clock.frameAtBeatStep(bars[b].barBeat, s, bars[b].spb);
        }
    }
    ctx.barStartFrames[core::kPhraseBars] = phrase.endFrame;
    ctx.gridSixteenthFrames[gridWrite] = phrase.endFrame;

    std::uint32_t leadCollected = 0;
    std::uint64_t leadBar = phrase.startBar;
    while (leadBar > 0ULL && leadCollected < core::kLeadSixteenths) {
        --leadBar;
        const auto validated = validateBar(clock, leadBar);
        if (!validated.has_value()) {
            return std::nullopt;
        }
        const std::uint32_t take = (std::min)(
            validated->barSteps, static_cast<std::uint32_t>(core::kLeadSixteenths) - leadCollected);
        const std::size_t dstBase = core::kLeadSixteenths - leadCollected - take;
        const std::uint32_t stepBase = validated->barSteps - take;
        for (std::uint32_t j = 0; j < take; ++j) {
            ctx.gridSixteenthFrames[dstBase + j] =
                clock.frameAtBeatStep(validated->barBeat, stepBase + j, validated->spb);
        }
        leadCollected += take;
    }
    ctx.leadSixteenthCount = leadCollected;

    std::array<std::array<std::uint32_t, core::kMusicRoleCount>, core::kMaxPhraseSlots> pitchCount{};
    std::array<std::array<std::int32_t, core::kMusicRoleCount>, core::kMaxPhraseSlots> minMidi{};
    std::array<std::array<std::int32_t, core::kMusicRoleCount>, core::kMaxPhraseSlots> maxMidi{};
    std::array<double, core::kMusicRoleCount> velSum{};
    std::array<std::uint32_t, core::kMusicRoleCount> roleCount{};

    bool hasVettore = false;
    std::uint64_t firstVettoreFrame = 0;
    std::uint64_t firstVettoreId = 0;
    std::int32_t firstVettoreMidi = 0;
    std::uint64_t lastVettoreFrame = 0;
    std::uint64_t lastVettoreId = 0;
    std::int32_t lastVettoreMidi = 0;
    std::uint32_t vettoreValidPitchCount = 0;

    const auto saturatingIncU16 = [](std::uint16_t& counter) noexcept {
        if (counter < (std::numeric_limits<std::uint16_t>::max)()) {
            ++counter;
        }
    };

    for (const auto& intent : input.intents) {
        if (intent.sampleFrame < phrase.startFrame || intent.sampleFrame >= phrase.endFrame) {
            continue;
        }
        const auto roleIdx = static_cast<std::size_t>(intent.role);
        if (roleIdx >= core::kMusicRoleCount) {
            continue;
        }

        std::size_t bar = 0;
        while (bar + 1U < core::kPhraseBars && intent.sampleFrame >= ctx.barStartFrames[bar + 1U]) {
            ++bar;
        }

        const std::size_t barGridOffset = barGridOffsets[bar];
        std::uint32_t sixteenth = ctx.sixteenthsPerBar[bar];
        while (sixteenth > 1U && ctx.gridSixteenthFrames[barGridOffset + sixteenth - 1U] > intent.sampleFrame) {
            --sixteenth;
        }
        --sixteenth;
        ctx.sixteenthOnsetMask[roleIdx][bar] |= (std::uint32_t{1} << sixteenth);

        const std::size_t slot = bar / ctx.barsPerSlot;
        saturatingIncU16(ctx.slotRoleOnsetCount[slot][roleIdx]);
        saturatingIncU16(ctx.slotTotalOnsets[slot]);

        if (intent.role == MusicRole::Corpo && intent.lane == VoiceLane::Bass) {
            saturatingIncU16(ctx.slotBassOnsetCount[slot]);
        }
        if (intent.role == MusicRole::Corpo && intent.lane == VoiceLane::Default && intent.durationFrames == 0U) {
            for (std::size_t s2 = slot; s2 < ctx.slotCount; ++s2) {
                ctx.slotHasOpenPad[s2] = true;
            }
        }

        ++roleCount[roleIdx];
        const double vel = static_cast<double>(intent.velocity);
        if (std::isfinite(vel)) {
            velSum[roleIdx] += std::clamp(vel, 0.0, 1.0);
        }

        if (intent.pitchHz > 0.0f && std::isfinite(static_cast<double>(intent.pitchHz))) {
            const std::int32_t midi = pitchHzToMidi(intent.pitchHz);
            if (pitchCount[slot][roleIdx] == 0U) {
                minMidi[slot][roleIdx] = midi;
                maxMidi[slot][roleIdx] = midi;
            } else {
                minMidi[slot][roleIdx] = (std::min)(minMidi[slot][roleIdx], midi);
                maxMidi[slot][roleIdx] = (std::max)(maxMidi[slot][roleIdx], midi);
            }
            ++pitchCount[slot][roleIdx];

            if (intent.role == MusicRole::Vettore) {
                ++vettoreValidPitchCount;
                const bool earlier = !hasVettore ||
                    (intent.sampleFrame < firstVettoreFrame) ||
                    (intent.sampleFrame == firstVettoreFrame && intent.eventId < firstVettoreId);
                if (earlier) {
                    firstVettoreFrame = intent.sampleFrame;
                    firstVettoreId = intent.eventId;
                    firstVettoreMidi = midi;
                }
                const bool notEarlierThanLast = !hasVettore ||
                    (intent.sampleFrame > lastVettoreFrame) ||
                    (intent.sampleFrame == lastVettoreFrame && intent.eventId >= lastVettoreId);
                if (notEarlierThanLast) {
                    lastVettoreFrame = intent.sampleFrame;
                    lastVettoreId = intent.eventId;
                    lastVettoreMidi = midi;
                }
                hasVettore = true;
            }
        }
    }

    for (std::size_t s = 0; s < ctx.slotCount; ++s) {
        for (std::size_t r = 0; r < core::kMusicRoleCount; ++r) {
            if (pitchCount[s][r] >= 2U) {
                const std::int32_t span = maxMidi[s][r] - minMidi[s][r];
                ctx.slotPitchSpanSemitones[s][r] = static_cast<std::uint8_t>(std::clamp(span, 0, 255));
            }
        }
    }

    for (std::size_t r = 0; r < core::kMusicRoleCount; ++r) {
        if (roleCount[r] > 0U) {
            const double meanMilli = (velSum[r] / static_cast<double>(roleCount[r])) * 1000.0;
            ctx.roleMeanVelocityMilli[r] =
                static_cast<std::uint16_t>(std::clamp<long>(std::lround(meanMilli), 0L, 1000L));
        }
    }

    std::array<std::int32_t, 3> prevTriad{};
    if (input.previousPhrase != nullptr) {
        prevTriad = sortedTriadPitchClasses(input.previousPhrase->scale, input.previousPhrase->chords[3]);
    }
    for (std::size_t b = 0; b < core::kPhraseBars; ++b) {
        const std::array<std::int32_t, 3> curTriad = sortedTriadPitchClasses(phrase.scale, phrase.chords[b]);
        if (b > 0U || input.previousPhrase != nullptr) {
            if (curTriad != prevTriad) {
                const std::size_t slot = b / ctx.barsPerSlot;
                ++ctx.slotChordChanges[slot];
            }
        }
        prevTriad = curTriad;
    }

    ctx.bassMode = static_cast<core::PhraseBassMode>(phrase.bassMode);
    ctx.isFirstPhraseWithTrama = input.isFirstPhraseWithTrama;

    std::int32_t targetTensionMilli = std::clamp(trace.targetTensionMilli, 0, 1000);
    if (targetTensionMilli == 0 && std::isfinite(static_cast<double>(phrase.targetTension)) &&
        phrase.targetTension >= 0.0f && phrase.targetTension <= 1.0f) {
        targetTensionMilli =
            static_cast<std::int32_t>(std::lround(static_cast<double>(phrase.targetTension) * 1000.0));
    }
    ctx.targetTensionMilli = targetTensionMilli;
    ctx.displacementSixteenths = (phrase.metricState == MetricState::Spostato) ? phrase.pulsoDisplacementSteps : 0;

    ctx.cadenceGoal = static_cast<core::PhraseCadenceGoal>(phrase.cadenceGoal);
    ctx.metricState = static_cast<core::PhraseMetricState>(phrase.metricState);

    if (trace.melodySource == static_cast<std::uint8_t>(MelodySource::AuthoredT3)) {
        // NT-14: never read trace.winningTransformKind, winningTransformParam, winningCandidateId, or winningMotif.
        ctx.rootMotifId = phrase.baseMotifId;
        const std::uint32_t tableId = (phrase.melodyTablePhrase == 16U) ? 0U : phrase.melodyTablePhrase;
        ctx.winningMotifId = 0x54330000U + tableId;
        const AuthoredT3Shape shape =
            authoredT3Shape(phrase.sectionIndex, phrase.phraseIndex, phrase.melodyTablePhrase);
        ctx.effectiveMotifTransform = shape.transform;
        ctx.motifOrigin = shape.origin;
        ctx.recallSectionIndex = 0U;
    } else {
        ctx.rootMotifId = (trace.baseMotifId != 0U) ? trace.baseMotifId : phrase.baseMotifId;
        ctx.winningMotifId = trace.winningMotif.motifId;
        ctx.motifOrigin =
            trace.lineageReset
                ? core::PhraseMotifOrigin::SectionBase
                : (static_cast<std::uint8_t>(phrase.motifSource) <=
                           static_cast<std::uint8_t>(MotifSource::RecallSectionOpening)
                       ? static_cast<core::PhraseMotifOrigin>(phrase.motifSource)
                       : core::PhraseMotifOrigin::SectionBase);
        ctx.recallSectionIndex =
            (ctx.motifOrigin == core::PhraseMotifOrigin::RecallSectionOpening) ? phrase.recallSection : 0U;
        ctx.effectiveMotifTransform =
            (static_cast<std::size_t>(trace.winningTransformKind) < kMotifTransformKindCount)
                ? static_cast<core::PhraseMotifTransform>(trace.winningTransformKind)
                : core::PhraseMotifTransform::Identity;
    }

    if (vettoreValidPitchCount >= 2U) {
        if (lastVettoreMidi > firstVettoreMidi) {
            ctx.motifContourSign = 1;
        } else if (lastVettoreMidi < firstVettoreMidi) {
            ctx.motifContourSign = -1;
        } else {
            ctx.motifContourSign = 0;
        }
    } else {
        ctx.motifContourSign = 0;
    }

    ctx.isFallbackPhrase = (trace.fallbackKind == FallbackKind::SilentRecovery);
    ctx.isPulsoMasked = phrase.maskPulso;
    ctx.nextPhraseHasMusicalRest =
        (input.nextPhrase != nullptr) &&
        (input.nextPhrase->maskPulso || input.nextPhrase->cadenceGoal == CadenceGoal::ModalResolution);

    return ctx;
}

} // namespace cymatica::audio
