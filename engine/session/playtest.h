#pragma once

#include "candidate_generator.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// The playtest of D-M3-10 and the lock on its seeds (ADR-0011 P-04). The versioned file data/playtest/d_m3_10.json
// says which levels are played and whether the test is open; the owner opens it in M3.5.
namespace cymatica::session {

struct Playtest;

// Lets the seeds of an open playtest through LevelCoordinator. Only loadPlaytest makes one.
class PlaytestKey {
public:
    [[nodiscard]] bool opens(std::uint64_t seed) const noexcept;

private:
    friend std::optional<Playtest> loadPlaytest(const std::filesystem::path& file, std::string& why);
    explicit PlaytestKey(std::vector<std::uint64_t> seeds) : seeds_(std::move(seeds)) {}
    std::vector<std::uint64_t> seeds_;
};

struct Playtest {
    std::string id;
    generation::MappingMode mapping{generation::MappingMode::Structural};
    std::uint64_t warmUpSeed{0};
    std::vector<std::uint64_t> levelSeeds;
    std::optional<PlaytestKey> key; // empty while the test is closed
};

// How a game of the playtest went, as the program knows it.
struct PlaytestGame {
    std::string levelProblem; // of the check of the level; empty when valid
    bool finished{false};     // both the audio and the recording reached the end
    std::uint32_t suspensions{0};
    bool planDisturbed{false}; // an intervention on record
    std::uint64_t droppedNotes{0};
    bool saved{false};
};
// Why the game does not count and is played once more; empty when it counts. In Italian: who plays reads it. A
// disturbed plan and lost notes are not in M3_0_Decisions_Proposal 5: the level played was not the one to judge.
[[nodiscard]] std::string whyRepeat(const PlaytestGame& game);

// nullopt, with the reason, when the file is missing or says anything else than playtest_v1.
[[nodiscard]] std::optional<Playtest> loadPlaytest(const std::filesystem::path& file, std::string& why);

} // namespace cymatica::session
