#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

// What the pattern generator knows about a phrase of music (D-M3-04, M3_0_Music_Decisions_Proposal 1.2).
// Plain data, no audio header: cymatica_audio fills it (M3.2e), cymatica_generation reads it (M3.3).
namespace cymatica::core {

inline constexpr std::uint32_t kPhraseMusicContextSchemaVersion = 1;
inline constexpr std::size_t kMusicRoleCount = 4; // Pulso, Corpo, Trama, Vettore, in the order of audio::MusicRole
inline constexpr std::size_t kPhraseBars = 4;
inline constexpr std::size_t kMaxPhraseSlots = 2;
inline constexpr std::size_t kLeadSixteenths = 16;
inline constexpr std::size_t kMaxPhraseSixteenths = 128;
inline constexpr std::size_t kGridSixteenthCount = kLeadSixteenths + kMaxPhraseSixteenths + 1;

// Values equal to the planner enums; engine/audio/music_pattern_bridge.h asserts it.
enum class PhraseCadenceGoal : std::uint8_t { Sustain = 0, HalfCadence = 1, ModalResolution = 2, ContrastShift = 3 };
enum class PhraseMetricState : std::uint8_t { Ancorato = 0, Spostato = 1, Ritorno = 2 };
enum class PhraseBassMode : std::uint8_t { None = 0, Pedal = 1, Cells = 2 };
enum class PhraseMotifOrigin : std::uint8_t { SectionBase = 0, PreviousWinner = 1, RecallSectionOpening = 2 };
enum class PhraseMotifTransform : std::uint8_t {
    Identity = 0,
    ModalTranspose = 1,
    OctaveShift = 2,
    Reorchestrate = 3,
    ContourInversion = 4,
    EuclideanRhythmVariation = 5,
    ChromaticAlteration = 6,
    PassingOrnament = 7,
    Liquidation = 8
};

struct PhraseMusicContext {
    // Coordinates
    std::uint32_t schemaVersion{kPhraseMusicContextSchemaVersion};
    std::uint32_t sectionIndex{0};
    std::uint32_t phraseIndex{0};       // inside the section
    std::uint32_t globalPhraseIndex{0}; // inside the level
    std::uint32_t startBar{0};
    std::uint32_t barCount{kPhraseBars};
    std::uint8_t slotCount{0};          // 1 or 2
    std::uint8_t barsPerSlot{0};        // 4 or 2

    // Grid of sixteenths at 48 kHz. Index 16 is startFrame; the valid ones are
    // [16 - leadSixteenthCount, 16 + phraseSixteenthCount], the last being endFrame. The others are 0.
    std::uint32_t leadSixteenthCount{0};   // [0, 16]
    std::uint32_t phraseSixteenthCount{0}; // [1, 128]
    std::array<std::uint32_t, kPhraseBars> sixteenthsPerBar{};
    std::array<std::uint64_t, kGridSixteenthCount> gridSixteenthFrames{};
    std::uint64_t startFrame{0};
    std::uint64_t endFrame{0};
    std::array<std::uint64_t, kPhraseBars + 1> barStartFrames{};
    std::uint64_t transportEpoch{0};

    // Activity, [slot][role] or [role][bar]; the bass lane counts in Corpo.
    // sixteenthOnsetMask: bit k (value 1u << k) is sixteenth k of that bar, so bit 0 is the downbeat. An onset counts in
    // the sixteenth that contains it; bits from sixteenthsPerBar[bar] on are 0.
    std::array<std::array<std::uint32_t, kPhraseBars>, kMusicRoleCount> sixteenthOnsetMask{};
    std::array<std::array<std::uint16_t, kMusicRoleCount>, kMaxPhraseSlots> slotRoleOnsetCount{};
    std::array<std::uint16_t, kMaxPhraseSlots> slotTotalOnsets{};
    std::array<std::array<std::uint8_t, kMusicRoleCount>, kMaxPhraseSlots> slotPitchSpanSemitones{};
    std::array<std::uint16_t, kMusicRoleCount> roleMeanVelocityMilli{};

    // Harmony and bass
    std::array<std::uint8_t, kMaxPhraseSlots> slotChordChanges{};
    std::array<bool, kMaxPhraseSlots> slotHasOpenPad{};
    std::array<std::uint16_t, kMaxPhraseSlots> slotBassOnsetCount{};
    PhraseBassMode bassMode{PhraseBassMode::None};
    bool isFirstPhraseWithTrama{false};

    // Form and the motif actually heard
    std::int32_t targetTensionMilli{0}; // [0, 1000]
    std::int32_t displacementSixteenths{0};
    std::uint32_t rootMotifId{0};
    std::uint32_t winningMotifId{0};
    std::uint32_t recallSectionIndex{0};
    PhraseCadenceGoal cadenceGoal{PhraseCadenceGoal::Sustain};
    PhraseMetricState metricState{PhraseMetricState::Ancorato};
    PhraseMotifOrigin motifOrigin{PhraseMotifOrigin::SectionBase};
    PhraseMotifTransform effectiveMotifTransform{PhraseMotifTransform::Identity};
    std::int8_t motifContourSign{0}; // -1, 0, +1
    bool isFallbackPhrase{false}; // only FallbackKind::SilentRecovery: the other levels still play
    bool isPulsoMasked{false};
    // The next phrase already has a musical rest in its last slot: the reprise phrase without the kick, or the final
    // phrase. The pressure limit looks three slots ahead (M3_0_Music_Decisions_Proposal 1.3, rule 2).
    bool nextPhraseHasMusicalRest{false};

    [[nodiscard]] constexpr bool operator==(const PhraseMusicContext&) const noexcept = default;

    // Is `index` a filled entry of gridSixteenthFrames? (index 16 = the first sixteenth of the phrase)
    [[nodiscard]] constexpr bool hasGridIndex(std::size_t index) const noexcept {
        return index < kGridSixteenthCount && leadSixteenthCount <= kLeadSixteenths &&
               phraseSixteenthCount <= kMaxPhraseSixteenths && index >= kLeadSixteenths - leadSixteenthCount &&
               index <= kLeadSixteenths + phraseSixteenthCount;
    }
};
static_assert(std::is_trivially_copyable_v<PhraseMusicContext>);

} // namespace cymatica::core
