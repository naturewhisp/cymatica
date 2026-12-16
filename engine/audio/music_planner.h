#pragma once

#include "audio_scheduler.h"
#include "euclidean_rhythm.h"
#include "fixed_step.h"
#include "music_clock.h"
#include "music_intent.h"
#include "music_position.h"
#include "random_key.h"
#include "stable_random.h"
#include "version_ids.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cymatica::audio {

// --- 1. Modal Scales & Tuning (ADR-0003 D-M2-05, INC3-R06) ---

enum class ScaleMode : std::uint8_t {
    Ionian      = 0,
    Dorian      = 1,
    Phrygian    = 2,
    Lydian      = 3,
    Mixolydian  = 4,
    Aeolian     = 5,
    Locrian     = 6
};

struct ModalScale {
    std::int32_t rootMidiNote{62}; // 62 = D4 (D Dorian baseline), 55 = G3 (G Aeolian baseline)
    ScaleMode mode{ScaleMode::Dorian};

    [[nodiscard]] constexpr bool operator==(const ModalScale& other) const noexcept = default;
};

// Returns interval in semitones [0..11] for a mode and degree in [0..6]
[[nodiscard]] constexpr std::int8_t modeInterval(ScaleMode mode, std::uint8_t degree) noexcept {
    constexpr std::array<std::array<std::int8_t, 7>, 7> kIntervals{{
        /* Ionian     */ {0, 2, 4, 5, 7, 9, 11},
        /* Dorian     */ {0, 2, 3, 5, 7, 9, 10},
        /* Phrygian   */ {0, 1, 3, 5, 7, 8, 10},
        /* Lydian     */ {0, 2, 4, 6, 7, 9, 11},
        /* Mixolydian */ {0, 2, 4, 5, 7, 9, 10},
        /* Aeolian    */ {0, 2, 3, 5, 7, 8, 10},
        /* Locrian    */ {0, 1, 3, 5, 6, 8, 10}
    }};
    const auto mIdx = static_cast<std::size_t>(mode) % 7;
    const auto dIdx = static_cast<std::size_t>(degree) % 7;
    return kIntervals[mIdx][dIdx];
}

// Converts scale degree and optional chromatic offset into physical Hz pitch
[[nodiscard]] float degreeToPitchHz(const ModalScale& scale, std::int32_t scaleDegree, std::int8_t chromaticOffset = 0) noexcept;

// Converts scale degree to MIDI note number with floored octave division
[[nodiscard]] std::int32_t degreeToMidiNote(const ModalScale& scale, std::int32_t scaleDegree, std::int8_t chromaticOffset = 0) noexcept;

// Equal-tempered MIDI -> Hz (A4 = 69 = 440 Hz), clamped to the planner's legal pitch range [20, 16000] Hz
[[nodiscard]] float midiNoteToPitchHz(std::int32_t midiNote) noexcept;


// --- 2. Symbolic Motif & Pure Transformations (Spec §16.4, ADR-0003 D-M2-05, INC3-R06) ---

// D-M2-58 (ADR-0008): Pulso plays C2 (MIDI 36) in every section, independent of the section tonic
inline constexpr std::int32_t kPulsoFixedMidi = 36;
inline constexpr std::size_t kMaxMotifNotes = 16;

struct MotifNote {
    std::int16_t scaleDegree{0};       // Degree relative to modal tonic
    std::int8_t chromaticOffset{0};    // Semitone offset (-1, 0, +1)
    std::uint8_t stepOffset{0};        // Subdivision onset [0..31]
    std::uint8_t durationSteps{1};     // Length in subdivisions [1..32]
    float velocity{0.8f};              // Normalized velocity [0.0f..1.0f]
    bool isAnchor{false};              // Harmonic anchor note (protected against chromatic alterations)

    [[nodiscard]] constexpr bool operator==(const MotifNote& other) const noexcept = default;
};

struct Motif {
    std::uint32_t motifId{0};
    std::uint32_t parentMotifId{0};
    MusicRole targetRole{MusicRole::Vettore};
    std::int8_t registerOctaveOffset{0};
    std::uint8_t lengthSteps{16};      // e.g. 16 subdivisions = 1 bar in 4/4
    std::uint8_t noteCount{0};
    std::array<MotifNote, kMaxMotifNotes> notes{};

    [[nodiscard]] constexpr bool operator==(const Motif& other) const noexcept = default;
};

enum class MotifTransformKind : std::uint8_t {
    Identity                = 0,
    ModalTranspose          = 1,
    OctaveShift             = 2,
    Reorchestrate           = 3,
    ContourInversion        = 4,
    EuclideanRhythmVariation = 5,
    ChromaticAlteration     = 6,
    // Chain operations (contract point 5b, D-M2-46): change something audible, are not involutions, stay bounded
    PassingOrnament         = 7, // param = note index: split a note, second half a passing (or upper neighbour) tone
    Liquidation             = 8  // drop the last non-anchor note, the previous note covers its span
};

inline constexpr std::size_t kMotifTransformKindCount = 9;
inline constexpr std::uint8_t kMaxChainMotifNotes = 8; // PassingOrnament leaves a motif with 8 notes unchanged

// Pure transformation functions preserving contour invariants
[[nodiscard]] Motif applyModalTranspose(const Motif& in, std::int16_t degreeDelta) noexcept;
[[nodiscard]] Motif applyContourInversion(const Motif& in, std::int16_t pivotDegree) noexcept;
[[nodiscard]] Motif applyEuclideanRhythmVariation(const Motif& in, std::uint32_t pulses, std::int32_t rotation) noexcept;
[[nodiscard]] Motif applyReorchestration(const Motif& in, MusicRole newRole, std::int8_t octaveDelta) noexcept;
[[nodiscard]] Motif applyChromaticAlteration(const Motif& in, std::uint8_t noteIdx, std::int8_t semitoneDelta) noexcept;

// Distinct, stable derived identifier for a transformed motif (Identity keeps the base id).
[[nodiscard]] std::uint32_t deriveTransformedMotifId(std::uint32_t baseMotifId,
                                                     MotifTransformKind kind,
                                                     std::uint32_t variantIndex) noexcept;

// Mathematical invariant verifiers
[[nodiscard]] bool verifyContourPreserved(const Motif& original, const Motif& transposed) noexcept;
[[nodiscard]] bool verifyInversionSymmetric(const Motif& original, const Motif& inverted, std::int16_t pivot) noexcept;
// Verifies the identity-preserving invariants of `transformed` relative to `base` for the given transform
// kind and parameter (the same parameter recorded in the decision trace). Pure; usable as an oracle.
[[nodiscard]] Motif applyPassingOrnament(const Motif& in, std::uint8_t noteIndex) noexcept;
[[nodiscard]] Motif applyLiquidation(const Motif& in) noexcept;
[[nodiscard]] bool verifyMotifTransformInvariants(const Motif& base, const Motif& transformed,
                                                  MotifTransformKind kind, std::int16_t transformParam) noexcept;


// --- 3. Harmony, Triad Voicing & Open-Pad Leases (ADR-0003 D-M2-04/05, INC3-R02) ---

enum class HarmonicFunction : std::uint8_t {
    Stability   = 0,
    Preparation = 1,
    Tension     = 2,
    Resolution  = 3
};

enum class CadenceGoal : std::uint8_t {
    Sustain         = 0,
    HalfCadence     = 1,
    ModalResolution = 2,
    ContrastShift   = 3
};

struct ChordSpec {
    std::int16_t rootDegree{0};
    std::int16_t thirdDegree{2};
    std::int16_t fifthDegree{4};
    HarmonicFunction function{HarmonicFunction::Stability};
    bool openPadSustain{false}; // chords[0].openPadSustain: Corpo plays one open pad (durationFrames == 0) per phrase
    // Pacchetto 6c (D-M2-49): declared alteration of the third in semitones (0 or +1, e.g. the leading tone of V in
    // Aeolian). Every chord tone goes through chordToneMidi.
    std::int8_t thirdChromaticOffset{0};
};

// Pacchetto 6c (D-M2-49): MIDI note of a chord tone `degree` (root, third or fifth of `chord` in any octave), with the
// declared alteration when the degree is the third
[[nodiscard]] std::int32_t chordToneMidi(const ModalScale& scale, const ChordSpec& chord, std::int32_t degree) noexcept;
// Pitch class (0..11) of the unaltered third of a chord that alters it; -1 when the chord declares no alteration
[[nodiscard]] std::int32_t naturalThirdPitchClass(const ModalScale& scale, const ChordSpec& chord) noexcept;

// Orchestrates a triad across the 2-voice Corpo budget + Trama/Vettore (INC3-R02)
struct TriadVoicing {
    std::int16_t corpoBassDegree{0};    // Corpo voice 0: bass root
    std::int16_t corpoHarmonyDegree{4}; // Corpo voice 1: fifth or third
    std::int16_t upperColorDegree{2};   // Assigned to Trama (arpeggio) or Vettore (anchor)
    bool isThirdInCorpo{false};

    [[nodiscard]] constexpr bool operator==(const TriadVoicing& other) const noexcept = default;
};

// prevCorpoHarmonyDegree: Corpo harmony degree of the previous chord onset, if any (voice leading reference).
[[nodiscard]] TriadVoicing voiceTriad(const ChordSpec& chord,
                                      std::optional<std::int16_t> prevCorpoHarmonyDegree = std::nullopt) noexcept;


// --- 4. Hierarchical Plan: FormPlan -> SectionPlan -> PhrasePlan ---

inline constexpr std::uint32_t kMaxPhraseBars = 4;     // One ChordSpec per bar (chords[b % 4])
inline constexpr std::uint32_t kMaxStepsPerBar = 32;   // Bounded by core::kMaxEuclideanSteps

// Candidate recipe table of a phrase (ADR-0005 D-M2-08). Standard is the Inc-3 table;
// the fixture-m2-4-v1 sections B and A' declare their own tables explicitly.
enum class CandidateRecipeSet : std::uint8_t {
    Standard      = 0,
    ContrastB     = 1, // ModalTranspose and ContourInversion only
    RepriseAPrime = 2  // Motif_0 reprise with anchor-preserving transforms only
};

// fixture-m2-4-v1 final phrase: planner notes end one 120 Hz simulation tick before Stop (ADR-0005 D-M2-08)
inline constexpr std::uint64_t kFixtureM24V1ReleaseLeadFrames = 400;

// Declared metric state of a phrase (R-MET-1, ADR-0007 D-M2-40): only the phrase expander (the director) may displace
// the metre; the displacement is never derived from the candidate index. Ritorno behaves as Ancorato for the planner
// and marks the return of the displacement cycle (R-MET-6).
enum class MetricState : std::uint8_t {
    Ancorato = 0, // Pulso rotation 0: the anchor role articulates beat 1 of every bar (R-MET-2)
    Spostato = 1, // Pulso rotation = pulsoDisplacementSteps, in (0, steps per bar)
    Ritorno  = 2  // as Ancorato; first phrase after a displacement
};

// Origin of the base motif of a phrase (contract point 5, D-M2-45), declared by the phrase expander
enum class MotifSource : std::uint8_t {
    SectionBase          = 0, // the section motif (M2.4 behaviour)
    PreviousWinner       = 1, // the winning motif of the previous planned phrase (derivation chain)
    RecallSectionOpening = 2  // the winning motif of the first phrase of section `recallSection` (reprise)
};

// Bound of the derivation chain: a requested base motif whose degree centroid departs from the section motif by more
// than this many milli-degrees (7 degrees per octave) restarts from the section motif (lineage reset, D-M2-45)
inline constexpr std::int32_t kLineageDriftBoundMilliDegrees = 3000;

// D-M2-57 (ADR-0008): the Corpo bass line bass-v2-v1, the prototype V2 heard by the expert
// (docs/research/experiments/m25_cp3_bass/bass_prototype.py, `line`). Declared per phrase by the phrase expander;
// only the fixture declares it. Cells: one of the six eighth-note cells per bar (R root, O octave, F fifth, N passing
// note towards the next root), the pair of cells of the phrase chosen on the coincidence with the kick (target 0.36).
enum class BassMode : std::uint8_t {
    None  = 0, // no bass in the phrase
    Pedal = 1, // one root per bar, 0.95 bar long
    Cells = 2  // two cells of bass-v2-v1 per phrase, a b a b'
};
// D-M2-56 (ADR-0008): source of the Vettore line of a phrase. Generator: the motif generator and its chain (D-M2-45,
// D-M2-46, D-M2-48). AuthoredT3: the authored table t3-melody-v1 (the N2 motif of four bars with its development,
// confirmed by the expert at CP-3), which replaces the winner's Vettore after selection; everything else of the
// winner, its motif memory and its score stay those of the generator.
enum class MelodySource : std::uint8_t {
    Generator  = 0,
    AuthoredT3 = 1
};
inline constexpr std::size_t kT3PhraseCount = 24;    // 3 sections x 8 phrases of the fixture form
inline constexpr std::size_t kT3MaxNotes = 12;

inline constexpr std::uint32_t kBassPhraseMemory = 32;        // cell pairs remembered per fixture phrase number
inline constexpr std::uint64_t kBassEventIdBase = 1ULL << 40; // own id space: the other events keep their ids
inline constexpr float kBassTimbre = 0.40f;

struct PhrasePlan {
    std::uint32_t sectionIndex{0};
    std::uint32_t phraseIndex{0};
    std::uint32_t startBar{0};
    std::uint32_t barCount{4};
    std::uint64_t startFrame{0};       // Must equal clock.frameAtBar(startBar)
    std::uint64_t endFrame{0};         // Must equal clock.frameAtBar(startBar + barCount)
    ModalScale scale{};
    std::array<ChordSpec, 4> chords{};
    float targetTension{0.0f}; // [0.0f, 1.0f]; quantized once to integer milli-units at planning entry
    MusicRole dominantRole{MusicRole::Vettore};
    CadenceGoal cadenceGoal{CadenceGoal::Sustain};
    std::uint32_t baseMotifId{0};
    bool isCrossSectionPadPhrase{false};
    std::uint64_t crossSectionNoteOffFrame{0};
    bool delayCorpoOnsetByOneBeat{false};
    // Per-phrase role mask and recipe table, declared by the phrase expander (ADR-0005 D-M2-08)
    bool maskTrama{false};
    // Contract point 4 (D-M2-44): Pulso silent in this phrase. Forbidden in Spostato and when Corpo is delayed in bar 0
    // (beat 1 would have no anchor, R-MET-2)
    bool maskPulso{false};
    // Contract point 5 (D-M2-45): origin of the base motif
    MotifSource motifSource{MotifSource::SectionBase};
    std::uint32_t recallSection{0};
    // Pacchetto 6b (D-M2-48): in bar b the Vettore motif moves by melodySequenceOffset(phrase, b) scale degrees
    // (melodic sequence on the chord roots, AURA source notes A2/A3)
    bool melodyFollowsChords{false};
    CandidateRecipeSet recipeSet{CandidateRecipeSet::Standard};
    // Declared metric state and Pulso displacement in grid steps (R-MET-1); default anchored
    MetricState metricState{MetricState::Ancorato};
    std::int32_t pulsoDisplacementSteps{0};
    // Explicit planner release this many frames before endFrame (final phrase before Stop); 0 = none
    std::uint64_t releaseLeadFrames{0};
    // D-M2-56: source of the Vettore line, and the phrase of t3-melody-v1 (section x 8 + phrase) when authored
    MelodySource melodySource{MelodySource::Generator};
    std::uint32_t melodyTablePhrase{0};
    // D-M2-57: bass line of the phrase
    BassMode bassMode{BassMode::None};
    std::uint32_t bassPhraseNumber{0};  // < kBassPhraseMemory: pair memory slot, O/F swap parity, previous pair
    std::int32_t bassCopyPairFrom{-1};  // reuse the cell pair of this phrase number when it has one (A' recalls A)
    float bassVelocity{0.85f};          // the calibrated level of the section (bass -3 LU under Corpo)
    double bassBarSeconds{2.0};         // 4 x 60 / BPM, the prototype's bar length (note durations)
    // Opt-in, off by default: when true and melodySource == MelodySource::Generator, replaces Vettore in the final
    // bar with a sustained note on the chord tonic (D-M3-04 / NT-13). Decoupled from CadenceGoal::ModalResolution so
    // M2 fixtures and goldens stay unchanged.
    bool resolveFinalBarToTonic{false};
};

// Pacchetto 6b (D-M2-48): scale-degree offset of bar `bar` when the melody follows the chords: the chord root of the
// bar minus the root of bar 0, folded to the nearest value in [-3, +3]; 0 when the phrase does not declare it
[[nodiscard]] std::int32_t melodySequenceOffset(const PhrasePlan& phrase, std::uint32_t bar) noexcept;

struct SectionPlan {
    std::uint32_t sectionIndex{0};
    std::uint32_t startBar{0};
    std::uint32_t barCount{32};
    TempoMap tempoMap{};
    ModalScale scale{};
    float baseTension{0.2f};
    Motif sectionMotif{};
    bool sustainPadIntoNextSection{false};
};

inline constexpr std::size_t kMaxSections = 8;

// Contract point 6 (D-M2-47): one path of the closed authored table fixture-variants-v1. Alternative 0 of every
// dimension is the authored reference profile, which the reference fixture always uses.
struct FixtureVariant {
    std::uint8_t aTramaEntry{4};          // first A phrase with Trama: 4, 2, 6 or 3 (A' mirrors it)
    std::uint8_t bDisplacementStart{12};  // first displaced B phrase: 12, 10, 11 or 13
    std::int8_t aPrimeKickRest{22};       // A' phrase without Pulso: 22, 21, 20 or -1 (none)
    bool auraMotifA{false};               // opening motif of A and A': the AURA cell instead of the authored motif
    bool auraMotifB{false};               // opening motif of B: the AURA cell instead of the authored motif
    // Pacchetto 6c (D-M2-49): harmony of B. 0 = i-VI-VII-i (reference); 1 = i-VI-iv-v, cadence i-iv-v-i;
    // 2 = i-VI-iv-V with the leading tone, cadence i-iv-V-i
    std::uint8_t bHarmony{0};
    // D-M2-56 (ADR-0008): melody of Vettore. 0 = the generator; 1 = the authored table t3-melody-v1 (reference)
    std::uint8_t melody{1};

    [[nodiscard]] constexpr bool operator==(const FixtureVariant& other) const noexcept = default;
};
inline constexpr FixtureVariant kFixtureReferenceVariant{};
inline constexpr std::uint8_t kVariantBHarmonyCount = 3;
inline constexpr std::uint8_t kVariantMelodyCount = 2;
inline constexpr std::array<std::uint8_t, 4> kVariantTramaEntries{4, 2, 6, 3};
inline constexpr std::array<std::uint8_t, 4> kVariantDisplacementStarts{12, 10, 11, 13};
inline constexpr std::array<std::int8_t, 4> kVariantKickRests{22, 21, 20, -1};
inline constexpr std::uint64_t kVariantDecisionBase = 0xC6000000ULL; // decision id of dimension d = base + d

struct FormPlan {
    std::size_t sectionCount{0};
    std::array<SectionPlan, kMaxSections> sections{};
};


// --- 5. Candidate Generation, Validation, Integer Scoring & Tie-Break (INC3-R01..R05) ---

inline constexpr std::size_t kMinCandidates = 4;
inline constexpr std::size_t kMaxCandidates = 8;
// Max NoteOn events per phrase candidate. Each NoteOn produces exactly one NoteOff (scheduled from its
// duration or an explicit planner NoteOff for open pads), so a phrase commits at most 2x this many SPSC events.
inline constexpr std::size_t kMaxEventsPerPhrase = 128;
// Hard constraint: SPSC events (NoteOn + NoteOff) whose frame lies within any lookahead window
// [t, t + lookaheadFrames) of one candidate. Half the 256-slot engine SPSC (ADR-0003 D-M2-03).
inline constexpr std::size_t kMaxSpscEventsPerLookaheadWindow = 128;

// One Vettore note moved to a chord tone by contract point 2 (D-M2-42): bar of the phrase, index of the note in the
// winning motif, semitone offset applied to the motif pitch. The trace keeps every adaptation so that the realized
// Vettore notes stay explained by the winning motif plus these offsets (motif invariance, replay).
struct VettoreAdaptation {
    std::uint8_t bar{0};
    std::uint8_t noteIndex{0};
    std::int8_t semitones{0};

    [[nodiscard]] constexpr bool operator==(const VettoreAdaptation& other) const noexcept = default;
};
inline constexpr std::size_t kMaxVettoreAdaptations = kMaxPhraseBars * kMaxMotifNotes;

enum class HardConstraintViolation : std::uint8_t {
    None                            = 0,
    InvalidParameters               = 1,
    SimultaneousOnsetLimitExceeded  = 2, // >= 3 NoteOns of one role at exact same sampleFrame
    CommitmentHorizonViolation      = 3, // event before committed horizon or outside phrase
    SpscCapacityExceeded            = 4, // > kMaxEventsPerPhrase NoteOns, or > 128 SPSC events in a lookahead window
    StructuralInvariantViolation    = 5, // phrase plan inconsistent with MusicClock, unsupported grid, empty level
};

struct CandidateEvent {
    std::uint32_t localEventId{0};     // Canonical index inside the candidate (after canonical sort)
    std::uint64_t sampleFrame{0};
    MusicRole role{MusicRole::Pulso};
    std::int16_t midiNote{60};         // Integer pitch (canonical sort key and oracle reference)
    float pitchHz{220.0f};             // midiNoteToPitchHz(midiNote)
    float velocity{1.0f};
    std::uint32_t durationFrames{0};   // 0 = open pad (explicit planner NoteOff at phrase end)
    float timbreParam{0.0f};
    bool isOpenPad{false};
};

// Integer scoring features (all values deterministic integers, no float in the score path)
struct CandidateFeatures {
    std::int32_t voiceLeadingDistance{0};   // Sum of |scale-degree| moves of the Corpo voices across chord onsets
    std::int32_t tensionEstimateMilli{0};   // Estimated phrase tension in milli-units [0..1000]
    std::int32_t anchorFidelityMilli{0};    // Preserved motif anchors / total anchors in milli-units
    std::int32_t onsetDensityMilli{0};      // Pulso+Trama+Vettore NoteOns per bar in milli-onsets
    std::uint32_t simulatedSteals{0};       // Rule-2 steals of held (non-released) voices

    [[nodiscard]] constexpr bool operator==(const CandidateFeatures& other) const noexcept = default;
};

enum class CorpoVoicingPolicy : std::uint8_t {
    VoiceLed   = 0, // voiceTriad with voice leading from the previous chord onset
    RootFifth  = 1  // voiceTriad without reference (root + fifth in Corpo)
};

class SimulatedVoiceTracker;

struct PhraseCandidate {
    std::uint64_t candidateId{0};      // (section << 40) | (phrase << 8) | candidateIndex; no overflow for phrase < 2^32
    std::uint8_t candidateIndex{0};
    MotifTransformKind transformKind{MotifTransformKind::Identity};
    std::int16_t transformParam{0};
    Motif transformedMotif{};
    CorpoVoicingPolicy voicingPolicy{CorpoVoicingPolicy::VoiceLed};
    TriadVoicing voicing{};            // Voicing of the first chord onset
    std::optional<TriadVoicing> lastCorpoVoicing{}; // Voicing of the last Corpo onset (voice-leading state)
    std::uint32_t pulsoPulses{4};
    std::int32_t pulsoRotation{0};
    std::uint32_t tramaPulses{6};
    std::int32_t tramaRotation{2};
    std::uint32_t tramaSustainSteps{1};
    std::size_t requestedEventCount{0}; // NoteOns the generator wanted to emit (never silently truncated)
    std::size_t eventCount{0};          // NoteOns stored in `events` (== requested when <= capacity)
    std::array<CandidateEvent, kMaxEventsPerPhrase> events{};
    HardConstraintViolation violation{HardConstraintViolation::None};
    CandidateFeatures features{};
    std::int32_t scoreFixedPoint{0};    // 0..100000 deterministic integer score
    std::uint64_t tieBreakHash{0};
    std::uint32_t simulatedStealsCount{0};
    std::uint32_t corpoDyadRepairedBars{0}; // Bars whose Corpo upper voice the dyad repair swapped (C1c)
    std::uint32_t vettoreAdaptedNotes{0};   // Vettore notes moved to a chord tone (contract point 2)
    std::array<VettoreAdaptation, kMaxVettoreAdaptations> vettoreAdaptations{};
};

enum class FallbackKind : std::uint8_t {
    None            = 0,
    RarefiedMotif   = 1, // L1: Vettore motif anchors + Pulso downbeats (from the committed horizon)
    PadSustainOnly  = 2, // L2: Corpo root + fifth sustained to the phrase end
    SilentRecovery  = 3  // L3: zero new events emitted (INC3-R03)
};

inline constexpr std::size_t kFallbackLevelCount = 3;

struct CandidateTraceEntry {
    std::uint64_t candidateId{0};
    MotifTransformKind transformKind{MotifTransformKind::Identity};
    std::int16_t transformParam{0};
    std::uint32_t motifId{0};
    HardConstraintViolation violation{HardConstraintViolation::None};
    std::int32_t score{0};
    std::uint64_t tieBreakHash{0};
    std::uint32_t simulatedSteals{0};
    std::uint32_t eventCount{0};
    CandidateFeatures features{};

    [[nodiscard]] constexpr bool operator==(const CandidateTraceEntry& other) const noexcept = default;
};

// Replayable decision record (Spec §15.5, ADR-0002): together with the PhrasePlan and MusicClock it
// identifies every candidate considered, why it was rejected or scored, and which one was committed.
struct PhraseDecisionTrace {
    std::uint64_t decisionId{0};          // deriveDecisionId(section, phrase, startBar, kPhraseDecisionSlot, policy)
    std::uint64_t tieBreakDecisionId{0};  // deriveDecisionId(..., kTieBreakDecisionSlot, policy)
    std::uint64_t runSeed{0};
    std::uint32_t policyVersion{0};
    std::uint32_t scoringProfileVersion{0};
    std::uint32_t sectionIndex{0};
    std::uint32_t phraseIndex{0};
    std::uint32_t startBar{0};
    std::int32_t targetTensionMilli{0};
    HardConstraintViolation planViolation{HardConstraintViolation::None};
    std::uint32_t candidatesGenerated{0};
    std::uint32_t candidatesValid{0};
    std::array<CandidateTraceEntry, kMaxCandidates> candidates{};
    std::uint64_t winningCandidateId{0};
    std::int32_t winningScore{0};
    MotifTransformKind winningTransformKind{MotifTransformKind::Identity};
    std::int16_t winningTransformParam{0};
    std::uint32_t baseMotifId{0};
    Motif baseMotif{};
    Motif winningMotif{};
    std::uint32_t tiedTopCandidates{0};   // Valid candidates sharing the top score (>1 => tie-break decided)
    bool fallbackTriggered{false};
    FallbackKind fallbackKind{FallbackKind::None};
    std::array<HardConstraintViolation, kFallbackLevelCount> fallbackLevelViolations{};
    std::uint8_t fallbackLevelsAttempted{0}; // Entries of fallbackLevelViolations beyond this count were not tried
    std::uint64_t firstEventId{0};
    std::size_t finalEventCount{0};
    std::uint32_t plannerNoteOffCount{0};
    // Contract point 1, variant C1c (D-M2-41): Corpo dyad repair applied to the winner after selection
    std::uint32_t corpoDyadRepairedBars{0};
    bool corpoDyadRepairRejected{false};   // the repaired winner violated a hard constraint; unrepaired winner kept
    // Contract point 2 (D-M2-42): Vettore notes of the winner moved to a chord tone after the dyad repair
    std::uint32_t vettoreAdaptedNotes{0};
    std::array<VettoreAdaptation, kMaxVettoreAdaptations> vettoreAdaptations{}; // first vettoreAdaptedNotes entries
    // Contract point 3 (D-M2-43): octave shift of the winner's Vettore when it is the dominant role, and whether even
    // +24 left less than half of its notes above the sounding Corpo upper voice
    std::int8_t vettoreRegisterShift{0};
    bool vettoreRegisterUnmet{false};
    // Contract point 5 (D-M2-45): trace index whose winning motif is this phrase's base (-1: the section motif), and
    // whether the requested source was refused by the drift bound (restart from the section motif)
    std::int32_t baseSourcePhrase{-1};
    bool lineageReset{false};
    // Pacchetto 6b (D-M2-48): the phrase melody follows the chord roots bar by bar
    bool melodyFollowsChords{false};
    // D-M2-56 (ADR-0008): origin of the committed Vettore line (0 = the generator, 1 = the authored table t3-melody-v1),
    // table notes moved off a clash with the Corpo dyad, and whether the table phrase was refused by a hard constraint
    std::uint8_t melodySource{0};
    std::uint32_t melodyMovedNotes{0};
    bool melodyTableRejected{false};
    // D-M3-04 / ADR-0011 P-12: opt-in final-bar tonic resolution on Generator phrases
    bool finalBarTonicResolved{false};
    bool finalBarTonicRejected{false};

    [[nodiscard]] constexpr bool operator==(const PhraseDecisionTrace& other) const noexcept = default;
};

// Explicit planner NoteOff scheduled for an open pad (ADR-0003 D-M2-04 §4)
struct PlannedNoteOff {
    std::uint64_t eventId{0};
    MusicRole role{MusicRole::Corpo};
    std::uint64_t sampleFrame{0};
    std::uint64_t transportEpoch{0};

    [[nodiscard]] constexpr bool operator==(const PlannedNoteOff& other) const noexcept = default;
};

// Simulated voice state for cross-phrase tracking (INC3-R02)
struct SimulatedVoiceSlot {
    bool active{false};               // Sounding (held or in release tail)
    MusicRole role{MusicRole::Pulso};
    std::uint64_t eventId{0};
    std::uint64_t startFrame{0};
    std::uint64_t noteOffFrame{0};    // Nominal NoteOff (start + duration); 0 = open pad (explicit NoteOff)
    std::uint64_t expireFrame{0};     // End of the release tail (valid while inRelease)
    float pitchHz{220.0f};
    bool inRelease{false};
};

class SimulatedVoiceTracker {
public:
    static constexpr std::size_t kTotalSlots = 8;
    static constexpr std::size_t kSlotsPerRole = 2;
    static constexpr std::uint64_t kReleaseTailFrames = 96; // 2 ms de-click tail @ 48 kHz (ADR-0003 D-M2-04)

    SimulatedVoiceTracker() noexcept = default;

    // Advances nominal NoteOffs (held -> release) and release tails (release -> idle) up to `frame`.
    void updateAtFrame(std::uint64_t frame) noexcept;
    // Number of held (not released) voices of `role` at `frame`.
    [[nodiscard]] std::uint32_t activeCountForRole(MusicRole role, std::uint64_t frame) const noexcept;
    // Simulates voice allocation/stealing according to Rules 0-2 (ADR-0003 D-M2-04)
    // Returns slot index [0..7], sets wasStolen to true if any steal (Rule 1 or Rule 2) occurred.
    int simulateNoteOn(MusicRole role, std::uint64_t eventId, std::uint64_t sampleFrame,
                       std::uint32_t durationFrames, float pitchHz, bool& wasStolen) noexcept;
    void simulateNoteOff(MusicRole role, std::uint64_t eventId, std::uint64_t sampleFrame) noexcept;
    void reset() noexcept;

    [[nodiscard]] const std::array<SimulatedVoiceSlot, kTotalSlots>& slots() const noexcept { return slots_; }
    // Monotonic count of Rule-2 steals (held voice, not in release) simulated so far.
    [[nodiscard]] std::uint32_t heldVoiceSteals() const noexcept { return heldVoiceSteals_; }
    [[nodiscard]] std::uint64_t lastUpdatedFrame() const noexcept { return lastUpdatedFrame_; }

private:
    std::array<SimulatedVoiceSlot, kTotalSlots> slots_{};
    std::uint32_t heldVoiceSteals_{0};
    std::uint64_t lastUpdatedFrame_{0};
};


// --- 6. Versioned Scoring Profile (experimental initial profile, NOT validated values) ---

// All weights and feature constants of the deterministic integer score live here. Changing any value
// requires bumping `versionId` (the version is recorded in every decision trace and in the golden test).
struct PlannerScoringProfile {
    std::uint32_t versionId{0};
    const char* name{""};
    // Weights of the four 0..1000 sub-scores (sum 100 -> max total 100000) and the steal penalty
    std::int32_t weightVoiceLeading{0};
    std::int32_t weightTension{0};
    std::int32_t weightMotif{0};
    std::int32_t weightRhythm{0};
    std::int32_t penaltyPerSteal{0};                 // Total-score points per Rule-2 steal
    // Voice leading: sub-score points lost per scale degree moved
    std::int32_t voiceLeadingPenaltyPerDegree{0};
    // Tension estimate components (milli-units)
    std::array<std::int32_t, kMotifTransformKindCount> transformTensionMilli{};
    std::uint32_t densityBaselinePulses{0};          // Pulso + Trama pulses per bar with zero density tension
    std::int32_t tensionPerExtraPulseMilli{0};
    std::int32_t tensionPerRegisterDegreeMilli{0};   // per mean Vettore scale degree above the tonic
    std::array<std::int32_t, 4> harmonicFunctionTensionMilli{}; // Stability, Preparation, Tension, Resolution
    // Rhythmic density balance
    std::int32_t targetOnsetsPerBarMilli{0};
    std::int32_t rhythmPenaltyPerOnset{0};           // sub-score points lost per onset/bar of deviation
};

// Version 2 (M2.5.3-4 contract point 5b, D-M2-46): adds the tension of the two chain operations; every other value
// is the one of planner-scoring-v1-experimental (version 1, M2.4 to point 5)
inline constexpr PlannerScoringProfile kPlannerScoringProfileV2{
    .versionId = 2,
    .name = "planner-scoring-v2-experimental",
    .weightVoiceLeading = 25,
    .weightTension = 25,
    .weightMotif = 25,
    .weightRhythm = 25,
    .penaltyPerSteal = 2500,
    .voiceLeadingPenaltyPerDegree = 40,
    //                      Identity, Transpose, Octave, Reorch, Inversion, Euclid, Chromatic, Ornament, Liquidation
    .transformTensionMilli = {0,      150,       120,    100,    250,       200,    300,       180,      50},
    .densityBaselinePulses = 10,
    .tensionPerExtraPulseMilli = 50,
    .tensionPerRegisterDegreeMilli = 15,
    .harmonicFunctionTensionMilli = {0, 150, 350, 50},
    .targetOnsetsPerBarMilli = 13000,
    .rhythmPenaltyPerOnset = 100,
};


// --- 7. MusicPlanner Class (Coordinator Thread Only) ---

// Decision slots of StreamId::MusicForm (deriveDecisionId decisionSlot argument), one per draw kind.
inline constexpr std::uint32_t kPhraseDecisionSlot = 0;   // Phrase decision identity (trace key, no draw)
inline constexpr std::uint32_t kTieBreakDecisionSlot = 1; // Tie-break hash among equal-score candidates

// Policy version of the planner (ADR-0007 D-M2-38, E2): part of the tie-break keys and of every decision trace.
// 1.0.1.0 = M2.4 planner; 1.0.2.0 = M2.5.3-4 planner (F3 boundary continuity onwards). Only the planner's version
// changes: RunRecord and SeedBank keep core::DEFAULT_POLICY_VERSION_ID.
inline constexpr core::PolicyVersionId kPlannerPolicyVersion{1, 0, 2, 0};

struct MusicPlannerConfig {
    std::uint64_t runSeed{1337ULL};
    core::PolicyVersionId policyVersion{kPlannerPolicyVersion};
    std::uint32_t candidateCount{6}; // Default 6, allowed [4, 8]
    std::uint32_t sampleRate{48000}; // Must equal the planning MusicClock internal rate
    std::uint32_t simulationHz{core::FixedStepConfig{}.simulationHz}; // Fixed-step tick rate (MusicIntentEvent::tick)
    std::uint64_t lookaheadFrames{AudioSchedulerConfig{}.lookaheadFrames}; // Window of the SPSC density constraint
    // Contract point 2 (D-M2-42): the winner's Vettore reads the chord after selection; false = ablation (C1c plan)
    bool vettoreReadsChord{true};
    // CP-3 I3 offline prototype (V1): the Corpo bass voice sounds one octave lower; selection and scores unchanged
    bool corpoBassOctaveDown{false};
};

class MusicPlanner {
public:
    explicit MusicPlanner(const MusicPlannerConfig& config = {}) noexcept;

    // Plan composition
    void setFormPlan(const FormPlan& form) noexcept;
    [[nodiscard]] const FormPlan& formPlan() const noexcept { return formPlan_; }

    // Generates events for a phrase plan given the Coordinator planning clock (tempo map(s) already set)
    // and the committed horizon. Every onset/duration is derived from clock.frameAtBeatStep()/frameAtBar().
    // Emits planned MusicIntentEvent items (canonical order, sequential eventIds) and, when a scheduler is
    // given, stages them plus the explicit open-pad NoteOffs. The simulated voice state is advanced
    // identically whether or not a scheduler is passed.
    void planPhrase(const PhrasePlan& phrase,
                    const MusicClock& clock,
                    std::uint64_t committedHorizonFrame,
                    std::uint64_t currentTransportEpoch,
                    std::vector<MusicIntentEvent>& outIntents,
                    AudioScheduler* scheduler = nullptr);

    // Builds a PhrasePlan of `section` whose bar/frame boundaries are derived from `clock`.
    [[nodiscard]] static PhrasePlan makePhrasePlan(const MusicClock& clock,
                                                   const SectionPlan& section,
                                                   std::uint32_t phraseIndex,
                                                   const std::array<ChordSpec, 4>& chords,
                                                   CadenceGoal cadenceGoal) noexcept;

    // Factory profiles
    [[nodiscard]] static FormPlan makeFixtureM24V1Form() noexcept;   // 96 bars A-B-A' (~182.86s), reference variant
    [[nodiscard]] static FormPlan makeFixtureM24V1Form(const FixtureVariant& variant) noexcept;
    // Contract point 6 (D-M2-47): the path of fixture-variants-v1 drawn from the seed on StreamId::Director
    [[nodiscard]] static FixtureVariant drawFixtureVariant(std::uint64_t runSeed, core::PolicyVersionId policy) noexcept;
    [[nodiscard]] static std::optional<MusicClock> makeFixtureM24V1Clock() noexcept;
    [[nodiscard]] static std::array<PhrasePlan, 24> makeFixtureM24V1Phrases(const MusicClock& clock) noexcept;
    [[nodiscard]] static std::array<PhrasePlan, 24> makeFixtureM24V1Phrases(const MusicClock& clock,
                                                                         const FixtureVariant& variant) noexcept;
    [[nodiscard]] static FormPlan makePlannerProbeV1Form() noexcept; // 8 bars A-B test (~14.86s)
    // Planning clock of planner_probe_v1: section A tempo map, section B tempo map at frameAtBar(4).
    [[nodiscard]] static std::optional<MusicClock> makePlannerProbeV1Clock() noexcept;
    // The two phrases of planner_probe_v1 (A: per-bar chords, B: open pad), built from `clock`.
    [[nodiscard]] static std::array<PhrasePlan, 2> makePlannerProbeV1Phrases(const MusicClock& clock) noexcept;
    [[nodiscard]] static Motif makeDorianBaseMotif() noexcept;
    [[nodiscard]] static Motif makeAeolianBaseMotif() noexcept;
    // The AURA cell 0 . 0 2 4 . 3 2 in eighths (docs/research/AURA_Music_Source_Notes.md, A1), in Dorian / Aeolian
    [[nodiscard]] static Motif makeDorianAuraMotif() noexcept;
    [[nodiscard]] static Motif makeAeolianAuraMotif() noexcept;
    [[nodiscard]] static Motif resolveBaseMotif(std::uint32_t baseMotifId, const ModalScale& scale) noexcept;

    // Accessors & Telemetry
    [[nodiscard]] const MusicPlannerConfig& config() const noexcept { return config_; }
    [[nodiscard]] std::uint64_t nextEventId() const noexcept { return nextEventId_; }
    [[nodiscard]] std::size_t decisionTraceCount() const noexcept { return traces_.size(); }
    [[nodiscard]] const std::vector<PhraseDecisionTrace>& decisionTraces() const noexcept { return traces_; }
    [[nodiscard]] const std::vector<PlannedNoteOff>& plannedNoteOffs() const noexcept { return plannedNoteOffs_; }
    [[nodiscard]] std::uint32_t totalFallbacksTriggered() const noexcept { return totalFallbacks_; }
    [[nodiscard]] const SimulatedVoiceTracker& voiceTracker() const noexcept { return voiceTracker_; }

    void reset(std::uint64_t newSeed = 0) noexcept;

    // Checkpoint & rollback API for mutable planning horizon (ADR-0005 D-M2-09, INC4-R01)
    struct PlannerCheckpoint {
        SimulatedVoiceTracker voiceTracker{};
        std::optional<TriadVoicing> lastCorpoVoicing{};
        std::optional<std::array<std::int32_t, 4>> lastPatterns{};
        std::int32_t heldCorpoUpperMidi{-1};
        std::array<std::int16_t, 4> heldCorpoPad{-1, -1, -1, -1};
        std::uint64_t heldCorpoUntilFrame{0};
        std::optional<Motif> lastWinnerMotif{};
        std::int32_t lastWinnerTrace{-1};
        std::array<std::optional<Motif>, kMaxSections> sectionOpeningMotif{};
        std::array<std::int32_t, kMaxSections> sectionOpeningTrace{};
        std::uint64_t nextEventId{1};
        std::array<std::optional<std::array<std::uint8_t, 2>>, kBassPhraseMemory> bassPairs{};
        std::uint64_t nextBassEventId{kBassEventIdBase};
        std::uint32_t totalFallbacks{0};
        std::size_t traceCount{0};
        std::size_t plannedNoteOffCount{0};
    };
    [[nodiscard]] PlannerCheckpoint createCheckpoint() const noexcept;
    void restoreCheckpoint(const PlannerCheckpoint& cp) noexcept;

    // Candidate selection logic exposed for testing (INC3-R05). `tieBreakDecisionId` is the
    // kTieBreakDecisionSlot decision id; hashes use config().runSeed and config().policyVersion.
    [[nodiscard]] PhraseCandidate selectWinningCandidate(
        std::vector<PhraseCandidate>& candidates,
        std::uint64_t tieBreakDecisionId
    ) const noexcept;

    // Hard-constraint validation exposed for testing (ADR-0003 D-M2-05 §5). `candidate.events` must be in
    // canonical order. allowEmpty admits zero events (L3 SilentRecovery only).
    [[nodiscard]] HardConstraintViolation validateHardConstraints(
        const PhraseCandidate& candidate,
        const PhrasePlan& phrase,
        std::uint64_t committedHorizonFrame,
        bool allowEmpty
    ) const noexcept;

    // Tie-break hash of one candidate (StreamId::MusicForm, explicit policy version).
    [[nodiscard]] std::uint64_t tieBreakHash(std::uint64_t tieBreakDecisionId, std::uint64_t candidateId) const noexcept;

private:
    struct PhraseGrid;

    MusicPlannerConfig config_{};
    FormPlan formPlan_{};
    SimulatedVoiceTracker voiceTracker_{};
    std::optional<TriadVoicing> lastCorpoVoicing_{};
    // F3 (policy 1.0.2.0): Euclidean parameters of the last committed phrase {pulso pulses, pulso rotation, trama
    // pulses, trama rotation}, carried into the first phrase of the next section
    std::optional<std::array<std::int32_t, 4>> lastPatterns_{};
    // Contract point 3 (D-M2-43): upper voice of a Corpo open pad still sounding into the next phrase, and its end
    std::int32_t heldCorpoUpperMidi_{-1};
    // D-M2-56: every Corpo dyad note of the open pad held into the next phrase (the T3 clash rule reads all of them)
    std::array<std::int16_t, 4> heldCorpoPad_{-1, -1, -1, -1};
    std::uint64_t heldCorpoUntilFrame_{0};
    // Contract point 5 (D-M2-45): fixed-capacity motif memory, the previous winner and the opening winner per section
    std::optional<Motif> lastWinnerMotif_{};
    std::int32_t lastWinnerTrace_{-1};
    std::array<std::optional<Motif>, kMaxSections> sectionOpeningMotif_{};
    std::array<std::int32_t, kMaxSections> sectionOpeningTrace_{};
    std::uint64_t nextEventId_{1};
    // D-M2-57: cell pair of each fixture phrase number, and the id space of the bass events
    std::array<std::optional<std::array<std::uint8_t, 2>>, kBassPhraseMemory> bassPairs_{};
    std::uint64_t nextBassEventId_{kBassEventIdBase};
    std::uint32_t totalFallbacks_{0};
    std::vector<PhraseDecisionTrace> traces_{};
    std::vector<PlannedNoteOff> plannedNoteOffs_{};

    // D-M2-56: replaces the winner's Vettore with the phrase of t3-melody-v1; false when refused (generator kept)
    bool applyMelodyTable(const PhrasePlan& phrase, const PhraseGrid& grid, std::uint64_t committedHorizonFrame,
                          PhraseCandidate& winner, PhraseDecisionTrace& trace) const;

    // D-M3-04 / NT-13: replaces Vettore in the final bar with a sustained tonic note when opt-in is enabled
    bool applyFinalBarTonicResolution(const PhrasePlan& phrase, const PhraseGrid& grid,
                                      std::uint64_t committedHorizonFrame, PhraseCandidate& winner) const noexcept;

    // D-M2-57: commits the bass line of the phrase after the winner (its kicks choose the cell pair)
    void commitBassLine(const PhrasePlan& phrase, const PhraseGrid& grid, const PhraseCandidate& winner,
                        std::uint64_t committedHorizonFrame, std::uint64_t currentTransportEpoch,
                        std::vector<MusicIntentEvent>& outIntents, AudioScheduler* scheduler);

    // repairDyadOfCandidate >= 0: generate only that candidate index, with the Corpo dyad repair of contract point 1
    // (variant C1c, D-M2-41); -1: every candidate, without repair (selection)
    void generateCandidates(const PhrasePlan& phrase,
                            const PhraseGrid& grid,
                            const Motif& baseMotif,
                            std::vector<PhraseCandidate>& outCandidates,
                            std::int32_t repairDyadOfCandidate = -1,
                            bool chainRecipes = false) const; // contract point 5b: base from the previous winner

    void buildFallbackLevel(FallbackKind level,
                            const PhrasePlan& phrase,
                            const PhraseGrid& grid,
                            const Motif& baseMotif,
                            std::uint64_t committedHorizonFrame,
                            PhraseCandidate& out) const noexcept;

    // Simulates the candidate's NoteOn/NoteOff stream (time order) on `tracker`, returns Rule-2 steals.
    // Provisional event ids are firstEventId + canonical index (equal to the final ids if committed).
    [[nodiscard]] std::uint32_t simulateCandidate(const PhraseCandidate& candidate,
                                                  const PhrasePlan& phrase,
                                                  std::uint64_t firstEventId,
                                                  SimulatedVoiceTracker& tracker) const noexcept;

    [[nodiscard]] std::int32_t scoreCandidateFixedPoint(
        const PhraseCandidate& candidate,
        std::int32_t targetTensionMilli
    ) const noexcept;
};

} // namespace cymatica::audio
