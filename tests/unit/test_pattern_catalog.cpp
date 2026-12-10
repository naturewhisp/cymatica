#include <catch2/catch_test_macros.hpp>

#include "pattern_catalog.h"
#include "pattern_family.h"
#include "pattern_registry.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <random>
#include <functional>
#include <set>
#include <string>
#include <vector>

// M3.2c, D-M3-03: files of data/patterns, loaded all or nothing.
using namespace cymatica;
using generation::CatalogLoadResult;
using generation::PatternSource;
using nlohmann::json;

namespace {

const std::filesystem::path kFolder = std::filesystem::path(CYMATICA_SOURCE_DIR) / "data" / "patterns";

json ringFile() {
    return json::parse(R"({
        "schema_version": 1, "id": "ring.test", "generator": "expanding_ring",
        "roles": ["pressure"], "archetypes": ["synthetic"], "duration": 16, "telegraph": 6,
        "parameters": {
            "cx": { "min": 0.4, "max": 0.6, "steps": 2 }, "cy": { "min": 0.5, "max": 0.5, "steps": 0 },
            "gap": { "min": 0.2, "max": 0.3, "steps": 1 }, "gap_angle": { "min": 0, "max": 0.75, "steps": 3 },
            "speed": { "min": 0.2, "max": 0.3, "steps": 2 }, "thickness": { "min": 0.03, "max": 0.03, "steps": 0 },
            "turn": { "min": 0, "max": 0.25, "steps": 1 }, "waves": { "min": 1, "max": 3, "steps": 2 } },
        "safe_baseline": { "cx": 0, "cy": 0, "gap": 1, "gap_angle": 0, "speed": 0, "thickness": 0, "turn": 0, "waves": 0 },
        "transforms": [ { "kind": "mirror", "descriptors": { "symmetry": -0.1 } } ],
        "hard_limits": { "max_simultaneous_hazards": 3, "requires_dash": false },
        "descriptors": { "symmetry": 0.6, "density": 0.3 } })");
}

json arcFile() {
    auto j = ringFile();
    j["id"] = "arc.test";
    j["generator"] = "rotating_arc";
    j["parameters"] = json::parse(R"({
        "angle": { "min": 0, "max": 0.12, "steps": 2 }, "arms": { "min": 2, "max": 4, "steps": 2 },
        "life": { "min": 8, "max": 8, "steps": 0 }, "radius": { "min": 0.2, "max": 0.2, "steps": 0 },
        "span": { "min": 0.1, "max": 0.2, "steps": 1 }, "spin": { "min": 0.1, "max": 0.1, "steps": 0 },
        "drift": { "min": 0.05, "max": 0.05, "steps": 0 }, "thickness": { "min": 0.03, "max": 0.03, "steps": 0 },
        "waves": { "min": 1, "max": 2, "steps": 1 } })");
    j["safe_baseline"] = json::object();
    for (const auto& [name, range] : j["parameters"].items()) j["safe_baseline"][name] = 0;
    j["hard_limits"]["max_simultaneous_hazards"] = 8;
    return j;
}

json radialFile() {
    auto j = arcFile();
    j["id"] = "radial.test";
    j["generator"] = "radial_pulse";
    j["parameters"] = json::parse(R"({
        "arms": { "min": 24, "max": 24, "steps": 0 }, "cx": { "min": 0.5, "max": 0.5, "steps": 0 },
        "cy": { "min": 0.5, "max": 0.5, "steps": 0 }, "radius": { "min": 0.01, "max": 0.01, "steps": 0 },
        "speed": { "min": 0.2, "max": 0.2, "steps": 0 }, "turn": { "min": 0, "max": 0, "steps": 0 },
        "waves": { "min": 1, "max": 10, "steps": 9 } })");
    j["safe_baseline"] = json::object();
    for (const auto& [name, range] : j["parameters"].items()) j["safe_baseline"][name] = 0;
    j["hard_limits"]["max_simultaneous_hazards"] = 320;
    return j;
}

json nodalFile() {
    auto j = arcFile();
    j["id"] = "nodal.test";
    j["generator"] = "nodal_corridor";
    j["parameters"] = json::parse(R"({
        "life": { "min": 8, "max": 8, "steps": 0 }, "m": { "min": 5, "max": 7, "steps": 1 },
        "n": { "min": 1, "max": 3, "steps": 1 }, "thickness": { "min": 0.025, "max": 0.025, "steps": 0 },
        "waves": { "min": 2, "max": 2, "steps": 0 } })");
    j["safe_baseline"] = json::object();
    for (const auto& [name, range] : j["parameters"].items()) j["safe_baseline"][name] = 0;
    j["hard_limits"]["max_simultaneous_hazards"] = 64;
    return j;
}

CatalogLoadResult parse(const json& file) { return generation::parsePatternCatalog({{"a.json", file.dump()}}); }

std::string listed(const CatalogLoadResult& r) {
    std::string s;
    for (const auto& e : r.errors) s += e.file + " " + e.field + ": " + e.reason + "\n";
    return s;
}

struct BadFile {
    std::string field;  // where the error must be
    std::string reason; // a part of it
    std::function<void(json&)> damage;
};

void checkRefused(const json& good, const std::vector<BadFile>& cases) {
    REQUIRE(parse(good).ok());
    for (const BadFile& c : cases) {
        json j = good;
        c.damage(j);
        const auto r = parse(j);
        INFO("expected " << c.field << ": " << c.reason << "\ngot\n" << listed(r));
        CHECK_FALSE(r.ok());
        CHECK(r.catalog.patterns.empty());
        CHECK(r.catalog.fingerprint == 0);
        CHECK(std::any_of(r.errors.begin(), r.errors.end(), [&](const auto& e) {
            return e.file == "a.json" && e.field == c.field && e.reason.find(c.reason) != std::string::npos;
        }));
        CHECK(r.errors.size() == 1); // one rule broken, one reason
    }
}

} // namespace

TEST_CASE("The shipped catalog loads: ten patterns, two for each family", "[patterns]") {
    const auto r = generation::loadPatternCatalog(kFolder);
    INFO(listed(r));
    REQUIRE(r.ok());
    CHECK(r.catalog.patterns.size() == 10);
    CHECK(r.catalog.fingerprint != 0);
    std::array<int, generation::kPatternFamilyCount> perFamily{};
    for (const auto& p : r.catalog.patterns) {
        ++perFamily[static_cast<std::size_t>(p.family)];
        CHECK(r.catalog.find(p.id) == &p);
        CHECK_FALSE(p.requiresDash);
        CHECK(p.safeBaseline.size() == p.parameters.size());
        CHECK(p.cost.discs + p.cost.extended > 0);
        CHECK(p.cost.discs <= core::kMaxPlannedDiscs);
        CHECK(p.cost.extended <= core::kMaxPlannedExtended);
    }
    for (const int n : perFamily) CHECK(n == 2);
    CHECK(std::is_sorted(r.catalog.patterns.begin(), r.catalog.patterns.end(),
                         [](const auto& a, const auto& b) { return a.id < b.id; }));
    CHECK(r.catalog.find("ring") == nullptr);
    CHECK(generation::loadPatternCatalog(kFolder).catalog.fingerprint == r.catalog.fingerprint);
}

TEST_CASE("Every generator name is registered, and no other", "[patterns]") {
    for (std::size_t i = 0; i < generation::kPatternFamilyCount; ++i) {
        CHECK(generation::findGenerator(generation::kGeneratorNames[i]) ==
              generation::familySpec(static_cast<generation::PatternFamily>(i)).generate);
        const auto specs = generation::familySpec(static_cast<generation::PatternFamily>(i)).parameters;
        CHECK(std::is_sorted(specs.begin(), specs.end(), [](const auto& a, const auto& b) { return a.name < b.name; }));
    }
    CHECK(generation::findGenerator("vector_pursuit") == nullptr);
    CHECK(generation::findGenerator("") == nullptr);
}

TEST_CASE("A file becomes a definition with its contents", "[patterns]") {
    const auto r = parse(ringFile());
    INFO(listed(r));
    REQUIRE(r.ok());
    const auto& p = r.catalog.patterns.at(0);
    CHECK(p.id == "ring.test");
    CHECK(p.family == generation::PatternFamily::ExpandingRing);
    CHECK(p.roles == std::vector<std::string>{"pressure"});
    CHECK(p.durationSixteenths == 16);
    CHECK(p.telegraphSixteenths == 6);
    REQUIRE(p.parameters.size() == 8);
    CHECK(p.parameters[0] == generation::ParameterRange{"cx", 0.4, 0.6, 2});
    CHECK(p.safeBaseline == std::vector<std::uint32_t>{0, 0, 1, 0, 0, 0, 0, 0});
    REQUIRE(p.transforms.size() == 1);
    CHECK(p.transforms[0].kind == generation::TransformKind::Mirror);
    CHECK(p.transforms[0].descriptorDeltas == std::vector<generation::Descriptor>{{"symmetry", -0.1}});
    CHECK(p.descriptors == std::vector<generation::Descriptor>{{"density", 0.3}, {"symmetry", 0.6}});
    CHECK(p.cost == generation::PatternCost{0, 3});
}

TEST_CASE("One broken rule, one error in the right place", "[patterns]") {
    checkRefused(ringFile(), {
        {"/schema_version", "must be 1", [](json& j) { j["schema_version"] = 2; }},
        {"/schema_version", "missing", [](json& j) { j.erase("schema_version"); }},
        {"/surprise", "unknown field", [](json& j) { j["surprise"] = 1; }},
        {"/id", "missing", [](json& j) { j.erase("id"); }},
        {"/id", "non-empty string", [](json& j) { j["id"] = 7; }},
        {"/id", "only a-z", [](json& j) { j["id"] = "Ring Test"; }},
        {"/generator", "unknown generator", [](json& j) { j["generator"] = "vector_pursuit"; }},
        {"/generator", "missing", [](json& j) { j.erase("generator"); }},
        {"/roles", "must be an array", [](json& j) { j["roles"] = "pressure"; }},
        {"/roles", "must not be empty", [](json& j) { j["roles"] = json::array(); }},
        {"/roles/1", "repeated", [](json& j) { j["roles"] = {"pressure", "pressure"}; }},
        {"/roles/0", "must be a name", [](json& j) { j["roles"] = {3}; }},
        {"/archetypes/0", "unknown archetype", [](json& j) { j["archetypes"] = {"baroque"}; }},
        {"/duration", "from 1 to 128", [](json& j) { j["duration"] = 0; }},
        {"/duration", "from 1 to 128", [](json& j) { j["duration"] = 2.5; }},
        {"/telegraph", "from 1 to 16", [](json& j) { j["telegraph"] = 17; }},
        {"/telegraph", "from 1 to 16", [](json& j) { j["telegraph"] = -1; }},
        {"/telegraph", "missing", [](json& j) { j.erase("telegraph"); }},
        {"/parameters", "must be an object", [](json& j) { j["parameters"] = 4; }},
        {"/parameters/speed/step", "unknown field", [](json& j) { j["parameters"]["speed"]["step"] = 0.05; }},
        {"/parameters/speed/max", "from 0.05 to 1", [](json& j) { j["parameters"]["speed"]["max"] = 1.5; }},
        {"/parameters/speed/min", "from 0.05 to 1", [](json& j) { j["parameters"]["speed"]["min"] = "fast"; }},
        {"/parameters/speed", "min < max", [](json& j) { j["parameters"]["speed"]["min"] = 0.4; }},
        {"/parameters/speed", "min < max", [](json& j) { j["parameters"]["speed"]["steps"] = 0; }},
        {"/parameters/cy", "min < max", [](json& j) { j["parameters"]["cy"]["steps"] = 2; }},
        {"/parameters/waves", "every step must be an integer", [](json& j) { j["parameters"]["waves"]["steps"] = 3; }},
        {"/parameters/waves", "more waves than sixteenths", [](json& j) { j["duration"] = 2; }},
        {"/safe_baseline/gap", "from 0 to 1", [](json& j) { j["safe_baseline"]["gap"] = 2; }},
        {"/safe_baseline/gap", "missing", [](json& j) { j["safe_baseline"].erase("gap"); }},
        {"/safe_baseline/lanes", "no such parameter", [](json& j) { j["safe_baseline"]["lanes"] = 0; }},
        {"/safe_baseline", "does not build in two bars of 4/4: activation outside the slot",
         [](json& j) {
             j["duration"] = 64;
             j["safe_baseline"]["waves"] = 1;
         }},
        {"/safe_baseline", "outside the arena",
         [](json& j) { j["parameters"]["cx"] = {{"min", 0.0}, {"max", 0.5}, {"steps", 2}}; }},
        {"/transforms/0/kind", "unknown transform", [](json& j) { j["transforms"][0]["kind"] = "invert"; }},
        {"/transforms/1/kind", "repeated", [](json& j) { j["transforms"].push_back(j["transforms"][0]); }},
        {"/transforms/0/amount", "unknown field", [](json& j) { j["transforms"][0]["amount"] = 1; }},
        {"/transforms/0/descriptors", "missing", [](json& j) { j["transforms"][0].erase("descriptors"); }},
        {"/transforms/0/descriptors/symmetry", "from -1.0 to 1.0",
         [](json& j) { j["transforms"][0]["descriptors"]["symmetry"] = -2; }},
        {"/transforms/0/descriptors/pressure", "does not declare",
         [](json& j) { j["transforms"][0]["descriptors"]["pressure"] = 0.1; }},
        {"/hard_limits/requires_dash", "must be false in M3", [](json& j) { j["hard_limits"]["requires_dash"] = true; }},
        {"/hard_limits/min_safe_area", "unknown field", [](json& j) { j["hard_limits"]["min_safe_area"] = 0.1; }},
        {"/hard_limits/dash_passable", "unknown field", [](json& j) { j["hard_limits"]["dash_passable"] = false; }},
        {"/hard_limits/max_simultaneous_hazards", "the parameters reach 3",
         [](json& j) { j["hard_limits"]["max_simultaneous_hazards"] = 2; }},
        {"/hard_limits/max_simultaneous_hazards", "from 1 to 320",
         [](json& j) { j["hard_limits"]["max_simultaneous_hazards"] = 321; }},
        {"/descriptors/symmetry", "from 0.0 to 1.0", [](json& j) { j["descriptors"]["symmetry"] = 1.5; }},
        {"/descriptors/beauty", "unknown descriptor", [](json& j) { j["descriptors"]["beauty"] = 1; }},
    });
    checkRefused(arcFile(), {
        {"/parameters/span", "0.8 of the turn", [](json& j) { j["parameters"]["span"]["max"] = 0.21; }},
    });
    checkRefused(nodalFile(), {
        {"/transforms/0/kind", "does not accept 'scale'", [](json& j) { j["transforms"][0]["kind"] = "scale"; }},
        {"/parameters/n", "lower than every m",
         [](json& j) {
             j["parameters"]["n"] = {{"min", 3}, {"max", 3}, {"steps", 0}};
             j["parameters"]["m"] = {{"min", 3}, {"max", 5}, {"steps", 1}};
         }},
        {"/parameters/n", "need n + m even",
         [](json& j) { j["parameters"]["n"] = {{"min", 2}, {"max", 2}, {"steps", 0}}; }},
        {"/parameters/thickness", "no bar, or more than 16",
         [](json& j) { // 5, 7 has twenty on each sign
             j["parameters"]["n"] = {{"min", 5}, {"max", 5}, {"steps", 0}};
             j["parameters"]["m"] = {{"min", 7}, {"max", 7}, {"steps", 0}};
         }},
    });
    checkRefused(radialFile(), {
        {"/parameters", "up to 288 discs", [](json& j) { j["parameters"]["waves"]["max"] = 12; j["parameters"]["waves"]["steps"] = 11; }},
    });
}

TEST_CASE("A family takes all its parameters and no others", "[patterns]") {
    auto j = ringFile();
    j["parameters"].erase("gap");
    const auto r = parse(j);
    REQUIRE(r.errors.size() == 1);
    CHECK(r.errors[0].field == "/parameters/gap");
    CHECK(r.errors[0].reason == "missing");
    j = ringFile();
    j["parameters"]["lanes"] = j["parameters"]["cy"];
    CHECK(parse(j).errors.at(0).field == "/parameters/lanes");
}

TEST_CASE("Text that is not sound JSON is refused", "[patterns]") {
    const std::string good = ringFile().dump();
    for (const std::string& text : {std::string(), std::string("{"), std::string("[]"), std::string("null"), good + "x",
                                    std::string("{\"duration\": 1e999}"), std::string("{\"a\": NaN}"),
                                    std::string("{\"id\": \"\xff\"}")}) {
        CAPTURE(text);
        const auto r = generation::parsePatternCatalog({{"a.json", text}});
        REQUIRE(r.errors.size() >= 1);
        CHECK(r.errors[0].field.empty());
    }
    // the parser alone would keep the second one
    std::string twice = good;
    twice.insert(1, "\"telegraph\": 9, ");
    const auto r = generation::parsePatternCatalog({{"a.json", twice}});
    REQUIRE(r.errors.size() == 1);
    CHECK(r.errors[0].reason == "duplicate field 'telegraph'");
}

TEST_CASE("All or nothing: every problem of every file, and an empty catalog", "[patterns]") {
    auto bad = ringFile();
    bad["id"] = "ring.bad";
    bad["telegraph"] = 40;
    bad["hard_limits"]["requires_dash"] = true;
    auto other = ringFile();
    other["id"] = "ring.other";
    other["roles"] = json::array();
    const std::vector<PatternSource> files{{"z.json", other.dump()}, {"good.json", ringFile().dump()}, {"bad.json", bad.dump()}};
    const auto r = generation::parsePatternCatalog(files);
    CHECK(r.catalog.patterns.empty());
    INFO(listed(r));
    REQUIRE(r.errors.size() == 3);
    CHECK(r.errors[0].file == "bad.json");
    CHECK(r.errors[1].file == "bad.json");
    CHECK(r.errors[2].file == "z.json");

    auto twin = ringFile();
    twin["duration"] = 12;
    const auto t = generation::parsePatternCatalog({{"b.json", twin.dump()}, {"a.json", ringFile().dump()}});
    REQUIRE(t.errors.size() == 1);
    CHECK(t.errors[0].file == "b.json");
    CHECK(t.errors[0].field == "/id");
    CHECK(t.errors[0].reason == "'ring.test' is already in a.json");

    CHECK_FALSE(generation::parsePatternCatalog({}).ok());
    CHECK_FALSE(generation::loadPatternCatalog(kFolder / "missing").ok());
}

TEST_CASE("The fingerprint is of the contents alone", "[patterns]") {
    auto second = arcFile();
    const std::vector<PatternSource> files{{"a.json", ringFile().dump()}, {"b.json", second.dump(4)}};
    const auto base = generation::parsePatternCatalog(files);
    INFO(listed(base));
    REQUIRE(base.ok());
    const auto renamed = generation::parsePatternCatalog({{"1.json", second.dump()}, {"2.json", ringFile().dump(2)}});
    CHECK(renamed.catalog.fingerprint == base.catalog.fingerprint);
    CHECK(renamed.catalog.patterns == base.catalog.patterns);

    const auto print = [](const json& j) {
        const auto r = parse(j);
        INFO(listed(r));
        REQUIRE(r.ok());
        return r.catalog.fingerprint;
    };
    std::set<std::uint64_t> seen{print(ringFile())};
    const std::vector<std::function<void(json&)>> changes{
        [](json& j) { j["id"] = "ring.tesu"; },
        [](json& j) { j["generator"] = "expanding_ring"; j["roles"] = {"pressure", "x"}; },
        [](json& j) { j["archetypes"] = {"organic"}; },
        [](json& j) { j["duration"] = 15; },
        [](json& j) { j["telegraph"] = 7; },
        [](json& j) { j["parameters"]["speed"]["min"] = 0.19; },
        [](json& j) { j["parameters"]["speed"]["max"] = 0.31; },
        [](json& j) { j["parameters"]["speed"]["steps"] = 3; },
        [](json& j) { j["safe_baseline"]["gap"] = 0; },
        [](json& j) { j["transforms"][0]["kind"] = "rotate_90"; },
        [](json& j) { j["transforms"][0]["descriptors"]["symmetry"] = -0.2; },
        [](json& j) { j["transforms"] = json::array(); },
        [](json& j) { j["descriptors"]["symmetry"] = 0.5; },
    };
    for (const auto& change : changes) {
        json j = ringFile();
        change(j);
        CHECK(seen.insert(print(j)).second);
    }
}

TEST_CASE("A folder is read file by file, and only its JSON", "[patterns]") {
    // a name of its own: another worktree may be running the same test
    const auto folder = std::filesystem::temp_directory_path() / ("cymatica_test_patterns_" + std::to_string(std::random_device{}()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    CHECK(generation::loadPatternCatalog(folder).errors.at(0).reason == "no pattern file");
    std::ofstream(folder / "notes.txt") << "not a pattern";
    std::ofstream(folder / "ring.json") << ringFile().dump();
    CHECK(generation::loadPatternCatalog(folder).ok());
    std::ofstream(folder / "broken.json") << "{";
    const auto r = generation::loadPatternCatalog(folder);
    REQUIRE(r.errors.size() == 1);
    CHECK(r.errors[0].file == "broken.json");
    CHECK(r.catalog.patterns.empty());
    std::filesystem::remove_all(folder);
}
