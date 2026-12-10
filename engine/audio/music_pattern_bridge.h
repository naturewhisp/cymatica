#pragma once

#include "music_clock.h"
#include "music_intent.h"
#include "music_planner.h"
#include "phrase_music_context.h"

#include <cstdint>
#include <optional>
#include <span>

// From a planned phrase to what the pattern generator reads (D-M3-04). Interface frozen in M3.1; body in M3.2e.
namespace cymatica::audio {

namespace bridge_detail {
template <class Core, class Planner>
[[nodiscard]] constexpr bool same(Core a, Planner b) noexcept {
    return static_cast<int>(a) == static_cast<int>(b);
}
} // namespace bridge_detail

static_assert(bridge_detail::same(core::PhraseCadenceGoal::Sustain, CadenceGoal::Sustain));
static_assert(bridge_detail::same(core::PhraseCadenceGoal::HalfCadence, CadenceGoal::HalfCadence));
static_assert(bridge_detail::same(core::PhraseCadenceGoal::ModalResolution, CadenceGoal::ModalResolution));
static_assert(bridge_detail::same(core::PhraseCadenceGoal::ContrastShift, CadenceGoal::ContrastShift));
static_assert(bridge_detail::same(core::PhraseMetricState::Ancorato, MetricState::Ancorato));
static_assert(bridge_detail::same(core::PhraseMetricState::Spostato, MetricState::Spostato));
static_assert(bridge_detail::same(core::PhraseMetricState::Ritorno, MetricState::Ritorno));
static_assert(bridge_detail::same(core::PhraseBassMode::None, BassMode::None));
static_assert(bridge_detail::same(core::PhraseBassMode::Pedal, BassMode::Pedal));
static_assert(bridge_detail::same(core::PhraseBassMode::Cells, BassMode::Cells));
static_assert(bridge_detail::same(core::PhraseMotifOrigin::SectionBase, MotifSource::SectionBase));
static_assert(bridge_detail::same(core::PhraseMotifOrigin::PreviousWinner, MotifSource::PreviousWinner));
static_assert(bridge_detail::same(core::PhraseMotifOrigin::RecallSectionOpening, MotifSource::RecallSectionOpening));
static_assert(bridge_detail::same(core::PhraseMotifTransform::Identity, MotifTransformKind::Identity));
static_assert(bridge_detail::same(core::PhraseMotifTransform::ModalTranspose, MotifTransformKind::ModalTranspose));
static_assert(bridge_detail::same(core::PhraseMotifTransform::OctaveShift, MotifTransformKind::OctaveShift));
static_assert(bridge_detail::same(core::PhraseMotifTransform::Reorchestrate, MotifTransformKind::Reorchestrate));
static_assert(bridge_detail::same(core::PhraseMotifTransform::ContourInversion, MotifTransformKind::ContourInversion));
static_assert(bridge_detail::same(core::PhraseMotifTransform::EuclideanRhythmVariation,
                                  MotifTransformKind::EuclideanRhythmVariation));
static_assert(bridge_detail::same(core::PhraseMotifTransform::ChromaticAlteration, MotifTransformKind::ChromaticAlteration));
static_assert(bridge_detail::same(core::PhraseMotifTransform::PassingOrnament, MotifTransformKind::PassingOrnament));
static_assert(bridge_detail::same(core::PhraseMotifTransform::Liquidation, MotifTransformKind::Liquidation));
static_assert(kMotifTransformKindCount == 9, "a new transform must be added to core::PhraseMotifTransform");
static_assert(core::kMusicRoleCount == static_cast<std::size_t>(MusicRole::Vettore) + 1);

struct PhraseContextInput {
    const MusicClock& clock;                     // already holds every tempo segment of the form
    const PhrasePlan& phrase;
    const PhraseDecisionTrace& trace;            // of the same phrase
    std::span<const MusicIntentEvent> intents;   // the notes of the phrase, all roles and lanes
    const PhrasePlan* previousPhrase{nullptr};   // for the chord change on bar 0; null on the first phrase
    const PhrasePlan* nextPhrase{nullptr};       // for nextPhraseHasMusicalRest; null on the last phrase
    std::uint32_t globalPhraseIndex{0};
    bool isFirstPhraseWithTrama{false};
    std::uint64_t transportEpoch{0};
};

// nullopt when the phrase is not four bars, leaves the clock grid, or exceeds the metres of D-M3-07.
[[nodiscard]] std::optional<core::PhraseMusicContext> buildPhraseMusicContext(const PhraseContextInput& input);

} // namespace cymatica::audio
