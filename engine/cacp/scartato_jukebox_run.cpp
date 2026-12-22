// Not compiled. The first part of the jukebox (M3.2, test threats): replaced in M3.4 by engine/session.
#include "jukebox.h"

#include "fixed_step.h"
#include "pattern_family.h"
#include "sim_time.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <utility>

namespace cymatica::cacp {

namespace {

constexpr std::uint32_t kSampleRate = static_cast<std::uint32_t>(core::kSampleRate);
constexpr std::uint64_t kEpochA = 2; // the engine starts at 120 BPM, epoch 1; the tempo of section A makes it 2
constexpr std::uint64_t kTempoAId = 1;
constexpr std::uint64_t kStartId = 2;
constexpr std::uint64_t kTempoBId = 3;
constexpr std::uint64_t kTempoAPrimeId = 4;
constexpr std::uint64_t kStopId = 5;
constexpr std::uint64_t kFirstPauseId = 100;
// A pattern is staged one second before its slot could no longer be planned (D-M3-07).
constexpr std::uint64_t kStagingLeadFrames = core::patternCutFrame(0) + core::kMinMutableBeyondSlotFrames;
constexpr std::uint64_t kEventIdsPerSlot = 1'000;
static_assert(kEventIdsPerSlot > generation::PatternBuffer::kCapacity);

const char* stageProblem(gameplay::StageResult r) noexcept {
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

std::uint32_t slotAnchor(const core::PhraseMusicContext& music, std::uint32_t slot) noexcept {
    std::uint32_t sixteenth = 0;
    for (std::uint32_t bar = 0; bar < slot * music.barsPerSlot && bar < core::kPhraseBars; ++bar) {
        sixteenth += music.sixteenthsPerBar[bar];
    }
    return sixteenth;
}

} // namespace

ThreatSource testThreats(const generation::PatternCatalog& catalog, std::uint64_t endOfFormFrame) {
    auto cycle = std::make_shared<std::vector<generation::PatternDefinition>>(catalog.patterns);
    // Short patterns first: only they fit the first slot of the level, whose first bar has no activation.
    std::stable_sort(cycle->begin(), cycle->end(), [](const auto& a, const auto& b) {
        const auto key = [](const auto& p) { return std::pair{p.durationSixteenths > 16, p.family}; };
        return key(a) < key(b);
    });
    return [cycle, endOfFormFrame](const core::PhraseMusicContext& music, std::uint32_t slot,
                                   std::span<const core::OccupancyInterval>, generation::PatternBuffer& out) {
        out.clear();
        if (cycle->empty()) return SlotThreats{{}, "EmptyCatalog"};
        const std::uint32_t index = music.globalPhraseIndex * music.slotCount + slot;
        const auto& pattern = (*cycle)[index % cycle->size()];
        const std::uint32_t begin = slotAnchor(music, slot);
        const generation::GenerationContext context{
            .music = music,
            .slot = slot,
            .anchorSixteenth = begin + (index == 0 ? music.sixteenthsPerBar[0] : 0),
            .endSixteenth = slotAnchor(music, slot + 1),
            .lastEndFrame = endOfFormFrame,
            .firstEventId = index * kEventIdsPerSlot + 1};
        const generation::PatternParameters baseline{.steps = pattern.safeBaseline};
        const auto result = generation::familySpec(pattern.family).generate(pattern, baseline, context, out);
        if (result == generation::GenerateResult::Ok) return SlotThreats{pattern.id, {}};
        out.clear();
        return SlotThreats{pattern.id, std::string(generation::toString(result))};
    };
}

JukeboxRun::JukeboxRun(std::uint64_t seed, const generation::PatternCatalog& catalog)
    : notes_({.sampleRate = kSampleRate}) {
    if (seed < kJukeboxFirstSeed) return;
    music_ = audio::planLevelFormM3(seed, audio::drawLevelFormM3Profile(seed), audio::kPlannerPolicyVersion, kEpochA);
    if (!music_.valid) return;
    clock_ = audio::makeLevelFormM3Clock(music_.profile);
    if (!clock_) return;
    for (const auto& phrase : music_.intentsPerPhrase) {
        for (const auto& intent : phrase) notes_.scheduleIntent(intent, intent.transportEpoch);
    }
    for (const auto& off : music_.noteOffs) {
        notes_.scheduleNoteOff(off.eventId, off.role, off.sampleFrame, off.transportEpoch);
    }
    threats_ = testThreats(catalog, endFrame()); // the one line M3.4 changes to play the generator
    live_.reserve(core::kDiscPoolCapacity + core::kExtendedPoolCapacity);
    planSlots();
}

// --- Audio ---

void JukeboxRun::startAudio(audio::AudioEngine& engine) {
    (void)engine.sendCommand(audio::AudioCommand::makeSetTempoMap(kTempoAId, music_.form.sections[0].tempoMap, 0));
    // paramF32 is the level of the diagnostic tone: silent, only the piece sounds.
    (void)engine.sendCommand({.commandId = kStartId, .type = audio::AudioCommandType::Start, .paramF32 = 0.0f});
    feedAudio(0, engine);
}

void JukeboxRun::feedAudio(std::uint64_t renderCursor, audio::AudioEngine& engine) {
    // Sent once, a bar ahead and never later than the audio cut (D-M3-07), as in runLevelFormM3Offline.
    const auto& at = music_.sectionBoundariesFrames;
    const auto& sections = music_.form.sections;
    const std::array<audio::AudioCommand, 3> commands{
        audio::AudioCommand::makeSetTempoMap(kTempoBId, sections[1].tempoMap, at.boundaryB),
        audio::AudioCommand::makeSetTempoMap(kTempoAPrimeId, sections[2].tempoMap, at.boundaryAPrime),
        audio::AudioCommand{.commandId = kStopId, .type = audio::AudioCommandType::Stop,
                            .targetSampleFrame = at.endOfFormFrame}};
    const std::array<std::uint32_t, 3> bars{sections[1].startBar, sections[2].startBar, audio::kLevelFormM3BarCount};
    while (commandsSent_ < commands.size()) {
        const auto& command = commands[commandsSent_];
        const std::uint64_t cut = command.targetSampleFrame - core::audioCutFrame(0);
        if (renderCursor < std::min(clock_->frameAtBar(bars[commandsSent_] - 1), cut)) break;
        if (!engine.sendCommand(command)) break; // queue full: again at the next call
        ++commandsSent_;
    }
    if (!stopped()) (void)notes_.dispatchDueEvents(renderCursor, engine);
    audio::AudioCommandAck ack{};
    while (engine.pollAck(ack)) onAck(ack);
}

void JukeboxRun::onAck(const audio::AudioCommandAck& ack) {
    const bool applied = ack.status == audio::AudioCommandStatus::Applied;
    if (!applied) ++rejectedCommands_;
    if (ack.commandId == kTempoAId || ack.commandId == kTempoBId || ack.commandId == kTempoAPrimeId) {
        if (applied) tempoAcks_.push_back(ack);
    } else if (ack.commandId == kStopId) {
        stopAck_ = ack;
    } else if (pausePending_ && ack.commandId == nextPauseId_) {
        pausePending_ = false;
        if (applied) paused_ = !paused_;
    }
}

bool JukeboxRun::togglePause(audio::AudioEngine& engine) {
    if (pausePending_ || stopped()) return false;
    const std::uint64_t id = std::max(nextPauseId_ + 1, kFirstPauseId);
    if (!engine.sendCommand({.commandId = id, .type = paused_ ? audio::AudioCommandType::Resume
                                                             : audio::AudioCommandType::Pause})) {
        return false;
    }
    nextPauseId_ = id;
    pausePending_ = true;
    return true;
}

std::uint64_t JukeboxRun::tempoEpochAt(std::uint64_t frame) const noexcept {
    std::uint64_t epoch = 0;
    for (const auto& ack : tempoAcks_) {
        if (ack.sampleFrame <= frame) epoch = ack.transportEpoch;
    }
    return epoch;
}

// --- Threats ---

void JukeboxRun::planSlots() {
    for (const auto& music : music_.contexts) {
        for (std::uint32_t slot = 0; slot < music.slotCount; ++slot) {
            const std::uint32_t begin = slotAnchor(music, slot);
            const std::size_t back = std::min<std::size_t>(core::kMaxTelegraphSixteenths, begin + music.leadSixteenthCount);
            slots_.push_back({music.globalPhraseIndex, slot,
                              music.gridSixteenthFrames[core::kLeadSixteenths + begin - back]});
        }
    }
    patterns_.reserve(slots_.size());
}

void JukeboxRun::stageDueSlots(std::uint64_t tick) {
    const std::uint64_t now = tick * core::kFramesPerTick;
    for (; stagedSlots_ < slots_.size(); ++stagedSlots_) {
        const Slot& s = slots_[stagedSlots_];
        if (s.earliestTelegraphFrame > now + kStagingLeadFrames) return;
        SlotThreats threats = threats_(music_.contexts[s.phrase], s.slot, plan_.occupancy(), buffer_);
        JukeboxPattern p{.slotIndex = static_cast<std::uint32_t>(stagedSlots_), .phrase = s.phrase, .slot = s.slot,
                         .patternId = std::move(threats.patternId), .status = std::move(threats.problem)};
        if (p.status.empty()) {
            const auto hazards = buffer_.hazards();
            const auto staged = plan_.stagePattern(stagedSlots_ + 1, hazards);
            p.status = stageProblem(staged);
            if (staged == gameplay::StageResult::Staged) {
                p.hazards.assign(hazards.begin(), hazards.end());
                p.figure = buffer_.figure;
                p.firstTick = core::frameToTick(buffer_.exposeFrame());
                for (const auto& h : hazards) p.endTick = std::max(p.endTick, h.timing.endTick());
            }
        }
        patterns_.push_back(std::move(p));
    }
}

void JukeboxRun::stepTo(std::uint64_t tick) {
    for (; nextTick_ <= tick; ++nextTick_) {
        stageDueSlots(nextTick_);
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
    }
}

std::uint32_t JukeboxRun::liveActive() const noexcept {
    if (nextTick_ == 0) return 0;
    return static_cast<std::uint32_t>(std::count_if(live_.begin(), live_.end(), [&](const Live& l) {
        const auto* h = pool_.find(l.handle);
        return h != nullptr && h->timing.activeAt(nextTick_ - 1);
    }));
}

std::uint32_t JukeboxRun::liveTelegraphs() const noexcept {
    return static_cast<std::uint32_t>(live_.size()) - liveActive();
}

gameplay::SimulationView JukeboxRun::view(std::uint32_t framesPast) const noexcept {
    const std::uint64_t past = std::min<std::uint64_t>(framesPast, core::kFramesPerTick - 1);
    gameplay::SimulationView v;
    v.tick = nextTick_ == 0 ? 0 : nextTick_ - 1;
    v.hazards = &pool_;
    v.showPlayer = false;
    v.interpolation = static_cast<float>(past) / static_cast<float>(core::kFramesPerTick);
    const std::uint64_t frame = v.tick * core::kFramesPerTick + past;
    // After the last note the plate is at rest: phase 0 leaves its border still.
    if (frame < endFrame()) v.beatPhase = clock_->positionAtFrame(frame, 0).beatPhase;
    // The plate shows the figure of the pattern exposed last among those with one, while its threats last.
    for (const JukeboxPattern& p : patterns_) {
        if (p.figure.valid() && v.tick >= p.firstTick && v.tick < p.endTick) v.figure = p.figure;
    }
    return v;
}

// --- Live clock ---

std::uint64_t PresentationFollower::advance(const audio::AudioTelemetryFrame& telemetry, double deltaSeconds) noexcept {
    if (telemetry.transportState == audio::TransportState::Paused) return static_cast<std::uint64_t>(frame_);
    const double estimate = static_cast<double>(telemetry.presentationCursor);
    double next = frame_ + std::max(deltaSeconds, 0.0) * static_cast<double>(core::kSampleRate);
    const double error = estimate - next;
    next = std::abs(error) > kSnapFrames ? estimate : next + 0.1 * error;
    next = std::min(next, static_cast<double>(telemetry.renderCursor));
    frame_ = std::max(frame_, next);
    return static_cast<std::uint64_t>(frame_);
}

} // namespace cymatica::cacp
