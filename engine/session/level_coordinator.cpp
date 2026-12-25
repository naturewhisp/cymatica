#include "level_coordinator.h"

#include "music_pattern_bridge.h"
#include "sim_time.h"

#include <algorithm>
#include <utility>

namespace cymatica::session {

namespace {

constexpr std::uint32_t kSampleRate = static_cast<std::uint32_t>(core::kSampleRate);
constexpr std::uint32_t kPhrases = audio::kLevelFormM3PhraseCount;
constexpr std::uint32_t kPhraseBarCount = static_cast<std::uint32_t>(core::kPhraseBars);
constexpr std::uint64_t kEngineEpoch = 1; // the engine starts at 120 BPM, epoch 1; every tempo change adds one
constexpr std::uint64_t kStartId = 1;
constexpr std::uint64_t kStopId = 2;
constexpr std::uint64_t kFirstTempoId = 10;
constexpr std::uint64_t kFirstPauseId = 1'000;
constexpr std::string_view kTempoChangeReason = "unplanned_tempo_change";

std::string_view stageProblem(gameplay::StageResult r) noexcept {
    switch (r) {
        case gameplay::StageResult::Staged: return "Staged";
        case gameplay::StageResult::EmptyPattern: return "EmptyPattern";
        case gameplay::StageResult::QueueFull: return "QueueFull";
        case gameplay::StageResult::OverPlanLimit: return "OverPlanLimit";
        case gameplay::StageResult::OverSpawnLimit: return "OverSpawnLimit";
        case gameplay::StageResult::AlreadyExposed: return "AlreadyExposed";
        case gameplay::StageResult::DuplicatePattern: return "DuplicatePattern";
        case gameplay::StageResult::DuplicateEvent: return "DuplicateEvent";
    }
    return "Unknown";
}

audio::MusicPlannerConfig plannerConfig(std::uint64_t seed) noexcept {
    return {.runSeed = seed,
            .policyVersion = audio::kPlannerPolicyVersion,
            .candidateCount = 8,
            .sampleRate = kSampleRate,
            .lookaheadFrames = audio::AudioSchedulerConfig{}.lookaheadFrames};
}

} // namespace

std::string_view slotStatus(const LevelSlot& slot) noexcept {
    if (slot.recoveryWindow) return "RecoveryWindow";
    switch (slot.decision.pause) {
        case generation::PauseReason::None: return "Staged";
        case generation::PauseReason::MusicalRest: return "MusicalRest";
        case generation::PauseReason::PressureLimit: return "PressureLimit";
        case generation::PauseReason::NoCandidate: return "NoCandidate";
    }
    return "Unknown";
}

bool seedAllowed(const LevelConfig& config) noexcept {
    return config.seed >= kFirstToolSeed || (config.playtest && config.playtest->opens(config.seed));
}

LevelCoordinator::LevelCoordinator(const LevelConfig& config, const generation::PatternCatalog& catalog)
    : config_(config), catalog_(catalog), planner_(plannerConfig(config.seed)), notes_({.sampleRate = kSampleRate}) {
    if (!seedAllowed(config)) {
        fail("seeds below 100 are kept for the playtest (ADR-0011 P-04)");
        return;
    }
    if (catalog_.patterns.empty()) {
        fail("the pattern catalog is empty");
        return;
    }
    record_.buildId = CYMATICA_BUILD_ID;
    record_.runSeed = config.seed;
    record_.mode = kLevelRunMode;
    record_.difficultyPolicy = "fixed-m3";
    record_.gameplay = replay::GameplayVersions{
        .mappingMode = std::string(generation::kMappingModeNames[static_cast<std::size_t>(config.mapping)]),
        .catalogFingerprint = catalog_.fingerprint};
    record_.decisions.reserve(kLevelSlotCount);

    music_.profile = audio::drawLevelFormM3Profile(config.seed);
    music_.form = audio::makeLevelFormM3Form(music_.profile);
    music_.intentsPerPhrase.resize(kPhrases);
    planner_.setFormPlan(music_.form);
    tempoChanges_.reserve(audio::MusicClock::kMaxTempoSegments);
    tempoAcks_.reserve(audio::MusicClock::kMaxTempoSegments);
    nextTempoId_ = kFirstTempoId;
    for (std::size_t s = 0; s < music_.form.sectionCount; ++s) {
        tempoChanges_.push_back({music_.form.sections[s].startBar, music_.form.sections[s].tempoMap, nextTempoId_++});
    }
    slots_.resize(kLevelSlotCount);
    for (std::uint32_t i = 0; i < kLevelSlotCount; ++i) {
        slots_[i].hazards.reserve(generation::PatternBuffer::kCapacity);
    }
    live_.reserve(core::kDiscPoolCapacity + core::kExtendedPoolCapacity);
    if (!layOutForm()) {
        fail("the form of the piece has no valid clock");
        return;
    }
    makeGenerator();
    while (planOne(core::kOperationalMarginFrames) != Work::None) {}
}

LevelCoordinator::~LevelCoordinator() = default;

bool LevelCoordinator::layOutForm() {
    auto clock = audio::MusicClock::create(core::kSampleRate, tempoChanges_.front().map);
    if (!clock) return false;
    for (std::size_t i = 1; i < tempoChanges_.size(); ++i) {
        if (!clock->setTempoMap(tempoChanges_[i].map, clock->frameAtBar(tempoChanges_[i].bar))) return false;
    }
    if (audio::validateGameplayClock(*clock) != audio::GameplayClockStatus::Ok) return false;
    clock_ = *clock;
    music_.sections = {.boundaryB = clock_.frameAtBar(music_.form.sections[1].startBar),
                       .boundaryAPrime = clock_.frameAtBar(music_.form.sections[2].startBar),
                       .endOfFormFrame = clock_.frameAtBar(audio::kLevelFormM3BarCount)};
    const auto phrases = audio::makeLevelFormM3Phrases(clock_, music_.profile);
    notes_.setFinalReleaseFrom(endFrame() - std::min(phrases.back().releaseLeadFrames, endFrame()));
    for (std::uint32_t p = phrasesPlanned_; p < kPhrases; ++p) {
        music_.phrases[p] = phrases[p];
        const auto metrics = audio::computePhraseSlotMetrics(clock_, phrases[p].startBar, phrases[p].barCount);
        if (!metrics || metrics->slotCount != kSlotsPerPhrase) return false;
        metrics_[p] = *metrics;
        // As the form does, but from the tempo really in force: the same number unless the tempo changed.
        const auto bpm = audio::barBeatAnchor(clock_, phrases[p].startBar).tempoMap.bpm;
        music_.phrases[p].bassBarSeconds = 4.0 * 60.0 * static_cast<double>(bpm.denominator) / static_cast<double>(bpm.numerator);
    }
    return true;
}

void LevelCoordinator::makeGenerator() {
    generator_ = std::make_unique<generation::CandidateGenerator>(
        catalog_, generation::GeneratorConfig{.runSeed = config_.seed,
                                              .mapping = config_.mapping,
                                              .endOfFormFrame = endFrame(),
                                              .totalSlots = kLevelSlotCount});
}

std::uint64_t LevelCoordinator::now() const noexcept { return std::max(nextTick_ * core::kFramesPerTick, renderCursor_); }

std::uint64_t LevelCoordinator::epochAtBar(std::uint32_t bar) const noexcept {
    return kEngineEpoch + static_cast<std::uint64_t>(std::count_if(tempoChanges_.begin(), tempoChanges_.end(),
                                                                   [bar](const TempoChange& c) { return c.bar <= bar; }));
}

void LevelCoordinator::recordIntervention(std::string_view reason) { record_.recordIntervention(now(), reason, nextTick_); }

// --- Planning ---

LevelCoordinator::Work LevelCoordinator::planOne(std::uint64_t planningFrame) {
    if (!problem_.empty() || planningHeld_) return Work::None;
    if (slotsPlanned_ < phrasesPlanned_ * kSlotsPerPhrase) {
        planSlot();
        return Work::Slot;
    }
    if (phrasesPlanned_ == kPhrases) return Work::None;
    std::uint64_t longestSlot = 0; // of the phrases planned and not over
    for (std::uint32_t p = 0; p < phrasesPlanned_; ++p) {
        if (metrics_[p].endFrame > planningFrame) longestSlot = std::max(longestSlot, metrics_[p].maxSlotDurationFrames);
    }
    if (!audio::shouldPlanPhrase(planningFrame, metrics_[phrasesPlanned_], longestSlot)) return Work::None;
    planPhrase();
    return Work::Phrase;
}

void LevelCoordinator::planPhrase() {
    const std::uint32_t p = phrasesPlanned_;
    const audio::PhrasePlan& phrase = music_.phrases[p];
    const std::uint64_t cut = core::audioCutFrame(now());
    // Before the start there is nothing to be late for. Late: the planner may only write from the cut on, and its own
    // ladder of simpler phrases takes over.
    const bool late = started() && cut > phrase.startFrame;
    if (late) recordIntervention(replay::kPlannerDeadlineMiss);

    checkpoints_[p] = planner_.createCheckpoint();
    auto& intents = music_.intentsPerPhrase[p];
    intents.clear();
    const std::uint64_t epoch = epochAtBar(phrase.startBar);
    planner_.planPhrase(phrase, clock_, late ? cut : 0, epoch, intents, &notes_);
    ++phrasesPlanned_;

    const audio::PhraseDecisionTrace& trace = planner_.decisionTraces().back();
    if (trace.planViolation != audio::HardConstraintViolation::None || (!late && (trace.fallbackTriggered || trace.finalBarTonicRejected))) {
        fail("phrase " + std::to_string(p) + ": the music was not planned as the form asks");
        return;
    }
    const auto first = music_.phrases.begin();
    const auto context = audio::buildPhraseMusicContext(
        {.clock = clock_,
         .phrase = phrase,
         .trace = trace,
         .intents = intents,
         .previousPhrase = p > 0 ? &music_.phrases[p - 1] : nullptr,
         .nextPhrase = p + 1 < kPhrases ? &music_.phrases[p + 1] : nullptr,
         .globalPhraseIndex = p,
         .isFirstPhraseWithTrama = !phrase.maskTrama && std::all_of(first, first + p, [](const auto& before) { return before.maskTrama; }),
         .transportEpoch = epoch});
    if (!context || context->slotCount != kSlotsPerPhrase) {
        fail("phrase " + std::to_string(p) + ": the music cannot be read by the patterns");
        return;
    }
    music_.contexts[p] = *context;
}

void LevelCoordinator::planSlot() {
    const std::uint32_t index = slotsPlanned_;
    LevelSlot& s = slots_[index];
    s.slotIndex = index;
    s.phrase = index / kSlotsPerPhrase;
    s.slot = index % kSlotsPerPhrase;
    s.hazards.clear();
    s.figure = {};
    s.exposeFrame = UINT64_MAX;
    s.firstTick = s.endTick = 0;
    s.recoveryWindow = s.committedBeforeTempoChange = false;

    const core::PhraseMusicContext& music = music_.contexts[s.phrase];
    s.decision = generator_->generateSlot(music, s.slot, plan_.occupancy(), buffer_);
    if (s.decision.pause == generation::PauseReason::None && started() &&
        audio::isPatternCommitted(buffer_.exposeFrame(), now())) {
        // Too late to be announced as planned: thrown away without using its ids, and the slot rests.
        recordIntervention(replay::kPlannerDeadlineMiss);
        s.recoveryWindow = true;
        if (!generator_->rewindTo(s.phrase, s.slot)) fail("slot " + std::to_string(index) + ": the late pattern cannot be undone");
        recoveryContext_ = music;
        recoveryContext_.isFallbackPhrase = true;
        s.decision = generator_->generateSlot(recoveryContext_, s.slot, plan_.occupancy(), buffer_);
    }
    // A phrase that fell silent because it was late rests for the same cause: only a late phrase can be a fallback.
    s.recoveryWindow = s.recoveryWindow || music.isFallbackPhrase;
    if (s.decision.pause == generation::PauseReason::None) {
        const auto hazards = buffer_.hazards();
        const auto staged = plan_.stagePattern(nextPatternId_++, hazards);
        if (staged != gameplay::StageResult::Staged) {
            fail("slot " + std::to_string(index) + ": the queue refused pattern " + s.decision.patternId + " (" + std::string(stageProblem(staged)) + ")");
            return;
        }
        s.hazards.assign(hazards.begin(), hazards.end());
        s.figure = buffer_.figure;
        s.exposeFrame = buffer_.exposeFrame();
        s.firstTick = core::frameToTick(s.exposeFrame);
        for (const auto& h : hazards) s.endTick = std::max(s.endTick, h.timing.endTick());
    }
    record_.decisions.push_back({.decisionId = s.decision.decisionId,
                                 .sampleFrame = music.barStartFrames[s.slot * music.barsPerSlot],
                                 .patternTag = s.decision.pause == generation::PauseReason::None ? s.decision.patternId : std::string(slotStatus(s))});
    ++slotsPlanned_;
}

std::optional<std::uint64_t> LevelCoordinator::requestTempoMap(const audio::TempoMap& map) {
    const audio::TempoMap& form = music_.form.sections[0].tempoMap;
    if (!problem_.empty() || stopSent_ || audio::validateGameplayTempoMap(map) != audio::GameplayClockStatus::Ok ||
        map.timeSignatureNum != form.timeSignatureNum || map.timeSignatureDen != form.timeSignatureDen ||
        map.beatsPerBar != form.beatsPerBar || tempoChanges_.size() == audio::MusicClock::kMaxTempoSegments) {
        return std::nullopt;
    }
    // The first phrase the command can still reach, after every change the engine already has.
    const std::uint64_t at = now();
    std::uint32_t phrase = 1;
    for (; phrase < kPhrases; ++phrase) {
        const std::uint32_t bar = phrase * kPhraseBarCount;
        const bool known = std::any_of(tempoChanges_.begin(), tempoChanges_.end(), [bar](const TempoChange& c) { return c.sent && c.bar >= bar; });
        if (!known && at + audio::tempoMapDispatchLeadFrames(clock_, bar) <= clock_.frameAtBar(bar)) break;
    }
    if (phrase == kPhrases) return std::nullopt;
    const std::uint32_t bar = phrase * kPhraseBarCount;
    const std::uint64_t boundary = clock_.frameAtBar(bar);

    const auto place = std::find_if(tempoChanges_.begin(), tempoChanges_.end(), [bar](const TempoChange& c) { return c.bar >= bar; });
    if (place != tempoChanges_.end() && place->bar == bar) place->map = map;
    else tempoChanges_.insert(place, {bar, map, nextTempoId_++});
    recordIntervention(kTempoChangeReason);

    // Music. Before the boundary nothing moves, and the boundary lies past the audio cut: revoking from there leaves
    // out only notes that would come back the same.
    (void)notes_.revokeFromFrame(boundary);
    if (phrasesPlanned_ > phrase) {
        planner_.restoreCheckpoint(checkpoints_[phrase]);
        phrasesPlanned_ = phrase;
    }
    if (!layOutForm()) {
        fail("the tempo change leaves the form without a valid clock");
        return std::nullopt;
    }

    // Threats: whole patterns, from the pattern cut. Slots expose in order, so what stays is the first part.
    const std::uint64_t cut = core::patternCutFrame(at);
    (void)plan_.revokeFromExposeFrame(cut);
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < slotsPlanned_; ++i) {
        if (slots_[i].exposeFrame < cut) kept = i + 1; // a pause exposes nothing: it stays only before a kept pattern
    }
    for (std::uint32_t i = 0; i < kept; ++i) {
        LevelSlot& s = slots_[i];
        s.committedBeforeTempoChange = s.committedBeforeTempoChange ||
            std::any_of(s.hazards.begin(), s.hazards.end(), [boundary](const auto& h) { return h.timing.endFrame() > boundary; });
    }
    slotsPlanned_ = kept;
    record_.decisions.resize(kept);
    // The generator knows the end of the form from its construction, so a new one decides the kept slots again.
    makeGenerator();
    std::vector<core::OccupancyInterval> before;
    for (std::uint32_t i = 0; i < kept; ++i) {
        const LevelSlot& s = slots_[i];
        recoveryContext_ = music_.contexts[s.phrase];
        recoveryContext_.isFallbackPhrase = recoveryContext_.isFallbackPhrase || s.recoveryWindow;
        const auto again = generator_->generateSlot(recoveryContext_, s.slot, before, buffer_);
        if (!(again == s.decision)) fail("slot " + std::to_string(i) + ": decided otherwise after the tempo change");
        for (const auto& h : s.hazards) before.push_back({h.timing.telegraphTick(), h.timing.endTick(), core::poolOf(h.body.shape)});
    }
    while (planOne(at + core::kOperationalMarginFrames) != Work::None) {}
    return boundary;
}

generation::LevelValidityReport LevelCoordinator::validity() const {
    std::vector<generation::SlotDecision> decisions;
    std::vector<core::OccupancyInterval> intervals;
    for (const LevelSlot& s : slots()) {
        decisions.push_back(s.decision);
        for (const auto& h : s.hazards) intervals.push_back({h.timing.telegraphTick(), h.timing.endTick(), core::poolOf(h.body.shape)});
    }
    return generation::validateGeneratedLevel(decisions, intervals, core::frameToTick(endFrame()), static_cast<std::uint32_t>(config_.walls.size()));
}

// --- Audio ---

void LevelCoordinator::startAudio(audio::AudioEngine& engine) {
    TempoChange& first = tempoChanges_.front();
    first.sent = engine.sendCommand(audio::AudioCommand::makeSetTempoMap(first.commandId, first.map, 0));
    // paramF32 is the level of the diagnostic tone: silent, only the piece sounds.
    const bool startSent = engine.sendCommand({.commandId = kStartId, .type = audio::AudioCommandType::Start, .paramF32 = 0.0f});
    if (!first.sent || !startSent) fail("the audio engine did not take the start of the piece");
    feedAudio(0, engine);
}

void LevelCoordinator::feedAudio(std::uint64_t renderCursor, audio::AudioEngine& engine) {
    renderCursor_ = std::max(renderCursor_, renderCursor);
    // Each command once, a bar ahead and never later than the audio cut (D-M3-07).
    const auto due = [&](std::uint32_t bar) {
        return renderCursor + audio::tempoMapDispatchLeadFrames(clock_, bar) >= clock_.frameAtBar(bar);
    };
    bool allSent = true;
    for (TempoChange& c : tempoChanges_) {
        if (c.sent) continue;
        c.sent = due(c.bar) && engine.sendCommand(audio::AudioCommand::makeSetTempoMap(c.commandId, c.map, clock_.frameAtBar(c.bar)));
        if (!c.sent) { // not yet, or the queue is full: again at the next call
            allSent = false;
            break;
        }
    }
    if (allSent && !stopSent_ && due(audio::kLevelFormM3BarCount)) {
        stopSent_ = engine.sendCommand({.commandId = kStopId, .type = audio::AudioCommandType::Stop, .targetSampleFrame = stopFrame()});
    }
    if (!stopped()) (void)notes_.dispatchDueEvents(renderCursor, engine);
    audio::AudioCommandAck ack{};
    while (engine.pollAck(ack)) onAck(ack);
}

void LevelCoordinator::onAck(const audio::AudioCommandAck& ack) {
    const bool applied = ack.status == audio::AudioCommandStatus::Applied;
    if (!applied) ++rejectedCommands_;
    if (ack.commandId == kStopId) {
        stopAck_ = ack;
    } else if (ack.commandId >= kFirstTempoId && ack.commandId < nextTempoId_) {
        if (applied) tempoAcks_.push_back(ack);
    } else if (pausePending_ && ack.commandId == nextPauseId_) {
        pausePending_ = false;
        if (applied) paused_ = !paused_;
    }
}

bool LevelCoordinator::togglePause(audio::AudioEngine& engine) {
    if (pausePending_ || stopped() || (over() && !paused_)) return false;
    const std::uint64_t id = std::max(nextPauseId_ + 1, kFirstPauseId);
    if (!engine.sendCommand({.commandId = id, .type = paused_ ? audio::AudioCommandType::Resume : audio::AudioCommandType::Pause})) {
        return false;
    }
    nextPauseId_ = id;
    pausePending_ = true;
    return true;
}

std::uint64_t LevelCoordinator::tempoEpochAt(std::uint64_t frame) const noexcept {
    std::uint64_t epoch = 0;
    for (const auto& ack : tempoAcks_) {
        if (ack.sampleFrame <= frame) epoch = ack.transportEpoch;
    }
    return epoch;
}

// --- Threats ---

void LevelCoordinator::step() {
    // The tick alone decides when to plan, so a run and its rehearsal plan on the same ticks. The operational margin
    // stands for the lead of the render cursor over the tick, which the rule of D-M3-07 counts and a rehearsal lacks.
    lastWork_ = planOne(nextTick_ * core::kFramesPerTick + core::kOperationalMarginFrames);
    for (const gameplay::PlanEvent& e : plan_.eventsForTick(nextTick_)) {
        if (e.kind == core::PlanEventKind::Telegraph) {
            if (const auto handle = pool_.claim(*e.hazard)) live_.push_back({e.eventId, *handle});
            else ++threatsWithoutPlace_;
        } else if (e.kind == core::PlanEventKind::End) {
            const auto it = std::find_if(live_.begin(), live_.end(), [&](const Live& l) { return l.eventId == e.eventId; });
            if (it == live_.end()) continue; // it had no place
            (void)pool_.release(it->handle);
            *it = live_.back();
            live_.pop_back();
        }
    }
    ++nextTick_;
}

std::uint32_t LevelCoordinator::liveActive() const noexcept {
    if (nextTick_ == 0) return 0;
    return static_cast<std::uint32_t>(std::count_if(live_.begin(), live_.end(), [&](const Live& l) {
        const auto* h = pool_.find(l.handle);
        return h != nullptr && h->timing.activeAt(nextTick_ - 1);
    }));
}

std::uint32_t LevelCoordinator::liveTelegraphs() const noexcept {
    return static_cast<std::uint32_t>(live_.size()) - liveActive();
}

gameplay::SimulationView LevelCoordinator::view(std::uint32_t framesPast) const noexcept {
    const std::uint64_t past = std::min<std::uint64_t>(framesPast, core::kFramesPerTick - 1);
    gameplay::SimulationView v;
    v.tick = nextTick_ == 0 ? 0 : nextTick_ - 1;
    v.hazards = &pool_;
    v.walls = config_.walls;
    v.showPlayer = false;
    v.interpolation = static_cast<float>(past) / static_cast<float>(core::kFramesPerTick);
    const std::uint64_t frame = v.tick * core::kFramesPerTick + past;
    // After the last note the plate is at rest: phase 0 leaves its border still.
    if (frame < endFrame()) v.beatPhase = clock_.positionAtFrame(frame, 0).beatPhase;
    // The plate shows the figure of the pattern exposed last among those with one, while its threats last.
    for (const LevelSlot& s : slots()) {
        if (s.figure.valid() && v.tick >= s.firstTick && v.tick < s.endTick) v.figure = s.figure;
    }
    return v;
}

} // namespace cymatica::session
