#pragma once

#include "level_coordinator.h"

#include <memory>
#include <string>

// Is the level valid before anyone plays it (D-M3-10)? The same coordinator goes through the whole level without
// audio; then the one that plays plans on the way and must decide the same (NT-33).
namespace cymatica::session {

struct LevelRehearsal {
    std::unique_ptr<LevelCoordinator> level; // at its end
    generation::LevelValidityReport validity;
    std::string problem;      // empty for a valid level
    double milliseconds{0.0}; // the whole of it, measured

    [[nodiscard]] bool valid() const noexcept { return problem.empty(); }
};

// To be called before the audio starts: it takes some tens of milliseconds.
[[nodiscard]] LevelRehearsal rehearseLevel(const LevelConfig& config, const generation::PatternCatalog& catalog);

// The check after the last tick: why the level played is not the one rehearsed, or not valid. Empty when all is well.
// A run with interventions on record is not compared: its plan differs for a declared cause.
[[nodiscard]] std::string checkPlayedLevel(const LevelCoordinator& played, const LevelRehearsal& rehearsal);

} // namespace cymatica::session
