#pragma once

#include "hazard.h"
#include "visual_probe_manifest.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// Runs one VisualProbe capture (D-M3-02): which ticks, which files, the byte budget, the manifest. It knows neither
// the simulation nor raylib: both come in as functions, so this part is tested without a GPU.
namespace cymatica::cacp {

// What the manifest says of the state drawn at one tick.
struct VisualProbeScene {
    std::uint64_t transportEpoch{0};
    std::uint32_t telegraphs{0};
    std::uint32_t activeHazards{0};
    std::uint32_t walls{0};
};

struct VisualProbeHooks {
    // Brings the simulation to S(tick), step by step, and describes it. False stops the capture there.
    std::function<bool(std::uint64_t tick, VisualProbeScene& scene)> advanceTo;
    // Draws that state in "player" or "debug" and writes the PNG. Size in bytes, or nullopt on failure.
    std::function<std::optional<std::size_t>(const std::string& view, const std::filesystem::path& png)> capture;
};

// Captures the window firstTick..lastTick of `manifest`, whose hazards and provenance are already filled in, and
// writes its frames, gaps and "visual_probe_v1.json" into `directory`. Both views of every tick, or none: a tick with
// a failed image goes to missingTicks. The capture stops, with complete = false, at the image that would exceed the
// budget, and the images kept never do. `complete` speaks of the budget only: a capture without gaps also has empty
// missingTicks. False when the window is not valid or the manifest cannot be written.
[[nodiscard]] bool runVisualProbe(VisualProbeManifest& manifest, const std::filesystem::path& directory,
                                  const VisualProbeHooks& hooks, std::uint64_t byteBudget = kVisualProbeByteBudget);

[[nodiscard]] VisualProbeHazard describeHazard(const core::PlannedHazard& hazard, std::string patternId);

// The images of the summary sheet of one threat: telegraph, halfway, last before activation, activation, halfway,
// end. Indices into manifest.frames; moments outside the window are left out. Empty
// when the three ticks of the threat do not increase.
struct VisualProbeMoment {
    std::size_t frame{0};
    std::string label;
};
[[nodiscard]] std::vector<VisualProbeMoment> keyMoments(const VisualProbeManifest& manifest,
                                                        const VisualProbeHazard& hazard, const std::string& view);

} // namespace cymatica::cacp
