// Renders the pieces of the second NT-13 listening. Usage: render_endings <output folder>
#include "level_form_m3_probe.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace cymatica;
using namespace cymatica::audio;

struct Ending { int prev{0}; int last{0}; double beats{0.0}; };

static Ending ending(std::uint64_t seed, const LevelFormM3Profile& p) {
    static const double bpm[4] = {112, 120, 126, 132};
    const auto r = planLevelFormM3(seed, p);
    Ending out{};
    std::uint64_t last = 0;
    for (const auto& e : r.intentsPerPhrase[9]) {
        if (e.role != MusicRole::Vettore || e.sampleFrame < last) continue;
        last = e.sampleFrame;
        out.prev = out.last;
        out.last = static_cast<int>(std::lround(69.0 + 12.0 * std::log2(e.pitchHz / 440.0)));
        out.beats = e.durationFrames / 48000.0 * bpm[p.tempoPairIndex] / 60.0;
    }
    return out;
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const auto p102 = drawLevelFormM3Profile(102);
    std::uint64_t pick = 0;
    int generated = 0, leaps = 0, hist[25] = {};
    for (std::uint64_t s = 100; s < 200; ++s) {
        const auto p = drawLevelFormM3Profile(s);
        if (p.useAuthoredT3) continue;
        const Ending e = ending(s, p);
        const int step = std::abs(e.last - e.prev);
        ++generated;
        leaps += step > 6;
        ++hist[step > 24 ? 24 : step];
        if (pick == 0 && s != 102 && step <= 6 && p.tempoPairIndex != p102.tempoPairIndex &&
            p.tonicPairIndex != p102.tonicPairIndex) pick = s;
    }
    std::printf("generator seeds %d, last step over 6 semitones %d; histogram", generated, leaps);
    for (int i = 0; i < 25; ++i) if (hist[i]) std::printf(" %d:%d", i, hist[i]);
    std::printf("\npick %llu\n", static_cast<unsigned long long>(pick));
    for (std::uint64_t s : {std::uint64_t{100}, std::uint64_t{102}, pick}) {
        const auto p = drawLevelFormM3Profile(s);
        const Ending e = ending(s, p);
        const auto r = cacp::runLevelFormM3Offline(s, argv[1], true);
        std::printf("seed %llu tempo %u tonic %u t3 %d rest %d prev %d last %d beats %.2f passed %d clipped %u peak %.2f sha %s\n",
                    static_cast<unsigned long long>(s), p.tempoPairIndex, p.tonicPairIndex, p.useAuthoredT3,
                    p.aPrimePulsoRest, e.prev, e.last, e.beats, r.passed, r.clippedSamples, r.peakDbfs, r.wavSha256.c_str());
    }
}
