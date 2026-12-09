#include <catch2/catch_test_macros.hpp>

#include "audio_engine.h"
#include "audio_probe.h"
#include "music_planner.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace cymatica::audio;

namespace {

// ADR-0005 D-M2-10 verdict for one workload/CACP pair: 3 repetitions; a repetition failing only on the
// block-period criterion gets a single re-run and both results are reported.
void checkWorkload(ProfileWorkload workload, bool cacpEnabled) {
    for (std::uint32_t rep = 0; rep < kProfileRepetitions; ++rep) {
        ProfileWorkloadRun run = runProfileWorkload(workload, cacpEnabled);
        INFO("Workload " << (workload == ProfileWorkload::W ? "W" : "F") << " CACP=" << (cacpEnabled ? "ON" : "OFF")
             << " rep " << rep << ": p50=" << run.p50Ms << " p99.9=" << run.p999Ms << " max=" << run.maxMs
             << " ms, over period=" << run.blocksExceedingBlockPeriod << ", GR=" << run.maxGainReductionDb
             << " dB, steals=" << run.voiceSteals);
        REQUIRE(run.stressConditionsMet);
        if (workload == ProfileWorkload::W) {
            CHECK(run.totalBlocks == kProfileWorkloadWBlocks);
        }
#ifdef NDEBUG
        if (run.p999Passed && !run.blockPeriodPassed) {
            const ProfileWorkloadRun retry = runProfileWorkload(workload, cacpEnabled);
            WARN("block-period retry: first run over period=" << run.blocksExceedingBlockPeriod
                 << ", retry over period=" << retry.blocksExceedingBlockPeriod);
            REQUIRE(retry.stressConditionsMet);
            run = retry;
        }
        CHECK(run.p999Passed);
        CHECK(run.blockPeriodPassed);
#endif
    }
}

} // namespace

TEST_CASE("Realtime Profile: Workload W 10000 blocks stress", "[perf][realtime_profile][workload_w]") {
    SECTION("CACP OFF") { checkWorkload(ProfileWorkload::W, false); }
    SECTION("CACP ON") { checkWorkload(ProfileWorkload::W, true); }
}

TEST_CASE("Realtime Profile: Workload F full 96-bar fixture", "[perf][realtime_profile][workload_f]") {
    SECTION("CACP OFF") { checkWorkload(ProfileWorkload::F, false); }
    SECTION("CACP ON") { checkWorkload(ProfileWorkload::F, true); }
}

TEST_CASE("CallbackProfileHistogram callback intervals (M2.5.1)", "[audio_engine][profile_histogram]") {
    CallbackProfileHistogram hist{};
    hist.recordInterval(1000000ULL, 480);    // first callback: no interval yet
    CHECK(hist.intervalCount == 0);
    hist.recordInterval(11000000ULL, 480);   // 10 ms
    hist.recordInterval(11500000ULL, 512);   // 0.5 ms
    hist.recordInterval(41500000ULL, 240);   // 30 ms
    hist.recordInterval(341500000ULL, 480);  // 300 ms: overflow bin
    hist.recordInterval(341000000ULL, 480);  // clock going back: ignored, not a huge interval
    CHECK(hist.intervalCount == 4);
    CHECK(hist.maxIntervalNs == 300000000ULL);
    CHECK(hist.minBlockFrames == 240);
    CHECK(hist.maxBlockFrames == 512);
    CHECK(hist.intervalsAtLeastMs(0) == 4);
    CHECK(hist.intervalsAtLeastMs(10) == 3);
    CHECK(hist.intervalsAtLeastMs(11) == 2);
    CHECK(hist.intervalsAtLeastMs(30) == 2);
    CHECK(hist.intervalsAtLeastMs(31) == 1);
    CHECK(hist.intervalsAtLeastMs(1000) == 1);

    hist.reset();
    CHECK(hist.intervalCount == 0);
    CHECK(hist.maxIntervalNs == 0);
    CHECK(hist.intervalsAtLeastMs(0) == 0);
    hist.recordInterval(5000000ULL, 480);
    CHECK(hist.intervalCount == 0); // reset forgets the previous start
}

TEST_CASE("Profiling histogram needs quiescence: offline engine (DIF-INC4-R3-05)", "[audio_engine][profile_histogram]") {
    AudioEngine engine;
    CallbackProfileHistogram hist{};
    CHECK_FALSE(engine.copyCallbackProfileHistogram(hist)); // not initialised
    CHECK_FALSE(engine.resetCallbackProfileHistogram());

    REQUIRE(engine.initOffline());
    std::vector<float> buffer(512 * 2, 0.0f);
    engine.processBlock(buffer.data(), 512);
    REQUIRE(engine.copyCallbackProfileHistogram(hist));
    CHECK(hist.totalBlocks == 1);
    CHECK(engine.resetCallbackProfileHistogram());
    REQUIRE(engine.copyCallbackProfileHistogram(hist));
    CHECK(hist.totalBlocks == 0);
    AudioDeviceReport report{};
    CHECK_FALSE(engine.deviceReport(report)); // no device
}

namespace {

DeviceProbeResult completeDeviceRun() {
    DeviceProbeResult r;
    r.reportValid = r.histogramValid = r.coordinatorStopped = true;
    r.startAckValid = r.tempoAcksValid = r.stopAckValid = true;
    r.phrasesPlanned = r.expectedPhrases = 24;
    r.generatedEvents = 1392;
    r.dispatchedEvents = r.engineProcessedEvents = 2784;
    return r;
}

} // namespace

TEST_CASE("device_probe_v1 fails closed on an incomplete musical load (DIF-M2.5.1a-02)", "[audio_engine][device_probe]") {
    CHECK(deviceProbeFailures(completeDeviceRun()).empty());
    CHECK_FALSE(deviceProbeFailures(DeviceProbeResult{}).empty());

    // Valid acks and a reached Stop never hide a missing load
    auto fails = [](auto mutate) {
        DeviceProbeResult r = completeDeviceRun();
        mutate(r);
        return !deviceProbeFailures(r).empty();
    };
    CHECK(fails([](DeviceProbeResult& r) { r.phrasesPlanned = 23; }));
    CHECK(fails([](DeviceProbeResult& r) { r.expectedPhrases = 0; r.phrasesPlanned = 0; }));
    CHECK(fails([](DeviceProbeResult& r) { r.generatedEvents = 0; r.dispatchedEvents = 0; r.engineProcessedEvents = 0; }));
    CHECK(fails([](DeviceProbeResult& r) { r.engineProcessedEvents = 2783; }));
    CHECK(fails([](DeviceProbeResult& r) { r.dispatchedEvents = 2783; }));
    CHECK(fails([](DeviceProbeResult& r) { r.stagedEventsAtStop = 1; }));
    CHECK(fails([](DeviceProbeResult& r) { r.backpressureDrops = 1; }));
    CHECK(fails([](DeviceProbeResult& r) { r.orphanNoteRecovered = 1; }));
    CHECK(fails([](DeviceProbeResult& r) { r.droppedEvents = 1; }));
    CHECK(fails([](DeviceProbeResult& r) { r.deferredEvents = 1; }));
    CHECK(fails([](DeviceProbeResult& r) { r.timedOut = true; }));
    CHECK(fails([](DeviceProbeResult& r) { r.stopAckValid = false; }));
}

TEST_CASE("comparePcm reports the first and the largest difference (M2.5.1d)", "[audio_engine][device_probe]") {
    const std::vector<float> a{0.f, 0.f, 1.f, 1.f, 2.f, 2.f};
    std::vector<float> b = a;
    PcmComparison same = comparePcm(a, b, 3);
    CHECK(same.comparedFrames == 3);
    CHECK(same.differingSamples == 0);
    b[3] = 1.5f;
    b[4] = 2.25f;
    const PcmComparison different = comparePcm(a, b, 3);
    CHECK(different.differingSamples == 2);
    CHECK(different.firstDifferentFrame == 1);
    CHECK(different.maxAbsDifference == 0.5f);
    CHECK(comparePcm(a, std::vector<float>(2, 0.f), 3).comparedFrames == 1); // never reads past the shorter capture
}

TEST_CASE("device_probe_v1 fails closed on an incomplete PCM capture (M2.5.1d)", "[audio_engine][device_probe]") {
    DeviceProbeResult r = completeDeviceRun();
    r.pcmCaptureRequested = true;
    r.pcmCapturedFrames = kFixtureRenderedFrames;
    r.pcmAgainstOffline.comparedFrames = kFixtureRenderedFrames;
    CHECK(deviceProbeFailures(r).empty());
    r.pcmDroppedFrames = 1;
    CHECK_FALSE(deviceProbeFailures(r).empty());
    r.pcmDroppedFrames = 0;
    r.pcmCapturedFrames = kFixtureRenderedFrames - 1;
    CHECK_FALSE(deviceProbeFailures(r).empty());
    r.pcmCapturedFrames = kFixtureRenderedFrames;
    r.pcmAgainstOffline.comparedFrames = 0;
    CHECK_FALSE(deviceProbeFailures(r).empty());
}

TEST_CASE("Fixture PCM does not depend on the block size (M2.5.1d)", "[audio_engine][device_probe][slow]") {
    // The device delivers 480-frame blocks, the golden comes from 400-frame ticks
    for (const std::uint32_t blockFrames : {std::uint32_t{480}, std::uint32_t{127}, std::uint32_t{1024}}) {
        const std::vector<float> pcm = renderFixtureOfflineForComparison(blockFrames);
        REQUIRE(pcm.size() == static_cast<std::size_t>(kFixtureRenderedFrames) * 2);
        CHECK(fixturePcmHash(pcm) == kFixtureProbeV1GoldenPcmHash);
    }
}

TEST_CASE("device_probe_v1 fails closed on an incomplete loopback capture (M2.5.1d)", "[audio_engine][device_probe]") {
    DeviceProbeResult r = completeDeviceRun();
    r.loopbackRequested = true;
    CHECK_FALSE(deviceProbeFailures(r).empty()); // nothing captured
    r.loopbackFrames = kFixtureRenderedFrames;
    r.loopbackMixSampleRate = 48000;
    r.loopbackMixChannels = 2;
    r.loopbackFilePath = "capture.f32";
    r.referenceFilePath = "reference.f32";
    CHECK(deviceProbeFailures(r).empty());

    // A short capture is not a run (DIF-M2.5.1d-02)
    r.loopbackFrames = 1;
    CHECK_FALSE(deviceProbeFailures(r).empty());
    r.loopbackFrames = kFixtureRenderedFrames - 1;
    CHECK_FALSE(deviceProbeFailures(r).empty());
    r.loopbackFrames = kFixtureRenderedFrames;

    // A converted mix cannot be compared with the 48 kHz stereo reference
    r.loopbackMixSampleRate = 44100;
    CHECK_FALSE(deviceProbeFailures(r).empty());
    r.loopbackMixSampleRate = 48000;
    r.loopbackMixChannels = 6;
    CHECK_FALSE(deviceProbeFailures(r).empty());
    r.loopbackMixChannels = 2;
    CHECK(deviceProbeFailures(r).empty());

    r.loopbackOverflowFrames = 1;
    CHECK_FALSE(deviceProbeFailures(r).empty());
    r.loopbackOverflowFrames = 0;
    r.referenceFilePath.clear();
    CHECK_FALSE(deviceProbeFailures(r).empty());
}

TEST_CASE("device_probe_v1 separates measure and persistence (DIF-M2.5.1a-01)", "[audio_engine][device_probe]") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "cymatica_device_probe_test";
    fs::remove_all(dir);
    fs::create_directories(dir);

    DeviceProbeResult r = completeDeviceRun();
    r.completed = true;
    r.usage = "default";
    CHECK(r.succeeded()); // nothing requested

    // Unwritable path: a regular file sits where the directory should be
    const fs::path blocker = dir / "blocker";
    std::ofstream(blocker) << "x";
    CHECK_FALSE(writeDeviceProbeManifest(r, (blocker / "sub").string()));
    CHECK_FALSE(r.manifestWriteSuccess);
    CHECK(r.completed);
    CHECK_FALSE(r.succeeded());

    REQUIRE(writeDeviceProbeManifest(r, (dir / "ok").string()));
    CHECK(r.succeeded());
    CHECK(fs::file_size(r.manifestFilePath) > 0);
    fs::remove_all(dir);
}

TEST_CASE("CallbackProfileHistogram calculation and percentiles (DIF-INC4-01)", "[audio_engine][profile_histogram]") {
    CallbackProfileHistogram hist{};
    hist.reset();
    REQUIRE(hist.totalBlocks == 0);
    CHECK(hist.percentileMs(50.0) == 0.0);
    CHECK(hist.meanMs() == 0.0);
    CHECK(hist.maxMs() == 0.0);

    // 500 blocks of 99 us -> bin 9 (upper bound 100 us = 0.10 ms)
    for (int i = 0; i < 500; ++i) hist.record(99000ULL, 512, 48000);
    // 400 blocks of 199 us -> bin 19 (upper bound 200 us = 0.20 ms)
    for (int i = 0; i < 400; ++i) hist.record(199000ULL, 512, 48000);
    // 90 blocks of 499 us -> bin 49 (upper bound 500 us = 0.50 ms)
    for (int i = 0; i < 90; ++i) hist.record(499000ULL, 512, 48000);
    // 9 blocks of 999 us -> bin 99 (upper bound 1000 us = 1.00 ms)
    for (int i = 0; i < 9; ++i) hist.record(999000ULL, 512, 48000);
    // 1 block of 3000 us (3.00 ms)
    hist.record(3000000ULL, 512, 48000);

    CHECK(hist.totalBlocks == 1000);
    CHECK(hist.maxMs() == 3.0);
    CHECK(hist.blocksExceeding2Ms == 1);
    CHECK(hist.blocksExceedingBlockPeriod == 0);

    // p is always a percentage: 0.5 is the 0.5th percentile, not the median
    CHECK(hist.percentileMs(50.0) == 0.10);
    CHECK(hist.percentileMs(0.5) == 0.10);
    CHECK(hist.percentileMs(1.0) == 0.10);
    CHECK(hist.percentileMs(60.0) == 0.20);
    CHECK(hist.percentileMs(0.0) == 0.10);
    CHECK(hist.percentileMs(-5.0) == 0.10);
    CHECK(hist.percentileMs(250.0) == 3.00);
    CHECK(hist.percentileMs(90.0) == 0.20);
    CHECK(hist.percentileMs(99.0) == 0.50);
    CHECK(hist.percentileMs(99.9) == 1.00);
    CHECK(hist.percentileMs(100.0) == 3.00);

    CHECK(hist.percentileMs(50.0) <= hist.percentileMs(90.0));
    CHECK(hist.percentileMs(90.0) <= hist.percentileMs(99.0));
    CHECK(hist.percentileMs(99.0) <= hist.percentileMs(99.9));
    CHECK(hist.percentileMs(99.9) <= hist.maxMs());
}

TEST_CASE("Device clock is unavailable offline and auto routing stays on by default (CP-1, DIF-CP1-CLOCK-01)", "[audio_engine][clock_monitor]") {
    CHECK_FALSE(AudioEngineConfig{}.diagnosticNoAutoStreamRouting); // the ordinary runtime keeps WASAPI auto routing
    AudioEngine engine;
    REQUIRE(engine.initOffline({48000, 2, 220.0f}));
    DeviceClockSample s{};
    CHECK_FALSE(engine.sampleDeviceClock(s));
    CHECK_FALSE(s.valid);
    CHECK_FALSE(s.clientChanged);
    engine.shutdown();
}

TEST_CASE("device_probe_v1 manifest names the endpoint (M3.0a, DIF-M256-04 limit)", "[audio_engine][device_probe]") {
    DeviceProbeResult r = completeDeviceRun();
    const std::string name = "Cuffie (HyperX Cloud III) \"test\"";
    std::copy(name.begin(), name.end(), r.device.endpointName.begin());
    const auto endpointOf = [](const DeviceProbeResult& d) {
        return nlohmann::json::parse(d.toJson()).at("device").at("endpoint").get<std::string>();
    };
    CHECK(endpointOf(r) == name);
    DeviceProbeResult slash = completeDeviceRun();
    const std::string withSlash = "Speakers \\ USB";
    std::copy(withSlash.begin(), withSlash.end(), slash.device.endpointName.begin());
    CHECK(endpointOf(slash) == withSlash);
    CHECK(endpointOf(completeDeviceRun()).empty());
    // A full array without terminator stays bounded (DIF-M30A-05)
    DeviceProbeResult full = completeDeviceRun();
    full.device.endpointName.fill('a');
    CHECK(endpointOf(full) == std::string(256, 'a'));
    // A UTF-8 sequence cut at the end is dropped, a complete one is kept
    DeviceProbeResult cut = completeDeviceRun();
    cut.device.endpointName.fill('\0');
    std::fill(cut.device.endpointName.begin(), cut.device.endpointName.begin() + 254, 'a');
    cut.device.endpointName[254] = static_cast<char>(0xE2);   // first two bytes of a three-byte sequence
    cut.device.endpointName[255] = static_cast<char>(0x82);
    CHECK(endpointOf(cut) == std::string(254, 'a'));
    DeviceProbeResult whole = completeDeviceRun();
    const std::string accented = "Cuffie \xC3\xA8";   // e with grave accent, complete two-byte sequence
    std::copy(accented.begin(), accented.end(), whole.device.endpointName.begin());
    CHECK(endpointOf(whole) == accented);
}
