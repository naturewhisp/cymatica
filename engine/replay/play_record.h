#pragma once

#include "player_command_stream.h"
#include "run_record.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// One game on file (M3.4, NT-02, NT-30): with the same rules and catalog it plays again tick by tick. The levels of M3
// have no walls; a level with walls will have to write them here.
namespace cymatica::replay {

inline constexpr std::uint32_t kPlayRecordSchemaVersion = 1;
inline constexpr std::string_view kTechnicalSuspension = "technical_suspension"; // a reason of recordIntervention

// input_trace_v1. Reading throws std::runtime_error, with the reason, on anything a recorder cannot have written.
[[nodiscard]] std::string inputTraceToJson(const core::InputTrace& trace);
[[nodiscard]] core::InputTrace inputTraceFromJson(std::string_view text);

struct PlayHit {
    std::uint64_t tick{0};
    std::uint64_t eventId{0}; // of the threat, inside the level
    std::string patternTag;

    [[nodiscard]] bool operator==(const PlayHit&) const noexcept = default;
};

struct PlayRecord {
    RunRecord run;         // seed, versions, decisions, interventions, measures of the session
    core::InputTrace input;
    std::uint32_t playerProfileVersion{1};
    bool finished{false};  // the piece reached its end
    std::vector<PlayHit> hits;
    std::vector<std::uint64_t> dashTicks; // the first tick of each dash
    std::uint64_t stateDigest{0};         // of the state of the player and of the hits after every tick

    // False after an intervention: what followed also depended on the clock of that machine.
    [[nodiscard]] bool reproducible() const noexcept { return input.reproducible() && run.pureSeedEligible && run.runtimeInterventions.empty(); }
    [[nodiscard]] std::string toJson() const;
    [[nodiscard]] static PlayRecord fromJson(std::string_view text); // throws as inputTraceFromJson
    [[nodiscard]] bool operator==(const PlayRecord&) const noexcept = default;
};

} // namespace cymatica::replay
