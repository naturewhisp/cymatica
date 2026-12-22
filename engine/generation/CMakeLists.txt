# Pattern catalog and candidate generator (M3). Headless: no raylib, no audio, no gameplay (ADR-0011 P-01).
add_library(cymatica_generation STATIC
    candidate_generator.cpp
    candidate_generator.h
    chladni.cpp
    chladni.h
    contract_check.cpp
    level_validator.cpp
    level_validator.h
    pattern_buffer.h
    pattern_catalog.cpp
    pattern_catalog.h
    pattern_definition.h
    pattern_emitter.cpp
    pattern_emitter.h
    pattern_families.cpp
    pattern_family.h
    pattern_registry.h
)

target_include_directories(cymatica_generation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cymatica_generation PUBLIC cymatica_core)
# nlohmann/json (pinned, ADR-0002) reads data/patterns (D-M3-03, M3.2c)
target_link_libraries(cymatica_generation PRIVATE cymatica_compile_options nlohmann_json::nlohmann_json)
target_compile_features(cymatica_generation PUBLIC cxx_std_20)
