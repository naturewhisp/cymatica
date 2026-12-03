#pragma once

#include "evaluation_pack.h"

#include <string>
#include <string_view>
#include <vector>

namespace cymatica::cacp {

// Scenario adapter_evidence_v1 (M2.5.5 E6, ADR-0009 D-M2-63; docs/research/M2_5_5_E6_Adapter_Evidence_Preregistration.md):
// the AC-AO-02 adapter (blind public pack, evaluation_result_v0 with declared evaluator / channel / access / input
// hashes, checker on the sealed truth) exercised offline with the two real results of E5. A: data path; B: declared
// capabilities and the fixed limits of the adapter; C: refusals on the real truth; D: sensitivity and specificity
// status. PASS when every A check and every C case meets its expectation; B and D are reported only.

struct AdapterCheck {
    std::string id{};
    std::string description{};
    bool passed{false};
    std::string detail{};
};

// C cases: copies of baseResult, each modified in one point and checked against the truth. sealedHashes as for
// checkEvaluation (non-empty). Expectations of the pre-registration §1.C.
[[nodiscard]] std::vector<AdapterCheck> runAdapterRefusalCases(const TruthBundle& truth, const std::vector<std::string>& sealedHashes,
                                                               std::string_view baseResult);

struct AdapterSessionInput {
    std::string path{};
    std::string expectedSha256{};   // recorded in progress.md before the checker
    std::size_t expectedSupported{0};
};

struct AdapterEvidenceRun {
    std::string status{"NOT_RUN"};   // PASS or FAIL
    std::vector<std::string> errors{};
    std::vector<AdapterCheck> dataPath{};   // A1..A6
    std::vector<AdapterCheck> refusals{};   // C1..C11
    std::string capabilitiesJson{"[]"};     // B, per session
    std::string presenceJson{"[]"};         // D, per session
    std::string manifestFilePath{};
    bool manifestWriteSuccess{false};
    [[nodiscard]] std::string toJson() const;
};

// handoffDir may be empty (A3 then NOT_RUN, reported as passed=false only when given)
[[nodiscard]] AdapterEvidenceRun runAdapterEvidenceV1(const std::string& sealedDir, const std::string& publicBlindDir,
                                                      const std::string& handoffDir, const std::vector<AdapterSessionInput>& sessions,
                                                      const std::string& outputDir = "artifacts/cacp");

} // namespace cymatica::cacp
