#include "pattern_catalog.h"

#include "pattern_buffer.h"
#include "pattern_family.h"
#include "stable_random.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <system_error>
#include <utility>

namespace cymatica::generation {

namespace {

using nlohmann::json;
using Pointer = json::json_pointer;

constexpr std::array<std::string_view, 12> kFields{
    "schema_version", "id",          "generator",     "roles",      "archetypes", "duration", "telegraph",
    "parameters",     "hard_limits", "safe_baseline", "transforms", "descriptors"};
constexpr std::array<std::string_view, 5> kArchetypes{"synthetic", "organic", "fractured", "ethereal", "syncopated"};
// Spec 11.7.2, all of them in [0, 1].
constexpr std::array<std::string_view, 8> kDescriptors{"density",   "symmetry",          "dash_demand",
                                                       "curvature", "rhythm_complexity", "safe_area",
                                                       "pressure",  "readability"};
constexpr std::uint32_t kMaxSteps = 1'000;

template <std::size_t N>
bool contains(const std::array<std::string_view, N>& names, std::string_view name) noexcept {
    return std::find(names.begin(), names.end(), name) != names.end();
}

bool isIdentifier(std::string_view s) noexcept {
    if (s.empty() || s.size() > 64) return false;
    return std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
    });
}

bool isParameter(std::span<const ParameterSpec> specs, std::string_view name) noexcept {
    return std::any_of(specs.begin(), specs.end(), [name](const ParameterSpec& s) { return s.name == name; });
}

// Four bars of 4/4 at 120 BPM in the middle of a piece, silent: where the safe baseline is tried.
core::PhraseMusicContext referencePhrase() noexcept {
    constexpr std::uint64_t kSixteenth = 6'000;
    core::PhraseMusicContext music;
    music.slotCount = 2;
    music.barsPerSlot = 2;
    music.leadSixteenthCount = 16;
    music.phraseSixteenthCount = 64;
    music.sixteenthsPerBar.fill(16);
    for (std::size_t i = 0; i <= 16 + 64; ++i) music.gridSixteenthFrames[i] = 64 * kSixteenth + i * kSixteenth;
    music.startFrame = music.gridSixteenthFrames[16];
    music.endFrame = music.gridSixteenthFrames[80];
    for (std::size_t b = 0; b <= core::kPhraseBars; ++b) music.barStartFrames[b] = music.gridSixteenthFrames[16 + 16 * b];
    return music;
}

// One file. Every check goes on after a failure, so that one run lists every problem.
class FileChecker {
public:
    FileChecker(const PatternSource& source, std::vector<CatalogError>& errors) : source_(source), errors_(errors) {}

    // nullopt after any error.
    std::optional<PatternDefinition> read() {
        const std::size_t before = errors_.size();
        json root;
        if (!parse(root)) return std::nullopt;
        if (!root.is_object()) {
            fail(Pointer(), "must be an object");
            return std::nullopt;
        }
        onlyFields(root, Pointer(), kFields);

        PatternDefinition d;
        if (const auto v = unsignedField(root, Pointer("/schema_version"), 0, UINT32_MAX);
            v && *v != kPatternSchemaVersion) {
            fail(Pointer("/schema_version"), "must be " + std::to_string(kPatternSchemaVersion));
        }
        d.id = stringField(root, Pointer("/id"));
        if (!d.id.empty() && !isIdentifier(d.id)) {
            fail(Pointer("/id"), "only a-z, 0-9, '.', '_' and '-', at most 64 characters");
        }
        const std::string generator = stringField(root, Pointer("/generator"));
        std::optional<PatternFamily> family;
        for (std::size_t i = 0; i < kPatternFamilyCount; ++i) {
            if (generator == kGeneratorNames[i]) family = static_cast<PatternFamily>(i);
        }
        if (!generator.empty() && !family) fail(Pointer("/generator"), "unknown generator '" + generator + "'");

        d.roles = names(root, Pointer("/roles"));
        d.archetypes = names(root, Pointer("/archetypes"));
        for (std::size_t i = 0; i < d.archetypes.size(); ++i) {
            if (!contains(kArchetypes, d.archetypes[i])) {
                fail(Pointer("/archetypes") / i, "unknown archetype '" + d.archetypes[i] + "'");
            }
        }
        d.durationSixteenths = unsignedField(root, Pointer("/duration"), 1, core::kMaxPhraseSixteenths).value_or(0);
        d.telegraphSixteenths =
            unsignedField(root, Pointer("/telegraph"), 1, core::kMaxTelegraphSixteenths).value_or(0);
        d.descriptors = descriptors(root, Pointer("/descriptors"), 0.0);
        d.requiresDash = false;
        const auto maxHazards = hardLimits(root);
        transforms(root, d, family);
        parameters(root, d, family);
        safeBaseline(root, d, family);

        if (errors_.size() != before) return std::nullopt; // the rest needs a sound definition
        d.family = *family;
        whole(d, *maxHazards);
        if (errors_.size() != before) return std::nullopt;
        return d;
    }

private:
    void fail(const Pointer& field, std::string reason) {
        errors_.push_back({source_.file, field.to_string(), std::move(reason)});
    }

    bool parse(json& root) {
        // The parser keeps the last of two equal keys without a word: here they are an error.
        std::vector<std::set<std::string>> keys;
        std::string duplicate;
        const auto watch = [&](int, json::parse_event_t event, json& parsed) {
            if (event == json::parse_event_t::object_start) keys.emplace_back();
            if (event == json::parse_event_t::object_end) keys.pop_back();
            if (event == json::parse_event_t::key) {
                const auto& key = parsed.get_ref<const std::string&>();
                if (!keys.back().insert(key).second && duplicate.empty()) duplicate = key;
            }
            return true;
        };
        try {
            root = json::parse(source_.json, watch);
        } catch (const json::exception& e) {
            fail(Pointer(), std::string("not readable as JSON: ") + e.what());
            return false;
        }
        if (!duplicate.empty()) {
            fail(Pointer(), "duplicate field '" + duplicate + "'");
            return false;
        }
        return true;
    }

    template <std::size_t N>
    void onlyFields(const json& object, const Pointer& at, const std::array<std::string_view, N>& allowed) {
        for (const auto& [key, value] : object.items()) {
            if (!contains(allowed, key)) fail(at / key, "unknown field");
        }
    }

    const json* find(const json& root, const Pointer& at) {
        if (!root.contains(at)) {
            fail(at, "missing");
            return nullptr;
        }
        return &root.at(at);
    }

    std::string stringField(const json& root, const Pointer& at) {
        const json* v = find(root, at);
        if (v == nullptr) return {};
        if (!v->is_string() || v->get_ref<const std::string&>().empty()) {
            fail(at, "must be a non-empty string");
            return {};
        }
        return v->get<std::string>();
    }

    std::optional<std::uint32_t> unsignedField(const json& root, const Pointer& at, std::uint32_t low,
                                               std::uint32_t high) {
        const json* v = find(root, at);
        if (v == nullptr) return std::nullopt;
        if (!v->is_number_unsigned() || v->get<std::uint64_t>() < low || v->get<std::uint64_t>() > high) {
            fail(at, "must be an integer from " + std::to_string(low) + " to " + std::to_string(high));
            return std::nullopt;
        }
        return v->get<std::uint32_t>();
    }

    std::optional<double> numberField(const json& root, const Pointer& at, double low, double high) {
        const json* v = find(root, at);
        if (v == nullptr) return std::nullopt;
        const double x = v->is_number() ? v->get<double>() : NAN;
        if (!(x >= low && x <= high)) {
            fail(at, "must be a number from " + json(low).dump() + " to " + json(high).dump());
            return std::nullopt;
        }
        return x;
    }

    const json* objectField(const json& root, const Pointer& at) {
        const json* v = find(root, at);
        if (v == nullptr) return nullptr;
        if (!v->is_object()) {
            fail(at, "must be an object");
            return nullptr;
        }
        return v;
    }

    const json* arrayField(const json& root, const Pointer& at) {
        const json* v = find(root, at);
        if (v == nullptr) return nullptr;
        if (!v->is_array()) {
            fail(at, "must be an array");
            return nullptr;
        }
        return v;
    }

    std::vector<std::string> names(const json& root, const Pointer& at) {
        std::vector<std::string> result;
        const json* v = arrayField(root, at);
        if (v == nullptr) return result;
        if (v->empty()) fail(at, "must not be empty");
        for (std::size_t i = 0; i < v->size(); ++i) {
            if (!(*v)[i].is_string() || !isIdentifier((*v)[i].get_ref<const std::string&>())) {
                fail(at / i, "must be a name: a-z, 0-9, '.', '_' and '-'");
                continue;
            }
            const auto name = (*v)[i].get<std::string>();
            if (std::find(result.begin(), result.end(), name) != result.end()) {
                fail(at / i, "'" + name + "' is repeated");
                continue;
            }
            result.push_back(name);
        }
        return result;
    }

    std::vector<Descriptor> descriptors(const json& root, const Pointer& at, double low) {
        std::vector<Descriptor> result;
        const json* v = objectField(root, at);
        if (v == nullptr) return result;
        for (const auto& [key, value] : v->items()) { // in the order of the names
            if (!contains(kDescriptors, key)) {
                fail(at / key, "unknown descriptor");
            } else if (const auto x = numberField(root, at / key, low, 1.0)) {
                result.push_back({key, *x});
            }
        }
        return result;
    }

    std::optional<std::uint32_t> hardLimits(const json& root) {
        const Pointer at("/hard_limits");
        const json* v = objectField(root, at);
        if (v == nullptr) return std::nullopt;
        onlyFields(*v, at, std::array<std::string_view, 2>{"max_simultaneous_hazards", "requires_dash"});
        if (const json* dash = find(root, at / "requires_dash")) {
            if (!dash->is_boolean() || dash->get<bool>()) fail(at / "requires_dash", "must be false in M3");
        }
        return unsignedField(root, at / "max_simultaneous_hazards", 1,
                             static_cast<std::uint32_t>(core::kMaxPlannedDiscs + core::kMaxPlannedExtended));
    }

    void transforms(const json& root, PatternDefinition& d, std::optional<PatternFamily> family) {
        const Pointer at("/transforms");
        const json* v = arrayField(root, at);
        if (v == nullptr) return;
        for (std::size_t i = 0; i < v->size(); ++i) {
            if (!(*v)[i].is_object()) {
                fail(at / i, "must be an object");
                continue;
            }
            onlyFields((*v)[i], at / i, std::array<std::string_view, 2>{"kind", "descriptors"});
            TransformRule rule;
            const auto deltaAt = at / i / "descriptors";
            rule.descriptorDeltas = descriptors(root, deltaAt, -1.0);
            for (const Descriptor& delta : rule.descriptorDeltas) {
                if (!root.contains(Pointer("/descriptors") / delta.name)) fail(deltaAt / delta.name, "the pattern does not declare this descriptor");
            }
            const std::string kind = stringField(root, at / i / "kind");
            if (kind.empty()) continue;
            const auto name = std::find(kTransformNames.begin(), kTransformNames.end(), kind);
            if (name == kTransformNames.end()) {
                fail(at / i / "kind", "unknown transform '" + kind + "'");
                continue;
            }
            rule.kind = static_cast<TransformKind>(name - kTransformNames.begin());
            if (std::any_of(d.transforms.begin(), d.transforms.end(),
                            [&](const TransformRule& r) { return r.kind == rule.kind; })) {
                fail(at / i / "kind", "'" + kind + "' is repeated");
                continue;
            }
            if (family && !familySpec(*family).accepts(rule.kind)) {
                fail(at / i / "kind", "this family does not accept '" + kind + "'");
                continue;
            }
            d.transforms.push_back(std::move(rule));
        }
        std::sort(d.transforms.begin(), d.transforms.end(),
                  [](const TransformRule& a, const TransformRule& b) { return a.kind < b.kind; });
    }

    void parameters(const json& root, PatternDefinition& d, std::optional<PatternFamily> family) {
        const Pointer at("/parameters");
        const json* v = objectField(root, at);
        if (v == nullptr || !family) return;
        const auto specs = familySpec(*family).parameters;
        for (const auto& [key, value] : v->items()) {
            if (!isParameter(specs, key)) fail(at / key, "this family has no such parameter");
        }
        for (const ParameterSpec& spec : specs) { // sorted by name
            const Pointer here = at / std::string(spec.name);
            const json* range = objectField(root, here);
            if (range == nullptr) continue;
            onlyFields(*range, here, std::array<std::string_view, 3>{"min", "max", "steps"});
            const auto low = numberField(root, here / "min", spec.lowest, spec.highest);
            const auto high = numberField(root, here / "max", spec.lowest, spec.highest);
            const auto steps = unsignedField(root, here / "steps", 0, kMaxSteps);
            if (!low || !high || !steps) continue;
            if (*low > *high || (*steps == 0) != (*low == *high)) {
                fail(here, "min < max with steps of 1 or more, or min = max with 0 steps");
                continue;
            }
            const ParameterRange r{std::string(spec.name), *low, *high, *steps};
            if (spec.integer) {
                bool whole = true;
                for (std::uint32_t k = 0; k <= *steps; ++k) whole = whole && r.valueAt(k) == std::floor(r.valueAt(k));
                if (!whole) fail(here, "every step must be an integer");
            }
            d.parameters.push_back(r);
        }
    }

    void safeBaseline(const json& root, PatternDefinition& d, std::optional<PatternFamily> family) {
        const Pointer at("/safe_baseline");
        const json* v = objectField(root, at);
        if (v == nullptr || !family) return;
        const auto specs = familySpec(*family).parameters;
        for (const auto& [key, value] : v->items()) {
            if (!isParameter(specs, key)) fail(at / key, "no such parameter");
        }
        for (const ParameterSpec& spec : specs) {
            const auto range = std::find_if(d.parameters.begin(), d.parameters.end(),
                                            [&spec](const ParameterRange& r) { return r.name == spec.name; });
            const std::uint32_t steps = range == d.parameters.end() ? kMaxSteps : range->steps;
            if (const auto k = unsignedField(root, at / std::string(spec.name), 0, steps)) d.safeBaseline.push_back(*k);
        }
    }

    // What a definition sound field by field must still satisfy as a whole.
    void whole(PatternDefinition& d, std::uint32_t maxHazards) {
        const Pointer parametersAt("/parameters");
        const auto problems = familyProblems(d);
        for (const FamilyProblem& p : problems) fail(parametersAt / p.field, p.reason);
        d.cost = patternCost(d);
        if (d.cost.discs > core::kMaxPlannedDiscs || d.cost.extended > core::kMaxPlannedExtended) {
            fail(parametersAt, "up to " + std::to_string(d.cost.discs) + " discs and " +
                                   std::to_string(d.cost.extended) + " other threats, over the limits of the plan");
        } else if (d.cost.discs + d.cost.extended > maxHazards) {
            fail(Pointer("/hard_limits/max_simultaneous_hazards"),
                 "the parameters reach " + std::to_string(d.cost.discs + d.cost.extended));
        }
        // A wrong figure would only be reported twice.
        if (!problems.empty()) return;
        const core::PhraseMusicContext music = referencePhrase();
        const GenerationContext context{.music = music, .slot = 0, .anchorSixteenth = 0, .endSixteenth = 32,
                                        .lastEndFrame = UINT64_MAX, .firstEventId = 0};
        PatternBuffer buffer;
        const GenerateResult result =
            familySpec(d.family).generate(d, {.steps = d.safeBaseline}, context, buffer);
        if (result != GenerateResult::Ok) {
            fail(Pointer("/safe_baseline"), "does not build in two bars of 4/4: " + std::string(toString(result)));
        }
    }

    const PatternSource& source_;
    std::vector<CatalogError>& errors_;
};

// Order dependent 64-bit hash of the contents.
class Fingerprint {
public:
    void add(std::uint64_t v) noexcept { hash_ = core::stableMix3(hash_, ++count_, v); }
    void add(double v) noexcept { add(std::bit_cast<std::uint64_t>(v == 0.0 ? 0.0 : v)); } // -0 counts as 0
    void add(std::string_view s) noexcept {
        add(static_cast<std::uint64_t>(s.size()));
        std::uint64_t word = 0;
        for (std::size_t i = 0; i < s.size(); ++i) {
            word |= static_cast<std::uint64_t>(static_cast<unsigned char>(s[i])) << (8 * (i % 8));
            if (i % 8 == 7 || i + 1 == s.size()) {
                add(word);
                word = 0;
            }
        }
    }
    template <class Range>
    void addSize(const Range& range) noexcept {
        add(static_cast<std::uint64_t>(range.size()));
    }
    [[nodiscard]] std::uint64_t value() const noexcept { return hash_; }

private:
    std::uint64_t hash_{0};
    std::uint64_t count_{0};
};

std::uint64_t fingerprintOf(const std::vector<PatternDefinition>& patterns) noexcept {
    Fingerprint f;
    const auto addDescriptors = [&f](const std::vector<Descriptor>& list) {
        f.addSize(list);
        for (const Descriptor& d : list) {
            f.add(std::string_view(d.name));
            f.add(d.value);
        }
    };
    const auto addNames = [&f](const std::vector<std::string>& list) {
        f.addSize(list);
        for (const std::string& s : list) f.add(std::string_view(s));
    };
    f.add(std::uint64_t{kPatternSchemaVersion});
    f.addSize(patterns);
    for (const PatternDefinition& p : patterns) {
        f.add(std::string_view(p.id));
        f.add(static_cast<std::uint64_t>(p.family));
        addNames(p.roles);
        addNames(p.archetypes);
        f.add(std::uint64_t{p.durationSixteenths});
        f.add(std::uint64_t{p.telegraphSixteenths});
        f.addSize(p.parameters);
        for (const ParameterRange& r : p.parameters) {
            f.add(std::string_view(r.name));
            f.add(r.min);
            f.add(r.max);
            f.add(std::uint64_t{r.steps});
        }
        f.addSize(p.safeBaseline);
        for (const std::uint32_t k : p.safeBaseline) f.add(std::uint64_t{k});
        f.addSize(p.transforms);
        for (const TransformRule& t : p.transforms) {
            f.add(static_cast<std::uint64_t>(t.kind));
            addDescriptors(t.descriptorDeltas);
        }
        addDescriptors(p.descriptors);
        f.add(std::uint64_t{p.cost.discs});
        f.add(std::uint64_t{p.cost.extended});
        f.add(static_cast<std::uint64_t>(p.requiresDash));
    }
    return f.value();
}

std::string nameOf(const std::filesystem::path& path) {
    const auto utf8 = path.filename().u8string();
    return {utf8.begin(), utf8.end()};
}

} // namespace

const PatternDefinition* PatternCatalog::find(std::string_view id) const noexcept {
    const auto it = std::find_if(patterns.begin(), patterns.end(), [id](const PatternDefinition& p) { return p.id == id; });
    return it == patterns.end() ? nullptr : &*it;
}

CatalogLoadResult parsePatternCatalog(const std::vector<PatternSource>& sources) {
    CatalogLoadResult result;
    std::vector<const PatternSource*> ordered; // the result does not depend on the order of the files
    for (const PatternSource& s : sources) ordered.push_back(&s);
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const PatternSource* a, const PatternSource* b) { return a->file < b->file; });
    if (ordered.empty()) result.errors.push_back({"", "", "no pattern file"});

    std::vector<std::pair<std::string, std::string>> owners; // id, file
    for (const PatternSource* s : ordered) {
        auto definition = FileChecker(*s, result.errors).read();
        if (!definition) continue;
        const auto owner = std::find_if(owners.begin(), owners.end(), [&](const auto& o) { return o.first == definition->id; });
        if (owner != owners.end()) {
            result.errors.push_back({s->file, "/id", "'" + definition->id + "' is already in " + owner->second});
            continue;
        }
        owners.emplace_back(definition->id, s->file);
        result.catalog.patterns.push_back(std::move(*definition));
    }
    if (!result.ok()) {
        result.catalog = {};
        return result;
    }
    std::sort(result.catalog.patterns.begin(), result.catalog.patterns.end(),
              [](const PatternDefinition& a, const PatternDefinition& b) { return a.id < b.id; });
    result.catalog.fingerprint = fingerprintOf(result.catalog.patterns);
    return result;
}

CatalogLoadResult loadPatternCatalog(const std::filesystem::path& directory) {
    std::vector<PatternSource> sources;
    std::vector<CatalogError> unreadable;
    std::error_code error;
    std::filesystem::directory_iterator it(directory, error);
    for (const std::filesystem::directory_iterator end; !error && it != end; it.increment(error)) {
        if (it->path().extension() != ".json") continue;
        std::ifstream in(it->path(), std::ios::binary);
        std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        if (!in) {
            unreadable.push_back({nameOf(it->path()), "", "cannot be read"});
            continue;
        }
        sources.push_back({nameOf(it->path()), std::move(text)});
    }
    if (error) return {.catalog = {}, .errors = {{nameOf(directory), "", "cannot read the folder: " + error.message()}}};

    auto result = sources.empty() && !unreadable.empty() ? CatalogLoadResult{} : parsePatternCatalog(sources);
    if (!unreadable.empty()) {
        result.catalog = {};
        result.errors.insert(result.errors.begin(), unreadable.begin(), unreadable.end());
    }
    return result;
}

} // namespace cymatica::generation
