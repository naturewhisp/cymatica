#include "candidate_generator.h"

#include "pattern_emitter.h"
#include "pattern_family.h"
#include "stable_random.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace cymatica::generation {

namespace {

constexpr std::size_t kMaxSnapshots = 64;
constexpr std::size_t kMaxPatternParams = 16;
constexpr std::size_t kMaxSectionAnchors = 8;
constexpr std::uint32_t kNoSection = std::numeric_limits<std::uint32_t>::max();
constexpr std::uint32_t kPressureLimitConsecutiveSlots = 6;
constexpr std::uint32_t kPressureLookaheadSlots = 3;
constexpr std::uint32_t kSectionAPrimeIndex = 2;
constexpr std::uint32_t kMaxAPrimePreFinalPauses = 1;

struct TransformSignature {
    std::array<AppliedTransform, kMaxTransforms> transforms{};
    std::size_t count{0};

    [[nodiscard]] constexpr bool operator==(const TransformSignature&) const noexcept = default;
};

struct HistoryEntry {
    PatternFamily family{PatternFamily::RadialPulse};
    std::string patternId;
    TransformSignature transformSig{};
};

struct SectionAnchor {
    bool valid{false};
    PatternFamily family{PatternFamily::RadialPulse};
    TransformSignature transformSig{};
    core::ChladniFigure figure{};
};

struct GeneratorState {
    std::array<HistoryEntry, kPatternHistoryLength> history{};
    std::size_t historyCount{0};
    std::uint32_t currentSectionIndex{kNoSection};
    std::array<bool, kPatternFamilyCount> seenInCurrentSection{};
    std::array<SectionAnchor, kMaxSectionAnchors> sectionAnchors{};
    std::uint32_t consecutiveActiveSlots{0};
    std::uint32_t aPrimePreFinalPauses{0};
    std::uint64_t nextEventId{1};
    std::uint32_t processedSlots{0};
};

struct Snapshot {
    std::uint32_t globalPhraseIndex{0};
    std::uint32_t slot{0};
    GeneratorState stateBefore{};
};

struct SweepStep {
    std::uint64_t tick{0};
    std::int8_t delta{0}; // -1 end, +1 telegraph; ends first for half-open [telegraph, end)
    core::HazardPoolKind pool{core::HazardPoolKind::Disc};
};

struct ValidCandidate {
    const PatternDefinition* def{nullptr};
    std::array<std::uint32_t, kMaxPatternParams> steps{};
    std::size_t paramCount{0};
    TransformSignature transformSig{};
    std::uint32_t candidateIndex{0};
};

[[nodiscard]] constexpr std::size_t limitOf(core::HazardPoolKind pool) noexcept {
    return pool == core::HazardPoolKind::Disc ? core::kMaxPlannedDiscs : core::kMaxPlannedExtended;
}

[[nodiscard]] bool acceptsTransform(const PatternDefinition& def, TransformKind kind) noexcept {
    return std::any_of(def.transforms.begin(), def.transforms.end(),
                       [kind](const TransformRule& rule) { return rule.kind == kind; });
}

[[nodiscard]] std::optional<std::uint32_t> findIntegerStep(const ParameterRange& range, std::int32_t target) noexcept {
    for (std::uint32_t k = 0; k <= range.steps; ++k) {
        if (std::lround(range.valueAt(k)) == target) return k;
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<std::int32_t> findTransformAmount(const TransformSignature& sig,
                                                              TransformKind kind) noexcept {
    for (std::size_t i = 0; i < sig.count; ++i) {
        if (sig.transforms[i].kind == kind) return sig.transforms[i].amount;
    }
    return std::nullopt;
}

[[nodiscard]] TransformSignature packTransforms(std::optional<std::int32_t> rotate90,
                                                std::optional<std::int32_t> mirror,
                                                std::optional<std::int32_t> shift,
                                                std::optional<std::int32_t> scale) noexcept {
    TransformSignature sig{};
    const auto push = [&](TransformKind kind, std::optional<std::int32_t> amount) {
        if (amount.has_value() && sig.count < kMaxTransforms) {
            sig.transforms[sig.count++] = AppliedTransform{kind, *amount};
        }
    };
    // Canonical order: Rotate90 < Mirror < ShiftSixteenths < Scale.
    push(TransformKind::Rotate90, rotate90);
    push(TransformKind::Mirror, mirror);
    push(TransformKind::ShiftSixteenths, shift);
    push(TransformKind::Scale, scale);
    return sig;
}

[[nodiscard]] std::int32_t computeRoleFitScore(const core::PhraseMusicContext& music, std::uint32_t slot,
                                               PatternFamily family, MappingMode mapping) noexcept {
    if (mapping == MappingMode::BeatOnly) {
        const std::int32_t total = static_cast<std::int32_t>(std::min<std::uint16_t>(music.slotTotalOnsets[slot], 20U));
        return std::clamp(100 + 20 * total, 0, 500);
    }

    const auto& onsets = music.slotRoleOnsetCount[slot];
    const auto& spans = music.slotPitchSpanSemitones[slot];
    switch (family) {
    case PatternFamily::ExpandingRing: {
        const std::int32_t pulso = static_cast<std::int32_t>(std::min<std::uint16_t>(onsets[0], 8U));
        const bool bonus = (music.sectionIndex == 0U && music.phraseIndex == 0U && slot == 0U) ||
                           music.metricState == core::PhraseMetricState::Ritorno;
        return std::clamp(200 + 25 * pulso + (bonus ? 100 : 0), 0, 500);
    }
    case PatternFamily::RadialPulse: {
        const std::int32_t pulso = static_cast<std::int32_t>(std::min<std::uint16_t>(onsets[0], 10U));
        const bool shifted = music.metricState == core::PhraseMetricState::Spostato;
        return std::clamp(120 + 30 * pulso + (shifted ? 120 : 0), 0, 500);
    }
    case PatternFamily::NodalCorridor: {
        const std::int32_t chordChanges =
            static_cast<std::int32_t>(std::min<std::uint8_t>(music.slotChordChanges[slot], 2U));
        const std::int32_t bassOnsets =
            static_cast<std::int32_t>(std::min<std::uint16_t>(music.slotBassOnsetCount[slot], 6U));
        const std::int32_t openPad = music.slotHasOpenPad[slot] ? 80 : 0;
        const std::int32_t tramaSilent = (onsets[2] == 0U) ? 80 : 0;
        return std::clamp(180 + 80 * chordChanges + openPad + 15 * bassOnsets + tramaSilent, 0, 500);
    }
    case PatternFamily::CartesianCrossfire: {
        const std::int32_t trama = static_cast<std::int32_t>(std::min<std::uint16_t>(onsets[2], 14U));
        const bool entryBonus = music.isFirstPhraseWithTrama && slot == 0U;
        return std::clamp(100 + 25 * trama + (entryBonus ? 90 : 0), 0, 500);
    }
    case PatternFamily::RotatingArc: {
        const std::int32_t vettore = static_cast<std::int32_t>(std::min<std::uint16_t>(onsets[3], 8U));
        const std::int32_t span = static_cast<std::int32_t>(std::min<std::uint8_t>(spans[3], 12U));
        return std::clamp(120 + 25 * vettore + 15 * span, 0, 500);
    }
    }
    return 0;
}

} // namespace

struct CandidateGenerator::Impl {
    PatternCatalog catalog;
    GeneratorConfig config;
    std::array<std::vector<const PatternDefinition*>, kPatternFamilyCount> byFamily{};
    GeneratorState state{};
    std::vector<Snapshot> snapshots;
    PatternBuffer candidateBuffer;
    std::vector<SweepStep> sweepSteps;
    core::PhraseMusicContext beatOnlyContext{};

    Impl(const PatternCatalog& cat, const GeneratorConfig& cfg) : catalog(cat), config(cfg) {
        snapshots.reserve(kMaxSnapshots);
        sweepSteps.resize(2U * (core::kPlanQueueCapacity + PatternBuffer::kCapacity));
        for (const PatternDefinition& def : catalog.patterns) {
            if (def.requiresDash) continue;
            const auto famIdx = static_cast<std::size_t>(def.family);
            if (famIdx >= kPatternFamilyCount) continue;
            if (familySpec(def.family).generate == nullptr) continue;
            if (def.parameters.size() > kMaxPatternParams) continue;
            byFamily[famIdx].push_back(&def);
        }
        // Catalog is already sorted by id, keep explicit ordering guaranteed.
        for (auto& list : byFamily) {
            std::sort(list.begin(), list.end(),
                      [](const PatternDefinition* a, const PatternDefinition* b) { return a->id < b->id; });
        }
    }

    void pushSnapshot(std::uint32_t globalPhraseIndex, std::uint32_t slot) {
        if (snapshots.size() >= kMaxSnapshots) {
            snapshots.erase(snapshots.begin());
        }
        snapshots.push_back(Snapshot{globalPhraseIndex, slot, state});
    }

    void pushHistory(PatternFamily family, const std::string& patternId, const TransformSignature& sig) {
        if (state.historyCount < kPatternHistoryLength) {
            state.history[state.historyCount++] = HistoryEntry{family, patternId, sig};
            return;
        }
        for (std::size_t i = 1; i < kPatternHistoryLength; ++i) {
            state.history[i - 1] = std::move(state.history[i]);
        }
        state.history[kPatternHistoryLength - 1] = HistoryEntry{family, patternId, sig};
    }

    [[nodiscard]] std::int32_t drawPatternRange(std::uint64_t candDecisionId, std::uint32_t sampleIdx,
                                                std::int32_t lo, std::int32_t hiExclusive) const noexcept {
        return core::randomRangeI32(
            core::RandomKey{config.runSeed, static_cast<std::uint32_t>(core::StreamId::Pattern), candDecisionId,
                            sampleIdx},
            lo, hiExclusive, config.policy.toU32());
    }

    [[nodiscard]] bool checkBudget(std::span<const core::OccupancyInterval> occupied,
                                   std::span<const core::PlannedHazard> hazards) noexcept {
        if (occupied.size() + hazards.size() > core::kPlanQueueCapacity) return false;

        std::size_t n = 0;
        for (const core::OccupancyInterval& iv : occupied) {
            if (iv.endTick <= iv.telegraphTick) continue;
            sweepSteps[n++] = SweepStep{iv.telegraphTick, +1, iv.pool};
            sweepSteps[n++] = SweepStep{iv.endTick, -1, iv.pool};
        }
        for (const core::PlannedHazard& h : hazards) {
            const core::HazardPoolKind pool = core::poolOf(h.body.shape);
            sweepSteps[n++] = SweepStep{h.timing.telegraphTick(), +1, pool};
            sweepSteps[n++] = SweepStep{h.timing.endTick(), -1, pool};
        }

        const auto endIt = sweepSteps.begin() + static_cast<std::ptrdiff_t>(n);
        std::sort(sweepSteps.begin(), endIt, [](const SweepStep& a, const SweepStep& b) {
            return a.tick != b.tick ? a.tick < b.tick : a.delta < b.delta;
        });

        std::array<std::size_t, 2> together{};
        std::size_t spawns = 0;
        for (std::size_t i = 0; i < n; ++i) {
            const SweepStep& s = sweepSteps[i];
            if (i > 0 && sweepSteps[i - 1].tick != s.tick) spawns = 0;
            std::size_t& count = together[static_cast<std::size_t>(s.pool)];
            if (s.delta < 0) {
                --count;
                continue;
            }
            ++count;
            if (++spawns > core::kMaxSpawnsPerTick) return false;
            if (count > limitOf(s.pool)) return false;
        }
        return true;
    }

    [[nodiscard]] SlotDecision makePause(std::uint64_t decisionId, std::uint32_t globalPhraseIndex, std::uint32_t slot,
                                         PauseReason reason, PatternBuffer& out) noexcept {
        out.clear();
        state.consecutiveActiveSlots = 0;
        ++state.processedSlots;
        SlotDecision d{};
        d.decisionId = decisionId;
        d.globalPhraseIndex = globalPhraseIndex;
        d.slot = slot;
        d.pause = reason;
        return d;
    }
};

CandidateGenerator::CandidateGenerator(const PatternCatalog& catalog, const GeneratorConfig& config)
    : impl_(std::make_unique<Impl>(catalog, config)) {}

CandidateGenerator::~CandidateGenerator() = default;

bool CandidateGenerator::rewindTo(std::uint32_t globalPhraseIndex, std::uint32_t slot) {
    auto& snaps = impl_->snapshots;
    for (std::size_t i = snaps.size(); i > 0; --i) {
        const std::size_t idx = i - 1;
        if (snaps[idx].globalPhraseIndex == globalPhraseIndex && snaps[idx].slot == slot) {
            impl_->state = snaps[idx].stateBefore;
            snaps.erase(snaps.begin() + static_cast<std::ptrdiff_t>(idx), snaps.end());
            return true;
        }
    }
    return false;
}

SlotDecision CandidateGenerator::generateSlot(const core::PhraseMusicContext& music, std::uint32_t slot,
                                              std::span<const core::OccupancyInterval> occupied, PatternBuffer& out) {
    Impl& self = *impl_;
    const std::uint64_t slotDecisionId = core::deriveDecisionId(
        music.sectionIndex, music.phraseIndex, music.startBar, tieBreakDecisionSlot(slot), self.config.policy.toU32());

    // Validate input coordinates before modifying state or recording a snapshot.
    if (music.slotCount == 0U || slot >= music.slotCount || music.barsPerSlot == 0U ||
        music.slotCount > core::kMaxPhraseSlots) {
        out.clear();
        SlotDecision invalid{};
        invalid.decisionId = slotDecisionId;
        invalid.globalPhraseIndex = music.globalPhraseIndex;
        invalid.slot = slot;
        invalid.pause = PauseReason::NoCandidate;
        return invalid;
    }

    self.pushSnapshot(music.globalPhraseIndex, slot);

    if (music.sectionIndex != self.state.currentSectionIndex) {
        self.state.currentSectionIndex = music.sectionIndex;
        self.state.seenInCurrentSection.fill(false);
    }

    const bool isFinalSlot = (music.cadenceGoal == core::PhraseCadenceGoal::ModalResolution) &&
                             (slot + 1U == music.slotCount);

    // Pause rule 1: musical rest.
    const bool rule1 = music.isFallbackPhrase || isFinalSlot ||
                       (music.isPulsoMasked && slot + 1U == music.slotCount);
    if (rule1) {
        if (music.sectionIndex == kSectionAPrimeIndex && !isFinalSlot) {
            ++self.state.aPrimePreFinalPauses;
        }
        return self.makePause(slotDecisionId, music.globalPhraseIndex, slot, PauseReason::MusicalRest, out);
    }

    // Pause rule 2: pressure limit after 6 consecutive active slots, at end of phrase.
    const bool rule1WithinNext3 =
        music.nextPhraseHasMusicalRest ||
        (self.config.totalSlots > 0U && self.state.processedSlots + 1U <= self.config.totalSlots &&
         (self.config.totalSlots - 1U) - self.state.processedSlots <= kPressureLookaheadSlots);
    const bool aPrimeAllowsPause =
        !(music.sectionIndex == kSectionAPrimeIndex && self.state.aPrimePreFinalPauses >= kMaxAPrimePreFinalPauses);
    if (self.state.consecutiveActiveSlots >= kPressureLimitConsecutiveSlots && slot + 1U == music.slotCount &&
        !rule1WithinNext3 && aPrimeAllowsPause) {
        if (music.sectionIndex == kSectionAPrimeIndex && !isFinalSlot) {
            ++self.state.aPrimePreFinalPauses;
        }
        return self.makePause(slotDecisionId, music.globalPhraseIndex, slot, PauseReason::PressureLimit, out);
    }

    const bool isRecallRequested = (self.config.mapping == MappingMode::Structural &&
                                    music.motifOrigin == core::PhraseMotifOrigin::RecallSectionOpening && slot == 0U);
    const bool hasRecallAnchor = isRecallRequested && music.recallSectionIndex < self.state.sectionAnchors.size() &&
                                 self.state.sectionAnchors[music.recallSectionIndex].valid;
    const SectionAnchor* recallAnchor =
        hasRecallAnchor ? &self.state.sectionAnchors[music.recallSectionIndex] : nullptr;

    // Compute slot sixteenth boundaries.
    const std::uint32_t firstBar = slot * music.barsPerSlot;
    const std::uint32_t endBar = std::min<std::uint32_t>(firstBar + music.barsPerSlot,
                                                         static_cast<std::uint32_t>(core::kPhraseBars));
    std::uint32_t slotStartSixteenth = 0;
    for (std::uint32_t b = 0; b < firstBar && b < core::kPhraseBars; ++b) {
        slotStartSixteenth += music.sixteenthsPerBar[b];
    }
    std::uint32_t slotEndSixteenth = slotStartSixteenth;
    for (std::uint32_t b = firstBar; b < endBar; ++b) {
        slotEndSixteenth += music.sixteenthsPerBar[b];
    }
    const bool isIntroSlot = (music.globalPhraseIndex == 0U && slot == 0U);
    const std::uint32_t anchorSixteenth =
        isIntroSlot ? (slotStartSixteenth + music.sixteenthsPerBar[0]) : slotStartSixteenth;
    if (anchorSixteenth > slotEndSixteenth) {
        SlotDecision pause =
            self.makePause(slotDecisionId, music.globalPhraseIndex, slot, PauseReason::NoCandidate, out);
        pause.recallSkipped = isRecallRequested;
        return pause;
    }
    const std::uint64_t lastEndFrame = (self.config.endOfFormFrame > 0U) ? self.config.endOfFormFrame : music.endFrame;

    // Eligible families in canonical enum order.
    std::array<std::size_t, kPatternFamilyCount> eligibleFamilies{};
    std::size_t eligibleCount = 0;
    for (std::size_t f = 0; f < kPatternFamilyCount; ++f) {
        if (self.byFamily[f].empty()) continue;
        if (self.config.mapping == MappingMode::BeatOnly || music.slotRoleOnsetCount[slot][kLeadRole[f]] > 0U) {
            eligibleFamilies[eligibleCount++] = f;
        }
    }
    if (eligibleCount == 0U) {
        SlotDecision pause =
            self.makePause(slotDecisionId, music.globalPhraseIndex, slot, PauseReason::NoCandidate, out);
        pause.recallSkipped = isRecallRequested;
        return pause;
    }

    // Round-robin candidate selection up to kMaxPatternCandidatesPerSlot.
    std::array<const PatternDefinition*, kMaxPatternCandidatesPerSlot> candDefs{};
    std::size_t candCount = 0;
    for (std::size_t round = 0; candCount < kMaxPatternCandidatesPerSlot; ++round) {
        for (std::size_t i = 0; i < eligibleCount && candCount < kMaxPatternCandidatesPerSlot; ++i) {
            const auto& list = self.byFamily[eligibleFamilies[i]];
            candDefs[candCount++] = list[round % list.size()];
        }
    }

    const core::PhraseMusicContext* emitterMusic = &music;
    if (self.config.mapping == MappingMode::BeatOnly) {
        self.beatOnlyContext = music;
        self.beatOnlyContext.sixteenthOnsetMask = {};
        emitterMusic = &self.beatOnlyContext;
    }

    // Step 1: Build and validate each candidate against hard constraints and budget.
    std::array<ValidCandidate, kMaxPatternCandidatesPerSlot> valid{};
    std::size_t validCount = 0;

    for (std::size_t candIdx = 0; candIdx < candCount; ++candIdx) {
        const PatternDefinition& def = *candDefs[candIdx];
        const FamilySpec& spec = familySpec(def.family);
        const std::size_t paramCount = spec.parameters.size();
        if (def.parameters.size() != paramCount || paramCount > kMaxPatternParams) continue;

        const std::uint64_t candDecisionId = core::deriveDecisionId(
            music.sectionIndex, music.phraseIndex, music.startBar,
            candidateDecisionSlot(slot, static_cast<std::uint32_t>(candIdx)), self.config.policy.toU32());

        std::array<std::uint32_t, kMaxPatternParams> steps{};
        for (std::size_t p = 0; p < paramCount; ++p) {
            const std::uint32_t maxStep = def.parameters[p].steps;
            if (self.config.mapping != MappingMode::BeatOnly && spec.parameters[p].followsTension) {
                const std::int32_t tension = std::clamp<std::int32_t>(music.targetTensionMilli, 0, 1000);
                const std::uint64_t scaled =
                    (static_cast<std::uint64_t>(tension) * static_cast<std::uint64_t>(maxStep) + 500ULL) / 1000ULL;
                steps[p] = static_cast<std::uint32_t>(std::min<std::uint64_t>(scaled, maxStep));
            } else {
                // Catalog enforces kMaxSteps = 1000 (pattern_catalog.cpp:35, 323); clamp defensively for
                // manually constructed PatternDefinition objects so safeMaxStep + 1U never overflows int32_t.
                const std::uint32_t safeMaxStep = std::min<std::uint32_t>(maxStep, 1'000'000U);
                steps[p] = (safeMaxStep == 0U) ? 0U
                                               : static_cast<std::uint32_t>(self.drawPatternRange(
                                                     candDecisionId, static_cast<std::uint32_t>(p), 0,
                                                     static_cast<std::int32_t>(safeMaxStep + 1U)));
            }
        }

        // Preserve NodalCorridor (n, m) on recall slots when exact steps exist.
        if (recallAnchor != nullptr && def.family == PatternFamily::NodalCorridor &&
            recallAnchor->family == PatternFamily::NodalCorridor && recallAnchor->figure.valid()) {
            std::optional<std::size_t> nIdx;
            std::optional<std::size_t> mIdx;
            for (std::size_t p = 0; p < paramCount; ++p) {
                if (def.parameters[p].name == "n") nIdx = p;
                if (def.parameters[p].name == "m") mIdx = p;
            }
            if (nIdx.has_value() && mIdx.has_value()) {
                const auto nStep =
                    findIntegerStep(def.parameters[*nIdx], static_cast<std::int32_t>(recallAnchor->figure.n));
                const auto mStep =
                    findIntegerStep(def.parameters[*mIdx], static_cast<std::int32_t>(recallAnchor->figure.m));
                if (nStep.has_value() && mStep.has_value()) {
                    steps[*nIdx] = *nStep;
                    steps[*mIdx] = *mStep;
                }
            }
        }

        // Derive transforms (max 3, canonical order).
        const auto pBase = static_cast<std::uint32_t>(paramCount);
        std::optional<std::int32_t> rotate90;
        std::optional<std::int32_t> mirror;
        std::optional<std::int32_t> shift;
        std::optional<std::int32_t> scale;
        bool crossfireHandled = false;

        const bool canRot = acceptsTransform(def, TransformKind::Rotate90);
        const bool canMir = acceptsTransform(def, TransformKind::Mirror);
        const bool canShift = acceptsTransform(def, TransformKind::ShiftSixteenths);
        const bool canScale = acceptsTransform(def, TransformKind::Scale);

        if (self.config.mapping == MappingMode::Structural) {
            if (def.family == PatternFamily::RadialPulse &&
                music.metricState == core::PhraseMetricState::Spostato && music.displacementSixteenths != 0 &&
                canShift && isValidAmount(TransformKind::ShiftSixteenths, music.displacementSixteenths)) {
                shift = music.displacementSixteenths;
            }
            if (def.family == PatternFamily::RotatingArc &&
                (music.effectiveMotifTransform == core::PhraseMotifTransform::ContourInversion ||
                 music.motifContourSign < 0) &&
                canMir) {
                mirror = self.drawPatternRange(candDecisionId, pBase + 1U, 0, 2);
            }
            if (def.family == PatternFamily::CartesianCrossfire && (canRot || canMir)) {
                crossfireHandled = true;
                if (canRot && canMir) {
                    if (self.drawPatternRange(candDecisionId, pBase, 0, 2) == 0) {
                        rotate90 = self.drawPatternRange(candDecisionId, pBase + 1U, 1, 4);
                    } else {
                        mirror = self.drawPatternRange(candDecisionId, pBase + 1U, 0, 2);
                    }
                } else if (canRot) {
                    rotate90 = self.drawPatternRange(candDecisionId, pBase, 1, 4);
                } else {
                    mirror = self.drawPatternRange(candDecisionId, pBase + 1U, 0, 2);
                }
            }
        }

        // Deterministic seed variation (all mapping modes).
        if (!crossfireHandled && !rotate90.has_value() && canRot) {
            const std::int32_t r = self.drawPatternRange(candDecisionId, pBase, 0, 4);
            if (r > 0) rotate90 = r;
        }
        if (!crossfireHandled && !mirror.has_value() && canMir) {
            const std::int32_t m = self.drawPatternRange(candDecisionId, pBase + 1U, 0, 3);
            if (m > 0) mirror = m - 1;
        }
        const std::size_t currentCount = (rotate90.has_value() ? 1U : 0U) + (mirror.has_value() ? 1U : 0U) +
                                         (shift.has_value() ? 1U : 0U);
        if (!scale.has_value() && currentCount < kMaxTransforms && canScale) {
            const std::int32_t sc = self.drawPatternRange(candDecisionId, pBase + 2U, 0, 5);
            if (sc > 0) {
                const auto amounts = drawableAmounts(TransformKind::Scale);
                const auto idx = static_cast<std::size_t>(sc - 1);
                if (idx < amounts.size()) scale = amounts[idx];
            }
        }

        TransformSignature sig = packTransforms(rotate90, mirror, shift, scale);

        // Guarantee a different transform signature when recalling the same family.
        if (recallAnchor != nullptr && def.family == recallAnchor->family && sig == recallAnchor->transformSig) {
            if (canRot) {
                const std::int32_t anchorRot =
                    findTransformAmount(recallAnchor->transformSig, TransformKind::Rotate90).value_or(0);
                for (const std::int32_t v : {1, 2, 3}) {
                    if (v != anchorRot) {
                        rotate90 = v;
                        break;
                    }
                }
                sig = packTransforms(rotate90, mirror, shift, scale);
            } else if (canMir) {
                const std::int32_t anchorMir =
                    findTransformAmount(recallAnchor->transformSig, TransformKind::Mirror).value_or(-1);
                mirror = (anchorMir == 0) ? 1 : 0;
                sig = packTransforms(rotate90, mirror, shift, scale);
            }
        }

        const PatternParameters params{
            .steps = std::span<const std::uint32_t>(steps.data(), paramCount),
            .transforms = sig.transforms,
            .transformCount = sig.count,
        };
        const GenerationContext genCtx{
            .music = *emitterMusic,
            .slot = slot,
            .anchorSixteenth = anchorSixteenth,
            .endSixteenth = slotEndSixteenth,
            .lastEndFrame = lastEndFrame,
            .firstEventId = self.state.nextEventId,
        };

        const GenerateResult genRes = spec.generate(def, params, genCtx, self.candidateBuffer);
        if (genRes != GenerateResult::Ok || self.candidateBuffer.overflowed() ||
            self.candidateBuffer.hazards().empty()) {
            continue;
        }
        if (isIntroSlot) {
            bool introValid = true;
            for (const core::PlannedHazard& h : self.candidateBuffer.hazards()) {
                if (h.timing.activationFrame() < core::kMinTelegraphFrames) {
                    introValid = false;
                    break;
                }
            }
            if (!introValid) continue;
        }
        if (!self.checkBudget(occupied, self.candidateBuffer.hazards())) {
            continue;
        }

        valid[validCount++] = ValidCandidate{
            .def = &def,
            .steps = steps,
            .paramCount = paramCount,
            .transformSig = sig,
            .candidateIndex = static_cast<std::uint32_t>(candIdx),
        };
    }

    if (validCount == 0U) {
        SlotDecision pause =
            self.makePause(slotDecisionId, music.globalPhraseIndex, slot, PauseReason::NoCandidate, out);
        pause.candidatesBuilt = static_cast<std::uint32_t>(candCount);
        pause.candidatesValid = 0U;
        pause.recallSkipped = isRecallRequested;
        return pause;
    }

    // Step 2a / 2b: Anti-repeat and section B contrast.
    const HistoryEntry* last = (self.state.historyCount >= 1U) ? &self.state.history[self.state.historyCount - 1U]
                                                               : nullptr;
    const HistoryEntry* prev = (self.state.historyCount >= 2U) ? &self.state.history[self.state.historyCount - 2U]
                                                               : nullptr;
    const bool hasTwoInRow = (last != nullptr && prev != nullptr && last->family == prev->family);
    const bool isBOpening = self.config.mapping == MappingMode::Structural && music.sectionIndex == 1U &&
                            music.phraseIndex == 0U && slot == 0U && self.state.sectionAnchors[0].valid;

    std::array<std::size_t, kMaxPatternCandidatesPerSlot> pool{};
    std::size_t poolCount = 0;

    for (std::size_t i = 0; i < validCount; ++i) {
        const ValidCandidate& c = valid[i];
        const bool threeInRow = hasTwoInRow && c.def->family == last->family;
        const bool exactRepeat = last != nullptr && c.def->id == last->patternId && c.transformSig == last->transformSig;
        const bool sameAsAOpening = isBOpening && c.def->family == self.state.sectionAnchors[0].family;
        if (threeInRow || exactRepeat || sameAsAOpening) continue;
        pool[poolCount++] = i;
    }

    bool antiRepeatRelaxed = false;
    if (poolCount == 0U) {
        antiRepeatRelaxed = true;
        for (std::size_t i = 0; i < validCount; ++i) {
            const ValidCandidate& c = valid[i];
            const bool exactRepeat =
                last != nullptr && c.def->id == last->patternId && c.transformSig == last->transformSig;
            if (exactRepeat) continue;
            pool[poolCount++] = i;
        }
        if (poolCount == 0U) {
            SlotDecision pause =
                self.makePause(slotDecisionId, music.globalPhraseIndex, slot, PauseReason::NoCandidate, out);
            pause.candidatesBuilt = static_cast<std::uint32_t>(candCount);
            pause.candidatesValid = static_cast<std::uint32_t>(validCount);
            pause.antiRepeatRelaxed = true;
            pause.recallSkipped = isRecallRequested;
            return pause;
        }
    }

    // Step 3: Theme recall (Structural only, recall slot only).
    bool themeRecalled = false;
    bool recallSkipped = false;
    if (isRecallRequested) {
        if (recallAnchor == nullptr || antiRepeatRelaxed) {
            recallSkipped = true;
        } else {
            std::array<std::size_t, kMaxPatternCandidatesPerSlot> recalled{};
            std::size_t recalledCount = 0;
            for (std::size_t k = 0; k < poolCount; ++k) {
                const ValidCandidate& c = valid[pool[k]];
                if (c.def->family == recallAnchor->family && c.transformSig != recallAnchor->transformSig) {
                    recalled[recalledCount++] = pool[k];
                }
            }
            if (recalledCount > 0U) {
                themeRecalled = true;
                pool = recalled;
                poolCount = recalledCount;
            } else {
                recallSkipped = true;
            }
        }
    }

    // Step 4: Integer scoring [0, 1000] and deterministic Director tie-break.
    std::size_t bestIdx = pool[0];
    std::int32_t bestScore = -1;
    std::uint64_t bestTie = 0;
    std::uint32_t bestCandIndex = std::numeric_limits<std::uint32_t>::max();

    for (std::size_t k = 0; k < poolCount; ++k) {
        const ValidCandidate& c = valid[pool[k]];
        const PatternFamily fam = c.def->family;
        const std::int32_t roleFit = computeRoleFitScore(music, slot, fam, self.config.mapping);
        const std::int32_t sectionBonus =
            self.state.seenInCurrentSection[static_cast<std::size_t>(fam)] ? 0 : 250;
        std::int32_t repeatPenalty = 0;
        if (last != nullptr && last->family == fam) {
            repeatPenalty = 450;
        } else if (prev != nullptr && prev->family == fam) {
            repeatPenalty = 200;
        }
        const std::int32_t totalScore = std::clamp(roleFit + sectionBonus - repeatPenalty, 0, 1000);
        const std::uint64_t tieKey = core::randomU64(
            core::RandomKey{self.config.runSeed, static_cast<std::uint32_t>(core::StreamId::Director),
                            slotDecisionId, c.candidateIndex},
            self.config.policy.toU32());

        const bool better = (totalScore > bestScore) || (totalScore == bestScore && tieKey > bestTie) ||
                            (totalScore == bestScore && tieKey == bestTie && c.candidateIndex < bestCandIndex);
        if (better) {
            bestIdx = pool[k];
            bestScore = totalScore;
            bestTie = tieKey;
            bestCandIndex = c.candidateIndex;
        }
    }

    // Emit the winner deterministically straight into `out`.
    const ValidCandidate& winner = valid[bestIdx];
    const PatternParameters winParams{
        .steps = std::span<const std::uint32_t>(winner.steps.data(), winner.paramCount),
        .transforms = winner.transformSig.transforms,
        .transformCount = winner.transformSig.count,
    };
    const GenerationContext winCtx{
        .music = *emitterMusic,
        .slot = slot,
        .anchorSixteenth = anchorSixteenth,
        .endSixteenth = slotEndSixteenth,
        .lastEndFrame = lastEndFrame,
        .firstEventId = self.state.nextEventId,
    };
    const GenerateResult winRes = familySpec(winner.def->family).generate(*winner.def, winParams, winCtx, out);
    if (winRes != GenerateResult::Ok || out.overflowed() || out.hazards().empty()) {
        SlotDecision pause =
            self.makePause(slotDecisionId, music.globalPhraseIndex, slot, PauseReason::NoCandidate, out);
        pause.candidatesBuilt = static_cast<std::uint32_t>(candCount);
        pause.candidatesValid = static_cast<std::uint32_t>(validCount);
        pause.antiRepeatRelaxed = antiRepeatRelaxed;
        pause.recallSkipped = isRecallRequested;
        return pause;
    }

    // Update generator state from winner.
    self.state.nextEventId += static_cast<std::uint64_t>(out.hazards().size());
    self.pushHistory(winner.def->family, winner.def->id, winner.transformSig);
    self.state.seenInCurrentSection[static_cast<std::size_t>(winner.def->family)] = true;
    if (music.phraseIndex == 0U && slot == 0U && music.sectionIndex < self.state.sectionAnchors.size()) {
        self.state.sectionAnchors[music.sectionIndex] = SectionAnchor{
            .valid = true,
            .family = winner.def->family,
            .transformSig = winner.transformSig,
            .figure = out.figure,
        };
    }
    ++self.state.consecutiveActiveSlots;
    ++self.state.processedSlots;

    SlotDecision decision{};
    decision.decisionId = slotDecisionId;
    decision.globalPhraseIndex = music.globalPhraseIndex;
    decision.slot = slot;
    decision.pause = PauseReason::None;
    decision.family = winner.def->family;
    decision.patternId = winner.def->id;
    decision.candidateIndex = winner.candidateIndex;
    decision.score = bestScore;
    decision.candidatesBuilt = static_cast<std::uint32_t>(candCount);
    decision.candidatesValid = static_cast<std::uint32_t>(validCount);
    decision.antiRepeatRelaxed = antiRepeatRelaxed;
    decision.themeRecalled = themeRecalled;
    decision.recallSkipped = recallSkipped;
    return decision;
}

} // namespace cymatica::generation
