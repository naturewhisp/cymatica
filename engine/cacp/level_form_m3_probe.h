#pragma once

#include "audio_control.h"
#include "level_form_m3.h"

#include <cstdint>
#include <optional>
#include <string>

namespace cymatica::cacp {

struct LevelFormM3ProbeResult {
    bool passed{false};
    std::uint64_t runSeed{0};
    audio::LevelFormM3Profile profile{};
    std::uint32_t profileIndex{0};
    double durationSeconds{0.0};
    std::uint64_t contentFingerprint{0};
    std::string contentFingerprintHex{};
    std::int32_t maxVettoreMidi{0};
    std::uint32_t boundaryCorpoRule2Steals{0};
    audio::AudioCommandAck tempoAckA{};
    audio::AudioCommandAck tempoAckB{};
    audio::AudioCommandAck tempoAckAPrime{};
    audio::AudioCommandAck stopAck{};
    std::uint64_t totalCapturedFrames{0};
    std::uint64_t requestedSampleFrames{0};
    std::uint64_t droppedFrames{0};
    std::uint64_t droppedScheduledEvents{0};
    std::uint64_t deferredScheduledEvents{0};
    std::uint64_t backpressureDrops{0};
    std::uint64_t schedulerBackpressureDrops{0};
    std::uint32_t clippedSamples{0};
    float peakAmplitude{0.0f};
    float peakDbfs{-120.0f};
    bool wavWriteSuccess{false};
    bool manifestWriteSuccess{false};
    std::string wavFilePath{};
    std::string manifestFilePath{};
    std::string wavSha256{};
    std::string failureReason{};

    [[nodiscard]] std::string toJson() const;
};

[[nodiscard]] LevelFormM3ProbeResult runLevelFormM3Offline(
    std::uint64_t runSeed,
    const std::string& outputDir = "artifacts/cacp",
    bool writeFiles = true,
    std::optional<audio::LevelFormM3Profile> profileOverride = std::nullopt);

} // namespace cymatica::cacp
