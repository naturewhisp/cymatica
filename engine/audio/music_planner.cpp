#include "music_planner.h"
#include "unsigned_math.h"

#include <algorithm>
#include <cmath>

namespace cymatica::audio {

namespace {

inline std::int32_t floorDiv(std::int32_t a, std::int32_t b) noexcept {
    std::int32_t res = a / b;
    std::int32_t rem = a % b;
    if (rem != 0 && ((a < 0) ^ (b < 0))) {
        --res;
    }
    return res;
}

inline std::int32_t floorMod(std::int32_t a, std::int32_t b) noexcept {
    return a - floorDiv(a, b) * b;
}

inline bool isTonicTriadDegree(std::int32_t degree) noexcept {
    const std::int32_t m = floorMod(degree, 7);
    return m == 0 || m == 2 || m == 4;
}

inline std::int32_t absI32(std::int32_t v) noexcept {
    return v < 0 ? -v : v;
}

// Canonical candidate event order (sampleFrame, role, midiNote, durationFrames) (INC3-R05)
inline bool canonicalEventLess(const CandidateEvent& a, const CandidateEvent& b) noexcept {
    if (a.sampleFrame != b.sampleFrame) return a.sampleFrame < b.sampleFrame;
    if (a.role != b.role) return static_cast<std::uint8_t>(a.role) < static_cast<std::uint8_t>(b.role);
    if (a.midiNote != b.midiNote) return a.midiNote < b.midiNote;
    if (a.durationFrames != b.durationFrames) return a.durationFrames < b.durationFrames;
    return a.isOpenPad < b.isOpenPad;
}

// Absolute beat index at the start of `bar`, mirroring MusicClock::frameAtBar() segment selection.
struct BarAnchor {
    std::uint64_t beat{0};
    TempoMap tempoMap{};
};

BarAnchor beatAtBar(const MusicClock& clock, std::uint64_t bar) noexcept {
    std::size_t segIdx = 0;
    for (std::size_t i = 1; i < clock.segmentCount(); ++i) {
        if (clock.segment(i).startBar <= bar) {
            segIdx = i;
        } else {
            break;
        }
    }
    while (segIdx > 0 && clock.segment(segIdx).startBar == bar && clock.segment(segIdx).beatOffsetInBar != 0) {
        --segIdx;
    }
    const auto& seg = clock.segment(segIdx);
    const std::uint64_t beatsPerBar = seg.tempoMap.beatsPerBar;
    const std::uint64_t deltaBars = (bar >= seg.startBar) ? (bar - seg.startBar) : 0;
    const std::uint64_t beatsToNextBar = (seg.beatOffsetInBar == 0) ? 0 : (beatsPerBar - seg.beatOffsetInBar);
    const std::uint64_t remainingBars = (deltaBars == 0) ? 0 : (deltaBars - (seg.beatOffsetInBar == 0 ? 0 : 1));
    const std::uint64_t deltaBeats = (deltaBars == 0)
        ? 0
        : core::saturatingAdd(beatsToNextBar, core::saturatingMul(remainingBars, beatsPerBar));
    return BarAnchor{.beat = core::saturatingAdd(seg.startBeat, deltaBeats), .tempoMap = seg.tempoMap};
}

// Deterministic quantization of the plan's float tension target into integer milli-units (plan boundary,
// outside the score path). Returns nullopt for non-finite or out-of-range input.
std::optional<std::int32_t> quantizeTensionMilli(float tension) noexcept {
    if (!std::isfinite(tension) || tension < 0.0f || tension > 1.0f) return std::nullopt;
    return static_cast<std::int32_t>(std::lround(static_cast<double>(tension) * 1000.0));
}

constexpr std::uint8_t kFallbackCandidateIndexBase = 0xF0;

std::uint64_t packCandidateId(std::uint32_t section, std::uint32_t phrase, std::uint8_t index) noexcept {
    // section: bits 40..63 (24 bits), phrase: bits 8..39 (full 32 bits), index: bits 0..7
    return ((static_cast<std::uint64_t>(section) & 0xFFFFFFULL) << 40) |
           (static_cast<std::uint64_t>(phrase) << 8) |
           static_cast<std::uint64_t>(index);
}

} // namespace

// --- 1. Modal Scales & Pitch Calculations ---

std::int32_t degreeToMidiNote(const ModalScale& scale, std::int32_t scaleDegree, std::int8_t chromaticOffset) noexcept {
    const std::int32_t oct = floorDiv(scaleDegree, 7);
    const auto deg = static_cast<std::uint8_t>(floorMod(scaleDegree, 7));
    const std::int32_t interval = modeInterval(scale.mode, deg);
    return scale.rootMidiNote + oct * 12 + interval + chromaticOffset;
}

float midiNoteToPitchHz(std::int32_t midiNote) noexcept {
    const float clampedMidi = std::clamp(static_cast<float>(midiNote), 0.0f, 127.0f);
    const float hz = 440.0f * std::pow(2.0f, (clampedMidi - 69.0f) / 12.0f);
    return std::clamp(hz, 20.0f, 16000.0f);
}

float degreeToPitchHz(const ModalScale& scale, std::int32_t scaleDegree, std::int8_t chromaticOffset) noexcept {
    return midiNoteToPitchHz(degreeToMidiNote(scale, scaleDegree, chromaticOffset));
}


// --- 2. Symbolic Motif & Pure Transformations (INC3-R06) ---

Motif applyModalTranspose(const Motif& in, std::int16_t degreeDelta) noexcept {
    Motif out = in;
    out.parentMotifId = in.motifId;

    for (std::size_t i = 0; i < out.noteCount; ++i) {
        std::int16_t newDegree = static_cast<std::int16_t>(out.notes[i].scaleDegree + degreeDelta);
        // Register bounding per role: keep in typical modal range [-7, 14] by octave wrapping if exceeded
        if (newDegree > 14) {
            newDegree = static_cast<std::int16_t>(newDegree - 7);
        } else if (newDegree < -7) {
            newDegree = static_cast<std::int16_t>(newDegree + 7);
        }
        out.notes[i].scaleDegree = newDegree;
    }
    return out;
}

Motif applyContourInversion(const Motif& in, std::int16_t pivotDegree) noexcept {
    Motif out = in;
    out.parentMotifId = in.motifId;

    for (std::size_t i = 0; i < out.noteCount; ++i) {
        const std::int16_t invDegree = static_cast<std::int16_t>(2 * pivotDegree - out.notes[i].scaleDegree);
        out.notes[i].scaleDegree = invDegree;
        if (out.notes[i].isAnchor) {
            // Anchor preservation: ensure landing on chord tone (octave root, 3rd, or 5th)
            const auto mDeg = static_cast<std::uint8_t>(floorMod(invDegree, 7));
            if (mDeg != 0 && mDeg != 2 && mDeg != 4) {
                // Snap to nearest diatonic triad member (0, 2, or 4)
                if (mDeg == 1) out.notes[i].scaleDegree = static_cast<std::int16_t>(invDegree - 1);
                else if (mDeg == 3) out.notes[i].scaleDegree = static_cast<std::int16_t>(invDegree - 1);
                else if (mDeg == 5) out.notes[i].scaleDegree = static_cast<std::int16_t>(invDegree - 1);
                else if (mDeg == 6) out.notes[i].scaleDegree = static_cast<std::int16_t>(invDegree + 1);
            }
        }
    }
    return out;
}

Motif applyEuclideanRhythmVariation(const Motif& in, std::uint32_t pulses, std::int32_t rotation) noexcept {
    Motif out = in;
    out.parentMotifId = in.motifId;

    const std::uint32_t steps = (in.lengthSteps > 0 && in.lengthSteps <= 32) ? in.lengthSteps : 16u;
    const auto rhythm = core::euclideanRhythm(steps, pulses, rotation);

    std::uint8_t activeOnsets[32]{};
    std::uint8_t onsetCount = 0;
    for (std::uint8_t s = 0; s < steps; ++s) {
        if (rhythm[s]) {
            activeOnsets[onsetCount++] = s;
        }
    }

    if (onsetCount == 0) return out;

    const std::uint8_t count = std::min(in.noteCount, onsetCount);
    for (std::uint8_t i = 0; i < count; ++i) {
        out.notes[i].stepOffset = activeOnsets[i];
        const std::uint8_t nextOnset = (i + 1 < count) ? activeOnsets[i + 1] : static_cast<std::uint8_t>(steps);
        out.notes[i].durationSteps = (nextOnset > activeOnsets[i]) ? static_cast<std::uint8_t>(nextOnset - activeOnsets[i]) : 1u;
    }
    out.noteCount = count;
    return out;
}

Motif applyReorchestration(const Motif& in, MusicRole newRole, std::int8_t octaveDelta) noexcept {
    Motif out = in;
    out.parentMotifId = in.motifId;
    out.targetRole = newRole;
    out.registerOctaveOffset = static_cast<std::int8_t>(out.registerOctaveOffset + octaveDelta);
    return out;
}

Motif applyChromaticAlteration(const Motif& in, std::uint8_t noteIdx, std::int8_t semitoneDelta) noexcept {
    Motif out = in;
    out.parentMotifId = in.motifId;

    if (noteIdx < out.noteCount && !out.notes[noteIdx].isAnchor) {
        const std::int8_t cur = out.notes[noteIdx].chromaticOffset;
        out.notes[noteIdx].chromaticOffset = static_cast<std::int8_t>(std::clamp(cur + semitoneDelta, -1, 1));
    }
    return out;
}

// Contract point 5b (D-M2-46): the first note at or after `noteIndex` (cyclically) lasting at least 2 steps is split
// in two halves; the second becomes a passing tone one degree towards the next note (the first note for the last
// one), or an upper neighbour when the two notes are less than 2 degrees apart. Unchanged when no note qualifies or
// the motif already has kMaxChainMotifNotes notes.
Motif applyPassingOrnament(const Motif& in, std::uint8_t noteIndex) noexcept {
    Motif out = in;
    out.parentMotifId = in.motifId;
    const std::size_t n = in.noteCount;
    if (n == 0 || n >= kMaxChainMotifNotes || n >= kMaxMotifNotes) return out;
    std::size_t chosen = n;
    for (std::size_t off = 0; off < n && chosen == n; ++off) {
        const std::size_t i = (noteIndex + off) % n;
        if (in.notes[i].durationSteps >= 2) chosen = i;
    }
    if (chosen == n) return out;
    const MotifNote& cur = in.notes[chosen];
    const MotifNote& next = in.notes[(chosen + 1) % n];
    const int diff = next.scaleDegree - cur.scaleDegree;
    const int passing = (diff >= 2) ? cur.scaleDegree + 1 : (diff <= -2) ? cur.scaleDegree - 1 : cur.scaleDegree + 1;
    const auto d1 = static_cast<std::uint8_t>(cur.durationSteps / 2);
    const auto d2 = static_cast<std::uint8_t>(cur.durationSteps - d1);
    for (std::size_t k = n; k > chosen + 1; --k) out.notes[k] = in.notes[k - 1];
    out.notes[chosen].durationSteps = d1;
    out.notes[chosen + 1] = MotifNote{.scaleDegree = static_cast<std::int16_t>(passing), .chromaticOffset = 0,
                                      .stepOffset = static_cast<std::uint8_t>(cur.stepOffset + d1), .durationSteps = d2,
                                      .velocity = cur.velocity, .isAnchor = false};
    out.noteCount = static_cast<std::uint8_t>(n + 1);
    return out;
}

// Contract point 5b (D-M2-46): the last non-anchor note with index > 0 is dropped and the previous note lasts until
// its end (liquidation). Unchanged with 2 notes or fewer, or when no note can be dropped.
Motif applyLiquidation(const Motif& in) noexcept {
    Motif out = in;
    out.parentMotifId = in.motifId;
    const std::size_t n = in.noteCount;
    if (n <= 2) return out;
    std::size_t j = 0;
    for (std::size_t k = n - 1; k > 0; --k) {
        if (!in.notes[k].isAnchor) { j = k; break; }
    }
    if (j == 0) return out;
    const auto end = static_cast<std::uint32_t>(in.notes[j].stepOffset) + in.notes[j].durationSteps;
    out.notes[j - 1].durationSteps = static_cast<std::uint8_t>(end - in.notes[j - 1].stepOffset);
    for (std::size_t k = j; k + 1 < n; ++k) out.notes[k] = in.notes[k + 1];
    out.notes[n - 1] = MotifNote{};
    out.noteCount = static_cast<std::uint8_t>(n - 1);
    return out;
}

std::uint32_t deriveTransformedMotifId(std::uint32_t baseMotifId, MotifTransformKind kind,
                                       std::uint32_t variantIndex) noexcept {
    if (kind == MotifTransformKind::Identity) return baseMotifId;
    // base * 100 + kind * 10 + variant: distinct per (kind, variant) and human readable in traces.
    const std::uint64_t id = static_cast<std::uint64_t>(baseMotifId) * 100ULL +
                             static_cast<std::uint64_t>(kind) * 10ULL +
                             static_cast<std::uint64_t>(variantIndex % 10u);
    return static_cast<std::uint32_t>(id & 0xFFFFFFFFULL);
}

bool verifyContourPreserved(const Motif& original, const Motif& transposed) noexcept {
    if (original.noteCount != transposed.noteCount || original.noteCount < 2) {
        return original.noteCount == transposed.noteCount;
    }
    for (std::size_t i = 0; i < original.noteCount - 1; ++i) {
        const int diffOrig = original.notes[i + 1].scaleDegree - original.notes[i].scaleDegree;
        const int diffTrans = transposed.notes[i + 1].scaleDegree - transposed.notes[i].scaleDegree;
        if (diffOrig != diffTrans) return false;
    }
    return true;
}

bool verifyInversionSymmetric(const Motif& original, const Motif& inverted, std::int16_t pivot) noexcept {
    if (original.noteCount != inverted.noteCount) return false;
    for (std::size_t i = 0; i < original.noteCount; ++i) {
        if (!original.notes[i].isAnchor) {
            const int expected = 2 * pivot - original.notes[i].scaleDegree;
            if (inverted.notes[i].scaleDegree != expected) return false;
        }
    }
    return true;
}

bool verifyMotifTransformInvariants(const Motif& base, const Motif& t,
                                    MotifTransformKind kind, std::int16_t param) noexcept {
    const std::size_t growth = (kind == MotifTransformKind::PassingOrnament) ? 1 : 0;
    if (t.noteCount > base.noteCount + growth || t.noteCount > kMaxMotifNotes || t.lengthSteps != base.lengthSteps) {
        return false;
    }
    const auto sameRhythm = [&](std::size_t i) {
        return t.notes[i].stepOffset == base.notes[i].stepOffset &&
               t.notes[i].durationSteps == base.notes[i].durationSteps &&
               t.notes[i].isAnchor == base.notes[i].isAnchor;
    };
    switch (kind) {
        case MotifTransformKind::Identity:
            if (t.noteCount != base.noteCount || t.registerOctaveOffset != base.registerOctaveOffset) return false;
            for (std::size_t i = 0; i < t.noteCount; ++i) {
                if (!(t.notes[i] == base.notes[i])) return false;
            }
            return true;
        case MotifTransformKind::ModalTranspose:
            if (!verifyContourPreserved(base, t)) return false;
            for (std::size_t i = 0; i < t.noteCount; ++i) {
                if (!sameRhythm(i) || t.notes[i].chromaticOffset != base.notes[i].chromaticOffset) return false;
                const int shift = t.notes[i].scaleDegree - base.notes[i].scaleDegree;
                if (shift != param && shift != param - 7 && shift != param + 7) return false;
            }
            return true;
        case MotifTransformKind::ContourInversion:
            if (!verifyInversionSymmetric(base, t, param)) return false;
            for (std::size_t i = 0; i < t.noteCount; ++i) {
                if (!sameRhythm(i)) return false;
                if (t.notes[i].isAnchor && !isTonicTriadDegree(t.notes[i].scaleDegree)) return false;
            }
            return true;
        case MotifTransformKind::EuclideanRhythmVariation: {
            if (t.noteCount == 0) return false;
            int prevOnset = -1;
            for (std::size_t i = 0; i < t.noteCount; ++i) {
                const auto& n = t.notes[i];
                if (n.scaleDegree != base.notes[i].scaleDegree || n.chromaticOffset != base.notes[i].chromaticOffset ||
                    n.isAnchor != base.notes[i].isAnchor) {
                    return false;
                }
                if (static_cast<int>(n.stepOffset) <= prevOnset || n.durationSteps == 0 ||
                    static_cast<std::uint32_t>(n.stepOffset) + n.durationSteps > t.lengthSteps) {
                    return false;
                }
                prevOnset = n.stepOffset;
            }
            return true;
        }
        case MotifTransformKind::ChromaticAlteration: {
            if (t.noteCount != base.noteCount) return false;
            std::uint32_t altered = 0;
            for (std::size_t i = 0; i < t.noteCount; ++i) {
                if (!sameRhythm(i) || t.notes[i].scaleDegree != base.notes[i].scaleDegree) return false;
                if (t.notes[i].chromaticOffset != base.notes[i].chromaticOffset) {
                    if (t.notes[i].isAnchor || absI32(t.notes[i].chromaticOffset) > 1) return false;
                    ++altered;
                }
            }
            return altered <= 1;
        }
        case MotifTransformKind::OctaveShift:
        case MotifTransformKind::Reorchestrate:
            if (t.noteCount != base.noteCount) return false;
            if (t.registerOctaveOffset != base.registerOctaveOffset + param) return false;
            for (std::size_t i = 0; i < t.noteCount; ++i) {
                if (!(t.notes[i] == base.notes[i])) return false;
            }
            return true;
        case MotifTransformKind::PassingOrnament: {
            if (t.registerOctaveOffset != base.registerOctaveOffset) return false;
            if (t.noteCount == base.noteCount) { // unchanged: no qualifying note or full motif
                for (std::size_t i = 0; i < t.noteCount; ++i) if (!(t.notes[i] == base.notes[i])) return false;
                return true;
            }
            std::size_t i = 0;
            while (i < base.noteCount && t.notes[i] == base.notes[i]) ++i;
            if (i >= base.noteCount) return false;
            const MotifNote& b = base.notes[i];
            const MotifNote& a = t.notes[i];
            const MotifNote& p = t.notes[i + 1];
            if (a.scaleDegree != b.scaleDegree || a.chromaticOffset != b.chromaticOffset || a.stepOffset != b.stepOffset ||
                a.isAnchor != b.isAnchor || a.durationSteps == 0 || p.durationSteps == 0 ||
                a.durationSteps + p.durationSteps != b.durationSteps || p.stepOffset != a.stepOffset + a.durationSteps ||
                p.isAnchor || p.chromaticOffset != 0 || absI32(p.scaleDegree - b.scaleDegree) != 1) {
                return false;
            }
            for (std::size_t k = i + 1; k < base.noteCount; ++k) if (!(t.notes[k + 1] == base.notes[k])) return false;
            return true;
        }
        case MotifTransformKind::Liquidation: {
            if (t.registerOctaveOffset != base.registerOctaveOffset) return false;
            if (t.noteCount == base.noteCount) {
                for (std::size_t i = 0; i < t.noteCount; ++i) if (!(t.notes[i] == base.notes[i])) return false;
                return true;
            }
            if (t.noteCount + 1 != base.noteCount || t.noteCount < 2) return false;
            std::size_t j = 0;
            while (j < t.noteCount && t.notes[j] == base.notes[j]) ++j;
            // t.notes[j] is the previous note extended over the dropped base.notes[j + 1]
            if (j >= t.noteCount || j + 1 >= base.noteCount || base.notes[j + 1].isAnchor) return false;
            const MotifNote& a = t.notes[j];
            const MotifNote& b = base.notes[j];
            const auto end = static_cast<std::uint32_t>(base.notes[j + 1].stepOffset) + base.notes[j + 1].durationSteps;
            if (a.scaleDegree != b.scaleDegree || a.chromaticOffset != b.chromaticOffset || a.stepOffset != b.stepOffset ||
                a.isAnchor != b.isAnchor || static_cast<std::uint32_t>(a.stepOffset) + a.durationSteps != end) {
                return false;
            }
            for (std::size_t k = j + 1; k < t.noteCount; ++k) if (!(t.notes[k] == base.notes[k + 1])) return false;
            return true;
        }
    }
    return false;
}


// --- 3. Harmony & Triad Voicing (INC3-R02) ---

TriadVoicing voiceTriad(const ChordSpec& chord, std::optional<std::int16_t> prevCorpoHarmonyDegree) noexcept {
    TriadVoicing v{};
    // Voice 0 in Corpo takes root in bass (octave -1)
    v.corpoBassDegree = static_cast<std::int16_t>(chord.rootDegree - 7);

    // Voice 1 in Corpo: minimal voice-leading leap from previous harmony degree
    if (prevCorpoHarmonyDegree.has_value()) {
        const int distFifth = std::abs(chord.fifthDegree - *prevCorpoHarmonyDegree);
        const int distThird = std::abs(chord.thirdDegree - *prevCorpoHarmonyDegree);
        if (distThird < distFifth) {
            v.corpoHarmonyDegree = chord.thirdDegree;
            v.upperColorDegree = chord.fifthDegree;
            v.isThirdInCorpo = true;
        } else {
            v.corpoHarmonyDegree = chord.fifthDegree;
            v.upperColorDegree = chord.thirdDegree;
            v.isThirdInCorpo = false;
        }
    } else {
        // Default to root + fifth in Corpo, third to upper role
        v.corpoHarmonyDegree = chord.fifthDegree;
        v.upperColorDegree = chord.thirdDegree;
        v.isThirdInCorpo = false;
    }
    return v;
}

std::int32_t chordToneMidi(const ModalScale& scale, const ChordSpec& chord, std::int32_t degree) noexcept {
    const bool isThird = (((degree - chord.thirdDegree) % 7) + 7) % 7 == 0;
    return degreeToMidiNote(scale, degree, isThird ? chord.thirdChromaticOffset : static_cast<std::int8_t>(0));
}

std::int32_t naturalThirdPitchClass(const ModalScale& scale, const ChordSpec& chord) noexcept {
    if (chord.thirdChromaticOffset == 0) return -1;
    return ((degreeToMidiNote(scale, chord.thirdDegree) % 12) + 12) % 12;
}


// --- 4. Simulated Voice Tracker (Cross-Phrase State Tracking, INC3-R02) ---

void SimulatedVoiceTracker::updateAtFrame(std::uint64_t frame) noexcept {
    lastUpdatedFrame_ = std::max(lastUpdatedFrame_, frame);
    for (auto& s : slots_) {
        if (!s.active) continue;
        if (!s.inRelease && s.noteOffFrame > 0 && s.noteOffFrame <= frame) {
            s.inRelease = true;
            s.expireFrame = core::saturatingAdd(s.noteOffFrame, kReleaseTailFrames);
        }
        if (s.inRelease && s.expireFrame <= frame) {
            s.active = false;
            s.inRelease = false;
        }
    }
}

std::uint32_t SimulatedVoiceTracker::activeCountForRole(MusicRole role, std::uint64_t frame) const noexcept {
    const auto rIdx = static_cast<std::size_t>(role);
    if (rIdx >= 4) return 0;
    std::uint32_t count = 0;
    for (std::size_t i = rIdx * kSlotsPerRole; i < (rIdx + 1) * kSlotsPerRole; ++i) {
        const auto& s = slots_[i];
        if (s.active && !s.inRelease && (s.noteOffFrame == 0 || s.noteOffFrame > frame)) ++count;
    }
    return count;
}

int SimulatedVoiceTracker::simulateNoteOn(MusicRole role, std::uint64_t eventId, std::uint64_t sampleFrame,
                                        std::uint32_t durationFrames, float pitchHz, bool& wasStolen) noexcept {
    const auto rIdx = static_cast<std::size_t>(role);
    wasStolen = false;
    if (rIdx >= 4) {
        return -1;
    }
    updateAtFrame(sampleFrame);

    const std::size_t s0 = rIdx * kSlotsPerRole;
    // D-M2-57: Pulso has slot 0 only, as in the VoiceAllocator; the bass slot is reserved and never contended, so the
    // tracker does not simulate it (the bass line never takes or loses a voice of another role)
    const std::size_t s1 = (role == MusicRole::Pulso) ? s0 : s0 + 1;
    const SimulatedVoiceSlot fresh{
        .active = true,
        .role = role,
        .eventId = eventId,
        .startFrame = sampleFrame,
        .noteOffFrame = (durationFrames > 0) ? core::saturatingAdd(sampleFrame, static_cast<std::uint64_t>(durationFrames)) : 0ULL,
        .expireFrame = 0,
        .pitchHz = pitchHz,
        .inRelease = false
    };

    // Rule 0: pick idle slot (slot 0 before 1)
    if (!slots_[s0].active) {
        slots_[s0] = fresh;
        return static_cast<int>(s0);
    }
    if (!slots_[s1].active) {
        slots_[s1] = fresh;
        return static_cast<int>(s1);
    }

    // Rule 1: steal among slots in release (amplitude unknown in simulation: oldest startFrame, then slot index)
    if (slots_[s0].inRelease || slots_[s1].inRelease) {
        std::size_t victim = slots_[s0].inRelease ? s0 : s1;
        if (slots_[s0].inRelease && slots_[s1].inRelease) {
            victim = (slots_[s0].startFrame <= slots_[s1].startFrame) ? s0 : s1;
        }
        slots_[victim] = fresh;
        wasStolen = true;
        return static_cast<int>(victim);
    }

    // Rule 2: both held -> steal oldest startFrame (slot 0 on ties)
    const std::size_t victim = (slots_[s0].startFrame <= slots_[s1].startFrame) ? s0 : s1;
    slots_[victim] = fresh;
    wasStolen = true;
    ++heldVoiceSteals_;
    return static_cast<int>(victim);
}

void SimulatedVoiceTracker::simulateNoteOff(MusicRole role, std::uint64_t eventId, std::uint64_t sampleFrame) noexcept {
    const auto rIdx = static_cast<std::size_t>(role);
    if (rIdx >= 4) return;
    for (std::size_t i = rIdx * kSlotsPerRole; i < (rIdx + 1) * kSlotsPerRole; ++i) {
        auto& s = slots_[i];
        if (s.active && !s.inRelease && s.eventId == eventId) {
            s.noteOffFrame = sampleFrame;
            // Only transition to inRelease if the sampleFrame has already arrived (INC4-R03)
            if (sampleFrame <= lastUpdatedFrame_) {
                s.inRelease = true;
                s.expireFrame = core::saturatingAdd(sampleFrame, kReleaseTailFrames);
            }
        }
    }
}

void SimulatedVoiceTracker::reset() noexcept {
    slots_.fill(SimulatedVoiceSlot{});
    heldVoiceSteals_ = 0;
    lastUpdatedFrame_ = 0;
}


// --- 5. MusicPlanner Implementation ---

// Bar/step grid of one phrase, derived exclusively from the planning MusicClock.
struct MusicPlanner::PhraseGrid {
    const MusicClock* clock{nullptr};
    HardConstraintViolation violation{HardConstraintViolation::StructuralInvariantViolation};
    std::uint32_t barCount{0};
    std::array<std::uint64_t, kMaxPhraseBars> barBeat{};
    std::array<std::uint32_t, kMaxPhraseBars> stepsPerBeat{};
    std::array<std::uint32_t, kMaxPhraseBars> stepsPerBar{};
    std::array<std::uint64_t, kMaxPhraseBars + 1> barFrame{};

    [[nodiscard]] bool valid() const noexcept { return violation == HardConstraintViolation::None; }

    // Frame of grid step `s` of bar `b` (s may equal stepsPerBar[b] = next bar start)
    [[nodiscard]] std::uint64_t stepFrame(std::uint32_t b, std::uint32_t s) const noexcept {
        return clock->frameAtBeatStep(barBeat[b], s, stepsPerBeat[b]);
    }
    // Frame of the midpoint of step `s` of bar `b` (exact half-step grid)
    [[nodiscard]] std::uint64_t halfStepFrame(std::uint32_t b, std::uint32_t s) const noexcept {
        return clock->frameAtBeatStep(barBeat[b], 2ULL * s + 1ULL, 2U * stepsPerBeat[b]);
    }
};

namespace {

void buildGrid(const PhrasePlan& phrase, const MusicClock& clock, std::uint32_t sampleRate,
               std::uint64_t& outStartCheck, std::uint64_t& outEndCheck, bool& ok,
               std::array<std::uint64_t, kMaxPhraseBars>& barBeat,
               std::array<std::uint32_t, kMaxPhraseBars>& stepsPerBeat,
               std::array<std::uint32_t, kMaxPhraseBars>& stepsPerBar,
               std::array<std::uint64_t, kMaxPhraseBars + 1>& barFrame) noexcept {
    ok = false;
    if (clock.internalSampleRate() != sampleRate) return;
    if (phrase.barCount == 0 || phrase.barCount > kMaxPhraseBars) return;
    outStartCheck = clock.frameAtBar(phrase.startBar);
    outEndCheck = clock.frameAtBar(static_cast<std::uint64_t>(phrase.startBar) + phrase.barCount);
    if (phrase.startFrame != outStartCheck || phrase.endFrame != outEndCheck || phrase.endFrame <= phrase.startFrame) {
        return;
    }
    for (std::uint32_t b = 0; b < phrase.barCount; ++b) {
        const std::uint64_t bar = static_cast<std::uint64_t>(phrase.startBar) + b;
        const BarAnchor anchor = beatAtBar(clock, bar);
        const std::uint64_t spb = anchor.tempoMap.subdivisionsPerBeat;
        const std::uint64_t steps = spb * anchor.tempoMap.beatsPerBar;
        if (spb == 0 || steps == 0 || steps > kMaxStepsPerBar) return;
        barBeat[b] = anchor.beat;
        stepsPerBeat[b] = static_cast<std::uint32_t>(spb);
        stepsPerBar[b] = static_cast<std::uint32_t>(steps);
        barFrame[b] = clock.frameAtBar(bar);
        // Grid closure: beat anchor and the step grid must coincide with the clock's bar boundaries
        if (clock.frameAtBeat(anchor.beat) != barFrame[b]) return;
        if (clock.frameAtBeatStep(anchor.beat, steps, static_cast<std::uint32_t>(spb)) != clock.frameAtBar(bar + 1)) return;
    }
    barFrame[phrase.barCount] = outEndCheck;
    ok = true;
}

} // namespace

MusicPlanner::MusicPlanner(const MusicPlannerConfig& config) noexcept
    : config_(config) {
    if (config_.candidateCount < kMinCandidates) config_.candidateCount = static_cast<std::uint32_t>(kMinCandidates);
    if (config_.candidateCount > kMaxCandidates) config_.candidateCount = static_cast<std::uint32_t>(kMaxCandidates);
    if (config_.simulationHz == 0) config_.simulationHz = core::FixedStepConfig{}.simulationHz;
    formPlan_ = makeFixtureM24V1Form();
}

void MusicPlanner::setFormPlan(const FormPlan& form) noexcept {
    formPlan_ = form;
}

void MusicPlanner::reset(std::uint64_t newSeed) noexcept {
    if (newSeed != 0) {
        config_.runSeed = newSeed;
    }
    nextEventId_ = 1;
    bassPairs_.fill(std::nullopt);
    nextBassEventId_ = kBassEventIdBase;
    totalFallbacks_ = 0;
    traces_.clear();
    plannedNoteOffs_.clear();
    voiceTracker_.reset();
    lastCorpoVoicing_.reset();
    lastPatterns_.reset();
    heldCorpoUpperMidi_ = -1;
    heldCorpoPad_.fill(-1);
    heldCorpoUntilFrame_ = 0;
    lastWinnerMotif_.reset();
    lastWinnerTrace_ = -1;
    sectionOpeningMotif_.fill(std::nullopt);
    sectionOpeningTrace_.fill(-1);
}

MusicPlanner::PlannerCheckpoint MusicPlanner::createCheckpoint() const noexcept {
    return PlannerCheckpoint{
        .voiceTracker = voiceTracker_,
        .lastCorpoVoicing = lastCorpoVoicing_,
        .lastPatterns = lastPatterns_,
        .heldCorpoUpperMidi = heldCorpoUpperMidi_,
        .heldCorpoPad = heldCorpoPad_,
        .heldCorpoUntilFrame = heldCorpoUntilFrame_,
        .lastWinnerMotif = lastWinnerMotif_,
        .lastWinnerTrace = lastWinnerTrace_,
        .sectionOpeningMotif = sectionOpeningMotif_,
        .sectionOpeningTrace = sectionOpeningTrace_,
        .nextEventId = nextEventId_,
        .bassPairs = bassPairs_,
        .nextBassEventId = nextBassEventId_,
        .totalFallbacks = totalFallbacks_,
        .traceCount = traces_.size(),
        .plannedNoteOffCount = plannedNoteOffs_.size()
    };
}

void MusicPlanner::restoreCheckpoint(const PlannerCheckpoint& cp) noexcept {
    voiceTracker_ = cp.voiceTracker;
    lastCorpoVoicing_ = cp.lastCorpoVoicing;
    lastPatterns_ = cp.lastPatterns;
    heldCorpoUpperMidi_ = cp.heldCorpoUpperMidi;
    heldCorpoPad_ = cp.heldCorpoPad;
    heldCorpoUntilFrame_ = cp.heldCorpoUntilFrame;
    lastWinnerMotif_ = cp.lastWinnerMotif;
    lastWinnerTrace_ = cp.lastWinnerTrace;
    sectionOpeningMotif_ = cp.sectionOpeningMotif;
    sectionOpeningTrace_ = cp.sectionOpeningTrace;
    nextEventId_ = cp.nextEventId;
    bassPairs_ = cp.bassPairs;
    nextBassEventId_ = cp.nextBassEventId;
    totalFallbacks_ = cp.totalFallbacks;
    if (cp.traceCount < traces_.size()) {
        traces_.resize(cp.traceCount);
    }
    if (cp.plannedNoteOffCount < plannedNoteOffs_.size()) {
        plannedNoteOffs_.resize(cp.plannedNoteOffCount);
    }
}

FormPlan MusicPlanner::makeFixtureM24V1Form() noexcept { return makeFixtureM24V1Form(kFixtureReferenceVariant); }

FormPlan MusicPlanner::makeFixtureM24V1Form(const FixtureVariant& variant) noexcept {
    FormPlan fp{};
    fp.sectionCount = 3;

    // Section 0 (A): D Dorian, 120 BPM 4/4 (32 bars)
    fp.sections[0] = SectionPlan{
        .sectionIndex = 0,
        .startBar = 0,
        .barCount = 32,
        .tempoMap = TempoMap{.bpm = RationalBpm{120, 1}, .timeSignatureNum = 4, .timeSignatureDen = 4, .subdivisionsPerBeat = 4, .beatsPerBar = 4, .barsPerPhrase = 4},
        .scale = ModalScale{.rootMidiNote = 62, .mode = ScaleMode::Dorian}, // D4
        .baseTension = 0.20f,
        .sectionMotif = variant.auraMotifA ? makeDorianAuraMotif() : makeDorianBaseMotif(),
        .sustainPadIntoNextSection = true
    };

    // Section 1 (B): G Aeolian, 140 BPM 4/4 (32 bars)
    fp.sections[1] = SectionPlan{
        .sectionIndex = 1,
        .startBar = 32,
        .barCount = 32,
        .tempoMap = TempoMap{.bpm = RationalBpm{140, 1}, .timeSignatureNum = 4, .timeSignatureDen = 4, .subdivisionsPerBeat = 4, .beatsPerBar = 4, .barsPerPhrase = 4},
        .scale = ModalScale{.rootMidiNote = 55, .mode = ScaleMode::Aeolian}, // G3
        .baseTension = 0.60f, // ADR-0005 D-M2-08 (was 0.50f)
        .sectionMotif = variant.auraMotifB ? makeAeolianAuraMotif() : makeAeolianBaseMotif(),
        .sustainPadIntoNextSection = true
    };

    // Section 2 (A'): D Dorian, 120 BPM 4/4 (32 bars)
    fp.sections[2] = SectionPlan{
        .sectionIndex = 2,
        .startBar = 64,
        .barCount = 32,
        .tempoMap = TempoMap{.bpm = RationalBpm{120, 1}, .timeSignatureNum = 4, .timeSignatureDen = 4, .subdivisionsPerBeat = 4, .beatsPerBar = 4, .barsPerPhrase = 4},
        .scale = ModalScale{.rootMidiNote = 62, .mode = ScaleMode::Dorian}, // D4
        .baseTension = 0.35f, // ADR-0005 D-M2-08 (was 0.70f)
        .sectionMotif = variant.auraMotifA ? makeDorianAuraMotif() : makeDorianBaseMotif(),
        .sustainPadIntoNextSection = false
    };

    return fp;
}

std::optional<MusicClock> MusicPlanner::makeFixtureM24V1Clock() noexcept {
    const FormPlan form = makeFixtureM24V1Form();
    auto clockOpt = MusicClock::create(48000, form.sections[0].tempoMap);
    if (!clockOpt.has_value()) return std::nullopt;
    const std::uint64_t boundaryB = clockOpt->frameAtBar(form.sections[1].startBar);
    if (!clockOpt->setTempoMap(form.sections[1].tempoMap, boundaryB)) return std::nullopt;
    const std::uint64_t boundaryAPrime = clockOpt->frameAtBar(form.sections[2].startBar);
    if (!clockOpt->setTempoMap(form.sections[2].tempoMap, boundaryAPrime)) return std::nullopt;
    return clockOpt;
}

std::array<PhrasePlan, 24> MusicPlanner::makeFixtureM24V1Phrases(const MusicClock& clock) noexcept {
    return makeFixtureM24V1Phrases(clock, kFixtureReferenceVariant);
}

std::array<PhrasePlan, 24> MusicPlanner::makeFixtureM24V1Phrases(const MusicClock& clock, const FixtureVariant& variant) noexcept {
    const FormPlan form = makeFixtureM24V1Form(variant);
    std::array<PhrasePlan, 24> phrases{};

    // Section A & A' (Re Dorico): degrees 0-3-4-0 (i-IV-v-i)
    const std::array<ChordSpec, 4> chordsA{
        ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
        ChordSpec{3, 5, 0, HarmonicFunction::Preparation, false},
        ChordSpec{4, 6, 1, HarmonicFunction::Tension, false},
        ChordSpec{0, 2, 4, HarmonicFunction::Resolution, false}
    };
    // Section B (Sol Eolio): degrees 0-5-6-0 (i-VI-VII-i)
    const std::array<ChordSpec, 4> chordsB{
        ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
        ChordSpec{5, 0, 2, HarmonicFunction::Preparation, false},
        ChordSpec{6, 1, 3, HarmonicFunction::Tension, false},
        ChordSpec{0, 2, 4, HarmonicFunction::Resolution, false}
    };
    // Pacchetto 6c (D-M2-49): harmony alternatives of B (AURA source notes, A5). Phrases 8..14 end on v or V, which
    // resolves to the i of the next phrase; the cadence phrase 15 returns to i, so the pad into A' stays G minor.
    const ChordSpec bTonic{0, 2, 4, HarmonicFunction::Stability, false};
    const ChordSpec bSubmediant{5, 0, 2, HarmonicFunction::Preparation, false};
    const ChordSpec bSubdominant{3, 5, 0, HarmonicFunction::Preparation, false};
    const std::int8_t leadingTone = (variant.bHarmony == 2) ? std::int8_t{1} : std::int8_t{0};
    const ChordSpec bDominant{4, 6, 1, HarmonicFunction::Tension, false, leadingTone};
    const std::array<ChordSpec, 4> chordsBLoop{bTonic, bSubmediant, bSubdominant, bDominant};
    const std::array<ChordSpec, 4> chordsBCadence{bTonic, bSubdominant, bDominant,
                                                  ChordSpec{0, 2, 4, HarmonicFunction::Resolution, false}};
    const bool bAlternative = (variant.bHarmony == 1 || variant.bHarmony == 2);

    // NoteOff frames for cross-section open pads: S * beatsPerBar + 1 beat (ADR-0005 D-M2-08)
    const std::uint64_t noteOffAtoB = clock.frameAtBeat(32 * 4 + 1);      // 1 beat into Section B (frame 3,092,571)
    const std::uint64_t noteOffBtoAPrime = clock.frameAtBeat(64 * 4 + 1); // 1 beat into Section A' (frame 5,729,142)

    // 1. Section A: phrases 0..7 (bars 0..31)
    for (std::uint32_t p = 0; p < 8; ++p) {
        std::array<ChordSpec, 4> ch = chordsA;
        bool isCrossPad = false;
        std::uint64_t crossOff = 0;
        if (p == 7) {
            // Bar 3 (Resolution): open pad sustained 1 beat into Section B
            ch[3].openPadSustain = true;
            isCrossPad = true;
            crossOff = noteOffAtoB;
        }
        phrases[p] = makePhrasePlan(clock, form.sections[0], p, ch, (p == 7) ? CadenceGoal::ContrastShift : CadenceGoal::Sustain);
        phrases[p].isCrossSectionPadPhrase = isCrossPad;
        phrases[p].crossSectionNoteOffFrame = crossOff;
        phrases[p].delayCorpoOnsetByOneBeat = false;
        phrases[p].maskTrama = (p < variant.aTramaEntry); // Trama from phrase 4 in the reference (D-M2-08, D-M2-47)
        phrases[p].recipeSet = CandidateRecipeSet::Standard;
        // fixture-lineage-v1 (contract point 5, D-M2-45): opening from the section motif, chain, return at the cadence
        phrases[p].motifSource = (p == 0 || p == 7) ? MotifSource::SectionBase : MotifSource::PreviousWinner;
    }

    // 2. Section B: phrases 8..15 (bars 32..63)
    for (std::uint32_t p = 0; p < 8; ++p) {
        std::array<ChordSpec, 4> ch = !bAlternative ? chordsB : (p == 7) ? chordsBCadence : chordsBLoop;
        bool isCrossPad = false;
        std::uint64_t crossOff = 0;
        if (p == 7) {
            // Bar 3 (Resolution): open pad sustained 1 beat into Section A'
            ch[3].openPadSustain = true;
            isCrossPad = true;
            crossOff = noteOffBtoAPrime;
        }
        phrases[8 + p] = makePhrasePlan(clock, form.sections[1], p, ch, (p == 7) ? CadenceGoal::ContrastShift : CadenceGoal::Sustain);
        phrases[8 + p].isCrossSectionPadPhrase = isCrossPad;
        phrases[8 + p].crossSectionNoteOffFrame = crossOff;
        phrases[8 + p].delayCorpoOnsetByOneBeat = (p == 0); // Phrase 8 delays Corpo in bar 0 by 1 beat
        phrases[8 + p].recipeSet = CandidateRecipeSet::ContrastB;
        // fixture-metric-v1 (R-MET-1/6, D-M2-40): reference exposed in 8..11, Pulso displaced by an eighth in 12..13,
        // return in 14, anchored again in 15
        // fixture-variants-v1 (D-M2-47): the displacement starts at variant.bDisplacementStart (12 in the reference)
        const std::uint32_t d = variant.bDisplacementStart - 8U;
        if (p == d || p == d + 1) {
            phrases[8 + p].metricState = MetricState::Spostato;
            phrases[8 + p].pulsoDisplacementSteps = 2;
        } else if (p == d + 2) {
            phrases[8 + p].metricState = MetricState::Ritorno;
        }
        // fixture-orchestration-v1 (R-ROL-7, D-M2-44): Trama thins out before the declared displacement
        phrases[8 + p].maskTrama = (p + 2 == d || p + 1 == d);
        // fixture-lineage-v1 (D-M2-45)
        phrases[8 + p].motifSource = (p == 0 || p == 7) ? MotifSource::SectionBase : MotifSource::PreviousWinner;
    }

    // 3. Section A': phrases 16..23 (bars 64..95)
    for (std::uint32_t p = 0; p < 8; ++p) {
        std::array<ChordSpec, 4> ch = chordsA;
        CadenceGoal goal = CadenceGoal::Sustain;
        if (p == 7) {
            goal = CadenceGoal::ModalResolution;
        }
        phrases[16 + p] = makePhrasePlan(clock, form.sections[2], p, ch, goal);
        phrases[16 + p].isCrossSectionPadPhrase = false;
        phrases[16 + p].crossSectionNoteOffFrame = 0;
        phrases[16 + p].delayCorpoOnsetByOneBeat = (p == 0); // Phrase 16 delays Corpo in bar 0 by 1 beat
        phrases[16 + p].recipeSet = CandidateRecipeSet::RepriseAPrime;
        // Final phrase: explicit planner release one simulation tick (400 frames at 120 Hz) before Stop
        phrases[16 + p].releaseLeadFrames = (p == 7) ? kFixtureM24V1ReleaseLeadFrames : 0;
        // fixture-orchestration-v1 (R-ROL-7, D-M2-44): A' takes up the orchestration of A (Trama from its fifth
        // phrase); the kick rests in the phrase before the final cadence
        phrases[16 + p].maskTrama = (p < variant.aTramaEntry);
        phrases[16 + p].maskPulso = (static_cast<std::int32_t>(16 + p) == variant.aPrimeKickRest);
        // fixture-lineage-v1 (D-M2-45): A' recalls the opening of A, then the chain, return at the final cadence
        phrases[16 + p].motifSource = (p == 0) ? MotifSource::RecallSectionOpening
                                    : (p == 7) ? MotifSource::SectionBase : MotifSource::PreviousWinner;
        phrases[16 + p].recallSection = 0;
    }

    // Pacchetto 6b (D-M2-48): the melody of every fixture phrase follows the chord roots (melodic sequence)
    for (auto& ph : phrases) ph.melodyFollowsChords = true;

    // D-M2-57 (ADR-0008): bass line bass-v2-v1. Phrase 0 without bass, pedals in 1, 7, 8, 15, 16 and 23, cells
    // elsewhere; A' reuses the cell pairs of A. Velocity per section from the calibrated prototype levels (GAIN_DB of
    // docs/research/experiments/m25_cp3_motif/new_motif.py: 1.978, 1.347, 1.491 dB, bass -3 LU under Corpo), with
    // A at 0.85 and the A level in RoleBusProcessor::kBassLevelGain.
    constexpr std::array<float, 3> kBassVelocity{0.85f, 0.7904081343438277f, 0.8036633091043935f};
    for (std::uint32_t p = 0; p < 24; ++p) {
        auto& ph = phrases[p];
        const std::uint32_t s = p / 8;
        // D-M2-56 (ADR-0008): the authored melody t3-melody-v1 in alternative 1 of the melody dimension (reference)
        ph.melodySource = (variant.melody == 1) ? MelodySource::AuthoredT3 : MelodySource::Generator;
        ph.melodyTablePhrase = p;
        const RationalBpm bpm = form.sections[s].tempoMap.bpm;
        ph.bassPhraseNumber = p;
        ph.bassMode = (p == 0) ? BassMode::None
                    : (p == 1 || p == 7 || p == 8 || p == 15 || p == 16 || p == 23) ? BassMode::Pedal : BassMode::Cells;
        ph.bassCopyPairFrom = (p >= 16) ? static_cast<std::int32_t>(p - 16) : -1;
        ph.bassVelocity = kBassVelocity[s];
        ph.bassBarSeconds = (4.0 * 60.0 * static_cast<double>(bpm.denominator)) / static_cast<double>(bpm.numerator);
    }
    return phrases;
}

FormPlan MusicPlanner::makePlannerProbeV1Form() noexcept {
    FormPlan fp{};
    fp.sectionCount = 2;

    // 8-bar test form: Section A (4 bars, 120 BPM D Dorian) -> Section B (4 bars, 140 BPM G Aeolian)
    fp.sections[0] = SectionPlan{
        .sectionIndex = 0,
        .startBar = 0,
        .barCount = 4,
        .tempoMap = TempoMap{.bpm = RationalBpm{120, 1}, .timeSignatureNum = 4, .timeSignatureDen = 4, .subdivisionsPerBeat = 4, .beatsPerBar = 4, .barsPerPhrase = 4},
        .scale = ModalScale{.rootMidiNote = 62, .mode = ScaleMode::Dorian},
        .baseTension = 0.25f,
        .sectionMotif = makeDorianBaseMotif(),
        .sustainPadIntoNextSection = true
    };

    fp.sections[1] = SectionPlan{
        .sectionIndex = 1,
        .startBar = 4,
        .barCount = 4,
        .tempoMap = TempoMap{.bpm = RationalBpm{140, 1}, .timeSignatureNum = 4, .timeSignatureDen = 4, .subdivisionsPerBeat = 4, .beatsPerBar = 4, .barsPerPhrase = 4},
        .scale = ModalScale{.rootMidiNote = 55, .mode = ScaleMode::Aeolian},
        .baseTension = 0.60f,
        .sectionMotif = makeAeolianBaseMotif(),
        .sustainPadIntoNextSection = false
    };

    return fp;
}

std::optional<MusicClock> MusicPlanner::makePlannerProbeV1Clock() noexcept {
    const FormPlan form = makePlannerProbeV1Form();
    auto clockOpt = MusicClock::create(48000, form.sections[0].tempoMap);
    if (!clockOpt.has_value()) return std::nullopt;
    const std::uint64_t boundary = clockOpt->frameAtBar(form.sections[1].startBar);
    if (!clockOpt->setTempoMap(form.sections[1].tempoMap, boundary)) return std::nullopt;
    return clockOpt;
}

PhrasePlan MusicPlanner::makePhrasePlan(const MusicClock& clock, const SectionPlan& section,
                                        std::uint32_t phraseIndex, const std::array<ChordSpec, 4>& chords,
                                        CadenceGoal cadenceGoal) noexcept {
    const std::uint32_t barsPerPhrase = section.tempoMap.barsPerPhrase;
    const std::uint32_t startBar = section.startBar + phraseIndex * barsPerPhrase;
    return PhrasePlan{
        .sectionIndex = section.sectionIndex,
        .phraseIndex = phraseIndex,
        .startBar = startBar,
        .barCount = barsPerPhrase,
        .startFrame = clock.frameAtBar(startBar),
        .endFrame = clock.frameAtBar(static_cast<std::uint64_t>(startBar) + barsPerPhrase),
        .scale = section.scale,
        .chords = chords,
        .targetTension = section.baseTension,
        .dominantRole = MusicRole::Vettore,
        .cadenceGoal = cadenceGoal,
        .baseMotifId = section.sectionMotif.motifId
    };
}

std::array<PhrasePlan, 2> MusicPlanner::makePlannerProbeV1Phrases(const MusicClock& clock) noexcept {
    const FormPlan form = makePlannerProbeV1Form();
    // Section A: one chord per bar (Corpo re-voiced each bar with voice leading)
    const std::array<ChordSpec, 4> chordsA{
        ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
        ChordSpec{3, 5, 0, HarmonicFunction::Preparation, false},
        ChordSpec{4, 6, 1, HarmonicFunction::Tension, false},
        ChordSpec{0, 2, 4, HarmonicFunction::Resolution, false}
    };
    // Section B: open Corpo pad on the first chord, explicit planner NoteOff at the phrase end
    const std::array<ChordSpec, 4> chordsB{
        ChordSpec{0, 2, 4, HarmonicFunction::Stability, true},
        ChordSpec{5, 0, 2, HarmonicFunction::Preparation, true},
        ChordSpec{6, 1, 3, HarmonicFunction::Tension, true},
        ChordSpec{0, 2, 4, HarmonicFunction::Resolution, true}
    };
    return {
        makePhrasePlan(clock, form.sections[0], 0, chordsA, CadenceGoal::Sustain),
        makePhrasePlan(clock, form.sections[1], 0, chordsB, CadenceGoal::ModalResolution)
    };
}

Motif MusicPlanner::makeDorianBaseMotif() noexcept {
    Motif m{};
    m.motifId = 101;
    m.targetRole = MusicRole::Vettore;
    m.lengthSteps = 16;
    m.noteCount = 4;
    m.notes[0] = MotifNote{.scaleDegree = 0, .chromaticOffset = 0, .stepOffset = 0, .durationSteps = 4, .velocity = 0.85f, .isAnchor = true};  // D4 tonic
    m.notes[1] = MotifNote{.scaleDegree = 2, .chromaticOffset = 0, .stepOffset = 4, .durationSteps = 4, .velocity = 0.75f, .isAnchor = false}; // F4 minor 3rd
    m.notes[2] = MotifNote{.scaleDegree = 4, .chromaticOffset = 0, .stepOffset = 8, .durationSteps = 4, .velocity = 0.80f, .isAnchor = true};  // A4 perfect 5th
    m.notes[3] = MotifNote{.scaleDegree = 3, .chromaticOffset = 0, .stepOffset = 12, .durationSteps = 4, .velocity = 0.70f, .isAnchor = false}; // G4 perfect 4th
    return m;
}

// AURA cell (docs/research/AURA_Music_Source_Notes.md, A1; owner's repository, commit c68aaf3): 0 . 0 2 4 . 3 2 in
// eighths over one bar, anchors on degrees 0 and 4 (D-M2-47)
namespace {
Motif makeAuraCell(std::uint32_t id) noexcept {
    Motif m{};
    m.motifId = id;
    m.targetRole = MusicRole::Vettore;
    m.lengthSteps = 16;
    m.noteCount = 6;
    m.notes[0] = MotifNote{.scaleDegree = 0, .chromaticOffset = 0, .stepOffset = 0, .durationSteps = 2, .velocity = 0.85f, .isAnchor = true};
    m.notes[1] = MotifNote{.scaleDegree = 0, .chromaticOffset = 0, .stepOffset = 4, .durationSteps = 2, .velocity = 0.75f, .isAnchor = false};
    m.notes[2] = MotifNote{.scaleDegree = 2, .chromaticOffset = 0, .stepOffset = 6, .durationSteps = 2, .velocity = 0.75f, .isAnchor = false};
    m.notes[3] = MotifNote{.scaleDegree = 4, .chromaticOffset = 0, .stepOffset = 8, .durationSteps = 2, .velocity = 0.80f, .isAnchor = true};
    m.notes[4] = MotifNote{.scaleDegree = 3, .chromaticOffset = 0, .stepOffset = 12, .durationSteps = 2, .velocity = 0.70f, .isAnchor = false};
    m.notes[5] = MotifNote{.scaleDegree = 2, .chromaticOffset = 0, .stepOffset = 14, .durationSteps = 2, .velocity = 0.70f, .isAnchor = false};
    return m;
}
} // namespace

std::int32_t melodySequenceOffset(const PhrasePlan& phrase, std::uint32_t bar) noexcept {
    if (!phrase.melodyFollowsChords) return 0;
    const std::int32_t d = ((phrase.chords[bar % 4].rootDegree - phrase.chords[0].rootDegree) % 7 + 7) % 7;
    return (d > 3) ? d - 7 : d;
}

Motif MusicPlanner::makeDorianAuraMotif() noexcept { return makeAuraCell(102); }  // D . D F A . G F
Motif MusicPlanner::makeAeolianAuraMotif() noexcept { return makeAuraCell(202); } // G . G Bb D . C Bb

FixtureVariant MusicPlanner::drawFixtureVariant(std::uint64_t runSeed, core::PolicyVersionId policy) noexcept {
    const auto draw = [&](std::uint64_t dimension) noexcept {
        const core::RandomKey key{runSeed, static_cast<std::uint32_t>(core::StreamId::Director), kVariantDecisionBase + dimension, 0};
        return core::randomU64(key, policy.toU32());
    };
    FixtureVariant v{};
    v.aTramaEntry = kVariantTramaEntries[draw(0) % kVariantTramaEntries.size()];
    v.bDisplacementStart = kVariantDisplacementStarts[draw(1) % kVariantDisplacementStarts.size()];
    v.aPrimeKickRest = kVariantKickRests[draw(2) % kVariantKickRests.size()];
    v.auraMotifA = (draw(3) % 2) == 1;
    v.auraMotifB = (draw(4) % 2) == 1;
    v.bHarmony = static_cast<std::uint8_t>(draw(5) % kVariantBHarmonyCount); // pacchetto 6c (D-M2-49)
    v.melody = static_cast<std::uint8_t>(draw(6) % kVariantMelodyCount);      // D-M2-56, drawn last: dims 0-5 unchanged
    return v;
}

Motif MusicPlanner::makeAeolianBaseMotif() noexcept {
    Motif m{};
    m.motifId = 201;
    m.targetRole = MusicRole::Vettore;
    m.lengthSteps = 16;
    m.noteCount = 4;
    m.notes[0] = MotifNote{.scaleDegree = 0, .chromaticOffset = 0, .stepOffset = 0, .durationSteps = 4, .velocity = 0.85f, .isAnchor = true};  // G3 tonic
    m.notes[1] = MotifNote{.scaleDegree = 4, .chromaticOffset = 0, .stepOffset = 4, .durationSteps = 4, .velocity = 0.80f, .isAnchor = true};  // D4 fifth
    m.notes[2] = MotifNote{.scaleDegree = 5, .chromaticOffset = 0, .stepOffset = 8, .durationSteps = 4, .velocity = 0.75f, .isAnchor = false}; // Eb4 minor 6th
    m.notes[3] = MotifNote{.scaleDegree = 4, .chromaticOffset = 0, .stepOffset = 12, .durationSteps = 4, .velocity = 0.70f, .isAnchor = false}; // D4 fifth
    return m;
}

Motif MusicPlanner::resolveBaseMotif(std::uint32_t baseMotifId, const ModalScale& scale) noexcept {
    const Motif dorian = makeDorianBaseMotif();
    const Motif aeolian = makeAeolianBaseMotif();
    if (baseMotifId == dorian.motifId) return dorian;
    if (baseMotifId == aeolian.motifId) return aeolian;
    if (baseMotifId == 102) return makeDorianAuraMotif();  // fixture-variants-v1 (D-M2-47)
    if (baseMotifId == 202) return makeAeolianAuraMotif();
    return (scale.mode == ScaleMode::Aeolian) ? aeolian : dorian;
}

namespace {

struct CandidateRecipe {
    MotifTransformKind kind{MotifTransformKind::Identity};
    std::int16_t param{0};
};

// Section A recipes (Standard 8 recipes)
constexpr std::array<CandidateRecipe, kMaxCandidates> kCandidateRecipesA{{
    {MotifTransformKind::Identity, 0},
    {MotifTransformKind::ModalTranspose, 2},
    {MotifTransformKind::ContourInversion, 2},
    {MotifTransformKind::EuclideanRhythmVariation, 3},  // param = rotation
    {MotifTransformKind::ChromaticAlteration, 1},       // param = semitone delta on the first non-anchor note
    {MotifTransformKind::OctaveShift, 1},               // param = octave delta
    {MotifTransformKind::ModalTranspose, -2},
    {MotifTransformKind::ContourInversion, 4},
}};

// Section B recipes (Contrasting section: strictly ModalTranspose and ContourInversion, ADR-0005 D-M2-08, INC4-R04)
constexpr std::array<CandidateRecipe, kMaxCandidates> kCandidateRecipesB{{
    {MotifTransformKind::ModalTranspose, 1},
    {MotifTransformKind::ModalTranspose, 2},
    {MotifTransformKind::ModalTranspose, -1},
    {MotifTransformKind::ModalTranspose, -2},
    {MotifTransformKind::ContourInversion, 0},
    {MotifTransformKind::ContourInversion, 2},
    {MotifTransformKind::ContourInversion, 4},
    {MotifTransformKind::ModalTranspose, 3},
}};

// Section A' recipes (Reprise of Motif_0 with anchor-preserving transforms, ADR-0005 D-M2-08, INC4-R04)
constexpr std::array<CandidateRecipe, kMaxCandidates> kCandidateRecipesAPrime{{
    {MotifTransformKind::Identity, 0},
    {MotifTransformKind::ContourInversion, 2},          // pivot 2: swaps tonic 0 and fifth 4 (both tonic triad degrees)
    {MotifTransformKind::EuclideanRhythmVariation, 1},  // rhythm variation preserves anchor degrees
    {MotifTransformKind::OctaveShift, 1},               // octave +1 preserves degrees
    {MotifTransformKind::EuclideanRhythmVariation, 2},  // rhythm variation
    {MotifTransformKind::ContourInversion, 2},          // pivot 2
    {MotifTransformKind::OctaveShift, -1},              // octave -1
    {MotifTransformKind::Identity, 0},
}};

// Chain recipes (contract point 5b, D-M2-46): used by phrases whose base is the previous winner. No contour inversion
// (an involution makes the chain alternate two figures); B keeps no identity, A' keeps no transposition.
constexpr std::array<CandidateRecipe, kMaxCandidates> kChainRecipesA{{
    {MotifTransformKind::Identity, 0},
    {MotifTransformKind::PassingOrnament, 0},
    {MotifTransformKind::PassingOrnament, 1},
    {MotifTransformKind::PassingOrnament, 2},
    {MotifTransformKind::PassingOrnament, 3},
    {MotifTransformKind::Liquidation, 0},
    {MotifTransformKind::ModalTranspose, 1},
    {MotifTransformKind::ModalTranspose, -1},
}};
constexpr std::array<CandidateRecipe, kMaxCandidates> kChainRecipesB{{
    {MotifTransformKind::ModalTranspose, 1},
    {MotifTransformKind::ModalTranspose, -1},
    {MotifTransformKind::PassingOrnament, 0},
    {MotifTransformKind::PassingOrnament, 1},
    {MotifTransformKind::PassingOrnament, 2},
    {MotifTransformKind::PassingOrnament, 3},
    {MotifTransformKind::Liquidation, 0},
    {MotifTransformKind::ModalTranspose, 2},
}};
constexpr std::array<CandidateRecipe, kMaxCandidates> kChainRecipesAPrime{{
    {MotifTransformKind::Identity, 0},
    {MotifTransformKind::PassingOrnament, 0},
    {MotifTransformKind::PassingOrnament, 1},
    {MotifTransformKind::PassingOrnament, 2},
    {MotifTransformKind::PassingOrnament, 3},
    {MotifTransformKind::Liquidation, 0},
    {MotifTransformKind::EuclideanRhythmVariation, 1},
    {MotifTransformKind::Identity, 0},
}};

// Trama note length in grid steps: staccato, legato, half-bar sustain (may cross the bar line, capped at the phrase end)
constexpr std::array<std::uint32_t, 3> kTramaSustainSteps{1, 2, 8};

Motif applyRecipe(const Motif& base, const CandidateRecipe& r) noexcept {
    switch (r.kind) {
        case MotifTransformKind::Identity:
            return base;
        case MotifTransformKind::ModalTranspose:
            return applyModalTranspose(base, r.param);
        case MotifTransformKind::ContourInversion:
            return applyContourInversion(base, r.param);
        case MotifTransformKind::EuclideanRhythmVariation:
            return applyEuclideanRhythmVariation(base, base.noteCount, r.param);
        case MotifTransformKind::ChromaticAlteration: {
            std::uint8_t idx = 0;
            while (idx < base.noteCount && base.notes[idx].isAnchor) ++idx;
            return applyChromaticAlteration(base, idx, static_cast<std::int8_t>(r.param));
        }
        case MotifTransformKind::OctaveShift:
        case MotifTransformKind::Reorchestrate:
            return applyReorchestration(base, MusicRole::Vettore, static_cast<std::int8_t>(r.param));
        case MotifTransformKind::PassingOrnament:
            return applyPassingOrnament(base, static_cast<std::uint8_t>(r.param));
        case MotifTransformKind::Liquidation:
            return applyLiquidation(base);
    }
    return base;
}

// Appends a NoteOn to the candidate without ever truncating silently: requestedEventCount always counts.
void pushEvent(PhraseCandidate& cand, const CandidateEvent& e) noexcept {
    if (cand.eventCount < kMaxEventsPerPhrase) {
        cand.events[cand.eventCount++] = e;
    }
    ++cand.requestedEventCount;
}

CandidateEvent makeEvent(std::uint64_t frame, std::uint64_t offFrame, MusicRole role, std::int32_t midi,
                         float velocity, float timbre, bool openPad) noexcept {
    return CandidateEvent{
        .localEventId = 0,
        .sampleFrame = frame,
        .role = role,
        .midiNote = static_cast<std::int16_t>(std::clamp(midi, -1, 128)),
        .pitchHz = midiNoteToPitchHz(midi),
        .velocity = velocity,
        .durationFrames = openPad ? 0u : static_cast<std::uint32_t>(std::min<std::uint64_t>(
            (offFrame > frame) ? (offFrame - frame) : 0ULL, 0xFFFFFFFFULL)),
        .timbreParam = timbre,
        .isOpenPad = openPad
    };
}

void canonicalizeEvents(PhraseCandidate& cand) noexcept {
    std::sort(cand.events.begin(), cand.events.begin() + static_cast<std::ptrdiff_t>(cand.eventCount), canonicalEventLess);
    for (std::size_t i = 0; i < cand.eventCount; ++i) {
        cand.events[i].localEventId = static_cast<std::uint32_t>(i);
    }
}

std::int32_t voicingDistance(const TriadVoicing& a, const TriadVoicing& b) noexcept {
    return absI32(a.corpoBassDegree - b.corpoBassDegree) + absI32(a.corpoHarmonyDegree - b.corpoHarmonyDegree);
}

} // namespace

void MusicPlanner::generateCandidates(const PhrasePlan& phrase,
                                     const PhraseGrid& grid,
                                     const Motif& baseMotif,
                                     std::vector<PhraseCandidate>& outCandidates,
                                     std::int32_t repairDyadOfCandidate,
                                     bool chainRecipes) const {
    outCandidates.clear();
    outCandidates.reserve(config_.candidateCount);

    const auto& prof = kPlannerScoringProfileV2;
    const bool openPadPhrase = phrase.chords[0].openPadSustain;
    const std::int32_t pulsoMidi = kPulsoFixedMidi; // D-M2-58

    std::int32_t anchorsTotal = 0;
    for (std::size_t i = 0; i < baseMotif.noteCount; ++i) {
        if (baseMotif.notes[i].isAnchor) ++anchorsTotal;
    }

    // Explicit planner release before Stop, declared by the phrase plan (ADR-0005 D-M2-08)
    const std::uint64_t maxPhraseOffFrame =
        (phrase.releaseLeadFrames > 0 && phrase.endFrame > phrase.startFrame + phrase.releaseLeadFrames)
            ? phrase.endFrame - phrase.releaseLeadFrames
            : phrase.endFrame;

    // Deterministic recipe table declared by the phrase plan (ADR-0005 D-M2-08, INC4-R04); a phrase whose base is the
    // previous winner uses the chain table of its section (contract point 5b, D-M2-46)
    const bool chained = chainRecipes;
    const auto& recipes = (phrase.recipeSet == CandidateRecipeSet::ContrastB)
                              ? (chained ? kChainRecipesB : kCandidateRecipesB)
                          : (phrase.recipeSet == CandidateRecipeSet::RepriseAPrime)
                              ? (chained ? kChainRecipesAPrime : kCandidateRecipesAPrime)
                              : (chained ? kChainRecipesA : kCandidateRecipesA);

    for (std::uint32_t k = 0; k < config_.candidateCount; ++k) {
        const bool repairDyad = (repairDyadOfCandidate >= 0);
        if (repairDyad && k != static_cast<std::uint32_t>(repairDyadOfCandidate)) continue;
        PhraseCandidate cand{};
        const auto& recipe = recipes[k % kMaxCandidates];
        cand.candidateIndex = static_cast<std::uint8_t>(k);
        cand.candidateId = packCandidateId(phrase.sectionIndex, phrase.phraseIndex, cand.candidateIndex);
        cand.transformKind = recipe.kind;
        cand.transformParam = recipe.param;
        cand.transformedMotif = applyRecipe(baseMotif, recipe);
        cand.transformedMotif.motifId = deriveTransformedMotifId(baseMotif.motifId, recipe.kind, k);
        cand.voicingPolicy = (k % 2 == 0) ? CorpoVoicingPolicy::VoiceLed : CorpoVoicingPolicy::RootFifth;
        cand.pulsoPulses = 4 + (k % 3);                 // 4, 5 or 6 pulses per bar
        // R-MET-1 (D-M2-40): the Pulso rotation is the declared displacement, never the candidate index
        cand.pulsoRotation = (phrase.metricState == MetricState::Spostato) ? phrase.pulsoDisplacementSteps : 0;
        cand.tramaPulses = 6 + ((k + 1) % 3);           // 6, 7 or 8 pulses per bar
        cand.tramaRotation = static_cast<std::int32_t>((k + 2) % 4);
        cand.tramaSustainSteps = kTramaSustainSteps[(k / 2) % kTramaSustainSteps.size()];
        // F3 (policy 1.0.2.0): the first phrase of every section after the first keeps the Euclidean patterns of
        // Pulso and Trama of the previous phrase, so that they do not change on the same boundary as tempo, mode
        // and motif; they change from the second phrase on
        if (phrase.sectionIndex > 0 && phrase.phraseIndex == 0 && lastPatterns_.has_value()) {
            cand.pulsoPulses = static_cast<std::uint32_t>((*lastPatterns_)[0]);
            cand.tramaPulses = static_cast<std::uint32_t>((*lastPatterns_)[2]);
            cand.tramaRotation = (*lastPatterns_)[3];
        }

        bool structuralOk = true;
        std::optional<TriadVoicing> prevVoicing = lastCorpoVoicing_;
        std::int32_t vlDistance = 0;
        std::int32_t harmonicTensionSum = 0;
        std::uint32_t melodicRhythmicOnsets = 0;

        for (std::uint32_t b = 0; b < grid.barCount; ++b) {
            const std::uint32_t steps = grid.stepsPerBar[b];
            const ChordSpec& chord = phrase.chords[b % 4];
            harmonicTensionSum += prof.harmonicFunctionTensionMilli[static_cast<std::size_t>(chord.function) % 4];

            // Per-bar voicing chain (voice leading from the previous chord onset when policy says so)
            const std::optional<std::int16_t> prevHarmony = (cand.voicingPolicy == CorpoVoicingPolicy::VoiceLed && prevVoicing.has_value())
                ? std::optional<std::int16_t>(prevVoicing->corpoHarmonyDegree) : std::nullopt;
            TriadVoicing barVoicing = voiceTriad(chord, prevHarmony);
            // Contract point 1, variant C1c (R-HAR-5, D-M2-41), winner only after selection: when the upper Corpo
            // voice (third or fifth) forms interval class 1 or 6 with a Vettore pitch attacking in this bar and the
            // other chord tone forms none, Corpo swaps its upper voice and the upper role takes the tone it leaves.
            if (repairDyad) {
                const auto contradicts = [&](std::int16_t harmonyDegree) noexcept {
                    const std::int32_t h = chordToneMidi(phrase.scale, chord, harmonyDegree);
                    const Motif& vm = cand.transformedMotif;
                    for (std::size_t m = 0; m < vm.noteCount; ++m) {
                        const auto& note = vm.notes[m];
                        if (note.stepOffset >= steps || note.durationSteps == 0) continue;
                        const std::int32_t v = degreeToMidiNote(phrase.scale, note.scaleDegree + 7 * vm.registerOctaveOffset +
                                                                melodySequenceOffset(phrase, b),
                                                                note.chromaticOffset);
                        const std::int32_t d = ((v - h) % 12 + 12) % 12;
                        const std::int32_t ic = (d > 6) ? 12 - d : d;
                        if (ic == 1 || ic == 6) return true;
                    }
                    return false;
                };
                const std::int16_t other = barVoicing.isThirdInCorpo ? chord.fifthDegree : chord.thirdDegree;
                if (contradicts(barVoicing.corpoHarmonyDegree) && !contradicts(other)) {
                    barVoicing.upperColorDegree = barVoicing.corpoHarmonyDegree;
                    barVoicing.corpoHarmonyDegree = other;
                    barVoicing.isThirdInCorpo = !barVoicing.isThirdInCorpo;
                    ++cand.corpoDyadRepairedBars;
                }
            }
            if (b == 0) cand.voicing = barVoicing;

            const auto pulsoRhythm = core::euclideanRhythm(steps, cand.pulsoPulses, cand.pulsoRotation);
            const auto tramaRhythm = core::euclideanRhythm(steps, cand.tramaPulses, cand.tramaRotation);

            // 1. Pulso: Bjorklund grid, half-step hits
            for (std::uint32_t s = 0; s < steps; ++s) {
                if (!pulsoRhythm[s] || phrase.maskPulso) continue;
                pushEvent(cand, makeEvent(grid.stepFrame(b, s), grid.halfStepFrame(b, s), MusicRole::Pulso, pulsoMidi,
                                          (s == 0) ? 0.95f : 0.75f, 0.30f + 0.05f * static_cast<float>(k % 4), false));
                ++melodicRhythmicOnsets;
            }

            // 2. Corpo: one chord per bar (lasting until the next chord onset), or open pad per phrase / cross-section
            bool emitCorpo = false;
            bool isBarOpenPad = false;
            std::uint64_t offFrame = 0;

            if (phrase.isCrossSectionPadPhrase) {
                if (b < 3) {
                    emitCorpo = true;
                    isBarOpenPad = false;
                    offFrame = std::min(grid.barFrame[b + 1], maxPhraseOffFrame);
                } else {
                    emitCorpo = true;
                    isBarOpenPad = true;
                    offFrame = phrase.crossSectionNoteOffFrame;
                }
            } else if (openPadPhrase) {
                if (b == 0) {
                    emitCorpo = true;
                    isBarOpenPad = true;
                    offFrame = phrase.endFrame;
                } else {
                    emitCorpo = false;
                }
            } else {
                emitCorpo = true;
                isBarOpenPad = false;
                offFrame = std::min(grid.barFrame[b + 1], maxPhraseOffFrame);
            }

            if (emitCorpo) {
                std::uint64_t onFrame = grid.barFrame[b];
                if (phrase.delayCorpoOnsetByOneBeat && b == 0) {
                    // Delay onset to beat 1 in first phrase after cross-section pad (INC4-R03)
                    const std::uint32_t stepsPerBeat = grid.stepsPerBeat[0];
                    onFrame = grid.stepFrame(0, stepsPerBeat);
                }
                pushEvent(cand, makeEvent(onFrame, offFrame, MusicRole::Corpo,
                                          chordToneMidi(phrase.scale, chord, barVoicing.corpoBassDegree) - (config_.corpoBassOctaveDown ? 12 : 0),
                                          0.85f, 0.40f, isBarOpenPad));
                pushEvent(cand, makeEvent(onFrame, offFrame, MusicRole::Corpo, chordToneMidi(phrase.scale, chord, barVoicing.corpoHarmonyDegree),
                                          0.75f, 0.40f, isBarOpenPad));
                if (prevVoicing.has_value()) vlDistance += voicingDistance(barVoicing, *prevVoicing);
                cand.lastCorpoVoicing = barVoicing;
            }
            // The voicing chain follows the sounding Corpo harmony
            prevVoicing = emitCorpo ? std::optional<TriadVoicing>(barVoicing) : prevVoicing;

            // 3. Trama: complementary syncopation, colour tones of the current bar's chord
            // Role mask declared by the phrase plan (ADR-0005 D-M2-08: section A phrases 0..3 without Trama)
            if (!phrase.maskTrama) {
                for (std::uint32_t s = 0; s < steps; ++s) {
                    // Complementary to the sounding Pulso: with Pulso masked, Trama plays its whole pattern (D-M2-44)
                    if (!tramaRhythm[s] || (pulsoRhythm[s] && !phrase.maskPulso)) continue;
                    const std::int16_t deg = (s % 2 == 0) ? barVoicing.upperColorDegree : barVoicing.corpoHarmonyDegree;
                    const std::uint64_t tramaOffFrame = std::min(grid.stepFrame(b, s + cand.tramaSustainSteps), maxPhraseOffFrame);
                    pushEvent(cand, makeEvent(grid.stepFrame(b, s), tramaOffFrame, MusicRole::Trama,
                                              chordToneMidi(phrase.scale, chord, deg + 7), 0.70f, 0.50f, false));
                    ++melodicRhythmicOnsets;
                }
            }

            // 4. Vettore: transformed motif (register offset applied in octaves)
            // Contract point 2 (R-HAR-1, R-HAR-5 second step, D-M2-42), winner only after the dyad repair: a note
            // outside the chord on step 0 of a chord change, or forming interval class 1 or 6 with a sounding Corpo
            // voice, moves to the nearest chord tone in semitones (ties downward). Onsets and durations unchanged.
            const bool readChord = repairDyad && config_.vettoreReadsChord;
            const auto pcOf = [&](std::int32_t deg) noexcept {
                return ((chordToneMidi(phrase.scale, chord, deg) % 12) + 12) % 12;
            };
            // Pacchetto 6c (D-M2-49): natural pitch class of an altered third (false relation), -1 when none
            const std::int32_t naturalThirdPc = naturalThirdPitchClass(phrase.scale, chord);
            const std::array<std::int32_t, 3> chordPcs{pcOf(chord.rootDegree), pcOf(chord.thirdDegree), pcOf(chord.fifthDegree)};
            const auto isChordPc = [&](std::int32_t midi) noexcept {
                const std::int32_t pc = ((midi % 12) + 12) % 12;
                return pc == chordPcs[0] || pc == chordPcs[1] || pc == chordPcs[2];
            };
            const ChordSpec& prevChord = (b > 0) ? phrase.chords[(b - 1) % 4] : phrase.chords[(grid.barCount - 1) % 4];
            const bool chordChange = (b == 0 && phrase.phraseIndex == 0) ||
                                     prevChord.rootDegree != chord.rootDegree || prevChord.thirdDegree != chord.thirdDegree ||
                                     prevChord.fifthDegree != chord.fifthDegree ||
                                     prevChord.thirdChromaticOffset != chord.thirdChromaticOffset;
            std::array<std::int32_t, 2> corpoMidi{};
            const bool corpoSounding = prevVoicing.has_value();
            if (corpoSounding) {
                // The sounding Corpo chord: this bar's when Corpo attacked in it, else the open pad of bar 0
                const ChordSpec& soundingChord = emitCorpo ? chord : phrase.chords[0];
                corpoMidi = {chordToneMidi(phrase.scale, soundingChord, prevVoicing->corpoBassDegree),
                             chordToneMidi(phrase.scale, soundingChord, prevVoicing->corpoHarmonyDegree)};
            }
            const Motif& motif = cand.transformedMotif;
            for (std::size_t m = 0; m < motif.noteCount; ++m) {
                const auto& note = motif.notes[m];
                if (note.stepOffset >= steps || note.durationSteps == 0) {
                    structuralOk = false;
                    continue;
                }
                const std::uint32_t offStep = std::min<std::uint32_t>(note.stepOffset + note.durationSteps, steps);
                const std::int32_t degree = note.scaleDegree + 7 * motif.registerOctaveOffset + melodySequenceOffset(phrase, b);
                const std::uint64_t vOffFrame = std::min(grid.stepFrame(b, offStep), maxPhraseOffFrame);
                std::int32_t vMidi = degreeToMidiNote(phrase.scale, degree, note.chromaticOffset);
                if (readChord) {
                    bool clash = false;
                    if (corpoSounding) {
                        for (const std::int32_t c : corpoMidi) {
                            const std::int32_t d = ((vMidi - c) % 12 + 12) % 12;
                            const std::int32_t icv = (d > 6) ? 12 - d : d;
                            if (icv == 1 || icv == 6) clash = true;
                        }
                    }
                    const bool offChordOnChange = chordChange && note.stepOffset == 0 && !isChordPc(vMidi);
                    const bool falseRelation = naturalThirdPc >= 0 && ((vMidi % 12) + 12) % 12 == naturalThirdPc;
                    if ((clash || offChordOnChange || falseRelation) && cand.vettoreAdaptedNotes < kMaxVettoreAdaptations) {
                        const std::int32_t before = vMidi;
                        for (std::int32_t dist = 1; dist <= 6; ++dist) {
                            if (isChordPc(vMidi - dist)) { vMidi -= dist; break; }
                            if (isChordPc(vMidi + dist)) { vMidi += dist; break; }
                        }
                        cand.vettoreAdaptations[cand.vettoreAdaptedNotes] = VettoreAdaptation{
                            static_cast<std::uint8_t>(b), static_cast<std::uint8_t>(m), static_cast<std::int8_t>(vMidi - before)};
                        ++cand.vettoreAdaptedNotes;
                    }
                }
                pushEvent(cand, makeEvent(grid.stepFrame(b, note.stepOffset), vOffFrame, MusicRole::Vettore,
                                          vMidi, note.velocity, 0.60f, false));
                ++melodicRhythmicOnsets;
            }
        }

        canonicalizeEvents(cand);
        cand.violation = structuralOk ? HardConstraintViolation::None : HardConstraintViolation::StructuralInvariantViolation;

        // Integer features (all deterministic, no float)
        auto& f = cand.features;
        f.voiceLeadingDistance = vlDistance;

        const Motif& motif = cand.transformedMotif;
        std::int32_t registerSum = 0;
        for (std::size_t m = 0; m < motif.noteCount; ++m) {
            registerSum += motif.notes[m].scaleDegree + 7 * motif.registerOctaveOffset;
        }
        const std::int32_t registerMilli = (motif.noteCount > 0)
            ? (registerSum * prof.tensionPerRegisterDegreeMilli) / static_cast<std::int32_t>(motif.noteCount) : 0;
        const std::int32_t effectiveTramaPulses = phrase.maskTrama ? 0 : static_cast<std::int32_t>(cand.tramaPulses);
        const std::int32_t effectivePulsoPulses = phrase.maskPulso ? 0 : static_cast<std::int32_t>(cand.pulsoPulses);
        const std::int32_t extraPulses = effectivePulsoPulses + effectiveTramaPulses -
                                         static_cast<std::int32_t>(prof.densityBaselinePulses);
        const std::int32_t densityMilli = std::max(0, extraPulses) * prof.tensionPerExtraPulseMilli;
        const std::int32_t harmonicMilli = (grid.barCount > 0) ? harmonicTensionSum / static_cast<std::int32_t>(grid.barCount) : 0;
        f.tensionEstimateMilli = std::clamp(
            prof.transformTensionMilli[static_cast<std::size_t>(cand.transformKind) % kMotifTransformKindCount] +
            densityMilli + registerMilli + harmonicMilli, 0, 1000);

        std::int32_t anchorsPreserved = 0;
        for (std::size_t i = 0; i < baseMotif.noteCount; ++i) {
            if (!baseMotif.notes[i].isAnchor || i >= motif.noteCount) continue;
            const auto& t = motif.notes[i];
            if (t.stepOffset == baseMotif.notes[i].stepOffset && t.chromaticOffset == 0 && isTonicTriadDegree(t.scaleDegree)) {
                ++anchorsPreserved;
            }
        }
        f.anchorFidelityMilli = (anchorsTotal > 0) ? (anchorsPreserved * 1000) / anchorsTotal : 1000;
        f.onsetDensityMilli = (grid.barCount > 0)
            ? static_cast<std::int32_t>((melodicRhythmicOnsets * 1000U) / grid.barCount) : 0;

        outCandidates.push_back(cand);
    }
}

void MusicPlanner::buildFallbackLevel(FallbackKind level,
                                      const PhrasePlan& phrase,
                                      const PhraseGrid& grid,
                                      const Motif& baseMotif,
                                      std::uint64_t committedHorizonFrame,
                                      PhraseCandidate& out) const noexcept {
    out = PhraseCandidate{};
    out.candidateIndex = static_cast<std::uint8_t>(kFallbackCandidateIndexBase + static_cast<std::uint8_t>(level));
    out.candidateId = packCandidateId(phrase.sectionIndex, phrase.phraseIndex, out.candidateIndex);
    out.transformKind = MotifTransformKind::Identity;
    out.transformedMotif = baseMotif;
    out.violation = HardConstraintViolation::None;

    if (level == FallbackKind::SilentRecovery) {
        return; // L3: zero events, always admissible
    }
    if (!grid.valid()) {
        out.violation = grid.violation;
        return;
    }

    const std::uint64_t safeStart = std::max(phrase.startFrame, committedHorizonFrame);

    if (level == FallbackKind::RarefiedMotif) {
        // L1: Vettore motif anchors + Pulso downbeats, only at/after the committed horizon
        const std::int32_t pulsoMidi = kPulsoFixedMidi; // D-M2-58
        for (std::uint32_t b = 0; b < grid.barCount; ++b) {
            const std::uint32_t steps = grid.stepsPerBar[b];
            const std::uint64_t downbeat = grid.stepFrame(b, 0);
            if (downbeat >= safeStart) {
                pushEvent(out, makeEvent(downbeat, grid.halfStepFrame(b, 0), MusicRole::Pulso, pulsoMidi, 0.80f, 0.20f, false));
            }
            for (std::size_t m = 0; m < baseMotif.noteCount; ++m) {
                const auto& note = baseMotif.notes[m];
                if (!note.isAnchor || note.stepOffset >= steps || note.durationSteps == 0) continue;
                const std::uint64_t on = grid.stepFrame(b, note.stepOffset);
                if (on < safeStart) continue;
                const std::uint32_t offStep = std::min<std::uint32_t>(note.stepOffset + note.durationSteps, steps);
                pushEvent(out, makeEvent(on, grid.stepFrame(b, offStep), MusicRole::Vettore,
                                         degreeToMidiNote(phrase.scale, note.scaleDegree + 7 * baseMotif.registerOctaveOffset, note.chromaticOffset),
                                         note.velocity, 0.40f, false));
            }
        }
    } else if (level == FallbackKind::PadSustainOnly) {
        // L2: Corpo root + fifth sustained from the horizon to the phrase end
        if (safeStart < phrase.endFrame) {
            const TriadVoicing v = voiceTriad(phrase.chords[0]);
            pushEvent(out, makeEvent(safeStart, phrase.endFrame, MusicRole::Corpo, chordToneMidi(phrase.scale, phrase.chords[0], v.corpoBassDegree), 0.70f, 0.20f, false));
            pushEvent(out, makeEvent(safeStart, phrase.endFrame, MusicRole::Corpo, chordToneMidi(phrase.scale, phrase.chords[0], v.corpoHarmonyDegree), 0.60f, 0.20f, false));
            out.voicing = v;
            out.lastCorpoVoicing = v;
        }
    }
    canonicalizeEvents(out);
}

HardConstraintViolation MusicPlanner::validateHardConstraints(
    const PhraseCandidate& candidate,
    const PhrasePlan& phrase,
    std::uint64_t committedHorizonFrame,
    bool allowEmpty
) const noexcept {
    if (candidate.violation != HardConstraintViolation::None) {
        return candidate.violation; // Structural defect recorded at generation time
    }
    // Capacity: a candidate exceeding capacity is rejected, never truncated
    if (candidate.requestedEventCount > kMaxEventsPerPhrase || candidate.eventCount > kMaxEventsPerPhrase ||
        candidate.requestedEventCount != candidate.eventCount) {
        return HardConstraintViolation::SpscCapacityExceeded;
    }
    if (candidate.eventCount == 0) {
        return allowEmpty ? HardConstraintViolation::None : HardConstraintViolation::StructuralInvariantViolation;
    }

    const std::uint64_t earliest = std::max(phrase.startFrame, committedHorizonFrame);
    std::array<std::uint64_t, 2 * kMaxEventsPerPhrase> spscFrames{};
    std::size_t spscCount = 0;

    for (std::size_t i = 0; i < candidate.eventCount; ++i) {
        const auto& e = candidate.events[i];
        if (static_cast<std::size_t>(e.role) >= 4) {
            return HardConstraintViolation::InvalidParameters;
        }
        if (e.midiNote < 0 || e.midiNote > 127) {
            return HardConstraintViolation::InvalidParameters;
        }
        if (!std::isfinite(e.pitchHz) || e.pitchHz < 20.0f || e.pitchHz > 16000.0f) {
            return HardConstraintViolation::InvalidParameters;
        }
        if (!std::isfinite(e.velocity) || e.velocity < 0.0f || e.velocity > 1.0f) {
            return HardConstraintViolation::InvalidParameters;
        }
        if (!std::isfinite(e.timbreParam) || e.timbreParam < 0.0f || e.timbreParam > 1.0f) {
            return HardConstraintViolation::InvalidParameters;
        }
        if (e.sampleFrame < earliest || e.sampleFrame >= phrase.endFrame) {
            return HardConstraintViolation::CommitmentHorizonViolation;
        }
        if (e.isOpenPad) {
            // Open pads: Corpo only, closed by the explicit planner NoteOff at the phrase end
            if (e.durationFrames != 0 || e.role != MusicRole::Corpo) {
                return HardConstraintViolation::InvalidParameters;
            }
        } else {
            if (e.durationFrames == 0) {
                return HardConstraintViolation::InvalidParameters;
            }
            if (e.sampleFrame + e.durationFrames > phrase.endFrame) {
                return HardConstraintViolation::CommitmentHorizonViolation;
            }
        }
        spscFrames[spscCount++] = e.sampleFrame;
        spscFrames[spscCount++] = e.isOpenPad ? phrase.endFrame : (e.sampleFrame + e.durationFrames);
    }

    // Simultaneous onsets: max 2 NoteOns per role at exact same sampleFrame (events are canonically sorted)
    for (std::size_t i = 0; i < candidate.eventCount; ++i) {
        std::uint32_t sameRoleSameFrame = 0;
        for (std::size_t j = i; j < candidate.eventCount && candidate.events[j].sampleFrame == candidate.events[i].sampleFrame; ++j) {
            if (candidate.events[j].role == candidate.events[i].role) ++sameRoleSameFrame;
        }
        if (sameRoleSameFrame > 2) {
            return HardConstraintViolation::SimultaneousOnsetLimitExceeded;
        }
    }

    // SPSC density: NoteOn + NoteOff events within any lookahead window [t, t + lookahead) <= 128
    std::sort(spscFrames.begin(), spscFrames.begin() + static_cast<std::ptrdiff_t>(spscCount));
    const std::uint64_t window = std::max<std::uint64_t>(config_.lookaheadFrames, 1);
    std::size_t lo = 0;
    for (std::size_t hi = 0; hi < spscCount; ++hi) {
        while (spscFrames[hi] - spscFrames[lo] >= window) ++lo;
        if (hi - lo + 1 > kMaxSpscEventsPerLookaheadWindow) {
            return HardConstraintViolation::SpscCapacityExceeded;
        }
    }

    return HardConstraintViolation::None;
}

std::uint32_t MusicPlanner::simulateCandidate(const PhraseCandidate& candidate,
                                              const PhrasePlan& phrase,
                                              std::uint64_t firstEventId,
                                              SimulatedVoiceTracker& tracker) const noexcept {
    const std::uint32_t before = tracker.heldVoiceSteals();
    // NoteOns in canonical (time) order; nominal NoteOffs are advanced lazily by the tracker at each onset.
    for (std::size_t i = 0; i < candidate.eventCount; ++i) {
        const auto& e = candidate.events[i];
        bool stolen = false;
        (void)tracker.simulateNoteOn(e.role, firstEventId + i, e.sampleFrame, e.durationFrames, e.pitchHz, stolen);
    }
    // Explicit open-pad NoteOffs at the phrase end or cross-section target frame (INC4-R03)
    for (std::size_t i = 0; i < candidate.eventCount; ++i) {
        const auto& e = candidate.events[i];
        if (e.isOpenPad) {
            const std::uint64_t offFrame = phrase.isCrossSectionPadPhrase
                ? phrase.crossSectionNoteOffFrame : phrase.endFrame;
            tracker.simulateNoteOff(e.role, firstEventId + i, offFrame);
        }
    }
    return tracker.heldVoiceSteals() - before;
}

std::int32_t MusicPlanner::scoreCandidateFixedPoint(
    const PhraseCandidate& candidate,
    std::int32_t targetTensionMilli
) const noexcept {
    const auto& prof = kPlannerScoringProfileV2;
    const auto& f = candidate.features;

    // 1. Voice leading continuity (0..1000)
    const std::int32_t sVl = std::clamp(1000 - f.voiceLeadingDistance * prof.voiceLeadingPenaltyPerDegree, 0, 1000);
    // 2. Tension adherence (0..1000)
    const std::int32_t sTen = std::clamp(1000 - absI32(f.tensionEstimateMilli - targetTensionMilli), 0, 1000);
    // 3. Motif identity: anchor fidelity (0..1000)
    const std::int32_t sMot = std::clamp(f.anchorFidelityMilli, 0, 1000);
    // 4. Rhythmic density balance (0..1000)
    const std::int32_t densityDevMilli = absI32(f.onsetDensityMilli - prof.targetOnsetsPerBarMilli);
    const std::int32_t sRhy = std::clamp(1000 - (densityDevMilli * prof.rhythmPenaltyPerOnset) / 1000, 0, 1000);

    const std::int64_t total =
        static_cast<std::int64_t>(prof.weightVoiceLeading) * sVl +
        static_cast<std::int64_t>(prof.weightTension) * sTen +
        static_cast<std::int64_t>(prof.weightMotif) * sMot +
        static_cast<std::int64_t>(prof.weightRhythm) * sRhy -
        static_cast<std::int64_t>(prof.penaltyPerSteal) * static_cast<std::int64_t>(candidate.simulatedStealsCount);
    return static_cast<std::int32_t>(std::clamp<std::int64_t>(total, 0, 100000));
}

std::uint64_t MusicPlanner::tieBreakHash(std::uint64_t tieBreakDecisionId, std::uint64_t candidateId) const noexcept {
    // sampleIndex: low 32 bits of the candidate id (unique within one decision); the decision id already
    // binds section/phrase/bar/slot/policy. Explicit policy version (ADR-0002), never the default argument.
    const core::RandomKey key{
        config_.runSeed,
        static_cast<std::uint32_t>(core::StreamId::MusicForm),
        tieBreakDecisionId,
        static_cast<std::uint32_t>(candidateId & 0xFFFFFFFFULL)
    };
    return core::randomU64(key, config_.policyVersion.toU32());
}

PhraseCandidate MusicPlanner::selectWinningCandidate(
    std::vector<PhraseCandidate>& candidates,
    std::uint64_t tieBreakDecisionId
) const noexcept {
    for (auto& cand : candidates) {
        cand.tieBreakHash = tieBreakHash(tieBreakDecisionId, cand.candidateId);
    }

    // Strict total order:
    // 1. scoreFixedPoint DESC
    // 2. tieBreakHash DESC
    // 3. candidateId ASC
    auto bestIt = std::max_element(candidates.begin(), candidates.end(), [](const PhraseCandidate& a, const PhraseCandidate& b) {
        if (a.scoreFixedPoint != b.scoreFixedPoint) {
            return a.scoreFixedPoint < b.scoreFixedPoint;
        }
        if (a.tieBreakHash != b.tieBreakHash) {
            return a.tieBreakHash < b.tieBreakHash;
        }
        return a.candidateId > b.candidateId; // lower candidateId wins
    });

    return (bestIt != candidates.end()) ? *bestIt : PhraseCandidate{};
}

void MusicPlanner::planPhrase(const PhrasePlan& phrase,
                             const MusicClock& clock,
                             std::uint64_t committedHorizonFrame,
                             std::uint64_t currentTransportEpoch,
                             std::vector<MusicIntentEvent>& outIntents,
                             AudioScheduler* scheduler) {
    const std::uint32_t policy = config_.policyVersion.toU32();
    PhraseDecisionTrace trace{};
    trace.decisionId = core::deriveDecisionId(phrase.sectionIndex, phrase.phraseIndex, phrase.startBar, kPhraseDecisionSlot, policy);
    trace.tieBreakDecisionId = core::deriveDecisionId(phrase.sectionIndex, phrase.phraseIndex, phrase.startBar, kTieBreakDecisionSlot, policy);
    trace.runSeed = config_.runSeed;
    trace.policyVersion = policy;
    trace.scoringProfileVersion = kPlannerScoringProfileV2.versionId;
    trace.sectionIndex = phrase.sectionIndex;
    trace.phraseIndex = phrase.phraseIndex;
    trace.startBar = phrase.startBar;
    trace.firstEventId = nextEventId_;

    // Grid & plan invariants (derived from the planning clock only)
    PhraseGrid grid{};
    grid.clock = &clock;
    {
        std::uint64_t startCheck = 0;
        std::uint64_t endCheck = 0;
        bool ok = false;
        buildGrid(phrase, clock, config_.sampleRate, startCheck, endCheck, ok,
                  grid.barBeat, grid.stepsPerBeat, grid.stepsPerBar, grid.barFrame);
        const auto tensionMilli = quantizeTensionMilli(phrase.targetTension);
        // R-MET-1 (D-M2-40): a displacement only in Spostato, strictly inside every bar of the phrase
        bool metricOk = (phrase.metricState == MetricState::Spostato) ? (phrase.pulsoDisplacementSteps > 0)
                                                                        : (phrase.pulsoDisplacementSteps == 0);
        // Contract point 4 (D-M2-44): Pulso may rest only where beat 1 keeps an anchor and no displacement is declared
        if (phrase.maskPulso && (phrase.metricState == MetricState::Spostato || phrase.delayCorpoOnsetByOneBeat)) metricOk = false;
        if (ok && phrase.metricState == MetricState::Spostato) {
            for (std::uint32_t b = 0; b < phrase.barCount; ++b) {
                if (static_cast<std::uint32_t>(phrase.pulsoDisplacementSteps) >= grid.stepsPerBar[b]) metricOk = false;
            }
        }
        if (ok && metricOk && tensionMilli.has_value()) {
            grid.violation = HardConstraintViolation::None;
            grid.barCount = phrase.barCount;
            trace.targetTensionMilli = *tensionMilli;
        }
    }
    trace.planViolation = grid.violation;

    Motif baseMotif = resolveBaseMotif(phrase.baseMotifId, phrase.scale);
    if (phrase.sectionIndex < formPlan_.sectionCount &&
        formPlan_.sections[phrase.sectionIndex].sectionMotif.motifId == phrase.baseMotifId &&
        formPlan_.sections[phrase.sectionIndex].sectionMotif.noteCount > 0) {
        baseMotif = formPlan_.sections[phrase.sectionIndex].sectionMotif;
    }
    // Contract point 5 (D-M2-45): declared origin of the base motif, bounded by the drift from the section motif
    {
        const auto centroidMilli = [](const Motif& mo) noexcept -> std::int64_t {
            if (mo.noteCount == 0) return 0;
            std::int64_t sum = 0;
            for (std::size_t i = 0; i < mo.noteCount; ++i) sum += mo.notes[i].scaleDegree + 7 * mo.registerOctaveOffset;
            return (sum * 1000) / static_cast<std::int64_t>(mo.noteCount);
        };
        const Motif* requested = nullptr;
        std::int32_t source = -1;
        if (phrase.motifSource == MotifSource::PreviousWinner && lastWinnerMotif_.has_value()) {
            requested = &*lastWinnerMotif_;
            source = lastWinnerTrace_;
        } else if (phrase.motifSource == MotifSource::RecallSectionOpening && phrase.recallSection < kMaxSections &&
                   sectionOpeningMotif_[phrase.recallSection].has_value()) {
            requested = &*sectionOpeningMotif_[phrase.recallSection];
            source = sectionOpeningTrace_[phrase.recallSection];
        }
        if (requested != nullptr) {
            const std::int64_t drift = centroidMilli(*requested) - centroidMilli(baseMotif);
            if (drift > kLineageDriftBoundMilliDegrees || drift < -kLineageDriftBoundMilliDegrees) {
                trace.lineageReset = true;
            } else {
                baseMotif = *requested;
                trace.baseSourcePhrase = source;
            }
        }
    }
    trace.baseMotifId = baseMotif.motifId;
    trace.baseMotif = baseMotif;
    trace.melodyFollowsChords = phrase.melodyFollowsChords;
    // Contract point 5b (D-M2-46): chain recipes when the base is the previous winner (not after a lineage reset)
    const bool chainRecipes = (phrase.motifSource == MotifSource::PreviousWinner) && (trace.baseSourcePhrase >= 0);

    std::vector<PhraseCandidate> candidates;
    if (grid.valid()) {
        generateCandidates(phrase, grid, baseMotif, candidates, -1, chainRecipes);
    }

    // Hard constraints first, then cross-phrase steal simulation on a tracker copy, then integer scoring
    std::vector<PhraseCandidate> validCandidates;
    std::vector<SimulatedVoiceTracker> validTrackers;
    validCandidates.reserve(candidates.size());
    validTrackers.reserve(candidates.size());
    for (auto& cand : candidates) {
        cand.violation = validateHardConstraints(cand, phrase, committedHorizonFrame, false);
        if (cand.violation == HardConstraintViolation::None) {
            SimulatedVoiceTracker trackerCopy = voiceTracker_;
            cand.simulatedStealsCount = simulateCandidate(cand, phrase, nextEventId_, trackerCopy);
            cand.features.simulatedSteals = cand.simulatedStealsCount;
            cand.scoreFixedPoint = scoreCandidateFixedPoint(cand, trace.targetTensionMilli);
            validCandidates.push_back(cand);
            validTrackers.push_back(trackerCopy);
        }
    }

    PhraseCandidate winner{};
    SimulatedVoiceTracker winnerTracker = voiceTracker_;

    if (!validCandidates.empty()) {
        winner = selectWinningCandidate(validCandidates, trace.tieBreakDecisionId);
        for (std::size_t i = 0; i < validCandidates.size(); ++i) {
            if (validCandidates[i].candidateId == winner.candidateId) {
                winnerTracker = validTrackers[i];
            }
            if (validCandidates[i].scoreFixedPoint == winner.scoreFixedPoint) {
                ++trace.tiedTopCandidates;
            }
        }
        // Contract point 1, variant C1c (D-M2-41): repair the Corpo dyad of the winner only, after selection. The
        // selection, the scores and the trace candidates stay those of the unrepaired generation.
        std::vector<PhraseCandidate> repaired;
        generateCandidates(phrase, grid, baseMotif, repaired, static_cast<std::int32_t>(winner.candidateIndex), chainRecipes);
        // Contract point 3 (R-ROL-1, R-REG-3, D-M2-43): when Vettore is the dominant role, shift its whole phrase by
        // 0, +12 or +24 semitones, keeping the first shift that puts at least half of its notes strictly above the
        // Corpo upper voice sounding at their onset (this phrase's Corpo, or a pad held from the previous phrase)
        std::int32_t registerShift = 0;
        bool registerUnmet = false;
        if (repaired.size() == 1 && phrase.dominantRole == MusicRole::Vettore) {
            PhraseCandidate& r = repaired[0];
            const auto corpoUpperAt = [&](std::uint64_t f) noexcept {
                std::int32_t up = (f < heldCorpoUntilFrame_) ? heldCorpoUpperMidi_ : -1;
                for (std::size_t i = 0; i < r.eventCount; ++i) {
                    const auto& e = r.events[i];
                    if (e.role != MusicRole::Corpo) continue;
                    const std::uint64_t off = (e.durationFrames > 0) ? e.sampleFrame + e.durationFrames
                                              : (phrase.isCrossSectionPadPhrase ? phrase.crossSectionNoteOffFrame : phrase.endFrame);
                    if (e.sampleFrame <= f && f < off) up = std::max<std::int32_t>(up, e.midiNote);
                }
                return up;
            };
            bool met = false;
            for (const std::int32_t shift : {0, 12, 24}) {
                std::size_t total = 0;
                std::size_t above = 0;
                for (std::size_t i = 0; i < r.eventCount; ++i) {
                    const auto& e = r.events[i];
                    if (e.role != MusicRole::Vettore) continue;
                    ++total;
                    const std::int32_t up = corpoUpperAt(e.sampleFrame);
                    if (up >= 0 && e.midiNote + shift > up) ++above;
                }
                registerShift = shift;
                if (total == 0 || 2 * above >= total) { met = true; break; }
            }
            registerUnmet = !met;
            if (registerShift != 0) {
                for (std::size_t i = 0; i < r.eventCount; ++i) {
                    auto& e = r.events[i];
                    if (e.role != MusicRole::Vettore) continue;
                    e.midiNote = static_cast<std::int16_t>(e.midiNote + registerShift);
                    e.pitchHz = midiNoteToPitchHz(e.midiNote);
                }
                canonicalizeEvents(r);
            }
        }
        if (repaired.size() == 1 &&
            (repaired[0].corpoDyadRepairedBars > 0 || repaired[0].vettoreAdaptedNotes > 0 || registerShift != 0)) {
            PhraseCandidate& r = repaired[0];
            r.violation = validateHardConstraints(r, phrase, committedHorizonFrame, false);
            if (r.violation == HardConstraintViolation::None) {
                SimulatedVoiceTracker trackerCopy = voiceTracker_;
                r.simulatedStealsCount = simulateCandidate(r, phrase, nextEventId_, trackerCopy);
                r.features = winner.features;
                r.scoreFixedPoint = winner.scoreFixedPoint;
                r.tieBreakHash = winner.tieBreakHash;
                trace.corpoDyadRepairedBars = r.corpoDyadRepairedBars;
                trace.vettoreAdaptedNotes = r.vettoreAdaptedNotes;
                trace.vettoreAdaptations = r.vettoreAdaptations;
                trace.vettoreRegisterShift = static_cast<std::int8_t>(registerShift);
                trace.vettoreRegisterUnmet = registerUnmet;
                winner = r;
                winnerTracker = trackerCopy;
            } else {
                trace.corpoDyadRepairRejected = true;
            }
        }
        // D-M2-56 (ADR-0008): the authored melody replaces the winner's Vettore after the repairs
        if (phrase.melodySource == MelodySource::AuthoredT3) {
            PhraseCandidate t3 = winner;
            if (applyMelodyTable(phrase, grid, committedHorizonFrame, t3, trace)) {
                SimulatedVoiceTracker trackerCopy = voiceTracker_;
                t3.simulatedStealsCount = simulateCandidate(t3, phrase, nextEventId_, trackerCopy);
                winner = t3;
                winnerTracker = trackerCopy;
            }
        } else if (phrase.resolveFinalBarToTonic) {
            PhraseCandidate resolved = winner;
            if (applyFinalBarTonicResolution(phrase, grid, committedHorizonFrame, resolved)) {
                SimulatedVoiceTracker trackerCopy = voiceTracker_;
                resolved.simulatedStealsCount = simulateCandidate(resolved, phrase, nextEventId_, trackerCopy);
                winner = resolved;
                winnerTracker = trackerCopy;
                trace.finalBarTonicResolved = true;
            } else {
                trace.finalBarTonicRejected = true;
            }
        }
        // Copy tie-break hashes back for the trace
        for (auto& cand : candidates) {
            for (const auto& v : validCandidates) {
                if (v.candidateId == cand.candidateId) {
                    cand.tieBreakHash = v.tieBreakHash;
                    cand.simulatedStealsCount = v.simulatedStealsCount;
                    cand.scoreFixedPoint = v.scoreFixedPoint;
                }
            }
        }
    } else {
        // Ordered fail-closed fallback ladder: each level validated with the same hard constraints
        trace.fallbackTriggered = true;
        ++totalFallbacks_;
        constexpr std::array<FallbackKind, kFallbackLevelCount> kLadder{
            FallbackKind::RarefiedMotif, FallbackKind::PadSustainOnly, FallbackKind::SilentRecovery};
        for (std::size_t lvl = 0; lvl < kLadder.size(); ++lvl) {
            PhraseCandidate fb{};
            buildFallbackLevel(kLadder[lvl], phrase, grid, baseMotif, committedHorizonFrame, fb);
            const bool allowEmpty = (kLadder[lvl] == FallbackKind::SilentRecovery);
            fb.violation = validateHardConstraints(fb, phrase, committedHorizonFrame, allowEmpty);
            trace.fallbackLevelViolations[lvl] = fb.violation;
            trace.fallbackLevelsAttempted = static_cast<std::uint8_t>(lvl + 1);
            if (fb.violation == HardConstraintViolation::None) {
                SimulatedVoiceTracker trackerCopy = voiceTracker_;
                fb.simulatedStealsCount = simulateCandidate(fb, phrase, nextEventId_, trackerCopy);
                fb.features.simulatedSteals = fb.simulatedStealsCount;
                winner = fb;
                winnerTracker = trackerCopy;
                trace.fallbackKind = kLadder[lvl];
                break;
            }
        }
    }

    // Trace: every generated candidate (fixed-size array)
    trace.candidatesGenerated = static_cast<std::uint32_t>(candidates.size());
    trace.candidatesValid = static_cast<std::uint32_t>(validCandidates.size());
    for (std::size_t i = 0; i < candidates.size() && i < kMaxCandidates; ++i) {
        const auto& c = candidates[i];
        trace.candidates[i] = CandidateTraceEntry{
            .candidateId = c.candidateId,
            .transformKind = c.transformKind,
            .transformParam = c.transformParam,
            .motifId = c.transformedMotif.motifId,
            .violation = c.violation,
            .score = c.scoreFixedPoint,
            .tieBreakHash = c.tieBreakHash,
            .simulatedSteals = c.simulatedStealsCount,
            .eventCount = static_cast<std::uint32_t>(c.requestedEventCount),
            .features = c.features
        };
    }
    trace.winningCandidateId = winner.candidateId;
    trace.winningScore = winner.scoreFixedPoint;
    trace.winningTransformKind = winner.transformKind;
    trace.winningTransformParam = winner.transformParam;
    trace.winningMotif = winner.transformedMotif;

    // Normative M1 frame -> tick mapping (ceil: first tick whose boundary reaches the frame, ADR-0002)
    const core::FixedStepAccumulator tickMap{core::FixedStepConfig{
        .internalSampleRate = config_.sampleRate, .simulationHz = config_.simulationHz}};

    // Commit the winner: canonical order -> sequential canonical eventIds (INC3-R05)
    for (std::size_t i = 0; i < winner.eventCount; ++i) {
        const auto& ce = winner.events[i];
        const std::uint64_t finalId = nextEventId_++;

        const MusicIntentEvent intent{
            .eventId = finalId,
            .sampleFrame = ce.sampleFrame,
            .tick = tickMap.sampleFrameToTick(ce.sampleFrame),
            .transportEpoch = currentTransportEpoch,
            .role = ce.role,
            .pitchHz = ce.pitchHz,
            .velocity = ce.velocity,
            .durationFrames = ce.durationFrames,
            .timbreParam = ce.timbreParam
        };
        outIntents.push_back(intent);
        if (scheduler != nullptr) {
            scheduler->scheduleIntent(intent, currentTransportEpoch);
        }

        if (ce.isOpenPad) {
            // Explicit matching NoteOff at the phrase boundary or cross-section target frame (INC3-R01, INC4-R03)
            const std::uint64_t offFrame = phrase.isCrossSectionPadPhrase
                ? phrase.crossSectionNoteOffFrame : phrase.endFrame;
            const PlannedNoteOff off{.eventId = finalId, .role = ce.role, .sampleFrame = offFrame,
                                     .transportEpoch = currentTransportEpoch};
            plannedNoteOffs_.push_back(off);
            ++trace.plannerNoteOffCount;
            if (scheduler != nullptr) {
                scheduler->scheduleNoteOff(off.eventId, off.role, off.sampleFrame, off.transportEpoch);
            }
        }
    }

    // D-M2-57: the bass line follows the committed winner (its kicks choose the cell pair), in its own id space
    commitBassLine(phrase, grid, winner, committedHorizonFrame, currentTransportEpoch, outIntents, scheduler);

    // Simulated voice state advances only with the committed winner, independent of the scheduler pointer
    voiceTracker_ = winnerTracker;
    if (winner.lastCorpoVoicing.has_value()) {
        lastCorpoVoicing_ = winner.lastCorpoVoicing;
    }
    // Contract point 5 (D-M2-45): the committed winning motif enters the fixed-capacity motif memory
    if (!trace.fallbackTriggered && winner.transformedMotif.noteCount > 0) {
        const auto traceIndex = static_cast<std::int32_t>(traces_.size());
        lastWinnerMotif_ = winner.transformedMotif;
        lastWinnerTrace_ = traceIndex;
        if (phrase.phraseIndex == 0 && phrase.sectionIndex < kMaxSections && !sectionOpeningMotif_[phrase.sectionIndex].has_value()) {
            sectionOpeningMotif_[phrase.sectionIndex] = winner.transformedMotif;
            sectionOpeningTrace_[phrase.sectionIndex] = traceIndex;
        }
    }
    // Contract point 3 (D-M2-43): a Corpo open pad of the winner keeps sounding into the next phrase
    for (std::size_t i = 0; i < winner.eventCount; ++i) {
        const auto& e = winner.events[i];
        if (e.role != MusicRole::Corpo || !e.isOpenPad) continue;
        const std::uint64_t off = phrase.isCrossSectionPadPhrase ? phrase.crossSectionNoteOffFrame : phrase.endFrame;
        if (off > phrase.endFrame) {
            if (heldCorpoUntilFrame_ != off) {
                heldCorpoUpperMidi_ = -1;
                heldCorpoPad_.fill(-1);
            }
            heldCorpoUpperMidi_ = std::max<std::int32_t>(heldCorpoUpperMidi_, e.midiNote);
            for (auto& m : heldCorpoPad_) {
                if (m < 0) {
                    m = e.midiNote;
                    break;
                }
            }
            heldCorpoUntilFrame_ = off;
        }
    }
    lastPatterns_ = std::array<std::int32_t, 4>{static_cast<std::int32_t>(winner.pulsoPulses), winner.pulsoRotation,
                                                static_cast<std::int32_t>(winner.tramaPulses), winner.tramaRotation};

    trace.finalEventCount = winner.eventCount;
    traces_.push_back(trace);
}

namespace {

// t3-melody-v1 (D-M2-56, ADR-0008): the Vettore line of I9 septies T3 confirmed by the expert at CP-3, one phrase per
// (section x 8 + phrase) of the fixture form: start and duration in sixteenths from the phrase start, scale degree
// from the tonic one octave above the section root (D5 Dorian in A and A', G4 Aeolian in B, the B degrees already
// mirrored). Generated from docs/research/experiments/m25_cp3_motif/incipit.py, phrase(sec, p, 'T3'): motif N2,
// forms S S' V S' S F V C (Z in A'), cells x y z, developed openings of phrases 1, 2, 3 and 6, full answer of F.
struct T3Note {
    std::uint8_t start{0};
    std::uint8_t duration{0};
    std::int8_t degree{0};
};
struct T3Phrase {
    std::uint8_t count{0};
    std::array<T3Note, kT3MaxNotes> notes{};
};
constexpr std::array<T3Phrase, kT3PhraseCount> kT3Melody{{
    /* 0.0 S */ {10, {{{0, 8, 0}, {8, 4, 2}, {12, 4, 3}, {16, 8, 5}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 4}}}},
    /* 0.1 SP */ {12, {{{0, 4, 1}, {4, 4, 0}, {8, 4, 2}, {12, 4, 3}, {16, 4, 5}, {20, 4, 4}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 0}}}},
    /* 0.2 V */ {12, {{{4, 4, 0}, {8, 4, 2}, {12, 4, 3}, {16, 4, 5}, {20, 4, 4}, {24, 8, 3}, {32, 6, 6}, {38, 6, 5}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 0}}}},
    /* 0.3 SP */ {10, {{{0, 8, 2}, {8, 4, 3}, {12, 4, 4}, {16, 8, 5}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 0}}}},
    /* 0.4 S */ {10, {{{0, 8, 0}, {8, 4, 2}, {12, 4, 3}, {16, 8, 5}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 4}}}},
    /* 0.5 F */ {11, {{{0, 8, 0}, {8, 4, 2}, {12, 4, 3}, {16, 8, 5}, {24, 8, 3}, {32, 8, 0}, {40, 4, 2}, {44, 4, 3}, {48, 6, 4}, {54, 2, 3}, {56, 8, 2}}}},
    /* 0.6 V */ {12, {{{0, 8, 4}, {8, 4, 3}, {12, 4, 2}, {16, 4, 5}, {20, 4, 4}, {24, 8, 3}, {32, 6, 6}, {38, 6, 5}, {44, 4, 4}, {48, 4, 2}, {52, 4, 1}, {56, 8, 0}}}},
    /* 0.7 C */ {10, {{{0, 8, 0}, {8, 4, 2}, {12, 4, 3}, {16, 8, 5}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 0}}}},
    /* 1.0 S */ {10, {{{0, 8, 7}, {8, 4, 5}, {12, 4, 4}, {16, 8, 2}, {24, 8, 4}, {32, 12, 1}, {44, 4, 3}, {48, 6, 5}, {54, 2, 6}, {56, 8, 4}}}},
    /* 1.1 SP */ {12, {{{0, 4, 6}, {4, 4, 7}, {8, 4, 5}, {12, 4, 4}, {16, 4, 2}, {20, 4, 3}, {24, 8, 4}, {32, 12, 1}, {44, 4, 3}, {48, 6, 5}, {54, 2, 6}, {56, 8, 7}}}},
    /* 1.2 V */ {12, {{{4, 4, 7}, {8, 4, 5}, {12, 4, 4}, {16, 4, 2}, {20, 4, 3}, {24, 8, 4}, {32, 6, 1}, {38, 6, 2}, {44, 4, 3}, {48, 6, 5}, {54, 2, 6}, {56, 8, 7}}}},
    /* 1.3 SP */ {10, {{{0, 8, 5}, {8, 4, 4}, {12, 4, 3}, {16, 8, 2}, {24, 8, 4}, {32, 12, 1}, {44, 4, 3}, {48, 6, 5}, {54, 2, 6}, {56, 8, 7}}}},
    /* 1.4 S */ {10, {{{0, 8, 7}, {8, 4, 5}, {12, 4, 4}, {16, 8, 2}, {24, 8, 4}, {32, 12, 1}, {44, 4, 3}, {48, 6, 5}, {54, 2, 6}, {56, 8, 4}}}},
    /* 1.5 F */ {11, {{{0, 8, 7}, {8, 4, 5}, {12, 4, 4}, {16, 8, 2}, {24, 8, 4}, {32, 8, 7}, {40, 4, 5}, {44, 4, 4}, {48, 6, 3}, {54, 2, 4}, {56, 8, 5}}}},
    /* 1.6 V */ {12, {{{0, 8, 3}, {8, 4, 4}, {12, 4, 5}, {16, 4, 2}, {20, 4, 3}, {24, 8, 4}, {32, 6, 1}, {38, 6, 2}, {44, 4, 3}, {48, 4, 5}, {52, 4, 6}, {56, 8, 7}}}},
    /* 1.7 C */ {10, {{{0, 8, 7}, {8, 4, 5}, {12, 4, 4}, {16, 8, 2}, {24, 8, 4}, {32, 12, 1}, {44, 4, 3}, {48, 6, 5}, {54, 2, 6}, {56, 8, 7}}}},
    /* 2.0 S */ {10, {{{0, 8, 0}, {8, 4, 2}, {12, 4, 3}, {16, 8, 5}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 4}}}},
    /* 2.1 SP */ {12, {{{0, 4, 1}, {4, 4, 0}, {8, 4, 2}, {12, 4, 3}, {16, 4, 5}, {20, 4, 4}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 0}}}},
    /* 2.2 V */ {12, {{{4, 4, 0}, {8, 4, 2}, {12, 4, 3}, {16, 4, 5}, {20, 4, 4}, {24, 8, 3}, {32, 6, 6}, {38, 6, 5}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 0}}}},
    /* 2.3 SP */ {10, {{{0, 8, 2}, {8, 4, 3}, {12, 4, 4}, {16, 8, 5}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 0}}}},
    /* 2.4 S */ {10, {{{0, 8, 0}, {8, 4, 2}, {12, 4, 3}, {16, 8, 5}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 6, 2}, {54, 2, 1}, {56, 8, 4}}}},
    /* 2.5 F */ {11, {{{0, 8, 0}, {8, 4, 2}, {12, 4, 3}, {16, 8, 5}, {24, 8, 3}, {32, 8, 0}, {40, 4, 2}, {44, 4, 3}, {48, 6, 4}, {54, 2, 3}, {56, 8, 2}}}},
    /* 2.6 V */ {12, {{{0, 8, 4}, {8, 4, 3}, {12, 4, 2}, {16, 4, 5}, {20, 4, 4}, {24, 8, 3}, {32, 6, 6}, {38, 6, 5}, {44, 4, 4}, {48, 4, 2}, {52, 4, 1}, {56, 8, 0}}}},
    /* 2.7 Z */ {8, {{{0, 8, 0}, {8, 4, 2}, {12, 4, 3}, {16, 8, 5}, {24, 8, 3}, {32, 12, 6}, {44, 4, 4}, {48, 16, 0}}}},
}};

// Floor division by 7 for scale degrees below the tonic
constexpr std::int32_t floorDiv7(std::int32_t g) noexcept { return (g >= 0) ? g / 7 : -((-g + 6) / 7); }

} // namespace

namespace {
// Pacchetto 6c rule H-FR (D-M2-49) for the authored lines (2026-12-01, harmony alternative 2): a note sounding in a
// bar whose chord alters its third never takes the natural pitch class of that third; it rises to the altered one
// (e.g. F natural -> F sharp under D major in G Aeolian)
template <typename Grid>
std::int32_t raiseToAlteredThird(const PhrasePlan& phrase, const Grid& grid, std::uint64_t on, std::uint64_t off,
                                 std::int32_t midi) noexcept {
    for (std::uint32_t b = 0; b < grid.barCount && b < phrase.chords.size(); ++b) {
        const std::uint64_t barStart = grid.stepFrame(b, 0);
        const std::uint64_t barEnd = grid.stepFrame(b, grid.stepsPerBar[b]);
        if (on >= barEnd || off <= barStart) continue;
        const std::int32_t natural = naturalThirdPitchClass(phrase.scale, phrase.chords[b]);
        if (natural >= 0 && ((midi % 12) + 12) % 12 == natural) return midi + phrase.chords[b].thirdChromaticOffset;
    }
    return midi;
}

} // namespace

bool MusicPlanner::applyMelodyTable(const PhrasePlan& phrase, const PhraseGrid& grid, std::uint64_t committedHorizonFrame,
                                    PhraseCandidate& winner, PhraseDecisionTrace& trace) const {
    if (phrase.melodyTablePhrase >= kT3PhraseCount || !grid.valid() || grid.barCount != 4) return false;
    for (std::uint32_t b = 0; b < grid.barCount; ++b) {
        if (grid.stepsPerBar[b] != 16) return false; // t3-melody-v1 is written for 4/4 in sixteenths
    }
    // Velocity and timbre of the generator's first Vettore note of the phrase (the prototype's template)
    const CandidateEvent* tmpl = nullptr;
    for (std::size_t i = 0; i < winner.eventCount; ++i) {
        const auto& e = winner.events[i];
        if (e.role == MusicRole::Vettore && (tmpl == nullptr || e.sampleFrame < tmpl->sampleFrame)) tmpl = &e;
    }
    if (tmpl == nullptr) return false;
    const float velocity = tmpl->velocity;
    const float timbre = tmpl->timbreParam;

    const std::uint64_t padEnd = phrase.isCrossSectionPadPhrase ? phrase.crossSectionNoteOffFrame : phrase.endFrame;
    const auto collides = [](std::int32_t m, std::int32_t c) noexcept {
        const std::int32_t d = (((m - c) % 12) + 12) % 12;
        return d == 1 || d == 6 || d == 11;
    };
    // Interval class 1 or 6 (or 11) with a Corpo dyad note sounding 24 frames after the onset (the prototype's clash)
    const auto clash = [&](std::uint64_t f, std::int32_t m) noexcept {
        const std::uint64_t t = f + 24;
        if (t < heldCorpoUntilFrame_) {
            for (const auto c : heldCorpoPad_) {
                if (c >= 0 && collides(m, c)) return true;
            }
        }
        for (std::size_t i = 0; i < winner.eventCount; ++i) {
            const auto& e = winner.events[i];
            if (e.role != MusicRole::Corpo) continue;
            const std::uint64_t off = (e.durationFrames > 0) ? e.sampleFrame + e.durationFrames : padEnd;
            if (e.sampleFrame <= t && t < off && collides(m, e.midiNote)) return true;
        }
        return false;
    };
    const auto degreeMidi = [&](std::int32_t g) noexcept {
        const std::int32_t o = floorDiv7(g);
        return phrase.scale.rootMidiNote + 12 + 12 * o + modeInterval(phrase.scale.mode, static_cast<std::uint8_t>(g - 7 * o));
    };
    const auto frameAt = [&](std::uint32_t step) noexcept {
        const std::uint32_t bar = step / 16;
        return (bar >= grid.barCount) ? grid.stepFrame(grid.barCount - 1, 16) : grid.stepFrame(bar, step % 16);
    };

    // Remove the generator's Vettore, then add the table phrase
    std::size_t kept = 0;
    for (std::size_t i = 0; i < winner.eventCount; ++i) {
        if (winner.events[i].role != MusicRole::Vettore) winner.events[kept++] = winner.events[i];
    }
    winner.eventCount = kept;
    winner.requestedEventCount = kept;
    std::uint32_t moved = 0;
    // The final phrase releases one simulation tick before Stop (D-M2-08): the last note of A' ends there
    const std::uint64_t lastEnd = phrase.endFrame - std::min(phrase.releaseLeadFrames, phrase.endFrame);
    const T3Phrase& tp = kT3Melody[phrase.melodyTablePhrase];
    for (std::size_t n = 0; n < tp.count; ++n) {
        const T3Note& note = tp.notes[n];
        const std::uint64_t f = frameAt(note.start);
        if (f < committedHorizonFrame) continue;
        const std::uint64_t off = (std::min)(frameAt(static_cast<std::uint32_t>(note.start) + note.duration), lastEnd);
        std::int32_t m = raiseToAlteredThird(phrase, grid, f, off, degreeMidi(note.degree));
        if (clash(f, m)) {
            for (const std::int32_t k : {-1, 1, -2, 2}) {
                const std::int32_t alt = raiseToAlteredThird(phrase, grid, f, off, degreeMidi(note.degree + k));
                if (!clash(f, alt)) {
                    m = alt;
                    ++moved;
                    break;
                }
            }
        }
        const std::uint64_t end = (std::min)(frameAt(static_cast<std::uint32_t>(note.start) + note.duration), lastEnd);
        if (end <= f) continue;
        pushEvent(winner, makeEvent(f, end, MusicRole::Vettore, m, velocity, timbre, false));
    }
    if (winner.requestedEventCount > kMaxEventsPerPhrase) {
        trace.melodyTableRejected = true;
        return false;
    }
    canonicalizeEvents(winner);
    winner.violation = validateHardConstraints(winner, phrase, committedHorizonFrame, false);
    if (winner.violation != HardConstraintViolation::None) {
        trace.melodyTableRejected = true;
        return false;
    }
    trace.melodySource = static_cast<std::uint8_t>(MelodySource::AuthoredT3);
    trace.melodyMovedNotes = moved;
    return true;
}

bool MusicPlanner::applyFinalBarTonicResolution(const PhrasePlan& phrase, const PhraseGrid& grid,
                                                 std::uint64_t committedHorizonFrame,
                                                 PhraseCandidate& winner) const noexcept {
    if (!grid.valid() || grid.barCount == 0U) {
        return false;
    }
    const std::uint32_t lastBar = grid.barCount - 1U;
    const std::uint64_t barStart = grid.stepFrame(lastBar, 0U);
    const std::uint64_t lastEnd = phrase.endFrame - std::min(phrase.releaseLeadFrames, phrase.endFrame);
    if (barStart < committedHorizonFrame || lastEnd <= barStart) {
        return false;
    }

    const ChordSpec& lastChord = phrase.chords[lastBar % 4U];
    const std::int32_t rootMidi = chordToneMidi(phrase.scale, lastChord, lastChord.rootDegree);
    const std::int32_t rootPc = ((rootMidi % 12) + 12) % 12;

    const CandidateEvent* prevVettore = nullptr;
    const CandidateEvent* anyVettore = nullptr;
    for (std::size_t i = 0; i < winner.eventCount; ++i) {
        const auto& e = winner.events[i];
        if (e.role != MusicRole::Vettore) {
            continue;
        }
        if (anyVettore == nullptr) {
            anyVettore = &e;
        }
        if (e.sampleFrame < barStart) {
            if (prevVettore == nullptr ||
                e.sampleFrame > prevVettore->sampleFrame ||
                (e.sampleFrame == prevVettore->sampleFrame && e.localEventId > prevVettore->localEventId)) {
                prevVettore = &e;
            }
        }
    }

    std::int32_t prevMidi = rootMidi + 12;
    float velocity = 0.8f;
    float timbreParam = 0.60f;
    if (prevVettore != nullptr) {
        prevMidi = static_cast<std::int32_t>(prevVettore->midiNote);
        velocity = prevVettore->velocity;
        timbreParam = prevVettore->timbreParam;
    } else if (anyVettore != nullptr) {
        velocity = anyVettore->velocity;
        timbreParam = anyVettore->timbreParam;
    }

    const std::int32_t diff = ((prevMidi - rootPc) % 12 + 12) % 12;
    std::int32_t targetMidi = (diff <= 6) ? (prevMidi - diff) : (prevMidi + (12 - diff));

    std::int32_t corpoUpper = (barStart < heldCorpoUntilFrame_) ? heldCorpoUpperMidi_ : -1;
    const std::uint64_t padEnd = phrase.isCrossSectionPadPhrase ? phrase.crossSectionNoteOffFrame : phrase.endFrame;
    for (std::size_t i = 0; i < winner.eventCount; ++i) {
        const auto& e = winner.events[i];
        if (e.role != MusicRole::Corpo) {
            continue;
        }
        const std::uint64_t off = (e.durationFrames > 0U) ? (e.sampleFrame + e.durationFrames) : padEnd;
        if (e.sampleFrame <= barStart && barStart < off) {
            corpoUpper = std::max<std::int32_t>(corpoUpper, static_cast<std::int32_t>(e.midiNote));
        }
    }
    while (corpoUpper >= 0 && targetMidi <= corpoUpper && targetMidi + 12 <= 127) {
        targetMidi += 12;
    }
    targetMidi = std::clamp(targetMidi, 0, 127);

    PhraseCandidate resolved = winner;
    std::size_t kept = 0;
    for (std::size_t i = 0; i < resolved.eventCount; ++i) {
        CandidateEvent ev = resolved.events[i];
        if (ev.role == MusicRole::Vettore) {
            if (ev.sampleFrame >= barStart) {
                continue;
            }
            if (ev.sampleFrame + ev.durationFrames > barStart) {
                ev.durationFrames = static_cast<std::uint32_t>(barStart - ev.sampleFrame);
            }
        }
        resolved.events[kept++] = ev;
    }
    resolved.eventCount = kept;
    resolved.requestedEventCount = kept;
    pushEvent(resolved, makeEvent(barStart, lastEnd, MusicRole::Vettore, targetMidi, velocity, timbreParam, false));
    if (resolved.requestedEventCount > kMaxEventsPerPhrase) {
        return false;
    }
    canonicalizeEvents(resolved);
    resolved.violation = validateHardConstraints(resolved, phrase, committedHorizonFrame, false);
    if (resolved.violation != HardConstraintViolation::None) {
        return false;
    }
    winner = resolved;
    return true;
}

namespace {

// bass-v2-v1 (D-M2-57): the six cells of the prototype V2, one character per eighth note
constexpr std::array<std::array<char, 8>, 6> kBassCells{{
    {'R', '-', '-', 'R', '-', '-', 'O', '-'},
    {'R', '-', 'R', '-', '-', 'F', '-', 'O'},
    {'R', '-', '-', 'F', '-', 'O', '-', 'N'},
    {'-', 'R', '-', '-', 'R', '-', 'O', '-'},
    {'R', '-', '-', '-', '-', '-', '-', 'N'},
    {'-', 'R', '-', 'F', '-', '-', 'R', 'N'},
}};

// Cells of the four bars from the pair (a, b): a, b, a, b' with b' = b + 1 (mod 6), skipping a
std::array<std::uint8_t, 4> bassPhraseCells(std::uint8_t a, std::uint8_t b) noexcept {
    std::uint8_t bs = static_cast<std::uint8_t>((b + 1) % 6);
    if (bs == a) bs = static_cast<std::uint8_t>((bs + 1) % 6);
    return {a, b, a, bs};
}

// Bass register of a pitch class: MIDI 28..39 (E1..D#2)
std::int32_t foldBass(std::int32_t pc) noexcept { return 28 + (((pc - 28) % 12) + 12) % 12; }

std::int32_t pitchClassOf(std::int32_t midi) noexcept { return ((midi % 12) + 12) % 12; }

bool inScale(const ModalScale& scale, std::int32_t pc) noexcept {
    for (std::int32_t d = 0; d < 7; ++d) {
        if (pitchClassOf(degreeToMidiNote(scale, d)) == pc) return true;
    }
    return false;
}

} // namespace

void MusicPlanner::commitBassLine(const PhrasePlan& phrase, const PhraseGrid& grid, const PhraseCandidate& winner,
                                  std::uint64_t committedHorizonFrame, std::uint64_t currentTransportEpoch,
                                  std::vector<MusicIntentEvent>& outIntents, AudioScheduler* scheduler) {
    if (phrase.bassPhraseNumber >= kBassPhraseMemory) return;
    bassPairs_[phrase.bassPhraseNumber].reset();
    if (phrase.bassMode == BassMode::None || !grid.valid() || grid.barCount != 4 || !(phrase.bassBarSeconds > 0.0)) return;
    for (std::uint32_t b = 0; b < grid.barCount; ++b) {
        if (grid.stepsPerBar[b] != 16) return; // bass-v2-v1 is written for 4/4 in sixteenths
    }

    // Kicks of the committed winner on the sixteenth grid
    std::array<std::array<bool, 16>, 4> kick{};
    for (std::size_t i = 0; i < winner.eventCount; ++i) {
        const auto& e = winner.events[i];
        if (e.role != MusicRole::Pulso) continue;
        for (std::uint32_t b = 0; b < 4; ++b) {
            for (std::uint32_t s = 0; s < 16; ++s) {
                if (grid.stepFrame(b, s) == e.sampleFrame) kick[b][s] = true;
            }
        }
    }

    std::array<std::uint8_t, 4> cells{};
    if (phrase.bassMode == BassMode::Cells) {
        std::optional<std::array<std::uint8_t, 2>> pair{};
        if (phrase.bassCopyPairFrom >= 0 && static_cast<std::uint32_t>(phrase.bassCopyPairFrom) < kBassPhraseMemory) {
            pair = bassPairs_[static_cast<std::size_t>(phrase.bassCopyPairFrom)];
        }
        if (!pair.has_value()) {
            const auto prev = (phrase.bassPhraseNumber > 0) ? bassPairs_[phrase.bassPhraseNumber - 1]
                                                            : std::optional<std::array<std::uint8_t, 2>>{};
            // Distance |h/n - 0.36| as the exact fraction |100 h - 36 n| / (100 n); the first strict minimum wins
            std::int64_t bestNum = 0;
            std::int64_t bestDen = 0;
            for (std::uint8_t a = 0; a < 6; ++a) {
                for (std::uint8_t b = 0; b < 6; ++b) {
                    if (a == b || (prev.has_value() && (*prev)[0] == a && (*prev)[1] == b)) continue;
                    std::int64_t h = 0;
                    std::int64_t n = 0;
                    const auto pc = bassPhraseCells(a, b);
                    for (std::uint32_t k = 0; k < 4; ++k) {
                        for (std::uint32_t q = 0; q < 8; ++q) {
                            if (kBassCells[pc[k]][q] == '-') continue;
                            ++n;
                            if (kick[k][2 * q]) ++h;
                        }
                    }
                    const std::int64_t num = std::abs(100 * h - 36 * n);
                    const std::int64_t den = 100 * n;
                    if (bestDen == 0 || num * bestDen < bestNum * den) {
                        bestNum = num;
                        bestDen = den;
                        pair = std::array<std::uint8_t, 2>{a, b};
                    }
                }
            }
        }
        if (!pair.has_value()) return;
        bassPairs_[phrase.bassPhraseNumber] = pair;
        cells = bassPhraseCells((*pair)[0], (*pair)[1]);
    }

    const core::FixedStepAccumulator tickMap{core::FixedStepConfig{
        .internalSampleRate = config_.sampleRate, .simulationHz = config_.simulationHz}};
    const double bar = phrase.bassBarSeconds;
    const double fs = static_cast<double>(config_.sampleRate);
    const std::uint64_t lastEnd = phrase.endFrame - std::min(phrase.releaseLeadFrames, phrase.endFrame);
    const auto emit = [&](std::uint64_t frame, double durSeconds, std::int32_t midi) {
        if (frame < committedHorizonFrame || frame >= lastEnd) return;
        std::uint64_t dur = static_cast<std::uint64_t>(std::max(0.0, std::nearbyint(durSeconds * fs)));
        dur = std::min(dur, lastEnd - frame);
        if (dur == 0) return;
        midi = raiseToAlteredThird(phrase, grid, frame, frame + dur, midi); // no false relation (H-FR, D-M2-49)
        const MusicIntentEvent intent{
            .eventId = nextBassEventId_++,
            .sampleFrame = frame,
            .tick = tickMap.sampleFrameToTick(frame),
            .transportEpoch = currentTransportEpoch,
            .role = MusicRole::Corpo,
            .lane = VoiceLane::Bass,
            .pitchHz = midiNoteToPitchHz(midi),
            .velocity = phrase.bassVelocity,
            .durationFrames = static_cast<std::uint32_t>(dur),
            .timbreParam = kBassTimbre
        };
        outIntents.push_back(intent);
        if (scheduler != nullptr) scheduler->scheduleIntent(intent, currentTransportEpoch);
    };

    for (std::uint32_t k = 0; k < 4; ++k) {
        const std::int32_t root = foldBass(pitchClassOf(degreeToMidiNote(phrase.scale, phrase.chords[k].rootDegree)));
        if (phrase.bassMode == BassMode::Pedal) {
            emit(grid.stepFrame(k, 0), 0.95 * bar, root);
            continue;
        }
        std::array<char, 8> cell = kBassCells[cells[k]];
        if (phrase.bassPhraseNumber % 2 == 1 && k == 0) {
            for (char& ch : cell) ch = (ch == 'O') ? 'F' : (ch == 'F') ? 'O' : ch;
        }
        const std::int32_t next = foldBass(pitchClassOf(degreeToMidiNote(phrase.scale, phrase.chords[(k + 1) % 4].rootDegree)));
        for (std::uint32_t q = 0; q < 8; ++q) {
            if (cell[q] == '-') continue;
            std::uint32_t nq = q + 1;
            while (nq < 8 && cell[nq] == '-') ++nq;
            const double gap = static_cast<double>(nq - q) * bar / 8.0;
            std::int32_t midi = root;
            if (cell[q] == 'O') {
                midi = root + 12;
            } else if (cell[q] == 'F') {
                midi = root + 7;
                if (midi > 45) midi -= 12;
            } else if (cell[q] == 'N') {
                midi = next - 1;
                for (int guard = 0; guard < 12 && !inScale(phrase.scale, pitchClassOf(midi)); ++guard) --midi;
            }
            emit(grid.stepFrame(k, 2 * q), std::min(0.8 * gap, bar / 2.0), midi);
        }
    }
}

} // namespace cymatica::audio
