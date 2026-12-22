#include <catch2/catch_test_macros.hpp>

#include "candidate_generator.h"
#include "hazard.h"
#include "level_form_m3.h"
#include "level_validator.h"
#include "pattern_catalog.h"
#include "plan_scheduler.h"
#include "random_key.h"
#include "sim_time.h"
#include "stable_random.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

// M3.3: CandidateGenerator & validateGeneratedLevel tests. Seeds strictly >= 100.
using namespace cymatica;
using namespace cymatica::generation;

namespace {

constexpr std::string_view kRadialTemplateSuffix = R"(,
  "generator": "radial_pulse",
  "roles": ["pressure"],
  "archetypes": ["synthetic", "organic"],
  "duration": 12,
  "telegraph": 7,
  "parameters": {
    "arms": { "min": 8, "max": 12, "steps": 2 },
    "cx": { "min": 0.3, "max": 0.7, "steps": 1 },
    "cy": { "min": 0.35, "max": 0.35, "steps": 0 },
    "radius": { "min": 0.0125, "max": 0.0125, "steps": 0 },
    "speed": { "min": 0.12, "max": 0.16, "steps": 2 },
    "turn": { "min": 0, "max": 0.5, "steps": 2 },
    "waves": { "min": 2, "max": 2, "steps": 0 }
  },
  "safe_baseline": { "arms": 0, "cx": 0, "cy": 0, "radius": 0, "speed": 0, "turn": 0, "waves": 0 },
  "transforms": [
    { "kind": "rotate_90", "descriptors": {} },
    { "kind": "mirror", "descriptors": {} },
    { "kind": "shift_sixteenths", "descriptors": {} }
  ],
  "hard_limits": { "max_simultaneous_hazards": 24, "requires_dash": false },
  "descriptors": { "curvature": 0.3, "density": 0.4, "rhythm_complexity": 0.2, "symmetry": 0.9 }
})";

std::string makeRadialJson(std::string_view id) {
    std::string out = R"({"schema_version": 1, "id": ")";
    out.append(id);
    out.append("\"");
    out.append(kRadialTemplateSuffix);
    return out;
}

std::string makeCrossfireJson(std::string_view id) {
    return std::string(R"({"schema_version": 1, "id": ")") + std::string(id) + R"(",
  "generator": "cartesian_crossfire",
  "roles": ["pressure", "rhythmic_precision"],
  "archetypes": ["synthetic"],
  "duration": 28,
  "telegraph": 6,
  "parameters": {
    "lanes": { "min": 5, "max": 7, "steps": 2 },
    "offset": { "min": 0, "max": 0.5, "steps": 2 },
    "radius": { "min": 0.0125, "max": 0.0125, "steps": 0 },
    "speed": { "min": 0.3, "max": 0.45, "steps": 3 },
    "waves": { "min": 5, "max": 7, "steps": 2 }
  },
  "safe_baseline": { "lanes": 0, "offset": 0, "radius": 0, "speed": 0, "waves": 0 },
  "transforms": [
    { "kind": "rotate_90", "descriptors": {} },
    { "kind": "mirror", "descriptors": {} },
    { "kind": "shift_sixteenths", "descriptors": {} }
  ],
  "hard_limits": { "max_simultaneous_hazards": 49, "requires_dash": false },
  "descriptors": { "curvature": 0, "density": 0.6, "rhythm_complexity": 0.6, "symmetry": 0.9 }
})";
}

std::string makeRingJson(std::string_view id) {
    return std::string(R"({"schema_version": 1, "id": ")") + std::string(id) + R"(",
  "generator": "expanding_ring",
  "roles": ["pressure", "rhythmic_precision"],
  "archetypes": ["synthetic", "organic"],
  "duration": 28,
  "telegraph": 6,
  "parameters": {
    "cx": { "min": 0.3, "max": 0.7, "steps": 2 },
    "cy": { "min": 0.3, "max": 0.7, "steps": 2 },
    "gap": { "min": 0.15, "max": 0.25, "steps": 1 },
    "gap_angle": { "min": 0, "max": 0.75, "steps": 3 },
    "speed": { "min": 0.25, "max": 0.35, "steps": 2 },
    "thickness": { "min": 0.025, "max": 0.025, "steps": 0 },
    "turn": { "min": -0.25, "max": 0.25, "steps": 2 },
    "waves": { "min": 3, "max": 4, "steps": 1 }
  },
  "safe_baseline": { "cx": 0, "cy": 0, "gap": 1, "gap_angle": 0, "speed": 0, "thickness": 0, "turn": 0, "waves": 0 },
  "transforms": [
    { "kind": "rotate_90", "descriptors": {} },
    { "kind": "mirror", "descriptors": {} },
    { "kind": "shift_sixteenths", "descriptors": {} },
    { "kind": "scale", "descriptors": {"density": -0.05} }
  ],
  "hard_limits": { "max_simultaneous_hazards": 4, "requires_dash": false },
  "descriptors": { "curvature": 1, "density": 0.3, "rhythm_complexity": 0.4, "symmetry": 0.6 }
})";
}

std::string makeArcJson(std::string_view id) {
    return std::string(R"({"schema_version": 1, "id": ")") + std::string(id) + R"(",
  "generator": "rotating_arc",
  "roles": ["pressure", "rhythmic_precision"],
  "archetypes": ["synthetic", "organic"],
  "duration": 27,
  "telegraph": 6,
  "parameters": {
    "angle": { "min": 0, "max": 0.12, "steps": 2 },
    "arms": { "min": 2, "max": 3, "steps": 1 },
    "drift": { "min": 0.1, "max": 0.16, "steps": 2 },
    "life": { "min": 14, "max": 18, "steps": 2 },
    "radius": { "min": 0.08, "max": 0.1, "steps": 1 },
    "span": { "min": 0.1, "max": 0.2, "steps": 1 },
    "spin": { "min": 0.1, "max": 0.2, "steps": 2 },
    "thickness": { "min": 0.03, "max": 0.03, "steps": 0 },
    "waves": { "min": 3, "max": 3, "steps": 0 }
  },
  "safe_baseline": { "angle": 0, "arms": 0, "drift": 0, "life": 0, "radius": 0, "span": 0, "spin": 0, "thickness": 0, "waves": 0 },
  "transforms": [
    { "kind": "rotate_90", "descriptors": {} },
    { "kind": "mirror", "descriptors": {} },
    { "kind": "shift_sixteenths", "descriptors": {} },
    { "kind": "scale", "descriptors": {"density": -0.05} }
  ],
  "hard_limits": { "max_simultaneous_hazards": 9, "requires_dash": false },
  "descriptors": { "curvature": 1, "density": 0.3, "rhythm_complexity": 0.3, "symmetry": 0.8 }
})";
}

std::string makeNodalJson(std::string_view id) {
    return std::string(R"({"schema_version": 1, "id": ")") + std::string(id) + R"(",
  "generator": "nodal_corridor",
  "roles": ["pressure", "rhythmic_precision"],
  "archetypes": ["synthetic", "organic"],
  "duration": 28,
  "telegraph": 6,
  "parameters": {
    "life": { "min": 8, "max": 12, "steps": 2 },
    "m": { "min": 4, "max": 6, "steps": 1 },
    "n": { "min": 2, "max": 2, "steps": 0 },
    "thickness": { "min": 0.025, "max": 0.03, "steps": 1 },
    "waves": { "min": 4, "max": 4, "steps": 0 }
  },
  "safe_baseline": { "life": 0, "m": 0, "n": 0, "thickness": 0, "waves": 0 },
  "transforms": [
    { "kind": "rotate_90", "descriptors": {} },
    { "kind": "mirror", "descriptors": {} },
    { "kind": "shift_sixteenths", "descriptors": {} }
  ],
  "hard_limits": { "max_simultaneous_hazards": 64, "requires_dash": false },
  "descriptors": { "curvature": 0.2, "density": 0.4, "rhythm_complexity": 0.5, "symmetry": 1 }
})";
}

PatternCatalog loadRealCatalog() {
    const std::filesystem::path dir = std::filesystem::path(CYMATICA_SOURCE_DIR) / "data" / "patterns";
    const CatalogLoadResult res = loadPatternCatalog(dir);
    REQUIRE(res.ok());
    REQUIRE(res.catalog.patterns.size() == 10U);
    return res.catalog;
}

std::uint64_t hashCombine(std::uint64_t h, std::uint64_t v) noexcept {
    return core::staffordMix13(h ^ (v + core::GOLDEN_RATIO_64));
}

std::uint64_t hashFloat(std::uint64_t h, float f) noexcept {
    std::uint32_t bits = 0;
    static_assert(sizeof(bits) == sizeof(f));
    std::copy_n(reinterpret_cast<const std::uint8_t*>(&f), sizeof(f), reinterpret_cast<std::uint8_t*>(&bits));
    return hashCombine(h, static_cast<std::uint64_t>(bits));
}

std::uint64_t hashString(std::uint64_t h, std::string_view s) noexcept {
    h = hashCombine(h, static_cast<std::uint64_t>(s.size()));
    for (const char ch : s) {
        h = hashCombine(h, static_cast<std::uint64_t>(static_cast<unsigned char>(ch)));
    }
    return h;
}

std::uint64_t hashPlan(std::span<const SlotDecision> decisions, std::span<const core::PlannedHazard> hazards) noexcept {
    std::uint64_t h = 0x243f6a8885a308d3ULL;
    h = hashCombine(h, static_cast<std::uint64_t>(decisions.size()));
    for (const SlotDecision& d : decisions) {
        h = hashCombine(h, d.decisionId);
        h = hashCombine(h, d.globalPhraseIndex);
        h = hashCombine(h, d.slot);
        h = hashCombine(h, static_cast<std::uint64_t>(d.pause));
        h = hashCombine(h, static_cast<std::uint64_t>(d.family));
        h = hashString(h, d.patternId);
        h = hashCombine(h, d.candidateIndex);
        h = hashCombine(h, static_cast<std::uint64_t>(static_cast<std::uint32_t>(d.score)));
        h = hashCombine(h, d.candidatesBuilt);
        h = hashCombine(h, d.candidatesValid);
        h = hashCombine(h, static_cast<std::uint64_t>(d.antiRepeatRelaxed));
        h = hashCombine(h, static_cast<std::uint64_t>(d.themeRecalled));
        h = hashCombine(h, static_cast<std::uint64_t>(d.recallSkipped));
    }
    h = hashCombine(h, static_cast<std::uint64_t>(hazards.size()));
    for (const core::PlannedHazard& hz : hazards) {
        h = hashCombine(h, hz.eventId);
        h = hashCombine(h, hz.timing.telegraphFrame());
        h = hashCombine(h, hz.timing.activationFrame());
        h = hashCombine(h, hz.timing.endFrame());
        h = hashCombine(h, static_cast<std::uint64_t>(hz.body.shape));
        h = hashFloat(h, hz.body.radius);
        h = hashFloat(h, hz.body.halfLength);
        h = hashFloat(h, hz.body.halfThickness);
        h = hashFloat(h, hz.body.halfSpan);
        h = hashFloat(h, hz.motion.x);
        h = hashFloat(h, hz.motion.y);
        h = hashFloat(h, hz.motion.angle);
        h = hashFloat(h, hz.motion.velocityX);
        h = hashFloat(h, hz.motion.velocityY);
        h = hashFloat(h, hz.motion.angularVelocity);
        h = hashFloat(h, hz.motion.radialVelocity);
    }
    return h;
}

std::string getEnvVar(const char* name) {
#ifdef _WIN32
    char* buf = nullptr;
    std::size_t len = 0;
    if (_dupenv_s(&buf, &len, name) == 0 && buf != nullptr) {
        std::string val(buf);
        std::free(buf);
        return val;
    }
    return {};
#else
    const char* val = std::getenv(name);
    return val != nullptr ? std::string(val) : std::string{};
#endif
}

struct GeneratedLevelRun {
    audio::LevelFormM3Profile profile{};
    audio::LevelFormM3PlanResult audioPlan{};
    std::vector<SlotDecision> decisions;
    std::vector<core::PlannedHazard> hazards;
    std::vector<core::OccupancyInterval> allOccupancy;
    std::vector<std::uint32_t> pauseSlotIndices;
    std::uint64_t fingerprint{0};
    LevelValidityReport validity{};
    std::uint32_t antiRepeatRelaxedCount{0};
    std::uint32_t recallSkippedCount{0};
    std::uint32_t noCandidateCount{0};
    std::uint32_t themeRecalledCount{0};
    bool hasOpeningA{false};
    bool hasOpeningB{false};
    PatternFamily openingAFamily{PatternFamily::RadialPulse};
    PatternFamily openingBFamily{PatternFamily::RadialPulse};
    std::vector<core::PlannedHazard> introHazards;
};

GeneratedLevelRun runLevel(std::uint64_t seed, const PatternCatalog& catalog, MappingMode mapping,
                           const audio::LevelFormM3PlanResult* existingPlan = nullptr) {
    GeneratedLevelRun res{};
    if (existingPlan != nullptr) {
        res.profile = existingPlan->profile;
        res.audioPlan = *existingPlan;
    } else {
        res.profile = audio::drawLevelFormM3Profile(seed);
        res.audioPlan = audio::planLevelFormM3(seed, res.profile);
    }
    REQUIRE(res.audioPlan.valid);

    const GeneratorConfig cfg{
        .runSeed = seed,
        .policy = core::GAMEPLAY_POLICY_VERSION_ID,
        .mapping = mapping,
        .endOfFormFrame = res.audioPlan.sectionBoundariesFrames.endOfFormFrame,
        .totalSlots = 20U,
    };
    CandidateGenerator gen(catalog, cfg);
    gameplay::PlanScheduler scheduler;
    PatternBuffer buf;

    std::uint64_t nextPatternInstanceId = 1ULL;
    std::uint32_t globalSlot = 0U;
    for (std::size_t p = 0; p < audio::kLevelFormM3PhraseCount; ++p) {
        const core::PhraseMusicContext& ctx = res.audioPlan.contexts[p];
        REQUIRE(ctx.slotCount == 2U);
        for (std::uint32_t s = 0U; s < ctx.slotCount; ++s, ++globalSlot) {
            const SlotDecision d = gen.generateSlot(ctx, s, scheduler.occupancy(), buf);
            res.decisions.push_back(d);

            if (d.antiRepeatRelaxed) ++res.antiRepeatRelaxedCount;
            if (d.recallSkipped) ++res.recallSkippedCount;
            if (d.pause == PauseReason::NoCandidate) ++res.noCandidateCount;
            if (d.themeRecalled) ++res.themeRecalledCount;

            if (d.pause == PauseReason::None) {
                REQUIRE_FALSE(buf.overflowed());
                REQUIRE_FALSE(buf.hazards().empty());
                const gameplay::StageResult stageRes = scheduler.stagePattern(nextPatternInstanceId++, buf.hazards());
                CHECK(stageRes == gameplay::StageResult::Staged);
                for (const core::PlannedHazard& h : buf.hazards()) {
                    res.hazards.push_back(h);
                    res.allOccupancy.push_back(core::OccupancyInterval{
                        .telegraphTick = h.timing.telegraphTick(),
                        .endTick = h.timing.endTick(),
                        .pool = core::poolOf(h.body.shape),
                    });
                }
                if (p == 0U && s == 0U) {
                    res.hasOpeningA = true;
                    res.openingAFamily = d.family;
                    res.introHazards.assign(buf.hazards().begin(), buf.hazards().end());
                }
                if (p == 3U && s == 0U) {
                    res.hasOpeningB = true;
                    res.openingBFamily = d.family;
                }
            } else {
                CHECK(buf.hazards().empty());
                res.pauseSlotIndices.push_back(globalSlot);
            }
        }
    }

    const std::uint64_t totalTicks = core::frameToTick(res.audioPlan.sectionBoundariesFrames.endOfFormFrame);
    res.validity = validateGeneratedLevel(res.decisions, res.allOccupancy, totalTicks, 0U);
    res.fingerprint = hashPlan(res.decisions, res.hazards);
    return res;
}

// Synthetic 4/4 phrase context at 120 BPM (6000 frames per sixteenth, 16 sixteenths/bar).
core::PhraseMusicContext makeSyntheticContext(std::uint32_t sectionIndex, std::uint32_t phraseIndex,
                                              std::uint32_t globalPhraseIndex, std::uint32_t startBar,
                                              bool withLead = true) {
    constexpr std::uint64_t kStepFrames = 6'000ULL;
    const std::uint64_t baseFrame = static_cast<std::uint64_t>(startBar) * 16ULL * kStepFrames;

    core::PhraseMusicContext ctx{};
    ctx.sectionIndex = sectionIndex;
    ctx.phraseIndex = phraseIndex;
    ctx.globalPhraseIndex = globalPhraseIndex;
    ctx.startBar = startBar;
    ctx.barCount = core::kPhraseBars;
    ctx.slotCount = 2U;
    ctx.barsPerSlot = 2U;
    ctx.leadSixteenthCount = withLead ? static_cast<std::uint32_t>(core::kLeadSixteenths) : 0U;
    ctx.phraseSixteenthCount = 64U;
    ctx.sixteenthsPerBar = {16U, 16U, 16U, 16U};
    ctx.startFrame = baseFrame;
    ctx.endFrame = baseFrame + 64ULL * kStepFrames;
    for (std::size_t b = 0; b <= core::kPhraseBars; ++b) {
        ctx.barStartFrames[b] = baseFrame + static_cast<std::uint64_t>(b) * 16ULL * kStepFrames;
    }
    const std::size_t startIdx = core::kLeadSixteenths - ctx.leadSixteenthCount;
    const std::size_t endIdx = core::kLeadSixteenths + ctx.phraseSixteenthCount;
    for (std::size_t idx = startIdx; idx <= endIdx; ++idx) {
        const std::int64_t rel = static_cast<std::int64_t>(idx) - static_cast<std::int64_t>(core::kLeadSixteenths);
        ctx.gridSixteenthFrames[idx] =
            static_cast<std::uint64_t>(static_cast<std::int64_t>(baseFrame) + rel * static_cast<std::int64_t>(kStepFrames));
    }
    ctx.targetTensionMilli = 500;
    return ctx;
}

void setRoleOnsets(core::PhraseMusicContext& ctx, std::uint32_t slot, std::uint16_t pulso, std::uint16_t corpo,
                   std::uint16_t trama, std::uint16_t vettore) {
    ctx.slotRoleOnsetCount[slot] = {pulso, corpo, trama, vettore};
    ctx.slotTotalOnsets[slot] = static_cast<std::uint16_t>(pulso + corpo + trama + vettore);
    const std::size_t b0 = static_cast<std::size_t>(slot) * 2U;
    const std::array<std::uint16_t, 4> counts{pulso, corpo, trama, vettore};
    for (std::size_t r = 0; r < core::kMusicRoleCount; ++r) {
        if (counts[r] > 0U) {
            ctx.sixteenthOnsetMask[r][b0] = 0x00010001U & 0x0000FFFFU; // bit 0 downbeat
            ctx.sixteenthOnsetMask[r][b0] |= 0x00000101U;              // beats 0 and 2
            ctx.sixteenthOnsetMask[r][b0 + 1U] = 0x00000101U;
        }
    }
}

std::string_view familyShortName(PatternFamily f) noexcept {
    switch (f) {
    case PatternFamily::RadialPulse: return "RadialPulse";
    case PatternFamily::CartesianCrossfire: return "CartesianCrossfire";
    case PatternFamily::ExpandingRing: return "ExpandingRing";
    case PatternFamily::RotatingArc: return "RotatingArc";
    case PatternFamily::NodalCorridor: return "NodalCorridor";
    }
    return "Unknown";
}

} // namespace

TEST_CASE("NT-15 & NT-20: 100 seeds (100..199) produce 100 distinct valid levels with 0 walls", "[generator]") {
    const PatternCatalog catalog = loadRealCatalog();

    std::set<std::uint64_t> uniqueHashes;
    std::uint32_t validCount = 0U;
    std::uint32_t totalActiveSlots = 0U;
    std::uint32_t totalPauseSlots = 0U;
    std::uint32_t totalAntiRepeatRelaxed = 0U;
    std::uint32_t totalRecallSkipped = 0U;
    std::uint32_t totalNoCandidate = 0U;
    std::uint32_t totalThemeRecalled = 0U;

    const bool dumpCsv = (getEnvVar("CYMATICA_DUMP_NT15") == "1");
    std::ofstream csv;
    if (dumpCsv) {
        std::string csvPath = getEnvVar("CYMATICA_NT15_CSV");
        if (csvPath.empty()) csvPath = "nt15_seeds.csv";
        csv.open(csvPath, std::ios::out | std::ios::trunc);
        REQUIRE(csv.is_open());
        csv << "seed,profileIndex,durationSec,distinctFamilies,coveragePct,pauses,"
               "antiRepeatRelaxed,recallSkipped,noCandidate,themeRecalled,openingA,openingB,valid,aPrimePulsoRest\n";
    }

    for (std::uint64_t seed = 100ULL; seed <= 199ULL; ++seed) {
        CAPTURE(seed);
        const GeneratedLevelRun run = runLevel(seed, catalog, MappingMode::Structural);

        // Exact 20 slots per level
        REQUIRE(run.decisions.size() == 20U);

        // Unique plan fingerprint across all 100 seeds
        uniqueHashes.insert(run.fingerprint);

        // D-M3-10 validity & NT-20 (0 walls)
        CHECK(run.validity.valid);
        CHECK(run.validity.wallCount == 0U);
        CHECK(run.validity.distinctFamilies >= kMinValidLevelFamilies);
        CHECK(run.validity.coverageRatio >= 0.60);
        if (run.validity.valid) ++validCount;

        // Intro slot (global slot 0): activation >= 28'800 frames, telegraph >= 0 and >= 28'800 lead
        REQUIRE(run.decisions[0].pause == PauseReason::None);
        REQUIRE_FALSE(run.introHazards.empty());
        for (const core::PlannedHazard& h : run.introHazards) {
            CHECK(h.timing.activationFrame() >= core::kMinTelegraphFrames);
            CHECK(h.timing.activationFrame() > h.timing.telegraphFrame());
            CHECK(h.timing.activationFrame() - h.timing.telegraphFrame() >= core::kMinTelegraphFrames);
        }

        // B opening (phrase 3, slot 0) always differs from A opening (phrase 0, slot 0)
        REQUIRE(run.hasOpeningA);
        REQUIRE(run.hasOpeningB);
        CHECK(run.openingAFamily != run.openingBFamily);

        // Exact pauses
        const std::vector<std::uint32_t> expectedPauses =
            run.profile.aPrimePulsoRest ? std::vector<std::uint32_t>{7U, 17U, 19U}
                                        : std::vector<std::uint32_t>{7U, 15U, 19U};
        CHECK(run.pauseSlotIndices == expectedPauses);

        // Zero families chosen whose lead role is silent
        std::size_t idx = 0U;
        for (std::size_t p = 0; p < audio::kLevelFormM3PhraseCount; ++p) {
            const core::PhraseMusicContext& ctx = run.audioPlan.contexts[p];
            for (std::uint32_t s = 0U; s < ctx.slotCount; ++s, ++idx) {
                const SlotDecision& d = run.decisions[idx];
                if (d.pause == PauseReason::None) {
                    const std::size_t lead = kLeadRole[static_cast<std::size_t>(d.family)];
                    CHECK(ctx.slotRoleOnsetCount[s][lead] > 0U);
                }
            }
        }

        totalActiveSlots += run.validity.activeSlots;
        totalPauseSlots += run.validity.pauseSlots;
        totalAntiRepeatRelaxed += run.antiRepeatRelaxedCount;
        totalRecallSkipped += run.recallSkippedCount;
        totalNoCandidate += run.noCandidateCount;
        totalThemeRecalled += run.themeRecalledCount;

        if (dumpCsv) {
            std::ostringstream pauseStr;
            pauseStr << "{";
            for (std::size_t i = 0; i < run.pauseSlotIndices.size(); ++i) {
                if (i > 0U) pauseStr << ";";
                pauseStr << run.pauseSlotIndices[i];
            }
            pauseStr << "}";
            csv << seed << "," << audio::levelFormM3ProfileIndex(run.profile) << ","
                << std::fixed << std::setprecision(2) << run.audioPlan.durationSeconds << ","
                << run.validity.distinctFamilies << ","
                << std::fixed << std::setprecision(2) << (run.validity.coverageRatio * 100.0) << ","
                << pauseStr.str() << ","
                << run.antiRepeatRelaxedCount << ","
                << run.recallSkippedCount << ","
                << run.noCandidateCount << ","
                << run.themeRecalledCount << ","
                << familyShortName(run.openingAFamily) << ","
                << familyShortName(run.openingBFamily) << ","
                << (run.validity.valid ? "OK" : "FAIL") << ","
                << (run.profile.aPrimePulsoRest ? "1" : "0") << "\n";
        }
    }

    if (dumpCsv) {
        csv.close();
    }

    CHECK(uniqueHashes.size() == 100U);
    CHECK(validCount == 100U);
    CHECK(totalNoCandidate == 0U);

    INFO("NT-15 aggregate: active=" << totalActiveSlots << " pauses=" << totalPauseSlots
         << " antiRepeatRelaxed=" << totalAntiRepeatRelaxed
         << " recallSkipped=" << totalRecallSkipped
         << " noCandidate=" << totalNoCandidate
         << " themeRecalled=" << totalThemeRecalled);
}

TEST_CASE("D-M3-10 & NT-20: validateGeneratedLevel rejects empty, too few families, low coverage, and walls",
          "[generator]") {
    const auto makeActive = [](PatternFamily f) {
        SlotDecision d{};
        d.pause = PauseReason::None;
        d.family = f;
        return d;
    };

    const std::array<SlotDecision, 3> threeFamilies{
        makeActive(PatternFamily::RadialPulse),
        makeActive(PatternFamily::CartesianCrossfire),
        makeActive(PatternFamily::ExpandingRing),
    };
    const std::array<core::OccupancyInterval, 1> fullCoverage{
        core::OccupancyInterval{.telegraphTick = 0ULL, .endTick = 1000ULL, .pool = core::HazardPoolKind::Disc},
    };

    SECTION("Valid baseline") {
        const auto r = validateGeneratedLevel(threeFamilies, fullCoverage, 1000ULL, 0U);
        CHECK(r.valid);
        CHECK(r.error == LevelValidityError::Ok);
        CHECK(r.distinctFamilies == 3U);
        CHECK(r.coveredTicks == 1000ULL);
    }

    SECTION("TooFewFamilies (< 3)") {
        const std::array<SlotDecision, 3> twoFamilies{
            makeActive(PatternFamily::RadialPulse),
            makeActive(PatternFamily::RadialPulse),
            makeActive(PatternFamily::ExpandingRing),
        };
        const auto r = validateGeneratedLevel(twoFamilies, fullCoverage, 1000ULL, 0U);
        CHECK_FALSE(r.valid);
        CHECK(r.hasTooFewFamilies);
        CHECK(r.error == LevelValidityError::TooFewFamilies);
        CHECK(r.summary.rfind("InvalidGeneratedLevel: ", 0) == 0);
    }

    SECTION("CoverageBelowThreshold (< 60%) and exact 60% boundary") {
        const std::array<core::OccupancyInterval, 1> cov599{
            core::OccupancyInterval{.telegraphTick = 0ULL, .endTick = 599ULL, .pool = core::HazardPoolKind::Disc},
        };
        const auto rFail = validateGeneratedLevel(threeFamilies, cov599, 1000ULL, 0U);
        CHECK_FALSE(rFail.valid);
        CHECK(rFail.hasLowCoverage);
        CHECK(rFail.error == LevelValidityError::CoverageBelowThreshold);
        CHECK(rFail.summary.rfind("InvalidGeneratedLevel: ", 0) == 0);

        const std::array<core::OccupancyInterval, 2> cov600{
            core::OccupancyInterval{.telegraphTick = 0ULL, .endTick = 400ULL, .pool = core::HazardPoolKind::Disc},
            core::OccupancyInterval{.telegraphTick = 300ULL, .endTick = 600ULL, .pool = core::HazardPoolKind::Extended},
        };
        const auto rPass = validateGeneratedLevel(threeFamilies, cov600, 1000ULL, 0U);
        CHECK(rPass.valid);
        CHECK(rPass.coveredTicks == 600ULL);
    }

    SECTION("WallsNotAllowedInM3 (wallCount > 0)") {
        const auto r = validateGeneratedLevel(threeFamilies, fullCoverage, 1000ULL, 1U);
        CHECK_FALSE(r.valid);
        CHECK(r.hasWalls);
        CHECK(r.error == LevelValidityError::WallsNotAllowedInM3);
        CHECK(r.summary.rfind("InvalidGeneratedLevel: ", 0) == 0);
    }

    SECTION("EmptyLevel (totalTicks == 0)") {
        const auto r = validateGeneratedLevel(threeFamilies, fullCoverage, 0ULL, 0U);
        CHECK_FALSE(r.valid);
        CHECK(r.error == LevelValidityError::EmptyLevel);
        CHECK(r.summary.rfind("InvalidGeneratedLevel: ", 0) == 0);
    }
}

TEST_CASE("Round-robin covers all 5 families before repeating even when 18 RadialPulse IDs come first",
          "[generator]") {
    std::vector<PatternSource> sources;
    sources.reserve(22U);
    for (int i = 0; i < 18; ++i) {
        std::ostringstream id;
        id << "a" << std::setw(2) << std::setfill('0') << i << ".radial";
        sources.push_back(PatternSource{id.str() + ".json", makeRadialJson(id.str())});
    }
    sources.push_back(PatternSource{"z.arc.json", makeArcJson("z.arc")});
    sources.push_back(PatternSource{"z.cross.json", makeCrossfireJson("z.cross")});
    sources.push_back(PatternSource{"z.nodal.json", makeNodalJson("z.nodal")});
    sources.push_back(PatternSource{"z.ring.json", makeRingJson("z.ring")});

    const CatalogLoadResult loaded = parsePatternCatalog(sources);
    REQUIRE(loaded.ok());
    REQUIRE(loaded.catalog.patterns.size() == 22U);

    // Every family is eligible (all 4 role onsets > 0). In canonical enum order:
    // cand 0 = RadialPulse, 1 = CartesianCrossfire, 2 = ExpandingRing, 3 = RotatingArc, 4 = NodalCorridor.
    const auto runSingleSlot = [&](std::uint64_t seed, core::PhraseMusicContext ctx) {
        const GeneratorConfig cfg{
            .runSeed = seed,
            .policy = core::GAMEPLAY_POLICY_VERSION_ID,
            .mapping = MappingMode::Structural,
            .endOfFormFrame = ctx.endFrame + 48'000ULL * 4ULL,
            .totalSlots = 20U,
        };
        CandidateGenerator gen(loaded.catalog, cfg);
        PatternBuffer buf;
        const SlotDecision d = gen.generateSlot(ctx, 1U, {}, buf);
        REQUIRE(d.pause == PauseReason::None);
        CHECK(d.candidatesBuilt == kMaxPatternCandidatesPerSlot);
        return d;
    };

    // High Corpo + open pad + chord changes, minimal others -> NodalCorridor wins at candidateIndex % 5 == 4
    {
        auto ctx = makeSyntheticContext(0U, 1U, 1U, 4U, true);
        setRoleOnsets(ctx, 1U, 1U, 4U, 1U, 1U);
        ctx.slotChordChanges[1] = 2U;
        ctx.slotHasOpenPad[1] = true;
        ctx.slotBassOnsetCount[1] = 6U;
        const SlotDecision d = runSingleSlot(105ULL, ctx);
        CHECK(d.family == PatternFamily::NodalCorridor);
        CHECK(d.patternId == "z.nodal");
        CHECK((d.candidateIndex % kPatternFamilyCount) == static_cast<std::size_t>(PatternFamily::NodalCorridor));
    }

    // High Trama -> CartesianCrossfire wins at candidateIndex % 5 == 1
    {
        auto ctx = makeSyntheticContext(0U, 1U, 1U, 4U, true);
        setRoleOnsets(ctx, 1U, 1U, 1U, 14U, 1U);
        const SlotDecision d = runSingleSlot(105ULL, ctx);
        CHECK(d.family == PatternFamily::CartesianCrossfire);
        CHECK(d.patternId == "z.cross");
        CHECK((d.candidateIndex % kPatternFamilyCount) == static_cast<std::size_t>(PatternFamily::CartesianCrossfire));
    }

    // High Vettore + wide pitch span -> RotatingArc wins at candidateIndex % 5 == 3
    {
        auto ctx = makeSyntheticContext(0U, 1U, 1U, 4U, true);
        setRoleOnsets(ctx, 1U, 1U, 1U, 1U, 8U);
        ctx.slotPitchSpanSemitones[1][3] = 12U;
        const SlotDecision d = runSingleSlot(105ULL, ctx);
        CHECK(d.family == PatternFamily::RotatingArc);
        CHECK(d.patternId == "z.arc");
        CHECK((d.candidateIndex % kPatternFamilyCount) == static_cast<std::size_t>(PatternFamily::RotatingArc));
    }

    // High Pulso + Ritorno -> ExpandingRing wins at candidateIndex % 5 == 2
    {
        auto ctx = makeSyntheticContext(0U, 1U, 1U, 4U, true);
        setRoleOnsets(ctx, 1U, 8U, 1U, 1U, 1U);
        ctx.metricState = core::PhraseMetricState::Ritorno;
        const SlotDecision d = runSingleSlot(105ULL, ctx);
        CHECK(d.family == PatternFamily::ExpandingRing);
        CHECK(d.patternId == "z.ring");
        CHECK((d.candidateIndex % kPatternFamilyCount) == static_cast<std::size_t>(PatternFamily::ExpandingRing));
    }

    // High Pulso + Spostato -> RadialPulse wins at candidateIndex % 5 == 0
    {
        auto ctx = makeSyntheticContext(0U, 1U, 1U, 4U, true);
        setRoleOnsets(ctx, 1U, 10U, 1U, 1U, 1U);
        ctx.metricState = core::PhraseMetricState::Spostato;
        const SlotDecision d = runSingleSlot(105ULL, ctx);
        CHECK(d.family == PatternFamily::RadialPulse);
        CHECK((d.candidateIndex % kPatternFamilyCount) == static_cast<std::size_t>(PatternFamily::RadialPulse));
    }
}

TEST_CASE("Pauses do not enter PatternHistoryWindow (3-in-a-row rule persists across pause)", "[generator]") {
    const std::vector<PatternSource> sources{
        PatternSource{"arc.a.json", makeArcJson("arc.a")},
        PatternSource{"arc.b.json", makeArcJson("arc.b")},
        PatternSource{"rad.a.json", makeRadialJson("rad.a")},
    };
    const CatalogLoadResult loaded = parsePatternCatalog(sources);
    REQUIRE(loaded.ok());

    const auto makeArcOnlyPhrase = [](std::uint32_t gPhrase, std::uint32_t startBar) {
        auto ctx = makeSyntheticContext(0U, gPhrase, gPhrase, startBar, true);
        setRoleOnsets(ctx, 0U, 0U, 0U, 0U, 8U); // Only Vettore -> only RotatingArc eligible
        setRoleOnsets(ctx, 1U, 0U, 0U, 0U, 8U);
        return ctx;
    };

    const auto makePausePhrase = [](std::uint32_t gPhrase, std::uint32_t startBar) {
        auto ctx = makeSyntheticContext(0U, gPhrase, gPhrase, startBar, true);
        ctx.isFallbackPhrase = true;
        return ctx;
    };

    const GeneratorConfig cfg{
        .runSeed = 110ULL,
        .policy = core::GAMEPLAY_POLICY_VERSION_ID,
        .mapping = MappingMode::Structural,
        .endOfFormFrame = 48'000ULL * 60ULL,
        .totalSlots = 20U,
    };

    SECTION("Only F eligible after pause -> antiRepeatRelaxed == true") {
        CandidateGenerator gen(loaded.catalog, cfg);
        PatternBuffer buf;

        // Start at globalPhraseIndex = 1 (bar 4) so slot 0 is full-length with lead sixteenths (not the half-bar Intro).
        const auto p0 = makeArcOnlyPhrase(1U, 4U);
        const SlotDecision d0 = gen.generateSlot(p0, 0U, {}, buf);
        const SlotDecision d1 = gen.generateSlot(p0, 1U, {}, buf);
        REQUIRE(d0.pause == PauseReason::None);
        REQUIRE(d1.pause == PauseReason::None);
        CHECK(d0.family == PatternFamily::RotatingArc);
        CHECK(d1.family == PatternFamily::RotatingArc);

        const auto pPause = makePausePhrase(2U, 8U);
        const SlotDecision dPause = gen.generateSlot(pPause, 0U, {}, buf);
        CHECK(dPause.pause == PauseReason::MusicalRest);

        const auto pAfter = makeArcOnlyPhrase(3U, 12U);
        const SlotDecision dAfter = gen.generateSlot(pAfter, 0U, {}, buf);
        REQUIRE(dAfter.pause == PauseReason::None);
        CHECK(dAfter.family == PatternFamily::RotatingArc);
        CHECK(dAfter.candidatesValid >= 2U); // Not merely exactRepeat: multiple candidates existed
        CHECK(dAfter.antiRepeatRelaxed);
    }

    SECTION("F and G eligible after pause -> G wins without relaxing anti-repeat") {
        CandidateGenerator gen(loaded.catalog, cfg);
        PatternBuffer buf;

        const auto p0 = makeArcOnlyPhrase(1U, 4U);
        REQUIRE(gen.generateSlot(p0, 0U, {}, buf).family == PatternFamily::RotatingArc);
        REQUIRE(gen.generateSlot(p0, 1U, {}, buf).family == PatternFamily::RotatingArc);

        const auto pPause = makePausePhrase(2U, 8U);
        REQUIRE(gen.generateSlot(pPause, 0U, {}, buf).pause == PauseReason::MusicalRest);

        auto pAfter = makeSyntheticContext(0U, 3U, 3U, 12U, true);
        setRoleOnsets(pAfter, 0U, 1U, 0U, 0U, 8U); // RotatingArc has much higher roleFitScore than RadialPulse
        pAfter.slotPitchSpanSemitones[0][3] = 12U;
        const SlotDecision dAfter = gen.generateSlot(pAfter, 0U, {}, buf);
        REQUIRE(dAfter.pause == PauseReason::None);
        CHECK(dAfter.family == PatternFamily::RadialPulse);
        CHECK_FALSE(dAfter.antiRepeatRelaxed);
    }
}

TEST_CASE("NT-14 (M3.3): mapping modes diverge on same audio, stream isolation, and bit-exact determinism",
          "[generator]") {
    const PatternCatalog catalog = loadRealCatalog();
    const std::uint64_t seed = 100ULL;

    const auto profile = audio::drawLevelFormM3Profile(seed);
    const auto planA = audio::planLevelFormM3(seed, profile);
    const auto planB = audio::planLevelFormM3(seed, profile);
    REQUIRE(planA.valid);
    REQUIRE(planB.valid);
    CHECK(planA.contentFingerprint.sameContent(planB.contentFingerprint));
    CHECK(planA.intentsPerPhrase == planB.intentsPerPhrase);

    const GeneratedLevelRun runBeat = runLevel(seed, catalog, MappingMode::BeatOnly, &planA);
    const GeneratedLevelRun runRoles = runLevel(seed, catalog, MappingMode::RoleIntent, &planA);
    const GeneratedLevelRun runStruct = runLevel(seed, catalog, MappingMode::Structural, &planA);

    // All three mappings produce pairwise distinct threat plans on identical audio
    CHECK(runBeat.fingerprint != runRoles.fingerprint);
    CHECK(runBeat.fingerprint != runStruct.fingerprint);
    CHECK(runRoles.fingerprint != runStruct.fingerprint);

    // RoleIntent never recalls theme
    CHECK(runRoles.themeRecalledCount == 0U);
    CHECK(runRoles.recallSkippedCount == 0U);

    // BeatOnly can emit a family whose lead role is muted; RoleIntent/Structural cannot
    {
        const CatalogLoadResult tramaOnly = parsePatternCatalog({PatternSource{"cross.json", makeCrossfireJson("cross")}});
        REQUIRE(tramaOnly.ok());

        auto ctx = makeSyntheticContext(0U, 1U, 1U, 4U, true);
        setRoleOnsets(ctx, 1U, 6U, 0U, 0U, 0U); // Only Pulso active; Trama (lead of CartesianCrossfire) is muted

        const auto runMode = [&](MappingMode mode) {
            GeneratorConfig cfg{
                .runSeed = 100ULL,
                .policy = core::GAMEPLAY_POLICY_VERSION_ID,
                .mapping = mode,
                .endOfFormFrame = ctx.endFrame + 48'000ULL * 4ULL,
                .totalSlots = 20U,
            };
            CandidateGenerator gen(tramaOnly.catalog, cfg);
            PatternBuffer buf;
            return gen.generateSlot(ctx, 1U, {}, buf);
        };

        CHECK(runMode(MappingMode::BeatOnly).pause == PauseReason::None);
        CHECK(runMode(MappingMode::RoleIntent).pause == PauseReason::NoCandidate);
        CHECK(runMode(MappingMode::Structural).pause == PauseReason::NoCandidate);
    }

    // Stream isolation: pulling from Vfx, Cosmetic, AudioHumanization does not affect generator output
    volatile std::uint64_t sink = 0ULL;
    for (std::uint32_t i = 0U; i < 64U; ++i) {
        for (const core::StreamId sid :
             {core::StreamId::Vfx, core::StreamId::Cosmetic, core::StreamId::AudioHumanization}) {
            const core::RandomKey key{seed, static_cast<std::uint32_t>(sid), i + 1ULL, i};
            sink ^= core::randomU64(key, core::GAMEPLAY_POLICY_VERSION_ID.toU32());
        }
    }
    (void)sink;

    // Bit-exact determinism
    const GeneratedLevelRun runStructAgain = runLevel(seed, catalog, MappingMode::Structural, &planB);
    CHECK(runStructAgain.decisions == runStruct.decisions);
    CHECK(runStructAgain.hazards == runStruct.hazards);
    CHECK(runStructAgain.fingerprint == runStruct.fingerprint);
}

TEST_CASE("NT-21: rewindTo restores exact state >= 24 slots back across pauses, section changes, and anchors",
          "[generator]") {
    const PatternCatalog catalog = loadRealCatalog();
    constexpr std::uint32_t kTotalPhrases = 14U; // 28 slots (>= 24 slots rewindable)

    std::vector<core::PhraseMusicContext> phrases;
    phrases.reserve(kTotalPhrases);
    for (std::uint32_t p = 0U; p < kTotalPhrases; ++p) {
        const std::uint32_t sec = (p < 5U) ? 0U : (p < 10U) ? 1U : 2U;
        const std::uint32_t localPhrase = (p < 5U) ? p : (p < 10U) ? (p - 5U) : (p - 10U);
        auto ctx = makeSyntheticContext(sec, localPhrase, p, p * 4U, p > 0U);
        setRoleOnsets(ctx, 0U, 6U, 4U, 6U, 4U);
        setRoleOnsets(ctx, 1U, 6U, 4U, 6U, 4U);
        ctx.slotChordChanges = {1U, 1U};
        ctx.slotHasOpenPad = {true, true};
        ctx.slotBassOnsetCount = {3U, 3U};
        ctx.slotPitchSpanSemitones[0][3] = 7U;
        ctx.slotPitchSpanSemitones[1][3] = 9U;
        if (p == 4U) ctx.isPulsoMasked = true; // MusicalRest at end of phrase 4
        if (sec == 2U && localPhrase == 0U) {
            ctx.motifOrigin = core::PhraseMotifOrigin::RecallSectionOpening;
            ctx.recallSectionIndex = 0U;
        }
        phrases.push_back(ctx);
    }

    const GeneratorConfig cfg{
        .runSeed = 123ULL,
        .policy = core::GAMEPLAY_POLICY_VERSION_ID,
        .mapping = MappingMode::Structural,
        .endOfFormFrame = phrases.back().endFrame + 48'000ULL * 4ULL,
        .totalSlots = kTotalPhrases * 2U,
    };

    CandidateGenerator gen(catalog, cfg);
    PatternBuffer buf;

    struct SlotRecord {
        std::uint32_t phrase{0};
        std::uint32_t slot{0};
        SlotDecision decision{};
        std::vector<core::PlannedHazard> hazards;
    };

    std::vector<SlotRecord> original;
    original.reserve(kTotalPhrases * 2U);
    bool sawPause = false;
    for (std::uint32_t p = 0U; p < kTotalPhrases; ++p) {
        for (std::uint32_t s = 0U; s < 2U; ++s) {
            const SlotDecision d = gen.generateSlot(phrases[p], s, {}, buf);
            if (d.pause != PauseReason::None) sawPause = true;
            original.push_back(SlotRecord{
                .phrase = p,
                .slot = s,
                .decision = d,
                .hazards = std::vector<core::PlannedHazard>(buf.hazards().begin(), buf.hazards().end()),
            });
        }
    }
    REQUIRE(original.size() == 28U);
    REQUIRE(sawPause);

    // Unknown rewind must fail without corrupting snapshot history
    CHECK_FALSE(gen.rewindTo(999U, 0U));

    // Rewind 25 slots back (from 28 down to index 3 -> phrase 1, slot 1)
    const std::size_t rewindIdx = 3U;
    REQUIRE(gen.rewindTo(original[rewindIdx].phrase, original[rewindIdx].slot));

    for (std::size_t i = rewindIdx; i < original.size(); ++i) {
        const auto& rec = original[i];
        const SlotDecision d = gen.generateSlot(phrases[rec.phrase], rec.slot, {}, buf);
        std::vector<core::PlannedHazard> hz(buf.hazards().begin(), buf.hazards().end());
        CHECK(d == rec.decision);
        CHECK(hz == rec.hazards);
    }

    // Rewind directly onto a pause slot (phrase 4, slot 1 has MusicalRest)
    REQUIRE(original[9].phrase == 4U);
    REQUIRE(original[9].slot == 1U);
    REQUIRE(original[9].decision.pause == PauseReason::MusicalRest);
    REQUIRE(gen.rewindTo(4U, 1U));
    for (std::size_t i = 9U; i < original.size(); ++i) {
        const auto& rec = original[i];
        const SlotDecision d = gen.generateSlot(phrases[rec.phrase], rec.slot, {}, buf);
        std::vector<core::PlannedHazard> hz(buf.hazards().begin(), buf.hazards().end());
        CHECK(d == rec.decision);
        CHECK(hz == rec.hazards);
    }
}

TEST_CASE("NT-26: 64 spawns/tick limit enforced across tempo change in CandidateGenerator and PlanScheduler",
          "[generator]") {
    const std::uint64_t seed = 100ULL;
    const auto profile = audio::drawLevelFormM3Profile(seed);
    const auto audioPlan = audio::planLevelFormM3(seed, profile);
    REQUIRE(audioPlan.valid);

    // Phrase 3 starts right at the A -> B tempo change boundary (lead sixteenths are in A, phrase in B).
    const core::PhraseMusicContext& boundaryCtx = audioPlan.contexts[3];
    REQUIRE(boundaryCtx.sectionIndex == 1U);
    REQUIRE(boundaryCtx.leadSixteenthCount == core::kLeadSixteenths);

    const CatalogLoadResult singleRes = parsePatternCatalog({PatternSource{"rad.json", makeRadialJson("rad")}});
    REQUIRE(singleRes.ok());

    const GeneratorConfig cfg{
        .runSeed = seed,
        .policy = core::GAMEPLAY_POLICY_VERSION_ID,
        .mapping = MappingMode::BeatOnly,
        .endOfFormFrame = audioPlan.sectionBoundariesFrames.endOfFormFrame,
        .totalSlots = 20U,
    };

    // Baseline generation across the tempo change boundary with empty occupancy
    CandidateGenerator baseGen(singleRes.catalog, cfg);
    PatternBuffer baseBuf;
    const SlotDecision baseDecision = baseGen.generateSlot(boundaryCtx, 0U, {}, baseBuf);
    REQUIRE(baseDecision.pause == PauseReason::None);
    REQUIRE_FALSE(baseBuf.hazards().empty());

    // Find the first telegraph tick (in section A, before boundaryB) and count how many hazards spawn on it.
    std::uint64_t targetTick = UINT64_MAX;
    std::size_t spawnsOnTarget = 0U;
    for (const core::PlannedHazard& h : baseBuf.hazards()) {
        const std::uint64_t tt = h.timing.telegraphTick();
        if (tt < targetTick) {
            targetTick = tt;
            spawnsOnTarget = 1U;
        } else if (tt == targetTick) {
            ++spawnsOnTarget;
        }
    }
    REQUIRE(targetTick < UINT64_MAX);
    REQUIRE(spawnsOnTarget > 0U);
    REQUIRE(spawnsOnTarget <= core::kMaxSpawnsPerTick);
    CHECK(targetTick * core::kFramesPerTick < audioPlan.sectionBoundariesFrames.boundaryB);

    const auto makeOccupiedSpawns = [&](std::size_t count) {
        std::vector<core::OccupancyInterval> occ;
        occ.reserve(count);
        for (std::size_t i = 0U; i < count; ++i) {
            occ.push_back(core::OccupancyInterval{
                .telegraphTick = targetTick,
                .endTick = targetTick + 100ULL,
                .pool = core::HazardPoolKind::Disc,
            });
        }
        return occ;
    };

    // Exact boundary: occupied + candidate == 64 -> accepted
    {
        const auto occ64 = makeOccupiedSpawns(core::kMaxSpawnsPerTick - spawnsOnTarget);
        CandidateGenerator gen(singleRes.catalog, cfg);
        PatternBuffer buf;
        const SlotDecision d = gen.generateSlot(boundaryCtx, 0U, occ64, buf);
        CHECK(d.pause == PauseReason::None);
    }

    // One over: occupied + candidate == 65 -> rejected by CandidateGenerator
    {
        const auto occ65 = makeOccupiedSpawns(core::kMaxSpawnsPerTick - spawnsOnTarget + 1U);
        CandidateGenerator gen(singleRes.catalog, cfg);
        PatternBuffer buf;
        const SlotDecision d = gen.generateSlot(boundaryCtx, 0U, occ65, buf);
        CHECK(d.pause == PauseReason::NoCandidate);
        CHECK(d.candidatesValid == 0U);
        CHECK(buf.hazards().empty());
    }

    // PlanScheduler::stagePattern enforces the exact same 64/65 boundary on that tick
    {
        gameplay::PlanScheduler sched;
        std::vector<core::PlannedHazard> filler;
        const std::size_t fillerCount = core::kMaxSpawnsPerTick - spawnsOnTarget;
        const std::uint64_t tFrame = targetTick * core::kFramesPerTick;
        const auto timingOpt =
            core::HazardTiming::create(tFrame, tFrame + core::kMinTelegraphFrames, tFrame + core::kMinTelegraphFrames + 4'000ULL);
        REQUIRE(timingOpt.has_value());
        for (std::size_t i = 0U; i < fillerCount; ++i) {
            filler.push_back(core::PlannedHazard{
                .eventId = 100'000ULL + i,
                .timing = *timingOpt,
                .body = core::HazardBody{.shape = core::HazardShape::Disc, .radius = 8.0f},
            });
        }
        REQUIRE(sched.stagePattern(1ULL, filler) == gameplay::StageResult::Staged);
        CHECK(sched.stagePattern(2ULL, baseBuf.hazards()) == gameplay::StageResult::Staged);

        // One more spawn on targetTick pushes total to 65 -> OverSpawnLimit
        const std::array<core::PlannedHazard, 1> extra{core::PlannedHazard{
            .eventId = 200'000ULL,
            .timing = *timingOpt,
            .body = core::HazardBody{.shape = core::HazardShape::Disc, .radius = 8.0f},
        }};
        CHECK(sched.stagePattern(3ULL, extra) == gameplay::StageResult::OverSpawnLimit);
    }
}
