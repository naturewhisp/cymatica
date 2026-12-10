# Drawing and VisualProbe (M3). raylib stays private: no other module sees it through these headers.
add_library(cymatica_graphics STATIC
    arena_renderer.cpp
    arena_renderer.h
    contract_check.cpp
    frame_capture.cpp
    frame_capture.h
    scene.cpp
    scene.h
    visual_invariants.h
    visual_palette.cpp
    visual_palette.h
    visual_probe.h
)

target_include_directories(cymatica_graphics PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cymatica_graphics PUBLIC cymatica_gameplay cymatica_core)
target_link_libraries(cymatica_graphics PRIVATE cymatica_compile_options raylib)
target_compile_features(cymatica_graphics PUBLIC cxx_std_20)
