# Authoritative headless gameplay (M3): player, threats, plan queue. No raylib, no audio, no pattern generator.
add_library(cymatica_gameplay STATIC
    contract_check.cpp
    hazard_pool.cpp
    hazard_pool.h
    plan_scheduler.cpp
    plan_scheduler.h
    player.cpp
    player.h
    player_profile.h
    simulation_view.h
    wall.h
)

target_include_directories(cymatica_gameplay PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cymatica_gameplay PUBLIC cymatica_core)
target_link_libraries(cymatica_gameplay PRIVATE cymatica_compile_options)
target_compile_features(cymatica_gameplay PUBLIC cxx_std_20)
