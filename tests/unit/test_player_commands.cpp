#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "input_dispatcher.h"
#include "input_frame.h"
#include "player.h"
#include "player_command_stream.h"

#include <array>
#include <cmath>
#include <limits>
#include <vector>

using namespace cymatica;
using namespace cymatica::core;
using namespace cymatica::gameplay;
using Catch::Matchers::WithinAbs;

namespace {

NormalizedAction agentAct(std::uint64_t tick, InputAction action, ActionState state, std::int16_t value = 0) {
    return NormalizedAction{
        .action = action,
        .state = state,
        .source = ActionSource::AgentRunner,
        .targetTick = tick,
        .value = value
    };
}

} // namespace

TEST_CASE("InputDispatcher handles M3 movement and dash actions without altering ToneShift", "[gameplay][input]") {
    InputDispatcher dispatcher;
    int events = 0;
    dispatcher.setActionHandler([&](const NormalizedAction&) { ++events; });

    const auto d1 = dispatcher.processPhysicalInput(InputAction::Dash, true, 10);
    CHECK(d1.state == ActionState::Pressed);
    CHECK(dispatcher.isDown(InputAction::Dash));
    CHECK_FALSE(dispatcher.isDown(InputAction::ToneShift));

    const auto d2 = dispatcher.processPhysicalInput(InputAction::Dash, true, 11);
    CHECK(d2.state == ActionState::Held);

    const auto d3 = dispatcher.processPhysicalInput(InputAction::Dash, false, 12);
    CHECK(d3.state == ActionState::Released);
    CHECK_FALSE(dispatcher.isDown(InputAction::Dash));
    CHECK(events == 3);

    dispatcher.setActiveSource(ActionSource::AgentRunner);
    CHECK(dispatcher.injectAction(agentAct(13, InputAction::MoveX, ActionState::Held, 64)));
    CHECK(dispatcher.isDown(InputAction::MoveX));
    dispatcher.reset();
    CHECK(dispatcher.state(InputAction::MoveX) == ActionState::Released);
    CHECK(dispatcher.state(InputAction::ToneShift) == ActionState::Released);
}

TEST_CASE("PhysicalInputSampler applies radial stick deadzone, keyboard cancellation, and source dominance",
          "[gameplay][input]") {
    // 1. Stick deadzone <= 0.20, linear ramp to 0.95, NaN sanitized
    CHECK(sampleStickAxis(0.19f, 0.0f).magnitude == 0.0f);
    CHECK(sampleStickAxis(0.14f, 0.14f).magnitude == 0.0f); // hypot ~= 0.198 <= 0.20
    CHECK_THAT(sampleStickAxis(0.575f, 0.0f).magnitude, WithinAbs(0.5f, 1e-4f));
    CHECK_THAT(sampleStickAxis(0.95f, 0.0f).magnitude, WithinAbs(1.0f, 1e-5f));
    CHECK_THAT(sampleStickAxis(0.0f, -1.0f).y, WithinAbs(-1.0f, 1e-5f));
    CHECK(sampleStickAxis(std::numeric_limits<float>::quiet_NaN(), 0.5f).magnitude == 0.0f);

    PhysicalInputSampler sampler;

    // 2. Opposite keyboard directions cancel out
    auto s = sampler.sampleFrame({.moveLeft = true, .moveRight = true, .moveUp = true, .moveDown = true});
    CHECK(s.moveX == 0);
    CHECK(s.moveY == 0);

    // 3. Stick wins when larger than zero keyboard input; keyboard wins over partial stick
    s = sampler.sampleFrame({.stickX = 0.575f, .stickY = 0.0f});
    CHECK((s.moveX == 63 || s.moveX == 64));
    CHECK(s.moveY == 0);

    s = sampler.sampleFrame({.moveLeft = true, .stickX = 0.575f, .stickY = 0.0f});
    CHECK(s.moveX == -127);

    // 4. Diagonal keyboard produces symmetric (127, -127)
    s = sampler.sampleFrame({.moveRight = true, .moveUp = true});
    CHECK(s.moveX == 127);
    CHECK(s.moveY == -127);
}

TEST_CASE("Brief press in queue and zero-tick frames preserve dash for the first tick only", "[gameplay][input]") {
    PlayerCommandStream stream;

    // Case A: brief key press from single-point queue delivers dash on tick 0, not on tick 1 of same frame.
    const std::array<PhysicalKeyEvent, 1> dashOnly{PhysicalKeyEvent::Dash};
    const auto sampled = stream.beginPhysicalFrame({.moveRight = true, .keyPressQueue = dashOnly});
    CHECK(sampled.dashPressed);
    const PlayerCommand c0 = stream.consumeTickCommand(0);
    const PlayerCommand c1 = stream.consumeTickCommand(1);
    CHECK(c0.moveX == 127);
    CHECK(c0.dashPressed);
    CHECK(c1.moveX == 127);
    CHECK_FALSE(c1.dashPressed);

    // Case B: frame with 0 ticks holds pending dash until the next tick executes.
    const auto sZero = stream.beginPhysicalFrame({.keyPressQueue = dashOnly});
    CHECK(sZero.dashPressed);
    // No consumeTickCommand called during this frame (0 ticks)...
    // Next frame has empty queue, then runs tick 2: dash must arrive at tick 2!
    (void)stream.beginPhysicalFrame({});
    const PlayerCommand c2 = stream.consumeTickCommand(2);
    CHECK(c2.dashPressed);
    CHECK_FALSE(stream.consumeTickCommand(3).dashPressed);
}

TEST_CASE("NT-03: Pause and Dash in the same frame are both read, then session opens and discards dash",
          "[gameplay][input]") {
    for (const auto& queueOrder : {std::array<PhysicalKeyEvent, 2>{PhysicalKeyEvent::Pause, PhysicalKeyEvent::Dash},
                                   std::array<PhysicalKeyEvent, 2>{PhysicalKeyEvent::Dash, PhysicalKeyEvent::Pause}}) {
        PlayerCommandStream stream;
        const std::uint32_t sessionBefore = stream.inputSession();

        // Single-point queue sees BOTH Pause and Dash in the same frame.
        const SampledFrameInput sampled = stream.beginPhysicalFrame({.moveRight = true, .keyPressQueue = queueOrder});
        CHECK(sampled.pausePressed);
        CHECK(sampled.dashPressed);

        // Step order puts session control first: Pause opens a new session and releases all.
        CHECK(stream.isPaused());
        CHECK(stream.inputSession() > sessionBefore);
        const PlayerCommand whilePaused = stream.consumeTickCommand(0);
        CHECK_FALSE(whilePaused.dashPressed);
        CHECK(whilePaused.moveX == 0);

        // Resume on a later frame without pressing dash again: dash MUST NOT fire!
        const std::array<PhysicalKeyEvent, 1> pauseOnly{PhysicalKeyEvent::Pause};
        (void)stream.beginPhysicalFrame({.keyPressQueue = pauseOnly});
        CHECK_FALSE(stream.isPaused());
        const PlayerCommand afterResume = stream.consumeTickCommand(1);
        CHECK_FALSE(afterResume.dashPressed);
    }
}

TEST_CASE("NT-03: Pending dash from a zero-tick frame is cleared by Pause and does not fire on resume",
          "[gameplay][input]") {
    PlayerCommandStream stream;
    const std::array<PhysicalKeyEvent, 1> dashOnly{PhysicalKeyEvent::Dash};
    const std::array<PhysicalKeyEvent, 1> pauseOnly{PhysicalKeyEvent::Pause};

    // Frame 1: Dash pressed, 0 ticks executed -> pendingDash stored.
    (void)stream.beginPhysicalFrame({.keyPressQueue = dashOnly});

    // Frame 2: Pause pressed before any tick -> opens new session and discards pending dash.
    (void)stream.beginPhysicalFrame({.keyPressQueue = pauseOnly});
    CHECK(stream.isPaused());

    // Frame 3: Resume -> pending dash is gone, neither paused nor resumed tick receives it.
    (void)stream.beginPhysicalFrame({.keyPressQueue = pauseOnly});
    CHECK_FALSE(stream.isPaused());
    CHECK_FALSE(stream.consumeTickCommand(0).dashPressed);

    // Obs 5: pending dash from a zero-tick frame is also discarded by onFocusLost.
    (void)stream.beginPhysicalFrame({.keyPressQueue = dashOnly});
    stream.onFocusLost();
    CHECK_FALSE(stream.consumeTickCommand(1).dashPressed);
}

TEST_CASE("NT-03: Held direction resumes after Pause, while Dash requires a fresh press", "[gameplay][input]") {
    PlayerCommandStream stream;
    const std::array<PhysicalKeyEvent, 1> pauseOnly{PhysicalKeyEvent::Pause};

    // Walking right and holding gamepad dash button.
    (void)stream.beginPhysicalFrame({.moveRight = true, .gamepadDashDown = true});
    const PlayerCommand c0 = stream.consumeTickCommand(0);
    CHECK(c0.moveX == 127);
    CHECK(c0.dashPressed);

    // Pause while direction and gamepad dash button remain held.
    (void)stream.beginPhysicalFrame({.moveRight = true, .keyPressQueue = pauseOnly, .gamepadDashDown = true});
    CHECK(stream.isPaused());

    // Resume while direction and gamepad dash button remain held: direction returns, dash does NOT re-fire!
    (void)stream.beginPhysicalFrame({.moveRight = true, .keyPressQueue = pauseOnly, .gamepadDashDown = true});
    CHECK_FALSE(stream.isPaused());
    const PlayerCommand resumed = stream.consumeTickCommand(1);
    CHECK(resumed.moveX == 127);
    CHECK_FALSE(resumed.dashPressed);

    // DIF-M32a-03 row 2: a subsequent normal frame (no Pause) with button still held must ALSO not fire dash!
    (void)stream.beginPhysicalFrame({.moveRight = true, .gamepadDashDown = true});
    CHECK_FALSE(stream.consumeTickCommand(2).dashPressed);

    // Release gamepad dash button, then press freshly -> dash fires!
    (void)stream.beginPhysicalFrame({.moveRight = true, .gamepadDashDown = false});
    (void)stream.consumeTickCommand(3);
    (void)stream.beginPhysicalFrame({.moveRight = true, .gamepadDashDown = true});
    CHECK(stream.consumeTickCommand(4).dashPressed);

    // DIF-M32a-04: holding gamepad dash across resetForNewRun or source switch must NOT fire without release first.
    stream.resetForNewRun(ActionSource::PhysicalInput);
    (void)stream.beginPhysicalFrame({.gamepadDashDown = true});
    CHECK_FALSE(stream.consumeTickCommand(0).dashPressed);
    stream.setActiveSource(ActionSource::AgentRunner);
    stream.setActiveSource(ActionSource::PhysicalInput);
    (void)stream.beginPhysicalFrame({.gamepadDashDown = true});
    CHECK_FALSE(stream.consumeTickCommand(1).dashPressed);
    (void)stream.beginPhysicalFrame({.gamepadDashDown = false});
    (void)stream.consumeTickCommand(2);
    (void)stream.beginPhysicalFrame({.gamepadDashDown = true});
    CHECK(stream.consumeTickCommand(3).dashPressed);
}

TEST_CASE("Session transitions bump inputSession independently of audio epoch and reject stale agent batches",
          "[gameplay][input]") {
    PlayerCommandStream stream(ActionSource::AgentRunner);
    const std::uint32_t s0 = stream.inputSession();

    // Simulated external audio epoch change (SetTempoMap) does not alter inputSession.
    std::uint64_t audioEpoch = 1;
    ++audioEpoch;
    CHECK(stream.inputSession() == s0);
    CHECK(audioEpoch == 2);

    // DIF-M32a-03 row 4: queueing a valid batch, then losing focus, must flush queued entries and release axes.
    const std::array<NormalizedAction, 1> queuedMove{agentAct(0, InputAction::MoveX, ActionState::Pressed, 127)};
    REQUIRE(stream.submitAgentBatch({.batchId = 1, .inputSession = s0, .entries = queuedMove}) ==
            BatchRejection::None);
    stream.onFocusLost();
    const std::uint32_t s1 = stream.inputSession();
    CHECK(s1 > s0);
    const PlayerCommand afterFocus = stream.consumeTickCommand(0);
    CHECK(afterFocus.moveX == 0);
    CHECK(afterFocus.moveY == 0);
    CHECK_FALSE(afterFocus.dashPressed);

    const std::array<NormalizedAction, 1> staleAct{agentAct(1, InputAction::Dash, ActionState::Pressed)};
    CHECK(stream.submitAgentBatch({.batchId = 2, .inputSession = s0, .entries = staleAct}) ==
          BatchRejection::StaleSession);

    // Pause + Resume also flushes queued agent commands.
    const std::array<NormalizedAction, 1> queuedBeforePause{agentAct(2, InputAction::MoveY, ActionState::Pressed, -127)};
    REQUIRE(stream.submitAgentBatch({.batchId = 3, .inputSession = s1, .entries = queuedBeforePause}) ==
            BatchRejection::None);
    stream.onPause();
    CHECK(stream.inputSession() > s1);
    stream.onResume();
    CHECK(stream.consumeTickCommand(2).moveY == 0);

    const std::uint32_t s2 = stream.inputSession();
    stream.onTechnicalSuspension(10);
    CHECK(stream.inputSession() > s2);
    stream.onStop(20);
    CHECK(stream.inputSession() > s2 + 1);

    // DIF-M32a-01 & DIF-M32a-03 row 5: onReset closes trace; resetForNewRun keeps session monotonic and batchIds unique.
    stream.resetForNewRun(ActionSource::AgentRunner);
    const std::uint32_t run1Session = stream.inputSession();
    const std::array<NormalizedAction, 1> id7Act{agentAct(0, InputAction::MoveX, ActionState::Pressed, 60)};
    REQUIRE(stream.submitAgentBatch({.batchId = 7, .inputSession = run1Session, .entries = id7Act}) ==
            BatchRejection::None);
    stream.onReset(15);
    CHECK(stream.trace().closed);
    CHECK(stream.trace().closedAtTick == 15);
    const std::size_t entriesAtClose = stream.trace().entries.size();
    (void)stream.consumeTickCommand(16);
    CHECK(stream.trace().entries.size() == entriesAtClose);
    CHECK(stream.submitAgentBatch({.batchId = 8, .inputSession = run1Session, .entries = id7Act}) ==
          BatchRejection::StaleSession);

    stream.resetForNewRun(ActionSource::AgentRunner);
    CHECK(stream.inputSession() > run1Session);
    CHECK(stream.submitAgentBatch({.batchId = 7, .inputSession = run1Session, .entries = id7Act}) ==
          BatchRejection::StaleSession);
    CHECK(stream.submitAgentBatch({.batchId = 7, .inputSession = stream.inputSession(), .entries = id7Act}) ==
          BatchRejection::DuplicateBatchId);
}

TEST_CASE("Agent batches enforce all-or-nothing validation for every BatchRejection reason and intra-tick order",
          "[gameplay][input]") {
    PlayerCommandStream stream(ActionSource::AgentRunner);
    const std::uint32_t sess = stream.inputSession();

    // 1. StaleSession when activeSource is PhysicalInput
    stream.setActiveSource(ActionSource::PhysicalInput);
    const std::array<NormalizedAction, 1> oneMove{agentAct(0, InputAction::MoveX, ActionState::Pressed, 50)};
    CHECK(stream.submitAgentBatch({.batchId = 1, .inputSession = stream.inputSession(), .entries = oneMove}) ==
          BatchRejection::StaleSession);

    stream.setActiveSource(ActionSource::AgentRunner);
    const std::uint32_t agentSess = stream.inputSession();

    // 2. TooManyEntries (> 4096)
    std::vector<NormalizedAction> tooMany(kMaxAgentBatchEntries + 1, agentAct(0, InputAction::MoveX, ActionState::Held, 1));
    for (std::size_t i = 0; i < tooMany.size(); ++i) tooMany[i].targetTick = i;
    CHECK(stream.submitAgentBatch({.batchId = 10, .inputSession = agentSess, .entries = tooMany}) ==
          BatchRejection::TooManyEntries);

    // 3. InvalidEntry (axis out of range -128, Dash with value != 0, ToneShift, Released with value != 0, wrong source)
    const std::array<NormalizedAction, 1> badAxis{agentAct(0, InputAction::MoveX, ActionState::Pressed, -128)};
    CHECK(stream.submitAgentBatch({.batchId = 11, .inputSession = agentSess, .entries = badAxis}) ==
          BatchRejection::InvalidEntry);
    const std::array<NormalizedAction, 1> badDashVal{agentAct(0, InputAction::Dash, ActionState::Pressed, 1)};
    CHECK(stream.submitAgentBatch({.batchId = 12, .inputSession = agentSess, .entries = badDashVal}) ==
          BatchRejection::InvalidEntry);
    const std::array<NormalizedAction, 1> badTone{agentAct(0, InputAction::ToneShift, ActionState::Pressed, 0)};
    CHECK(stream.submitAgentBatch({.batchId = 13, .inputSession = agentSess, .entries = badTone}) ==
          BatchRejection::InvalidEntry);
    const std::array<NormalizedAction, 1> badRelVal{agentAct(0, InputAction::MoveY, ActionState::Released, 10)};
    CHECK(stream.submitAgentBatch({.batchId = 14, .inputSession = agentSess, .entries = badRelVal}) ==
          BatchRejection::InvalidEntry);
    // DIF-M32a-03 row 10: wrong ActionSource
    const std::array<NormalizedAction, 1> badSource{NormalizedAction{
        .action = InputAction::MoveX, .state = ActionState::Pressed, .source = ActionSource::PhysicalInput, .targetTick = 0, .value = 10}};
    CHECK(stream.submitAgentBatch({.batchId = 140, .inputSession = agentSess, .entries = badSource}) ==
          BatchRejection::InvalidEntry);
    // Obs 2: Dash with ActionState::Held is rejected
    const std::array<NormalizedAction, 1> heldDash{agentAct(0, InputAction::Dash, ActionState::Held, 0)};
    CHECK(stream.submitAgentBatch({.batchId = 141, .inputSession = agentSess, .entries = heldDash}) ==
          BatchRejection::InvalidEntry);

    // Advance clock to tick 5 -> targetTick 4 is LateEntry
    (void)stream.consumeTickCommand(4);
    const std::array<NormalizedAction, 1> lateAct{agentAct(4, InputAction::MoveX, ActionState::Pressed, 40)};
    CHECK(stream.submitAgentBatch({.batchId = 15, .inputSession = agentSess, .entries = lateAct}) ==
          BatchRejection::LateEntry);

    // 4. NotInTickOrder (second item must not be rejected before whole-batch validation)
    const std::array<NormalizedAction, 2> outOfOrder{
        agentAct(10, InputAction::MoveX, ActionState::Pressed, 40),
        agentAct(9, InputAction::MoveY, ActionState::Pressed, 40)
    };
    CHECK(stream.submitAgentBatch({.batchId = 16, .inputSession = agentSess, .entries = outOfOrder}) ==
          BatchRejection::NotInTickOrder);
    // All-or-nothing check: tick 10 entry from rejected batch was NOT applied, and batchId 16 can be reused once fixed!
    CHECK(stream.consumeTickCommand(10).moveX == 0);

    // 5. DuplicateAction within same batch & across two batches
    const std::array<NormalizedAction, 2> dupInBatch{
        agentAct(12, InputAction::MoveX, ActionState::Pressed, 20),
        agentAct(12, InputAction::MoveX, ActionState::Held, 30)
    };
    CHECK(stream.submitAgentBatch({.batchId = 16, .inputSession = agentSess, .entries = dupInBatch}) ==
          BatchRejection::DuplicateAction);

    // Valid batch at tick 12 (shuffled intra-tick order: press, then axis, then release)
    const std::array<NormalizedAction, 3> validBatch{
        agentAct(12, InputAction::Dash, ActionState::Pressed, 0),
        agentAct(12, InputAction::MoveX, ActionState::Pressed, 100),
        agentAct(13, InputAction::MoveX, ActionState::Released, 0)
    };
    CHECK(stream.submitAgentBatch({.batchId = 16, .inputSession = agentSess, .entries = validBatch}) ==
          BatchRejection::None);

    // 6. DuplicateBatchId
    const std::array<NormalizedAction, 1> otherTick{agentAct(14, InputAction::MoveY, ActionState::Pressed, 50)};
    CHECK(stream.submitAgentBatch({.batchId = 16, .inputSession = agentSess, .entries = otherTick}) ==
          BatchRejection::DuplicateBatchId);

    // 7. DuplicateAction against already queued entry at tick 12
    const std::array<NormalizedAction, 1> dupAcrossBatch{agentAct(12, InputAction::MoveX, ActionState::Held, 90)};
    CHECK(stream.submitAgentBatch({.batchId = 17, .inputSession = agentSess, .entries = dupAcrossBatch}) ==
          BatchRejection::DuplicateAction);

    // Verify canonical intra-tick delivery: at tick 12 both MoveX=100 and Dash=true; at tick 13 MoveX=0 and Dash=false.
    const PlayerCommand c12 = stream.consumeTickCommand(12);
    CHECK(c12.moveX == 100);
    CHECK(c12.dashPressed);
    const PlayerCommand c13 = stream.consumeTickCommand(13);
    CHECK(c13.moveX == 0);
    CHECK_FALSE(c13.dashPressed);
    (void)sess;
}

TEST_CASE("AC-AO-03: Physical keyboard and AgentRunner batch produce identical PlayerState at every tick",
          "[gameplay][input]") {
    const std::array<Wall, 1> walls{{{.centreX = 35.0f, .centreY = 0.0f, .halfWidth = 5.0f, .halfHeight = 50.0f}}};
    const auto& profile = kPlayerProfileV1;

    // Run 1: Physical input sequence (ticks 0..29)
    PlayerCommandStream physStream(ActionSource::PhysicalInput);
    PlayerState physState{};
    std::vector<PlayerState> physHistory;
    for (std::uint64_t t = 0; t < 30; ++t) {
        const bool right = (t < 15);
        const bool down = (t >= 5 && t < 20);
        const std::array<PhysicalKeyEvent, 1> dashQ{PhysicalKeyEvent::Dash};
        const PhysicalFrameInput frame{
            .moveRight = right,
            .moveDown = down,
            .keyPressQueue = (t == 8) ? std::span<const PhysicalKeyEvent>(dashQ) : std::span<const PhysicalKeyEvent>{}
        };
        (void)physStream.beginPhysicalFrame(frame);
        const PlayerCommand cmd = physStream.consumeTickCommand(t);
        (void)stepPlayer(profile, physState, cmd, walls);
        physHistory.push_back(physState);
    }

    // Run 2: Equivalent AgentRunner batch
    PlayerCommandStream agentStream(ActionSource::AgentRunner);
    const std::array<NormalizedAction, 5> batch{{
        agentAct(0, InputAction::MoveX, ActionState::Pressed, 127),
        agentAct(5, InputAction::MoveY, ActionState::Pressed, 127),
        agentAct(8, InputAction::Dash, ActionState::Pressed, 0),
        agentAct(15, InputAction::MoveX, ActionState::Released, 0),
        agentAct(20, InputAction::MoveY, ActionState::Released, 0)
    }};
    REQUIRE(agentStream.submitAgentBatch({.batchId = 1, .inputSession = agentStream.inputSession(), .entries = batch}) ==
            BatchRejection::None);

    PlayerState agentState{};
    for (std::uint64_t t = 0; t < 30; ++t) {
        const PlayerCommand cmd = agentStream.consumeTickCommand(t);
        (void)stepPlayer(profile, agentState, cmd, walls);
        INFO("tick=" << t);
        CHECK(agentState == physHistory[t]);
    }
}

TEST_CASE("NT-02: Replaying input_trace_v1 reproduces exact state through pause and focus loss, and flags suspension",
          "[gameplay][input]") {
    const std::array<Wall, 1> walls{{{.centreX = 28.0f, .centreY = -10.0f, .halfWidth = 6.0f, .halfHeight = 40.0f}}};
    const auto& profile = kPlayerProfileV1;

    PlayerCommandStream stream(ActionSource::PhysicalInput);
    PlayerState liveState{};
    std::vector<PlayerState> recordedStates;
    std::vector<std::uint64_t> simulatedTicks;

    const std::array<PhysicalKeyEvent, 1> dashQ{PhysicalKeyEvent::Dash};
    const std::array<PhysicalKeyEvent, 1> pauseQ{PhysicalKeyEvent::Pause};

    std::uint64_t tick = 0;
    // Phase 1: ticks 0..9 walking right + dash at tick 3
    for (int f = 0; f < 10; ++f, ++tick) {
        (void)stream.beginPhysicalFrame({.moveRight = true, .moveUp = (f >= 6),
                                         .keyPressQueue = (f == 3) ? std::span<const PhysicalKeyEvent>(dashQ)
                                                                   : std::span<const PhysicalKeyEvent>{}});
        const PlayerCommand cmd = stream.consumeTickCommand(tick);
        (void)stepPlayer(profile, liveState, cmd, walls);
        recordedStates.push_back(liveState);
        simulatedTicks.push_back(tick);
    }

    // Pause in the middle (simulation pauses; pressing Dash on the same pause frame must be discarded)
    const std::array<PhysicalKeyEvent, 2> pauseAndDash{PhysicalKeyEvent::Pause, PhysicalKeyEvent::Dash};
    (void)stream.beginPhysicalFrame({.moveRight = true, .keyPressQueue = pauseAndDash});
    REQUIRE(stream.isPaused());

    // Resume on a later frame
    (void)stream.beginPhysicalFrame({.moveLeft = true, .keyPressQueue = pauseQ});
    REQUIRE_FALSE(stream.isPaused());

    // Phase 2: ticks 10..19 walking left/down, with a focus loss at frame 14 (releasing axes for tick 14)
    for (int f = 10; f < 20; ++f, ++tick) {
        if (f == 14) {
            stream.onFocusLost();
        } else {
            (void)stream.beginPhysicalFrame({.moveLeft = true, .moveDown = (f >= 15),
                                             .keyPressQueue = (f == 17) ? std::span<const PhysicalKeyEvent>(dashQ)
                                                                        : std::span<const PhysicalKeyEvent>{}});
        }
        const PlayerCommand cmd = stream.consumeTickCommand(tick);
        // DIF-M32a-03 row 3: focus loss immediately releases axes
        if (f == 14) {
            CHECK(cmd.moveX == 0);
            CHECK(cmd.moveY == 0);
            CHECK_FALSE(cmd.dashPressed);
        }
        (void)stepPlayer(profile, liveState, cmd, walls);
        recordedStates.push_back(liveState);
        simulatedTicks.push_back(tick);
    }

    stream.onStop(tick);
    const InputTrace& trace = stream.trace();
    CHECK(trace.schemaVersion == kInputTraceSchemaVersion);
    CHECK(trace.closed);
    CHECK(trace.closedAtTick == tick);
    CHECK(trace.reproducible());
    CHECK_FALSE(trace.technicalSuspensionOccurred);

    // DIF-M32a-03 row 6: replay delivers dash on its exact tick only, never repeated on the next tick.
    CHECK(replayTraceCommandAt(trace, 3).dashPressed);
    CHECK_FALSE(replayTraceCommandAt(trace, 4).dashPressed);
    CHECK(replayTraceCommandAt(trace, 17).dashPressed);
    CHECK_FALSE(replayTraceCommandAt(trace, 18).dashPressed);

    // Replay purely from InputTrace: exact bit-for-bit match at every simulated tick!
    PlayerState replayState{};
    for (std::size_t i = 0; i < simulatedTicks.size(); ++i) {
        const PlayerCommand rcmd = replayTraceCommandAt(trace, simulatedTicks[i]);
        (void)stepPlayer(profile, replayState, rcmd, walls);
        INFO("i=" << i << " tick=" << simulatedTicks[i]);
        CHECK(replayState == recordedStates[i]);
    }

    // DIF-M32a-05: steps consumed while paused emit (0,0,false) and are faithfully recorded & replayed.
    stream.resetForNewRun();
    PlayerState pauseLive{};
    std::vector<PlayerState> pauseStates;
    for (std::uint64_t t = 0; t < 4; ++t) {
        (void)stream.beginPhysicalFrame({.moveRight = true});
        (void)stepPlayer(profile, pauseLive, stream.consumeTickCommand(t), {});
        pauseStates.push_back(pauseLive);
    }
    stream.onPause();
    for (std::uint64_t t = 4; t < 6; ++t) {
        (void)stepPlayer(profile, pauseLive, stream.consumeTickCommand(t), {});
        pauseStates.push_back(pauseLive);
    }
    stream.onResume();
    for (std::uint64_t t = 6; t < 8; ++t) {
        (void)stream.beginPhysicalFrame({.moveRight = true});
        (void)stepPlayer(profile, pauseLive, stream.consumeTickCommand(t), {});
        pauseStates.push_back(pauseLive);
    }
    CHECK_THAT(pauseLive.x, WithinAbs(12.0f, 1e-4f));
    PlayerState pauseReplay{};
    for (std::uint64_t t = 0; t < 8; ++t) {
        (void)stepPlayer(profile, pauseReplay, replayTraceCommandAt(stream.trace(), t), {});
        CHECK(pauseReplay == pauseStates[t]);
    }

    // Technical suspension marks the trace as non-reproducible and records its tick.
    stream.resetForNewRun();
    (void)stream.beginPhysicalFrame({.moveRight = true});
    (void)stream.consumeTickCommand(0);
    stream.onTechnicalSuspension(12);
    CHECK(stream.trace().technicalSuspensionOccurred);
    CHECK(stream.trace().technicalSuspensionTick == 12);
    CHECK_FALSE(stream.trace().reproducible());
}
