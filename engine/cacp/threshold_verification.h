#pragma once

#include <string>

namespace cymatica::cacp {

// Scenario threshold_verification_v1 (M2.5.5 E3, ADR-0009 D-M2-62;
// docs/research/M2_5_5_E3_Threshold_Verification_Preregistration.md): the proposed AC-AO-02 thresholds (H-01 recall and
// precision at +-50 ms, H-02 precision without the release detections) measured, never re-tuned, with the frozen
// stem_onset_profile_v2 on the fixture seeds 1..64, each with its drawn variant (fixture-variants-v1), through the code
// of acao02_v1. Each seed is also rendered with every ordinary release at the 2 ms de-click (offline override), for
// the Trama precision comparison of prediction V3. Writes <outputDir>/threshold_verification_v1_manifest.json and
// returns the JSON (empty on failure). MEASURED, INCONCLUSIVE with more than 6 invalid seeds; never a gate: the
// thresholds are ratified at CP-5.
[[nodiscard]] std::string runThresholdVerificationV1(const std::string& outputDir = "artifacts/cacp");

} // namespace cymatica::cacp
