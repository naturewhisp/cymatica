#include "acao02_calibration.h"

#include "audio_engine.h"
#include "audio_probe.h"
#include "audio_scheduler.h"
#include "music_planner.h"
#include "plan_content_fingerprint.h"
#include "sha256.h"
#include "stft.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>

namespace cymatica::cacp {

namespace {

constexpr std::uint32_t kFs = 48000;
constexpr std::size_t kFixtureCaptureFrames = 8'900'000;      // > 8,825,200 frames rendered by fixture_probe_v1
constexpr std::uint64_t kCalibrationSeed = 1337;
constexpr std::uint64_t kSeedScanFirst = 1;
constexpr std::uint64_t kSeedScanLast = 32;
constexpr std::size_t kMaxVerificationSeeds = 3;

std::string num(double v, int precision = 10) {
    if (!std::isfinite(v)) return "null";
    std::ostringstream s;
    s << std::setprecision(precision) << v;
    return s.str();
}

std::string jsonEscape(const std::string& in) {
    std::string out;
    for (const char c : in) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            out += ' ';
        } else {
            out += c;
        }
    }
    return out;
}

// Renders isolated notes of one role through the real engine (offline), capturing stems and applied events.
// Returns the validity of the capture: every NoteOn Applied, stems covering the rendered frames, no overflow.
CaptureCheck renderSyntheticRole(audio::MusicRole role, const std::vector<SynthNote>& notes, StemCapture& cap,
                                 std::vector<AppliedEventRecord>& applied) {
    CaptureCheck check;
    cap.reset();
    applied.clear();
    audio::AudioEngine engine;
    if (!engine.initOffline({kFs, 2, 220.0f})) {
        check.probeFailure = "offline engine initialisation failed";
        return check;
    }
    AppliedEventLog log(audio::kEventChainLogCapacity);
    (void)engine.setAppliedEventLog(&log);
    (void)engine.setRoleStemSink(cap.sink());
    audio::AudioScheduler scheduler({.lookaheadFrames = 7200, .sampleRate = kFs});
    engine.sendCommand(audio::AudioCommand{.commandId = 1, .type = audio::AudioCommandType::Start, .targetSampleFrame = 0});
    std::uint64_t id = 1;
    double endS = 0.0;
    for (const auto& n : notes) {
        const audio::MusicIntentEvent e{.eventId = id++,
                                        .sampleFrame = static_cast<std::uint64_t>(std::llround(n.timeS * kFs)),
                                        .tick = 0,
                                        .transportEpoch = 1,
                                        .role = role,
                                        .pitchHz = n.pitchHz,
                                        .velocity = n.velocity,
                                        .durationFrames = static_cast<std::uint32_t>(std::llround(n.durationS * kFs)),
                                        .timbreParam = n.timbre};
        scheduler.scheduleIntent(e, 1);
        endS = (std::max)(endS, n.timeS + n.durationS);
    }
    constexpr std::uint32_t kTick = 400;
    const auto ticks = static_cast<std::uint64_t>(std::ceil((endS + 1.0) * kFs / kTick));
    std::vector<float> block(kTick * 2);
    for (std::uint64_t t = 0; t < ticks; ++t) {
        (void)scheduler.dispatchDueEvents(t * kTick, engine);
        engine.processBlock(block.data(), kTick);
        audio::AudioCommandAck ack{};
        while (engine.pollAck(ack)) {}
    }
    (void)engine.setRoleStemSink(nullptr);
    (void)engine.setAppliedEventLog(nullptr);
    applied.assign(log.records().begin(), log.records().end());
    engine.shutdown();

    std::size_t appliedNoteOns = 0;
    for (const auto& rec : applied) {
        if (rec.id.type == audio::AudioEventType::NoteOn && rec.id.role == role &&
            rec.disposition == audio::EventDisposition::Applied) {
            ++appliedNoteOns;
        }
    }
    check.rendered = true;
    check.probePassed = (appliedNoteOns == notes.size());
    if (!check.probePassed) {
        check.probeFailure = std::to_string(appliedNoteOns) + " of " + std::to_string(notes.size()) + " NoteOn applied";
    }
    check.expectedFrames = static_cast<std::size_t>(ticks * kTick);
    check.stemFrames = cap.frames();
    check.stemOverflowFrames = cap.overflowFrames();
    check.appliedOverflow = log.overflow();
    return check;
}

// Capture check of a scenario probe render (fixture or planner): the probe verdict plus the stem coverage
CaptureCheck probeCaptureCheck(bool passed, const std::string& failure, std::uint64_t expectedFrames,
                               const StemCapture& cap, std::uint64_t appliedOverflow) {
    CaptureCheck check;
    check.rendered = true;
    check.probePassed = passed;
    check.probeFailure = failure;
    check.expectedFrames = static_cast<std::size_t>(expectedFrames);
    check.stemFrames = cap.frames();
    check.stemOverflowFrames = cap.overflowFrames();
    check.appliedOverflow = appliedOverflow;
    return check;
}

// Set A (intrinsic latency): 24 notes per role, every 0.5 s, fixed pitch, velocity and timbre
std::vector<SynthNote> syntheticSetA(std::size_t role) {
    static constexpr std::array<float, kRoleCount> kPitch{55.0f, 220.0f, 440.0f, 660.0f};
    static constexpr std::array<double, kRoleCount> kDur{0.12, 0.40, 0.25, 0.30};
    std::vector<SynthNote> v;
    for (int i = 0; i < 24; ++i) v.push_back({0.25 + 0.5 * i, kPitch[role], 0.8f, kDur[role], 0.5f});
    return v;
}

// Set B (verification): 40 notes per role, irregular intervals, two-octave pitches, varied velocity and timbre
std::vector<SynthNote> syntheticSetB(std::size_t role) {
    static constexpr std::array<float, kRoleCount> kBase{45.0f, 130.81f, 261.63f, 392.0f};
    static constexpr std::array<double, 8> kInterval{0.18, 0.31, 0.45, 0.27, 0.62, 0.22, 0.38, 0.70};
    static constexpr std::array<int, 8> kSemitone{0, 7, 3, 12, 5, 10, 2, 15};
    static constexpr std::array<float, 6> kVel{0.5f, 0.9f, 0.7f, 1.0f, 0.6f, 0.8f};
    static constexpr std::array<float, 5> kTimbre{0.2f, 0.8f, 0.5f, 0.9f, 0.3f};
    std::vector<SynthNote> v;
    double t = 0.3;
    for (int i = 0; i < 40; ++i) {
        const double interval = kInterval[static_cast<std::size_t>(i) % kInterval.size()];
        const float pitch = kBase[role] * std::pow(2.0f, static_cast<float>(kSemitone[static_cast<std::size_t>(i) % 8]) / 12.0f);
        v.push_back({t, pitch, kVel[static_cast<std::size_t>(i) % kVel.size()], 0.6 * interval,
                     kTimbre[static_cast<std::size_t>(i) % kTimbre.size()]});
        t += interval;
    }
    return v;
}

RoleSetEvaluation toRoleSet(const RoleOnsetEvaluation& e) {
    RoleSetEvaluation r;
    r.references = e.references;
    r.detections = e.detections;
    if (e.status != AnalysisStatus::Ok) {
        r.status = analysisStatusName(e.status);
        return r;
    }
    if (e.references == 0) {
        r.status = "NO_REFERENCES";
        return r;
    }
    r.precision50 = e.at50.precision; r.recall50 = e.at50.recall; r.f50 = e.at50.fMeasure;
    r.precision25 = e.at25.precision; r.recall25 = e.at25.recall; r.f25 = e.at25.fMeasure;
    r.errMedianMs = e.errors.medianS * 1000.0;
    r.errP05Ms = e.errors.p05S * 1000.0;
    r.errP95Ms = e.errors.p95S * 1000.0;
    r.unmatched = e.unmatchedLag.pairs;
    r.releaseDetections = e.releaseDetections;
    r.precisionExclReleases = e.precisionExclReleases;
    r.unmatchedLagMedianMs = e.unmatchedLag.medianS * 1000.0;
    r.unmatchedLagP05Ms = e.unmatchedLag.p05S * 1000.0;
    r.unmatchedLagP95Ms = e.unmatchedLag.p95S * 1000.0;
    r.status = "MEASURED";
    return r;
}

std::array<RoleSetEvaluation, kRoleCount> evaluateCapture(const StemCapture& cap, const std::vector<AppliedEventRecord>& applied,
                                                          const std::array<RoleOnsetProfile, kRoleCount>& profile) {
    std::array<RoleSetEvaluation, kRoleCount> out{};
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        const auto refs = roleReferenceOnsetsS(applied, static_cast<audio::MusicRole>(r), kFs);
        const auto rel = roleReleaseTimesS(applied, static_cast<audio::MusicRole>(r), kFs);
        out[r] = toRoleSet(evaluateRoleOnsets(cap.stem(r), refs, profile[r], kFs, rel));
    }
    return out;
}

audio::MusicalContentFingerprint fixturePlanFingerprint(std::uint64_t seed) {
    const auto clock = audio::MusicPlanner::makeFixtureM24V1Clock();
    if (!clock) return {};
    const auto phrases = audio::MusicPlanner::makeFixtureM24V1Phrases(*clock);
    audio::MusicPlanner planner({.runSeed = seed, .candidateCount = 8, .sampleRate = kFs});
    planner.setFormPlan(audio::MusicPlanner::makeFixtureM24V1Form());
    std::vector<std::vector<audio::MusicIntentEvent>> intents;
    for (const auto& p : phrases) {
        std::vector<audio::MusicIntentEvent> out;
        planner.planPhrase(p, *clock, 0, p.sectionIndex + 1ULL, out, nullptr);
        intents.push_back(std::move(out));
    }
    return audio::musicalContentFingerprint(intents, planner.plannedNoteOffs(), kFs);
}

} // namespace

std::array<RoleSetEvaluation, kRoleCount> evaluateStemCapture(const StemCapture& cap, const std::vector<AppliedEventRecord>& applied,
                                                              const std::array<RoleOnsetProfile, kRoleCount>& profile) {
    return evaluateCapture(cap, applied, profile);
}

CaptureCheck stemProbeCaptureCheck(bool passed, const std::string& failure, std::uint64_t expectedFrames, const StemCapture& cap,
                                   std::uint64_t appliedOverflow) {
    return probeCaptureCheck(passed, failure, expectedFrames, cap, appliedOverflow);
}

std::string captureInvalidReason(const CaptureCheck& c) {
    std::ostringstream s;
    if (!c.rendered) s << "render not executed" << (c.probeFailure.empty() ? "" : " (" + c.probeFailure + ")") << "; ";
    if (c.rendered && !c.probePassed) s << "probe failed: " << c.probeFailure << "; ";
    if (c.rendered && (c.expectedFrames == 0 || c.stemFrames != c.expectedFrames)) {
        s << "stems cover " << c.stemFrames << " of " << c.expectedFrames << " frames; ";
    }
    if (c.stemOverflowFrames != 0) s << "stem overflow " << c.stemOverflowFrames << " frames; ";
    if (c.appliedOverflow != 0) s << "applied-event log overflow " << c.appliedOverflow << "; ";
    return s.str();
}

std::string roleAnalysisInvalidReason(const RoleSetEvaluation& e) {
    if (e.status == "MEASURED" || e.status == "NO_REFERENCES") return {};
    return "analysis status " + e.status;
}

namespace {

// Reasons of the invalid role analyses of a set, "" when every role is MEASURED or NO_REFERENCES
std::string rolesInvalidReason(const std::array<RoleSetEvaluation, kRoleCount>& roles) {
    std::string reasons;
    for (std::size_t i = 0; i < kRoleCount; ++i) {
        const std::string why = roleAnalysisInvalidReason(roles[i]);
        if (!why.empty()) reasons += std::string(kRoleNames[i]) + ": " + why + "; ";
    }
    return reasons;
}

} // namespace

VerificationSet verificationSetFromCaptures(std::string name, const std::vector<CaptureCheck>& checks,
                                            const std::array<RoleSetEvaluation, kRoleCount>& roles) {
    VerificationSet vs{std::move(name), "MEASURED", "", roles, false, false};
    std::string reasons;
    for (const auto& c : checks) reasons += captureInvalidReason(c);
    if (checks.empty()) reasons = "no capture recorded; ";
    if (!reasons.empty()) {
        vs.status = "INCONCLUSIVE";
        vs.note = "invalid capture: " + reasons;
        vs.invalidCapture = true;
        vs.roles = {}; // no usable scores
        return vs;
    }
    const std::string analysis = rolesInvalidReason(roles);
    if (!analysis.empty()) {
        vs.status = "INCONCLUSIVE";
        vs.note = "invalid analysis: " + analysis;
        vs.invalidAnalysis = true; // role statuses kept as the recorded reason; no role contributes
    }
    return vs;
}

void finalizeAcao02Status(Acao02Result& r) {
    r.inconclusiveReasons.clear();
    auto reason = [&](std::string text) { r.inconclusiveReasons.push_back(std::move(text)); };

    if (r.intrinsicCaptures.size() != kRoleCount) reason("intrinsic latency: missing captures");
    for (std::size_t i = 0; i < r.intrinsicCaptures.size(); ++i) {
        const std::string why = captureInvalidReason(r.intrinsicCaptures[i]);
        if (!why.empty()) reason("intrinsic latency " + std::string(kRoleNames[i % kRoleCount]) + ": " + why);
    }
    // Intrinsic-latency analyses, checked separately from their captures (DIF-5c-R2-01)
    const std::string intrinsicWhy = rolesInvalidReason(r.intrinsic);
    if (!intrinsicWhy.empty()) reason("intrinsic latency analysis: " + intrinsicWhy);
    const std::string calWhy = captureInvalidReason(r.calibrationCapture);
    if (!calWhy.empty()) reason("calibration capture (seed 1337): " + calWhy);
    if (!r.fixturePassed) reason("calibration fixture probe failed");
    if (!r.calibrationAnalysisOk) reason("calibration analysis failed: " + r.failureReason);
    const std::string calScoresWhy = rolesInvalidReason(r.calibrationScores);
    if (!calScoresWhy.empty()) reason("calibration scores (seed 1337): " + calScoresWhy);
    if (r.reconstructionStatus != "OK" || r.reconstructionMismatches != 0) {
        reason("bus-mix reconstruction " + r.reconstructionStatus + ", " + std::to_string(r.reconstructionMismatches) +
               " mismatched samples");
    }
    for (const auto& why : r.labeledCalibrationFailures) reason("labelled calibration " + why);
    if (!r.profileFrozen) {
        reason("profile not frozen: verification not run");
    } else if (!r.calibratedEqualsFrozen) {
        reason("calibrated profile " + r.calibratedSha256 + " != frozen " + r.frozenSha256 +
               ": verification measures kept as diagnostic only");
    }
    bool anyMeasuredSet = false;
    for (auto& vs : r.verification) {
        // Re-check the role analyses of every MEASURED set: a set is never trusted on its status alone
        if (vs.status == "MEASURED" && !vs.invalidCapture) {
            const std::string analysis = rolesInvalidReason(vs.roles);
            if (!analysis.empty()) {
                vs.status = "INCONCLUSIVE";
                vs.note = "invalid analysis: " + analysis;
                vs.invalidAnalysis = true;
            }
        }
        if (vs.invalidCapture || vs.invalidAnalysis) reason("verification set " + vs.name + ": " + vs.note);
        if (vs.status == "MEASURED" && !vs.invalidCapture && !vs.invalidAnalysis) anyMeasuredSet = true;
    }
    if (r.profileFrozen && !anyMeasuredSet) reason("no verification set measured on valid data");

    r.status = r.inconclusiveReasons.empty() ? "MEASURED" : "INCONCLUSIVE";
    r.verificationStatus = r.status;

    // Proposed thresholds: worst measured verification value minus 0.05, rounded down to 0.05 (D-M2-16)
    r.thresholdsStatus = (r.status == "MEASURED") ? "PROPOSED" : "NOT_PROPOSED";
    for (std::size_t role = 0; role < kRoleCount; ++role) {
        double minR = 2.0, minP = 2.0;
        if (r.status == "MEASURED") {
            for (const auto& vs : r.verification) {
                if (vs.invalidCapture || vs.invalidAnalysis || vs.status != "MEASURED" ||
                    vs.roles[role].status != "MEASURED") {
                    continue; // NO_REFERENCES: no evidence for this role, never a zero score
                }
                minR = (std::min)(minR, vs.roles[role].recall50);
                minP = (std::min)(minP, vs.roles[role].precision50);
            }
        }
        r.proposedRecall[role] = minR > 1.5 ? std::nan("") : (std::max)(0.0, std::floor((minR - 0.05) * 20.0) / 20.0);
        r.proposedPrecision[role] = minP > 1.5 ? std::nan("") : (std::max)(0.0, std::floor((minP - 0.05) * 20.0) / 20.0);
    }
}

LabeledCalibrationPoint labeledCalibrationPoint(std::span<const double> attacksS, std::span<const double> releasesS,
                                                std::span<const double> estimatesS, double delta, OffsetWindow window,
                                                std::vector<double>* keptCorrectedOut) {
    LabeledCalibrationPoint p;
    p.delta = delta;
    p.detections = estimatesS.size();
    std::vector<double> attacks(attacksS.begin(), attacksS.end()), releases(releasesS.begin(), releasesS.end());
    std::sort(attacks.begin(), attacks.end());
    std::sort(releases.begin(), releases.end());
    const auto nearest = [](const std::vector<double>& v, double t) {
        double best = std::numeric_limits<double>::infinity(), at = 0.0;
        const auto it = std::lower_bound(v.begin(), v.end(), t);
        if (it != v.end() && std::abs(*it - t) < best) { best = std::abs(*it - t); at = *it; }
        if (it != v.begin() && std::abs(*(it - 1) - t) < best) { best = std::abs(*(it - 1) - t); at = *(it - 1); }
        return std::pair<double, double>{best, at};
    };
    const double centre = 0.5 * (window.loS + window.hiS);
    std::vector<double> attackErrors, keptRaw;
    for (const double e : estimatesS) {
        const double t = e - centre;
        const auto [da, a] = nearest(attacks, t);
        const auto [dr, rl] = nearest(releases, t);
        (void)rl;
        if (da <= kLabelToleranceS && da <= dr) {
            ++p.attackLabelled;
            attackErrors.push_back(e - a);
            keptRaw.push_back(e);
        } else if (dr <= kLabelToleranceS) {
            ++p.releaseLabelled;
        } else {
            ++p.falsePositives;
            keptRaw.push_back(e);
        }
    }
    if (attackErrors.empty()) {
        p.offsetS = std::numeric_limits<double>::quiet_NaN();
        return p;
    }
    std::sort(attackErrors.begin(), attackErrors.end());
    const std::size_t n = attackErrors.size();
    p.offsetS = (n % 2 == 1) ? attackErrors[n / 2] : 0.5 * (attackErrors[n / 2 - 1] + attackErrors[n / 2]);
    p.admissible = p.offsetS >= window.loS && p.offsetS <= window.hiS;
    std::vector<double> corrected = keptRaw;
    for (auto& t : corrected) t -= p.offsetS;
    const OnsetScore sc = matchOnsetsMaxCardinality(attacks, corrected, 0.050);
    if (keptCorrectedOut != nullptr) *keptCorrectedOut = corrected;
    p.matches = sc.matches;
    p.attackRecall = attacks.empty() ? 0.0 : static_cast<double>(sc.matches) / static_cast<double>(attacks.size());
    p.precision = corrected.empty() ? 0.0 : static_cast<double>(sc.matches) / static_cast<double>(corrected.size());
    p.f = (p.precision + p.attackRecall) > 0.0 ? 2.0 * p.precision * p.attackRecall / (p.precision + p.attackRecall) : 0.0;
    return p;
}

std::optional<LabeledCalibrationPoint> chooseLabeledPoint(std::span<const LabeledCalibrationPoint> points) {
    std::optional<LabeledCalibrationPoint> best;
    for (const auto& p : points) {
        if (!p.admissible) continue;
        if (!best || p.f > best->f + 1e-9 || (std::abs(p.f - best->f) <= 1e-9 && p.delta > best->delta)) best = p;
    }
    return best;
}

std::vector<SynthNote> syntheticNotesSetA(std::size_t role) { return syntheticSetA(role); }
std::vector<SynthNote> syntheticNotesSetB(std::size_t role) { return syntheticSetB(role); }

std::optional<FrozenStemProfile> frozenStemProfileV1() noexcept {
    // Frozen 2026-10-29 from the first calibration run on seed 1337 (declared rule, no verification data seen):
    // per role {delta, offset in s}; SHA-256 of the canonical text recorded in the 5c dossier.
    FrozenStemProfile p{};
    p.roles = {{{0.30, -0.01166666667},   // pulso
                {0.30, -0.01066666667},   // corpo
                {0.20, +0.009958333333},  // trama
                {0.20, -0.009333333333}}}; // vettore
    return p;
}

std::optional<FrozenStemProfile> frozenStemProfileV2() noexcept {
    // M2.5.5 E2 (2026-12-02, docs/research/M2_5_5_E2_Recalibration_Preregistration.md): the unchanged M2.4 procedure on
    // the content frozen by ADR-0009 D-M2-61 (commit 3955e70), seed 1337. SHA-256 37fb44b6... locked by a test.
    FrozenStemProfile p{};
    p.roles = {{{0.30, -0.0125625},          // pulso
                {0.30, +0.004208333333},     // corpo (bass included, D-M2-57)
                {0.30, +0.0109375},          // trama
                {0.30, -0.009895833333}}};   // vettore
    p.version = "stem_onset_profile_v2";
    return p;
}

std::string stemProfileSha256(const std::array<RoleOnsetProfile, kRoleCount>& roles) {
    std::ostringstream s;
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        s << kRoleNames[r] << ' ' << std::fixed << std::setprecision(4) << roles[r].delta << ' '
          << std::llround(roles[r].offsetS * 1e6) << '\n';
    }
    return sha256Hex(std::string_view(s.str()));
}

Acao02Result runAcao02V1(const std::string& outputDir, bool writeFiles) {
    Acao02Result r;
    StemCapture cap(kFixtureCaptureFrames);
    r.stemBytes = cap.bytesAllocated();

    // ---- a. intrinsic latency on synthetic set A (delta 0.10, no offset) ----
    {
        std::vector<AppliedEventRecord> applied;
        for (std::size_t role = 0; role < kRoleCount; ++role) {
            r.intrinsicCaptures.push_back(renderSyntheticRole(static_cast<audio::MusicRole>(role), syntheticSetA(role), cap, applied));
            if (!captureInvalidReason(r.intrinsicCaptures.back()).empty()) continue; // no scores on invalid data
            const auto refs = roleReferenceOnsetsS(applied, static_cast<audio::MusicRole>(role), kFs);
            const auto rel = roleReleaseTimesS(applied, static_cast<audio::MusicRole>(role), kFs);
            r.intrinsic[role] = toRoleSet(evaluateRoleOnsets(cap.stem(role), refs, RoleOnsetProfile{0.10, 0.0}, kFs, rel));
        }
    }

    // ---- b. calibration on fixture-m2-4-v1, seed 1337 ----
    std::vector<AppliedEventRecord> applied1337;
    std::array<std::vector<std::vector<double>>, kRoleCount> oracleLists{};   // raw detections per delta (oracle export)
    {
        cap.reset();
        std::uint64_t appliedOverflow = 0;
        audio::ProbeAnalysisCapture pc{};
        pc.fixtureSeed = kCalibrationSeed;
        pc.stems = cap.sink();
        pc.applied = &applied1337;
        pc.appliedOverflow = &appliedOverflow;
        const auto fixture = audio::runFixtureProbeV1Offline(outputDir, false, audio::FixtureInjectedFault::None, &pc);
        r.fixturePassed = fixture.passed;
        r.calibrationCapture = probeCaptureCheck(fixture.passed, fixture.failureReason, fixture.requestedSampleFrames, cap,
                                                 appliedOverflow);
        r.stemFrames = cap.frames();
        r.stemOverflowFrames = cap.overflowFrames();

        // e. reconstruction and Trama presence per phrase of section A (measured on the stem PCM)
        const ReconstructionResult rec = reconstructBusMix(cap);
        r.reconstructionStatus = analysisStatusName(rec.status);
        r.reconstructionMismatches = rec.mismatchedSamples;
        r.reconstructionMaxAbsError = rec.maxAbsError;
        for (std::size_t p = 0; p < 8; ++p) {
            const auto pres = measureStemPresence(cap.stem(2), p * 384000, (p + 1) * 384000);
            r.tramaPresenceA[p] = pres.exactSilence ? "EXACT_SILENCE" : analysisStatusName(pres.status);
            r.tramaPeakDbfsA[p] = pres.exactSilence ? -1.0e9 : pres.peakDbfs;
        }

        r.calibrationAnalysisOk = true;
        for (std::size_t role = 0; role < kRoleCount; ++role) {
            const auto refs = roleReferenceOnsetsS(applied1337, static_cast<audio::MusicRole>(role), kFs);
            const std::vector<float> mono = monoFromStereo(cap.stem(role));
            const MagnitudeSpectrogram mag = stftMagnitude(mono);
            const NoveltyCurve nov = spectralFluxNovelty(mag, OnsetParams{}.logGamma);
            if (nov.status != AnalysisStatus::Ok) {
                r.failureReason += std::string(kRoleNames[role]) + " calibration novelty status " +
                                   analysisStatusName(nov.status) + "; ";
                r.calibrationAnalysisOk = false;
                continue;
            }
            CalibrationGridPoint best{};
            bool haveBest = false;
            for (const double delta : kCalibrationDeltas) {
                OnsetParams p{};
                p.delta = delta;
                const OnsetFrames fr = pickOnsetFrames(nov.values, p, kDescriptorsV1Stft, kFs);
                std::vector<double> est;
                for (const auto f : fr.frames) est.push_back(frameCentreSeconds(f, kDescriptorsV1Stft, kFs));
                const SignedErrorStats raw = nearestSignedErrors(refs, est);
                std::vector<double> corrected = est;
                for (auto& t : corrected) t -= raw.medianS;
                const OnsetScore sc = matchOnsetsMaxCardinality(refs, corrected, 0.050);
                const CalibrationGridPoint pt{delta, raw.medianS, est.size(), sc.matches, sc.precision, sc.recall, sc.fMeasure};
                r.grid[role].push_back(pt);
                if (!haveBest || pt.f > best.f + 1e-9 || (std::abs(pt.f - best.f) <= 1e-9 && pt.delta > best.delta)) {
                    best = pt;
                    haveBest = true;
                }
            }
            r.previousProcedureChoice[role] = RoleOnsetProfile{best.delta, best.offsetS};
            // Package 1: labelled events and bounded offset (the choice of record)
            const double intrinsicS = r.intrinsic[role].errMedianMs / 1000.0;
            r.offsetWindow[role] = OffsetWindow{intrinsicS - kLabeledOffsetMarginS, intrinsicS + kLabeledOffsetMarginS};
            const auto releases = roleReleaseTimesS(applied1337, static_cast<audio::MusicRole>(role), kFs);
            for (const double delta : kCalibrationDeltas) {
                OnsetParams p{};
                p.delta = delta;
                const OnsetFrames fr = pickOnsetFrames(nov.values, p, kDescriptorsV1Stft, kFs);
                std::vector<double> est;
                for (const auto f : fr.frames) est.push_back(frameCentreSeconds(f, kDescriptorsV1Stft, kFs));
                r.labeledGrid[role].push_back(labeledCalibrationPoint(refs, releases, est, delta, r.offsetWindow[role]));
                if (writeFiles) oracleLists[role].push_back(std::move(est));
            }
            if (const auto chosen = chooseLabeledPoint(r.labeledGrid[role])) {
                r.calibrated[role] = RoleOnsetProfile{chosen->delta, chosen->offsetS};
                if (writeFiles) {
                    // V5 oracle export: attacks and the kept, offset-corrected detections at the chosen delta
                    for (std::size_t i = 0; i < kCalibrationDeltas.size(); ++i) {
                        if (kCalibrationDeltas[i] != chosen->delta) continue;
                        std::vector<double> kept;
                        (void)labeledCalibrationPoint(refs, releases, oracleLists[role][i], chosen->delta, r.offsetWindow[role], &kept);
                        namespace fs = std::filesystem;
                        std::error_code ec;
                        const fs::path dir = fs::path(outputDir) / "acao02_v1_oracle";
                        fs::create_directories(dir, ec);
                        std::ofstream o(dir / (std::string(kRoleNames[role]) + ".csv"));
                        o << std::setprecision(17) << "kind,time_s\n";
                        for (const double t : refs) o << "reference," << t << "\n";
                        for (const double t : kept) o << "estimate," << t << "\n";
                        o << "# matches," << chosen->matches << "\n";
                    }
                }
            } else {
                r.calibrated[role] = r.previousProcedureChoice[role];
                r.labeledCalibrationFailures.push_back(std::string(kRoleNames[role]) +
                                                       ": no admissible labelled calibration point (offset window)");
            }
        }
        r.calibratedSha256 = stemProfileSha256(r.calibrated);
        r.calibrationScores = evaluateCapture(cap, applied1337, r.calibrated);
    }

    // ---- c. frozen profile (v2 since M2.5.5 E2: the content frozen by D-M2-61) ----
    const auto frozen = frozenStemProfileV2();
    r.profileFrozen = frozen.has_value();
    if (frozen) {
        r.frozenSha256 = stemProfileSha256(frozen->roles);
        r.calibratedEqualsFrozen = (r.frozenSha256 == r.calibratedSha256);
    }

    // ---- d. verification (frozen profile only) ----
    for (std::uint64_t s = kSeedScanFirst; s <= kSeedScanLast; ++s) r.scannedSeeds.push_back(s);
    {
        const auto base = fixturePlanFingerprint(kCalibrationSeed);
        std::map<std::uint64_t, int> unique;
        unique[base.hash] = 1;
        for (const auto s : r.scannedSeeds) {
            const auto fp = fixturePlanFingerprint(s);
            if (!fp.valid) continue;
            unique[fp.hash] = 1;
            if (!fp.sameContent(base)) r.distinctSeeds.push_back(s);
        }
        r.distinctFingerprints = unique.size();
    }
    if (frozen) {
        // (1) fixture seeds with a different musical content
        if (r.distinctSeeds.empty()) {
            VerificationSet vs{"fixture_other_seeds", "INCONCLUSIVE",
                               "no scanned seed produces a musical content different from seed 1337", {}};
            r.verification.push_back(vs);
        }
        for (std::size_t i = 0; i < r.distinctSeeds.size() && i < kMaxVerificationSeeds; ++i) {
            cap.reset();
            std::vector<AppliedEventRecord> applied;
            std::uint64_t appliedOverflow = 0;
            audio::ProbeAnalysisCapture pc{};
            pc.fixtureSeed = r.distinctSeeds[i];
            pc.stems = cap.sink();
            pc.applied = &applied;
            pc.appliedOverflow = &appliedOverflow;
            const auto probe = audio::runFixtureProbeV1Offline(outputDir, false, audio::FixtureInjectedFault::None, &pc);
            const CaptureCheck check = probeCaptureCheck(probe.passed, probe.failureReason, probe.requestedSampleFrames,
                                                         cap, appliedOverflow);
            const bool valid = captureInvalidReason(check).empty();
            r.verification.push_back(verificationSetFromCaptures(
                "fixture_seed_" + std::to_string(r.distinctSeeds[i]), {check},
                valid ? evaluateCapture(cap, applied, frozen->roles) : std::array<RoleSetEvaluation, kRoleCount>{}));
        }
        // (2) planner_probe_v1
        {
            cap.reset();
            std::vector<AppliedEventRecord> applied;
            std::uint64_t appliedOverflow = 0;
            audio::ProbeAnalysisCapture pc{};
            pc.stems = cap.sink();
            pc.applied = &applied;
            pc.appliedOverflow = &appliedOverflow;
            const auto probe = audio::runPlannerProbeV1Offline(outputDir, false, &pc);
            const CaptureCheck check = probeCaptureCheck(probe.passed, probe.failureReason, probe.totalCapturedFrames,
                                                         cap, appliedOverflow);
            const bool valid = captureInvalidReason(check).empty();
            r.verification.push_back(verificationSetFromCaptures(
                "planner_probe_v1", {check},
                valid ? evaluateCapture(cap, applied, frozen->roles) : std::array<RoleSetEvaluation, kRoleCount>{}));
        }
        // (3) synthetic set B
        {
            std::array<RoleSetEvaluation, kRoleCount> roles{};
            std::vector<CaptureCheck> checks;
            std::vector<AppliedEventRecord> applied;
            for (std::size_t role = 0; role < kRoleCount; ++role) {
                checks.push_back(renderSyntheticRole(static_cast<audio::MusicRole>(role), syntheticSetB(role), cap, applied));
                if (!captureInvalidReason(checks.back()).empty()) continue;
                const auto refs = roleReferenceOnsetsS(applied, static_cast<audio::MusicRole>(role), kFs);
                const auto rel = roleReleaseTimesS(applied, static_cast<audio::MusicRole>(role), kFs);
                roles[role] = toRoleSet(evaluateRoleOnsets(cap.stem(role), refs, frozen->roles[role], kFs, rel));
            }
            r.verification.push_back(verificationSetFromCaptures("synthetic_set_b", checks, roles));
        }
    }

    r.completed = true;
    finalizeAcao02Status(r);

    if (writeFiles) {
        std::error_code ec;
        std::filesystem::create_directories(outputDir, ec);
        r.manifestFilePath = (std::filesystem::path(outputDir) / "acao02_v1_manifest.json").lexically_normal().string();
        std::ofstream mf(r.manifestFilePath);
        r.manifestWriteSuccess = mf.is_open();
        if (r.manifestWriteSuccess) {
            mf << r.toJson();
            r.manifestWriteSuccess = mf.good();
        }
    }
    return r;
}

namespace {

void writeRoleSet(std::ostringstream& s, const RoleSetEvaluation& e) {
    s << "{\"status\": \"" << e.status << "\", \"references\": " << e.references << ", \"detections\": " << e.detections
      << ", \"p50\": " << num(e.precision50) << ", \"r50\": " << num(e.recall50) << ", \"f50\": " << num(e.f50)
      << ", \"p25\": " << num(e.precision25) << ", \"r25\": " << num(e.recall25) << ", \"f25\": " << num(e.f25)
      << ", \"err_median_ms\": " << num(e.errMedianMs) << ", \"err_p05_ms\": " << num(e.errP05Ms)
      << ", \"err_p95_ms\": " << num(e.errP95Ms) << ", \"unmatched\": " << e.unmatched
      << ", \"release_detections\": " << e.releaseDetections << ", \"precision_excl_releases_50\": " << num(e.precisionExclReleases)
      << ", \"unmatched_lag_ms\": {\"median\": " << num(e.unmatchedLagMedianMs) << ", \"p05\": " << num(e.unmatchedLagP05Ms)
      << ", \"p95\": " << num(e.unmatchedLagP95Ms) << "}}";
}

void writeRoles(std::ostringstream& s, const std::array<RoleSetEvaluation, kRoleCount>& roles, const char* indent) {
    s << "{\n";
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        s << indent << "  \"" << kRoleNames[r] << "\": ";
        writeRoleSet(s, roles[r]);
        s << (r + 1 < kRoleCount ? ",\n" : "\n");
    }
    s << indent << "}";
}

} // namespace

std::string Acao02Result::toJson() const {
    std::ostringstream s;
    s << "{\n";
    s << "  \"manifest_version\": \"1.0\",\n";
    s << "  \"scenario\": \"acao02_v1\",\n";
    s << "  \"build_id\": \"" << CYMATICA_BUILD_ID << "\",\n";
    s << "  \"verdict\": \"" << status << "\",\n";
    s << "  \"inconclusive_reasons\": [";
    for (std::size_t i = 0; i < inconclusiveReasons.size(); ++i) {
        s << "\"" << jsonEscape(inconclusiveReasons[i]) << "\"" << (i + 1 < inconclusiveReasons.size() ? ", " : "");
    }
    s << "],\n";
    s << "  \"gate\": false,\n";
    s << "  \"descriptors_version\": \"descriptors_v1\",\n";
    s << "  \"tolerances_ms\": {\"primary\": 50, \"diagnostic\": 25, \"calibration_window\": 100},\n";
    s << "  \"calibration_deltas\": [";
    for (std::size_t i = 0; i < kCalibrationDeltas.size(); ++i) s << num(kCalibrationDeltas[i]) << (i + 1 < kCalibrationDeltas.size() ? ", " : "");
    s << "],\n";
    s << "  \"intrinsic_latency_set_a\": ";
    writeRoles(s, intrinsic, "  ");
    s << ",\n  \"intrinsic_captures_valid\": " << (intrinsicCaptures.size() == kRoleCount &&
                                                   std::all_of(intrinsicCaptures.begin(), intrinsicCaptures.end(),
                                                               [](const CaptureCheck& c) { return captureInvalidReason(c).empty(); })
                                                   ? "true" : "false");
    s << ",\n  \"calibration\": {\n    \"seed\": 1337, \"fixture_passed\": " << (fixturePassed ? "true" : "false")
      << ", \"capture_valid\": " << (captureInvalidReason(calibrationCapture).empty() ? "true" : "false")
      << ", \"analysis_ok\": " << (calibrationAnalysisOk ? "true" : "false") << ",\n";
    s << "    \"grid\": {\n";
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        s << "      \"" << kRoleNames[r] << "\": [";
        for (std::size_t i = 0; i < grid[r].size(); ++i) {
            const auto& g = grid[r][i];
            s << "{\"delta\": " << num(g.delta) << ", \"offset_ms\": " << num(g.offsetS * 1000.0) << ", \"detections\": "
              << g.detections << ", \"pairs\": " << g.pairs << ", \"p\": " << num(g.precision) << ", \"r\": " << num(g.recall)
              << ", \"f\": " << num(g.f) << "}" << (i + 1 < grid[r].size() ? ", " : "");
        }
        s << "]" << (r + 1 < kRoleCount ? ",\n" : "\n");
    }
    s << "    },\n    \"labelled_calibration\": {\n";
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        s << "      \"" << kRoleNames[r] << "\": {\"window_ms\": [" << num(offsetWindow[r].loS * 1000.0) << ", "
          << num(offsetWindow[r].hiS * 1000.0) << "], \"previous_procedure_choice\": {\"delta\": " << num(previousProcedureChoice[r].delta)
          << ", \"offset_ms\": " << num(previousProcedureChoice[r].offsetS * 1000.0) << "}, \"grid\": [";
        for (std::size_t i = 0; i < labeledGrid[r].size(); ++i) {
            const auto& g = labeledGrid[r][i];
            s << "{\"delta\": " << num(g.delta) << ", \"offset_ms\": " << (std::isfinite(g.offsetS) ? num(g.offsetS * 1000.0) : std::string("null"))
              << ", \"admissible\": " << (g.admissible ? "true" : "false") << ", \"detections\": " << g.detections
              << ", \"attack\": " << g.attackLabelled << ", \"release\": " << g.releaseLabelled << ", \"false_positive\": " << g.falsePositives
              << ", \"matches\": " << g.matches << ", \"attack_recall\": " << num(g.attackRecall) << ", \"p\": " << num(g.precision)
              << ", \"f\": " << num(g.f) << "}" << (i + 1 < labeledGrid[r].size() ? ", " : "");
        }
        s << "]}" << (r + 1 < kRoleCount ? ",\n" : "\n");
    }
    s << "    },\n    \"calibrated_profile\": {";
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        s << "\"" << kRoleNames[r] << "\": {\"delta\": " << num(calibrated[r].delta) << ", \"offset_ms\": "
          << num(calibrated[r].offsetS * 1000.0) << "}" << (r + 1 < kRoleCount ? ", " : "");
    }
    s << "},\n    \"calibrated_sha256\": \"" << calibratedSha256 << "\",\n    \"scores\": ";
    writeRoles(s, calibrationScores, "    ");
    s << "\n  },\n";
    s << "  \"frozen_profile\": {\"frozen\": " << (profileFrozen ? "true" : "false") << ", \"sha256\": \"" << frozenSha256
      << "\", \"equals_calibrated\": " << (calibratedEqualsFrozen ? "true" : "false") << "},\n";
    s << "  \"seed_scan\": {\"seeds\": [" << scannedSeeds.front() << ", \"...\", " << scannedSeeds.back()
      << "], \"distinct_fingerprints\": " << distinctFingerprints << ", \"seeds_with_different_content\": [";
    for (std::size_t i = 0; i < distinctSeeds.size(); ++i) s << distinctSeeds[i] << (i + 1 < distinctSeeds.size() ? ", " : "");
    s << "]},\n";
    s << "  \"verification_status\": \"" << verificationStatus << "\",\n";
    s << "  \"verification\": [\n";
    for (std::size_t i = 0; i < verification.size(); ++i) {
        const auto& v = verification[i];
        s << "    {\"set\": \"" << v.name << "\", \"status\": \"" << v.status << "\", \"invalid_capture\": "
          << (v.invalidCapture ? "true" : "false") << ", \"invalid_analysis\": " << (v.invalidAnalysis ? "true" : "false")
          << ", \"note\": \"" << jsonEscape(v.note) << "\", \"roles\": ";
        writeRoles(s, v.roles, "    ");
        s << "}" << (i + 1 < verification.size() ? ",\n" : "\n");
    }
    s << "  ],\n";
    s << "  \"proposed_thresholds_status\": \"" << thresholdsStatus << "\",\n";
    s << "  \"proposed_thresholds_50ms\": {";
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        s << "\"" << kRoleNames[r] << "\": {\"recall\": " << num(proposedRecall[r]) << ", \"precision\": "
          << num(proposedPrecision[r]) << "}" << (r + 1 < kRoleCount ? ", " : "");
    }
    s << "},\n";
    s << "  \"stems\": {\"frames\": " << stemFrames << ", \"overflow_frames\": " << stemOverflowFrames
      << ", \"bytes_allocated\": " << stemBytes << ", \"reconstruction_status\": \"" << reconstructionStatus
      << "\", \"reconstruction_mismatched_samples\": " << reconstructionMismatches
      << ", \"reconstruction_max_abs_error\": " << num(reconstructionMaxAbsError) << "},\n";
    s << "  \"trama_presence_section_a\": [";
    for (std::size_t p = 0; p < 8; ++p) {
        s << "{\"phrase\": " << p << ", \"status\": \"" << tramaPresenceA[p] << "\", \"peak_dbfs\": "
          << num(tramaPeakDbfsA[p] < -1e8 ? std::nan("") : tramaPeakDbfsA[p]) << "}" << (p < 7 ? ", " : "");
    }
    s << "]";
    if (!failureReason.empty()) s << ",\n  \"failure_reason\": \"" << jsonEscape(failureReason) << "\"";
    s << "\n}\n";
    return s.str();
}

} // namespace cymatica::cacp
