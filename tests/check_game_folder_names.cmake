# The game starts from any folder, whatever the letters of its path (NT-25, DIF-M35-02): a copy of the program with only
# data/patterns at its side, in a folder with accents and letters outside the code page of Windows, reads a recording.
# No window and no audio. Usage: cmake -DGAME=<exe> -DROOT=<source> -DWORK=<folder of the build> -P check_game_folder_names.cmake
set(recording "${ROOT}/docs/research/experiments/m3_5_playtest/level_0_free_seed_100_structural_20261225T154459Z.json")
foreach(name IN ITEMS "plain" "Niccolò è qui" "日本 – Ελλάδα")
    set(folder "${WORK}/folder_names/${name}")
    file(REMOVE_RECURSE "${folder}")
    file(MAKE_DIRECTORY "${folder}")
    file(COPY_FILE "${GAME}" "${folder}/game.exe")
    file(COPY_FILE "${recording}" "${folder}/partita ${name}.json")

    file(COPY "${ROOT}/data/patterns" DESTINATION "${folder}/data")
    execute_process(COMMAND "${folder}/game.exe" --check-replay "${folder}/partita ${name}.json"
        WORKING_DIRECTORY "${WORK}" RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT code EQUAL 0 OR NOT out MATCHES "replay IDENTICAL")
        message(SEND_ERROR "In a folder named «${name}» the game ends with ${code}\n${out}${err}")
    endif()

    # A pattern that cannot be read: the message names the folder and the program ends by itself, with 1.
    file(WRITE "${folder}/data/patterns/broken.json" "{")
    execute_process(COMMAND "${folder}/game.exe" --check-replay "${folder}/partita ${name}.json"
        WORKING_DIRECTORY "${WORK}" RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT code EQUAL 1 OR NOT err MATCHES "patterns not loaded from")
        message(SEND_ERROR "In a folder named «${name}», with a broken pattern, the game ends with ${code}\n${out}${err}")
    endif()
    file(REMOVE_RECURSE "${folder}")
endforeach()
