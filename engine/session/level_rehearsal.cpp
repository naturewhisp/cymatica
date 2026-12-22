#include "level_rehearsal.h"

#include "play_record.h"
#include "sim_time.h"

#include <algorithm>
#include <chrono>

namespace cymatica::session {

LevelRehearsal rehearseLevel(const LevelConfig& config, const generation::PatternCatalog& catalog) {
    const auto start = std::chrono::steady_clock::now();
    LevelRehearsal r;
    r.level = std::make_unique<LevelCoordinator>(config, catalog);
    LevelCoordinator& level = *r.level;
    if (level.problem().empty()) {
        for (const std::uint64_t last = core::frameToTick(level.endFrame()); level.nextTick() <= last && level.problem().empty();) level.step();
    }
    r.problem = level.problem();
    if (r.problem.empty()) {
        r.validity = level.validity();
        if (!r.validity.valid) r.problem = r.validity.summary;
        else if (!level.fullyPlanned()) r.problem = "the plan does not reach the end of the piece";
        else if (level.threatsWithoutPlace() != 0) r.problem = "threats without a place in the pool";
    }
    r.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return r;
}

std::string checkPlayedLevel(const LevelCoordinator& played, const LevelRehearsal& rehearsal) {
    if (!played.problem().empty()) return played.problem();
    if (!played.fullyPlanned()) return "the level did not reach its end";
    if (played.threatsWithoutPlace() != 0) return "threats without a place in the pool";
    // A suspension of the window touches no plan; every other intervention does.
    const auto& interventions = played.record().runtimeInterventions;
    if (std::any_of(interventions.begin(), interventions.end(), [](const auto& i) { return i.reason != replay::kTechnicalSuspension; })) return {};
    const auto a = played.slots();
    const auto b = rehearsal.level->slots();
    if (!std::equal(a.begin(), a.end(), b.begin(), b.end())) return "the threats played differ from the rehearsal";
    if (played.music().intentsPerPhrase != rehearsal.level->music().intentsPerPhrase) return "the notes played differ from the rehearsal";
    const auto report = played.validity();
    return report.valid ? std::string{} : report.summary;
}

} // namespace cymatica::session
