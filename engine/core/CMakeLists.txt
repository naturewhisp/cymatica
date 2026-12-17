add_library(cymatica_core STATIC
    fixed_step.cpp
    fixed_step.h
    euclidean_rhythm.h
    hazard.h
    input_action.h
    input_dispatcher.cpp
    input_dispatcher.h
    input_frame.cpp
    input_frame.h
    phrase_music_context.h
    player_command.h
    player_command_stream.cpp
    player_command_stream.h
    sim_time.h
    unsigned_math.h
    random_key.h
    stable_random.cpp
    stable_random.h
    version_ids.h
)

target_include_directories(cymatica_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(cymatica_core PUBLIC
    cymatica_compile_options
)
