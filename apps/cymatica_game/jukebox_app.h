#pragma once

#include <optional>

// --jukebox <seed>, --cacp-run jukebox_v1 (D-M3-11) and --cacp-run play_v1 (AC-AO-03). nullopt when the command line asks for neither; otherwise the
// exit code of the program.
[[nodiscard]] std::optional<int> runJukeboxCommand(int argc, char** argv);
