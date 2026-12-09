#include "adapter_evidence.h"
#include "sha256.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include <string>
#include <vector>

using namespace cymatica::cacp;
using nlohmann::json;

namespace {

std::string fakeHash(const std::string& name) { return sha256Hex(std::string_view(name)); }

// Hand-made v4 truth: four test windows with all roles present except Trama, two removal windows, a catch window;
// every window has its WAV and mid/side images; one labelled reference; one diagnostic file
TruthBundle adapterTruth() {
    TruthBundle t;
    t.packVersion = kEvaluationPackVersionV4;
    t.groupingRule = "per_phrase_symbolic_fingerprint";
    for (int i = 0; i < 6; ++i) {
        WindowTruth w;
        w.id = "w" + std::to_string(i);
        w.kind = i < 4 ? "test" : "removal";
        w.phrase = i;
        w.superGroup = i % 2 == 0 ? "AA:S" : "B:S";
        w.groupId = "g" + std::to_string(i);
        for (auto& r : w.roles) r.signal = SignalLevel::Present;
        w.roles[2].signal = SignalLevel::ExactSilence;
        w.roles[2].negativeKind = "natural";
        if (i >= 4) {
            w.removedRole = 0;
            w.roles[0].signal = SignalLevel::ExactSilence;
            w.roles[0].negativeKind = "removal";
        }
        t.blind.push_back(w);
    }
    WindowTruth c;
    c.id = "catch";
    c.kind = "catch";
    for (auto& r : c.roles) r.signal = SignalLevel::ExactSilence;
    t.blind.push_back(c);
    for (const auto& w : t.blind) {
        for (const char* suffix : {".wav", "_mid.png", "_side.png"}) t.publicBlindFiles[w.id + suffix] = fakeHash(w.id + suffix);
    }
    t.publicBlindFiles["ref_pulso_A.png"] = fakeHash("ref_pulso_A.png");
    t.publicDiagnosticFiles["d0_pulso_mid.png"] = fakeHash("d0_pulso_mid.png");
    return t;
}

const std::vector<std::string> kSealed{fakeHash("SHA256SUMS"), fakeHash("evaluation_truth.json")};

// A correct result: listening on Pulso, Corpo, Vettore; spectrogram on Trama
json adapterResult(const TruthBundle& t) {
    json hashes = json::array();
    for (const auto& [n, h] : t.publicBlindFiles) hashes.push_back(h);
    json r{{"schema", "evaluation_result_v0"},
           {"claims_version", "claims_v0"},
           {"pack_mode", "blind"},
           {"evaluator", {{"type", "agent"}, {"model", "hand"}, {"version", "1"}}},
           {"channel", {{"audio_channels", 1}, {"tokens_per_s", 0}}},
           {"access", {{"repository", false}, {"sealed", false}, {"diagnostic_pack", false}, {"code_execution", false}}},
           {"spectrogram_references_used", true},
           {"input_hashes", hashes},
           {"timestamp", "2026-12-03T00:00:00Z"},
           {"claims", json::array()}};
    for (const auto& w : t.blind) {
        for (std::size_t ri = 0; ri < kRoleCount; ++ri) {
            r["claims"].push_back(json{{"window_id", w.id},
                                       {"method", ri == 2 ? "spectrogram" : "listening"},
                                       {"predicate", "role_signal_present"},
                                       {"args", {{"role", kRoleNames[ri]}}},
                                       {"claimed_value", w.roles[ri].signal == SignalLevel::Present},
                                       {"text", "hand"}});
        }
    }
    return r;
}

} // namespace

TEST_CASE("adapter_evidence_v1: every refusal case meets its expectation on a hand-made truth (E6)", "[adapter_evidence]") {
    const TruthBundle t = adapterTruth();
    const auto cases = runAdapterRefusalCases(t, kSealed, adapterResult(t).dump());
    REQUIRE(cases.size() == 11);
    for (const auto& c : cases) {
        INFO(c.id << " " << c.detail);
        CHECK(c.passed);
    }
    CHECK(cases.front().id == "C1");
    CHECK(cases.back().id == "C11");
    CHECK(cases[9].detail.find("spectrogram_claims=7") != std::string::npos);   // Trama on the 7 windows
    CHECK(cases[10].detail.find("window=w0 listening_claims=3") != std::string::npos);
}

TEST_CASE("adapter_evidence_v1: the cases can fail", "[adapter_evidence]") {
    const TruthBundle t = adapterTruth();
    // A base result that is already inadmissible: C1, C8, C9, C10, C11 cannot meet their expectations
    json broken = adapterResult(t);
    broken.erase("channel");
    const auto cases = runAdapterRefusalCases(t, kSealed, broken.dump());
    REQUIRE(cases.size() == 11);
    CHECK_FALSE(cases[0].passed);   // C1
    CHECK_FALSE(cases[7].passed);   // C8
    CHECK_FALSE(cases[8].passed);   // C9
    CHECK_FALSE(cases[9].passed);   // C10
    CHECK_FALSE(cases[10].passed);  // C11
    // No spectrogram claim: C10 has nothing to refuse
    json noSpectro = adapterResult(t);
    for (auto& c : noSpectro["claims"]) c["method"] = "listening";
    CHECK_FALSE(runAdapterRefusalCases(t, kSealed, noSpectro.dump())[9].passed);
    // Unreadable base
    const auto bad = runAdapterRefusalCases(t, kSealed, "not json");
    REQUIRE(bad.size() == 1);
    CHECK_FALSE(bad[0].passed);
    // Members of the wrong JSON type are refused, not thrown (DIF-M256-06)
    for (const char* key : {"evaluator", "access", "input_hashes"}) {
        json wrong = adapterResult(t);
        wrong[key] = "a string";
        std::vector<AdapterCheck> w;
        REQUIRE_NOTHROW(w = runAdapterRefusalCases(t, kSealed, wrong.dump()));
        REQUIRE(w.size() == 1);
        CHECK(w[0].id == "C0");
        CHECK_FALSE(w[0].passed);
    }
}
