#include "level_form_m3.h"

#include "audio_scheduler.h"
#include "music_pattern_bridge.h"
#include "random_key.h"
#include "sim_time.h"
#include "stable_random.h"

#include <algorithm>
#include <cmath>

namespace cymatica::audio {

namespace {

struct TempoPair {
    std::uint32_t bpmA{120};
    std::uint32_t bpmB{140};
};

struct TonicPair {
    std::int32_t rootA{62};
    std::int32_t rootB{55};
};

constexpr std::array<TempoPair, 4> kTempoPairs{{
    {112U, 132U},
    {120U, 140U},
    {126U, 144U},
    {132U, 150U}
}};

constexpr std::array<TonicPair, 4> kTonicPairs{{
    {62, 55},
    {60, 53},
    {59, 52},
    {58, 51}
}};

constexpr std::array<std::uint32_t, kLevelFormM3PhraseCount> kMelodyTablePhrases{
    0U, 2U, 7U, 8U, 10U, 13U, 15U, 16U, 21U, 23U
};

constexpr std::array<float, 3> kSectionBassVelocities{
    0.85f,
    0.7904081343438277f,
    0.8036633091043935f
};

constexpr std::array<float, 3> kSectionATensions{0.20f, 0.35f, 0.45f};
constexpr std::array<float, 4> kSectionBTensions{0.55f, 0.70f, 0.65f, 0.50f};

std::uint64_t drawFormSlot(std::uint64_t runSeed, std::uint32_t slot, std::uint32_t policyU32) noexcept {
    const core::RandomKey key{
        runSeed,
        static_cast<std::uint32_t>(core::StreamId::MusicForm),
        core::deriveDecisionId(0U, 0U, 0U, slot, policyU32),
        0U
    };
    return core::randomU64(key, policyU32);
}

LevelFormM3Profile normalizeProfile(const LevelFormM3Profile& profile) noexcept {
    LevelFormM3Profile norm = profile;
    norm.tempoPairIndex = static_cast<std::uint8_t>(profile.tempoPairIndex % 4U);
    norm.tonicPairIndex = static_cast<std::uint8_t>(profile.tonicPairIndex % 4U);
    norm.bHarmony = static_cast<std::uint8_t>(profile.bHarmony % 3U);
    norm.bDisplacementSteps = static_cast<std::uint8_t>((profile.bDisplacementSteps == 3U) ? 3U : 2U);
    return norm;
}

TempoMap makeFourFourTempoMap(std::uint32_t bpm) noexcept {
    return TempoMap{
        .bpm = RationalBpm{bpm, 1U},
        .timeSignatureNum = 4U,
        .timeSignatureDen = 4U,
        .subdivisionsPerBeat = 4U,
        .beatsPerBar = 4U,
        .barsPerPhrase = 4U
    };
}

} // namespace

LevelFormM3Profile drawLevelFormM3Profile(std::uint64_t runSeed, core::PolicyVersionId policy) noexcept {
    const std::uint32_t policyU32 = policy.toU32();
    LevelFormM3Profile profile{};
    profile.tempoPairIndex = static_cast<std::uint8_t>(drawFormSlot(runSeed, 100U, policyU32) % 4ULL);
    profile.tonicPairIndex = static_cast<std::uint8_t>(drawFormSlot(runSeed, 101U, policyU32) % 4ULL);
    profile.auraMotifA = (drawFormSlot(runSeed, 102U, policyU32) % 2ULL) != 0ULL;
    profile.auraMotifB = (drawFormSlot(runSeed, 103U, policyU32) % 2ULL) != 0ULL;
    profile.useAuthoredT3 = (drawFormSlot(runSeed, 104U, policyU32) % 2ULL) != 0ULL;
    profile.bDisplacementSteps = static_cast<std::uint8_t>(((drawFormSlot(runSeed, 105U, policyU32) % 2ULL) == 0ULL) ? 2U : 3U);
    profile.aPrimePulsoRest = (drawFormSlot(runSeed, 106U, policyU32) % 2ULL) != 0ULL;

    const core::RandomKey harmonyKey{
        runSeed,
        static_cast<std::uint32_t>(core::StreamId::Harmony),
        core::deriveDecisionId(1U, 0U, 12U, 0U, policyU32),
        0U
    };
    profile.bHarmony = static_cast<std::uint8_t>(core::randomU64(harmonyKey, policyU32) % 3ULL);
    return profile;
}

FormPlan makeLevelFormM3Form(const LevelFormM3Profile& profile) noexcept {
    const LevelFormM3Profile norm = normalizeProfile(profile);
    const TempoPair& tempos = kTempoPairs[norm.tempoPairIndex];
    const TonicPair& tonics = kTonicPairs[norm.tonicPairIndex];

    FormPlan fp{};
    fp.sectionCount = kLevelFormM3SectionCount;

    // Section 0 (A): 3 phrases = 12 bars, Dorian
    fp.sections[0] = SectionPlan{
        .sectionIndex = 0U,
        .startBar = 0U,
        .barCount = 12U,
        .tempoMap = makeFourFourTempoMap(tempos.bpmA),
        .scale = ModalScale{.rootMidiNote = tonics.rootA, .mode = ScaleMode::Dorian},
        .baseTension = 0.20f,
        .sectionMotif = norm.auraMotifA ? MusicPlanner::makeDorianAuraMotif() : MusicPlanner::makeDorianBaseMotif(),
        .sustainPadIntoNextSection = true
    };

    // Section 1 (B): 4 phrases = 16 bars, Aeolian
    fp.sections[1] = SectionPlan{
        .sectionIndex = 1U,
        .startBar = 12U,
        .barCount = 16U,
        .tempoMap = makeFourFourTempoMap(tempos.bpmB),
        .scale = ModalScale{.rootMidiNote = tonics.rootB, .mode = ScaleMode::Aeolian},
        .baseTension = 0.55f,
        .sectionMotif = norm.auraMotifB ? MusicPlanner::makeAeolianAuraMotif() : MusicPlanner::makeAeolianBaseMotif(),
        .sustainPadIntoNextSection = true
    };

    // Section 2 (A'): 3 phrases = 12 bars, Dorian
    fp.sections[2] = SectionPlan{
        .sectionIndex = 2U,
        .startBar = 28U,
        .barCount = 12U,
        .tempoMap = makeFourFourTempoMap(tempos.bpmA),
        .scale = ModalScale{.rootMidiNote = tonics.rootA, .mode = ScaleMode::Dorian},
        .baseTension = 0.35f,
        .sectionMotif = norm.auraMotifA ? MusicPlanner::makeDorianAuraMotif() : MusicPlanner::makeDorianBaseMotif(),
        .sustainPadIntoNextSection = false
    };

    return fp;
}

std::optional<MusicClock> makeLevelFormM3Clock(const LevelFormM3Profile& profile) noexcept {
    const FormPlan form = makeLevelFormM3Form(profile);
    auto clockOpt = MusicClock::create(core::kSampleRate, form.sections[0].tempoMap);
    if (!clockOpt.has_value()) {
        return std::nullopt;
    }
    const std::uint64_t boundaryB = clockOpt->frameAtBar(form.sections[1].startBar);
    if (!clockOpt->setTempoMap(form.sections[1].tempoMap, boundaryB)) {
        return std::nullopt;
    }
    const std::uint64_t boundaryAPrime = clockOpt->frameAtBar(form.sections[2].startBar);
    if (!clockOpt->setTempoMap(form.sections[2].tempoMap, boundaryAPrime)) {
        return std::nullopt;
    }
    return clockOpt;
}

std::array<PhrasePlan, kLevelFormM3PhraseCount> makeLevelFormM3Phrases(
    const MusicClock& clock,
    const LevelFormM3Profile& profile) noexcept {
    const LevelFormM3Profile norm = normalizeProfile(profile);
    const FormPlan form = makeLevelFormM3Form(norm);
    std::array<PhrasePlan, kLevelFormM3PhraseCount> phrases{};

    const std::array<ChordSpec, 4> chordsA{
        ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
        ChordSpec{3, 5, 0, HarmonicFunction::Preparation, false},
        ChordSpec{4, 6, 1, HarmonicFunction::Tension, false},
        ChordSpec{0, 2, 4, HarmonicFunction::Resolution, false}
    };

    const std::array<ChordSpec, 4> chordsB{
        ChordSpec{0, 2, 4, HarmonicFunction::Stability, false},
        ChordSpec{5, 0, 2, HarmonicFunction::Preparation, false},
        ChordSpec{6, 1, 3, HarmonicFunction::Tension, false},
        ChordSpec{0, 2, 4, HarmonicFunction::Resolution, false}
    };

    const ChordSpec bTonic{0, 2, 4, HarmonicFunction::Stability, false};
    const ChordSpec bSubmediant{5, 0, 2, HarmonicFunction::Preparation, false};
    const ChordSpec bSubdominant{3, 5, 0, HarmonicFunction::Preparation, false};
    const std::int8_t leadingTone = (norm.bHarmony == 2U) ? std::int8_t{1} : std::int8_t{0};
    const ChordSpec bDominant{4, 6, 1, HarmonicFunction::Tension, false, leadingTone};
    const std::array<ChordSpec, 4> chordsBLoop{bTonic, bSubmediant, bSubdominant, bDominant};
    const std::array<ChordSpec, 4> chordsBCadence{
        bTonic,
        bSubdominant,
        bDominant,
        ChordSpec{0, 2, 4, HarmonicFunction::Resolution, false}
    };
    const bool bAlternative = (norm.bHarmony == 1U || norm.bHarmony == 2U);

    const std::uint64_t noteOffAtoB = clock.frameAtBeat(12ULL * 4ULL + 1ULL);
    const std::uint64_t noteOffBtoAPrime = clock.frameAtBeat(28ULL * 4ULL + 1ULL);

    // Section A: phrases 0..2 (bars 0..11)
    for (std::uint32_t p = 0; p < 3U; ++p) {
        std::array<ChordSpec, 4> ch = chordsA;
        bool isCrossPad = false;
        std::uint64_t crossOff = 0ULL;
        if (p == 2U) {
            ch[3].openPadSustain = true;
            isCrossPad = true;
            crossOff = noteOffAtoB;
        }
        const CadenceGoal goal = (p == 2U) ? CadenceGoal::ContrastShift : CadenceGoal::Sustain;
        PhrasePlan& ph = phrases[p];
        ph = MusicPlanner::makePhrasePlan(clock, form.sections[0], p, ch, goal);
        ph.targetTension = kSectionATensions[p];
        ph.isCrossSectionPadPhrase = isCrossPad;
        ph.crossSectionNoteOffFrame = crossOff;
        ph.delayCorpoOnsetByOneBeat = false;
        ph.maskTrama = (p == 0U);
        ph.recipeSet = CandidateRecipeSet::Standard;
        ph.motifSource = (p == 0U || p == 2U) ? MotifSource::SectionBase : MotifSource::PreviousWinner;
    }

    // Section B: phrases 3..6 (bars 12..27)
    for (std::uint32_t p = 0; p < 4U; ++p) {
        std::array<ChordSpec, 4> ch = !bAlternative ? chordsB : ((p == 3U) ? chordsBCadence : chordsBLoop);
        bool isCrossPad = false;
        std::uint64_t crossOff = 0ULL;
        if (p == 3U) {
            ch[3].openPadSustain = true;
            isCrossPad = true;
            crossOff = noteOffBtoAPrime;
        }
        const CadenceGoal goal = (p == 3U) ? CadenceGoal::ContrastShift : CadenceGoal::Sustain;
        PhrasePlan& ph = phrases[3U + p];
        ph = MusicPlanner::makePhrasePlan(clock, form.sections[1], p, ch, goal);
        ph.targetTension = kSectionBTensions[p];
        ph.isCrossSectionPadPhrase = isCrossPad;
        ph.crossSectionNoteOffFrame = crossOff;
        ph.delayCorpoOnsetByOneBeat = (p == 0U);
        ph.recipeSet = CandidateRecipeSet::ContrastB;
        if (p == 1U) {
            ph.metricState = MetricState::Spostato;
            ph.pulsoDisplacementSteps = static_cast<std::int32_t>(norm.bDisplacementSteps);
        } else if (p == 2U) {
            ph.metricState = MetricState::Ritorno;
        }
        ph.maskTrama = (p == 1U);
        ph.motifSource = (p == 0U || p == 3U) ? MotifSource::SectionBase : MotifSource::PreviousWinner;
    }

    // Section A': phrases 7..9 (bars 28..39)
    const std::array<float, 3> aPrimeTensions{
        0.35f,
        norm.aPrimePulsoRest ? 0.25f : 0.45f,
        0.20f
    };
    for (std::uint32_t p = 0; p < 3U; ++p) {
        const CadenceGoal goal = (p == 2U) ? CadenceGoal::ModalResolution : CadenceGoal::Sustain;
        PhrasePlan& ph = phrases[7U + p];
        ph = MusicPlanner::makePhrasePlan(clock, form.sections[2], p, chordsA, goal);
        ph.targetTension = aPrimeTensions[p];
        ph.isCrossSectionPadPhrase = false;
        ph.crossSectionNoteOffFrame = 0ULL;
        ph.delayCorpoOnsetByOneBeat = (p == 0U);
        ph.recipeSet = CandidateRecipeSet::RepriseAPrime;
        ph.releaseLeadFrames = (p == 2U) ? kFixtureM24V1ReleaseLeadFrames : 0ULL;
        ph.maskTrama = (p == 0U);
        ph.maskPulso = (p == 1U) && norm.aPrimePulsoRest;
        ph.motifSource = (p == 0U) ? MotifSource::RecallSectionOpening
                       : (p == 2U) ? MotifSource::SectionBase
                                   : MotifSource::PreviousWinner;
        ph.recallSection = 0U;
    }

    for (std::uint32_t g = 0; g < kLevelFormM3PhraseCount; ++g) {
        PhrasePlan& ph = phrases[g];
        const std::uint32_t sec = ph.sectionIndex;
        const RationalBpm bpm = form.sections[sec].tempoMap.bpm;

        ph.melodyFollowsChords = true;
        ph.melodySource = norm.useAuthoredT3 ? MelodySource::AuthoredT3 : MelodySource::Generator;
        ph.melodyTablePhrase = kMelodyTablePhrases[g];

        ph.bassPhraseNumber = g;
        if (g == 0U) {
            ph.bassMode = BassMode::None;
        } else if (g == 1U || g == 4U || g == 5U || g == 8U) {
            ph.bassMode = BassMode::Cells;
        } else {
            ph.bassMode = BassMode::Pedal;
        }
        ph.bassCopyPairFrom = (g == 8U) ? 1 : -1;
        ph.bassVelocity = kSectionBassVelocities[sec];
        ph.bassBarSeconds = (4.0 * 60.0 * static_cast<double>(bpm.denominator)) / static_cast<double>(bpm.numerator);
        if (g == 9U) {
            ph.resolveFinalBarToTonic = !norm.useAuthoredT3;
        }
    }

    return phrases;
}

LevelFormM3PlanResult planLevelFormM3(
    std::uint64_t runSeed,
    const LevelFormM3Profile& profile,
    core::PolicyVersionId policy,
    std::uint64_t initialTransportEpoch) {
    LevelFormM3PlanResult result{};
    result.profile = normalizeProfile(profile);
    result.form = makeLevelFormM3Form(result.profile);

    const std::optional<MusicClock> clockOpt = makeLevelFormM3Clock(result.profile);
    if (!clockOpt.has_value()) {
        return result;
    }
    const MusicClock& clock = *clockOpt;

    result.sectionBoundariesFrames.boundaryB = clock.frameAtBar(result.form.sections[1].startBar);
    result.sectionBoundariesFrames.boundaryAPrime = clock.frameAtBar(result.form.sections[2].startBar);
    result.sectionBoundariesFrames.endOfFormFrame = clock.frameAtBar(kLevelFormM3BarCount);
    result.durationSeconds =
        static_cast<double>(result.sectionBoundariesFrames.endOfFormFrame) / static_cast<double>(core::kSampleRate);

    result.phrases = makeLevelFormM3Phrases(clock, result.profile);
    result.intentsPerPhrase.resize(kLevelFormM3PhraseCount);

    MusicPlannerConfig plannerCfg{};
    plannerCfg.runSeed = runSeed;
    plannerCfg.policyVersion = policy;
    plannerCfg.candidateCount = 8U;
    plannerCfg.sampleRate = static_cast<std::uint32_t>(core::kSampleRate);
    plannerCfg.lookaheadFrames = AudioSchedulerConfig{}.lookaheadFrames;

    MusicPlanner planner{plannerCfg};
    planner.setFormPlan(result.form);

    for (std::uint32_t i = 0; i < kLevelFormM3PhraseCount; ++i) {
        const std::uint64_t epoch = initialTransportEpoch + static_cast<std::uint64_t>(result.phrases[i].sectionIndex);
        planner.planPhrase(result.phrases[i], clock, 0ULL, epoch, result.intentsPerPhrase[i], nullptr);
    }

    result.traces = planner.decisionTraces();
    result.noteOffs = planner.plannedNoteOffs();
    result.totalRule2Steals = planner.voiceTracker().heldVoiceSteals();

    bool allPlansOk = (result.traces.size() == kLevelFormM3PhraseCount);
    for (const auto& tr : result.traces) {
        if (tr.fallbackTriggered) {
            ++result.fallbackPhraseCount;
        }
        if (tr.planViolation != HardConstraintViolation::None || tr.fallbackTriggered || tr.finalBarTonicRejected) {
            allPlansOk = false;
        }
    }

    // Build PhraseMusicContext per phrase and inspect Vettore MIDI ceiling
    bool allContextsOk = true;
    bool seenTrama = false;
    std::int32_t maxVettore = 0;
    bool hasVettore = false;

    for (std::uint32_t i = 0; i < kLevelFormM3PhraseCount; ++i) {
        const PhrasePlan& ph = result.phrases[i];
        const bool isFirstTrama = !seenTrama && !ph.maskTrama;
        if (!ph.maskTrama) {
            seenTrama = true;
        }

        if (i < result.traces.size()) {
            const PhraseContextInput ctxInput{
                .clock = clock,
                .phrase = ph,
                .trace = result.traces[i],
                .intents = result.intentsPerPhrase[i],
                .previousPhrase = (i > 0U) ? &result.phrases[i - 1U] : nullptr,
                .nextPhrase = (i + 1U < kLevelFormM3PhraseCount) ? &result.phrases[i + 1U] : nullptr,
                .globalPhraseIndex = i,
                .isFirstPhraseWithTrama = isFirstTrama,
                .transportEpoch = initialTransportEpoch + static_cast<std::uint64_t>(ph.sectionIndex)
            };
            const std::optional<core::PhraseMusicContext> ctx = buildPhraseMusicContext(ctxInput);
            if (ctx.has_value()) {
                result.contexts[i] = *ctx;
            } else {
                allContextsOk = false;
            }
        } else {
            allContextsOk = false;
        }

        for (const auto& e : result.intentsPerPhrase[i]) {
            if (e.role == MusicRole::Vettore && e.pitchHz > 0.0f && std::isfinite(e.pitchHz)) {
                const std::int32_t midi = static_cast<std::int32_t>(
                    std::lround(69.0 + 12.0 * std::log2(static_cast<double>(e.pitchHz) / 440.0)));
                maxVettore = hasVettore ? (std::max)(maxVettore, midi) : midi;
                hasVettore = true;
            }
        }
    }
    result.maxVettoreMidi = hasVettore ? maxVettore : 0;

    // Isolate Corpo (VoiceLane::Default) in SimulatedVoiceTracker to verify zero Rule-2 steals at section boundaries (phrases 3 & 7)
    SimulatedVoiceTracker corpoTracker{};
    for (std::uint32_t i = 0; i < kLevelFormM3PhraseCount; ++i) {
        const std::uint32_t stealsBefore = corpoTracker.heldVoiceSteals();
        for (const auto& e : result.intentsPerPhrase[i]) {
            if (e.role == MusicRole::Corpo && e.lane == VoiceLane::Default) {
                bool stolen = false;
                (void)corpoTracker.simulateNoteOn(e.role, e.eventId, e.sampleFrame, e.durationFrames, e.pitchHz, stolen);
            }
        }
        for (const auto& e : result.intentsPerPhrase[i]) {
            if (e.role == MusicRole::Corpo && e.lane == VoiceLane::Default && e.durationFrames == 0U) {
                for (const auto& off : result.noteOffs) {
                    if (off.eventId == e.eventId && off.role == e.role) {
                        corpoTracker.simulateNoteOff(e.role, e.eventId, off.sampleFrame);
                        break;
                    }
                }
            }
        }
        if (i == 3U || i == 7U) {
            result.boundaryCorpoRule2Steals += (corpoTracker.heldVoiceSteals() - stealsBefore);
        }
    }

    result.contentFingerprint = musicalContentFingerprint(
        result.intentsPerPhrase,
        result.noteOffs,
        static_cast<std::uint32_t>(core::kSampleRate));

    result.valid = allPlansOk && allContextsOk && result.contentFingerprint.valid;
    return result;
}

} // namespace cymatica::audio
