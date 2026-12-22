#include "presentation_follower.h"

#include "sim_time.h"

#include <algorithm>
#include <cmath>

namespace cymatica::session {

std::uint64_t PresentationFollower::advance(const audio::AudioTelemetryFrame& telemetry, double deltaSeconds) noexcept {
    if (telemetry.transportState == audio::TransportState::Paused) return static_cast<std::uint64_t>(frame_);
    const double estimate = static_cast<double>(telemetry.presentationCursor);
    double next = frame_ + std::max(deltaSeconds, 0.0) * static_cast<double>(core::kSampleRate);
    const double error = estimate - next;
    next = std::abs(error) > kSnapFrames ? estimate : next + 0.1 * error;
    next = std::min(next, static_cast<double>(telemetry.renderCursor));
    frame_ = std::max(frame_, next);
    return static_cast<std::uint64_t>(frame_);
}

} // namespace cymatica::session
