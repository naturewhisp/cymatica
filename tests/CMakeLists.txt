add_executable(cymatica_tests
    unit/test_smoke.cpp
    unit/test_chiptune_palette.cpp
    unit/test_harmony_alternatives.cpp
    unit/test_cumulative_listening.cpp
    unit/test_kick_overrides.cpp
    unit/test_bass_prototype.cpp
    unit/test_random.cpp
    unit/test_music_clock.cpp
    unit/test_fixed_step.cpp
    unit/test_exchange.cpp
    unit/test_run_record.cpp
    unit/test_input_dispatcher.cpp
    unit/test_audio_probe.cpp
    unit/test_scheduler.cpp
    unit/test_voice_allocator.cpp
    unit/test_synth_dsp.cpp
    unit/test_music_planner.cpp
    unit/test_latent_faults.cpp
    unit/test_ensemble_tools.cpp
    unit/test_rm25_3_early.cpp
    unit/test_meter_feasibility.cpp
    unit/test_realtime_profile.cpp
    unit/test_event_chain.cpp
    unit/test_cacp_analysis.cpp
    unit/test_stem_analysis.cpp
    unit/test_evaluation_pack.cpp
    unit/test_adapter_evidence.cpp
    unit/test_acao02_thresholds.cpp
    unit/test_procedural.cpp
    unit/test_diversity.cpp
    unit/test_presence_stats.cpp
    unit/test_presence_stats_v2.cpp
    unit/test_release_ab.cpp
    unit/test_kick_level_ab.cpp
    unit/test_trama_stereo.cpp
    unit/test_labeled_calibration.cpp
    unit/test_discontinuity.cpp
    unit/test_fade_event_log.cpp
    unit/test_release_null.cpp
    unit/test_binaural.cpp
    unit/test_timbre_descriptors.cpp
    unit/test_meter_change.cpp
    unit/test_development_measures.cpp
    unit/test_trama_diagnosis.cpp
    unit/test_m2_suite.cpp
    unit/test_m3_contracts.cpp
    unit/test_pattern_catalog.cpp
    unit/test_pattern_families.cpp
    unit/test_m3_music_bridge.cpp
    unit/test_m3_level_form.cpp
    unit/test_m3_planning_horizon.cpp
    unit/test_visual_scene.cpp
    unit/test_visual_probe.cpp
    unit/test_arena_renderer.cpp
    unit/test_player.cpp
    unit/test_player_commands.cpp
    unit/test_hazard_pool.cpp
    unit/test_plan_scheduler.cpp
    unit/test_jukebox.cpp
    unit/test_level_session.cpp
    unit/test_level_play.cpp
    unit/test_play_capture.cpp
    unit/test_candidate_generator.cpp
)

target_link_libraries(cymatica_tests
    PRIVATE
        Catch2::Catch2WithMain
        cymatica_core
        cymatica_audio
        cymatica_cacp
        cymatica_gameplay
        cymatica_generation
        cymatica_graphics
        cymatica_replay
        cymatica_session
        nlohmann_json::nlohmann_json
        cymatica_compile_options
)

include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
# Catch tags become CTest labels, e.g. [device] -> label "device".
# Source tree for tests that read versioned documents (M2.5.1c: the frozen pre-registration)
target_compile_definitions(cymatica_tests PRIVATE CYMATICA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
# Some tests use fixed names in the temporary folder: one folder per build, so that two worktrees testing at the same
# time do not delete each other's files. On Windows temp_directory_path() reads TMP.
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/test_tmp)
catch_discover_tests(cymatica_tests ADD_TAGS_AS_LABELS
    PROPERTIES ENVIRONMENT "TMP=${CMAKE_BINARY_DIR}/test_tmp")

# Source-level check, no device needed: the engine library has one device owner (CONS-01).
add_test(NAME single_audio_owner
    COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_single_audio_owner.cmake)

if(TARGET cymatica_game)
    add_test(NAME game_folder_names
        COMMAND ${CMAKE_COMMAND} -DGAME=$<TARGET_FILE:cymatica_game> -DROOT=${PROJECT_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/test_tmp
                -P ${CMAKE_CURRENT_SOURCE_DIR}/check_game_folder_names.cmake)
endif()
