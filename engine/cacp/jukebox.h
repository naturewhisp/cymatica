#pragma once

#include "event_chain_log.h"
#include "level_coordinator.h"
#include "level_play.h"
#include "music_intent.h"
#include "pattern_definition.h"
#include "phrase_music_context.h"
#include "simulation_view.h"
#include "visual_probe_manifest.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

// jukebox_v1 and play_v1, offline (D-M3-11, ADR-0011 P-03, AC-AO-03): images, WAV and manifests of a generated level,
// alone or with a recorded game in it. The level is session::LevelCoordinator, the one of the live window and of the
// game. No raylib here.
namespace cymatica::cacp {

struct JukeboxOptions {
    std::uint64_t seed{session::kFirstToolSeed};
    generation::MappingMode mapping{generation::MappingMode::Structural};
    // First tick of the 10 s of images; by default the window is centred on the change of section A to B.
    std::optional<std::uint64_t> fromTick;
    std::uint32_t visualInvariantsVersion{0}; // graphics::kVisualInvariantsVersion: this library does not see graphics
    std::filesystem::path catalogDirectory{"data/patterns"};
    std::filesystem::path outputDirectory; // empty: artifacts/cacp/jukebox_v1_seed_<seed>_<mapping>
    // play_v1: the game to show. Seed and mapping are then its own, and by default the window is centred on its first
    // hit, or without hits on the change to B if the game got there. A game that does not play again identically is refused.
    std::optional<replay::PlayRecord> game;
    std::optional<session::PlaytestKey> playtest; // for a game of the playtest
};

// The game play_v1 shows when none is given: an agent on seed 100, through the same commands as the keyboard. It moves
// in turns around the plate and dashes now and then, without looking.
[[nodiscard]] replay::PlayRecord demonstrationGame(const generation::PatternCatalog& catalog);

// Draws the state in "player" or "debug" and writes a PNG; its size, or nullopt on failure (graphics::captureView).
using JukeboxCapture = std::function<std::optional<std::size_t>(const gameplay::SimulationView& state,
                                                                const std::string& view,
                                                                const std::filesystem::path& png)>;

// One wave of a pattern against the notes the engine played.
struct JukeboxWave {
    std::uint32_t slotIndex{0};
    std::uint64_t activationFrame{0};
    std::uint64_t activationTick{0};
    std::uint32_t threats{0};
    std::uint32_t leadRole{0}; // audio::MusicRole
    std::int32_t displacementSixteenths{0}; // of the whole pattern, with the kick of a displaced phrase
    bool onLeadNote{false};    // the lead role plays in this sixteenth; otherwise it is silent in the first half of the
                               // window and the wave starts with the window (engine/generation/pattern_emitter.h)
    std::int64_t noteOffsetFrames{0}; // onLeadNote: first note of the lead role minus activation, displacement removed
    bool explained{false};     // one of the two cases, checked on the applied events
};

struct JukeboxResult {
    bool passed{false};
    std::string failureReason;
    std::uint64_t seed{0};
    double rehearsalMilliseconds{0.0};
    std::filesystem::path directory;
    std::filesystem::path manifestPath;
    std::string wavSha256;
    std::uint64_t capturedFrames{0};
    std::uint64_t droppedEvents{0};
    std::uint64_t deferredEvents{0};
    std::uint64_t appliedNotes{0};
    std::uint64_t notesOffPlan{0};
    float peakDbfs{-120.0f};
    generation::LevelValidityReport validity;
    std::vector<session::LevelSlot> slots;
    std::vector<JukeboxWave> waves;
    VisualProbeManifest visual;
};

// Notes of the plan the engine did not play once, at their frame, plus notes it played without a plan.
[[nodiscard]] std::uint64_t notesOffPlan(std::span<const std::vector<audio::MusicIntentEvent>> planned,
                                         std::span<const audio::AppliedEventRecord> records);

// Explains each wave of a slot with the notes really played: either the lead role plays in its sixteenth, or that
// role is silent in the first half of the window, in the plan as in the engine, and the wave starts with the window.
// With the beat mapping the roles are not read, and every wave starts with its window.
[[nodiscard]] std::vector<JukeboxWave> explainWaves(const session::LevelSlot& slot, const generation::PatternDefinition& definition,
                                                    const core::PhraseMusicContext& music, generation::MappingMode mapping,
                                                    std::span<const audio::AppliedEventRecord> records);

// With options.game it is play_v1, with the player and the names of that scenario.
[[nodiscard]] JukeboxResult runJukeboxV1(const JukeboxOptions& options, const JukeboxCapture& capture);

} // namespace cymatica::cacp
