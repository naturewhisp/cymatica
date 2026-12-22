#include "level_play.h"

#include "stable_random.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>

namespace cymatica::session {

namespace {

constexpr const gameplay::PlayerProfile& kProfile = gameplay::kPlayerProfileV1;

std::uint64_t pairOf(float a, float b) noexcept {
    return (static_cast<std::uint64_t>(std::bit_cast<std::uint32_t>(a)) << 32U) | std::bit_cast<std::uint32_t>(b);
}

} // namespace

LevelPlay::LevelPlay(const LevelConfig& config, const generation::PatternCatalog& catalog, core::ActionSource source)
    : level_(config, catalog), commands_(source) {
    reserve();
}

LevelPlay::LevelPlay(const LevelConfig& config, const generation::PatternCatalog& catalog, const core::InputTrace& script)
    : level_(config, catalog), script_(script) {
    reserve();
}

void LevelPlay::reserve() {
    // Every threat hits once at most, and a dash needs its cooldown: no memory is taken in play.
    hits_.reserve(static_cast<std::size_t>(kLevelSlotCount) * generation::PatternBuffer::kCapacity);
    dashTicks_.reserve(static_cast<std::size_t>(core::frameToTick(level_.endFrame()) / kProfile.dashCooldownTicks) + 8);
}

void LevelPlay::readFrame(const core::PhysicalFrameInput& raw, bool focused, audio::AudioEngine& engine) {
    // The engine refused the request the player had been told of: the audio is right.
    if (!level_.pausePending() && level_.paused() != commands_.isPaused()) {
        if (level_.paused()) commands_.onPause();
        else commands_.onResume();
    }
    if (!focused) {
        if (focused_) commands_.onFocusLost();
        focused_ = false;
        return;
    }
    if (!focused_) {
        // Back again: a button of the gamepad already down is not a press, and the rest waits for the next image.
        (void)commands_.beginPhysicalFrame({.gamepadDashDown = raw.gamepadDashDown});
        commands_.onFocusLost();
        focused_ = true;
        return;
    }
    const auto isPause = [](core::PhysicalKeyEvent e) { return e == core::PhysicalKeyEvent::Pause; };
    const bool wanted = std::any_of(raw.keyPressQueue.begin(), raw.keyPressQueue.end(), isPause);
    if (!wanted || level_.togglePause(engine)) {
        (void)commands_.beginPhysicalFrame(raw);
        if (wanted && commands_.isPaused()) ++pauses_;
        return;
    }
    constexpr std::array<core::PhysicalKeyEvent, 1> kDash{core::PhysicalKeyEvent::Dash};
    core::PhysicalFrameInput rest = raw;
    const bool dash = !std::all_of(raw.keyPressQueue.begin(), raw.keyPressQueue.end(), isPause);
    rest.keyPressQueue = std::span(kDash).first(dash ? 1 : 0);
    (void)commands_.beginPhysicalFrame(rest);
}

void LevelPlay::suspend() {
    commands_.onTechnicalSuspension(level_.nextTick());
    level_.recordIntervention(replay::kTechnicalSuspension);
}

void LevelPlay::step() {
    const std::uint64_t tick = level_.nextTick();
    // After the end of a recording nobody is at the controls: its last command does not go on.
    const bool over = script_ && script_->closed && tick >= script_->closedAtTick;
    const core::PlayerCommand command = over      ? core::PlayerCommand{.tick = tick}
                                        : script_ ? core::replayTraceCommandAt(*script_, tick)
                                                  : commands_.consumeTickCommand(tick);
    level_.step();
    before_ = player_;
    last_ = gameplay::stepPlayer(kProfile, player_, command, level_.config().walls);
    if (last_.dashStarted) dashTicks_.push_back(tick);

    if (!last_.invulnerable) { // while it lasts nothing hits, and no threat spends its hit
        gameplay::HazardPool& pool = level_.pool();
        for (const auto [kind, capacity] : {std::pair{core::HazardPoolKind::Disc, core::kDiscPoolCapacity},
                                            std::pair{core::HazardPoolKind::Extended, core::kExtendedPoolCapacity}}) {
            std::size_t left = pool.count(kind);
            for (std::size_t i = 0; left > 0 && i < capacity; ++i) {
                const auto handle = pool.at(kind, i);
                if (!handle) continue;
                --left;
                const core::PlannedHazard* hazard = pool.find(*handle);
                if (hazard != nullptr && gameplay::touchesPlayer(kProfile, last_, player_, *hazard, tick) && pool.markHit(*handle)) {
                    hits_.push_back({tick, hazard->eventId});
                }
            }
        }
    }
    digest_ = core::stableMix5(digest_, tick, pairOf(player_.x, player_.y), pairOf(player_.facingX, player_.facingY),
                               (static_cast<std::uint64_t>(player_.dashTicksLeft) << 48U) ^ player_.nextDashTick ^
                                   (static_cast<std::uint64_t>(hits_.size()) << 32U));
}

void LevelPlay::finish() {
    if (!script_) commands_.onStop(level_.nextTick());
}

gameplay::SimulationView LevelPlay::view(std::uint32_t framesPast) const noexcept {
    gameplay::SimulationView v = level_.view(framesPast);
    v.showPlayer = true;
    v.profile = &kProfile;
    v.player = before_;
    v.nextPlayerX = player_.x;
    v.nextPlayerY = player_.y;
    v.invulnerable = last_.invulnerable;
    for (auto h = hits_.rbegin(); h != hits_.rend(); ++h) {
        if (h->tick >= v.tick) continue; // of this very step: not yet in the picture of its boundary
        v.ticksSinceHit = static_cast<std::uint32_t>(std::min<std::uint64_t>(v.tick - h->tick - 1, UINT32_MAX - 1));
        break;
    }
    return v;
}

replay::PlayRecord LevelPlay::record() const {
    replay::PlayRecord r;
    r.run = level_.record();
    r.input = script_ ? *script_ : commands_.trace();
    r.playerProfileVersion = kProfile.version;
    r.finished = level_.nextTick() > core::frameToTick(level_.endFrame());
    r.dashTicks = dashTicks_;
    r.stateDigest = digest_;
    for (const Hit& hit : hits_) {
        std::string pattern;
        for (const LevelSlot& s : level_.slots()) {
            if (std::any_of(s.hazards.begin(), s.hazards.end(), [&](const auto& h) { return h.eventId == hit.eventId; })) pattern = s.decision.patternId;
        }
        r.hits.push_back({hit.tick, hit.eventId, pattern});
    }
    r.run.finalMetrics["hits"] = static_cast<double>(hits_.size());
    r.run.finalMetrics["dashes"] = static_cast<double>(dashTicks_.size());
    r.run.finalMetrics["pauses"] = static_cast<double>(pauses_);
    return r;
}

std::optional<LevelConfig> levelOf(const replay::PlayRecord& record, const generation::PatternCatalog& catalog, std::string& why,
                                   const std::optional<PlaytestKey>& key) {
    const auto& versions = record.run.gameplay;
    if (record.run.mode != kLevelRunMode) why = "the recording is not of a level";
    else if (record.run.timingProfile != replay::TimingProfile{core::kSampleRate, core::kSimulationHz, core::kFramesPerTick}) why = "the recording has another clock";
    else if (!versions) why = "the recording does not say which rules made its threats";
    else if (versions->policyVersion != core::GAMEPLAY_POLICY_VERSION_ID.toU32()) why = "the rules of the threats have changed since the recording";
    else if (versions->catalogFingerprint != catalog.fingerprint) why = "the patterns have changed since the recording";
    else if (record.playerProfileVersion != kProfile.version) why = "the player has changed since the recording";
    else {
        const auto name = std::find(generation::kMappingModeNames.begin(), generation::kMappingModeNames.end(), versions->mappingMode);
        if (name != generation::kMappingModeNames.end()) {
            return LevelConfig{.seed = record.run.runSeed,
                               .mapping = static_cast<generation::MappingMode>(name - generation::kMappingModeNames.begin()),
                               .walls = {},
                               .playtest = key};
        }
        why = "unknown mapping mode";
    }
    return std::nullopt;
}

std::string checkRecording(const replay::PlayRecord& record, const generation::PatternCatalog& catalog, const std::optional<PlaytestKey>& key) {
    std::string why;
    const auto config = levelOf(record, catalog, why, key);
    if (!config) return why;
    if (!record.input.closed) return "the recording was never closed";
    if (!record.reproducible()) {
        return "the game was disturbed (" +
               (record.run.runtimeInterventions.empty() ? std::string(replay::kTechnicalSuspension) : record.run.runtimeInterventions.front().reason) +
               "): it cannot be compared";
    }
    LevelPlay again(*config, catalog, record.input);
    if (!again.level().problem().empty()) return again.level().problem();
    // A little rest after the last note is part of a game; anything longer was not written by this program.
    if (record.input.closedAtTick > core::frameToTick(again.level().endFrame()) + core::kSimulationHz * 10ULL) return "the recording is longer than its level";
    while (again.level().nextTick() < record.input.closedAtTick) again.step();
    const replay::PlayRecord found = again.record();
    if (found.run.decisions != record.run.decisions) return "the threats are not the ones recorded";
    if (found.hits != record.hits) return "the hits are not the ones recorded";
    if (found.dashTicks != record.dashTicks || found.stateDigest != record.stateDigest) return "the player did not follow the same path";
    if (found.finished != record.finished) return "the end is not the one recorded";
    return {};
}

} // namespace cymatica::session
