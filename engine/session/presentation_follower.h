#pragma once

#include "audio_telemetry.h"

#include <cstdint>

namespace cymatica::session {

// The frame to draw while the device plays. The estimate of the engine moves by whole blocks: this follows it with the
// clock of the window, corrects the drift little by little, never goes back and never passes the render cursor.
class PresentationFollower {
public:
    // Farther than this the estimate is taken as it is (a stall, or the first call).
    static constexpr double kSnapFrames = 4'800.0;

    std::uint64_t advance(const audio::AudioTelemetryFrame& telemetry, double deltaSeconds) noexcept;

private:
    double frame_{0.0};
};

} // namespace cymatica::session
