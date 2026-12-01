#pragma once

#include <string>

namespace cymatica::cacp {

// Scenario slot_occupancy_v1 (CP-3, ADR-0008 D-M2-57; pre-registration
// docs/research/M2_5_CP3_Slot_Occupancy_Preregistration.md): NoteOns accepted per allocator slot on the fixture (C1,
// run twice), on every combination of fixture-variants-v1 at seed 1337 (C2), on seeds 1-64 with the drawn variant
// (C3) and on the fixture with an 80 ms release on every note (C4). Each count is cross-checked against the slots of
// the applied-event log. Writes <outputDir>/slot_occupancy_v1/slot_occupancy_v1_manifest.json and returns its JSON
// (empty on failure). MEASURED, never a gate.
[[nodiscard]] std::string runSlotOccupancyV1(const std::string& outputDir = "artifacts/cacp");

} // namespace cymatica::cacp
