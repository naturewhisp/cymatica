#pragma once

#include "music_clock.h"
#include "music_intent.h"
#include "music_planner.h"
#include "phrase_music_context.h"
#include "plan_content_fingerprint.h"
#include "version_ids.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace cymatica::audio {

inline constexpr std::uint32_t kLevelFormM3PhraseCount = 10;
inline constexpr std::uint32_t kLevelFormM3SectionCount = 3;
inline constexpr std::uint32_t kLevelFormM3BarCount = 40;
inline constexpr std::uint32_t kLevelFormM3ProfileCount = 1536;

// Closed 1536-profile parameterization of LevelFormM3_v1 (ADR-0011 D-M3-04,
// M3_0_Music_Decisions_Proposal §1.4 & §1.5).
struct LevelFormM3Profile {
    std::uint8_t tempoPairIndex{0};      // 0..3: (112,132), (120,140), (126,144), (132,150)
    std::uint8_t tonicPairIndex{0};      // 0..3: (62,55), (60,53), (59,52), (58,51)
    std::uint8_t bHarmony{0};            // 0..2: D-M2-49 harmony of section B
    bool auraMotifA{false};              // A/A' opening motif: AURA cell vs authored Dorian base
    bool auraMotifB{false};              // B opening motif: AURA cell vs authored Aeolian base
    bool useAuthoredT3{false};           // Vettore melody source: AuthoredT3 vs Generator
    std::uint8_t bDisplacementSteps{2};  // 2 or 3 sixteenths in section B phrase 4
    bool aPrimePulsoRest{false};         // maskPulso on phrase 8 (A')

    [[nodiscard]] constexpr bool operator==(const LevelFormM3Profile&) const noexcept = default;
};

[[nodiscard]] constexpr LevelFormM3Profile levelFormM3ProfileFromIndex(std::uint32_t index) noexcept {
    std::uint32_t x = index % kLevelFormM3ProfileCount;
    LevelFormM3Profile p{};
    p.aPrimePulsoRest = (x % 2U) != 0U;
    x /= 2U;
    p.bDisplacementSteps = static_cast<std::uint8_t>(((x % 2U) == 0U) ? 2U : 3U);
    x /= 2U;
    p.useAuthoredT3 = (x % 2U) != 0U;
    x /= 2U;
    p.auraMotifB = (x % 2U) != 0U;
    x /= 2U;
    p.auraMotifA = (x % 2U) != 0U;
    x /= 2U;
    p.bHarmony = static_cast<std::uint8_t>(x % 3U);
    x /= 3U;
    p.tonicPairIndex = static_cast<std::uint8_t>(x % 4U);
    x /= 4U;
    p.tempoPairIndex = static_cast<std::uint8_t>(x % 4U);
    return p;
}

[[nodiscard]] constexpr std::uint32_t levelFormM3ProfileIndex(const LevelFormM3Profile& profile) noexcept {
    std::uint32_t x = static_cast<std::uint32_t>(profile.tempoPairIndex % 4U);
    x = x * 4U + static_cast<std::uint32_t>(profile.tonicPairIndex % 4U);
    x = x * 3U + static_cast<std::uint32_t>(profile.bHarmony % 3U);
    x = x * 2U + (profile.auraMotifA ? 1U : 0U);
    x = x * 2U + (profile.auraMotifB ? 1U : 0U);
    x = x * 2U + (profile.useAuthoredT3 ? 1U : 0U);
    x = x * 2U + ((profile.bDisplacementSteps == 3U) ? 1U : 0U);
    x = x * 2U + (profile.aPrimePulsoRest ? 1U : 0U);
    return x;
}

[[nodiscard]] LevelFormM3Profile drawLevelFormM3Profile(
    std::uint64_t runSeed,
    core::PolicyVersionId policy = kPlannerPolicyVersion) noexcept;

[[nodiscard]] FormPlan makeLevelFormM3Form(const LevelFormM3Profile& profile) noexcept;

[[nodiscard]] std::optional<MusicClock> makeLevelFormM3Clock(const LevelFormM3Profile& profile) noexcept;

[[nodiscard]] std::array<PhrasePlan, kLevelFormM3PhraseCount> makeLevelFormM3Phrases(
    const MusicClock& clock,
    const LevelFormM3Profile& profile) noexcept;

struct LevelFormM3SectionBoundaries {
    std::uint64_t boundaryB{0};
    std::uint64_t boundaryAPrime{0};
    std::uint64_t endOfFormFrame{0};

    [[nodiscard]] constexpr bool operator==(const LevelFormM3SectionBoundaries&) const noexcept = default;
};

struct LevelFormM3PlanResult {
    bool valid{false};
    LevelFormM3Profile profile{};
    FormPlan form{};
    std::array<PhrasePlan, kLevelFormM3PhraseCount> phrases{};
    std::vector<std::vector<MusicIntentEvent>> intentsPerPhrase{};
    std::vector<PlannedNoteOff> noteOffs{};
    std::vector<PhraseDecisionTrace> traces{};
    std::array<core::PhraseMusicContext, kLevelFormM3PhraseCount> contexts{};
    MusicalContentFingerprint contentFingerprint{};
    double durationSeconds{0.0};
    std::int32_t maxVettoreMidi{0};
    std::uint32_t boundaryCorpoRule2Steals{0};
    std::uint32_t totalRule2Steals{0};
    std::uint32_t fallbackPhraseCount{0};
    LevelFormM3SectionBoundaries sectionBoundariesFrames{};
};

[[nodiscard]] LevelFormM3PlanResult planLevelFormM3(
    std::uint64_t runSeed,
    const LevelFormM3Profile& profile,
    core::PolicyVersionId policy = kPlannerPolicyVersion,
    std::uint64_t initialTransportEpoch = 1ULL);

} // namespace cymatica::audio
