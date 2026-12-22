#include "level_window.h"

#include "arena_renderer.h"
#include "audio_engine.h"
#include "fixed_step.h"
#include "presentation_follower.h"
#include "scene.h"

#include "raylib.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <span>

namespace {

using namespace cymatica;

// Opening the window costs an image of 60 to 100 ms: the measures of the images start after it. The first threat shows
// later still, and the suspensions are counted from the start.
constexpr double kWarmUpSeconds = 1.0;

// The keyboard and the first gamepad, once per image (NT-03): GetKeyPressed empties the queue of raylib, so nobody else
// may read it. A key pressed and released within one image is in the queue all the same.
struct WindowInput {
    std::array<core::PhysicalKeyEvent, 32> events{};
    core::PhysicalFrameInput frame{};

    void read(bool player, bool dash) {
        std::size_t count = 0;
        for (int key = GetKeyPressed(); key != 0; key = GetKeyPressed()) {
            if (count == events.size()) continue;
            if (key == KEY_P) events[count++] = core::PhysicalKeyEvent::Pause;
            else if (player && dash && key == KEY_SPACE) events[count++] = core::PhysicalKeyEvent::Dash;
        }
        frame = {};
        frame.keyPressQueue = std::span(events).first(count);
        if (!player) return;
        frame.moveLeft = IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A);
        frame.moveRight = IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D);
        frame.moveUp = IsKeyDown(KEY_UP) || IsKeyDown(KEY_W);
        frame.moveDown = IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S);
        if (!IsGamepadAvailable(0)) return;
        frame.stickX = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        frame.stickY = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
        frame.gamepadDashDown = dash && IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    }
};

// In the margin at the left of the plate, which stays free.
void say(const char* text) { DrawText(text, 24, 24, 20, RAYWHITE); }

} // namespace

const char* mappingName(generation::MappingMode mapping) noexcept {
    return generation::kMappingModeNames[static_cast<std::size_t>(mapping)].data();
}

bool parseMapping(const char* text, generation::MappingMode& out) noexcept {
    for (std::size_t i = 0; i < generation::kMappingModeNames.size(); ++i) {
        if (generation::kMappingModeNames[i] != text) continue;
        out = static_cast<generation::MappingMode>(i);
        return true;
    }
    return false;
}

LevelWindowReport playInWindow(session::LevelPlay& play, const LevelWindowOptions& options) {
    LevelWindowReport r;
    session::LevelCoordinator& level = play.level();
    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(1280, 720, options.title.c_str());
    r.windowOk = IsWindowReady();
    if (!r.windowOk) {
        std::fprintf(stderr, "ERROR: window not opened\n");
        play.finish();
        return r;
    }
    SetTargetFPS(60);
    auto renderer = std::make_unique<graphics::ArenaRenderer>(); // goes before the window

    // Tempo, start and first notes wait in the engine before the device asks for its first block.
    audio::AudioEngine engine;
    r.audioOk = engine.init({48'000, 2, 220.0f});
    if (r.audioOk) {
        level.startAudio(engine);
        r.audioOk = engine.startTone(220.0f, 0.0f); // starts the device; the diagnostic tone stays silent
    }
    if (!r.audioOk) std::fprintf(stderr, "ERROR: no audio device\n");

    // Past the last note the plate comes to rest, then nothing moves until Esc.
    const std::uint64_t restTick = core::frameToTick(level.endFrame()) + graphics::kDissolveTicks;
    const std::uint32_t suspensionTicks = core::FixedStepConfig{}.overloadThresholdTicks;
    session::PresentationFollower follower;
    WindowInput input;
    std::uint64_t shown = 0; // the frame drawn last
    const double start = GetTime();
    double previous = start;
    double measuredSeconds = 0.0;
    std::uint64_t measured = 0;
    while (r.audioOk && level.problem().empty() && !WindowShouldClose()) {
        const double now = GetTime();
        const double delta = now - previous;
        previous = now;
        if (options.smokeSeconds > 0.0 && now - start >= options.smokeSeconds) break;

        level.feedAudio(engine.framesRendered(), engine); // first: its answers say whether the piece has ended
        input.read(options.showPlayer, options.allowDash);
        play.readFrame(input.frame, IsWindowFocused(), engine);
        (void)engine.updateTelemetry();

        std::uint64_t frame = follower.advance(engine.telemetry(), delta);
        if (level.stopped()) { // the time of the audio stands still: the window alone goes on to the rest
            frame = std::min(shown + static_cast<std::uint64_t>(std::max(delta, 0.0) * 48'000.0), restTick * core::kFramesPerTick);
        }
        shown = frame;
        const std::uint64_t before = level.nextTick();
        const std::uint64_t tick = std::max(frame / core::kFramesPerTick, before == 0 ? 0 : before - 1);
        const std::uint64_t ticks = tick + 1 - before;
        // No tick is thrown away: a jump that reaches the limit is a technical suspension, and runs with the hands off.
        if (r.images > 0 && ticks >= suspensionTicks) {
            ++r.suspensions;
            play.suspend();
        }
        play.stepTo(tick);
        if (now - start - delta >= kWarmUpSeconds) {
            ++measured;
            measuredSeconds += delta;
            r.mostTicksPerImage = std::max(r.mostTicksPerImage, ticks);
            if (delta > r.worstImageSeconds) {
                r.worstImageSeconds = delta;
                r.worstImageAt = now - start;
            }
        }
        gameplay::SimulationView view = play.view(static_cast<std::uint32_t>(frame % core::kFramesPerTick));
        view.showPlayer = options.showPlayer;
        BeginDrawing();
        renderer->draw(view, graphics::ViewMode::Player, GetScreenWidth(), GetScreenHeight());
        if (play.commands().isPaused()) say("PAUSA\n\nP per riprendere");
        else if (options.showPlayer && level.nextTick() > restTick) say(TextFormat("FINE\n\ncolpi: %d\n\nEsc per uscire", static_cast<int>(play.hits().size())));
        EndDrawing();
        ++r.images;
    }
    r.seconds = GetTime() - start;
    r.averageFps = measuredSeconds > 0.0 ? static_cast<double>(measured) / measuredSeconds : 0.0;
    play.finish();

    audio::AudioDeviceReport device;
    if (engine.deviceReport(device)) r.devicePeriodFrames = device.internalPeriodFrames;
    r.audioFrames = engine.framesRendered();
    r.droppedNotes = engine.droppedScheduledEvents();
    engine.shutdown();
    renderer.reset();
    CloseWindow();
    return r;
}

void printReport(const char* program, const session::LevelPlay& play, const LevelWindowReport& r, const std::string& levelCheck) {
    const session::LevelCoordinator& level = play.level();
    const auto& interventions = level.record().runtimeInterventions;
    const auto late = std::count_if(interventions.begin(), interventions.end(), [](const auto& i) { return i.reason == replay::kPlannerDeadlineMiss; });
    std::printf("[%s] seed=%llu mapping=%s build=%s frames=%llu seconds=%.2f avg_fps=%.1f worst_frame_ms=%.1f worst_frame_at_s=%.2f suspensions=%u "
                "max_ticks_per_frame=%llu audio_frames=%llu ticks=%llu finished=%s dropped_notes=%llu threats_without_place=%u late_plans=%td "
                "device_period_frames=%u screen_to_speaker_delay=not_measured audio=%s level=%s\n",
                program, static_cast<unsigned long long>(level.config().seed), mappingName(level.config().mapping), CYMATICA_BUILD_ID,
                static_cast<unsigned long long>(r.images), r.seconds, r.averageFps, r.worstImageSeconds * 1000.0, r.worstImageAt, r.suspensions,
                static_cast<unsigned long long>(r.mostTicksPerImage), static_cast<unsigned long long>(r.audioFrames),
                static_cast<unsigned long long>(level.nextTick()), level.stopped() ? "yes" : "no", static_cast<unsigned long long>(r.droppedNotes),
                level.threatsWithoutPlace(), late, r.devicePeriodFrames, r.audioOk ? "OK" : "FAIL", levelCheck.empty() ? "OK" : levelCheck.c_str());
}
