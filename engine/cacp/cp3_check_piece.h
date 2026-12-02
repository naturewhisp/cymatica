#pragma once

#include <string>

namespace cymatica::cacp {

// Scenario cp3_check_piece_v1 (CP-3 closure, docs/research/M2_5_CP3_Gemini_Check_Preregistration.md): the whole piece
// of the second listening seed (secondListeningSeed, seed 34) with its drawn variant and the melody dimension set to
// t3-melody-v1 (alternative 1), offline through the fixture probe. Writes
// <outputDir>/cp3_check_piece_v1/brano.wav and cp3_check_piece_v1_manifest.json, returns the JSON (empty on failure).
// MEASURED, never a gate: the material of the blind non-regression check of the agent listener.
[[nodiscard]] std::string runCp3CheckPieceV1(const std::string& outputDir = "artifacts/cacp");

// Scenario cp3_control_piece_v1 (docs/research/M2_5_CP3_Gemini_Control_Preregistration.md): the same render for the
// reference seed 1337 (production, golden PCM PASS), written as <outputDir>/cp3_control_piece_v1/brano.wav.
[[nodiscard]] std::string runCp3ControlPieceV1(const std::string& outputDir = "artifacts/cacp");

} // namespace cymatica::cacp
