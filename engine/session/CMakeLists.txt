# One level being played (M3.4): music, threats, queue, validity. The game, the jukebox, the captures and the tests all
# run this module. Headless: no raylib, no device.
add_library(cymatica_session STATIC
    level_coordinator.cpp
    level_coordinator.h
    level_play.cpp
    level_play.h
    level_rehearsal.cpp
    level_rehearsal.h
    playtest.cpp
    playtest.h
    presentation_follower.cpp
    presentation_follower.h
)

target_include_directories(cymatica_session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cymatica_session PUBLIC cymatica_core cymatica_audio cymatica_generation cymatica_gameplay cymatica_replay)
target_link_libraries(cymatica_session PRIVATE cymatica_compile_options nlohmann_json::nlohmann_json)
target_compile_features(cymatica_session PUBLIC cxx_std_20)
