#include "adapter_evidence.h"

#include "sha256.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>

namespace cymatica::cacp {

using nlohmann::json;

namespace {

namespace fs = std::filesystem;

std::optional<std::string> readText(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

std::size_t countOutcome(const CheckReport& r, const std::string& outcome) {
    const auto it = r.outcomeCounts.find(outcome);
    return it == r.outcomeCounts.end() ? 0 : it->second;
}

// Outcome of every claim by index
std::vector<std::string> outcomes(const CheckReport& r) {
    std::vector<std::string> v(r.claims.size());
    for (const auto& c : r.claims) {
        if (c.index < v.size()) v[c.index] = c.outcome;
    }
    return v;
}

std::string summary(const CheckReport& r) {
    std::ostringstream s;
    s << "admissible=" << (r.resultAdmissible ? "true" : "false") << " blind=" << (r.blindQualified ? "true" : "false");
    for (const auto& [k, n] : r.outcomeCounts) s << ' ' << k << '=' << n;
    if (!r.inadmissibleReasons.empty()) s << " reason=" << r.inadmissibleReasons.front();
    if (!r.blindNotQualifiedReasons.empty()) s << " not_blind=" << r.blindNotQualifiedReasons.front();
    return s.str();
}

json checkJson(const AdapterCheck& c) {
    return json{{"id", c.id}, {"description", c.description}, {"passed", c.passed}, {"detail", c.detail}};
}

} // namespace

std::vector<AdapterCheck> runAdapterRefusalCases(const TruthBundle& truth, const std::vector<std::string>& sealedHashes,
                                                 std::string_view baseResult) {
    std::vector<AdapterCheck> out;
    const json base = json::parse(baseResult, nullptr, false);
    auto add = [&](std::string id, std::string description, bool passed, std::string detail) {
        out.push_back(AdapterCheck{std::move(id), std::move(description), passed, std::move(detail)});
    };
    if (base.is_discarded() || !base.is_object()) {
        add("C0", "base result readable", false, "the base result is not a JSON object");
        return out;
    }
    // The cases below mutate these members: a member of another type would throw (DIF-M256-06)
    auto wrongType = [&](const char* key, bool wantArray) {
        if (!base.contains(key)) return false;
        const json& m = base[key];
        return wantArray ? !m.is_array() : !m.is_object();
    };
    if (wrongType("evaluator", false) || wrongType("access", false) || wrongType("input_hashes", true)) {
        add("C0", "base result readable", false, "evaluator, access or input_hashes has the wrong JSON type");
        return out;
    }
    auto run = [&](const json& r) { return checkEvaluation(truth, r.dump(), sealedHashes); };
    const CheckReport c1 = run(base);
    const auto baseOutcomes = outcomes(c1);
    add("C1", "unmodified result", c1.resultAdmissible && c1.blindQualified && countOutcome(c1, "inadmissible") == 0, summary(c1));

    auto expectInadmissible = [&](std::string id, std::string description, const json& r) {
        const CheckReport rep = run(r);
        add(std::move(id), std::move(description), !rep.resultAdmissible && !rep.blindQualified, summary(rep));
    };
    auto expectNotBlind = [&](std::string id, std::string description, const json& r) {
        const CheckReport rep = run(r);
        add(std::move(id), std::move(description), rep.resultAdmissible && !rep.blindQualified && outcomes(rep) == baseOutcomes, summary(rep));
    };
    auto withHash = [&](const std::string& h) {
        json r = base;
        r["input_hashes"].push_back(h);
        return r;
    };

    { json r = base; r.erase("channel"); expectInadmissible("C2", "channel removed", r); }
    { json r = base; r["evaluator"]["model"] = ""; expectInadmissible("C3", "evaluator.model empty", r); }
    { json r = base; r["access"]["sealed"] = true; expectInadmissible("C4", "access.sealed true", r); }
    {
        // A sealed file (not the SHA256SUMS itself, which is the first entry when more are given)
        const std::string h = sealedHashes.size() > 1 ? sealedHashes[1] : (sealedHashes.empty() ? std::string{} : sealedHashes[0]);
        if (h.empty()) add("C5", "hash of a sealed file added", false, "no sealed hash available");
        else expectInadmissible("C5", "hash of a sealed file added", withHash(h));
    }
    expectInadmissible("C6", "unknown hash added", withHash(std::string(64, '0')));
    if (truth.publicDiagnosticFiles.empty()) {
        add("C7", "hash of a diagnostic file added", false, "the truth lists no diagnostic file");
    } else {
        expectInadmissible("C7", "hash of a diagnostic file added", withHash(truth.publicDiagnosticFiles.begin()->second));
    }
    { json r = base; r["access"]["repository"] = true; expectNotBlind("C8", "access.repository true", r); }
    { json r = base; r["access"]["code_execution"] = true; expectNotBlind("C9", "access.code_execution true", r); }

    const json& claims = base.contains("claims") && base["claims"].is_array() ? base["claims"] : json::array();
    auto methodOf = [&](std::size_t i) {
        const json& c = claims[i];
        return c.contains("method") && c["method"].is_string() ? c["method"].get<std::string>() : std::string{};
    };
    auto windowOf = [&](std::size_t i) {
        const json& c = claims[i];
        return c.contains("window_id") && c["window_id"].is_string() ? c["window_id"].get<std::string>() : std::string{};
    };
    {
        json r = base;
        r["spectrogram_references_used"] = false;
        const CheckReport rep = run(r);
        const auto got = outcomes(rep);
        bool ok = rep.resultAdmissible && got.size() == claims.size();
        std::size_t spectro = 0;
        for (std::size_t i = 0; ok && i < claims.size(); ++i) {
            if (methodOf(i) == "spectrogram") {
                ++spectro;
                ok = got[i] == "inadmissible";
            } else {
                ok = i < baseOutcomes.size() && got[i] == baseOutcomes[i];
            }
        }
        add("C10", "spectrogram_references_used false", ok && spectro > 0, summary(rep) + " spectrogram_claims=" + std::to_string(spectro));
    }
    {
        // First test window whose WAV is declared and that has listening claims
        std::string windowId, wavHash;
        for (const auto& w : truth.blind) {
            if (w.kind != "test") continue;
            const auto f = truth.publicBlindFiles.find(w.id + ".wav");
            if (f == truth.publicBlindFiles.end()) continue;
            bool declared = false, listened = false;
            for (const auto& h : base.value("input_hashes", json::array())) declared = declared || (h.is_string() && h.get<std::string>() == f->second);
            for (std::size_t i = 0; i < claims.size(); ++i) listened = listened || (windowOf(i) == w.id && methodOf(i) == "listening");
            if (declared && listened) {
                windowId = w.id;
                wavHash = f->second;
                break;
            }
        }
        if (windowId.empty()) {
            add("C11", "WAV hash of one test window removed", false, "no test window with a declared WAV and listening claims");
        } else {
            json r = base;
            json kept = json::array();
            for (const auto& h : r["input_hashes"]) {
                if (!(h.is_string() && h.get<std::string>() == wavHash)) kept.push_back(h);
            }
            r["input_hashes"] = kept;
            const CheckReport rep = run(r);
            const auto got = outcomes(rep);
            bool ok = rep.resultAdmissible && got.size() == claims.size();
            std::size_t hit = 0;
            for (std::size_t i = 0; ok && i < claims.size(); ++i) {
                if (windowOf(i) == windowId && methodOf(i) == "listening") {
                    ++hit;
                    ok = got[i] == "inadmissible";
                } else {
                    ok = i < baseOutcomes.size() && got[i] == baseOutcomes[i];
                }
            }
            add("C11", "WAV hash of one test window removed", ok && hit > 0,
                summary(rep) + " window=" + windowId + " listening_claims=" + std::to_string(hit));
        }
    }
    return out;
}

std::string AdapterEvidenceRun::toJson() const {
    json j;
    j["scenario"] = "adapter_evidence_v1";
    j["status"] = status;
    j["errors"] = errors;
    j["note"] = "AC-AO-02 adapter exercised offline (D-M2-63): data path, declared capabilities, refusals; never a gate";
    json a = json::array(), c = json::array();
    for (const auto& x : dataPath) a.push_back(checkJson(x));
    for (const auto& x : refusals) c.push_back(checkJson(x));
    j["data_path"] = a;
    j["refusals"] = c;
    j["capabilities"] = json::parse(capabilitiesJson, nullptr, false);
    j["presence"] = json::parse(presenceJson, nullptr, false);
    j["adapter_limits"] = json::array({
        "offline only: rendered packs, no live streaming",
        "audio: one WAV per window; the channel count used is the one the client declares",
        "images: mid and side mel spectrograms of each window, with labelled per-role references",
        "blind mode: code run on the public files makes the result not blind (D-M2-54 D4)",
        "a declared input must be a file of the own pack mode; sealed, diagnostic or unknown inputs make the result inadmissible",
        "a claim is admissible only when the window input of its method is among the declared hashes"});
    return j.dump(2);
}

AdapterEvidenceRun runAdapterEvidenceV1(const std::string& sealedDir, const std::string& publicBlindDir, const std::string& handoffDir,
                                        const std::vector<AdapterSessionInput>& sessions, const std::string& outputDir) {
    AdapterEvidenceRun run;
    auto check = [&](std::string id, std::string description, bool passed, std::string detail) {
        run.dataPath.push_back(AdapterCheck{std::move(id), std::move(description), passed, std::move(detail)});
    };
    const fs::path sealed(sealedDir);
    const auto sums = readText(sealed / "SHA256SUMS");
    const auto truthText = readText(sealed / "evaluation_truth.json");
    std::optional<TruthBundle> truth;
    std::vector<std::string> sealedHashes;
    // A1
    {
        std::string expectedTruth;
        if (sums) {
            sealedHashes.push_back(sha256Hex(std::string_view(*sums)));
            std::istringstream lines(*sums);
            std::string line;
            while (std::getline(lines, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.size() < 66) continue;
                sealedHashes.push_back(line.substr(0, 64));
                if (line.substr(66) == "evaluation_truth.json") expectedTruth = line.substr(0, 64);
            }
        }
        const bool match = truthText && !expectedTruth.empty() && sha256Hex(std::string_view(*truthText)) == expectedTruth;
        std::string err;
        if (match) truth = truthFromJson(*truthText, &err);
        check("A1", "sealed truth matches sealed/SHA256SUMS and is readable", match && truth.has_value(),
              match ? (truth ? "ok" : "unreadable: " + err) : "missing or mismatching");
    }
    if (!truth) {
        run.status = "FAIL";
        run.errors.push_back("A1 failed: nothing else can run");
    } else {
        // A2, A3: files on disk against the truth
        auto compareDir = [&](const std::string& dir, const std::set<std::string>& allowedExtra) {
            std::ostringstream d;
            std::error_code ec;   // no filesystem exception escapes (DIF-M256-06)
            bool ok = fs::is_directory(dir, ec) && !ec;
            std::set<std::string> seen;
            if (ok) {
                fs::directory_iterator dirIt(dir, ec);
                if (ec) { ok = false; d << " unreadable: " << ec.message(); }
                for (; !ec && dirIt != fs::directory_iterator(); dirIt.increment(ec)) {
                    const auto& e = *dirIt;
                    std::error_code fec;
                    if (!e.is_regular_file(fec) || fec) { ok = false; d << " non-file:" << e.path().filename().string(); continue; }
                    const std::string name = e.path().filename().string();
                    if (allowedExtra.contains(name)) continue;
                    seen.insert(name);
                    const auto it = truth->publicBlindFiles.find(name);
                    const auto h = sha256FileHex(e.path().string());
                    if (it == truth->publicBlindFiles.end()) { ok = false; d << " extra:" << name; }
                    else if (!h || *h != it->second) { ok = false; d << " hash:" << name; }
                }
                if (ec) { ok = false; d << " iteration error: " << ec.message(); }
                for (const auto& [name, h] : truth->publicBlindFiles) {
                    if (!seen.contains(name)) { ok = false; d << " missing:" << name; }
                }
            } else {
                d << " not a directory";
            }
            const std::string s = d.str();
            return std::make_pair(ok, ok ? std::to_string(seen.size()) + " files, all hashes as in the truth" : s);
        };
        const auto a2 = compareDir(publicBlindDir, {});
        check("A2", "public blind files have the hashes of the truth, none missing or extra", a2.first, a2.second);
        if (handoffDir.empty()) {
            check("A3", "handed-over folder equal to the public blind part (plus LEGGIMI and PROMPT)", false, "NOT_RUN: no folder given");
        } else {
            const auto a3 = compareDir(handoffDir, {"LEGGIMI.txt", "PROMPT.txt"});
            check("A3", "handed-over folder equal to the public blind part (plus LEGGIMI and PROMPT)", a3.first, a3.second);
        }
        std::set<std::string> publicHashes;
        for (const auto& [n, h] : truth->publicBlindFiles) publicHashes.insert(h);

        json caps = json::array(), pres = json::array();
        bool a4 = !sessions.empty(), a5 = !sessions.empty(), a6 = !sessions.empty();
        std::ostringstream d4, d5, d6;
        std::optional<std::string> firstResult;
        for (const auto& s : sessions) {
            const auto text = readText(s.path);
            const std::string name = fs::path(s.path).filename().string();
            if (!text) {
                a4 = a5 = a6 = false;
                d4 << ' ' << name << ":unreadable";
                continue;
            }
            if (!firstResult) firstResult = *text;
            const std::string h = sha256Hex(std::string_view(*text));
            const bool same = h == s.expectedSha256;
            a4 = a4 && same;
            d4 << ' ' << name << ':' << (same ? "ok" : "differs " + h);
            const json r = json::parse(*text, nullptr, false);
            std::size_t declared = 0, foreign = 0;
            if (!r.is_discarded() && r.contains("input_hashes") && r["input_hashes"].is_array()) {
                for (const auto& x : r["input_hashes"]) {
                    ++declared;
                    if (!(x.is_string() && publicHashes.contains(x.get<std::string>()))) ++foreign;
                }
            }
            a5 = a5 && declared > 0 && foreign == 0;
            d5 << ' ' << name << ": declared=" << declared << " not_public=" << foreign;
            const CheckReport rep = checkEvaluation(*truth, *text, sealedHashes);
            const std::size_t supported = countOutcome(rep, "supported");
            const bool ok6 = rep.resultAdmissible && rep.blindQualified && supported == s.expectedSupported;
            a6 = a6 && ok6;
            d6 << ' ' << name << ": " << summary(rep);
            // B
            json methods = json::object();
            if (!r.is_discarded() && r.contains("claims") && r["claims"].is_array()) {
                for (const auto& c : r["claims"]) {
                    const std::string m = c.contains("method") && c["method"].is_string() ? c["method"].get<std::string>() : "?";
                    methods[m] = methods.value(m, 0) + 1;
                }
            }
            caps.push_back(json{{"session", name},
                                {"evaluator", r.is_discarded() ? json() : r.value("evaluator", json())},
                                {"channel", r.is_discarded() ? json() : r.value("channel", json())},
                                {"access", r.is_discarded() ? json() : r.value("access", json())},
                                {"spectrogram_references_used", r.is_discarded() ? json() : r.value("spectrogram_references_used", json())},
                                {"methods", methods},
                                {"declared_inputs", declared}});
            // D
            pres.push_back(json{{"session", name},
                                {"presence_status", rep.presenceStatus},
                                {"sensitivity", rep.presence.positives.status},
                                {"specificity", rep.presence.negatives.status}});
        }
        check("A4", "results equal to the hashes recorded before the checker", a4, d4.str());
        check("A5", "declared inputs are all files of the public blind part", a5, d5.str());
        check("A6", "checker on the unmodified results as in E5", a6, d6.str());
        run.capabilitiesJson = caps.dump();
        run.presenceJson = pres.dump();
        if (firstResult) {
            run.refusals = runAdapterRefusalCases(*truth, sealedHashes, *firstResult);
        } else {
            run.errors.push_back("no readable result for the C cases");
        }
        // A3 counts only when a folder is given
        bool pass = !run.refusals.empty();
        for (const auto& x : run.dataPath) {
            if (x.id == "A3" && handoffDir.empty()) continue;
            pass = pass && x.passed;
        }
        for (const auto& x : run.refusals) pass = pass && x.passed;
        run.status = pass ? "PASS" : "FAIL";
    }
    std::error_code ec;
    fs::create_directories(outputDir, ec);
    run.manifestFilePath = (fs::path(outputDir) / "adapter_evidence_v1_manifest.json").string();
    std::ofstream mf(run.manifestFilePath, std::ios::binary);
    mf << run.toJson() << '\n';
    run.manifestWriteSuccess = mf.good();
    return run;
}

} // namespace cymatica::cacp
