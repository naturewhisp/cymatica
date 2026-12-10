#pragma once

#include "pattern_buffer.h"
#include "pattern_catalog.h"
#include "pattern_registry.h"
#include "phrase_music_context.h"
#include "version_ids.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// One pattern, or a pause, per slot of music (D-M3-04). Interface frozen in M3.1; body in M3.3.
namespace cymatica::generation {

inline constexpr std::size_t kMaxPatternCandidatesPerSlot = 16;
inline constexpr std::size_t kPatternHistoryLength = 4; // active slots; a pause does not enter

// Decision slots of deriveDecisionId(section, phrase, startBar, slot, gameplay policy).
[[nodiscard]] constexpr std::uint32_t tieBreakDecisionSlot(std::uint32_t s) noexcept { return 200 + s; } // Director
[[nodiscard]] constexpr std::uint32_t candidateDecisionSlot(std::uint32_t s, std::uint32_t candidate) noexcept {
    return 300 + s * static_cast<std::uint32_t>(kMaxPatternCandidatesPerSlot) + candidate; // Pattern
}

enum class MappingMode : std::uint8_t { BeatOnly = 0, RoleIntent = 1, Structural = 2 };
inline constexpr std::array<std::string_view, 3> kMappingModeNames{"beat", "roles", "structural"};

struct GeneratorConfig {
    std::uint64_t runSeed{0};
    core::PolicyVersionId policy{core::GAMEPLAY_POLICY_VERSION_ID};
    MappingMode mapping{MappingMode::Structural};
    std::uint64_t endOfFormFrame{0};
    std::uint32_t totalSlots{0}; // of the level
};

enum class PauseReason : std::uint8_t {
    None = 0,       // the slot has a pattern
    MusicalRest,    // rule 1: final slot, phrase without kick, silent fallback
    PressureLimit,  // rule 2: six active slots in a row
    NoCandidate     // rule 3: nothing passed the hard constraints
};

struct SlotDecision {
    std::uint64_t decisionId{0};
    std::uint32_t globalPhraseIndex{0};
    std::uint32_t slot{0};
    PauseReason pause{PauseReason::None};
    PatternFamily family{PatternFamily::RadialPulse}; // these only when pause is None
    std::string patternId;
    std::uint32_t candidateIndex{0};
    std::int32_t score{0}; // [0, 1000]
    std::uint32_t candidatesBuilt{0};
    std::uint32_t candidatesValid{0};
    bool antiRepeatRelaxed{false};
    bool themeRecalled{false};
    bool recallSkipped{false};

    [[nodiscard]] bool operator==(const SlotDecision&) const = default;
};

class CandidateGenerator {
public:
    CandidateGenerator(const PatternCatalog& catalog, const GeneratorConfig& config); // keeps a copy of both
    ~CandidateGenerator();
    CandidateGenerator(const CandidateGenerator&) = delete;
    CandidateGenerator& operator=(const CandidateGenerator&) = delete;

    // Decides slot `slot` of the phrase and fills `out`, empty for a pause. Slots in the order of the level.
    // `occupied`: the places taken by the patterns staged so far, PlanScheduler::occupancy() (ADR-0011 P-01).
    SlotDecision generateSlot(const core::PhraseMusicContext& music, std::uint32_t slot,
                              std::span<const core::OccupancyInterval> occupied, PatternBuffer& out);

    // For a revoked pattern: back to the state before generateSlot decided that slot. False when it is not known.
    bool rewindTo(std::uint32_t globalPhraseIndex, std::uint32_t slot);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cymatica::generation
