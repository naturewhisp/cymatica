#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// visual_probe_v1 (D-M3-02): what VisualProbe captured. No raylib here. Types frozen in M3.1; JSON in M3.2d.
namespace cymatica::cacp {

inline constexpr std::uint32_t kVisualProbeSchemaVersion = 1;
inline constexpr std::uint32_t kVisualProbeWidth = 1280;
inline constexpr std::uint32_t kVisualProbeHeight = 720;
inline constexpr std::uint32_t kVisualProbeTickStride = 4;          // 30 images per second
inline constexpr std::uint64_t kVisualProbeMaxTicks = 1'200;        // 10 s
inline constexpr std::uint64_t kVisualProbeByteBudget = 256ULL * 1024 * 1024;

struct VisualProbeFrame {
    std::uint64_t tick{0};
    std::uint64_t sampleFrame{0}; // 400 x tick
    std::uint64_t transportEpoch{0};
    float interpolation{0.0f};    // always 0, declared
    std::string view;             // "player" or "debug"
    std::string file;
    std::uint32_t telegraphs{0};
    std::uint32_t activeHazards{0};
    std::uint32_t walls{0};
};

struct VisualProbeHazard {
    std::uint64_t eventId{0};
    std::string patternId;
    std::string shape;
    std::uint64_t telegraphTick{0};
    std::uint64_t activationTick{0};
    std::uint64_t endTick{0};
    bool committedBeforeTempoChange{false}; // D-M3-07: may be off the grid of sixteenths
};

struct VisualProbeManifest {
    std::uint32_t schemaVersion{kVisualProbeSchemaVersion};
    std::string buildId;
    std::uint64_t runSeed{0};
    std::uint32_t gameplayPolicyVersion{0};
    std::uint32_t plannerPolicyVersion{0};
    std::uint32_t playerProfileVersion{0};
    std::uint32_t visualInvariantsVersion{0};
    std::uint64_t catalogFingerprint{0}; // written as 0x plus 16 hexadecimal digits
    std::string mappingMode;
    std::uint64_t firstTick{0};
    std::uint64_t lastTick{0};
    std::string wavFile;
    std::int64_t logicalSkewFrames{0}; // images against WAV: 0, same plan. The real delay of screen and speakers is M5
    bool complete{true}; // false when the byte budget stopped the capture
    std::vector<std::uint64_t> missingTicks;
    std::vector<VisualProbeFrame> frames;
    std::vector<VisualProbeHazard> hazards;
};

// Every fourth tick from firstTick to lastTick, plus, for each threat, the ticks of telegraph, last before
// activation, activation and end inside the window. Sorted, unique; empty for a window over kVisualProbeMaxTicks.
[[nodiscard]] std::vector<std::uint64_t> visualProbeTicks(std::uint64_t firstTick, std::uint64_t lastTick,
                                                          const std::vector<VisualProbeHazard>& hazards);

[[nodiscard]] std::string toJson(const VisualProbeManifest& manifest);

} // namespace cymatica::cacp
