add_library(cymatica_audio STATIC
    audio_control.h
    audio_engine.cpp
    audio_engine.h
    audio_probe.cpp
    audio_probe.h
    audio_scheduler.cpp
    audio_scheduler.h
    audio_telemetry.h
    device_loopback_tap.h
    event_chain.cpp
    event_chain.h
    event_chain_log.h
    level_form_m3.cpp
    level_form_m3.h
    music_clock.cpp
    music_clock.h
    music_intent.h
    music_pattern_bridge.cpp
    music_pattern_bridge.h
    music_planner.cpp
    music_planner.h
    music_position.h
    plan_canonical_hash.cpp
    plan_canonical_hash.h
    plan_content_fingerprint.cpp
    plan_content_fingerprint.h
    planning_horizon.cpp
    planning_horizon.h
    master_limiter.cpp
    master_limiter.h
    realtime_exchange.h
    role_bus_processor.cpp
    role_bus_processor.h
    synth_dsp.h
    voice_allocator.cpp
    voice_allocator.h
    fade_event_log.h
)

target_include_directories(cymatica_audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# miniaudio is private: no other target sees or implements it.
target_include_directories(cymatica_audio SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/miniaudio)
target_link_libraries(cymatica_audio PUBLIC cymatica_core)
target_link_libraries(cymatica_audio PRIVATE cymatica_compile_options)
target_compile_features(cymatica_audio PUBLIC cxx_std_20)
