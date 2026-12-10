#include "visual_probe_manifest.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>

namespace cymatica::cacp {

std::vector<std::uint64_t> visualProbeTicks(std::uint64_t firstTick, std::uint64_t lastTick,
                                            const std::vector<VisualProbeHazard>& hazards) {
    std::vector<std::uint64_t> ticks;
    if (lastTick < firstTick || lastTick - firstTick > kVisualProbeMaxTicks) return ticks;
    for (std::uint64_t offset = 0; offset <= lastTick - firstTick; offset += kVisualProbeTickStride) {
        ticks.push_back(firstTick + offset);
    }
    const auto add = [&](std::uint64_t tick) {
        if (tick >= firstTick && tick <= lastTick) ticks.push_back(tick);
    };
    for (const VisualProbeHazard& h : hazards) {
        add(h.telegraphTick);
        if (h.activationTick > 0) add(h.activationTick - 1);
        add(h.activationTick);
        add(h.endTick);
    }
    std::sort(ticks.begin(), ticks.end());
    ticks.erase(std::unique(ticks.begin(), ticks.end()), ticks.end());
    return ticks;
}

std::string toJson(const VisualProbeManifest& m) {
    using Json = nlohmann::ordered_json;
    char fingerprint[24];
    std::snprintf(fingerprint, sizeof fingerprint, "0x%016llx", static_cast<unsigned long long>(m.catalogFingerprint));

    Json frames = Json::array();
    for (const VisualProbeFrame& f : m.frames) {
        frames.push_back({{"tick", f.tick}, {"sample_frame", f.sampleFrame}, {"transport_epoch", f.transportEpoch},
                          {"interpolation", f.interpolation}, {"view", f.view}, {"file", f.file},
                          {"telegraphs", f.telegraphs}, {"active_hazards", f.activeHazards}, {"walls", f.walls}});
    }
    Json hazards = Json::array();
    for (const VisualProbeHazard& h : m.hazards) {
        hazards.push_back({{"event_id", h.eventId}, {"pattern_id", h.patternId}, {"shape", h.shape},
                           {"telegraph_tick", h.telegraphTick}, {"activation_tick", h.activationTick},
                           {"end_tick", h.endTick}, {"committed_before_tempo_change", h.committedBeforeTempoChange}});
    }
    const Json json{{"schema", "visual_probe_v1"},
                    {"schema_version", m.schemaVersion},
                    {"build_id", m.buildId},
                    {"run_seed", m.runSeed},
                    {"gameplay_policy_version", m.gameplayPolicyVersion},
                    {"planner_policy_version", m.plannerPolicyVersion},
                    {"player_profile_version", m.playerProfileVersion},
                    {"visual_invariants_version", m.visualInvariantsVersion},
                    {"catalog_fingerprint", fingerprint},
                    {"mapping_mode", m.mappingMode},
                    {"width", kVisualProbeWidth},
                    {"height", kVisualProbeHeight},
                    {"first_tick", m.firstTick},
                    {"last_tick", m.lastTick},
                    {"wav_file", m.wavFile},
                    {"logical_skew_frames", m.logicalSkewFrames},
                    {"complete", m.complete},
                    {"missing_ticks", m.missingTicks},
                    {"frames", std::move(frames)},
                    {"hazards", std::move(hazards)}};
    return json.dump(1, ' ', false, Json::error_handler_t::replace);
}

} // namespace cymatica::cacp
