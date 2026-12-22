#include "playtest.h"

#include "level_coordinator.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <exception>
#include <fstream>
#include <set>
#include <stdexcept>

namespace cymatica::session {

bool PlaytestKey::opens(std::uint64_t seed) const noexcept { return std::find(seeds_.begin(), seeds_.end(), seed) != seeds_.end(); }

std::string whyRepeat(const PlaytestGame& game) {
    if (!game.levelProblem.empty()) return "il livello non e' valido: " + game.levelProblem;
    if (!game.finished) return "non e' arrivata in fondo";
    if (game.suspensions > 0) return "c'e' stata una sospensione tecnica";
    if (game.planDisturbed) return "il livello e' stato disturbato";
    if (game.droppedNotes > 0) return "si sono perse delle note";
    if (!game.saved) return "la registrazione non e' stata salvata";
    return {};
}

std::optional<Playtest> loadPlaytest(const std::filesystem::path& file, std::string& why) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        why = "cannot read " + file.string();
        return std::nullopt;
    }
    try {
        const auto json = nlohmann::json::parse(in);
        const auto seedOf = [](const nlohmann::json& value) {
            if (!value.is_number_unsigned()) throw std::runtime_error("a seed is a whole number");
            return value.get<std::uint64_t>();
        };
        if (json.size() != 6 || json.at("schema") != "playtest_v1") throw std::runtime_error("not a playtest_v1 file");
        Playtest p;
        p.id = json.at("id").get<std::string>();
        if (p.id.empty()) throw std::runtime_error("the playtest has no name");
        if (!json.at("level_seeds").is_array()) throw std::runtime_error("the levels must be a list");
        const auto& names = generation::kMappingModeNames;
        const auto name = std::find(names.begin(), names.end(), json.at("mapping_mode").get<std::string>());
        if (name == names.end()) throw std::runtime_error("unknown mapping mode");
        p.mapping = static_cast<generation::MappingMode>(name - names.begin());
        p.warmUpSeed = seedOf(json.at("warm_up_seed"));
        if (p.warmUpSeed < kFirstToolSeed) throw std::runtime_error("the warm-up is not one of the kept seeds");
        for (const auto& seed : json.at("level_seeds")) p.levelSeeds.push_back(seedOf(seed));
        if (p.levelSeeds.empty() || std::set(p.levelSeeds.begin(), p.levelSeeds.end()).size() != p.levelSeeds.size()) {
            throw std::runtime_error("the levels are missing or repeated");
        }
        if (json.at("open").get<bool>()) p.key = PlaytestKey(p.levelSeeds);
        return p;
    } catch (const std::exception& e) {
        why = file.string() + ": " + e.what();
        return std::nullopt;
    }
}

} // namespace cymatica::session
