#include <catch2/catch_test_macros.hpp>

#include "audio_engine.h"
#include "audio_probe.h"
#include "audio_scheduler.h"
#include "euclidean_rhythm.h"
#include "music_clock.h"
#include "music_planner.h"
#include "plan_canonical_hash.h"

#include <algorithm>
#include <tuple>
#include <bit>
#include <cmath>
#include <map>
#include <cstring>
#include <set>
#include <vector>

using namespace cymatica::audio;
using namespace cymatica::core;

namespace {

struct PlannedRun {
    std::vector<std::vector<MusicIntentEvent>> intents;
    std::vector<PhraseDecisionTrace> traces;
    std::vector<PlannedNoteOff> noteOffs;
    SimulatedVoiceTracker tracker;
};

MusicClock probeClock() {
    auto clock = MusicPlanner::makePlannerProbeV1Clock();
    REQUIRE(clock.has_value());
    return *clock;
}

PlannedRun planProbeForm(std::uint64_t seed, AudioScheduler* scheduler = nullptr,
                         PolicyVersionId policy = kPlannerPolicyVersion) {
    const MusicClock clock = probeClock();
    const auto phrases = MusicPlanner::makePlannerProbeV1Phrases(clock);
    MusicPlanner planner({.runSeed = seed, .policyVersion = policy, .candidateCount = 6, .sampleRate = 48000});
    planner.setFormPlan(MusicPlanner::makePlannerProbeV1Form());
    PlannedRun run{};
    const std::array<std::uint64_t, 2> epochs{1, 2};
    for (std::size_t p = 0; p < phrases.size(); ++p) {
        std::vector<MusicIntentEvent> out;
        planner.planPhrase(phrases[p], clock, phrases[p].startFrame, epochs[p], out, scheduler);
        run.intents.push_back(out);
    }
    run.traces = planner.decisionTraces();
    run.noteOffs = planner.plannedNoteOffs();
    run.tracker = planner.voiceTracker();
    return run;
}

// Independent oracle: frame of step `stepFromStart` (16th notes) after `startFrame` at integer BPM in 4/4,
// floor(step * 60 * 48000 / (bpm * 4)) relative to the segment start.
std::uint64_t oracleStepFrame(std::uint64_t segmentStartFrame, std::uint64_t stepFromSegmentStart, std::uint64_t bpm) {
    return segmentStartFrame + (stepFromSegmentStart * 60ULL * 48000ULL) / (bpm * 4ULL);
}

// Independent oracle: equal-tempered MIDI pitch, clamped like the planner's legal range
float oracleMidiHz(int midi) {
    return std::clamp(440.0f * std::pow(2.0f, (static_cast<float>(midi) - 69.0f) / 12.0f), 20.0f, 16000.0f);
}

// Canonical plan hash (shared with the CACP probes, format kCanonicalPlanHashFormatVersion, DIF-INC4-R3-03)
std::uint64_t canonicalHash(const PlannedRun& run) {
    return canonicalPlanHash(run.intents, run.noteOffs, run.traces);
}

} // namespace

TEST_CASE("Bjorklund canonical partitioning and circular rotation", "[music_planner][euclidean_rhythm]") {
    // Canonical E(5,8) = [1, 0, 1, 1, 0, 1, 1, 0] with downbeat on 0
    constexpr auto r58 = euclideanRhythm(8, 5);
    STATIC_REQUIRE(r58[0] == true);
    STATIC_REQUIRE(r58[1] == false);
    STATIC_REQUIRE(r58[2] == true);
    STATIC_REQUIRE(r58[3] == true);
    STATIC_REQUIRE(r58[4] == false);
    STATIC_REQUIRE(r58[5] == true);
    STATIC_REQUIRE(r58[6] == true);
    STATIC_REQUIRE(r58[7] == false);
    REQUIRE(countEuclideanPulses(r58, 8) == 5);

    // Canonical E(3,8) = [1, 0, 0, 1, 0, 0, 1, 0] (Tresillo with downbeat on 0)
    constexpr auto r38 = euclideanRhythm(8, 3);
    STATIC_REQUIRE(r38[0] == true);
    STATIC_REQUIRE(r38[1] == false);
    STATIC_REQUIRE(r38[2] == false);
    STATIC_REQUIRE(r38[3] == true);
    STATIC_REQUIRE(r38[4] == false);
    STATIC_REQUIRE(r38[5] == false);
    STATIC_REQUIRE(r38[6] == true);
    STATIC_REQUIRE(r38[7] == false);
    REQUIRE(countEuclideanPulses(r38, 8) == 3);

    // Circular rotation test: rotate E(5,8) by +1 step right
    const auto r58_rot1 = euclideanRhythm(8, 5, 1);
    REQUIRE(r58_rot1[0] == false);
    REQUIRE(r58_rot1[1] == true);
    REQUIRE(r58_rot1[2] == false);
    REQUIRE(r58_rot1[3] == true);
    REQUIRE(r58_rot1[4] == true);
    REQUIRE(r58_rot1[5] == false);
    REQUIRE(r58_rot1[6] == true);
    REQUIRE(r58_rot1[7] == true);

    // Rotation by full period (8) is identical to 0
    const auto r58_rot8 = euclideanRhythm(8, 5, 8);
    for (std::size_t i = 0; i < 8; ++i) {
        REQUIRE(r58_rot8[i] == r58[i]);
    }

    // Boundary edge cases: k = 0 (all false)
    const auto r08 = euclideanRhythm(8, 0);
    REQUIRE(countEuclideanPulses(r08, 8) == 0);
    for (std::size_t i = 0; i < 8; ++i) {
        REQUIRE(r08[i] == false);
    }

    // Boundary edge cases: k >= n (all true)
    const auto r88 = euclideanRhythm(8, 8);
    REQUIRE(countEuclideanPulses(r88, 8) == 8);
    for (std::size_t i = 0; i < 8; ++i) {
        REQUIRE(r88[i] == true);
    }

    // k > n clamped to all true
    const auto r10_8 = euclideanRhythm(8, 10);
    REQUIRE(countEuclideanPulses(r10_8, 8) == 8);
}

TEST_CASE("MusicPlanner replay determinism: canonical equality of intents, NoteOffs and traces", "[music_planner][replay_determinism]") {
    const PlannedRun a = planProbeForm(0xCAFEBABEULL);
    const PlannedRun b = planProbeForm(0xCAFEBABEULL);
    REQUIRE(a.traces.size() == 2);
    REQUIRE(!a.intents[0].empty());
    REQUIRE(!a.intents[1].empty());
    CHECK(a.intents == b.intents);
    CHECK(a.noteOffs == b.noteOffs);
    CHECK(a.traces == b.traces);

    // Trace is self-describing: seed, policy, scoring profile and per-candidate records
    const auto& t0 = a.traces[0];
    CHECK(t0.runSeed == 0xCAFEBABEULL);
    CHECK(t0.policyVersion == kPlannerPolicyVersion.toU32());
    CHECK(t0.scoringProfileVersion == kPlannerScoringProfileV2.versionId);
    CHECK(t0.candidatesGenerated == 6);
    CHECK(t0.decisionId == deriveDecisionId(0, 0, 0, kPhraseDecisionSlot, kPlannerPolicyVersion.toU32()));
    CHECK(t0.tieBreakDecisionId == deriveDecisionId(0, 0, 0, kTieBreakDecisionSlot, kPlannerPolicyVersion.toU32()));
    CHECK(t0.decisionId != t0.tieBreakDecisionId);
}

TEST_CASE("Simulated voice state is independent of the scheduler pointer", "[music_planner][replay_determinism]") {
    AudioScheduler scheduler({.lookaheadFrames = 7200, .sampleRate = 48000});
    const PlannedRun withSched = planProbeForm(1337ULL, &scheduler);
    const PlannedRun without = planProbeForm(1337ULL, nullptr);
    CHECK(withSched.traces == without.traces);
    CHECK(withSched.intents == without.intents);
    for (std::size_t i = 0; i < SimulatedVoiceTracker::kTotalSlots; ++i) {
        const auto& s1 = withSched.tracker.slots()[i];
        const auto& s2 = without.tracker.slots()[i];
        CHECK(s1.active == s2.active);
        CHECK(s1.eventId == s2.eventId);
        CHECK(s1.inRelease == s2.inRelease);
        CHECK(s1.noteOffFrame == s2.noteOffFrame);
    }
    // Every NoteOn produces exactly one NoteOff in the scheduler (duration-based or explicit open-pad NoteOff)
    std::size_t intents = withSched.intents[0].size() + withSched.intents[1].size();
    CHECK(scheduler.stagedEventCount() == 2 * intents);
}

TEST_CASE("Seed isolation is metamorphic and the tie-break key is domain separated", "[music_planner][stream_isolation]") {
    const PlannedRun a = planProbeForm(1337ULL);
    const PlannedRun b = planProbeForm(0x0123456789ABCDEFULL);
    REQUIRE(a.traces.size() == b.traces.size());
    bool comparable = true;
    for (std::size_t p = 0; p < a.traces.size() && comparable; ++p) {
        const auto& ta = a.traces[p];
        const auto& tb = b.traces[p];
        // Scores and violations never depend on the seed
        for (std::size_t c = 0; c < ta.candidatesGenerated; ++c) {
            CHECK(ta.candidates[c].score == tb.candidates[c].score);
            CHECK(ta.candidates[c].violation == tb.candidates[c].violation);
            CHECK(ta.candidates[c].features == tb.candidates[c].features);
        }
        if (ta.winningCandidateId != tb.winningCandidateId) {
            // Only a tie among equal-score candidates may be decided differently
            CHECK(ta.tiedTopCandidates >= 2);
            CHECK(ta.winningScore == tb.winningScore);
            comparable = false;
        } else {
            CHECK(a.intents[p] == b.intents[p]);
        }
    }

    // Explicit policy version: a different policy (here the M2.4 planner's 1.0.1.0) changes decision ids and tie-break hashes
    const PlannedRun c = planProbeForm(1337ULL, nullptr, DEFAULT_POLICY_VERSION_ID);
    CHECK(c.traces[0].tieBreakDecisionId != a.traces[0].tieBreakDecisionId);
    CHECK(c.traces[0].candidates[0].tieBreakHash != a.traces[0].candidates[0].tieBreakHash);

    // The tie-break hash is exactly the documented MusicForm key and collides with no other stream
    MusicPlanner planner({.runSeed = 1337ULL});
    for (const auto& t : a.traces) {
        for (std::size_t i = 0; i < t.candidatesGenerated; ++i) {
            const auto& e = t.candidates[i];
            const auto sample = static_cast<std::uint32_t>(e.candidateId & 0xFFFFFFFFULL);
            const RandomKey formKey{1337ULL, static_cast<std::uint32_t>(StreamId::MusicForm), t.tieBreakDecisionId, sample};
            CHECK(randomU64(formKey, t.policyVersion) == e.tieBreakHash);
            CHECK(planner.tieBreakHash(t.tieBreakDecisionId, e.candidateId) == e.tieBreakHash);
            for (const auto other : {StreamId::Harmony, StreamId::Rhythm, StreamId::Director, StreamId::Pattern}) {
                const RandomKey otherKey{1337ULL, static_cast<std::uint32_t>(other), t.tieBreakDecisionId, sample};
                CHECK(randomU64(otherKey, t.policyVersion) != e.tieBreakHash);
            }
        }
    }

    // candidateId packing never overflows into the section field for large phrase indices
    const MusicClock clock = probeClock();
    auto phrases = MusicPlanner::makePlannerProbeV1Phrases(clock);
    PhrasePlan pBig = phrases[0];
    pBig.phraseIndex = 300;
    MusicPlanner bigPlanner({.runSeed = 1337ULL});
    std::vector<MusicIntentEvent> outBig;
    bigPlanner.planPhrase(pBig, clock, pBig.startFrame, 1, outBig, nullptr);
    const auto& tBig = bigPlanner.decisionTraces().back();
    std::set<std::uint64_t> ids;
    for (std::size_t i = 0; i < tBig.candidatesGenerated; ++i) {
        const std::uint64_t id = tBig.candidates[i].candidateId;
        CHECK((id >> 40) == pBig.sectionIndex);
        CHECK(((id >> 8) & 0xFFFFFFFFULL) == 300ULL);
        ids.insert(id);
    }
    CHECK(ids.size() == tBig.candidatesGenerated);
}

TEST_CASE("Motif pure transformations preserve semantic invariants", "[music_planner][motif_invariance]") {
    const Motif base = MusicPlanner::makeDorianBaseMotif();
    const ModalScale scale{.rootMidiNote = 62, .mode = ScaleMode::Dorian};

    // 1. Modal Transpose (+2 degrees)
    const Motif transposed = applyModalTranspose(base, 2);
    REQUIRE(verifyContourPreserved(base, transposed));
    REQUIRE(verifyMotifTransformInvariants(base, transposed, MotifTransformKind::ModalTranspose, 2));
    REQUIRE(transposed.noteCount == base.noteCount);
    for (std::size_t i = 0; i < base.noteCount; ++i) {
        CHECK(transposed.notes[i].scaleDegree == base.notes[i].scaleDegree + 2);
        CHECK(transposed.notes[i].isAnchor == base.notes[i].isAnchor);
    }

    // 2. Contour Inversion around axis degree 2
    const Motif inverted = applyContourInversion(base, 2);
    REQUIRE(verifyInversionSymmetric(base, inverted, 2));
    REQUIRE(verifyMotifTransformInvariants(base, inverted, MotifTransformKind::ContourInversion, 2));
    // d' = 2 - (d - 2) = 4 - d
    for (std::size_t i = 0; i < base.noteCount; ++i) {
        const std::int16_t expected = static_cast<std::int16_t>(4 - base.notes[i].scaleDegree);
        CHECK(inverted.notes[i].scaleDegree == expected);
    }
    // Wrong pivot must be detected
    CHECK_FALSE(verifyMotifTransformInvariants(base, inverted, MotifTransformKind::ContourInversion, 3));

    // 3. Euclidean Rhythm Variation
    const Motif rhythmic = applyEuclideanRhythmVariation(base, 4, 3);
    REQUIRE(rhythmic.noteCount <= base.noteCount);
    REQUIRE(verifyMotifTransformInvariants(base, rhythmic, MotifTransformKind::EuclideanRhythmVariation, 3));

    // 4. Reorchestration / octave shift
    const Motif reorch = applyReorchestration(base, MusicRole::Trama, 0);
    CHECK(reorch.targetRole == MusicRole::Trama);
    const Motif octave = applyReorchestration(base, MusicRole::Vettore, 1);
    CHECK(verifyMotifTransformInvariants(base, octave, MotifTransformKind::OctaveShift, 1));
    CHECK_FALSE(verifyMotifTransformInvariants(base, octave, MotifTransformKind::OctaveShift, 2));

    // 5. Chromatic Alteration: anchor note must never receive chromatic alteration
    const Motif chrom = applyChromaticAlteration(base, 0, 1); // Note 0 is anchor
    CHECK(chrom.notes[0].chromaticOffset == 0);               // Must remain 0 for anchors
    const Motif chromNonAnchor = applyChromaticAlteration(base, 1, 1); // Note 1 is non-anchor
    CHECK(chromNonAnchor.notes[1].chromaticOffset == 1);
    CHECK(verifyMotifTransformInvariants(base, chromNonAnchor, MotifTransformKind::ChromaticAlteration, 1));
    Motif anchorAltered = base;
    anchorAltered.notes[0].chromaticOffset = 1;
    CHECK_FALSE(verifyMotifTransformInvariants(base, anchorAltered, MotifTransformKind::ChromaticAlteration, 1));

    // 6. Identity rejects any modification
    CHECK(verifyMotifTransformInvariants(base, base, MotifTransformKind::Identity, 0));
    CHECK_FALSE(verifyMotifTransformInvariants(base, transposed, MotifTransformKind::Identity, 0));

    // Derived motif ids are distinct per transform (Identity keeps the base id)
    CHECK(deriveTransformedMotifId(101, MotifTransformKind::Identity, 0) == 101);
    CHECK(deriveTransformedMotifId(101, MotifTransformKind::ModalTranspose, 1) !=
          deriveTransformedMotifId(101, MotifTransformKind::ModalTranspose, 6));
    CHECK(deriveTransformedMotifId(101, MotifTransformKind::ModalTranspose, 1) !=
          deriveTransformedMotifId(101, MotifTransformKind::ContourInversion, 1));

    // Frequency conversion range check
    for (std::int16_t d = -14; d <= 21; ++d) {
        const float hz = degreeToPitchHz(scale, d, 0);
        CHECK(std::isfinite(hz));
        CHECK(hz >= 20.0f);
        CHECK(hz <= 16000.0f);
    }

    // Every winning candidate of the planned form satisfies its transform invariants (from the trace)
    const PlannedRun run = planProbeForm(1337ULL);
    for (const auto& t : run.traces) {
        CHECK(verifyMotifTransformInvariants(t.baseMotif, t.winningMotif, t.winningTransformKind, t.winningTransformParam));
        std::set<std::uint32_t> motifIds;
        for (std::size_t i = 0; i < t.candidatesGenerated; ++i) motifIds.insert(t.candidates[i].motifId);
        CHECK(motifIds.size() == t.candidatesGenerated);
    }
}

TEST_CASE("Triad voicing, per-bar chord realization, Corpo durations and open-pad leases", "[music_planner][cross_phrase_lease_and_triads]") {
    // 1. voiceTriad with optional voice-leading reference
    const ChordSpec chord{0, 2, 4, HarmonicFunction::Stability, true};
    const TriadVoicing v1 = voiceTriad(chord, std::nullopt);
    CHECK(v1.corpoBassDegree == -7); // Root in bass (0 - 7 = -7)
    CHECK(v1.corpoHarmonyDegree == 4);
    CHECK(v1.upperColorDegree == 2);
    // Degree 0 is a legal previous harmony (no -1 sentinel): third (2) is closer to 0 than fifth (4)
    const TriadVoicing v0 = voiceTriad(chord, std::int16_t{0});
    CHECK(v0.corpoHarmonyDegree == 2);
    CHECK(v0.isThirdInCorpo);

    const ChordSpec chordG{3, 5, 0, HarmonicFunction::Preparation, true};
    const TriadVoicing v2 = voiceTriad(chordG, v1.corpoHarmonyDegree);
    CHECK(v2.corpoBassDegree == -4); // Root in bass (3 - 7 = -4)

    // 2. Section A (per-bar chords): bar b realizes chords[b], Corpo notes last exactly one bar
    const MusicClock clock = probeClock();
    const auto phrases = MusicPlanner::makePlannerProbeV1Phrases(clock);
    AudioScheduler scheduler({.lookaheadFrames = 7200, .sampleRate = 48000});
    MusicPlanner planner({.runSeed = 777ULL, .candidateCount = 6, .sampleRate = 48000});
    std::vector<MusicIntentEvent> outA;
    planner.planPhrase(phrases[0], clock, phrases[0].startFrame, 1, outA, &scheduler);
    REQUIRE(!planner.decisionTraces().back().fallbackTriggered);

    constexpr std::array<int, 7> kDorian{0, 2, 3, 5, 7, 9, 10};
    std::vector<MusicIntentEvent> corpoA;
    std::copy_if(outA.begin(), outA.end(), std::back_inserter(corpoA), [](const MusicIntentEvent& e) { return e.role == MusicRole::Corpo; });
    REQUIRE(corpoA.size() == 8);
    for (std::uint32_t b = 0; b < 4; ++b) {
        const auto& bass = corpoA[2 * b];
        CHECK(bass.sampleFrame == clock.frameAtBar(b));
        CHECK(bass.durationFrames == clock.frameAtBar(b + 1) - clock.frameAtBar(b));
        CHECK(corpoA[2 * b + 1].durationFrames == bass.durationFrames);
        // Bass = chord root one octave below the D4 tonic (independent Dorian table)
        const int root = phrases[0].chords[b].rootDegree;
        const int expectedMidi = 62 - 12 + kDorian[static_cast<std::size_t>(root)];
        CHECK(bass.pitchHz == oracleMidiHz(expectedMidi));
    }
    CHECK(planner.plannedNoteOffs().empty());

    // 3. Section B (open pad): one sustained pad on chords[0], explicit NoteOff at the phrase end
    std::vector<MusicIntentEvent> outB;
    planner.planPhrase(phrases[1], clock, phrases[1].startFrame, 2, outB, &scheduler);
    std::vector<MusicIntentEvent> corpoB;
    std::copy_if(outB.begin(), outB.end(), std::back_inserter(corpoB), [](const MusicIntentEvent& e) { return e.role == MusicRole::Corpo; });
    REQUIRE(corpoB.size() == 2);
    for (const auto& e : corpoB) {
        CHECK(e.durationFrames == 0);
        CHECK(e.sampleFrame == clock.frameAtBar(4));
    }
    REQUIRE(planner.plannedNoteOffs().size() == 2);
    for (const auto& off : planner.plannedNoteOffs()) {
        CHECK(off.sampleFrame == clock.frameAtBar(8));
        CHECK(off.transportEpoch == 2);
    }
    CHECK(scheduler.stagedEventCount() == 2 * (outA.size() + outB.size()));

    // Corpo overlap in emitted intents never exceeds the 2-voice budget
    struct Edge { std::uint64_t f; int d; };
    std::vector<Edge> edges;
    for (const auto* v : {&outA, &outB}) {
        for (const auto& e : *v) {
            if (e.role != MusicRole::Corpo) continue;
            const std::uint64_t off = e.durationFrames > 0 ? e.sampleFrame + e.durationFrames : clock.frameAtBar(8);
            edges.push_back({e.sampleFrame, +1});
            edges.push_back({off, -1});
        }
    }
    std::sort(edges.begin(), edges.end(), [](const Edge& x, const Edge& y) { return x.f != y.f ? x.f < y.f : x.d < y.d; });
    int active = 0;
    int maxActive = 0;
    for (const auto& e : edges) { active += e.d; maxActive = std::max(maxActive, active); }
    CHECK(maxActive == 2);
    CHECK(active == 0);
}

TEST_CASE("Simulated voice tracking and voice stealing simulation", "[music_planner][voice_stealing_simulation]") {
    SimulatedVoiceTracker tracker;

    // D-M2-57: Pulso has slot 0 only (slot 1 is the bass slot): a second overlapping kick steals slot 0
    {
        SimulatedVoiceTracker pulso;
        bool s = false;
        CHECK(pulso.simulateNoteOn(MusicRole::Pulso, 1, 0, 1000, 65.4f, s) == 0);
        CHECK(!s);
        CHECK(pulso.simulateNoteOn(MusicRole::Pulso, 2, 200, 1000, 65.4f, s) == 0);
        CHECK(s);
        CHECK(pulso.activeCountForRole(MusicRole::Pulso, 200) == 1);
    }

    // Slot allocation on Trama (role index 2: slots 4, 5); the two-slot rules were tested on Pulso before D-M2-57
    bool stolen = false;
    const int slot0 = tracker.simulateNoteOn(MusicRole::Trama, 101, 0, 1000, 110.0f, stolen);
    CHECK(slot0 == 4);
    CHECK(!stolen);
    CHECK(tracker.activeCountForRole(MusicRole::Trama, 0) == 1);

    const int slot1 = tracker.simulateNoteOn(MusicRole::Trama, 102, 200, 1000, 220.0f, stolen);
    CHECK(slot1 == 5);
    CHECK(!stolen);
    CHECK(tracker.activeCountForRole(MusicRole::Trama, 200) == 2);

    // Third note exceeds 2-slot budget: Rule 2 steal of the oldest held note (slot 4)
    const int slotSteal = tracker.simulateNoteOn(MusicRole::Trama, 103, 400, 1000, 330.0f, stolen);
    CHECK(slotSteal == 4); // Stole slot 4
    CHECK(stolen == true);
    CHECK(tracker.heldVoiceSteals() == 1);
    CHECK(tracker.activeCountForRole(MusicRole::Trama, 400) == 2);

    // Release note 102 at 600 (enters 2 ms / 96-sample de-click tail until 696)
    tracker.simulateNoteOff(MusicRole::Trama, 102, 600);
    tracker.updateAtFrame(700);
    CHECK(tracker.activeCountForRole(MusicRole::Trama, 700) == 1);

    // Nominal NoteOff of note 103 at 1400
    tracker.updateAtFrame(1400);
    CHECK(tracker.activeCountForRole(MusicRole::Trama, 1400) == 0);

    // Rule 1: both slots in release at a same-frame onset -> release steal, not a held-voice steal
    SimulatedVoiceTracker t2;
    (void)t2.simulateNoteOn(MusicRole::Corpo, 1, 0, 1000, 100.0f, stolen);
    (void)t2.simulateNoteOn(MusicRole::Corpo, 2, 0, 1000, 150.0f, stolen);
    (void)t2.simulateNoteOn(MusicRole::Corpo, 3, 1000, 1000, 100.0f, stolen);
    CHECK(stolen);
    (void)t2.simulateNoteOn(MusicRole::Corpo, 4, 1000, 1000, 150.0f, stolen);
    CHECK(stolen);
    CHECK(t2.heldVoiceSteals() == 0);
    CHECK(t2.activeCountForRole(MusicRole::Corpo, 1000) == 2);
}

TEST_CASE("Integer score uses the versioned profile and simulated steals penalize candidates", "[music_planner][scoring]") {
    const PlannedRun run = planProbeForm(1337ULL);
    const auto& prof = kPlannerScoringProfileV2;
    CHECK(prof.versionId == 2); // 1 before M2.5.3-4 contract point 5b (two chain operations, D-M2-46)
    CHECK(prof.weightVoiceLeading + prof.weightTension + prof.weightMotif + prof.weightRhythm == 100);

    bool anySteal = false;
    std::set<std::int32_t> distinctScores;
    for (const auto& t : run.traces) {
        for (std::size_t i = 0; i < t.candidatesGenerated; ++i) {
            const auto& e = t.candidates[i];
            if (e.violation != HardConstraintViolation::None) continue;
            distinctScores.insert(e.score);
            if (e.simulatedSteals > 0) anySteal = true;
            CHECK(e.features.simulatedSteals == e.simulatedSteals);
            // Recompute the documented integer formula from the recorded features
            const auto f = e.features;
            const std::int32_t sVl = std::clamp(1000 - f.voiceLeadingDistance * prof.voiceLeadingPenaltyPerDegree, 0, 1000);
            const std::int32_t sTen = std::clamp(1000 - std::abs(f.tensionEstimateMilli - t.targetTensionMilli), 0, 1000);
            const std::int32_t sMot = std::clamp(f.anchorFidelityMilli, 0, 1000);
            const std::int32_t sRhy = std::clamp(1000 - (std::abs(f.onsetDensityMilli - prof.targetOnsetsPerBarMilli) * prof.rhythmPenaltyPerOnset) / 1000, 0, 1000);
            const std::int64_t total = 25LL * sVl + 25LL * sTen + 25LL * sMot + 25LL * sRhy -
                                       static_cast<std::int64_t>(prof.penaltyPerSteal) * e.simulatedSteals;
            CHECK(e.score == static_cast<std::int32_t>(std::clamp<std::int64_t>(total, 0, 100000)));
        }
    }
    // Long Trama sustain candidates overlap three notes -> held-voice steals are simulated and penalized
    CHECK(anySteal);
    // Transforms produce a non-constant score landscape
    CHECK(distinctScores.size() >= 4);
    CHECK(run.traces[0].targetTensionMilli == 250);
    CHECK(run.traces[1].targetTensionMilli == 600);
}

TEST_CASE("Candidate tie-break permutation invariance and canonical eventId assignment", "[music_planner][tiebreak_permutation_invariance]") {
    MusicPlanner planner({.runSeed = 999ULL, .candidateCount = 4, .sampleRate = 48000});

    std::vector<PhraseCandidate> cands;
    for (std::uint32_t i = 1; i <= 4; ++i) {
        PhraseCandidate c{};
        c.candidateId = i;
        c.scoreFixedPoint = 85000; // All tied in fixed-point score
        c.eventCount = 1;
        c.events[0] = CandidateEvent{
            .localEventId = i * 10,
            .sampleFrame = 1000,
            .role = MusicRole::Vettore,
            .midiNote = 69,
            .pitchHz = 440.0f,
            .velocity = 0.8f,
            .durationFrames = 2400,
            .timbreParam = 0.5f,
            .isOpenPad = false
        };
        cands.push_back(c);
    }

    // Original ordering
    auto cands1 = cands;
    const auto winner1 = planner.selectWinningCandidate(cands1, 555);

    // Permuted ordering: reverse
    auto cands2 = cands;
    std::reverse(cands2.begin(), cands2.end());
    const auto winner2 = planner.selectWinningCandidate(cands2, 555);

    // Winning candidate ID must be bit-exact identical
    CHECK(winner1.candidateId == winner2.candidateId);
    CHECK(winner1.tieBreakHash == winner2.tieBreakHash);
    CHECK(winner1.scoreFixedPoint == winner2.scoreFixedPoint);

    // Post-selection sequential eventId assignment in canonical (frame, role, pitch, duration) order
    const PlannedRun run = planProbeForm(999ULL);
    std::uint64_t expectedId = 1;
    for (const auto& phrase : run.intents) {
        REQUIRE(!phrase.empty());
        for (std::size_t i = 0; i < phrase.size(); ++i) {
            CHECK(phrase[i].eventId == expectedId++);
            if (i > 0) {
                const auto& p = phrase[i - 1];
                const auto& c = phrase[i];
                const bool ordered = p.sampleFrame < c.sampleFrame ||
                    (p.sampleFrame == c.sampleFrame && (p.role < c.role ||
                    (p.role == c.role && (p.pitchHz < c.pitchHz ||
                    (p.pitchHz == c.pitchHz && p.durationFrames <= c.durationFrames)))));
                CHECK(ordered);
            }
            // Normative M1 mapping (120 Hz -> 400 frames/tick): ceil(frame / 400), oracle computed here
            CHECK(phrase[i].tick == (phrase[i].sampleFrame + 399) / 400);
        }
    }
}

TEST_CASE("Onset grid is derived from MusicClock (zero drift at 140 BPM) with oracle pitches", "[music_planner][clock_grid]") {
    const MusicClock clock = probeClock();
    const auto phrases = MusicPlanner::makePlannerProbeV1Phrases(clock);
    REQUIRE(phrases[0].startFrame == 0);
    REQUIRE(phrases[0].endFrame == 384000);
    REQUIRE(phrases[1].startFrame == 384000);
    REQUIRE(phrases[1].endFrame == 713142);

    const PlannedRun run = planProbeForm(1337ULL);
    // Every onset of section B lies exactly on the rational 16th-note grid of 140 BPM anchored at 384000
    std::set<std::uint64_t> gridB;
    for (std::uint64_t s = 0; s < 64; ++s) gridB.insert(oracleStepFrame(384000, s, 140));
    for (const auto& e : run.intents[1]) {
        CHECK(gridB.count(e.sampleFrame) == 1);
        CHECK(e.sampleFrame + e.durationFrames <= 713142);
    }
    // Last step of section B: exact floor-rational value (the old truncated grid was 15 frames early)
    CHECK(oracleStepFrame(384000, 63, 140) == clock.frameAtBeatStep(16 + 15, 3, 4));
    CHECK(oracleStepFrame(384000, 63, 140) == 384000 + (63ULL * 60 * 48000) / 560);

    // Section A grid at 120 BPM: 6000 frames per 16th
    for (const auto& e : run.intents[0]) {
        if (e.role == MusicRole::Pulso || e.role == MusicRole::Trama || e.role == MusicRole::Vettore || e.role == MusicRole::Corpo) {
            CHECK(e.sampleFrame % 6000 == 0);
        }
    }

    // Pulso pitch: C2 (MIDI 36) in both sections, independent of the tonic (D-M2-58), independent MIDI formula
    std::size_t pulsoNotes = 0;
    for (const auto& phraseIntents : run.intents) {
        for (const auto& e : phraseIntents) {
            if (e.role != MusicRole::Pulso) continue;
            CHECK(e.pitchHz == oracleMidiHz(36));
            ++pulsoNotes;
        }
    }
    CHECK(pulsoNotes > 0);

    // Vettore pitches of the winner: tonic + Dorian intervals + octave/chromatic offsets
    constexpr std::array<int, 7> kDorian{0, 2, 3, 5, 7, 9, 10};
    const auto& t0 = run.traces[0];
    std::set<float> expectedVettore;
    for (std::size_t m = 0; m < t0.winningMotif.noteCount; ++m) {
        const auto& n = t0.winningMotif.notes[m];
        const int degree = n.scaleDegree + 7 * t0.winningMotif.registerOctaveOffset;
        const int oct = (degree >= 0) ? degree / 7 : -((-degree + 6) / 7);
        const int deg = degree - oct * 7;
        // Contract point 3 (D-M2-43): octave shift of the dominant Vettore, a multiple of 12 in [0, 24]
        const int shift = t0.vettoreRegisterShift;
        CHECK((shift == 0 || shift == 12 || shift == 24));
        expectedVettore.insert(oracleMidiHz(62 + oct * 12 + kDorian[static_cast<std::size_t>(deg)] + n.chromaticOffset + shift));
        // Contract point 2 (D-M2-42): chord-reading adaptations recorded in the trace; the nearest chord tone of a
        // diatonic triad is never more than 2 semitones away
        for (std::uint32_t a = 0; a < t0.vettoreAdaptedNotes; ++a) {
            if (t0.vettoreAdaptations[a].noteIndex != m) continue;
            CHECK(std::abs(t0.vettoreAdaptations[a].semitones) <= 2);
            CHECK(t0.vettoreAdaptations[a].semitones != 0);
            expectedVettore.insert(oracleMidiHz(62 + oct * 12 + kDorian[static_cast<std::size_t>(deg)] + n.chromaticOffset +
                                                t0.vettoreAdaptations[a].semitones + shift));
        }
    }
    for (const auto& e : run.intents[0]) {
        if (e.role == MusicRole::Vettore) CHECK(expectedVettore.count(e.pitchHz) == 1);
    }
}

TEST_CASE("Hard constraints reject over-capacity candidates instead of truncating", "[music_planner][hard_constraints]") {
    const MusicClock clock = probeClock();
    const auto phrases = MusicPlanner::makePlannerProbeV1Phrases(clock);
    const PhrasePlan& p = phrases[0];
    MusicPlanner planner({.runSeed = 1u});

    const auto makeEvt = [](std::uint64_t frame, MusicRole role) {
        return CandidateEvent{.localEventId = 0, .sampleFrame = frame, .role = role, .midiNote = 60,
                              .pitchHz = 261.6f, .velocity = 0.5f, .durationFrames = 10, .timbreParam = 0.5f, .isOpenPad = false};
    };

    // More NoteOns requested than stored -> SpscCapacityExceeded (never a silently truncated candidate)
    PhraseCandidate over{};
    for (std::size_t i = 0; i < kMaxEventsPerPhrase; ++i) over.events[i] = makeEvt(1000 + i * 1000, MusicRole::Pulso);
    over.eventCount = kMaxEventsPerPhrase;
    over.requestedEventCount = kMaxEventsPerPhrase + 1;
    CHECK(planner.validateHardConstraints(over, p, 0, false) == HardConstraintViolation::SpscCapacityExceeded);

    // 64 NoteOns (+64 NoteOffs) inside one 7200-frame lookahead window: exactly 128 -> admissible
    PhraseCandidate dense{};
    for (std::size_t i = 0; i < 64; ++i) dense.events[i] = makeEvt(1000 + i * 50, static_cast<MusicRole>(i % 4));
    dense.eventCount = 64;
    dense.requestedEventCount = 64;
    CHECK(planner.validateHardConstraints(dense, p, 0, false) == HardConstraintViolation::None);
    // 65 -> 130 SPSC events in the window -> rejected
    dense.events[64] = makeEvt(1000 + 64 * 50, MusicRole::Pulso);
    dense.eventCount = 65;
    dense.requestedEventCount = 65;
    CHECK(planner.validateHardConstraints(dense, p, 0, false) == HardConstraintViolation::SpscCapacityExceeded);

    // Event before the committed horizon
    PhraseCandidate early{};
    early.events[0] = makeEvt(1000, MusicRole::Pulso);
    early.eventCount = 1;
    early.requestedEventCount = 1;
    CHECK(planner.validateHardConstraints(early, p, 2000, false) == HardConstraintViolation::CommitmentHorizonViolation);
    // Empty is only admissible for the silent level
    PhraseCandidate empty{};
    CHECK(planner.validateHardConstraints(empty, p, 0, false) == HardConstraintViolation::StructuralInvariantViolation);
    CHECK(planner.validateHardConstraints(empty, p, 0, true) == HardConstraintViolation::None);
}

TEST_CASE("Fail-closed fallback ladder L1 -> L2 -> L3 with validated levels", "[music_planner][fallback_ladder]") {
    const MusicClock clock = probeClock();
    const auto phrases = MusicPlanner::makePlannerProbeV1Phrases(clock);
    const PhrasePlan& pA = phrases[0];

    const auto planOnce = [&](const PhrasePlan& plan, std::uint64_t horizon, std::vector<MusicIntentEvent>& out) {
        MusicPlanner planner({.runSeed = 1337ULL});
        planner.setFormPlan(MusicPlanner::makePlannerProbeV1Form());
        planner.planPhrase(plan, clock, horizon, 1, out, nullptr);
        REQUIRE(planner.totalFallbacksTriggered() == 1);
        return planner.decisionTraces().back();
    };

    // L1 RarefiedMotif: horizon one 16th after bar 2 -> every regular candidate violates the horizon
    const std::uint64_t hMid = clock.frameAtBeatStep(8, 1, 4);
    std::vector<MusicIntentEvent> o1;
    const auto t1 = planOnce(pA, hMid, o1);
    CHECK(t1.candidatesValid == 0);
    CHECK(t1.fallbackKind == FallbackKind::RarefiedMotif);
    CHECK(t1.fallbackLevelViolations[0] == HardConstraintViolation::None);
    CHECK(t1.fallbackLevelsAttempted == 1);
    REQUIRE(!o1.empty());
    for (const auto& e : o1) {
        CHECK(e.sampleFrame >= hMid);
        CHECK((e.role == MusicRole::Pulso || e.role == MusicRole::Vettore));
    }
    // Bar 2 anchor at step 8 (240000) + bar 3 downbeat and anchors at steps 0 and 8 (288000 x2, 336000) -> 4 events
    CHECK(o1.size() == 4);

    // L2 PadSustainOnly: horizon after the last anchor of bar 3 -> L1 empty
    const std::uint64_t hLate = clock.frameAtBeatStep(12, 9, 4);
    std::vector<MusicIntentEvent> o2;
    const auto t2 = planOnce(pA, hLate, o2);
    CHECK(t2.fallbackKind == FallbackKind::PadSustainOnly);
    CHECK(t2.fallbackLevelViolations[0] == HardConstraintViolation::StructuralInvariantViolation);
    CHECK(t2.fallbackLevelsAttempted == 2);
    REQUIRE(o2.size() == 2);
    for (const auto& e : o2) {
        CHECK(e.role == MusicRole::Corpo);
        CHECK(e.sampleFrame == hLate);
        CHECK(e.sampleFrame + e.durationFrames == pA.endFrame);
    }

    // L3 SilentRecovery: horizon at the phrase end
    std::vector<MusicIntentEvent> o3;
    const auto t3 = planOnce(pA, pA.endFrame, o3);
    CHECK(t3.fallbackKind == FallbackKind::SilentRecovery);
    CHECK(o3.empty());
    CHECK(t3.finalEventCount == 0);

    // L3 on an invalid plan: endFrame inconsistent with clock.frameAtBar(startBar + barCount)
    PhrasePlan bad = pA;
    bad.endFrame = 192000; // old unit-test value, wrong for a 4-bar phrase at 120 BPM
    std::vector<MusicIntentEvent> o4;
    const auto t4 = planOnce(bad, 0, o4);
    CHECK(t4.planViolation == HardConstraintViolation::StructuralInvariantViolation);
    CHECK(t4.candidatesGenerated == 0);
    CHECK(t4.fallbackKind == FallbackKind::SilentRecovery);
    CHECK(o4.empty());

    // Planning clock sample rate must match the planner configuration
    MusicPlanner wrongRate({.runSeed = 1337ULL, .sampleRate = 44100});
    std::vector<MusicIntentEvent> o5;
    wrongRate.planPhrase(pA, clock, 0, 1, o5, nullptr);
    CHECK(wrongRate.decisionTraces().back().fallbackKind == FallbackKind::SilentRecovery);
    CHECK(o5.empty());
}

TEST_CASE("Golden regression: canonical event list + decision traces of the A->B probe form", "[music_planner][golden]") {
    // REGRESSION GOLDEN, NOT AN ORACLE. The constant below was produced by this implementation
    // (planner policy DEFAULT_POLICY_VERSION_ID, kPlannerScoringProfileV2, seed 1337, probe form A->B built
    // from MusicClock) by hashing the canonical little-endian serialization above with FNV-1a 64 (floats by
    // IEEE-754 bit pattern). It may only change together with a reviewed policy-version / scoring-profile bump.
    // Pitches come from std::pow, so the value is only guaranteed for the pinned MSVC toolchain/CRT (ADR-0001).
    // Correctness is established by the independent structural oracles in the other test cases.
    // Revision history: 0x8621158d2d35ecf8 (Inc-3 remediation) -> 0x2983fc5a5463d4cb (DIF-M2-R6-01: tick now
    // uses the normative M1 ceil mapping; sampleFrame, pitch and all decisions unchanged) -> 0x44c54bd1ac626c3d
    // (M2.5.3-4 F3: planner policy 1.0.2.0 and Pulso/Trama pattern continuity at the section boundary)
    // -> 0x6d73bd838ab32526 (M2.5.3-4 F1: undeclared phrases are anchored, Pulso rotation 0; D-M2-40)
    // -> 0xa3ca0dbd6a6f9d0e (M2.5.3-4 C1c: canonical format 2, Corpo dyad repair of the winner; D-M2-41)
    // -> 0x078e7ac77d936659 (M2.5.3-4 contract point 2: canonical format 3, Vettore reads the chord; D-M2-42)
    // -> 0xb13b4a4e01a8fa6d (M2.5.3-4 contract point 3: canonical format 4, dominant register; D-M2-43)
    // -> 0x62600d91a28e15e3 (M2.5.3-4 contract point 5: canonical format 5, same events; D-M2-45)
    // -> 0x6497ef98eda7ac5f (M2.5.3-4 contract point 5b: scoring profile version 2 in the trace, same events; D-M2-46)
    // -> 0x2edb6f713b792cdb (M2.5.3-4 pacchetto 6b: canonical format 6, same events; D-M2-48)
    // -> 0xc85f6dcd6589be97 (CP-3 D-M2-58: Pulso on C2 in every section, same decisions; ADR-0008).
    constexpr std::uint64_t kGoldenHash = 0xc85f6dcd6589be97ULL;
    const PlannedRun run = planProbeForm(1337ULL);
    const std::uint64_t h = canonicalHash(run);
    INFO("canonical hash = 0x" << std::hex << h);
    CHECK(h == kGoldenHash);
    CHECK(canonicalHash(planProbeForm(1337ULL)) == h);
}

TEST_CASE("Offline CACP planner_probe_v1 validation", "[music_planner][fallback_and_cacp_non_silent]") {
    const auto res = runPlannerProbeV1Offline("artifacts/cacp", false);
    INFO(res.failureReason);
    REQUIRE(res.passed);
    CHECK(res.determinismPassed);
    CHECK(res.streamIsolationPassed);
    CHECK(res.motifInvariancePassed);
    CHECK(res.triadBudgetPassed);
    CHECK(res.noteOffPairingPassed);
    CHECK(res.fallbackPassed);
    CHECK(res.schedulingAccountingPassed);
    CHECK(res.tempoAckPassed);
    CHECK(res.tempoAckFrame == 384000);
    CHECK(res.tempoAckEpoch == 2);
    CHECK(res.droppedScheduledEvents == 0);
    CHECK(res.deferredScheduledEvents == 0);
    CHECK(res.orphanNoteRecoveredCount == 0);
    CHECK(res.committedEvents == res.expectedScheduledEvents);
    CHECK(res.stopFrame > res.contentEndFrame);
    CHECK(res.nonSilentAudioPassed);
    CHECK(res.truePeakPassed);
    CHECK(res.truePeakDbtp <= -1.0f);
    CHECK(res.clippedSamples == 0);
    CHECK(res.dspAnomaliesPassed);
    CHECK(res.droppedFrames == 0);
    CHECK(res.totalCapturedFrames == res.requestedSampleFrames);
}

TEST_CASE("MusicPlanner: checkpoint and rollback restores bit-exact state (INC4-R01)", "[music_planner][checkpoint_rollback]") {
    const MusicClock clock = probeClock();
    const auto phrases = MusicPlanner::makePlannerProbeV1Phrases(clock);

    MusicPlanner planner({.runSeed = 1337ULL, .candidateCount = 6, .sampleRate = 48000});
    planner.setFormPlan(MusicPlanner::makePlannerProbeV1Form());

    std::vector<MusicIntentEvent> outA;
    planner.planPhrase(phrases[0], clock, 0, 1, outA, nullptr);

    // Save checkpoint after phrase 0
    const auto checkpoint = planner.createCheckpoint();

    // Plan phrase 1 (Section B)
    std::vector<MusicIntentEvent> outB1;
    planner.planPhrase(phrases[1], clock, 0, 2, outB1, nullptr);
    const auto tracesB1 = planner.decisionTraces();
    const auto noteOffsB1 = planner.plannedNoteOffs();

    // Rollback to checkpoint
    planner.restoreCheckpoint(checkpoint);

    // Verify checkpoint restored trace and noteOff counts
    CHECK(planner.decisionTraces().size() == 1);
    CHECK(planner.plannedNoteOffs().empty());

    // Re-plan phrase 1
    std::vector<MusicIntentEvent> outB2;
    planner.planPhrase(phrases[1], clock, 0, 2, outB2, nullptr);
    const auto tracesB2 = planner.decisionTraces();
    const auto noteOffsB2 = planner.plannedNoteOffs();

    // Must be bit-exact identical
    CHECK(outB1 == outB2);
    CHECK(tracesB1 == tracesB2);
    CHECK(noteOffsB1 == noteOffsB2);
}

TEST_CASE("SimulatedVoiceTracker: delays release transition until programmed sample frame (INC4-R03)", "[music_planner][simulated_tracker_cross_section_timing]") {
    SimulatedVoiceTracker tracker;
    bool wasStolen = false;
    const int slotIdx = tracker.simulateNoteOn(MusicRole::Corpo, 1, 1000, 0, 220.0f, wasStolen);
    REQUIRE(slotIdx >= 0);

    // Scheduled NoteOff far into the future (frame 10,000)
    tracker.simulateNoteOff(MusicRole::Corpo, 1, 10000);

    // At frame 5,000 (before 10,000): voice must NOT be inRelease yet!
    tracker.updateAtFrame(5000);
    CHECK(tracker.activeCountForRole(MusicRole::Corpo, 5000) == 1);
    CHECK_FALSE(tracker.slots()[static_cast<std::size_t>(slotIdx)].inRelease);

    // At frame 10,000: voice transitions to inRelease
    tracker.updateAtFrame(10000);
    CHECK(tracker.slots()[static_cast<std::size_t>(slotIdx)].inRelease);
}

TEST_CASE("Fixture M2.4 V1: 24 phrases, 96 bars, and golden rational boundaries (D-M2-08)", "[music_planner][fixture_phrases_and_boundaries]") {
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const MusicClock& clock = *optClock;
    const FormPlan form = MusicPlanner::makeFixtureM24V1Form();
    const auto phrases = MusicPlanner::makeFixtureM24V1Phrases(clock);

    REQUIRE(phrases.size() == 24);
    REQUIRE(form.sectionCount == 3);

    // Section A: phrases 0..7 (bars 0..31)
    CHECK(phrases[0].startFrame == 0);
    CHECK(phrases[7].endFrame == 3072000ULL); // Bar 32

    // Section B: phrases 8..15 (bars 32..63)
    CHECK(phrases[8].startFrame == 3072000ULL);
    CHECK(phrases[15].endFrame == 5705142ULL); // Bar 64

    // Section A': phrases 16..23 (bars 64..95)
    CHECK(phrases[16].startFrame == 5705142ULL);
    CHECK(phrases[23].endFrame == 8777142ULL); // Bar 96

    // Cross-section pad lease on phrase 7 and 15
    CHECK(phrases[7].isCrossSectionPadPhrase);
    CHECK(phrases[15].isCrossSectionPadPhrase);
    CHECK_FALSE(phrases[23].isCrossSectionPadPhrase);

    // Pad note off frame is +1 beat into next section
    // Section B is 140 BPM: 1 beat = (48000 * 60) / 140 = 20571.428... frames (frame 3092571)
    CHECK(phrases[7].crossSectionNoteOffFrame == clock.frameAtBeatStep(32 * 4 + 1, 0, 4));

    // Section A' is 120 BPM: 1 beat = (48000 * 60) / 120 = 24000 frames
    // 5705142 + 24000 = 5729142 (exact frameAtBeatStep(64 * 4 + 1, 0, 4))
    CHECK(phrases[15].crossSectionNoteOffFrame == clock.frameAtBeatStep(64 * 4 + 1, 0, 4));

    // Section B candidate recipes: strictly ModalTranspose and ContourInversion (INC4-R04)
    MusicPlanner planner({.runSeed = 1337ULL, .candidateCount = 8, .sampleRate = 48000});
    planner.setFormPlan(form);

    std::vector<MusicIntentEvent> outB;
    planner.planPhrase(phrases[8], clock, 0, 2, outB, nullptr);
    const auto traceB = planner.decisionTraces().back();
    for (std::size_t i = 0; i < traceB.candidatesGenerated; ++i) {
        const auto k = traceB.candidates[i].transformKind;
        CHECK((k == MotifTransformKind::ModalTranspose || k == MotifTransformKind::ContourInversion));
    }
}

TEST_CASE("Offline CACP fixture_probe_v1 validation", "[music_planner][fixture_probe_v1]") {
    const auto res = runFixtureProbeV1Offline("artifacts/cacp", false);
    INFO(res.failureReason);
    REQUIRE(res.passed);
    CHECK(res.determinismPassed);
    CHECK(res.noteOffPairingPassed);
    CHECK(res.tempoAckPassed);
    CHECK(res.nonSilentAudioPassed);
    CHECK(res.silenceBoundaryPassed);
    CHECK(res.truePeakPassed);
    CHECK(res.truePeakDbtp <= -1.0f);
    CHECK(res.peakAmplitude <= (MasterLimiter::kHardCeilingLinear + 1e-6f));
    CHECK(res.clippedSamples == 0);
    CHECK(res.dspAnomaliesPassed);
    CHECK(res.droppedFrames == 0);
    CHECK(res.droppedScheduledEvents == 0);
    CHECK(res.deferredScheduledEvents == 0);
    CHECK(res.orphanNoteRecoveredCount == 0);
    CHECK(res.totalCapturedFrames == res.requestedSampleFrames);
    CHECK(res.captureCompletePassed);
    CHECK(res.goldenTracePassed);
    CHECK(res.decisionTraceHash == kFixtureProbeV1GoldenTraceHash);
    CHECK(res.goldenPlanPassed);
    CHECK(res.canonicalPlanHash == kFixtureProbeV1GoldenPlanHash);
    // Golden PCM, verified separately from the plan (DIF-5e.1-01)
    CHECK(res.goldenPcmStatus == "PASS");
    CHECK(res.pcmContentHash == kFixtureProbeV1GoldenPcmHash);
    // Negative: the same valid run against an altered expected hash fails only the PCM golden
    CHECK(fixturePcmGoldenStatus(res, kFixtureProbeV1GoldenPcmHash + 1) == "FAIL");
    CHECK(res.engineProcessedEvents == 2ULL * res.generatedEvents);
    CHECK_FALSE(res.coordinatorFailed);
    CHECK(res.safeStopPassed);
    CHECK(res.unexpectedDroppedEvents == 0);
    CHECK(res.invalidatedDroppedEvents == 0);
    CHECK(res.engineProcessedEvents == res.dispatchedEvents);
    CHECK(res.staleEventRejected);
    CHECK(res.schedulingAccountingPassed);
    CHECK(res.roleActivityPassed);
    CHECK(res.sampleCeilingPassed);
    CHECK(res.phrasesPlanned == 24);
    CHECK(res.revokedStagedEvents == 0);
    CHECK(res.transportAcks[1].sampleFrame == 3072000ULL);
    CHECK(res.transportAcks[1].transportEpoch == 2);
    CHECK(res.transportAcks[2].sampleFrame == 5705142ULL);
    CHECK(res.transportAcks[2].transportEpoch == 3);

    // O3 chain (ADR-0006 D-M2-12): JIT plan == offline plan == golden, same musical content, identity reconciliation
    INFO(res.chainFirstMismatch);
    CHECK(res.jitGoldenStatus == "PASS");
    CHECK(res.jitPlanHash == kFixtureProbeV1GoldenPlanHash);
    CHECK(res.contentFingerprintJitMatch);
    CHECK(res.contentFingerprintNotes == res.generatedEvents);
    CHECK(res.contentFingerprintExplicitReleases == res.plannerNoteOffs);
    CHECK(res.eventChainPassed);
    CHECK(res.chainSpscDrained);
    CHECK(res.chainExpectedEvents == 2ULL * res.generatedEvents); // fixture v1: one release per intent (DIF-5.0-01)
    CHECK(res.chainSentEvents == res.chainExpectedEvents);
    CHECK(res.chainCanceledEvents == 0);
    CHECK(res.chainConsumedEvents == res.chainSentEvents);
    CHECK(res.chainAppliedEvents == res.chainConsumedEvents);
    CHECK(res.chainIgnoredEvents == 0);
    CHECK(res.chainDroppedEvents == 0);
    CHECK(res.chainMismatches == 0);
}

namespace {

// Full fixture-m2-4-v1 planned offline (epoch = section + 1), same inputs as fixture_probe_v1
// melody: the D-M2-56 dimension, 1 = t3-melody-v1 (reference), 0 = the generator whose contracts 1-5 are tested
PlannedRun planFixtureForm(std::uint64_t seed, bool vettoreReadsChord = true, std::uint8_t melody = 1) {
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const MusicClock& clock = *optClock;
    FixtureVariant variant = kFixtureReferenceVariant;
    variant.melody = melody;
    const auto phrases = MusicPlanner::makeFixtureM24V1Phrases(clock, variant);
    MusicPlanner planner({.runSeed = seed, .candidateCount = 8, .sampleRate = 48000, .vettoreReadsChord = vettoreReadsChord});
    planner.setFormPlan(MusicPlanner::makeFixtureM24V1Form());
    PlannedRun run{};
    for (const auto& p : phrases) {
        std::vector<MusicIntentEvent> out;
        planner.planPhrase(p, clock, 0, p.sectionIndex + 1ULL, out, nullptr);
        run.intents.push_back(out);
    }
    run.traces = planner.decisionTraces();
    run.noteOffs = planner.plannedNoteOffs();
    run.tracker = planner.voiceTracker();
    return run;
}

// Independent oracle of the fixture bar grid: A 120 BPM from 0, B 140 BPM from bar 32, A' 120 BPM from bar 64,
// each segment anchored at the truncated frame of its first bar (16 steps per 4/4 bar).
std::uint64_t oracleFixtureBarFrame(std::uint64_t bar) {
    const std::uint64_t bStart = oracleStepFrame(0, 32ULL * 16, 120);
    const std::uint64_t aPrimeStart = oracleStepFrame(bStart, 32ULL * 16, 140);
    if (bar < 32) return oracleStepFrame(0, bar * 16, 120);
    if (bar < 64) return oracleStepFrame(bStart, (bar - 32) * 16, 140);
    return oracleStepFrame(aPrimeStart, (bar - 64) * 16, 120);
}

} // namespace

TEST_CASE("Fixture M2.4 V1: 25 phrase boundaries match an independent rational oracle (D-M2-08)", "[music_planner][fixture_boundaries_oracle]") {
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const auto phrases = MusicPlanner::makeFixtureM24V1Phrases(*optClock);

    CHECK(oracleFixtureBarFrame(32) == 3072000ULL);
    CHECK(oracleFixtureBarFrame(64) == 5705142ULL);
    CHECK(oracleFixtureBarFrame(96) == 8777142ULL);
    for (std::size_t i = 0; i < phrases.size(); ++i) {
        INFO("phrase " << i);
        CHECK(phrases[i].startBar == 4 * i);
        CHECK(phrases[i].startFrame == oracleFixtureBarFrame(4 * i));
        CHECK(phrases[i].endFrame == oracleFixtureBarFrame(4 * i + 4));
        if (i + 1 < phrases.size()) CHECK(phrases[i].endFrame == phrases[i + 1].startFrame);
    }
    // Cross-section NoteOffs: one beat (4 steps) of the next section's tempo after its first downbeat
    CHECK(phrases[7].crossSectionNoteOffFrame == oracleStepFrame(3072000ULL, 4, 140));
    CHECK(phrases[15].crossSectionNoteOffFrame == oracleStepFrame(5705142ULL, 4, 120));
    CHECK(phrases[7].crossSectionNoteOffFrame == 3092571ULL);
    CHECK(phrases[15].crossSectionNoteOffFrame == 5729142ULL);
}

TEST_CASE("Fixture M2.4 V1: section functions, tension profile and phrase flags are explicit (D-M2-08)", "[music_planner][fixture_phrase_flags]") {
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const auto phrases = MusicPlanner::makeFixtureM24V1Phrases(*optClock);
    const FormPlan form = MusicPlanner::makeFixtureM24V1Form();

    CHECK(form.sections[0].baseTension == 0.20f);
    CHECK(form.sections[1].baseTension == 0.60f);
    CHECK(form.sections[2].baseTension == 0.35f);

    for (std::size_t i = 0; i < phrases.size(); ++i) {
        INFO("phrase " << i);
        const auto& p = phrases[i];
        CHECK(p.sectionIndex == i / 8);
        // fixture-orchestration-v1 (M2.5.3-4 contract point 4, D-M2-44); before: maskTrama only in phrases 0-3
        CHECK(p.maskTrama == (i < 4 || i == 10 || i == 11 || (i >= 16 && i < 20)));
        CHECK(p.maskPulso == (i == 22));
        CHECK(p.recipeSet == (i < 8 ? CandidateRecipeSet::Standard
                              : i < 16 ? CandidateRecipeSet::ContrastB : CandidateRecipeSet::RepriseAPrime));
        CHECK(p.isCrossSectionPadPhrase == (i == 7 || i == 15));
        CHECK(p.delayCorpoOnsetByOneBeat == (i == 8 || i == 16));
        CHECK(p.releaseLeadFrames == (i == 23 ? kFixtureM24V1ReleaseLeadFrames : 0ULL));
        CHECK(p.cadenceGoal == (i == 23 ? CadenceGoal::ModalResolution
                                : (i == 7 || i == 15) ? CadenceGoal::ContrastShift : CadenceGoal::Sustain));
    }
    // Harmony: A/A' 0-3-4-0, B 0-5-6-0
    const std::array<std::int16_t, 4> rootsA{0, 3, 4, 0};
    const std::array<std::int16_t, 4> rootsB{0, 5, 6, 0};
    for (std::size_t b = 0; b < 4; ++b) {
        CHECK(phrases[0].chords[b].rootDegree == rootsA[b]);
        CHECK(phrases[8].chords[b].rootDegree == rootsB[b]);
        CHECK(phrases[16].chords[b].rootDegree == rootsA[b]);
    }
}

TEST_CASE("Fixture M2.4 V1: planned content honours role masks, recipes, pad lease and final release (D-M2-08)", "[music_planner][fixture_planned_content]") {
    const PlannedRun run = planFixtureForm(1337ULL);
    REQUIRE(run.intents.size() == 24);
    REQUIRE(run.traces.size() == 24);

    // No fallback anywhere in the fixture
    for (const auto& t : run.traces) {
        CHECK_FALSE(t.fallbackTriggered);
    }

    // Role mask: Trama only from phrase 4 of section A on
    const auto countRole = [](const std::vector<MusicIntentEvent>& v, MusicRole r) {
        return std::count_if(v.begin(), v.end(), [r](const MusicIntentEvent& e) { return e.role == r; });
    };
    // fixture-orchestration-v1 (D-M2-44): Trama absent in 0-3, 10-11, 16-19; Pulso absent in 22 (E1)
    std::size_t full = 0;
    for (std::size_t i = 0; i < 24; ++i) {
        INFO("phrase " << i);
        const bool tramaOff = i < 4 || i == 10 || i == 11 || (i >= 16 && i < 20);
        CHECK((countRole(run.intents[i], MusicRole::Trama) == 0) == tramaOff);
        CHECK((countRole(run.intents[i], MusicRole::Pulso) == 0) == (i == 22));
        CHECK(countRole(run.intents[i], MusicRole::Corpo) > 0);
        CHECK(countRole(run.intents[i], MusicRole::Vettore) > 0);
        if (!tramaOff && i != 22) ++full;
    }
    CHECK(full == 13);

    // Recipes: B only ModalTranspose / ContourInversion, plus the chain operations in its chained phrases (contract
    // point 5b, D-M2-46); A' never transposes (anchor-preserving reprise)
    for (std::size_t i = 8; i < 24; ++i) {
        const auto& t = run.traces[i];
        const bool chained = t.baseSourcePhrase >= 0 && t.baseSourcePhrase + 1 == static_cast<std::int32_t>(i);
        for (std::size_t c = 0; c < t.candidatesGenerated; ++c) {
            const auto k = t.candidates[c].transformKind;
            if (i < 16) {
                CHECK((k == MotifTransformKind::ModalTranspose || k == MotifTransformKind::ContourInversion ||
                       (chained && (k == MotifTransformKind::PassingOrnament || k == MotifTransformKind::Liquidation))));
            } else {
                CHECK(k != MotifTransformKind::ModalTranspose);
            }
        }
    }

    // Cross-section pads: phrases 7 and 15 emit exactly two open Corpo pads on the bar-3 downbeat, released by
    // the planner one beat into the next section with the old epoch; the pad therefore sounds at the boundary.
    struct PadCase {
        std::size_t phrase;
        std::uint64_t onFrame;
        std::uint64_t boundary;
        std::uint64_t offFrame;
        std::uint64_t epoch;
    };
    for (const PadCase pc : {PadCase{7, oracleFixtureBarFrame(31), 3072000ULL, 3092571ULL, 1},
                             PadCase{15, oracleFixtureBarFrame(63), 5705142ULL, 5729142ULL, 2}}) {
        INFO("pad phrase " << pc.phrase);
        std::size_t pads = 0;
        for (const auto& e : run.intents[pc.phrase]) {
            if (e.durationFrames != 0) continue;
            ++pads;
            CHECK(e.role == MusicRole::Corpo);
            CHECK(e.sampleFrame == pc.onFrame);
            const auto off = std::find_if(run.noteOffs.begin(), run.noteOffs.end(),
                                          [&](const PlannedNoteOff& o) { return o.eventId == e.eventId; });
            REQUIRE(off != run.noteOffs.end());
            CHECK(off->sampleFrame == pc.offFrame);
            CHECK(off->transportEpoch == pc.epoch);
            CHECK(e.sampleFrame < pc.boundary);
            CHECK(off->sampleFrame > pc.boundary);
        }
        CHECK(pads == 2);
        // First Corpo dyad onset of the next phrase coincides with the pad NoteOff (beat 1 of bar 0); the bass line
        // (D-M2-57) starts on the downbeat
        std::uint64_t firstCorpo = UINT64_MAX;
        for (const auto& e : run.intents[pc.phrase + 1]) {
            if (e.role == MusicRole::Corpo && e.lane == VoiceLane::Default) firstCorpo = (std::min)(firstCorpo, e.sampleFrame);
        }
        CHECK(firstCorpo == pc.offFrame);
    }
    CHECK(run.noteOffs.size() == 4); // the only open pads of the fixture

    // No Rule-2 steal (held voice) in the winning plans at the section boundaries
    for (const std::size_t i : {std::size_t{7}, std::size_t{8}, std::size_t{15}, std::size_t{16}}) {
        const auto& t = run.traces[i];
        for (std::size_t c = 0; c < t.candidatesGenerated; ++c) {
            if (t.candidates[c].candidateId == t.winningCandidateId) {
                INFO("phrase " << i);
                CHECK(t.candidates[c].simulatedSteals == 0);
            }
        }
    }

    // Final phrase: every planner note ends before the Stop frame minus the release lead
    const std::uint64_t releaseLimit = 8777142ULL - kFixtureM24V1ReleaseLeadFrames;
    for (const auto& e : run.intents[23]) {
        CHECK(e.durationFrames > 0);
        CHECK(e.sampleFrame + e.durationFrames <= releaseLimit);
    }
}

TEST_CASE("Golden regression: canonical plan of fixture-m2-4-v1", "[music_planner][golden][fixture_golden]") {
    // REGRESSION GOLDEN, NOT AN ORACLE (same serialization and caveats as the A->B probe golden above).
    // Produced by the Inc-4 remediation with behaviour identical to commit 9c61f88 (the fixture_probe_v1
    // decision-trace hash kFixtureProbeV1GoldenTraceHash is unchanged).
    // M2.5.3-4 F3: 0x4f021cb9e8637598 -> 0xb91ce72feeb37bc7 (planner policy 1.0.2.0, boundary pattern continuity)
    // M2.5.3-4 F1: -> 0x7aa477a5519f9cf8 (declared metric anchor, fixture-metric-v1; D-M2-40)
    // M2.5.3-4 C1c: -> 0xc5fc6a007f0a0a34 (canonical format 2, Corpo dyad repaired after selection; D-M2-41)
    // M2.5.3-4 contract point 2: -> 0x18cc6d32dc2fa60c (canonical format 3, Vettore reads the chord; D-M2-42)
    // M2.5.3-4 contract point 3: -> 0x17aade206b9ac268 (canonical format 4, dominant register; D-M2-43)
    // M2.5.3-4 contract point 4: -> 0xeb6a2fd17e8f0722 (role masks fixture-orchestration-v1; D-M2-44)
    // M2.5.3-4 contract point 5: -> 0xf2ce734ee88095a7 (canonical format 5, derivation chain; D-M2-45)
    // M2.5.3-4 contract point 5b: -> 0x39017615657f1fbd (chain operations; D-M2-46)
    // M2.5.3-4 pacchetto 6b: -> 0x416d343bb5dc66b9 (canonical format 6, melodic sequence; D-M2-48)
    // CP-3 D-M2-58: -> 0x12e8dc8a53fef221 (Pulso on C2 in every section, same decisions; ADR-0008)
    // CP-3 D-M2-57: -> 0xaee83875d65aa8b4 (bass line bass-v2-v1, canonical format 7; ADR-0008)
    // CP-3 D-M2-56: -> 0xcced6498e58e466c (t3-melody-v1, canonical format 8; ADR-0008)
    constexpr std::uint64_t kGoldenFixtureHash = 0xcced6498e58e466cULL;
    const PlannedRun run = planFixtureForm(1337ULL);
    const std::uint64_t h = canonicalHash(run);
    INFO("canonical fixture hash = 0x" << std::hex << h);
    CHECK(h == kGoldenFixtureHash);
    CHECK(canonicalHash(planFixtureForm(1337ULL)) == h);
    // D-M2-56: alternative 0 of the melody dimension (the generator) keeps the plan of D-M2-57 bit for bit
    CHECK(canonicalHash(planFixtureForm(1337ULL, true, 0)) == 0xaee83875d65aa8b4ULL);
}

TEST_CASE("t3-melody-v1 replaces only the Vettore of the fixture and records its source (D-M2-56)", "[music_planner][t3_melody]") {
    const PlannedRun t3 = planFixtureForm(1337ULL);
    const PlannedRun gen = planFixtureForm(1337ULL, true, 0);
    REQUIRE(t3.traces.size() == 24);
    std::size_t vettore = 0;
    for (std::size_t i = 0; i < 24; ++i) {
        INFO("phrase " << i);
        CHECK(t3.traces[i].melodySource == 1);
        CHECK_FALSE(t3.traces[i].melodyTableRejected);
        CHECK(gen.traces[i].melodySource == 0);
        CHECK(t3.traces[i].winningCandidateId == gen.traces[i].winningCandidateId); // selection unchanged
        std::vector<std::tuple<int, std::uint64_t, std::uint32_t, float, int>> a, b;
        for (const auto& e : t3.intents[i]) {
            if (e.role == MusicRole::Vettore) { ++vettore; continue; }
            a.emplace_back(static_cast<int>(e.role), e.sampleFrame, e.durationFrames, e.pitchHz, static_cast<int>(e.lane));
        }
        for (const auto& e : gen.intents[i]) {
            if (e.role == MusicRole::Vettore) continue;
            b.emplace_back(static_cast<int>(e.role), e.sampleFrame, e.durationFrames, e.pitchHz, static_cast<int>(e.lane));
        }
        std::sort(a.begin(), a.end());
        std::sort(b.begin(), b.end());
        CHECK(a == b); // every other role unchanged
    }
    CHECK(vettore == 259); // the notes of I9 septies T3, compared one by one with k3_T3.csv offline
    // The melody dimension is drawn last: dimensions 0-5 of every seed are those of D-M2-49
    for (std::uint64_t s = 1; s <= 64; ++s) {
        const auto v = MusicPlanner::drawFixtureVariant(s, kPlannerPolicyVersion);
        CHECK(v.melody < kVariantMelodyCount);
    }
}

TEST_CASE("fixture_probe_v1 scheduling accounting rejects missing or extra engine events (DIF-INC4-R3-02)", "[music_planner][fixture_accounting]") {
    // Nominal accounting of the documented run: 1392 intents -> 2784 engine events
    FixtureProbeResult ok{};
    ok.generatedEvents = 1392;
    ok.expectedEngineEvents = 2ULL * ok.generatedEvents;
    ok.engineProcessedEvents = 2784;
    ok.phrasesPlanned = 24;
    CHECK(fixtureSchedulingAccountingPassed(ok, 24));

    FixtureProbeResult missingPair = ok;            // one NoteOn/NoteOff pair silently omitted
    missingPair.engineProcessedEvents -= 2;
    CHECK_FALSE(fixtureSchedulingAccountingPassed(missingPair, 24));

    FixtureProbeResult extraEvent = ok;             // one event too many reaches the engine
    extraEvent.engineProcessedEvents += 1;
    CHECK_FALSE(fixtureSchedulingAccountingPassed(extraEvent, 24));

    FixtureProbeResult wrongExpectation = ok;       // expectation not derived from the intents
    wrongExpectation.expectedEngineEvents = 2782;
    wrongExpectation.engineProcessedEvents = 2782;
    CHECK_FALSE(fixtureSchedulingAccountingPassed(wrongExpectation, 24));

    FixtureProbeResult empty{};                     // nothing planned is never a PASS
    CHECK_FALSE(fixtureSchedulingAccountingPassed(empty, 0));

    FixtureProbeResult dropped = ok;
    dropped.droppedScheduledEvents = 1;
    CHECK_FALSE(fixtureSchedulingAccountingPassed(dropped, 24));

    FixtureProbeResult missingPhrase = ok;
    missingPhrase.phrasesPlanned = 23;
    CHECK_FALSE(fixtureSchedulingAccountingPassed(missingPhrase, 24));
}

TEST_CASE("Canonical plan hash: shared serialization is versioned and sensitive to every section (DIF-INC4-R3-03)", "[music_planner][canonical_plan_hash]") {
    STATIC_REQUIRE(kCanonicalPlanHashFormatVersion == 8);
    PlannedRun run = planFixtureForm(1337ULL);
    const std::uint64_t h = canonicalPlanHash(run.intents, run.noteOffs, run.traces);
    CHECK(h == kFixtureProbeV1GoldenPlanHash);

    PlannedRun event = run;                         // a single event field
    event.intents[5][0].sampleFrame += 1;
    CHECK(canonicalPlanHash(event.intents, event.noteOffs, event.traces) != h);

    // Format 7 (D-M2-57): the lane of a bass event is part of the plan; the fixture has 243 bass notes
    std::size_t bassNotes = 0;
    for (const auto& ph : run.intents) {
        for (const auto& e : ph) bassNotes += (e.lane == VoiceLane::Bass) ? 1 : 0;
    }
    CHECK(bassNotes == 243);
    PlannedRun lane = run;
    for (auto& e : lane.intents[5]) {
        if (e.lane == VoiceLane::Bass) {
            e.lane = VoiceLane::Default;
            break;
        }
    }
    CHECK(canonicalPlanHash(lane.intents, lane.noteOffs, lane.traces) != h);

    PlannedRun noteOff = run;                       // a planner NoteOff
    noteOff.noteOffs[0].sampleFrame += 1;
    CHECK(canonicalPlanHash(noteOff.intents, noteOff.noteOffs, noteOff.traces) != h);

    PlannedRun trace = run;                         // a decision trace
    trace.traces[3].winningScore += 1;
    CHECK(canonicalPlanHash(trace.intents, trace.noteOffs, trace.traces) != h);

    PlannedRun repair = run;                        // format 2: the Corpo dyad repair fields (D-M2-41)
    repair.traces[3].corpoDyadRepairedBars += 1;
    CHECK(canonicalPlanHash(repair.intents, repair.noteOffs, repair.traces) != h);
    repair = run;
    repair.traces[3].corpoDyadRepairRejected = !repair.traces[3].corpoDyadRepairRejected;
    CHECK(canonicalPlanHash(repair.intents, repair.noteOffs, repair.traces) != h);
    repair = run;                                   // format 3: the Vettore chord-reading count (D-M2-42)
    repair.traces[3].vettoreAdaptedNotes += 1;
    CHECK(canonicalPlanHash(repair.intents, repair.noteOffs, repair.traces) != h);
    repair = run;
    // Phrase 8 keeps a chord-reading adaptation after pacchetto 6b (phrase 3 has none any more, D-M2-48)
    REQUIRE(repair.traces[8].vettoreAdaptedNotes > 0);
    repair.traces[8].vettoreAdaptations[0].semitones += 1;
    CHECK(canonicalPlanHash(repair.intents, repair.noteOffs, repair.traces) != h);
    repair = run;                                   // format 4: the dominant register shift (D-M2-43)
    repair.traces[3].vettoreRegisterShift = static_cast<std::int8_t>(repair.traces[3].vettoreRegisterShift + 12);
    CHECK(canonicalPlanHash(repair.intents, repair.noteOffs, repair.traces) != h);
    repair = run;
    repair.traces[3].vettoreRegisterUnmet = !repair.traces[3].vettoreRegisterUnmet;
    CHECK(canonicalPlanHash(repair.intents, repair.noteOffs, repair.traces) != h);
    repair = run;                                   // format 5: origin of the base motif and lineage reset (D-M2-45)
    repair.traces[3].baseSourcePhrase += 1;
    CHECK(canonicalPlanHash(repair.intents, repair.noteOffs, repair.traces) != h);
    repair = run;
    repair.traces[3].lineageReset = !repair.traces[3].lineageReset;
    CHECK(canonicalPlanHash(repair.intents, repair.noteOffs, repair.traces) != h);
    repair = run;                                   // format 6: the melodic-sequence flag (D-M2-48)
    repair.traces[3].melodyFollowsChords = !repair.traces[3].melodyFollowsChords;
    CHECK(canonicalPlanHash(repair.intents, repair.noteOffs, repair.traces) != h);
}

TEST_CASE("fixture_probe_v1: rejected SetTempoMap leads to a terminal fail-closed safe stop (D-INC4-R3-01)", "[music_planner][fixture_safe_stop]") {
    for (const auto fault : {FixtureInjectedFault::LateTempoMap, FixtureInjectedFault::InvalidTempoMap}) {
        INFO("fault " << static_cast<int>(fault));
        const auto res = runFixtureProbeV1Offline("artifacts/cacp", false, fault);
        INFO(res.failureReason);

        // The run is a FAIL by design, with a recorded reason
        CHECK_FALSE(res.passed);
        CHECK(res.coordinatorFailed);
        CHECK(res.failedCommandId == 2);
        CHECK_FALSE(res.coordinatorFailureReason.empty());
        CHECK(res.transportAcks[1].status == AudioCommandStatus::Rejected);

        // Planning stopped at the failure: the phrases of section A' were never planned
        CHECK(res.phrasesPlanned < 24);

        // Emergency Stop applied at the first audio block boundary still executable after the ack (not retroactive)
        CHECK(res.emergencyStopAck.status == AudioCommandStatus::Applied);
        CHECK(res.emergencyStopAttempts == 1);
        CHECK(res.emergencyStopFrame == res.failureDetectedAtFrame);
        CHECK(res.emergencyStopAck.sampleFrame == res.emergencyStopFrame);

        // Committed events were in the SPSC when the run failed: they are accounted as invalidations, not losses
        CHECK(res.invalidatedDroppedEvents > 0);
        CHECK(res.unexpectedDroppedEvents == 0);
        CHECK(res.engineProcessedEvents == res.dispatchedEvents);
        CHECK(res.invalidatedDroppedEvents == res.droppedScheduledEvents);

        // No hanging note, silence after the 2 ms declick, old-epoch events cannot sound again
        CHECK(res.orphanNoteRecoveredCount == 0);
        CHECK(res.activeVoicesAfterStop == 0);
        CHECK(res.silenceBoundaryPassed);
        CHECK(res.staleEventRejected);
        CHECK(res.dspAnomaliesPassed);
        CHECK(res.safeStopPassed);

        // O3 on the fault path (D-M2-12, DIF-5.0-R2-01, DIF-5.0-R3-02): the full-plan golden does not apply to a
        // partial plan, the reconciliation of the events generated until the interruption passes, the run stays FAIL
        INFO(res.chainFirstMismatch);
        CHECK(res.jitGoldenStatus == "NOT_APPLICABLE");
        CHECK(res.eventChainPassed);
        CHECK(res.chainSpscDrained);
        CHECK(res.chainSentEvents + res.chainCanceledEvents == res.chainExpectedEvents);
        CHECK(res.chainCanceledEvents > 0);
        CHECK(res.chainSentEvents == res.dispatchedEvents);
        CHECK(res.chainConsumedEvents == res.chainSentEvents);
        CHECK(res.chainDroppedEvents == res.droppedScheduledEvents);
        CHECK(res.chainIgnoredEvents == 0);
        CHECK(res.chainFaultCutFrame > 0);
        CHECK(res.chainFaultCutFrame <= res.failureDetectedAtFrame);
    }

    // Late rejection: the failure is detected after the B boundary, with epoch-2 events already committed
    const auto late = runFixtureProbeV1Offline("artifacts/cacp", false, FixtureInjectedFault::LateTempoMap);
    CHECK(late.failureDetectedAtFrame > 3072000ULL);
    // Rejection on receipt: detected about one bar before the boundary
    const auto early = runFixtureProbeV1Offline("artifacts/cacp", false, FixtureInjectedFault::InvalidTempoMap);
    CHECK(early.failureDetectedAtFrame < 3072000ULL);
}

TEST_CASE("F1: declared metric anchor of fixture-m2-4-v1 (R-MET-1/2, D-M2-40)", "[music_planner][metric_anchor]") {
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const MusicClock& clock = *optClock;
    const auto phrases = MusicPlanner::makeFixtureM24V1Phrases(clock);
    const PlannedRun run = planFixtureForm(1337ULL);
    REQUIRE(run.intents.size() == 24);

    // Declared profile fixture-metric-v1: displacement only in B phrases 12-13, return in 14
    for (std::size_t i = 0; i < 24; ++i) {
        INFO("phrase " << i);
        const MetricState expected = (i == 12 || i == 13) ? MetricState::Spostato
                                   : (i == 14)            ? MetricState::Ritorno
                                                          : MetricState::Ancorato;
        CHECK(phrases[i].metricState == expected);
        CHECK(phrases[i].pulsoDisplacementSteps == ((expected == MetricState::Spostato) ? 2 : 0));
    }

    // Pulso onsets of every bar on the 16-step grid of the fixture clock (4/4, 4 steps per beat)
    for (std::size_t i = 0; i < 24; ++i) {
        const PhrasePlan& ph = phrases[i];
        for (std::uint32_t b = 0; b < ph.barCount; ++b) {
            const std::uint64_t beat = (static_cast<std::uint64_t>(ph.startBar) + b) * 4ULL;
            std::array<bool, 16> on{};
            for (const auto& e : run.intents[i]) {
                if (e.role != MusicRole::Pulso) continue;
                for (std::uint32_t st = 0; st < 16; ++st) {
                    if (clock.frameAtBeatStep(beat, st, 4) == e.sampleFrame) on[st] = true;
                }
            }
            INFO("phrase " << i << " bar " << b);
            if (ph.maskPulso) continue; // point 4 (D-M2-44): Corpo anchors beat 1, checked in [role_masks]
            if (ph.metricState == MetricState::Spostato) {
                // P1: the declared eighth displacement of the 4-pulse pattern
                CHECK(on[2]); CHECK(on[6]); CHECK(on[10]); CHECK(on[14]);
                CHECK_FALSE(on[0]);
            } else {
                // P2: beat 1 articulated; phase 0 of the quarter has the most Pulso onsets (ties allowed)
                CHECK(on[0]);
                std::array<int, 4> phase{};
                for (std::uint32_t st = 0; st < 16; ++st) phase[st % 4] += on[st] ? 1 : 0;
                CHECK(phase[0] >= (std::max)({phase[1], phase[2], phase[3]}));
            }
        }
    }

    // P3: winners as before F1 (commit 7287aed) and no score tie among valid candidates at the top
    // M2.5.3-4 contract point 4 (D-M2-44): the declared role masks of fixture-orchestration-v1 change the winner of
    // phrases 10-11, 17-19 and 22 (accepted by the pre-registered rule E6); before: 6 in every phrase from 8 on.
    // M2.5.3-4 contract point 5 (D-M2-45): the derivation chain brings phrase 10 back to 6.
    // Contract point 5b (D-M2-46): the chain recipes change the winner of most chained phrases
    const std::array<std::uint64_t, 24> winnersBefore{2, 4, 4, 4, 0, 0, 0, 0, 6, 5, 4, 4, 6, 6, 5, 6, 6, 5, 4, 4, 5, 0, 3, 6};
    for (std::size_t i = 0; i < 24; ++i) {
        const auto& t = run.traces[i];
        INFO("phrase " << i);
        CHECK((t.winningCandidateId & 0xFFULL) == winnersBefore[i]);
        std::size_t top = 0;
        for (std::size_t c = 0; c < t.candidatesGenerated; ++c) {
            if (t.candidates[c].violation == HardConstraintViolation::None && t.candidates[c].score == t.winningScore) ++top;
        }
        CHECK(top == 1);
    }
}

TEST_CASE("F1: incoherent metric declarations are structural violations (R-MET-1, D-M2-40)", "[music_planner][metric_anchor]") {
    const MusicClock clock = probeClock();
    const auto phrases = MusicPlanner::makePlannerProbeV1Phrases(clock);
    struct Case { MetricState state; std::int32_t steps; bool valid; };
    for (const Case c : {Case{MetricState::Ancorato, 0, true}, Case{MetricState::Ritorno, 0, true},
                         Case{MetricState::Spostato, 2, true}, Case{MetricState::Spostato, 15, true},
                         Case{MetricState::Ancorato, 2, false}, Case{MetricState::Ritorno, 1, false},
                         Case{MetricState::Spostato, 0, false}, Case{MetricState::Spostato, -2, false},
                         Case{MetricState::Spostato, 16, false}}) {
        PhrasePlan p = phrases[0];
        p.metricState = c.state;
        p.pulsoDisplacementSteps = c.steps;
        MusicPlanner planner({.runSeed = 1337ULL});
        std::vector<MusicIntentEvent> out;
        planner.planPhrase(p, clock, p.startFrame, 1, out, nullptr);
        INFO("state " << static_cast<int>(c.state) << " steps " << c.steps);
        const auto& t = planner.decisionTraces().back();
        CHECK((t.planViolation == HardConstraintViolation::None) == c.valid);
    }
}

TEST_CASE("Contract point 1, C1c: Corpo dyad repaired after selection (R-HAR-5, D-M2-41)", "[music_planner][corpo_dyad]") {
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const auto phrases = MusicPlanner::makeFixtureM24V1Phrases(*optClock);
    const PlannedRun run = planFixtureForm(1337ULL);
    REQUIRE(run.traces.size() == 24);

    // R1: selection of F1 (commit 97d07e7): same winners, no tie at the top
    // M2.5.3-4 contract point 4 (D-M2-44): the declared role masks of fixture-orchestration-v1 change the winner of
    // phrases 10-11, 17-19 and 22 (accepted by the pre-registered rule E6); before: 6 in every phrase from 8 on.
    // M2.5.3-4 contract point 5 (D-M2-45): the derivation chain brings phrase 10 back to 6.
    // Contract point 5b (D-M2-46): the chain recipes change the winner of most chained phrases
    const std::array<std::uint64_t, 24> winnersF1{2, 4, 4, 4, 0, 0, 0, 0, 6, 5, 4, 4, 6, 6, 5, 6, 6, 5, 4, 4, 5, 0, 3, 6};
    for (std::size_t i = 0; i < 24; ++i) {
        const auto& t = run.traces[i];
        INFO("phrase " << i);
        CHECK((t.winningCandidateId & 0xFFULL) == winnersF1[i]);
        CHECK(t.tiedTopCandidates == 1);
        CHECK_FALSE(t.corpoDyadRepairRejected);
        // R4: two swaps (G, then the A minor bar that voice leading brings to E) in A and A', none in B
        // Point 4 (D-M2-44): with the winners of 17-19 and 22 the A minor bar needs no second swap
        // Point 5 (D-M2-45): the chained B figure of phrases 9, 11 and 13 needs the dyad repair too
        // Point 5b (D-M2-46): the chained motifs of B and A' change the repairs
        // Pacchetto 6b (D-M2-48): the melodic sequence changes which bars contradict the Corpo upper voice
        constexpr std::array<std::uint32_t, 24> kDyadRepairs{2, 2, 2, 2, 2, 2, 2, 1, 2, 3, 3, 3, 2, 2, 3, 2, 2, 0, 2, 2, 0, 2, 0, 1};
        CHECK(t.corpoDyadRepairedBars == kDyadRepairs[i]);
    }

    // R2 (by construction of the rule): no Corpo upper voice forms interval class 1 or 6 with a Vettore pitch
    // attacking in the same Corpo span
    const auto midiOf = [](float hz) { return static_cast<int>(std::lround(69.0 + 12.0 * std::log2(hz / 440.0))); };
    for (std::size_t i = 0; i < 24; ++i) {
        std::map<std::uint64_t, std::vector<int>> corpo;
        std::map<std::uint64_t, std::uint64_t> corpoEnd;
        for (const auto& e : run.intents[i]) {
            if (e.role != MusicRole::Corpo || e.lane != VoiceLane::Default) continue; // the dyad (D-M2-57: not the bass)
            corpo[e.sampleFrame].push_back(midiOf(e.pitchHz));
            corpoEnd[e.sampleFrame] = (e.durationFrames > 0) ? e.sampleFrame + e.durationFrames : phrases[i].endFrame;
        }
        for (const auto& [on, notes] : corpo) {
            const int upper = *std::max_element(notes.begin(), notes.end());
            for (const auto& e : run.intents[i]) {
                if (e.role != MusicRole::Vettore || e.sampleFrame < on || e.sampleFrame >= corpoEnd[on]) continue;
                const int d = ((midiOf(e.pitchHz) - upper) % 12 + 12) % 12;
                const int ic = (std::min)(d, 12 - d);
                INFO("phrase " << i << " corpo onset " << on);
                CHECK(ic != 1);
                CHECK(ic != 6);
            }
        }
    }
}

TEST_CASE("Contract point 2: Vettore reads the chord after selection, with ablation (R-HAR-1, D-M2-42)", "[music_planner][vettore_chord]") {
    // D-M2-56: the chord reading is a contract of the generator's melody (alternative 0 of the melody dimension)
    const PlannedRun on = planFixtureForm(1337ULL, true, 0);
    const PlannedRun off = planFixtureForm(1337ULL, false, 0);
    REQUIRE(on.traces.size() == 24);
    REQUIRE(off.traces.size() == 24);

    // V1: same selection with and without; V6: the ablation adapts nothing
    std::uint32_t adapted = 0;
    std::array<std::uint32_t, 3> perSection{};
    for (std::size_t i = 0; i < 24; ++i) {
        INFO("phrase " << i);
        CHECK(on.traces[i].winningCandidateId == off.traces[i].winningCandidateId);
        CHECK(on.traces[i].winningScore == off.traces[i].winningScore);
        CHECK(on.traces[i].corpoDyadRepairedBars == off.traces[i].corpoDyadRepairedBars);
        CHECK(off.traces[i].vettoreAdaptedNotes == 0);
        adapted += on.traces[i].vettoreAdaptedNotes;
        perSection[i / 8] += on.traces[i].vettoreAdaptedNotes;
    }
    // V4: 8 in A, 24 in B, 8 in A'
    CHECK(perSection[0] == 0);  // 8 before pacchetto 6b (D-M2-48): the sequenced melody starts on every chord root
    CHECK(perSection[1] == 8);  // 24 before point 4 (D-M2-44), 22 with point 4, 24 with point 5, 31 with 5b, 8 with 6b
    CHECK(perSection[2] == 0);  // 8 before pacchetto 6b
    CHECK(adapted == 8);        // 40 before point 4, 38 with point 4, 40 with point 5, 47 with 5b, 8 with 6b

    // V5: only Vettore pitches differ; onsets, durations, roles and the other roles are identical
    std::uint32_t changedPitches = 0;
    for (std::size_t i = 0; i < 24; ++i) {
        REQUIRE(on.intents[i].size() == off.intents[i].size());
        for (std::size_t e = 0; e < on.intents[i].size(); ++e) {
            const auto& a = on.intents[i][e];
            const auto& b = off.intents[i][e];
            INFO("phrase " << i << " event " << e);
            CHECK(a.sampleFrame == b.sampleFrame);
            CHECK(a.durationFrames == b.durationFrames);
            CHECK(a.role == b.role);
            if (a.pitchHz != b.pitchHz) {
                CHECK(a.role == MusicRole::Vettore);
                ++changedPitches;
            }
        }
    }
    CHECK(changedPitches == adapted);
}

TEST_CASE("Contract point 3: the dominant Vettore sits above the Corpo upper voice (R-ROL-1, R-REG-3, D-M2-43)", "[music_planner][dominant_register]") {
    const PlannedRun run = planFixtureForm(1337ULL);
    REQUIRE(run.traces.size() == 24);
    // M2.5.3-4 contract point 4 (D-M2-44): the declared role masks of fixture-orchestration-v1 change the winner of
    // phrases 10-11, 17-19 and 22 (accepted by the pre-registered rule E6); before: 6 in every phrase from 8 on.
    // M2.5.3-4 contract point 5 (D-M2-45): the derivation chain brings phrase 10 back to 6.
    // Contract point 5b (D-M2-46): the chain recipes change the winner of most chained phrases
    const std::array<std::uint64_t, 24> winnersF1{2, 4, 4, 4, 0, 0, 0, 0, 6, 5, 4, 4, 6, 6, 5, 6, 6, 5, 4, 4, 5, 0, 3, 6};
    for (std::size_t i = 0; i < 24; ++i) {
        const auto& t = run.traces[i];
        INFO("phrase " << i);
        // D1: +12 in A, 0 in B, +24 in A'; the selection is unchanged
        // D1, updated by point 4 (D-M2-44): the new winners of 10-11, 17-19 and 22 need +12
        // Point 5 (D-M2-45): phrase 10 is back to the winner 6, which needs no shift
        // Point 5b (D-M2-46): the chained motifs keep the register of their parents
        // Pacchetto 6b (D-M2-48): the sequenced melody of phrase 13 needs +12
        constexpr std::array<int, 24> kShift{12, 12, 12, 12, 12, 12, 12, 12, 0, 0, 0, 0, 0, 12, 0, 0, 24, 12, 12, 12, 12, 12, 12, 24};
        CHECK(t.vettoreRegisterShift == kShift[i]);
        CHECK_FALSE(t.vettoreRegisterUnmet);
        CHECK((t.winningCandidateId & 0xFFULL) == winnersF1[i]);
    }
}

TEST_CASE("Contract point 4: Pulso may rest only with an anchored beat 1 (R-MET-2, D-M2-44)", "[music_planner][role_masks]") {
    const MusicClock clock = probeClock();
    const auto phrases = MusicPlanner::makePlannerProbeV1Phrases(clock);
    struct Case { MetricState state; std::int32_t steps; bool delayCorpo; bool valid; };
    for (const Case c : {Case{MetricState::Ancorato, 0, false, true}, Case{MetricState::Ritorno, 0, false, true},
                         Case{MetricState::Spostato, 2, false, false}, Case{MetricState::Ancorato, 0, true, false}}) {
        PhrasePlan p = phrases[0];
        p.maskPulso = true;
        p.metricState = c.state;
        p.pulsoDisplacementSteps = c.steps;
        p.delayCorpoOnsetByOneBeat = c.delayCorpo;
        MusicPlanner planner({.runSeed = 1337ULL});
        std::vector<MusicIntentEvent> out;
        planner.planPhrase(p, clock, p.startFrame, 1, out, nullptr);
        INFO("state " << static_cast<int>(c.state) << " delayCorpo " << c.delayCorpo);
        CHECK((planner.decisionTraces().back().planViolation == HardConstraintViolation::None) == c.valid);
        if (c.valid) {
            CHECK(std::none_of(out.begin(), out.end(), [](const MusicIntentEvent& e) { return e.role == MusicRole::Pulso; }));
        }
    }

    // E3: every bar of every non-displaced fixture phrase has a Pulso or Corpo onset on beat 1
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const auto fx = MusicPlanner::makeFixtureM24V1Phrases(*optClock);
    const PlannedRun run = planFixtureForm(1337ULL);
    for (std::size_t i = 0; i < 24; ++i) {
        if (fx[i].metricState == MetricState::Spostato) continue;
        for (std::uint32_t b = 0; b < fx[i].barCount; ++b) {
            const std::uint64_t beat1 = optClock->frameAtBar(fx[i].startBar + b);
            INFO("phrase " << i << " bar " << b);
            CHECK(std::any_of(run.intents[i].begin(), run.intents[i].end(), [&](const MusicIntentEvent& e) {
                return (e.role == MusicRole::Pulso || e.role == MusicRole::Corpo) && e.sampleFrame == beat1;
            }));
        }
    }
}

TEST_CASE("Contract point 5: derivation chain with bounds and reprise, fixture-lineage-v1 (D-M2-45)", "[music_planner][motif_lineage]") {
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const auto phrases = MusicPlanner::makeFixtureM24V1Phrases(*optClock);
    const PlannedRun run = planFixtureForm(1337ULL);
    REQUIRE(run.traces.size() == 24);
    const Motif sectionA = MusicPlanner::makeFixtureM24V1Form().sections[0].sectionMotif;
    for (std::size_t i = 0; i < 24; ++i) {
        const auto& t = run.traces[i];
        INFO("phrase " << i);
        const MotifSource src = phrases[i].motifSource;
        // K1: declared origin, unless the drift bound restarted the phrase from the section motif
        if (src == MotifSource::SectionBase || t.lineageReset) {
            CHECK(t.baseSourcePhrase == -1);
        } else if (src == MotifSource::PreviousWinner) {
            CHECK(t.baseSourcePhrase == static_cast<std::int32_t>(i) - 1);
        } else {
            CHECK(t.baseSourcePhrase == 0); // A' recalls the opening of A
        }
        if (t.baseSourcePhrase >= 0) {
            CHECK(t.baseMotif == run.traces[static_cast<std::size_t>(t.baseSourcePhrase)].winningMotif);
        }
        // Resets: 12, 17, 21, 22 with point 5; only 17 with the chain operations of 5b (D-M2-46)
        CHECK(t.lineageReset == (i == 17));
    }
    // The section motif of A opens the piece; phrase 16 starts from the winner of phrase 0
    CHECK(run.traces[0].baseMotif == sectionA);
    CHECK(run.traces[16].baseMotif == run.traces[0].winningMotif);
}

TEST_CASE("Contract point 5b: chain operations are bounded and verifiable (D-M2-46)", "[music_planner][chain_ops]") {
    const Motif base = MusicPlanner::makeDorianBaseMotif(); // D F A G, four quarter notes
    // PassingOrnament on the last note: G splits, the passing tone moves one degree towards D (the next bar's first note)
    const Motif o = applyPassingOrnament(base, 3);
    REQUIRE(o.noteCount == 5);
    CHECK(o.notes[3].scaleDegree == 3);
    CHECK(o.notes[3].durationSteps == 2);
    CHECK(o.notes[4].stepOffset == 14);
    CHECK(o.notes[4].durationSteps == 2);
    CHECK(o.notes[4].scaleDegree == 2);
    CHECK_FALSE(o.notes[4].isAnchor);
    CHECK(o.parentMotifId == base.motifId);
    CHECK(verifyMotifTransformInvariants(base, o, MotifTransformKind::PassingOrnament, 3));
    // Repeated ornaments stop at kMaxChainMotifNotes notes and at 1-step notes
    Motif chain = base;
    for (int i = 0; i < 12; ++i) chain = applyPassingOrnament(chain, 3);
    CHECK(chain.noteCount <= kMaxChainMotifNotes);
    for (std::size_t i = 0; i < chain.noteCount; ++i) CHECK(chain.notes[i].durationSteps >= 1);
    const Motif full = applyPassingOrnament(chain, 0);
    CHECK(full.noteCount == chain.noteCount); // no qualifying note or full motif: unchanged
    CHECK(verifyMotifTransformInvariants(chain, full, MotifTransformKind::PassingOrnament, 0));
    // Liquidation drops the last non-anchor note (G) and lets A cover its span
    const Motif l = applyLiquidation(base);
    REQUIRE(l.noteCount == 3);
    CHECK(l.notes[2].scaleDegree == 4);
    CHECK(l.notes[2].durationSteps == 8);
    CHECK(verifyMotifTransformInvariants(base, l, MotifTransformKind::Liquidation, 0));
    // Two notes or fewer: unchanged, still valid
    const Motif l2 = applyLiquidation(applyLiquidation(l));
    CHECK(l2.noteCount == 2);
    CHECK(verifyMotifTransformInvariants(l2, applyLiquidation(l2), MotifTransformKind::Liquidation, 0));
    // Tampered results are rejected
    Motif bad = o;
    bad.notes[4].scaleDegree = 5;                       // not a step away
    CHECK_FALSE(verifyMotifTransformInvariants(base, bad, MotifTransformKind::PassingOrnament, 3));
    bad = o;
    bad.notes[4].durationSteps = 3;                     // spans do not add up
    CHECK_FALSE(verifyMotifTransformInvariants(base, bad, MotifTransformKind::PassingOrnament, 3));
    bad = l;
    bad.notes[2].durationSteps = 4;                     // gap left by the dropped note
    CHECK_FALSE(verifyMotifTransformInvariants(base, bad, MotifTransformKind::Liquidation, 0));
    CHECK_FALSE(verifyMotifTransformInvariants(base, o, MotifTransformKind::Liquidation, 0));
}

TEST_CASE("Contract point 6: the seed draws an authored path, reference untouched (D-M2-47)", "[music_planner][seed_variants]") {
    // S1: the reference factories are alternative 0 of every dimension
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const auto ref = MusicPlanner::makeFixtureM24V1Phrases(*optClock);
    const auto ref0 = MusicPlanner::makeFixtureM24V1Phrases(*optClock, kFixtureReferenceVariant);
    for (std::size_t i = 0; i < 24; ++i) {
        INFO("phrase " << i);
        CHECK(ref[i].maskTrama == ref0[i].maskTrama);
        CHECK(ref[i].maskPulso == ref0[i].maskPulso);
        CHECK(ref[i].metricState == ref0[i].metricState);
        CHECK(ref[i].baseMotifId == ref0[i].baseMotifId);
    }
    // S2: deterministic, depends on seed and policy only, on the Director stream
    CHECK(MusicPlanner::drawFixtureVariant(7, kPlannerPolicyVersion) == MusicPlanner::drawFixtureVariant(7, kPlannerPolicyVersion));

    for (std::uint64_t seed = 1; seed <= 64; ++seed) {
        const FixtureVariant v = MusicPlanner::drawFixtureVariant(seed, kPlannerPolicyVersion);
        CHECK(std::find(kVariantTramaEntries.begin(), kVariantTramaEntries.end(), v.aTramaEntry) != kVariantTramaEntries.end());
        CHECK(std::find(kVariantDisplacementStarts.begin(), kVariantDisplacementStarts.end(), v.bDisplacementStart) != kVariantDisplacementStarts.end());
        CHECK(std::find(kVariantKickRests.begin(), kVariantKickRests.end(), v.aPrimeKickRest) != kVariantKickRests.end());

    }
}

TEST_CASE("Contract point 6: all 256 paths of fixture-variants-v1 plan safely (D-M2-47)", "[music_planner][seed_variants][slow]") {
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const MusicClock& clock = *optClock;
    std::size_t planned = 0;
    for (const auto e : kVariantTramaEntries)
    for (const auto d : kVariantDisplacementStarts)
    for (const auto r : kVariantKickRests)
    for (const bool ma : {false, true})
    for (const bool mb : {false, true}) {
        const FixtureVariant v{.aTramaEntry = e, .bDisplacementStart = d, .aPrimeKickRest = r, .auraMotifA = ma, .auraMotifB = mb};
        const auto phrases = MusicPlanner::makeFixtureM24V1Phrases(clock, v);
        MusicPlanner planner({.runSeed = 1337ULL, .candidateCount = 8, .sampleRate = 48000});
        planner.setFormPlan(MusicPlanner::makeFixtureM24V1Form(v));
        std::vector<std::vector<MusicIntentEvent>> intents;
        for (const auto& p : phrases) {
            std::vector<MusicIntentEvent> out;
            planner.planPhrase(p, clock, 0, p.sectionIndex + 1ULL, out, nullptr);
            intents.push_back(out);
        }
        const auto& traces = planner.decisionTraces();
        REQUIRE(traces.size() == 24);
        INFO("variant e=" << int(e) << " d=" << int(d) << " r=" << int(r) << " A=" << ma << " B=" << mb);
        bool ok = true;
        for (std::size_t i = 0; i < 24; ++i) {
            const auto& t = traces[i];
            ok = ok && !t.fallbackTriggered && t.planViolation == HardConstraintViolation::None && !t.vettoreRegisterUnmet;
            if (phrases[i].metricState == MetricState::Spostato) continue;
            for (std::uint32_t b = 0; b < phrases[i].barCount; ++b) {
                const std::uint64_t beat1 = clock.frameAtBar(phrases[i].startBar + b);
                ok = ok && std::any_of(intents[i].begin(), intents[i].end(), [&](const MusicIntentEvent& ev) {
                    return (ev.role == MusicRole::Pulso || ev.role == MusicRole::Corpo) && ev.sampleFrame == beat1;
                });
            }
        }
        CHECK(ok);
        ++planned;
    }
    CHECK(planned == 256);
}

TEST_CASE("Pacchetto 6b: the phrase melody follows the chord roots (D-M2-48)", "[music_planner][phrase_melody]") {
    const auto optClock = MusicPlanner::makeFixtureM24V1Clock();
    REQUIRE(optClock.has_value());
    const auto phrases = MusicPlanner::makeFixtureM24V1Phrases(*optClock);
    // Offsets: A and A' 0, +3, -3, 0 (Dm G Am Dm); B 0, -2, -1, 0 (Gm Eb F Gm)
    for (std::size_t i = 0; i < 24; ++i) {
        INFO("phrase " << i);
        CHECK(phrases[i].melodyFollowsChords);
        const bool b = i >= 8 && i < 16;
        CHECK(melodySequenceOffset(phrases[i], 0) == 0);
        CHECK(melodySequenceOffset(phrases[i], 1) == (b ? -2 : 3));
        CHECK(melodySequenceOffset(phrases[i], 2) == (b ? -1 : -3));
        CHECK(melodySequenceOffset(phrases[i], 3) == 0);
    }
    PhrasePlan off = phrases[0];
    off.melodyFollowsChords = false;
    CHECK(melodySequenceOffset(off, 1) == 0);

    // T2: in at least 22 of 24 phrases at least 3 of the 4 bars have different Vettore pitch sequences
    const PlannedRun run = planFixtureForm(1337ULL);
    std::size_t phrasesWithMelody = 0;
    for (std::size_t i = 0; i < 24; ++i) {
        std::set<std::vector<float>> bars;
        for (std::uint32_t bar = 0; bar < phrases[i].barCount; ++bar) {
            const std::uint64_t a = optClock->frameAtBar(phrases[i].startBar + bar);
            const std::uint64_t z = optClock->frameAtBar(phrases[i].startBar + bar + 1);
            std::vector<float> pitches;
            for (const auto& e : run.intents[i]) {
                if (e.role == MusicRole::Vettore && e.sampleFrame >= a && e.sampleFrame < z) pitches.push_back(e.pitchHz);
            }
            bars.insert(pitches);
        }
        if (bars.size() >= 3) ++phrasesWithMelody;
        CHECK(run.traces[i].melodyFollowsChords);
    }
    CHECK(phrasesWithMelody >= 22);
}
