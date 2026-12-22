# Offline CACP analysis tools (ADR-0006 D-M2-14, R5 option T3): descriptors, PNG, hashes and analysis scenarios.
# Never linked into the realtime audio path: it depends on cymatica_audio, not the other way round.
add_library(cymatica_cacp STATIC
    acao02_calibration.cpp
    acao02_calibration.h
    binaural.cpp
    binaural.h
    check_selftest.cpp
    check_selftest.h
    analysis_status.h
    development_measures.cpp
    development_measures.h
    discontinuity.cpp
    discontinuity.h
    diversity.cpp
    diversity.h
    ensemble_tools.cpp
    fade_events.cpp
    flash_meter.cpp
    flash_meter.h
    fade_events.h
    release_null.cpp
    release_null.h
    ensemble_tools.h
    evaluation_pack.cpp
    evaluation_pack.h
    fft.cpp
    fft.h
    jukebox.h
    jukebox_scenario.cpp
    kick_level_ab.cpp
    kick_level_ab.h
    level_form_m3_probe.cpp
    level_form_m3_probe.h
    loudness.cpp
    loudness.h
    m2_suite.cpp
    m2_suite.h
    mel.cpp
    meter_change.cpp
    meter_change.h
    mel.h
    onset.cpp
    onset.h
    onset_parity.cpp
    onset_parity.h
    plan_export.cpp
    plan_export.h
    lineage_measures.cpp
    lineage_measures.h
    chiptune_ab.cpp
    chiptune_ab.h
    harmony_alternatives.cpp
    harmony_alternatives.h
    cumulative_listening.cpp
    cumulative_listening.h
    kick_presence_ab.cpp
    kick_presence_ab.h
    bass_prototype.cpp
    bass_prototype.h
    slot_occupancy.cpp
    slot_occupancy.h
    cp3_check_piece.cpp
    cp3_check_piece.h
    threshold_verification.cpp
    threshold_verification.h
    acao02_thresholds.cpp
    acao02_thresholds.h
    adapter_evidence.cpp
    adapter_evidence.h
    form_investigation.cpp
    form_investigation.h
    warped_plan_render.cpp
    warped_plan_render.h
    visual_probe_manifest.cpp
    visual_probe_manifest.h
    visual_probe_session.cpp
    visual_probe_session.h
    png_writer.cpp
    png_writer.h
    presence_stats.cpp
    presence_stats.h
    presence_stats_v2.cpp
    presence_stats_v2.h
    procedural_scenario.cpp
    procedural_scenario.h
    release_ab.cpp
    release_ab.h
    sha256.cpp
    sha256.h
    stereo.cpp
    stem_analysis.cpp
    stem_export.cpp
    stem_export.h
    timbre_descriptors.cpp
    timbre_descriptors.h
    stem_analysis.h
    stereo.h
    stft.cpp
    stft.h
    staff_view.cpp
    staff_view.h
    trama_diagnosis.cpp
    trama_stereo.cpp
    trama_stereo.h
    trama_diagnosis.h
)

target_include_directories(cymatica_cacp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cymatica_cacp PUBLIC cymatica_audio cymatica_core)
# The jukebox plays the level with the coordinator of the game (D-M3-11, M3.4)
target_link_libraries(cymatica_cacp PUBLIC cymatica_gameplay cymatica_generation cymatica_session)
# nlohmann/json (pinned, ADR-0002) reads and writes the evaluation pack truth and results (D-M2-15, Inc-5 5d)
target_link_libraries(cymatica_cacp PRIVATE cymatica_compile_options nlohmann_json::nlohmann_json)
target_compile_features(cymatica_cacp PUBLIC cxx_std_20)
