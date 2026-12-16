#include "visual_probe_session.h"

#include "sim_time.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <limits>
#include <system_error>
#include <utility>

namespace cymatica::cacp {

namespace {

const char* shapeName(core::HazardShape shape) noexcept {
    switch (shape) {
        case core::HazardShape::Disc: return "disc";
        case core::HazardShape::Bar: return "bar";
        case core::HazardShape::Ring: return "ring";
        case core::HazardShape::Arc: return "arc";
    }
    return "unknown";
}

std::string fileName(const char* view, std::uint64_t tick) {
    char buffer[48];
    std::snprintf(buffer, sizeof buffer, "%s_%08llu.png", view, static_cast<unsigned long long>(tick));
    return buffer;
}

} // namespace

bool runVisualProbe(VisualProbeManifest& manifest, const std::filesystem::path& directory,
                    const VisualProbeHooks& hooks, std::uint64_t byteBudget) {
    manifest.frames.clear();
    manifest.missingTicks.clear();
    manifest.complete = true;
    const auto ticks = visualProbeTicks(manifest.firstTick, manifest.lastTick, manifest.hazards);
    if (ticks.empty() || !hooks.advanceTo || !hooks.capture) return false;
    if (manifest.lastTick > std::numeric_limits<std::uint64_t>::max() / core::kFramesPerTick) return false;
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) return false;

    std::uint64_t written = 0; // the images kept; never over the budget
    std::uint64_t largest = 0; // the best guess of the next image
    bool stopped = false;
    for (const std::uint64_t tick : ticks) {
        VisualProbeScene scene;
        if (!stopped && !hooks.advanceTo(tick, scene)) stopped = true;
        std::vector<VisualProbeFrame> pair;
        std::uint64_t pairBytes = 0;
        for (const char* view : {"player", "debug"}) {
            if (stopped) break;
            if (largest > byteBudget - written - pairBytes) {
                stopped = true;
                manifest.complete = false;
                break;
            }
            VisualProbeFrame frame;
            frame.tick = tick;
            frame.sampleFrame = tick * core::kFramesPerTick;
            frame.transportEpoch = scene.transportEpoch;
            frame.view = view;
            frame.file = fileName(view, tick);
            frame.telegraphs = scene.telegraphs;
            frame.activeHazards = scene.activeHazards;
            frame.walls = scene.walls;
            const auto size = hooks.capture(frame.view, directory / frame.file);
            const bool tooLarge = size && *size > byteBudget - written - pairBytes;
            if (!size || tooLarge) { // the guess was too low, or the capture failed, perhaps half way through the file
                std::filesystem::remove(directory / frame.file, error);
                if (tooLarge) {
                    stopped = true;
                    manifest.complete = false;
                }
                break;
            }
            pairBytes += *size;
            largest = std::max<std::uint64_t>(largest, *size);
            pair.push_back(std::move(frame));
        }
        if (pair.size() == 2) {
            written += pairBytes;
            manifest.frames.insert(manifest.frames.end(), std::make_move_iterator(pair.begin()),
                                   std::make_move_iterator(pair.end()));
        } else {
            manifest.missingTicks.push_back(tick);
            for (const VisualProbeFrame& frame : pair) std::filesystem::remove(directory / frame.file, error);
        }
    }

    std::ofstream out(directory / "visual_probe_v1.json", std::ios::binary | std::ios::trunc);
    out << toJson(manifest) << '\n';
    out.close();
    return static_cast<bool>(out);
}

VisualProbeHazard describeHazard(const core::PlannedHazard& hazard, std::string patternId) {
    return {hazard.eventId, std::move(patternId), shapeName(hazard.body.shape), hazard.timing.telegraphTick(),
            hazard.timing.activationTick(), hazard.timing.endTick(), false};
}

std::vector<VisualProbeMoment> keyMoments(const VisualProbeManifest& manifest, const VisualProbeHazard& hazard,
                                          const std::string& view) {
    if (hazard.telegraphTick >= hazard.activationTick || hazard.activationTick >= hazard.endTick) return {};
    const auto middle = [](std::uint64_t a, std::uint64_t b) { return a + (b - a) / 2; };
    struct Wanted {
        std::uint64_t tick;
        const char* name;
        bool exact;
    };
    const std::array<Wanted, 6> wanted{{{hazard.telegraphTick, "telegraph", true},
                                        {middle(hazard.telegraphTick, hazard.activationTick), "halfway", false},
                                        {hazard.activationTick - 1, "last before activation", true},
                                        {hazard.activationTick, "activation", true},
                                        {middle(hazard.activationTick, hazard.endTick), "active", false},
                                        {hazard.endTick, "end", true}}};
    std::vector<VisualProbeMoment> moments;
    for (const Wanted& w : wanted) {
        if (w.tick < manifest.firstTick || w.tick > manifest.lastTick) continue;
        std::optional<std::size_t> best;
        std::uint64_t bestDistance = w.exact ? 0 : kVisualProbeTickStride;
        for (std::size_t i = 0; i < manifest.frames.size(); ++i) {
            const VisualProbeFrame& f = manifest.frames[i];
            const std::uint64_t distance = f.tick > w.tick ? f.tick - w.tick : w.tick - f.tick;
            if (f.view != view || distance > bestDistance || (best && distance == bestDistance)) continue;
            best = i;
            bestDistance = distance;
        }
        if (best) {
            moments.push_back({*best, std::string(w.name) + ", tick " + std::to_string(manifest.frames[*best].tick)});
        }
    }
    return moments;
}

} // namespace cymatica::cacp
