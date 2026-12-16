#include "level_form_m3_probe.h"

#include "audio_engine.h"
#include "audio_probe.h"
#include "audio_scheduler.h"
#include "sha256.h"
#include "sim_time.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>

namespace cymatica::cacp {

namespace {

std::string commandStatusName(audio::AudioCommandStatus status) {
    switch (status) {
        case audio::AudioCommandStatus::Pending:
            return "Pending";
        case audio::AudioCommandStatus::Applied:
            return "Applied";
        case audio::AudioCommandStatus::Rejected:
            return "Rejected";
    }
    return "Unknown";
}

std::string toHexU64(std::uint64_t value) {
    std::ostringstream oss;
    oss << std::hex << std::nouppercase << std::setw(16) << std::setfill('0') << value;
    return oss.str();
}

} // namespace

std::string LevelFormM3ProbeResult::toJson() const {
    using nlohmann::json;

    const json profileJson{
        {"index", profileIndex},
        {"tempo_pair_index", profile.tempoPairIndex},
        {"tonic_pair_index", profile.tonicPairIndex},
        {"b_harmony", profile.bHarmony},
        {"aura_motif_a", profile.auraMotifA},
        {"aura_motif_b", profile.auraMotifB},
        {"use_authored_t3", profile.useAuthoredT3},
        {"b_displacement_steps", profile.bDisplacementSteps},
        {"a_prime_pulso_rest", profile.aPrimePulsoRest}
    };

    const auto ackJson = [](const audio::AudioCommandAck& ack) {
        return json{
            {"status", commandStatusName(ack.status)},
            {"sample_frame", ack.sampleFrame},
            {"transport_epoch", ack.transportEpoch}
        };
    };

    json j{
        {"schema_version", 1},
        {"scenario", "level_form_m3"},
        {"run_seed", runSeed},
        {"profile", profileJson},
        {"duration_seconds", durationSeconds},
        {"content_fingerprint_hex", contentFingerprintHex},
        {"max_vettore_midi", maxVettoreMidi},
        {"boundary_corpo_steals", boundaryCorpoRule2Steals},
        {"tempo_ack_a", ackJson(tempoAckA)},
        {"tempo_ack_b", ackJson(tempoAckB)},
        {"tempo_ack_a_prime", ackJson(tempoAckAPrime)},
        {"stop_ack", ackJson(stopAck)},
        {"dropped_frames", droppedFrames},
        {"backpressure_drops", backpressureDrops},
        {"deferred_scheduled_events", deferredScheduledEvents},
        {"dropped_scheduled_events", droppedScheduledEvents},
        {"clipped_samples", clippedSamples},
        {"peak_dbfs", std::isfinite(peakDbfs) ? json(peakDbfs) : json(nullptr)},
        {"wav_file_path", wavFilePath},
        {"wav_sha256", wavSha256},
        {"verdict", passed ? "PASS" : "FAIL"},
        {"failure_reason", failureReason}
    };
    return j.dump(2) + "\n";
}

LevelFormM3ProbeResult runLevelFormM3Offline(
    std::uint64_t runSeed,
    const std::string& outputDir,
    bool writeFiles,
    std::optional<audio::LevelFormM3Profile> profileOverride) {
    LevelFormM3ProbeResult result{};
    result.runSeed = runSeed;

    if (runSeed >= 1ULL && runSeed <= 3ULL) {
        result.passed = false;
        result.failureReason = "Seeds 1..3 are reserved for D-M3-10 playtest";
        return result;
    }

    const audio::LevelFormM3Profile profile =
        profileOverride.has_value() ? *profileOverride : audio::drawLevelFormM3Profile(runSeed);
    result.profile = profile;
    result.profileIndex = audio::levelFormM3ProfileIndex(profile);

    const audio::LevelFormM3PlanResult plan =
        audio::planLevelFormM3(runSeed, profile, audio::kPlannerPolicyVersion, 2ULL);
    result.profile = plan.profile;
    result.profileIndex = audio::levelFormM3ProfileIndex(plan.profile);
    result.durationSeconds = plan.durationSeconds;
    result.contentFingerprint = plan.contentFingerprint.hash;
    result.contentFingerprintHex = toHexU64(plan.contentFingerprint.hash);
    result.maxVettoreMidi = plan.maxVettoreMidi;
    result.boundaryCorpoRule2Steals = plan.boundaryCorpoRule2Steals;

    if (!plan.valid) {
        result.passed = false;
        result.failureReason = "planLevelFormM3 failed";
        return result;
    }

    const std::optional<audio::MusicClock> clockOpt = audio::makeLevelFormM3Clock(plan.profile);
    if (!clockOpt.has_value()) {
        result.passed = false;
        result.failureReason = "makeLevelFormM3Clock failed";
        return result;
    }
    const audio::MusicClock& clock = *clockOpt;

    audio::AudioEngine engine;
    if (!engine.initOffline({static_cast<std::uint32_t>(core::kSampleRate), 2U, 220.0f})) {
        result.passed = false;
        result.failureReason = "Failed to initialize AudioEngine in offline mode";
        return result;
    }

    audio::AudioProbe probe(audio::AudioProbe::kDefaultCapacityFrames, 2U, engine.sampleRate());
    if (!engine.attachAudioProbe(&probe)) {
        engine.shutdown();
        result.passed = false;
        result.failureReason = "Failed to attach AudioProbe";
        return result;
    }

    audio::AudioScheduler scheduler({
        .lookaheadFrames = audio::AudioSchedulerConfig{}.lookaheadFrames,
        .sampleRate = static_cast<std::uint32_t>(core::kSampleRate)
    });
    for (const auto& phraseIntents : plan.intentsPerPhrase) {
        for (const auto& intent : phraseIntents) {
            scheduler.scheduleIntent(intent, intent.transportEpoch);
        }
    }
    for (const auto& off : plan.noteOffs) {
        scheduler.scheduleNoteOff(off.eventId, off.role, off.sampleFrame, off.transportEpoch);
    }

    const std::uint64_t boundaryB = plan.sectionBoundariesFrames.boundaryB;
    const std::uint64_t boundaryAPrime = plan.sectionBoundariesFrames.boundaryAPrime;
    const std::uint64_t endOfFormFrame = plan.sectionBoundariesFrames.endOfFormFrame;

    const std::uint64_t minCut = core::audioCutFrame(0ULL);
    const std::uint64_t sendTempoBFrame =
        (std::min)(clock.frameAtBar(plan.form.sections[1].startBar - 1U),
                   (boundaryB > minCut) ? (boundaryB - minCut) : 0ULL);
    const std::uint64_t sendTempoAPrimeFrame =
        (std::min)(clock.frameAtBar(plan.form.sections[2].startBar - 1U),
                   (boundaryAPrime > minCut) ? (boundaryAPrime - minCut) : 0ULL);
    const std::uint64_t sendStopFrame =
        (std::min)(clock.frameAtBar(audio::kLevelFormM3BarCount - 1U),
                   (endOfFormFrame > minCut) ? (endOfFormFrame - minCut) : 0ULL);

    constexpr std::uint32_t kFramesPerTick = static_cast<std::uint32_t>(core::kFramesPerTick);
    constexpr std::uint64_t kPostStopFrames = 9600ULL; // 0.2 s after Stop for 96-frame declick + ack
    const std::uint64_t totalTicks =
        (endOfFormFrame + kPostStopFrames + kFramesPerTick - 1ULL) / kFramesPerTick;
    result.requestedSampleFrames = totalTicks * kFramesPerTick;

    std::vector<float> recordedStereo;
    recordedStereo.reserve(static_cast<std::size_t>(result.requestedSampleFrames) * 2U);
    std::vector<float> readChunk(static_cast<std::size_t>(kFramesPerTick) * 2U);
    std::vector<float> tickBlock(static_cast<std::size_t>(kFramesPerTick) * 2U);

    // Apply Section A's TempoMap at frame 0 (default engine clock is 120 BPM, epoch 1 -> epoch 2).
    engine.sendCommand(audio::AudioCommand::makeSetTempoMap(
        5ULL, plan.form.sections[0].tempoMap, 0ULL));
    engine.sendCommand(audio::AudioCommand{
        .commandId = 1ULL,
        .type = audio::AudioCommandType::Start,
        .targetSampleFrame = 0ULL
    });

    bool sentTempoB = false;
    bool sentTempoAPrime = false;
    bool sentStop = false;
    bool captureContinuous = true;

    for (std::uint64_t tick = 0ULL; tick < totalTicks; ++tick) {
        const std::uint64_t currentFrame = tick * kFramesPerTick;

        if (!sentTempoB && currentFrame >= sendTempoBFrame) {
            engine.sendCommand(audio::AudioCommand::makeSetTempoMap(
                2ULL, plan.form.sections[1].tempoMap, boundaryB));
            sentTempoB = true;
        }
        if (!sentTempoAPrime && currentFrame >= sendTempoAPrimeFrame) {
            engine.sendCommand(audio::AudioCommand::makeSetTempoMap(
                3ULL, plan.form.sections[2].tempoMap, boundaryAPrime));
            sentTempoAPrime = true;
        }
        if (!sentStop && currentFrame >= sendStopFrame) {
            engine.sendCommand(audio::AudioCommand{
                .commandId = 4ULL,
                .type = audio::AudioCommandType::Stop,
                .targetSampleFrame = endOfFormFrame
            });
            sentStop = true;
        }

        (void)scheduler.dispatchDueEvents(currentFrame, engine);
        engine.processBlock(tickBlock.data(), kFramesPerTick);

        std::uint32_t drained = 0U;
        for (;;) {
            const std::uint32_t framesRead = probe.readFrames(readChunk.data(), kFramesPerTick);
            if (framesRead == 0U) {
                break;
            }
            drained += framesRead;
            recordedStereo.insert(
                recordedStereo.end(),
                readChunk.begin(),
                readChunk.begin() + static_cast<std::ptrdiff_t>(framesRead * 2U));
        }
        if (drained != kFramesPerTick) {
            captureContinuous = false;
        }

        audio::AudioCommandAck ack{};
        while (engine.pollAck(ack)) {
            if (ack.commandId == 5ULL) {
                result.tempoAckA = ack;
            } else if (ack.commandId == 2ULL) {
                result.tempoAckB = ack;
            } else if (ack.commandId == 3ULL) {
                result.tempoAckAPrime = ack;
            } else if (ack.commandId == 4ULL) {
                result.stopAck = ack;
            }
        }
    }

    result.totalCapturedFrames = recordedStereo.size() / 2U;
    result.droppedFrames = probe.droppedFrames();
    result.droppedScheduledEvents = engine.droppedScheduledEvents();
    result.deferredScheduledEvents = engine.deferredScheduledEvents();
    result.backpressureDrops = scheduler.backpressureDrops();
    result.schedulerBackpressureDrops = result.backpressureDrops;

    engine.detachAudioProbe();
    engine.shutdown();

    float maxAmp = 0.0f;
    bool finiteOk = true;
    for (float s : recordedStereo) {
        if (!std::isfinite(s)) {
            finiteOk = false;
            continue;
        }
        const float absSample = std::abs(s);
        if (absSample > maxAmp) {
            maxAmp = absSample;
        }
        if (absSample >= (32767.0f / 32768.0f)) {
            ++result.clippedSamples;
        }
    }
    result.peakAmplitude = maxAmp;
    result.peakDbfs = (maxAmp > 0.0f) ? (20.0f * std::log10(maxAmp)) : -120.0f;

    const bool tempoAOk = result.tempoAckA.status == audio::AudioCommandStatus::Applied &&
                          result.tempoAckA.sampleFrame == 0ULL &&
                          result.tempoAckA.transportEpoch == 2ULL;
    const bool tempoBOk = result.tempoAckB.status == audio::AudioCommandStatus::Applied &&
                          result.tempoAckB.sampleFrame == boundaryB &&
                          result.tempoAckB.transportEpoch == 3ULL;
    const bool tempoAPrimeOk = result.tempoAckAPrime.status == audio::AudioCommandStatus::Applied &&
                               result.tempoAckAPrime.sampleFrame == boundaryAPrime &&
                               result.tempoAckAPrime.transportEpoch == 4ULL;
    const bool stopOk = result.stopAck.status == audio::AudioCommandStatus::Applied &&
                        result.stopAck.sampleFrame == endOfFormFrame;
    const bool captureOk = captureContinuous && result.droppedFrames == 0ULL &&
                           result.totalCapturedFrames == result.requestedSampleFrames;
    const bool schedulingOk = result.droppedScheduledEvents == 0ULL &&
                              result.deferredScheduledEvents == 0ULL &&
                              result.backpressureDrops == 0ULL;
    const bool signalOk = finiteOk && result.clippedSamples == 0U && result.peakAmplitude < 1.0f;
    const bool durationOk = result.durationSeconds >= 60.0 && result.durationSeconds <= 90.0;
    const bool registerOk = result.maxVettoreMidi <= 86;
    const bool stealsOk = result.boundaryCorpoRule2Steals == 0U;

    result.passed = tempoAOk && tempoBOk && tempoAPrimeOk && stopOk && captureOk &&
                    schedulingOk && signalOk && durationOk && registerOk && stealsOk;

    if (!result.passed) {
        std::ostringstream err;
        if (!tempoAOk) err << "tempoAckA not Applied at frame 0; ";
        if (!tempoBOk) err << "tempoAckB not Applied at boundary; ";
        if (!tempoAPrimeOk) err << "tempoAckAPrime not Applied at boundary; ";
        if (!stopOk) err << "stopAck not Applied at endOfFormFrame; ";
        if (!captureOk) err << "incomplete or dropped capture; ";
        if (!schedulingOk) err << "scheduling drops/deferrals detected; ";
        if (!signalOk) err << "non-finite or clipped samples (peak=" << result.peakAmplitude << "); ";
        if (!durationOk) err << "duration out of [60, 90] s (" << result.durationSeconds << "); ";
        if (!registerOk) err << "maxVettoreMidi > 86 (" << result.maxVettoreMidi << "); ";
        if (!stealsOk) err << "boundaryCorpoRule2Steals != 0 (" << result.boundaryCorpoRule2Steals << "); ";
        result.failureReason = err.str();
    }

    if (writeFiles) {
        const std::filesystem::path dir(outputDir);
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);

        const std::string stem = "level_form_m3_seed_" + std::to_string(runSeed);
        result.wavFilePath = (dir / (stem + ".wav")).lexically_normal().string();
        result.manifestFilePath = (dir / (stem + "_manifest.json")).lexically_normal().string();

        result.wavWriteSuccess = audio::analysis::writeWavStereo16(
            result.wavFilePath,
            recordedStereo.data(),
            result.totalCapturedFrames,
            static_cast<std::uint32_t>(core::kSampleRate));
        if (!result.wavWriteSuccess) {
            result.passed = false;
            result.failureReason += "[WAV write failed] ";
        } else if (const auto sha = sha256FileHex(result.wavFilePath)) {
            result.wavSha256 = *sha;
        } else {
            result.passed = false;
            result.failureReason += "[WAV SHA-256 failed] ";
        }

        std::ofstream mf(result.manifestFilePath);
        if (!mf.is_open()) {
            result.passed = false;
            result.manifestWriteSuccess = false;
            result.failureReason += "[Manifest write failed] ";
        } else {
            mf << result.toJson();
            mf.flush();
            if (!mf.good()) {
                result.passed = false;
                result.manifestWriteSuccess = false;
                result.failureReason += "[Manifest write failed] ";
            } else {
                result.manifestWriteSuccess = true;
            }
        }
    }

    return result;
}

} // namespace cymatica::cacp
