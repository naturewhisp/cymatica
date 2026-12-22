add_executable(cymatica_game
    main.cpp
    jukebox_app.cpp
    jukebox_app.h
)

target_link_libraries(cymatica_game
    PRIVATE
        raylib
        cymatica_core
        cymatica_audio
        cymatica_audio_diag
        cymatica_cacp
        cymatica_graphics
        cymatica_replay
        cymatica_compile_options
)
