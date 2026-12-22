#include "jukebox.h"

#include "audio_probe.h"
#include "event_chain_log.h"
#include "level_rehearsal.h"
#include "pattern_definition.h"
#include "player_profile.h"
#include "sha256.h"
#include "sim_time.h"
#include "version_ids.h"
#include "visual_probe_session.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <iterator>
#include <span>
#include <system_error>
#include <tuple>

// jukebox_v1 and play_v1: one pass over the plan, audio, threats and player together, tick by tick.
namespace cymatica::cacp {

namespace {

constexpr std::uint32_t kTickFrames = static_cast<std::uint32_t>(core::kFramesPerTick);
constexpr std::uint64_t kPostStopFrames = 9'600; // as runLevelFormM3Offline: de-click and last answer
constexpr const char* kRoleNames[]{"Pulso", "Corpo", "Trama", "Vettore"};

std::string hex(std::uint64_t value) {
    char text[24];
    std::snprintf(text, sizeof text, "0x%016llx", static_cast<unsigned long long>(value));
    return text;
}

std::string mappingName(generation::MappingMode m) { return std::string(generation::kMappingModeNames[static_cast<std::size_t>(m)]); }

std::string statusName(audio::AudioCommandStatus s) {
    return s == audio::AudioCommandStatus::Applied ? "Applied" : s == audio::AudioCommandStatus::Rejected ? "Rejected" : "Pending";
}

// The engine, block by block of one tick, with everything it says recorded.
struct OfflineAudio {
    audio::AppliedEventLog applied{audio::kEventChainLogCapacity}; // outlives the engine
    audio::AudioProbe probe{audio::AudioProbe::kDefaultCapacityFrames, 2, static_cast<std::uint32_t>(core::kSampleRate)};
    audio::AudioEngine engine;
    std::vector<float> pcm;
    std::vector<float> block = std::vector<float>(kTickFrames * 2);
    std::uint64_t nextTick{0};
    bool continuous{true};

    bool open() {
        return engine.initOffline({static_cast<std::uint32_t>(core::kSampleRate), 2, 220.0f}) &&
               engine.attachAudioProbe(&probe) && engine.setAppliedEventLog(&applied);
    }
    // Renders up to the frames of `tick`, included.
    void renderTo(std::uint64_t tick, session::LevelCoordinator& run) {
        for (; nextTick <= tick; ++nextTick) {
            run.feedAudio(nextTick * core::kFramesPerTick, engine);
            engine.processBlock(block.data(), kTickFrames);
            const std::uint32_t read = probe.readFrames(block.data(), kTickFrames);
            continuous = continuous && read == kTickFrames;
            pcm.insert(pcm.end(), block.begin(), block.begin() + static_cast<std::ptrdiff_t>(read) * 2);
        }
    }
};

// Frames of the notes the engine played, per role, in order.
using NoteFrames = std::array<std::vector<std::uint64_t>, core::kMusicRoleCount>;

NoteFrames playedNotes(std::span<const audio::AppliedEventRecord> records) {
    NoteFrames notes;
    for (const auto& r : records) {
        if (r.id.type != audio::AudioEventType::NoteOn || r.disposition != audio::EventDisposition::Applied) continue;
        notes[static_cast<std::size_t>(r.id.role)].push_back(r.consumedFrame);
    }
    for (auto& n : notes) std::sort(n.begin(), n.end());
    return notes;
}

// Does the plan give the role a note in the sixteenths [from, to) of the phrase?
bool plannedOnset(const core::PhraseMusicContext& music, std::size_t role, std::uint32_t from, std::uint32_t to) {
    std::uint32_t begin = 0; // of the bar
    for (std::size_t bar = 0; bar < core::kPhraseBars; begin += music.sixteenthsPerBar[bar++]) {
        for (std::uint32_t k = 0; k < music.sixteenthsPerBar[bar]; ++k) {
            const bool onset = ((music.sixteenthOnsetMask[role][bar] >> k) & 1U) != 0;
            if (onset && begin + k >= from && begin + k < to) return true;
        }
    }
    return false;
}

std::optional<std::uint64_t> firstNoteIn(const std::vector<std::uint64_t>& notes, std::uint64_t from, std::uint64_t to) {
    const auto it = std::lower_bound(notes.begin(), notes.end(), from);
    return it != notes.end() && *it < to ? std::optional(*it) : std::nullopt;
}

nlohmann::ordered_json manifestJson(const JukeboxResult& r, const session::LevelCoordinator& run, std::uint64_t catalogFingerprint, const std::string& scenario) {
    using Json = nlohmann::ordered_json;
    const auto ack = [](const audio::AudioCommandAck& a) {
        return Json{{"status", statusName(a.status)}, {"sample_frame", a.sampleFrame}, {"transport_epoch", a.transportEpoch}};
    };
    Json acks = Json::array();
    for (const auto& a : run.tempoAcks()) acks.push_back(ack(a));
    Json slots = Json::array();
    for (const auto& p : r.slots) {
        Json waves = Json::array();
        for (const auto& w : r.waves) {
            if (w.slotIndex != p.slotIndex) continue;
            waves.push_back({{"activation_frame", w.activationFrame}, {"activation_tick", w.activationTick},
                             {"threats", w.threats}, {"lead_role", kRoleNames[w.leadRole]},
                             {"starts_with", w.onLeadNote ? "lead_note" : "window"},
                             {"displacement_sixteenths", w.displacementSixteenths},
                             {"note_offset_frames", w.onLeadNote ? Json(w.noteOffsetFrames) : Json()},
                             {"explained", w.explained}});
        }
        const auto& d = p.decision;
        slots.push_back({{"slot_index", p.slotIndex}, {"phrase", p.phrase}, {"slot", p.slot},
                         {"status", session::slotStatus(p)}, {"pattern_id", d.patternId}, {"score", d.score},
                         {"candidates_valid", d.candidatesValid}, {"theme_recalled", d.themeRecalled},
                         {"recall_skipped", d.recallSkipped}, {"threats", p.hazards.size()},
                         {"figure", {p.figure.n, p.figure.m}}, {"first_tick", p.firstTick}, {"end_tick", p.endTick},
                         {"waves", std::move(waves)}});
    }
    std::uint64_t maxNoteTicks = 0;
    for (const auto& w : r.waves) {
        if (!w.onLeadNote) continue;
        maxNoteTicks = std::max(maxNoteTicks, core::frameToTick(static_cast<std::uint64_t>(std::abs(w.noteOffsetFrames))));
    }
    const auto& at = run.music().sections;
    return {{"schema", scenario},
            {"schema_version", scenario == "play_v1" ? 1 : 2},
            {"build_id", CYMATICA_BUILD_ID},
            {"run_seed", r.seed},
            {"threat_source", "candidate_generator"},
            {"mapping_mode", mappingName(run.config().mapping)},
            {"gameplay_policy_version", core::GAMEPLAY_POLICY_VERSION_ID.toU32()},
            {"level_check", {{"valid", r.validity.valid}, {"summary", r.validity.summary}, {"families", r.validity.distinctFamilies},
                             {"covered_ticks", r.validity.coveredTicks}, {"total_ticks", r.validity.totalTicks}, {"walls", r.validity.wallCount}}},
            {"piece", "LevelFormM3_v1"},
            {"piece_profile_index", audio::levelFormM3ProfileIndex(run.music().profile)},
            {"planner_policy_version", audio::kPlannerPolicyVersion.toU32()},
            {"catalog_fingerprint", hex(catalogFingerprint)},
            {"pattern_schema_version", generation::kPatternSchemaVersion},
            {"boundary_b_frame", at.boundaryB},
            {"boundary_a_prime_frame", at.boundaryAPrime},
            {"end_frame", at.endOfFormFrame},
            {"tempo_acks", std::move(acks)},
            {"stop_ack", ack(run.stopAck())},
            {"wav_file", scenario + ".wav"},
            {"wav_sha256", r.wavSha256},
            {"wav_first_frame", 0}, // sample k of the WAV is frame k of the plan
            {"captured_frames", r.capturedFrames},
            {"peak_dbfs", r.peakDbfs},
            {"applied_notes", r.appliedNotes},
            {"notes_off_plan", r.notesOffPlan},
            {"dropped_events", r.droppedEvents},
            {"deferred_events", r.deferredEvents},
            {"threats_without_place", run.threatsWithoutPlace()},
            {"visual_manifest", "visual_probe_v1.json"},
            {"max_lead_note_tick_offset", maxNoteTicks}, // measured on the applied notes, waves that start with a note
            {"screen_to_speaker_delay", "not_measured"},
            {"slots", std::move(slots)},
            {"verdict", r.passed ? "PASS" : "FAIL"},
            {"failure_reason", r.failureReason}};
}

// The player at one captured tick, as drawn: the manifest of VisualProbe knows the threats only.
nlohmann::ordered_json playerJson(const gameplay::SimulationView& v) {
    return {{"tick", v.tick}, {"x", v.player.x}, {"y", v.player.y}, {"invulnerable", v.invulnerable},
            {"dash_ready", !v.invulnerable && v.tick >= v.player.nextDashTick}, {"ticks_since_hit", v.ticksSinceHit == UINT32_MAX ? nlohmann::ordered_json() : nlohmann::ordered_json(v.ticksSinceHit)}};
}

} // namespace

replay::PlayRecord demonstrationGame(const generation::PatternCatalog& catalog) {
    const auto play = std::make_unique<session::LevelPlay>(session::LevelConfig{}, catalog, core::ActionSource::AgentRunner);
    const std::uint64_t lastTick = core::frameToTick(play->level().endFrame());
    std::vector<core::NormalizedAction> batch;
    const auto axis = [&](core::InputAction action, std::uint64_t tick, int value) {
        batch.push_back({action, value == 0 ? core::ActionState::Released : core::ActionState::Pressed, core::ActionSource::AgentRunner, tick,
                         static_cast<std::int16_t>(value)});
    };
    constexpr std::array<std::array<int, 2>, 8> kTurns{{{127, 0}, {0, 127}, {-127, 0}, {-127, 0}, {0, -127}, {0, -127}, {127, 0}, {0, 127}}};
    std::uint64_t id = 1;
    for (std::uint64_t turn = 0; turn * 60 < lastTick; ++turn) {
        batch.clear();
        axis(core::InputAction::MoveX, turn * 60, kTurns[turn % 8][0]);
        axis(core::InputAction::MoveY, turn * 60, kTurns[turn % 8][1]);
        if (turn % 5 == 4) batch.push_back({core::InputAction::Dash, core::ActionState::Pressed, core::ActionSource::AgentRunner, turn * 60 + 20, 0});
        // A refused batch leaves the player still: the test of this function would see it.
        (void)play->commands().submitAgentBatch({.batchId = id++, .inputSession = play->commands().inputSession(), .entries = batch});
    }
    play->stepTo(lastTick);
    play->finish();
    return play->record();
}

std::uint64_t notesOffPlan(std::span<const std::vector<audio::MusicIntentEvent>> intents, std::span<const audio::AppliedEventRecord> records) {
    // Role, event, epoch and frame of every note, in order.
    using Note = std::tuple<std::uint8_t, std::uint64_t, std::uint64_t, std::uint64_t>;
    std::vector<Note> planned, played, different;
    for (const auto& phrase : intents) {
        for (const auto& i : phrase) planned.emplace_back(static_cast<std::uint8_t>(i.role), i.eventId, i.transportEpoch, i.sampleFrame);
    }
    for (const auto& r : records) {
        if (r.id.type != audio::AudioEventType::NoteOn || r.disposition != audio::EventDisposition::Applied) continue;
        played.emplace_back(static_cast<std::uint8_t>(r.id.role), r.id.eventId, r.id.transportEpoch, r.consumedFrame);
    }
    std::sort(planned.begin(), planned.end());
    std::sort(played.begin(), played.end());
    std::set_symmetric_difference(planned.begin(), planned.end(), played.begin(), played.end(), std::back_inserter(different));
    return different.size();
}

std::vector<JukeboxWave> explainWaves(const session::LevelSlot& p, const generation::PatternDefinition& definition,
                                      const core::PhraseMusicContext& music, generation::MappingMode mapping,
                                      std::span<const audio::AppliedEventRecord> records) {
    const NoteFrames notes = playedNotes(records);
    std::vector<JukeboxWave> out;
    std::map<std::uint64_t, std::uint32_t> waves; // activation frame, threats
    for (const auto& h : p.hazards) ++waves[h.timing.activationFrame()];
    const auto& grid = music.gridSixteenthFrames;
    std::uint32_t anchor = 0;
    for (std::uint32_t bar = 0; bar < p.slot * music.barsPerSlot; ++bar) anchor += music.sixteenthsPerBar[bar];
    if (p.slotIndex == 0) anchor += music.sixteenthsPerBar[0];
    const auto count = static_cast<std::uint32_t>(waves.size());
    const std::size_t role = generation::kLeadRole[static_cast<std::size_t>(definition.family)];
    // The one displacement the generator gives (CandidateGenerator, structural): the pattern of the kick moves with it.
    const bool displaced = mapping == generation::MappingMode::Structural && definition.family == generation::PatternFamily::RadialPulse &&
                           music.metricState == core::PhraseMetricState::Spostato &&
                           std::any_of(definition.transforms.begin(), definition.transforms.end(), [](const auto& t) { return t.kind == generation::TransformKind::ShiftSixteenths; });
    const std::int32_t shift = displaced ? music.displacementSixteenths : 0;
    std::uint32_t index = 0;
    for (const auto& [frame, threats] : waves) {
        JukeboxWave w{.slotIndex = p.slotIndex, .activationFrame = frame, .activationTick = core::frameToTick(frame),
                      .threats = threats, .leadRole = static_cast<std::uint32_t>(role),
                      .displacementSixteenths = shift};
        const std::uint32_t first = anchor + definition.durationSixteenths * index / count;
        const std::uint32_t next = anchor + definition.durationSixteenths * (index + 1) / count;
        const std::uint32_t half = first + (next - first + 1) / 2;
        ++index;
        const auto at = [&](std::uint32_t sixteenth) { return grid[core::kLeadSixteenths + sixteenth]; };
        const auto moved = [&](std::uint32_t sixteenth) { return at(static_cast<std::uint32_t>(static_cast<std::int32_t>(sixteenth) + shift)); };
        if (mapping == generation::MappingMode::BeatOnly) {
            w.explained = frame == at(first);
            out.push_back(w);
            continue;
        }
        const auto note = firstNoteIn(notes[role], at(first), at(half));
        if (!note) {
            // Silence must be in the plan too: a lost note is not a silent role.
            w.explained = frame == moved(first) && !plannedOnset(music, role, first, half);
        } else {
            w.onLeadNote = true;
            // On the grid the two fall in the same tick; a note may also sit later inside the sixteenth of the wave.
            const auto sixteenth = static_cast<std::uint32_t>(
                std::upper_bound(grid.begin() + core::kLeadSixteenths + first, grid.begin() + core::kLeadSixteenths + half, *note) -
                grid.begin() - 1 - static_cast<std::ptrdiff_t>(core::kLeadSixteenths));
            w.noteOffsetFrames = static_cast<std::int64_t>(*note) - static_cast<std::int64_t>(at(sixteenth));
            w.explained = frame == moved(sixteenth);
        }
        out.push_back(w);
    }
    return out;
}

JukeboxResult runJukeboxV1(const JukeboxOptions& options, const JukeboxCapture& capture) {
    JukeboxResult r;
    const std::string scenario = options.game ? "play_v1" : "jukebox_v1";
    const auto fail = [&](const std::string& why) { r.failureReason += (r.failureReason.empty() ? "" : "; ") + why; };

    const auto loaded = generation::loadPatternCatalog(options.catalogDirectory);
    if (!loaded.ok() || loaded.catalog.patterns.empty()) {
        fail("pattern catalog not loaded from " + options.catalogDirectory.string());
        return r;
    }

    // The level alone, first: is it valid, and which threats does it have? The manifest of VisualProbe wants them
    // before the capture. The pass with the audio must then plan the same ones.
    session::LevelConfig level{.seed = options.seed, .mapping = options.mapping, .walls = {}};
    if (options.game) {
        if (const std::string why = session::checkRecording(*options.game, loaded.catalog, options.playtest); !why.empty()) return fail(why), r;
        std::string why;
        level = session::levelOf(*options.game, loaded.catalog, why, options.playtest).value();
    }
    r.seed = level.seed;
    r.directory = options.outputDirectory.empty()
                      ? std::filesystem::path("artifacts/cacp") / (scenario + "_seed_" + std::to_string(level.seed) + "_" + mappingName(level.mapping))
                      : options.outputDirectory;
    const session::LevelRehearsal rehearsal = session::rehearseLevel(level, loaded.catalog);
    r.rehearsalMilliseconds = rehearsal.milliseconds;
    r.validity = rehearsal.validity;
    if (!rehearsal.valid()) return fail(rehearsal.problem), r;
    const std::uint64_t lastTick = core::frameToTick(rehearsal.level->endFrame() + kPostStopFrames) - 1;
    r.slots.assign(rehearsal.level->slots().begin(), rehearsal.level->slots().end());

    std::uint64_t centreTick = core::frameToTick(rehearsal.level->music().sections.boundaryB);
    if (options.game) centreTick = options.game->hits.empty() ? std::min(centreTick, options.game->input.closedAtTick) : options.game->hits.front().tick;
    constexpr std::uint64_t kHalfWindow = kVisualProbeMaxTicks / 2;
    VisualProbeManifest& m = r.visual;
    m.buildId = CYMATICA_BUILD_ID;
    m.runSeed = level.seed;
    m.gameplayPolicyVersion = core::GAMEPLAY_POLICY_VERSION_ID.toU32();
    m.plannerPolicyVersion = audio::kPlannerPolicyVersion.toU32();
    m.playerProfileVersion = gameplay::kPlayerProfileV1.version;
    m.visualInvariantsVersion = options.visualInvariantsVersion;
    m.catalogFingerprint = loaded.catalog.fingerprint;
    m.mappingMode = mappingName(level.mapping);
    m.wavFile = scenario + ".wav";
    m.firstTick = options.fromTick.value_or(centreTick > kHalfWindow ? centreTick - kHalfWindow : 0);
    if (m.firstTick >= lastTick) return fail("the window of images starts after the end of the piece"), r;
    m.lastTick = std::min(m.firstTick + kVisualProbeMaxTicks, lastTick);
    for (const auto& p : r.slots) {
        for (const auto& h : p.hazards) m.hazards.push_back(describeHazard(h, p.decision.patternId));
    }

    std::error_code error;
    std::filesystem::create_directories(r.directory, error);
    if (error) return fail("output folder not created"), r;

    // Without a game nobody is at the controls and nobody is drawn.
    const auto play = options.game ? std::make_unique<session::LevelPlay>(level, loaded.catalog, options.game->input)
                                   : std::make_unique<session::LevelPlay>(level, loaded.catalog);
    session::LevelCoordinator& run = play->level();
    std::uint64_t digestAtEnd = 0; // where the recording was closed
    const auto stepTo = [&](std::uint64_t tick) {
        while (run.nextTick() <= tick) {
            play->step();
            if (options.game && run.nextTick() == options.game->input.closedAtTick) digestAtEnd = play->stateDigest();
        }
    };
    nlohmann::ordered_json players = nlohmann::ordered_json::array();
    auto sound = std::make_unique<OfflineAudio>();
    if (!sound->open()) return fail("offline audio engine not opened"), r;
    run.startAudio(sound->engine);

    VisualProbeHooks hooks;
    hooks.advanceTo = [&](std::uint64_t tick, VisualProbeScene& scene) {
        stepTo(tick);
        if (options.game) players.push_back(playerJson(play->view()));
        sound->renderTo(tick, run); // the block of the tick too: a tempo change on the boundary already counts
        scene.transportEpoch = run.tempoEpochAt(tick * core::kFramesPerTick);
        scene.telegraphs = run.liveTelegraphs();
        scene.activeHazards = run.liveActive();
        scene.walls = static_cast<std::uint32_t>(level.walls.size());
        return run.problem().empty();
    };
    hooks.capture = [&](const std::string& view, const std::filesystem::path& png) { return capture(options.game ? play->view() : run.view(), view, png); };
    if (!runVisualProbe(m, r.directory, hooks)) fail("VisualProbe manifest not written");
    stepTo(lastTick);
    sound->renderTo(lastTick, run);
    if (options.game && options.game->input.closedAtTick > 0) stepTo(options.game->input.closedAtTick - 1); // its rest after the last note

    // --- Checks ---
    if (options.game && digestAtEnd != options.game->stateDigest) fail("the game shown is not the one recorded");
    // NT-29: `complete` alone does not see a simulation that stopped early.
    if (!m.complete) fail("images over the byte budget");
    if (!m.missingTicks.empty()) fail(std::to_string(m.missingTicks.size()) + " ticks without images");
    if (m.frames.size() != 2 * visualProbeTicks(m.firstTick, m.lastTick, m.hazards).size()) fail("images missing from the manifest");
    if (const std::string problem = session::checkPlayedLevel(run, rehearsal); !problem.empty()) fail(problem);
    if (!run.record().runtimeInterventions.empty()) fail("a level played offline was late");

    const auto& at = run.music().sections;
    const std::array<std::uint64_t, 3> tempoFrames{0, at.boundaryB, at.boundaryAPrime};
    const auto tempo = run.tempoAcks();
    bool tempoOk = tempo.size() == tempoFrames.size() && run.rejectedCommands() == 0;
    for (std::size_t i = 0; tempoOk && i < tempo.size(); ++i) {
        tempoOk = tempo[i].sampleFrame == tempoFrames[i] && tempo[i].transportEpoch == run.music().contexts[i == 0 ? 0 : i == 1 ? 3 : 7].transportEpoch;
    }
    if (!tempoOk) fail("tempo changes not applied on the boundaries of the sections");
    if (!run.stopped() || run.stopAck().sampleFrame != at.endOfFormFrame) fail("stop not applied at the end of the piece");

    r.capturedFrames = sound->pcm.size() / 2;
    r.droppedEvents = sound->engine.droppedScheduledEvents();
    r.deferredEvents = sound->engine.deferredScheduledEvents();
    if (!sound->continuous || sound->probe.droppedFrames() != 0 || r.capturedFrames != (lastTick + 1) * core::kFramesPerTick) fail("audio capture with gaps");
    if (r.droppedEvents != 0 || r.deferredEvents != 0 || run.backpressureDrops() != 0) fail("notes dropped or late");

    float peak = 0.0f;
    bool finite = true;
    for (const float s : sound->pcm) {
        finite = finite && std::isfinite(s);
        peak = std::max(peak, std::abs(s));
    }
    r.peakDbfs = peak > 0.0f ? 20.0f * std::log10(peak) : -120.0f;
    if (!finite || peak >= 32767.0f / 32768.0f) fail("audio clipped or not finite");
    if (peak <= 0.0f) fail("silent audio");

    if (sound->applied.overflow() != 0) fail("log of the applied notes too short");
    const auto records = sound->applied.records();
    for (const auto& n : playedNotes(records)) r.appliedNotes += n.size();
    r.notesOffPlan = notesOffPlan(run.music().intentsPerPhrase, records);
    if (r.notesOffPlan != 0) fail(std::to_string(r.notesOffPlan) + " notes differ between the plan and the engine");
    for (const auto& p : r.slots) {
        const auto* definition = loaded.catalog.find(p.decision.patternId);
        if (definition == nullptr || p.hazards.empty()) continue;
        const auto waves = explainWaves(p, *definition, run.music().contexts[p.phrase], level.mapping, records);
        r.waves.insert(r.waves.end(), waves.begin(), waves.end());
    }
    if (r.waves.empty()) fail("no waves to check");
    if (std::any_of(r.waves.begin(), r.waves.end(), [](const auto& w) { return !w.explained; })) fail("waves that no played note explains");

    const auto wav = r.directory / (scenario + ".wav");
    if (!audio::analysis::writeWavStereo16(wav.string(), sound->pcm.data(), r.capturedFrames, static_cast<std::uint32_t>(core::kSampleRate))) {
        fail("WAV not written");
    } else if (const auto sha = sha256FileHex(wav.string())) {
        r.wavSha256 = *sha;
    } else {
        fail("WAV not readable");
    }

    if (options.game) {
        std::ofstream copy(r.directory / "play_v1_recording.json", std::ios::binary | std::ios::trunc);
        copy << options.game->toJson() << '\n';
        copy.close();
        if (!copy) fail("copy of the recording not written");
    }

    // The last fault the manifest can tell: after this line only its own writing can go wrong.
    r.passed = r.failureReason.empty();
    r.manifestPath = r.directory / (scenario + "_manifest.json");
    std::ofstream out(r.manifestPath, std::ios::binary | std::ios::trunc);
    auto manifest = manifestJson(r, run, loaded.catalog.fingerprint, scenario);
    if (options.game) {
        const replay::PlayRecord& g = *options.game;
        nlohmann::ordered_json hits = nlohmann::ordered_json::array();
        for (const auto& h : g.hits) hits.push_back({{"tick", h.tick}, {"event_id", h.eventId}, {"pattern_id", h.patternTag}});
        manifest["game"] = {{"recorded_by_build", g.run.buildId}, {"player_profile_version", g.playerProfileVersion}, {"finished", g.finished},
                            {"closed_at_tick", g.input.closedAtTick}, {"state_digest", hex(g.stateDigest)}, {"same_as_recorded", digestAtEnd == g.stateDigest},
                            {"dash_ticks", g.dashTicks}, {"hits", std::move(hits)}, {"player_at_images", std::move(players)}};
    }
    out << manifest.dump(1, ' ', false, nlohmann::ordered_json::error_handler_t::replace) << '\n';
    out.close();
    if (!out) {
        r.passed = false;
        fail("manifest not written");
    }
    return r;
}

} // namespace cymatica::cacp
