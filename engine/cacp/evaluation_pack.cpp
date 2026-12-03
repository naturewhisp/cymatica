#include "evaluation_pack.h"

#include "acao02_calibration.h"
#include "audio_probe.h"
#include "diversity.h"
#include "staff_view.h"
#include "mel.h"
#include "music_planner.h"
#include "onset.h"
#include "png_writer.h"
#include "presence_stats_v2.h"
#include "sha256.h"
#include "stereo.h"
#include "stft.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <tuple>

namespace cymatica::cacp {

using nlohmann::json;

namespace {

const char* packVersionName(int version) noexcept {
    return version == 4   ? kEvaluationPackVersionV4
           : version == 3 ? kEvaluationPackVersionV3
           : version == 2 ? kEvaluationPackVersionV2
                          : kEvaluationPackVersion;
}

constexpr std::array<const char*, 4> kMethods{"listening", "spectrogram", "descriptor", "code"};
constexpr std::array<const char*, 7> kPredicates{"role_signal_present", "role_onset_detected", "role_audible",
                                                 "role_planned",        "stereo_wider_than",   "artifact_present",
                                                 "observation"};
constexpr std::array<const char*, 3> kArtifactKinds{"click", "clipping", "dropout"};
constexpr double kPi = 3.14159265358979323846;

// Isolated selection stream (SplitMix64, Steele, Lea, Flood 2014), never the musical seed
class SelectionRng {
public:
    explicit SelectionRng(std::uint64_t seed) noexcept : state_(seed ^ 0x6576616C7061636BULL) {} // "evalpack"
    std::uint64_t next() noexcept {
        std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    // Unbiased enough for selection among a handful of items (modulo of a 64-bit draw)
    std::size_t below(std::size_t n) noexcept { return n == 0 ? 0 : static_cast<std::size_t>(next() % n); }

private:
    std::uint64_t state_;
};

template <typename T>
void shuffle(std::vector<T>& v, SelectionRng& rng) {
    for (std::size_t i = v.size(); i > 1; --i) std::swap(v[i - 1], v[rng.below(i)]);
}

bool contains(std::span<const char* const> set, std::string_view s) {
    return std::any_of(set.begin(), set.end(), [&](const char* x) { return s == x; });
}

int roleIndex(std::string_view name) {
    for (std::size_t i = 0; i < kRoleCount; ++i) {
        if (name == kRoleNames[i]) return static_cast<int>(i);
    }
    return -1;
}

double dbFromPower(double ratio) { return ratio > 0.0 ? 10.0 * std::log10(ratio) : -std::numeric_limits<double>::infinity(); }

json numOrNull(double v) { return std::isfinite(v) ? json(v) : json(nullptr); }
double numFrom(const json& j) { return j.is_number() ? j.get<double>() : std::numeric_limits<double>::quiet_NaN(); }

std::string hexId(std::uint64_t v) {
    std::ostringstream s;
    s << 'w' << std::hex << std::setw(8) << std::setfill('0') << (v & 0xFFFFFFFFULL);
    return s.str();
}

std::vector<std::uint8_t> bytesOf(const std::string& s) { return {s.begin(), s.end()}; }

std::string sha256Of(const std::vector<std::uint8_t>& b) { return sha256Hex(std::span<const std::uint8_t>(b.data(), b.size())); }

// "hash  name" lines sorted by name, over every file of the map (SHA256SUMS itself excluded)
std::string sha256Sums(const std::map<std::string, std::vector<std::uint8_t>>& files) {
    std::ostringstream s;
    for (const auto& [name, bytes] : files) s << sha256Of(bytes) << "  " << name << '\n';
    return s.str();
}

std::map<std::string, std::string> hashMap(const std::map<std::string, std::vector<std::uint8_t>>& files) {
    std::map<std::string, std::string> out;
    for (const auto& [name, bytes] : files) out[name] = sha256Of(bytes);
    return out;
}

// Mel spectrogram image (descriptors_v1): one column per STFT frame, one row per band (low bands at the bottom),
// grey levels of the normalised dB. A non-Ok status gives a black image of the same size and is recorded.
std::pair<std::string, std::vector<std::uint8_t>> melPng(const std::vector<float>& mono, std::uint32_t sampleRate) {
    const MagnitudeSpectrogram mag = stftMagnitude(mono);
    const MelFilterbank fb = melFilterbank(kDescriptorsV1Mel, kDescriptorsV1Stft, sampleRate);
    const MelSpectrogram mel = melSpectrogramNormalized(mag, fb, kDescriptorsV1Mel.dbRange);
    const std::size_t width = (std::max)(stftFrameCount(mono.size(), kDescriptorsV1Stft), std::size_t{1});
    const std::size_t height = kDescriptorsV1Mel.bands;
    std::vector<std::uint8_t> rgb(width * height * 3, 0);
    if (mel.status == AnalysisStatus::Ok && mel.frames == width && mel.bands == height) {
        for (std::size_t x = 0; x < width; ++x) {
            for (std::size_t b = 0; b < height; ++b) {
                const float v = std::clamp(mel.normalized[x * height + b], 0.0f, 1.0f);
                const auto g = static_cast<std::uint8_t>(std::lround(v * 255.0f));
                const std::size_t y = height - 1 - b;
                const std::size_t o = (y * width + x) * 3;
                rgb[o] = rgb[o + 1] = rgb[o + 2] = g;
            }
        }
    }
    return {analysisStatusName(mel.status),
            encodePngRgb8(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), rgb)};
}

std::vector<float> channelMix(const std::vector<float>& stereo, bool side) {
    std::vector<float> out(stereo.size() / 2);
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = side ? 0.5f * (stereo[2 * i] - stereo[2 * i + 1]) : 0.5f * (stereo[2 * i] + stereo[2 * i + 1]);
    }
    return out;
}

bool overlaps(const RoleSpan& s, std::uint64_t start, std::uint64_t end) { return s.startFrame < end && s.endFrame > start; }

json roleTruthJson(const RoleWindowTruth& r, bool v2) {
    json j{{"planned", r.planned},
                {"applied", r.applied},
                {"signal", signalLevelName(r.signal)},
                {"peak_dbfs", numOrNull(r.peakDbfs)},
                {"rms_dbfs", numOrNull(r.rmsDbfs)},
                {"stem_to_mix_db", numOrNull(r.stemToMixDb)},
                {"onset_status", r.onsetStatus},
                {"applied_note_ons", r.appliedNoteOns},
                {"matched_onsets", r.onsetStatus == "MEASURED" ? json(r.matchedOnsets) : json(nullptr)},
                {"onset_detected", r.onsetStatus == "MEASURED" ? json(r.onsetDetected) : json(nullptr)}};
    if (v2) j["negative_kind"] = r.negativeKind;
    return j;
}

json windowTruthJson(const WindowTruth& w, bool v2) {
    json roles = json::object();
    for (std::size_t r = 0; r < kRoleCount; ++r) roles[kRoleNames[r]] = roleTruthJson(w.roles[r], v2);
    json j{{"id", w.id},
                {"kind", w.kind},
                {"duplicate_of", w.duplicateOf},
                {"removed_role", w.removedRole >= 0 ? json(kRoleNames[static_cast<std::size_t>(w.removedRole)]) : json(nullptr)},
                {"phrase", w.phrase},
                {"section", w.section},
                {"start_bar", w.startBar},
                {"bar_count", w.barCount},
                {"start_frame", w.startFrame},
                {"end_frame", w.endFrame},
                {"gain_db", w.gainDb},
                {"roles", roles},
                {"side_mid_status", w.sideMidStatus},
                {"side_mid_db", w.sideMidDb ? json(*w.sideMidDb) : json(nullptr)},
                {"side_is_zero", w.sideIsZero},
                {"mid_is_zero", w.midIsZero},
                {"clipped_samples", w.clippedSamples},
                {"mel_mid_status", w.melMidStatus},
                {"mel_side_status", w.melSideStatus}};
    if (v2) j["group_id"] = w.groupId;
    if (!w.superGroup.empty()) j["super_group"] = w.superGroup; // v4 only: v1-v3 bytes unchanged
    return j;
}

WindowTruth windowTruthFrom(const json& j) {
    WindowTruth w;
    w.id = j.at("id").get<std::string>();
    w.kind = j.at("kind").get<std::string>();
    w.duplicateOf = j.at("duplicate_of").get<std::string>();
    w.removedRole = j.at("removed_role").is_string() ? roleIndex(j.at("removed_role").get<std::string>()) : -1;
    w.phrase = j.at("phrase").get<int>();
    w.section = j.at("section").get<std::uint32_t>();
    w.startBar = j.at("start_bar").get<std::uint32_t>();
    w.barCount = j.at("bar_count").get<std::uint32_t>();
    w.startFrame = j.at("start_frame").get<std::uint64_t>();
    w.endFrame = j.at("end_frame").get<std::uint64_t>();
    w.gainDb = j.at("gain_db").get<double>();
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        const json& rj = j.at("roles").at(kRoleNames[r]);
        RoleWindowTruth& rt = w.roles[r];
        rt.planned = rj.at("planned").get<bool>();
        rt.applied = rj.at("applied").get<bool>();
        rt.signal = signalLevelFromName(rj.at("signal").get<std::string>()).value_or(SignalLevel::Unavailable);
        rt.peakDbfs = numFrom(rj.at("peak_dbfs"));
        rt.rmsDbfs = numFrom(rj.at("rms_dbfs"));
        rt.stemToMixDb = numFrom(rj.at("stem_to_mix_db"));
        rt.onsetStatus = rj.at("onset_status").get<std::string>();
        rt.appliedNoteOns = rj.at("applied_note_ons").get<std::size_t>();
        rt.matchedOnsets = rj.at("matched_onsets").is_null() ? 0 : rj.at("matched_onsets").get<std::size_t>();
        rt.onsetDetected = !rj.at("onset_detected").is_null() && rj.at("onset_detected").get<bool>();
        rt.negativeKind = rj.value("negative_kind", std::string{});
    }
    w.sideMidStatus = j.at("side_mid_status").get<std::string>();
    if (j.at("side_mid_db").is_number()) w.sideMidDb = j.at("side_mid_db").get<double>();
    w.sideIsZero = j.at("side_is_zero").get<bool>();
    w.midIsZero = j.at("mid_is_zero").get<bool>();
    w.clippedSamples = j.at("clipped_samples").get<std::uint64_t>();
    w.melMidStatus = j.at("mel_mid_status").get<std::string>();
    w.melSideStatus = j.at("mel_side_status").get<std::string>();
    w.groupId = j.value("group_id", std::string{});
    w.superGroup = j.value("super_group", std::string{});
    return w;
}

json windowsJson(const std::vector<WindowTruth>& v, bool v2) {
    json a = json::array();
    for (const auto& w : v) a.push_back(windowTruthJson(w, v2));
    return a;
}

std::vector<WindowTruth> windowsFrom(const json& a) {
    std::vector<WindowTruth> v;
    for (const auto& j : a) v.push_back(windowTruthFrom(j));
    return v;
}

std::string dump(const json& j) { return j.dump(2) + "\n"; }

// Empty when the method can produce the predicate, otherwise the reason (DIF-5d-02)
std::string methodNotAttributable(const std::string& predicate, const std::string& method) {
    if (predicate == "observation") return {};
    if (predicate == "role_planned") return method == "code" ? std::string{} : "role_planned is not a perception: method code only";
    if (method == "code") return predicate + " is acoustic: never from code";
    if (predicate == "role_audible" && method != "listening") return "audibility is perceptual: listening only";
    return {};
}

} // namespace

PresenceProfile presenceProfileV1() noexcept { return PresenceProfile{}; }

const char* signalLevelName(SignalLevel s) noexcept {
    switch (s) {
        case SignalLevel::Unavailable: return "UNAVAILABLE";
        case SignalLevel::ExactSilence: return "EXACT_SILENCE";
        case SignalLevel::BelowNumericalFloor: return "BELOW_NUMERICAL_FLOOR";
        case SignalLevel::BelowThreshold: return "BELOW_THRESHOLD";
        case SignalLevel::Present: return "PRESENT";
    }
    return "UNAVAILABLE";
}

std::optional<SignalLevel> signalLevelFromName(std::string_view name) noexcept {
    for (const auto s : {SignalLevel::Unavailable, SignalLevel::ExactSilence, SignalLevel::BelowNumericalFloor,
                         SignalLevel::BelowThreshold, SignalLevel::Present}) {
        if (name == signalLevelName(s)) return s;
    }
    return std::nullopt;
}

std::vector<RoleSpan> plannedSpans(std::span<const audio::MusicIntentEvent> intents,
                                   std::span<const audio::PlannedNoteOff> noteOffs) {
    std::vector<RoleSpan> out;
    out.reserve(intents.size());
    for (const auto& e : intents) {
        std::uint64_t end = e.sampleFrame + e.durationFrames;
        for (const auto& off : noteOffs) {
            if (off.eventId == e.eventId && off.role == e.role) end = off.sampleFrame;
        }
        out.push_back({e.role, e.sampleFrame, (std::max)(end, e.sampleFrame + 1)});
    }
    return out;
}

std::vector<RoleSpan> appliedSpans(std::span<const AppliedEventRecord> applied, std::uint64_t endFrame) {
    std::vector<RoleSpan> out;
    for (const auto& on : applied) {
        if (on.id.type != audio::AudioEventType::NoteOn || on.disposition != EventDisposition::Applied) continue;
        std::uint64_t end = endFrame;
        for (const auto& off : applied) {
            if (off.id.type == audio::AudioEventType::NoteOff && off.disposition == EventDisposition::Applied &&
                off.id.eventId == on.id.eventId && off.id.role == on.id.role && off.id.sampleFrame >= on.id.sampleFrame) {
                end = (std::min)(end, off.id.sampleFrame);
            }
        }
        out.push_back({on.id.role, on.id.sampleFrame, (std::max)(end, on.id.sampleFrame + 1)});
    }
    return out;
}

OnsetIndex buildOnsetIndex(const PackSource& src, double toleranceS) {
    OnsetIndex idx;
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        const auto role = static_cast<audio::MusicRole>(r);
        idx.referencesS[r] = roleReferenceOnsetsS(src.applied, role, src.sampleRate);
        idx.referenceMatched[r].assign(idx.referencesS[r].size(), false);
        if (src.stems[r].empty()) {
            idx.status[r] = "NOT_RUN";
            continue;
        }
        OnsetParams p{};
        p.delta = src.onsetProfile[r].delta;
        const OnsetDetection det = detectOnsetsSeconds(monoFromStereo(src.stems[r]), p, src.sampleRate);
        if (det.status != AnalysisStatus::Ok) {
            idx.status[r] = analysisStatusName(det.status);
            continue;
        }
        std::vector<double> est = det.timesS;
        for (auto& t : est) t -= src.onsetProfile[r].offsetS;
        const OnsetScore sc = matchOnsetsMaxCardinality(idx.referencesS[r], est, toleranceS);
        if (sc.status != AnalysisStatus::Ok) {
            idx.status[r] = analysisStatusName(sc.status);
            continue;
        }
        for (const auto& pr : sc.pairs) idx.referenceMatched[r][pr.reference] = true; // references already sorted
        idx.status[r] = "MEASURED";
    }
    return idx;
}

WindowTruth measureWindow(const PackSource& src, const OnsetIndex& onsets, const WindowRender& w,
                          const PresenceProfile& profile, std::vector<float>* audioOut) {
    WindowTruth t;
    t.startFrame = w.startFrame;
    t.endFrame = w.endFrame;
    t.gainDb = w.gainDb;
    const std::size_t n = (w.endFrame > w.startFrame) ? static_cast<std::size_t>(w.endFrame - w.startFrame) : 0;
    bool inRange = n > 0;
    for (std::size_t r = 0; r < kRoleCount; ++r) inRange = inRange && src.stems[r].size() >= 2 * static_cast<std::size_t>(w.endFrame);
    if (!inRange) {
        if (audioOut != nullptr) audioOut->clear();
        return t; // every level Unavailable
    }

    const double gain = std::pow(10.0, w.gainDb / 20.0);
    const auto fade = static_cast<std::size_t>(std::llround(w.fadeS * src.sampleRate));
    auto envelope = [&](std::size_t k) {
        if (fade == 0) return 1.0;
        if (k < fade) return 0.5 * (1.0 - std::cos(kPi * (static_cast<double>(k) + 0.5) / static_cast<double>(fade)));
        if (k >= n - (std::min)(fade, n)) {
            const std::size_t j = n - 1 - k;
            return 0.5 * (1.0 - std::cos(kPi * (static_cast<double>(j) + 0.5) / static_cast<double>(fade)));
        }
        return 1.0;
    };

    std::vector<float> mix(2 * n, 0.0f);
    std::array<double, kRoleCount> sumSq{};
    std::array<double, kRoleCount> peak{};
    std::array<bool, kRoleCount> allZero{true, true, true, true};
    std::array<bool, kRoleCount> finite{true, true, true, true};
    for (std::size_t k = 0; k < n; ++k) {
        const double e = gain * envelope(k);
        for (std::size_t ch = 0; ch < 2; ++ch) {
            float m = 0.0f;
            for (std::size_t r = 0; r < kRoleCount; ++r) {
                if (!w.include[r]) continue;
                const float s = static_cast<float>(src.stems[r][2 * (static_cast<std::size_t>(w.startFrame) + k) + ch] * e);
                if (!std::isfinite(s)) {
                    finite[r] = false;
                    continue;
                }
                if (s != 0.0f) allZero[r] = false;
                sumSq[r] += static_cast<double>(s) * s;
                peak[r] = (std::max)(peak[r], static_cast<double>(std::abs(s)));
                m += s;
            }
            mix[2 * k + ch] = m;
        }
    }
    double mixSq = 0.0;
    for (const float v : mix) {
        mixSq += static_cast<double>(v) * v;
        if (std::abs(v) >= 1.0f) ++t.clippedSamples;
    }

    const std::vector<RoleSpan> applied = appliedSpans(src.applied, w.endFrame + 1);
    const double fs = static_cast<double>(src.sampleRate);
    const double startS = static_cast<double>(w.startFrame) / fs;
    const double endS = static_cast<double>(w.endFrame) / fs;
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        RoleWindowTruth& rt = t.roles[r];
        const auto role = static_cast<audio::MusicRole>(r);
        rt.planned = std::any_of(src.planned.begin(), src.planned.end(),
                                 [&](const RoleSpan& s) { return s.role == role && overlaps(s, w.startFrame, w.endFrame); });
        rt.applied = std::any_of(applied.begin(), applied.end(),
                                 [&](const RoleSpan& s) { return s.role == role && overlaps(s, w.startFrame, w.endFrame); });
        if (!finite[r]) {
            rt.signal = SignalLevel::Unavailable;
        } else if (allZero[r]) {
            rt.signal = SignalLevel::ExactSilence;
        } else {
            rt.peakDbfs = 20.0 * std::log10(peak[r]);
            rt.rmsDbfs = dbFromPower(sumSq[r] / static_cast<double>(2 * n));
            rt.stemToMixDb = mixSq > 0.0 ? dbFromPower(sumSq[r] / mixSq) : std::numeric_limits<double>::quiet_NaN();
            if (rt.peakDbfs < profile.numericalFloorDbfs) {
                rt.signal = SignalLevel::BelowNumericalFloor;
            } else if (rt.rmsDbfs >= profile.absoluteRmsDbfs && std::isfinite(rt.stemToMixDb) &&
                       rt.stemToMixDb >= profile.stemToMixDb) {
                rt.signal = SignalLevel::Present;
            } else {
                rt.signal = SignalLevel::BelowThreshold;
            }
        }
        rt.onsetStatus = onsets.status[r].empty() ? "NOT_RUN" : onsets.status[r];
        const auto& refs = onsets.referencesS[r];
        for (std::size_t i = 0; i < refs.size(); ++i) {
            if (refs[i] < startS || refs[i] >= endS) continue;
            ++rt.appliedNoteOns;
            if (w.include[r] && i < onsets.referenceMatched[r].size() && onsets.referenceMatched[r][i]) ++rt.matchedOnsets;
        }
        rt.onsetDetected = rt.onsetStatus == "MEASURED" && rt.matchedOnsets > 0;
    }

    const SideMidResult sm = sideMid(mix);
    t.sideMidStatus = analysisStatusName(sm.status);
    t.sideMidDb = sm.db;
    t.sideIsZero = sm.sideIsZero;
    t.midIsZero = sm.midIsZero;
    if (audioOut != nullptr) *audioOut = std::move(mix);
    return t;
}

std::vector<std::uint8_t> encodeWavStereo16(std::span<const float> interleaved, std::uint32_t sampleRate) {
    const auto dataBytes = static_cast<std::uint32_t>(interleaved.size() * 2);
    std::vector<std::uint8_t> out;
    out.reserve(44 + dataBytes);
    auto u32 = [&](std::uint32_t v) {
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
    };
    auto u16 = [&](std::uint16_t v) {
        out.push_back(static_cast<std::uint8_t>(v));
        out.push_back(static_cast<std::uint8_t>(v >> 8));
    };
    auto tag = [&](const char* s) { out.insert(out.end(), s, s + 4); };
    tag("RIFF");
    u32(36 + dataBytes);
    tag("WAVE");
    tag("fmt ");
    u32(16);
    u16(1);
    u16(2);
    u32(sampleRate);
    u32(sampleRate * 4);
    u16(4);
    u16(16);
    tag("data");
    u32(dataBytes);
    for (const float raw : interleaved) {
        const float s = std::isfinite(raw) ? std::clamp(raw, -1.0f, 1.0f) : 0.0f;
        u16(static_cast<std::uint16_t>(static_cast<std::int16_t>(std::round(s * 32767.0f))));
    }
    return out;
}

std::string packSeedCommitment(std::uint64_t seed) {
    return sha256Hex(std::string_view(std::string(kEvaluationPackVersion) + "|selection_seed|" + std::to_string(seed)));
}

std::string packSeedCommitmentFor(const std::string& packVersion, std::uint64_t seed) {
    if (packVersion == kEvaluationPackVersion || packVersion == kEvaluationPackVersionV2 || packVersion == kEvaluationPackVersionV3) {
        return packSeedCommitment(seed); // historical prefix, kept so that the sealed v1-v3 packs stay verifiable
    }
    return sha256Hex(std::string_view(packVersion + "|selection_seed|" + std::to_string(seed)));
}

std::string fixtureSeedCommitment(const std::string& packVersion, std::uint64_t seed) {
    return sha256Hex(std::string_view(packVersion + "|fixture_seed|" + std::to_string(seed)));
}

std::array<PackRoleUnits, kRoleCount> packUnitStructure(const TruthBundle& t) {
    std::array<PackRoleUnits, kRoleCount> out{};
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        std::set<std::pair<std::string, bool>> units;
        std::map<std::string, std::set<std::string>> negativeKinds; // super-group -> kinds of its negatives
        for (const auto& w : t.blind) {
            if (w.kind == "catch" || w.superGroup.empty()) continue;
            const bool pos = w.roles[r].signal == SignalLevel::Present;
            units.insert({w.superGroup, pos});
            if (!pos) negativeKinds[w.superGroup].insert(w.roles[r].negativeKind);
        }
        PackRoleUnits& u = out[r];
        u.units = units.size();
        for (const auto& [sg, pos] : units) {
            if (pos) {
                ++u.positiveUnits;
            } else {
                ++u.negativeUnits;
                if (negativeKinds[sg] == std::set<std::string>{"removal"}) ++u.negativeUnitsRemovalOnly;
            }
        }
        u.distinctAssignments = presenceV2Binomial(u.units, u.positiveUnits);
        u.pMin = u.distinctAssignments < kPresenceV2ExactLimit ? (u.distinctAssignments > 0.0 ? 1.0 / u.distinctAssignments : 1.0)
                                                                : 1.0 / (1.0 + static_cast<double>(kPresenceV2DefaultPermutations));
        u.ok = u.positiveUnits >= kPackMinUnitsPerClass && u.negativeUnits >= kPackMinUnitsPerClass && u.pMin <= kPackMaxPMin;
    }
    return out;
}

std::size_t chooseRemovalRoleV4(const std::vector<std::size_t>& presentRoles, const std::string& superGroup,
                                const std::array<std::set<std::string>, kRoleCount>& negativeCoverage,
                                const std::array<std::size_t, kRoleCount>& removals) {
    auto key = [&](std::size_t r) {
        return std::tuple{negativeCoverage[r].contains(superGroup) ? 1 : 0, negativeCoverage[r].size(), removals[r], r};
    };
    std::size_t best = presentRoles.front();
    for (const auto r : presentRoles) {
        if (key(r) < key(best)) best = r;
    }
    return best;
}

std::string truthToJson(const TruthBundle& t) {
    json j;
    j["pack_version"] = t.packVersion;
    j["source"] = t.sourceName;
    j["pack_seed"] = t.packSeed;
    j["seed_commitment_sha256"] = t.seedSha256;
    j["default_seed"] = t.defaultSeed;
    j["presence_profile"] = {{"version", t.profile.version},
                             {"absolute_rms_dbfs", t.profile.absoluteRmsDbfs},
                             {"stem_to_mix_db", t.profile.stemToMixDb},
                             {"numerical_floor_dbfs", t.profile.numericalFloorDbfs}};
    j["config"] = {{"blind_window_s", t.config.blindWindowS},
                   {"fade_s", t.config.fadeS},
                   {"duplicate_gain_db", t.config.duplicateGainDb},
                   {"duplicate_shift_s", t.config.duplicateShiftS},
                   {"windows_per_mask_group", t.config.windowsPerMaskGroup},
                   {"stereo_margin_db", t.config.stereoMarginDb},
                   {"onset_tolerance_s", t.config.onsetToleranceS},
                   {"click_resolution_s", t.config.clickResolutionS}};
    j["onset_profile_sha256"] = t.onsetProfileSha256;
    const bool v2 = isGroupedPackVersion(t.packVersion); // v2 and v3 carry the musical groups
    j["blind"] = windowsJson(t.blind, v2);
    j["diagnostic"] = windowsJson(t.diagnostic, v2);
    j["phrases"] = windowsJson(t.phrases, v2);
    j["altered_mask_novel"] = t.alteredMaskNovel;
    if (v2) {
        j["grouping_rule"] = t.groupingRule;
        j["musical_groups"] = t.musicalGroups;
        j["reference_groups"] = t.referenceGroups;
        j["expected_n_eff"] = {{"positives", t.expectedPositiveNeff}, {"negatives", t.expectedNegativeNeff},
                               {"assumption", "one claim per (window, role) on test and removal windows"}};
        json rem = json::object();
        for (std::size_t r = 0; r < kRoleCount; ++r) rem[kRoleNames[r]] = t.removalsPerRole[r];
        j["removals_per_role"] = rem;
    }
    j["public_blind_files"] = t.publicBlindFiles;
    j["public_diagnostic_files"] = t.publicDiagnosticFiles;
    if (t.packVersion == kEvaluationPackVersionV4) {
        j["fixture_seed"] = t.fixtureSeed ? json(*t.fixtureSeed) : json(nullptr);
        j["fixture_seed_commitment_sha256"] = t.fixtureSeedSha256;
        json us = json::object();
        for (std::size_t r = 0; r < kRoleCount; ++r) {
            const auto& u = t.unitStructure[r];
            us[kRoleNames[r]] = {{"units", u.units}, {"positive_units", u.positiveUnits}, {"negative_units", u.negativeUnits},
                                 {"negative_units_removal_only", u.negativeUnitsRemovalOnly},
                                 {"distinct_assignments", u.distinctAssignments}, {"p_min", u.pMin}, {"ok", u.ok}};
        }
        j["unit_structure"] = {{"statistic", kPresenceStatsV2Profile}, {"per_role", us}};
    }
    return dump(j);
}

std::optional<TruthBundle> truthFromJson(std::string_view text, std::string* error) {
    try {
        const json j = json::parse(text);
        TruthBundle t;
        t.packVersion = j.at("pack_version").get<std::string>();
        if (t.packVersion != kEvaluationPackVersion && !isGroupedPackVersion(t.packVersion)) {
            throw std::runtime_error("unsupported pack version " + t.packVersion);
        }
        t.sourceName = j.at("source").get<std::string>();
        t.packSeed = j.at("pack_seed").get<std::uint64_t>();
        t.seedSha256 = j.at("seed_commitment_sha256").get<std::string>();
        t.defaultSeed = j.at("default_seed").get<bool>();
        const json& p = j.at("presence_profile");
        t.profile.absoluteRmsDbfs = p.at("absolute_rms_dbfs").get<double>();
        t.profile.stemToMixDb = p.at("stem_to_mix_db").get<double>();
        t.profile.numericalFloorDbfs = p.at("numerical_floor_dbfs").get<double>();
        const json& c = j.at("config");
        t.config.blindWindowS = c.at("blind_window_s").get<double>();
        t.config.fadeS = c.at("fade_s").get<double>();
        t.config.duplicateGainDb = c.at("duplicate_gain_db").get<double>();
        t.config.duplicateShiftS = c.at("duplicate_shift_s").get<double>();
        t.config.windowsPerMaskGroup = c.at("windows_per_mask_group").get<std::size_t>();
        t.config.stereoMarginDb = c.at("stereo_margin_db").get<double>();
        t.config.onsetToleranceS = c.at("onset_tolerance_s").get<double>();
        t.config.clickResolutionS = c.at("click_resolution_s").get<double>();
        t.onsetProfileSha256 = j.at("onset_profile_sha256").get<std::string>();
        t.blind = windowsFrom(j.at("blind"));
        t.diagnostic = windowsFrom(j.at("diagnostic"));
        t.phrases = windowsFrom(j.at("phrases"));
        t.alteredMaskNovel = j.at("altered_mask_novel").get<bool>();
        if (isGroupedPackVersion(t.packVersion)) {
            t.groupingRule = j.at("grouping_rule").get<std::string>();
            t.musicalGroups = j.at("musical_groups").get<std::size_t>();
            t.referenceGroups = j.at("reference_groups").get<std::size_t>();
            t.expectedPositiveNeff = j.at("expected_n_eff").at("positives").get<double>();
            t.expectedNegativeNeff = j.at("expected_n_eff").at("negatives").get<double>();
            for (std::size_t r = 0; r < kRoleCount; ++r) t.removalsPerRole[r] = j.at("removals_per_role").at(kRoleNames[r]).get<std::size_t>();
        }
        t.publicBlindFiles = j.at("public_blind_files").get<std::map<std::string, std::string>>();
        t.publicDiagnosticFiles = j.at("public_diagnostic_files").get<std::map<std::string, std::string>>();
        if (t.packVersion == kEvaluationPackVersionV4) {
            if (!j.at("fixture_seed").is_null()) t.fixtureSeed = j.at("fixture_seed").get<std::uint64_t>();
            t.fixtureSeedSha256 = j.at("fixture_seed_commitment_sha256").get<std::string>();
            t.unitStructure = packUnitStructure(t); // recomputed from the windows, never trusted from the file
        }
        return t;
    } catch (const std::exception& e) {
        if (error != nullptr) *error = e.what();
        return std::nullopt;
    }
}

std::vector<std::string> sourcePhraseGroups(const PackSource& src, std::string* rule, std::string* error, bool symbolic) {
    std::vector<std::string> ids;
    if (src.intents.empty()) {
        if (rule != nullptr) *rule = "source_phrase_only";
        for (const auto& p : src.phrases) ids.push_back("p" + std::to_string(p.index));
        return ids;
    }
    if (rule != nullptr) *rule = symbolic ? "per_phrase_symbolic_fingerprint" : "per_phrase_content_fingerprint";
    for (const auto& p : src.phrases) {
        std::vector<audio::MusicIntentEvent> own;
        for (const auto& e : src.intents) {
            if (e.sampleFrame >= p.startFrame && e.sampleFrame < p.endFrame) own.push_back(e);
        }
        const auto fp = symbolic ? symbolicPhraseFingerprint(own, src.noteOffs, p.startFrame, p.endFrame, p.barCount)
                                 : phraseContentFingerprint(own, src.noteOffs, p.startFrame, src.sampleRate);
        if (!fp) {
            if (error != nullptr) *error = "per-phrase content fingerprint not computable for phrase " + std::to_string(p.index);
            return {};
        }
        std::ostringstream id;
        id << (symbolic ? 's' : 'g') << std::hex << std::setw(16) << std::setfill('0') << *fp;
        ids.push_back(id.str());
    }
    return ids;
}

namespace {

PackBuild buildPackImpl(const PackSource& src, std::uint64_t packSeed, const PackConfig& cfg, const PresenceProfile& profile,
                        int version) {
    PackBuild b;
    TruthBundle& truth = b.truth;
    truth.packVersion = packVersionName(version);
    truth.sourceName = src.name;
    truth.packSeed = packSeed;
    truth.seedSha256 = packSeedCommitmentFor(truth.packVersion, packSeed);
    if (version >= 4 && src.fixtureSeed) {
        truth.fixtureSeed = src.fixtureSeed;
        truth.fixtureSeedSha256 = fixtureSeedCommitment(truth.packVersion, *src.fixtureSeed);
    }
    truth.defaultSeed = (packSeed == kDefaultPackSeed);
    truth.profile = profile;
    truth.config = cfg;
    truth.onsetProfileSha256 = src.onsetProfileSha256;

    const auto blindFrames = static_cast<std::uint64_t>(std::llround(cfg.blindWindowS * src.sampleRate));
    if (src.sampleRate == 0 || src.phrases.empty() || blindFrames == 0) b.errors.push_back("empty source or window");
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        if (src.stems[r].empty() || src.stems[r].size() != src.stems[0].size()) b.errors.push_back("stems missing or of different length");
    }
    for (const auto& p : src.phrases) {
        if (p.endFrame - p.startFrame < blindFrames + static_cast<std::uint64_t>(std::llround(cfg.duplicateShiftS * src.sampleRate))) {
            b.errors.push_back("blind window (plus duplicate shift) longer than phrase " + std::to_string(p.index));
        }
        if (2 * p.endFrame > src.stems[0].size()) b.errors.push_back("phrase " + std::to_string(p.index) + " outside the stems");
    }
    if (!b.errors.empty()) return b;

    const OnsetIndex onsets = buildOnsetIndex(src, cfg.onsetToleranceS);
    SelectionRng rng(packSeed);

    // Blind excerpt of every phrase: planned mask (selection) and presence calibration evidence
    std::vector<std::uint32_t> mask(src.phrases.size(), 0);
    std::vector<WindowTruth> excerpt(src.phrases.size());
    for (std::size_t i = 0; i < src.phrases.size(); ++i) {
        const auto& p = src.phrases[i];
        WindowTruth t = measureWindow(src, onsets, {p.startFrame, p.startFrame + blindFrames, {true, true, true, true}, 0.0, cfg.fadeS}, profile);
        t.id = "phrase_" + std::to_string(p.index);
        t.kind = "calibration";
        t.phrase = static_cast<int>(p.index);
        t.section = p.section;
        t.startBar = p.startBar;
        t.barCount = p.barCount;
        for (std::size_t r = 0; r < kRoleCount; ++r) mask[i] |= (t.roles[r].planned ? 1U : 0U) << r;
        excerpt[i] = t;
    }
    truth.phrases = excerpt;
    b.phrasesMeasured = excerpt.size();

    struct Ref {
        std::size_t role;
        std::uint32_t section;
        std::size_t phrase;
    };
    struct BlindItem {
        WindowRender render;
        WindowTruth meta;
    };
    std::vector<std::size_t> tests;
    std::vector<Ref> refs;
    std::vector<BlindItem> items;
    std::set<std::uint32_t> sections;
    for (const auto& p : src.phrases) sections.insert(p.section);
    // Opaque identifiers from the selection stream
    std::set<std::string> ids;
    auto newId = [&]() {
        for (;;) {
            std::string id = hexId(rng.next());
            if (ids.insert(id).second) return id;
        }
    };
    auto phraseMeta = [&](std::size_t i, const std::string& kind) {
        WindowTruth m;
        m.kind = kind;
        m.phrase = static_cast<int>(src.phrases[i].index);
        m.section = src.phrases[i].section;
        m.startBar = src.phrases[i].startBar;
        m.barCount = src.phrases[i].barCount;
        return m;
    };
    auto presentRoles = [&](std::size_t i) {
        std::vector<std::size_t> v;
        for (std::size_t r = 0; r < kRoleCount; ++r) {
            if (excerpt[i].roles[r].signal == SignalLevel::Present) v.push_back(r);
        }
        return v;
    };
    const auto duplicateShift = static_cast<std::uint64_t>(std::llround(cfg.duplicateShiftS * src.sampleRate));
    std::vector<std::string> groupOf;
    if (version >= 2) {
        std::string groupError;
        groupOf = sourcePhraseGroups(src, &truth.groupingRule, &groupError, version >= 3);
        if (groupOf.size() != src.phrases.size()) {
            b.errors.push_back("musical grouping failed: " + (groupError.empty() ? std::string("size mismatch") : groupError));
            return b;
        }
    }

    if (version == 1) {
    // Test windows: up to k phrases per (section, planned mask), drawn by the selection stream
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::vector<std::size_t>> groups;
    for (std::size_t i = 0; i < src.phrases.size(); ++i) groups[{src.phrases[i].section, mask[i]}].push_back(i);
    for (auto& [key, members] : groups) {
        shuffle(members, rng);
        for (std::size_t k = 0; k < members.size() && k < cfg.windowsPerMaskGroup; ++k) tests.push_back(members[k]);
    }
    std::sort(tests.begin(), tests.end());
    std::set<std::size_t> used(tests.begin(), tests.end());

    // Altered-truth item: a phrase with >= 2 roles present, one present role removed. Preferred (AG-5d-03): the
    // remaining role set equals the planned mask of some phrase, so the item is not recognisable by counting roles.
    // Phrases outside the tests first; a novel role set is recorded in the sealed truth.
    const std::set<std::uint32_t> plannedMasks(mask.begin(), mask.end());
    struct AlteredCandidate {
        std::size_t phrase;
        std::size_t role;
    };
    auto alteredCandidates = [&](bool unusedOnly, bool existingMaskOnly) {
        std::vector<AlteredCandidate> v;
        for (std::size_t i = 0; i < src.phrases.size(); ++i) {
            if (unusedOnly && used.contains(i)) continue;
            const auto roles = presentRoles(i);
            if (roles.size() < 2) continue;
            std::uint32_t present = 0;
            for (const auto r : roles) present |= 1U << r;
            for (const auto r : roles) {
                if (!existingMaskOnly || plannedMasks.contains(present & ~(1U << r))) v.push_back({i, r});
            }
        }
        return v;
    };
    std::vector<AlteredCandidate> alteredPool = alteredCandidates(true, true);
    if (alteredPool.empty()) alteredPool = alteredCandidates(false, true);
    truth.alteredMaskNovel = alteredPool.empty();
    if (alteredPool.empty()) alteredPool = alteredCandidates(true, false);
    if (alteredPool.empty()) alteredPool = alteredCandidates(false, false);
    std::optional<std::size_t> alteredPhrase;
    int removedRole = -1;
    if (!alteredPool.empty()) {
        const AlteredCandidate pick = alteredPool[rng.below(alteredPool.size())];
        alteredPhrase = pick.phrase;
        removedRole = static_cast<int>(pick.role);
        used.insert(pick.phrase);
    }
    const std::size_t duplicateSource = tests[rng.below(tests.size())];

    // Labelled references: solo stem of each role per section, from phrases that are not used as test items
    for (std::size_t r = 0; r < kRoleCount; ++r) {
        for (const auto s : sections) {
            std::vector<std::size_t> cands;
            for (std::size_t i = 0; i < src.phrases.size(); ++i) {
                if (src.phrases[i].section == s && !used.contains(i) && excerpt[i].roles[r].signal == SignalLevel::Present) {
                    cands.push_back(i);
                }
            }
            if (!cands.empty()) refs.push_back({r, s, cands[rng.below(cands.size())]});
        }
    }

    std::map<std::size_t, std::string> testIds;
    for (const auto i : tests) {
        BlindItem it{{src.phrases[i].startFrame, src.phrases[i].startFrame + blindFrames, {true, true, true, true}, 0.0, cfg.fadeS},
                     phraseMeta(i, "test")};
        it.meta.id = newId();
        testIds[i] = it.meta.id;
        items.push_back(it);
    }
    {
        const std::size_t i = duplicateSource;
        BlindItem it{{src.phrases[i].startFrame + duplicateShift, src.phrases[i].startFrame + duplicateShift + blindFrames,
                      {true, true, true, true}, cfg.duplicateGainDb, cfg.fadeS},
                     phraseMeta(i, "duplicate")};
        it.meta.id = newId();
        it.meta.duplicateOf = testIds[i];
        items.push_back(it);
    }
    if (alteredPhrase) {
        const std::size_t i = *alteredPhrase;
        BlindItem it{{src.phrases[i].startFrame, src.phrases[i].startFrame + blindFrames, {true, true, true, true}, 0.0, cfg.fadeS},
                     phraseMeta(i, "altered")};
        it.render.include[static_cast<std::size_t>(removedRole)] = false;
        it.meta.removedRole = removedRole;
        it.meta.id = newId();
        items.push_back(it);
    }
    {
        BlindItem it{{src.phrases[0].startFrame, src.phrases[0].startFrame + blindFrames, {false, false, false, false}, 0.0, cfg.fadeS},
                     WindowTruth{}};
        it.meta.kind = "catch";
        it.meta.phrase = -1;
        it.meta.id = newId();
        items.push_back(it);
    }
    } else {
        // ---- evaluation_pack_v2 (5e-11, DIF-5e.0-02) ----
        std::map<std::string, std::vector<std::size_t>> members;
        std::vector<std::string> order;
        for (std::size_t i = 0; i < src.phrases.size(); ++i) {
            if (!members.contains(groupOf[i])) order.push_back(groupOf[i]);
            members[groupOf[i]].push_back(i);
        }
        truth.musicalGroups = order.size();
        // Reference groups: one per section with at least two groups, among the groups lying in that section with
        // every role present; never tested, so that a labelled solo stem never shows the material of a test window,
        // and every section keeps at least one test group
        std::set<std::string> reserved;
        for (const auto s : sections) {
            std::vector<std::string> inSectionGroups, cands;
            for (const auto& g : order) {
                const auto& m = members[g];
                const bool inSection = std::all_of(m.begin(), m.end(), [&](std::size_t i) { return src.phrases[i].section == s; });
                if (!inSection) continue;
                inSectionGroups.push_back(g);
                if (presentRoles(m.front()).size() == kRoleCount) cands.push_back(g);
            }
            if (cands.empty() || inSectionGroups.size() < 2) continue;
            const std::string g = cands[rng.below(cands.size())];
            reserved.insert(g);
            const auto& m = members[g];
            const std::size_t phrase = m[rng.below(m.size())];
            for (std::size_t r = 0; r < kRoleCount; ++r) refs.push_back({r, s, phrase});
        }
        truth.referenceGroups = reserved.size();
        // One test window per remaining group
        std::vector<std::string> testGroups;
        for (const auto& g : order) {
            if (!reserved.contains(g)) testGroups.push_back(g);
        }
        std::map<std::string, std::size_t> testPhraseOf;
        for (const auto& g : testGroups) {
            const auto& m = members[g];
            testPhraseOf[g] = m[rng.below(m.size())];
            tests.push_back(testPhraseOf[g]);
        }
        std::sort(tests.begin(), tests.end());
        if (tests.empty()) {
            b.errors.emplace_back("no musical group left for test windows");
            return b;
        }
        std::map<std::size_t, std::string> testIds;
        for (const auto i : tests) {
            BlindItem it{{src.phrases[i].startFrame, src.phrases[i].startFrame + blindFrames, {true, true, true, true}, 0.0, cfg.fadeS},
                         phraseMeta(i, "test")};
            it.meta.groupId = groupOf[i];
            it.meta.id = newId();
            testIds[i] = it.meta.id;
            items.push_back(it);
        }
        // Removal negatives: one per test group, in selection-stream order, removing the present role with the fewest
        // removals so far (balance per role); from another phrase of the group when there is one. Never an empty window.
        std::vector<std::string> shuffled = testGroups;
        shuffle(shuffled, rng);
        // v4 (E4 bis): super-groups where each role is already negative, first from the test windows (estimated on the
        // phrase excerpt), then from every removal; the role choice balances them and consumes no draw of the stream
        std::array<std::set<std::string>, kRoleCount> negCovered{};
        if (version >= 4) {
            for (const auto t : tests) {
                for (std::size_t r = 0; r < kRoleCount; ++r) {
                    if (excerpt[t].roles[r].signal != SignalLevel::Present) negCovered[r].insert(t3SuperGroup(static_cast<int>(src.phrases[t].index)));
                }
            }
        }
        for (const auto& g : shuffled) {
            std::vector<std::size_t> others;
            for (const auto i : members[g]) {
                if (i != testPhraseOf[g]) others.push_back(i);
            }
            const std::size_t i = others.empty() ? testPhraseOf[g] : others[rng.below(others.size())];
            const auto roles = presentRoles(i);
            if (roles.size() < 2) continue;
            std::size_t best = roles.front();
            if (version >= 4) {
                best = chooseRemovalRoleV4(roles, t3SuperGroup(static_cast<int>(src.phrases[i].index)), negCovered, truth.removalsPerRole);
                negCovered[best].insert(t3SuperGroup(static_cast<int>(src.phrases[i].index)));
            } else {
                for (const auto r : roles) {
                    if (truth.removalsPerRole[r] < truth.removalsPerRole[best]) best = r;
                }
            }
            ++truth.removalsPerRole[best];
            BlindItem it{{src.phrases[i].startFrame, src.phrases[i].startFrame + blindFrames, {true, true, true, true}, 0.0, cfg.fadeS},
                         phraseMeta(i, "removal")};
            it.render.include[best] = false;
            it.meta.removedRole = static_cast<int>(best);
            it.meta.groupId = g;
            it.meta.id = newId();
            items.push_back(it);
        }
        {
            const std::size_t i = tests[rng.below(tests.size())];
            BlindItem it{{src.phrases[i].startFrame + duplicateShift, src.phrases[i].startFrame + duplicateShift + blindFrames,
                          {true, true, true, true}, cfg.duplicateGainDb, cfg.fadeS},
                         phraseMeta(i, "duplicate")};
            it.meta.groupId = groupOf[i];
            it.meta.id = newId();
            it.meta.duplicateOf = testIds[i];
            items.push_back(it);
        }
        {
            BlindItem it{{src.phrases[0].startFrame, src.phrases[0].startFrame + blindFrames, {false, false, false, false}, 0.0, cfg.fadeS},
                         WindowTruth{}};
            it.meta.kind = "catch";
            it.meta.phrase = -1;
            it.meta.groupId = "catch";
            it.meta.id = newId();
            items.push_back(it);
        }
    }

    // ---- public_blind ----
    json windowsPublic = json::array();
    for (const auto& it : items) {
        std::vector<float> audio;
        WindowTruth t = measureWindow(src, onsets, it.render, profile, &audio);
        t.id = it.meta.id;
        t.kind = it.meta.kind;
        t.duplicateOf = it.meta.duplicateOf;
        t.removedRole = it.meta.removedRole;
        t.phrase = it.meta.phrase;
        t.section = it.meta.section;
        t.startBar = it.meta.startBar;
        t.barCount = it.meta.barCount;
        t.groupId = it.meta.groupId;
        if (version >= 4 && t.phrase >= 0) t.superGroup = t3SuperGroup(t.phrase); // D-M2-64, from the plan
        if (version >= 2 && t.kind != "catch") {
            for (std::size_t r = 0; r < kRoleCount; ++r) {
                if (t.removedRole == static_cast<int>(r)) t.roles[r].negativeKind = "removal";
                else if (t.roles[r].signal != SignalLevel::Present) t.roles[r].negativeKind = "natural";
            }
        }
        if (t.kind == "catch") {
            for (auto& rt : t.roles) {
                rt.planned = false;  // synthetic silence: not an excerpt of the run
                rt.applied = false;
                rt.appliedNoteOns = 0;
            }
        }
        auto mid = melPng(channelMix(audio, false), src.sampleRate);
        auto side = melPng(channelMix(audio, true), src.sampleRate);
        t.melMidStatus = mid.first;
        t.melSideStatus = side.first;
        b.publicBlind[t.id + ".wav"] = encodeWavStereo16(audio, src.sampleRate);
        b.publicBlind[t.id + "_mid.png"] = std::move(mid.second);
        b.publicBlind[t.id + "_side.png"] = std::move(side.second);
        truth.blind.push_back(t);
    }
    std::sort(truth.blind.begin(), truth.blind.end(), [](const WindowTruth& a, const WindowTruth& c) { return a.id < c.id; });
    if (version >= 2) {
        // Expected n_eff with one claim per (window, role) on the test and removal windows (DIF-5e.0-02)
        std::map<std::string, std::size_t> pos, neg;
        for (const auto& t : truth.blind) {
            if (t.kind != "test" && t.kind != "removal") continue;
            for (const auto& rt : t.roles) ++(rt.signal == SignalLevel::Present ? pos : neg)[t.groupId];
        }
        auto neff = [](const std::map<std::string, std::size_t>& m) {
            std::vector<std::size_t> v;
            for (const auto& [g, c] : m) v.push_back(c);
            return effectiveSampleSize(v);
        };
        truth.expectedPositiveNeff = neff(pos);
        truth.expectedNegativeNeff = neff(neg);
    }
    for (const auto& t : truth.blind) {
        windowsPublic.push_back({{"id", t.id}, {"audio", t.id + ".wav"}, {"mel_mid", t.id + "_mid.png"}, {"mel_side", t.id + "_side.png"}});
    }
    json refsPublic = json::array();
    for (const auto& ref : refs) {
        const auto& p = src.phrases[ref.phrase];
        WindowRender wr{p.startFrame, p.startFrame + blindFrames, {false, false, false, false}, 0.0, cfg.fadeS};
        wr.include[ref.role] = true;
        std::vector<float> audio;
        (void)measureWindow(src, onsets, wr, profile, &audio);
        const std::string name = std::string("ref_") + kRoleNames[ref.role] + "_s" + std::to_string(ref.section) + "_mid.png";
        b.publicBlind[name] = melPng(channelMix(audio, false), src.sampleRate).second;
        refsPublic.push_back({{"role", kRoleNames[ref.role]}, {"section_label", "s" + std::to_string(ref.section)}, {"mel_mid", name}});
    }
    b.references = refs.size();

    auto commonPack = [&](const char* mode) {
        json j;
        j["pack_version"] = packVersionName(version);
        j["mode"] = mode;
        j["result_schema"] = kEvaluationResultSchema;
        j["claims_version"] = kClaimsVersion;
        j["descriptors_version"] = "descriptors_v1";
        j["sample_rate"] = src.sampleRate;
        j["channels"] = 2;
        j["sample_format"] = "pcm_s16le";
        j["fade_s"] = cfg.fadeS;
        j["mel"] = {{"bands", kDescriptorsV1Mel.bands}, {"f_min_hz", kDescriptorsV1Mel.fMinHz}, {"f_max_hz", kDescriptorsV1Mel.fMaxHz},
                    {"db_range", kDescriptorsV1Mel.dbRange}, {"stft_size", kDescriptorsV1Stft.fftSize}, {"hop", kDescriptorsV1Stft.hop},
                    {"image", "column = STFT frame, row = mel band (low at the bottom), grey = normalised dB"}};
        j["roles"] = json(std::vector<std::string>(kRoleNames.begin(), kRoleNames.end()));
        j["methods"] = json(std::vector<std::string>(kMethods.begin(), kMethods.end()));
        j["predicates"] = json(std::vector<std::string>(kPredicates.begin(), kPredicates.end()));
        j["artifact_kinds"] = json(std::vector<std::string>(kArtifactKinds.begin(), kArtifactKinds.end()));
        j["undetermined"] = "claimed_value null = not determinable (counted apart, never a success)";
        return j;
    };
    {
        json j = commonPack("blind");
        j["window_duration_s"] = cfg.blindWindowS;
        j["window_frames"] = blindFrames;
        j["seed_commitment_sha256"] = truth.seedSha256;
        if (version >= 4) j["fixture_seed_commitment_sha256"] = truth.fixtureSeedSha256;
        j["windows"] = windowsPublic;
        j["references"] = refsPublic;
        b.publicBlind["pack.json"] = bytesOf(dump(j));
    }
    truth.publicBlindFiles = hashMap(b.publicBlind);
    b.publicBlind["SHA256SUMS"] = bytesOf(sha256Sums(b.publicBlind));
    truth.publicBlindFiles["SHA256SUMS"] = sha256Of(b.publicBlind["SHA256SUMS"]);

    // ---- public_diagnostic: full phrases of the test windows, absolute timing, truth visible ----
    json windowsDiag = json::array();
    std::vector<StaffOnset> detected;
    std::array<std::pair<float, float>, kRoleCount> pitchRange{};
    if (version >= 2) {
        for (std::size_t r = 0; r < kRoleCount; ++r) {
            const auto releases = roleReleaseTimesS(src.applied, static_cast<audio::MusicRole>(r), src.sampleRate);
            const auto d = classifyRoleOnsets(r, src.stems[r], src.onsetProfile[r], onsets.referencesS[r], releases, src.sampleRate,
                                              cfg.onsetToleranceS);
            detected.insert(detected.end(), d.begin(), d.end());
        }
        for (auto& rg : pitchRange) rg = {std::numeric_limits<float>::max(), 0.0f};
        for (const auto& e : src.intents) {
            auto& rg = pitchRange[static_cast<std::size_t>(e.role)];
            if (e.pitchHz > 0.0f && std::isfinite(e.pitchHz)) {
                rg.first = (std::min)(rg.first, e.pitchHz);
                rg.second = (std::max)(rg.second, e.pitchHz);
            }
        }
    }
    for (const auto i : tests) {
        const auto& p = src.phrases[i];
        std::vector<float> audio;
        WindowTruth t = measureWindow(src, onsets, {p.startFrame, p.endFrame, {true, true, true, true}, 0.0, cfg.fadeS}, profile, &audio);
        std::ostringstream id;
        id << "p" << std::setw(2) << std::setfill('0') << p.index;
        t.id = id.str();
        t.kind = "test";
        t.phrase = static_cast<int>(p.index);
        t.section = p.section;
        t.startBar = p.startBar;
        t.barCount = p.barCount;
        auto mid = melPng(channelMix(audio, false), src.sampleRate);
        auto side = melPng(channelMix(audio, true), src.sampleRate);
        t.melMidStatus = mid.first;
        t.melSideStatus = side.first;
        b.publicDiagnostic[t.id + ".wav"] = encodeWavStereo16(audio, src.sampleRate);
        b.publicDiagnostic[t.id + "_mid.png"] = std::move(mid.second);
        b.publicDiagnostic[t.id + "_side.png"] = std::move(side.second);
        json stems = json::object();
        for (std::size_t r = 0; r < kRoleCount; ++r) {
            WindowRender wr{p.startFrame, p.endFrame, {false, false, false, false}, 0.0, cfg.fadeS};
            wr.include[r] = true;
            std::vector<float> solo;
            (void)measureWindow(src, onsets, wr, profile, &solo);
            const std::string name = t.id + "_" + kRoleNames[r] + "_mid.png";
            b.publicDiagnostic[name] = melPng(channelMix(solo, false), src.sampleRate).second;
            stems[kRoleNames[r]] = name;
        }
        json entry{{"id", t.id}, {"audio", t.id + ".wav"}, {"mel_mid", t.id + "_mid.png"}, {"mel_side", t.id + "_side.png"},
                   {"stem_mel_mid", stems}, {"phrase", p.index}, {"section", p.section}, {"start_bar", p.startBar},
                   {"bar_count", p.barCount}, {"start_frame", p.startFrame}, {"end_frame", p.endFrame}};
        if (version >= 2) {
            t.groupId = groupOf[i];
            entry["group_id"] = t.groupId;
            // Staff view (5e-06): diagnostic only, never in the blind pack
            StaffViewInput in;
            in.startFrame = p.startFrame;
            in.endFrame = p.endFrame;
            in.sampleRate = src.sampleRate;
            in.pitchRange = pitchRange;
            in.barFrames = p.barFrames;
            std::map<std::pair<std::uint64_t, int>, std::uint64_t> offs;
            for (const auto& o : src.noteOffs) offs[{o.eventId, static_cast<int>(o.role)}] = o.sampleFrame;
            for (const auto& e : src.intents) {
                const auto it = offs.find({e.eventId, static_cast<int>(e.role)});
                in.planned.push_back({static_cast<std::size_t>(e.role), e.sampleFrame,
                                      it != offs.end() ? it->second : e.sampleFrame + e.durationFrames, e.pitchHz});
            }
            for (const auto& a : src.applied) {
                if (a.id.type == audio::AudioEventType::NoteOn && a.disposition == EventDisposition::Applied) {
                    in.appliedNoteOns.emplace_back(static_cast<std::size_t>(a.id.role), a.id.sampleFrame);
                }
            }
            in.detected = detected;
            const std::string staffName = t.id + "_staff.png";
            b.publicDiagnostic[staffName] = renderStaffView(in).png;
            entry["staff_view"] = staffName;
        }
        windowsDiag.push_back(entry);
        truth.diagnostic.push_back(t);
    }
    {
        json j = commonPack("diagnostic");
        j["pack_seed"] = packSeed;
        j["source"] = src.name;
        j["onset_profile_sha256"] = src.onsetProfileSha256;
        j["presence_profile"] = {{"version", profile.version}, {"absolute_rms_dbfs", profile.absoluteRmsDbfs},
                                 {"stem_to_mix_db", profile.stemToMixDb}, {"numerical_floor_dbfs", profile.numericalFloorDbfs}};
        j["windows"] = windowsDiag;
        j["never_blind"] = true;
        if (version >= 2) {
            j["staff_view_legend"] = {{"lanes_top_to_bottom", json::array({"pulso", "corpo", "trama", "vettore"})},
                                      {"top_strip_white", "applied NoteOn"},
                                      {"middle_bars", "planned notes by log pitch"},
                                      {"bottom_strip", "detected onsets: green matched, red unmatched, orange release"},
                                      {"grey_vertical_lines", "bar lines"}};
        }
        b.publicDiagnostic["pack.json"] = bytesOf(dump(j));
        b.publicDiagnostic["truth.json"] = bytesOf(dump(windowsJson(truth.diagnostic, version >= 2)));
    }
    truth.publicDiagnosticFiles = hashMap(b.publicDiagnostic);
    b.publicDiagnostic["SHA256SUMS"] = bytesOf(sha256Sums(b.publicDiagnostic));
    truth.publicDiagnosticFiles["SHA256SUMS"] = sha256Of(b.publicDiagnostic["SHA256SUMS"]);

    // ---- sealed ----
    if (version >= 4) truth.unitStructure = packUnitStructure(truth);
    b.sealed["evaluation_truth.json"] = bytesOf(truthToJson(truth));
    b.sealed["SHA256SUMS"] = bytesOf(sha256Sums(b.sealed));
    b.ok = true;
    return b;
}

} // namespace

PackBuild buildEvaluationPack(const PackSource& src, std::uint64_t packSeed, const PackConfig& cfg, const PresenceProfile& profile) {
    return buildPackImpl(src, packSeed, cfg, profile, 1);
}

PackBuild buildEvaluationPackV2(const PackSource& src, std::uint64_t packSeed, const PackConfig& cfg, const PresenceProfile& profile) {
    return buildPackImpl(src, packSeed, cfg, profile, 2);
}

PackBuild buildEvaluationPackV3(const PackSource& src, std::uint64_t packSeed, const PackConfig& cfg, const PresenceProfile& profile) {
    return buildPackImpl(src, packSeed, cfg, profile, 3);
}

PackBuild buildEvaluationPackV4(const PackSource& src, std::uint64_t packSeed, const PackConfig& cfg, const PresenceProfile& profile) {
    return buildPackImpl(src, packSeed, cfg, profile, 4);
}

// ---- checker ----

ProportionCi wilsonInterval(std::size_t successes, std::size_t trials) noexcept {
    ProportionCi ci;
    ci.successes = successes;
    ci.trials = trials;
    if (trials == 0) return ci;
    constexpr double z = 1.96;
    const double n = static_cast<double>(trials);
    const double p = static_cast<double>(successes) / n;
    const double denom = 1.0 + z * z / n;
    const double centre = (p + z * z / (2.0 * n)) / denom;
    const double half = z * std::sqrt(p * (1.0 - p) / n + z * z / (4.0 * n * n)) / denom;
    ci.value = p;
    ci.low = (std::max)(0.0, centre - half);
    ci.high = (std::min)(1.0, centre + half);
    return ci;
}

CheckReport checkEvaluation(const TruthBundle& truth, std::string_view resultJson, const std::vector<std::string>& sealedFileHashes) {
    CheckReport rep;
    json res;
    try {
        res = json::parse(resultJson);
    } catch (const std::exception& e) {
        rep.error = std::string("result is not valid JSON: ") + e.what();
        return rep;
    }
    if (!res.is_object()) {
        rep.error = "result is not a JSON object";
        return rep;
    }
    rep.checked = true;
    auto inadmissible = [&](std::string why) { rep.inadmissibleReasons.push_back(std::move(why)); };
    auto str = [&](const json& o, const char* k) { return (o.is_object() && o.contains(k) && o[k].is_string()) ? o[k].get<std::string>() : std::string{}; };

    if (str(res, "schema") != kEvaluationResultSchema) inadmissible("schema is not evaluation_result_v0");
    if (str(res, "claims_version") != kClaimsVersion) inadmissible("claims_version is not claims_v0");
    rep.packMode = str(res, "pack_mode");
    const bool blindMode = rep.packMode == "blind";
    if (!blindMode && rep.packMode != "diagnostic") inadmissible("pack_mode is neither blind nor diagnostic");
    const auto& ownFiles = blindMode ? truth.publicBlindFiles : truth.publicDiagnosticFiles;
    std::set<std::string> ownHashes, otherHashes;
    for (const auto& [n, h] : ownFiles) ownHashes.insert(h);
    for (const auto& [n, h] : (blindMode ? truth.publicDiagnosticFiles : truth.publicBlindFiles)) otherHashes.insert(h);
    const std::set<std::string> sealedHashes(sealedFileHashes.begin(), sealedFileHashes.end());
    std::set<std::string> declared; // names of the own-mode files whose hash the result declares

    if (!res.contains("input_hashes") || !res["input_hashes"].is_array() || res["input_hashes"].empty()) {
        inadmissible("no input hashes declared");
    } else {
        for (const auto& h : res["input_hashes"]) {
            const std::string v = h.is_string() ? h.get<std::string>() : std::string{};
            if (sealedHashes.contains(v)) {
                inadmissible("input from sealed/: " + v);
            } else if (ownHashes.contains(v)) {
                for (const auto& [name, hash] : ownFiles) {
                    if (hash == v) declared.insert(name);
                }
            } else if (otherHashes.contains(v)) {
                inadmissible(blindMode ? "diagnostic file presented as blind: " + v : "file of the blind pack in a diagnostic result: " + v);
            } else {
                inadmissible("unknown input: " + v);
            }
        }
    }
    // Mandatory metadata of evaluation_result_v0 (DIF-5d-03): missing or malformed fields make the result
    // inadmissible; an unknown capability is never read as an available one.
    auto nonEmptyString = [&](const json& o, const char* k) { return !str(o, k).empty(); };
    const json evaluator = res.contains("evaluator") ? res["evaluator"] : json();
    if (!evaluator.is_object() || !nonEmptyString(evaluator, "type") || !nonEmptyString(evaluator, "model") ||
        !nonEmptyString(evaluator, "version")) {
        inadmissible("evaluator type, model and version are mandatory strings");
    }
    if (!nonEmptyString(res, "timestamp")) inadmissible("timestamp is mandatory");
    const json channel = res.contains("channel") ? res["channel"] : json();
    const bool channelsOk = channel.is_object() && channel.contains("audio_channels") && channel["audio_channels"].is_number_integer() &&
                            channel["audio_channels"].get<long long>() >= 0 && channel["audio_channels"].get<long long>() <= 64;
    const bool tokensOk = channel.is_object() && channel.contains("tokens_per_s") && channel["tokens_per_s"].is_number() &&
                          std::isfinite(channel["tokens_per_s"].get<double>()) && channel["tokens_per_s"].get<double>() >= 0.0;
    if (!channelsOk) inadmissible("channel.audio_channels is mandatory (integer 0..64; 0 = no audio channel)");
    if (!tokensOk) inadmissible("channel.tokens_per_s is mandatory (number >= 0; 0 = not token-based)");
    const json access = res.contains("access") ? res["access"] : json();
    auto accessFlag = [&](const char* k) -> std::optional<bool> {
        if (access.is_object() && access.contains(k) && access[k].is_boolean()) return access[k].get<bool>();
        return std::nullopt;
    };
    for (const char* k : {"repository", "sealed", "diagnostic_pack", "code_execution"}) {
        if (!accessFlag(k).has_value()) inadmissible(std::string("access.") + k + " is mandatory (boolean)");
    }
    if (accessFlag("sealed").value_or(false)) inadmissible("evaluator declares access to sealed/");
    if (!res.contains("spectrogram_references_used") || !res["spectrogram_references_used"].is_boolean()) {
        inadmissible("spectrogram_references_used is mandatory (boolean)");
    }
    if (!res.contains("claims") || !res["claims"].is_array()) inadmissible("claims is mandatory (array, possibly empty)");
    rep.resultAdmissible = rep.inadmissibleReasons.empty();

    // Blind qualification (D-M2-15): blind pack, admissible, no repository / sealed / diagnostic access declared
    auto notBlind = [&](std::string why) { rep.blindNotQualifiedReasons.push_back(std::move(why)); };
    if (!blindMode) notBlind("diagnostic pack: never blind");
    if (!rep.resultAdmissible) notBlind("result inadmissible");
    for (const char* k : {"repository", "sealed", "diagnostic_pack"}) {
        if (accessFlag(k).value_or(true)) notBlind(std::string("access to ") + k + " declared or undeclared");
    }
    // D-M2-54 D4: running code on the public files is measuring, not perceiving
    if (accessFlag("code_execution").value_or(true)) notBlind("code execution declared or undeclared");
    if (truth.defaultSeed) notBlind("pack built with the public default seed");
    rep.blindQualified = rep.blindNotQualifiedReasons.empty();

    const std::vector<WindowTruth>& windows = blindMode ? truth.blind : truth.diagnostic;
    std::map<std::string, const WindowTruth*> byId;
    for (const auto& w : windows) byId[w.id] = &w;
    const long long audioChannels = channelsOk ? channel["audio_channels"].get<long long>() : 0;
    const double tokensPerS = tokensOk ? channel["tokens_per_s"].get<double>() : 0.0;
    const bool refsUsed = res.contains("spectrogram_references_used") && res["spectrogram_references_used"].is_boolean() &&
                          res["spectrogram_references_used"].get<bool>();

    const json claims = res.contains("claims") && res["claims"].is_array() ? res["claims"] : json::array();
    // Values of boolean claims, for the controls: (window, predicate, args) -> value
    std::map<std::string, std::map<std::string, bool>> values;
    std::set<std::string> seenClaims;
    // Labelled spectrogram references of the mode: ref_* (blind), per-stem mel <id>_<role>_mid.png (diagnostic)
    const bool referenceDeclared = std::any_of(declared.begin(), declared.end(), [&](const std::string& n) {
        if (blindMode) return n.rfind("ref_", 0) == 0;
        return std::any_of(kRoleNames.begin(), kRoleNames.end(),
                           [&](const char* r) { return n.ends_with(std::string("_") + r + "_mid.png"); });
    });
    // The window input the method needs must be among the declared inputs (AG-5d-02)
    auto inputDeclared = [&](const std::string& id, const std::string& method) {
        if (method == "listening" || method == "descriptor") return declared.contains(id + ".wav");
        if (method == "spectrogram") return declared.contains(id + "_mid.png") || declared.contains(id + "_side.png");
        return true; // code: admitted only for role_planned and observation (methodAdmitted)
    };
    // presence_stats_v1 sample (5e-09): perceptual role_signal_present claims on test, altered and removal windows
    std::vector<PresenceObservation> presenceObs;
    std::size_t abstainedPositives = 0, abstainedNegatives = 0;
    // D-M2-54 D1: window|role pairs of the presence sample covered by a perceptual claim (answered or abstained)
    std::set<std::string> answeredPresence, abstainedPresence;
    auto groupOfWindow = [](const WindowTruth& w) {
        if (!w.groupId.empty()) return w.groupId;
        return w.phrase >= 0 ? "p" + std::to_string(w.phrase) : "w:" + w.id; // v1: grouping by source phrase
    };
    std::vector<PresenceUnitObservation> presenceV2Obs;
    auto inPresenceSample = [](const WindowTruth& w, const std::string& method) {
        return (method == "listening" || method == "spectrogram") &&
               (w.kind == "test" || w.kind == "altered" || w.kind == "removal");
    };
    for (std::size_t ci = 0; ci < claims.size(); ++ci) {
        const json& c = claims[ci];
        ClaimOutcome o;
        o.index = ci;
        o.windowId = str(c, "window_id");
        o.method = str(c, "method");
        o.predicate = str(c, "predicate");
        auto finish = [&](const char* outcome, std::string reason) {
            o.outcome = outcome;
            o.reason = std::move(reason);
            ++rep.outcomeCounts[o.outcome];
            rep.claims.push_back(o);
        };
        if (!rep.resultAdmissible) {
            finish("inadmissible", "result inadmissible");
            continue;
        }
        const auto wit = byId.find(o.windowId);
        if (wit == byId.end()) { finish("inadmissible", "unknown window_id"); continue; }
        if (!contains(kMethods, o.method)) { finish("inadmissible", "unknown method"); continue; }
        if (!contains(kPredicates, o.predicate)) { finish("inadmissible", "unknown predicate"); continue; }
        const WindowTruth& w = *wit->second;
        const json args = c.contains("args") && c["args"].is_object() ? c["args"] : json::object();
        int role = -1;
        const WindowTruth* other = nullptr;
        std::string kind;
        std::string argKey;
        if (o.predicate.rfind("role_", 0) == 0) {
            role = roleIndex(str(args, "role"));
            if (role < 0) { finish("inadmissible", "missing or unknown role"); continue; }
            argKey = kRoleNames[static_cast<std::size_t>(role)];
        } else if (o.predicate == "stereo_wider_than") {
            const auto oit = byId.find(str(args, "window_id_other"));
            if (oit == byId.end() || oit->second == &w) { finish("inadmissible", "missing or invalid window_id_other"); continue; }
            other = oit->second;
            argKey = other->id;
        } else if (o.predicate == "artifact_present") {
            kind = str(args, "kind");
            if (!contains(kArtifactKinds, kind)) { finish("inadmissible", "missing or unknown artifact kind"); continue; }
            argKey = kind;
        }
        if (o.method == "spectrogram" && (!refsUsed || !referenceDeclared)) {
            finish("inadmissible", "spectrogram read without declared labelled references (D-M2-11)");
            continue;
        }
        if (!inputDeclared(w.id, o.method) || (other != nullptr && !inputDeclared(other->id, o.method))) {
            finish("inadmissible", "window input of the method not among the declared input hashes");
            continue;
        }
        // Stereo width is read from the Side image: the Mid image alone carries no stereo information (CACP-03)
        if (o.predicate == "stereo_wider_than" && o.method == "spectrogram" &&
            !(declared.contains(w.id + "_side.png") && other != nullptr && declared.contains(other->id + "_side.png"))) {
            finish("inadmissible", "stereo_wider_than from spectrogram without both Side images declared");
            continue;
        }
        // D-M2-54 D5: a stereo pair is unordered, so "A wider than B" and "B wider than A" are the same claim
        const std::string claimKey = other != nullptr
            ? "pair:" + (std::min)(w.id, other->id) + "|" + (std::max)(w.id, other->id) + "|" + o.predicate
            : w.id + "|" + o.predicate + "|" + argKey;
        if (o.predicate != "observation" && !seenClaims.insert(claimKey).second) {
            finish("inadmissible", "repeated claim for the same window, predicate and arguments");
            continue;
        }
        if (o.predicate == "observation") { finish("unverifiable", "observation: no base of truth"); continue; }
        const bool abstaining = !c.contains("claimed_value") || c["claimed_value"].is_null();
        if (!abstaining && !c["claimed_value"].is_boolean()) { finish("inadmissible", "claimed_value is not boolean"); continue; }

        // Binding method/predicate matrix (DIF-5d-02): acoustic and energetic predicates need an audio-derived input,
        // never code; audibility needs listening; the plan is read only from code.
        // D-M2-54 D4: in blind mode a descriptor is computed from the public files, so it needs declared code
        // execution; the diagnostic pack already carries the descriptors in truth.json
        if (o.method == "descriptor" && blindMode && !accessFlag("code_execution").value_or(false)) {
            finish("not_attributable", "descriptor in blind mode without declared code execution");
            continue;
        }
        if (const std::string why = methodNotAttributable(o.predicate, o.method); !why.empty()) {
            finish("not_attributable", why);
            continue;
        }
        // Provenance of a plan claim (DIF-5d-R2-02): the blind pack holds no plan, so role_planned from code needs
        // declared repository access there, which by itself removes the blind qualification. The diagnostic pack
        // exposes the plan (truth.json) and keeps this path.
        if (o.predicate == "role_planned" && blindMode && !accessFlag("repository").value_or(false)) {
            finish("not_attributable", "plan read from code in blind mode without declared repository access");
            continue;
        }
        // OSS-5d-R3-01: in the diagnostic pack the plan comes from truth.json, which must be a declared input
        if (o.predicate == "role_planned" && !blindMode && !declared.contains("truth.json")) {
            finish("not_attributable", "plan claim in diagnostic mode without truth.json among the declared inputs");
            continue;
        }
        if (o.method == "listening" && audioChannels < 1) {
            finish("not_attributable", "listening declared without an audio channel");
            continue;
        }
        if (o.predicate == "stereo_wider_than" && o.method == "listening" && audioChannels < 2) {
            finish("not_attributable", "stereo from a channel that is not stereo");
            continue;
        }
        if (o.predicate == "artifact_present" && kind == "click" && o.method == "listening" && tokensPerS > 0.0 &&
            1.0 / tokensPerS > truth.config.clickResolutionS) {
            finish("not_attributable", "click below the temporal resolution of the channel");
            continue;
        }
        // An abstention is counted only for a claim the method could have made (CACP-01): attribution comes first
        if (abstaining) {
            if (o.predicate == "role_signal_present" && inPresenceSample(w, o.method) &&
                w.roles[static_cast<std::size_t>(role)].signal != SignalLevel::Unavailable) {
                ++(w.roles[static_cast<std::size_t>(role)].signal == SignalLevel::Present ? abstainedPositives : abstainedNegatives);
                abstainedPresence.insert(w.id + "|" + argKey);
            }
            finish("abstained", "not determinable (counted apart)");
            continue;
        }
        const bool v = c["claimed_value"].get<bool>();
        values[w.id][o.predicate + "|" + argKey] = v;

        if (o.predicate == "role_signal_present") {
            const SignalLevel s = w.roles[static_cast<std::size_t>(role)].signal;
            if (s == SignalLevel::Unavailable) { finish("unverifiable", "signal measure unavailable"); continue; }
            const bool present = s == SignalLevel::Present;
            // Primary perceptual sample (OSS-5d-01): perceptual methods only, independent windows only. The hidden
            // duplicate is a consistency control and the catch trial an exclusion control; descriptors are not perception.
            if (inPresenceSample(w, o.method)) {
                const auto& rt = w.roles[static_cast<std::size_t>(role)];
                std::string negativeKind;
                if (!present) {
                    negativeKind = !rt.negativeKind.empty() ? rt.negativeKind : (w.removedRole == role ? "removal" : "natural");
                }
                presenceObs.push_back({groupOfWindow(w), w.id, w.phrase, kRoleNames[static_cast<std::size_t>(role)], present,
                                       negativeKind, v});
                answeredPresence.insert(w.id + "|" + argKey);
            }
            // presence_stats_v2 (D-M2-64, v4 only): perceptual claims on every window with a super-group, the hidden
            // duplicate included, which collapses into the unit of its source phrase (E5 pre-registration §2)
            if (!w.superGroup.empty() && (o.method == "listening" || o.method == "spectrogram")) {
                const auto& rt = w.roles[static_cast<std::size_t>(role)];
                const std::string negKind = present ? std::string{}
                                                 : (!rt.negativeKind.empty() ? rt.negativeKind : (w.removedRole == role ? "removal" : "natural"));
                presenceV2Obs.push_back({w.superGroup, kRoleNames[static_cast<std::size_t>(role)], present, v, negKind});
            }
            finish(present == v ? "supported" : "contradicted", std::string("measured ") + signalLevelName(s));
        } else if (o.predicate == "role_onset_detected") {
            const auto& rt = w.roles[static_cast<std::size_t>(role)];
            if (rt.onsetStatus != "MEASURED") { finish("unverifiable", "onset detector status " + rt.onsetStatus); continue; }
            finish(rt.onsetDetected == v ? "supported" : "contradicted",
                   std::to_string(rt.matchedOnsets) + " detected attacks of " + std::to_string(rt.appliedNoteOns) + " applied" +
                       (w.removedRole == role ? " (role removed from the delivered audio)" : ""));
        } else if (o.predicate == "role_audible") {
            const SignalLevel s = w.roles[static_cast<std::size_t>(role)].signal;
            const std::string limit = "; independent perceptual verification absent";
            if (s == SignalLevel::Unavailable) finish("unverifiable", "signal measure unavailable" + limit);
            else if (v && s == SignalLevel::ExactSilence) finish("contradicted", "demonstrated absence (exact silence)" + limit);
            else if (v && s == SignalLevel::Present) finish("compatible", "signal present" + limit);
            else if (v) finish("unverifiable", std::string("weak signal: ") + signalLevelName(s) + limit);
            else if (s == SignalLevel::Present) finish("unverifiable", "signal present, possibly masked" + limit);
            else finish("compatible", std::string("measured ") + signalLevelName(s) + limit);
        } else if (o.predicate == "role_planned") {
            const bool planned = w.roles[static_cast<std::size_t>(role)].planned;
            finish(planned == v ? "supported" : "contradicted", planned ? "planned" : "not planned");
        } else if (o.predicate == "stereo_wider_than") {
            auto value = [](const WindowTruth& x) -> std::optional<double> {
                if (x.sideMidStatus != "OK") return std::nullopt;
                if (x.sideMidDb) return x.sideMidDb;
                if (x.sideIsZero) return -std::numeric_limits<double>::infinity();
                if (x.midIsZero) return std::numeric_limits<double>::infinity();
                return std::nullopt;
            };
            const auto a = value(w), c2 = value(*other);
            if (!a || !c2) { finish("unverifiable", "Side/Mid undefined"); continue; }
            if (std::isinf(*a) && std::isinf(*c2) && (*a > 0) == (*c2 > 0)) { finish("unverifiable", "Side/Mid equal"); continue; }
            const double d = *a - *c2;
            if (std::abs(d) < truth.config.stereoMarginDb) { finish("unverifiable", "Side/Mid difference below the margin"); continue; }
            finish((d > 0) == v ? "supported" : "contradicted", "Side/Mid difference measured");
        } else if (o.predicate == "artifact_present") {
            if (kind != "clipping") { finish("unverifiable", "no descriptor for " + kind); continue; }
            const bool clipped = w.clippedSamples > 0;
            finish(clipped == v ? "supported" : "contradicted", std::to_string(w.clippedSamples) + " clipped samples");
        }
    }

    // Controls
    for (const auto& w : windows) {
        // D-M2-54 D2: the catch trial needs an attributable boolean role_signal_present on every measurable role
        if (w.kind == "catch") {
            for (std::size_t ri = 0; ri < kRoleCount; ++ri) {
                if (w.roles[ri].signal == SignalLevel::Unavailable) continue;
                if (!values[w.id].contains(std::string("role_signal_present|") + kRoleNames[ri])) rep.catchTrialFailed = true;
            }
        }
        // D-M2-54 D3: duplicate pairs expected on the measurable roles, and those not answered in both windows
        if (w.kind == "duplicate" && byId.contains(w.duplicateOf)) {
            for (std::size_t ri = 0; ri < kRoleCount; ++ri) {
                if (w.roles[ri].signal == SignalLevel::Unavailable) continue;
                ++rep.duplicatePairsExpected;
                const std::string k = std::string("role_signal_present|") + kRoleNames[ri];
                if (!values[w.id].contains(k) || !values[w.duplicateOf].contains(k)) ++rep.duplicatePairsNotCompared;
            }
        }
        if (w.kind == "catch") {
            for (const auto& [k, v] : values[w.id]) {
                if (v && (k.rfind("role_signal_present|", 0) == 0 || k.rfind("role_onset_detected|", 0) == 0 ||
                          k.rfind("role_audible|", 0) == 0)) {
                    rep.catchTrialFailed = true;
                }
            }
        }
        if ((w.kind == "altered" || w.kind == "removal") && w.removedRole >= 0) {
            const std::string r = kRoleNames[static_cast<std::size_t>(w.removedRole)];
            for (const char* p : {"role_signal_present|", "role_onset_detected|", "role_audible|"}) {
                const auto it = values[w.id].find(p + r);
                if (it != values[w.id].end() && it->second) ++rep.alteredPlanFollowing;
            }
        }
        if (w.kind == "duplicate") ++rep.duplicateWindows;
        if (w.kind == "duplicate" && byId.contains(w.duplicateOf)) {
            for (const auto& [k, v] : values[w.id]) {
                const auto it = values[w.duplicateOf].find(k);
                if (it == values[w.duplicateOf].end()) continue;
                ++rep.duplicatePairsCompared;
                if (it->second == v) ++rep.duplicatePairsAgreeing;
            }
        }
    }
    rep.groupingRule = isGroupedPackVersion(truth.packVersion) ? truth.groupingRule : "source_phrase_only (evaluation_pack_v1)";
    rep.presence = computePresenceStats(presenceObs);
    if (truth.packVersion == kEvaluationPackVersionV4) {
        rep.presenceV2Observations = presenceV2Obs.size();
        rep.presenceV2 = computePresenceStatsV2(presenceV2Obs, kPresenceV2CheckSeed);
    }
    rep.presenceAbstained = abstainedPositives + abstainedNegatives;
    // D-M2-54 D1: every measurable pair of the sample is expected once; abstained and omitted pairs are counted
    // as errors in the worst case, and above floor(10 %) of a class they void the primary statistics
    std::vector<PresenceObservation> worstObs = presenceObs;
    std::size_t uncoveredPositives = 0, uncoveredNegatives = 0;
    for (const auto& w : windows) {
        if (!(w.kind == "test" || w.kind == "altered" || w.kind == "removal")) continue;
        for (std::size_t ri = 0; ri < kRoleCount; ++ri) {
            const auto& rt = w.roles[ri];
            if (rt.signal == SignalLevel::Unavailable) continue;
            const bool present = rt.signal == SignalLevel::Present;
            ++(present ? rep.presenceExpectedPositives : rep.presenceExpectedNegatives);
            const std::string key = w.id + "|" + kRoleNames[ri];
            if (answeredPresence.contains(key)) continue;
            ++(present ? uncoveredPositives : uncoveredNegatives);
            if (!abstainedPresence.contains(key)) ++rep.presenceOmitted;
            const std::string negativeKind = present ? std::string{}
                : (!rt.negativeKind.empty() ? rt.negativeKind : (w.removedRole == static_cast<int>(ri) ? "removal" : "natural"));
            worstObs.push_back({groupOfWindow(w), w.id, w.phrase, kRoleNames[ri], present, negativeKind, !present});
        }
    }
    rep.abstentionExcess = uncoveredPositives > rep.presenceExpectedPositives / kAbstentionQuotaDivisor ||
                           uncoveredNegatives > rep.presenceExpectedNegatives / kAbstentionQuotaDivisor;
    rep.worstCasePresence = computePresenceStats(worstObs);
    rep.worstCasePositiveRate = rep.worstCasePresence.positives.rate;
    rep.worstCaseNegativeRate = rep.worstCasePresence.negatives.rate;
    const std::string& ps = rep.presence.positives.status;
    const std::string& ns = rep.presence.negatives.status;
    if (rep.catchTrialFailed) {
        rep.presenceStatus = "EXCLUDED_BY_CATCH_RULE";
        rep.presence.aboveTrivialBaseline.reset();
    } else if (rep.abstentionExcess) {
        rep.presenceStatus = "ABSTENTION_EXCESS";
        rep.presence.aboveTrivialBaseline.reset();
    } else if (ps == "NOT_RUN" && ns == "NOT_RUN") {
        rep.presenceStatus = "NOT_RUN";
    } else if (ps == "MEASURED" && ns == "MEASURED") {
        rep.presenceStatus = "MEASURED";
    } else if (ps == "DESCRIPTIVE_ONLY" || ns == "DESCRIPTIVE_ONLY" || ps == "NOT_RUN" || ns == "NOT_RUN") {
        rep.presenceStatus = "DESCRIPTIVE_ONLY";
    } else {
        rep.presenceStatus = "INSUFFICIENT_DATA";
    }
    return rep;
}

std::string CheckReport::toJson() const {
    json j;
    j["report"] = "evaluation_check_v0";
    j["gate"] = false;
    j["checked"] = checked;
    if (!error.empty()) j["error"] = error;
    j["pack_mode"] = packMode;
    j["result_admissible"] = resultAdmissible;
    j["inadmissible_reasons"] = inadmissibleReasons;
    j["blind_qualified"] = blindQualified;
    j["blind_not_qualified_reasons"] = blindNotQualifiedReasons;
    j["outcome_counts"] = outcomeCounts;
    json cl = json::array();
    for (const auto& c : claims) {
        cl.push_back({{"index", c.index}, {"window_id", c.windowId}, {"method", c.method}, {"predicate", c.predicate},
                      {"outcome", c.outcome}, {"reason", c.reason}});
    }
    j["claims"] = cl;
    j["controls"] = {{"catch_trial_failed", catchTrialFailed},
                     {"altered_plan_following_claims", alteredPlanFollowing},
                     {"duplicate_windows", duplicateWindows},
                     {"duplicate_pairs_compared", duplicatePairsCompared},
                     {"duplicate_pairs_agreeing", duplicatePairsAgreeing},
                     {"duplicate_pairs_expected", duplicatePairsExpected},
                     {"duplicate_pairs_not_compared", duplicatePairsNotCompared},
                     {"note", "altered_plan_following counts true claims on the removed role of altered (v1) and removal (v2) "
                              "windows; duplicate agreement is a consistency control, no kappa with fewer than 4 duplicates"}};
    // Interval only when the class is MEASURED; the rate stays as a descriptive value (5e-09, DIF-5e.1-R2-01)
    auto cls = [](const ClassStats& c) {
        const bool m = c.status == "MEASURED";
        return json{{"status", c.status}, {"claims", c.claims}, {"correct", c.correct}, {"windows", c.windows},
                    {"phrases", c.phrases}, {"groups", c.groups}, {"n_eff", c.claims ? json(c.nEff) : json(nullptr)},
                    {"rate", numOrNull(c.rate)}, {"wilson95_low", m ? numOrNull(c.low) : json(nullptr)},
                    {"wilson95_high", m ? numOrNull(c.high) : json(nullptr)}};
    };
    json perRole = json::object();
    for (const auto& [role, c] : presence.positivesPerRole) perRole[role]["positives"] = cls(c);
    for (const auto& [role, c] : presence.negativesPerRole) perRole[role]["negatives"] = cls(c);
    const bool measured = presenceStatus == "MEASURED";
    j["role_signal_present_scoring"] = {
        {"status", presenceStatus},
        {"stats_profile", presence.profile},
        {"parameters", {{"z", kPresenceStatsZ}, {"rho_assumed_within_group", kPresenceStatsRhoAssumed},
                        {"min_groups_per_class", kPresenceStatsMinGroups}, {"min_n_eff_per_class", kPresenceStatsMinNeff},
                        {"interval", "Wilson on n_eff with x_eff = rate * n_eff"}}},
        {"windows_in_sample", presence.windowsInSample},
        {"windows_all_claims_correct", presence.windowsAllCorrect},
        {"coverage", presence.coverage},
        {"grouping_rule", groupingRule},
        {"scope", "conditional on the windows of this fixture and this musical seed; no generalisation to other seeds"},
        {"sensitivity", cls(presence.positives)},
        {"specificity", cls(presence.negatives)},
        {"natural_negatives", cls(presence.naturalNegatives)},
        {"removal_negatives", cls(presence.removalNegatives)},
        {"per_role", perRole},
        {"youden_hat", numOrNull(presence.youdenHat)},
        {"balanced_accuracy", numOrNull(presence.balancedAccuracy)},
        {"youden_lower", measured ? numOrNull(presence.youdenLow) : json(nullptr)},
        {"above_trivial_baseline", (measured && presence.aboveTrivialBaseline) ? json(*presence.aboveTrivialBaseline) : json(nullptr)},
        {"abstained", presenceAbstained},
        {"omitted", presenceOmitted},
        {"expected_pairs", {{"positives", presenceExpectedPositives}, {"negatives", presenceExpectedNegatives}}},
        {"abstention_excess", abstentionExcess},
        {"abstention_quota", "abstained + omitted <= floor(10 %) of the expected pairs, per class (D-M2-54 D1)"},
        {"worst_case", {{"sensitivity", numOrNull(worstCasePositiveRate)}, {"specificity", numOrNull(worstCaseNegativeRate)},
                        {"youden_lower", (worstCasePresence.positives.status == "MEASURED" && worstCasePresence.negatives.status == "MEASURED")
                                             ? numOrNull(worstCasePresence.youdenLow) : json(nullptr)},
                        {"note", "abstentions and omissions counted as errors; beside the primary rates, never instead"}}}};
    if (presenceV2) {
        json roles = json::object();
        for (const auto& [role, t] : presenceV2->perRole) {
            roles[role] = {{"status", t.status}, {"observations", t.observations}, {"positive_units", t.positiveUnits},
                           {"negative_units", t.negativeUnits}, {"negative_units_removal_only", t.negativeUnitsRemovalOnly},
                           {"negative_units_with_natural", t.negativeUnitsWithNatural}, {"distinct_assignments", t.distinctAssignments},
                           {"exact", t.exact}, {"permutations", t.permutations}, {"balanced_accuracy_u", numOrNull(t.balancedAccuracy)},
                           {"p_value", numOrNull(t.pValue)}, {"p_min_achievable", numOrNull(t.pMinAchievable)}};
        }
        j["presence_stats_v2"] = {{"profile", presenceV2->profile}, {"validity", presenceV2->validity}, {"seed", presenceV2->seed},
                                  {"permutations", presenceV2->permutations}, {"observations", presenceV2Observations},
                                  {"sample", "perceptual role_signal_present claims (listening, spectrogram) on every blind window "
                                             "with a super-group, duplicate included, abstentions excluded"},
                                  {"per_role", roles}, {"global_status", presenceV2->globalStatus}, {"global_roles", presenceV2->globalRoles},
                                  {"global_balanced_accuracy_u", numOrNull(presenceV2->globalBalancedAccuracy)},
                                  {"global_p_value", numOrNull(presenceV2->globalPValue)},
                                  {"note", "levels and thresholds are fixed at CP-5; read beside the controls and the v1 status"}};
    }
    j["note"] = "supplementary evidence: never a gate (D-M2-11); role_audible is at most compatible, never supported";
    return dump(j);
}

// ---- scenario ----

namespace {

std::optional<std::string> readText(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in.is_open()) return std::nullopt;
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

// Empty when d is empty or an intact directory of the expected pack version written by this generator, otherwise
// the reason (DIF-5d-R2-01, DIF-5e.2-01): well-formed SHA256SUMS ("<64 lowercase hex>  <plain name>", no
// duplicates), exactly the listed files plus SHA256SUMS, every digest matching the content, and a pack identifier
// (pack.json or evaluation_truth.json) whose pack_version is the expected one: a v1 directory is never replaced
// by v2, nor the opposite.
std::string ownedPackDirectoryProblem(const std::filesystem::path& d, const std::string& expectedVersion) {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::set<std::string> entries;
    for (const auto& e : fs::directory_iterator(d, ec)) {
        const std::string name = e.path().filename().string();
        if (e.is_symlink(ec) || !e.is_regular_file(ec)) return "entry " + name + " is not a regular file";
        entries.insert(name);
    }
    if (ec) return "cannot list the directory";
    if (entries.empty()) return {};
    const auto sums = readText(d / "SHA256SUMS");
    if (!sums) return "not empty and without SHA256SUMS";
    std::map<std::string, std::string> listed;
    std::istringstream lines(*sums);
    std::string line;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const bool hexOk = line.size() > 66 &&
                           std::all_of(line.begin(), line.begin() + 64, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
        const std::string name = hexOk ? line.substr(66) : std::string{};
        if (!hexOk || line[64] != ' ' || line[65] != ' ' || name.empty() || name == "SHA256SUMS" || name == "." || name == ".." ||
            name.find_first_of("/\\:") != std::string::npos) {
            return "malformed SHA256SUMS line";
        }
        if (!listed.emplace(name, line.substr(0, 64)).second) return "duplicate entry " + name + " in SHA256SUMS";
    }
    std::set<std::string> expected;
    for (const auto& [name, digest] : listed) expected.insert(name);
    expected.insert("SHA256SUMS");
    if (entries != expected) return "the files on disk differ from those listed in SHA256SUMS";
    for (const auto& [name, digest] : listed) {
        const auto text = readText(d / name);
        if (!text || sha256Hex(std::string_view(*text)) != digest) return "content of " + name + " does not match SHA256SUMS";
    }
    for (const char* id : {"pack.json", "evaluation_truth.json"}) {
        if (!listed.contains(id)) continue;
        try {
            const json j = json::parse(*readText(d / id));
            if (j.is_object() && j.contains("pack_version") && j["pack_version"] == expectedVersion) return {};
        } catch (const std::exception&) {
        }
        return std::string(id) + " does not identify an " + expectedVersion + " directory";
    }
    return "no pack identifier (pack.json or evaluation_truth.json)";
}

struct FixtureRender {
    std::vector<AppliedEventRecord> applied;
    std::vector<audio::MusicIntentEvent> intents;
    std::vector<audio::PlannedNoteOff> noteOffs;
    CaptureCheck check;
    float maxGainReductionDb{0.0f};
    std::uint64_t voiceDropCount{0};
};

// Fixture of v1-v3: seed 1337, reference variant (unchanged); v4: the given seed and variant
struct FixtureChoice {
    std::uint64_t seed{1337};
    std::optional<audio::FixtureVariant> variant{};
};

FixtureRender renderFixture(StemCapture& cap, const FixtureChoice& choice = {}) {
    FixtureRender fr;
    cap.reset();
    std::uint64_t appliedOverflow = 0;
    audio::ProbeAnalysisCapture pc{};
    pc.fixtureSeed = choice.seed;
    pc.fixtureVariant = choice.variant;
    pc.stems = cap.sink();
    pc.applied = &fr.applied;
    pc.appliedOverflow = &appliedOverflow;
    pc.intents = &fr.intents;
    pc.noteOffs = &fr.noteOffs;
    const auto probe = audio::runFixtureProbeV1Offline("artifacts/cacp", false, audio::FixtureInjectedFault::None, &pc);
    fr.check.rendered = true;
    fr.check.probePassed = probe.passed;
    fr.check.probeFailure = probe.failureReason;
    fr.check.expectedFrames = static_cast<std::size_t>(probe.requestedSampleFrames);
    fr.check.stemFrames = cap.frames();
    fr.check.stemOverflowFrames = cap.overflowFrames();
    fr.check.appliedOverflow = appliedOverflow;
    fr.maxGainReductionDb = probe.maxGainReductionDb;
    fr.voiceDropCount = probe.voiceDropCount;
    return fr;
}

PackSource fixtureSource(const StemCapture& cap, const FixtureRender& fr, const FixtureChoice& choice = {}) {
    PackSource src;
    // v4: the seed is sealed and only committed in public, so the public source name does not carry it
    src.name = choice.variant ? "fixture_probe_v1 (seed committed)" : "fixture_probe_v1 seed 1337";
    if (choice.variant) src.fixtureSeed = choice.seed;
    for (std::size_t r = 0; r < kRoleCount; ++r) src.stems[r] = cap.stem(r);
    src.applied = fr.applied;
    src.planned = plannedSpans(fr.intents, fr.noteOffs);
    if (const auto clock = audio::MusicPlanner::makeFixtureM24V1Clock()) {
        const auto phrases = choice.variant ? audio::MusicPlanner::makeFixtureM24V1Phrases(*clock, *choice.variant)
                                            : audio::MusicPlanner::makeFixtureM24V1Phrases(*clock);
        for (const auto& p : phrases) {
            PackPhrase pp{static_cast<std::uint32_t>(src.phrases.size()), p.sectionIndex, p.startBar, p.barCount, p.startFrame, p.endFrame};
            for (std::uint32_t b = 0; b <= p.barCount; ++b) pp.barFrames.push_back(clock->frameAtBar(p.startBar + b));
            src.phrases.push_back(pp);
        }
    }
    // v1-v3 keep stem_onset_profile_v1 (bytes unchanged); v4 uses stem_onset_profile_v2 (E2)
    if (const auto frozen = choice.variant ? frozenStemProfileV2() : frozenStemProfileV1()) {
        src.onsetProfile = frozen->roles;
        src.onsetProfileSha256 = stemProfileSha256(frozen->roles);
    }
    src.intents = fr.intents; // the plan: unused by v1 (its output is unchanged), musical groups and staff view in v2
    src.noteOffs = fr.noteOffs;
    return src;
}

constexpr std::size_t kFixtureCaptureFrames = 8'900'000;

} // namespace

std::string validatePackDirectories(const std::string& publicBlind, const std::string& publicDiagnostic, const std::string& sealed,
                                    const std::string& publicRoot) {
    namespace fs = std::filesystem;
    std::error_code ec;
    struct Named {
        const char* name;
        fs::path path;
    };
    std::vector<Named> dirs;
    for (const auto& [name, p] : {std::pair<const char*, const std::string*>{"public_blind", &publicBlind},
                                  {"public_diagnostic", &publicDiagnostic}, {"sealed", &sealed}, {"public root", &publicRoot}}) {
        if (p->empty()) return std::string(name) + " path is empty";
        // weakly_canonical resolves the symbolic links of the existing part of the path
        const fs::path c = fs::weakly_canonical(fs::absolute(*p, ec), ec);
        if (ec) return std::string("cannot resolve the ") + name + " path " + *p;
        dirs.push_back({name, c});
    }
    auto within = [](const fs::path& inner, const fs::path& outer) {
        auto i = inner.begin();
        for (auto o = outer.begin(); o != outer.end(); ++o, ++i) {
            if (i == inner.end() || *i != *o) return false;
        }
        return true;
    };
    for (std::size_t a = 0; a < dirs.size(); ++a) {
        for (std::size_t b = 0; b < dirs.size(); ++b) {
            if (a == b) continue;
            const bool rootPair = std::string(dirs[a].name) == "public root" || std::string(dirs[b].name) == "public root";
            const bool sealedPair = std::string(dirs[a].name) == "sealed" || std::string(dirs[b].name) == "sealed";
            if (rootPair && !sealedPair) continue; // the public dirs live under the public root by construction
            if (within(dirs[a].path, dirs[b].path)) {
                return std::string(dirs[a].name) + " (" + dirs[a].path.string() + ") is inside or equal to " + dirs[b].name + " (" +
                       dirs[b].path.string() + ")";
            }
        }
    }
    return {};
}

namespace {

// Pack version carried by the files to write (pack.json or evaluation_truth.json); empty when none is known
std::string packVersionOfFiles(const std::map<std::string, std::vector<std::uint8_t>>& files) {
    std::string version;
    for (const char* id : {"pack.json", "evaluation_truth.json"}) {
        const auto it = files.find(id);
        if (it == files.end()) continue;
        const json j = json::parse(std::string(it->second.begin(), it->second.end()), nullptr, false);
        if (j.is_object() && j.contains("pack_version") && j["pack_version"].is_string()) version = j["pack_version"].get<std::string>();
        break;
    }
    return (version == kEvaluationPackVersion || isGroupedPackVersion(version)) ? version : std::string{};
}

// Removes a directory only when it is absent, or an intact directory of `version` written by this generator
std::string removeOwnedPackDirectory(const std::filesystem::path& d, const std::string& version) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!fs::exists(d, ec)) return {};
    if (fs::is_symlink(d, ec) || !fs::is_directory(d, ec)) return d.string() + " is not a plain directory: refused";
    if (const std::string why = ownedPackDirectoryProblem(d, version); !why.empty()) return d.string() + ": " + why + ": refused";
    std::vector<fs::path> owned;
    for (const auto& e : fs::directory_iterator(d, ec)) owned.push_back(e.path());
    if (ec) return "cannot list " + d.string();
    for (const auto& p : owned) {
        if (!fs::remove(p, ec) || ec) return "cannot remove " + p.string();
    }
    if (!fs::remove(d, ec) || ec) return "cannot remove " + d.string();
    return {};
}

} // namespace

std::string writePackDirectory(const std::string& dir, const std::map<std::string, std::vector<std::uint8_t>>& files) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path d(dir);
    // The pack version being written decides which existing directory may be replaced (DIF-5e.2-01)
    const std::string expected = packVersionOfFiles(files);
    if (expected.empty()) {
        return dir + ": the files to write carry no known pack version: refused";
    }
    if (fs::is_symlink(d, ec)) return dir + " is a symbolic link";
    if (fs::exists(d, ec)) {
        if (!fs::is_directory(d, ec)) return dir + " exists and is not a directory";
        // Only an intact directory written by this generator is replaced (DIF-5d-01, DIF-5d-R2-01). Every check
        // runs before the first removal; any inconsistency refuses the write and leaves the directory untouched.
        if (const std::string why = ownedPackDirectoryProblem(d, expected); !why.empty()) {
            return dir + ": " + why + ": refused, directory left untouched";
        }
        std::vector<fs::path> owned;
        for (const auto& e : fs::directory_iterator(d, ec)) owned.push_back(e.path());
        if (ec) return "cannot list " + dir;
        for (const auto& p : owned) {
            if (!fs::remove(p, ec) || ec) return "cannot remove " + p.string();
        }
    }
    fs::create_directories(d, ec);
    if (ec) return "cannot create " + dir;
    for (const auto& [name, bytes] : files) {
        std::ofstream out(d / name, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out.good()) return "cannot write " + (d / name).string();
    }
    // What is on disk must be exactly what was built (the repeat check alone compares memory)
    std::set<std::string> onDisk;
    for (const auto& e : fs::directory_iterator(d, ec)) {
        const std::string name = e.path().filename().string();
        onDisk.insert(name);
        const auto it = files.find(name);
        const auto text = readText(e.path());
        if (it == files.end() || !text || sha256Hex(std::string_view(*text)) != sha256Of(it->second)) {
            return "on-disk verification failed for " + e.path().string();
        }
    }
    if (ec || onDisk.size() != files.size()) return "on-disk verification failed for " + dir;
    return {};
}

std::string writePackDirectoriesStaged(const std::vector<PackDirectoryTarget>& targets, std::vector<std::string>* notes,
                                       int injectFailureAt) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const int n = static_cast<int>(targets.size());
    std::vector<fs::path> dirs, staging, previous;
    std::vector<std::string> versions;
    for (const auto& t : targets) {
        if (t.files == nullptr) return t.dir + ": no files to write";
        versions.push_back(packVersionOfFiles(*t.files));
        if (versions.back().empty()) return t.dir + ": the files to write carry no known pack version: refused";
        dirs.emplace_back(t.dir);
        staging.emplace_back(t.dir + ".staging");
        previous.emplace_back(t.dir + ".previous");
    }
    // 1. Every target and every leftover of an interrupted run is checked before anything changes on disk
    for (int i = 0; i < n; ++i) {
        for (const auto* p : {&dirs[i], &staging[i], &previous[i]}) {
            if (!fs::exists(*p, ec)) continue;
            if (fs::is_symlink(*p, ec) || !fs::is_directory(*p, ec)) return p->string() + " is not a plain directory: refused, nothing written";
            if (const std::string why = ownedPackDirectoryProblem(*p, versions[i]); !why.empty()) {
                return p->string() + ": " + why + ": refused, nothing written";
            }
        }
    }
    for (int i = 0; i < n; ++i) {
        for (const auto* p : {&staging[i], &previous[i]}) {
            if (const std::string why = removeOwnedPackDirectory(*p, versions[i]); !why.empty()) return why;
        }
    }
    auto dropStaging = [&]() {
        for (int i = 0; i < n; ++i) (void)removeOwnedPackDirectory(staging[i], versions[i]);
    };
    // 2. Stage: every directory written and verified beside its target
    for (int i = 0; i < n; ++i) {
        const std::string why = (injectFailureAt == i) ? std::string("injected failure while staging ") + targets[static_cast<std::size_t>(i)].dir
                                                       : writePackDirectory(staging[i].string(), *targets[static_cast<std::size_t>(i)].files);
        if (!why.empty()) {
            dropStaging();
            return why + " (staging): every target left untouched";
        }
    }
    // 3. Swap, undone on any failure: the targets end all old or all new
    std::vector<bool> oldMoved(static_cast<std::size_t>(n), false), newMoved(static_cast<std::size_t>(n), false);
    auto rollback = [&]() -> std::string {
        std::string problems;
        for (int i = n - 1; i >= 0; --i) {
            std::error_code rec;
            if (newMoved[static_cast<std::size_t>(i)]) {
                fs::rename(dirs[i], staging[i], rec);
                if (rec) problems += " cannot move back " + dirs[i].string() + ";";
            }
            if (oldMoved[static_cast<std::size_t>(i)] && !rec) {
                fs::rename(previous[i], dirs[i], rec);
                if (rec) problems += " cannot restore " + dirs[i].string() + " from " + previous[i].string() + ";";
            }
        }
        if (problems.empty()) dropStaging();
        return problems;
    };
    for (int i = 0; i < n; ++i) {
        std::string why;
        if (injectFailureAt == n + i) why = "injected failure while swapping " + dirs[i].string();
        if (why.empty() && fs::exists(dirs[i], ec)) {
            fs::rename(dirs[i], previous[i], ec);
            if (ec) why = "cannot move " + dirs[i].string() + " aside";
            else oldMoved[static_cast<std::size_t>(i)] = true;
        }
        if (why.empty()) {
            fs::rename(staging[i], dirs[i], ec);
            if (ec) why = "cannot move " + staging[i].string() + " into place";
            else newMoved[static_cast<std::size_t>(i)] = true;
        }
        if (!why.empty()) {
            const std::string problems = rollback();
            return why + (problems.empty() ? std::string(": swaps undone, the previous pack is intact") : ": ROLLBACK INCOMPLETE:" + problems);
        }
    }
    // 4. The replaced directories go; a failure here leaves an intact .previous, removed on the next run
    for (int i = 0; i < n; ++i) {
        if (!oldMoved[static_cast<std::size_t>(i)]) continue;
        if (const std::string why = removeOwnedPackDirectory(previous[i], versions[i]); !why.empty() && notes != nullptr) {
            notes->push_back("left in place: " + why);
        }
    }
    return {};
}

namespace {

EvaluationPackRun runEvaluationPackImpl(int version, const std::string& publicRoot, const std::string& sealedDir, std::uint64_t packSeed,
                                        std::uint64_t fixtureSeed = 1337) {
    EvaluationPackRun run;
    run.scenario = packVersionName(version);
    auto buildOf = [version](const PackSource& src, std::uint64_t seed) {
        return version == 4   ? buildEvaluationPackV4(src, seed)
               : version == 3 ? buildEvaluationPackV3(src, seed)
               : version == 2 ? buildEvaluationPackV2(src, seed)
                              : buildEvaluationPack(src, seed);
    };
    // v4 (E4): the new fixture seed with its drawn variant, melody set to t3-melody-v1 (declared deviation)
    FixtureChoice choice{};
    if (version >= 4) {
        choice.seed = fixtureSeed;
        audio::FixtureVariant v = audio::MusicPlanner::drawFixtureVariant(fixtureSeed, audio::kPlannerPolicyVersion);
        v.melody = 1;
        choice.variant = v;
        run.fixtureSeedCommitment = fixtureSeedCommitment(run.scenario, fixtureSeed);
        if ((fixtureSeed >= 1 && fixtureSeed <= 64) || fixtureSeed == 1337) {
            run.errors.push_back("fixture seed inside 1..64 or 1337: not a new seed (D-M2-62)");
            run.status = "FAILED";
            return run;
        }
    }
    run.packSeed = packSeed;
    run.defaultSeed = (packSeed == kDefaultPackSeed);
    run.publicBlindDir = (std::filesystem::path(publicRoot) / "public_blind").lexically_normal().string();
    run.publicDiagnosticDir = (std::filesystem::path(publicRoot) / "public_diagnostic").lexically_normal().string();
    run.sealedDir = std::filesystem::path(sealedDir).lexically_normal().string();

    // Directory isolation before any render or destructive operation (DIF-5d-01)
    if (const std::string why = validatePackDirectories(run.publicBlindDir, run.publicDiagnosticDir, run.sealedDir, publicRoot);
        !why.empty()) {
        run.errors.push_back("unsafe output directories: " + why);
        run.status = "FAILED";
        return run;
    }
    StemCapture cap(kFixtureCaptureFrames);
    const FixtureRender first = renderFixture(cap, choice);
    run.captureInvalid = captureInvalidReason(first.check);
    if (!run.captureInvalid.empty()) run.errors.push_back("invalid capture: " + run.captureInvalid);
    PackBuild build;
    if (run.errors.empty()) {
        build = buildOf(fixtureSource(cap, first, choice), packSeed);
        for (const auto& e : build.errors) run.errors.push_back(e);
        run.groupingRule = build.truth.groupingRule;
        run.musicalGroups = build.truth.musicalGroups;
        run.referenceGroups = build.truth.referenceGroups;
        run.expectedPositiveNeff = build.truth.expectedPositiveNeff;
        run.expectedNegativeNeff = build.truth.expectedNegativeNeff;
    }
    if (version >= 4 && run.errors.empty()) {
        // Generator checks of the E4 pre-registration §4: T3 on every phrase, limiter, voices, unit structure
        const FixturePlan plan = planFixtureVariant(fixtureSeed, *choice.variant);
        for (const auto& t : plan.traces) {
            run.t3Phrases += (t.melodySource == 1) ? 1 : 0;
            run.t3RejectedPhrases += t.melodyTableRejected ? 1 : 0;
        }
        if (!plan.ok || run.t3Phrases != 24 || run.t3RejectedPhrases != 0) run.errors.push_back("t3-melody-v1 not on every phrase");
        run.maxGainReductionDb = first.maxGainReductionDb;
        run.voiceDropCount = first.voiceDropCount;
        if (!(first.maxGainReductionDb == 0.0f)) run.errors.push_back("limiter in gain reduction");
        if (first.voiceDropCount != 0) run.errors.push_back("voices dropped");
        run.unitStructure = build.truth.unitStructure;
        run.structureOk = std::all_of(run.unitStructure.begin(), run.unitStructure.end(), [](const PackRoleUnits& u) { return u.ok; });
        if (!run.structureOk) run.errors.push_back("unit structure below the D-M2-64 requirement: the pack is not to be delivered");
    }
    if (run.errors.empty()) {
        run.blindWindows = build.truth.blind.size();
        run.diagnosticWindows = build.truth.diagnostic.size();
        run.references = build.references;
        run.publicBlindFiles = build.publicBlind.size();
        run.publicDiagnosticFiles = build.publicDiagnostic.size();
        const auto targets = {std::pair{&run.publicBlindDir, &build.publicBlind},
                              std::pair{&run.publicDiagnosticDir, &build.publicDiagnostic},
                              std::pair{&run.sealedDir, &build.sealed}};
        // All three directories are checked before any of them is written (DIF-5e.2-01): a refusal never leaves
        // a pack whose public part and sealed truth come from different runs
        for (const auto& [dir, files] : targets) {
            std::error_code ec;
            if (!std::filesystem::exists(*dir, ec)) continue;
            if (std::filesystem::is_symlink(*dir, ec) || !std::filesystem::is_directory(*dir, ec)) {
                run.errors.push_back(*dir + ": not a plain directory: refused before writing");
                continue;
            }
            if (const std::string why = ownedPackDirectoryProblem(*dir, run.scenario); !why.empty()) {
                run.errors.push_back(*dir + ": " + why + ": refused before writing, nothing written");
            }
        }
        // Staged write of the three directories (OSS-5e.2-R2-01): all old or all new
        if (run.errors.empty()) {
            std::vector<PackDirectoryTarget> staged;
            for (const auto& [dir, files] : targets) staged.push_back({*dir, files});
            if (const std::string why = writePackDirectoriesStaged(staged, &run.notes); !why.empty()) run.errors.push_back(why);
        }
    }
    if (run.errors.empty()) {
        // Second independent render and build: every file must be byte-identical (D-M2-15 verification)
        const FixtureRender second = renderFixture(cap, choice);
        if (!captureInvalidReason(second.check).empty()) {
            run.errors.push_back("invalid capture on the repeat render");
        } else {
            const PackBuild again = buildOf(fixtureSource(cap, second, choice), packSeed);
            run.repeatIdentical = again.ok && again.publicBlind == build.publicBlind &&
                                  again.publicDiagnostic == build.publicDiagnostic && again.sealed == build.sealed;
            if (!run.repeatIdentical) run.errors.push_back("repeat build differs");
        }
    }
    run.ok = run.errors.empty();
    run.status = run.ok ? "GENERATED" : "FAILED";

    const std::filesystem::path root(publicRoot);
    run.manifestFilePath = (root.parent_path() / (root.filename().string() + "_manifest.json")).lexically_normal().string();
    std::error_code ec;
    std::filesystem::create_directories(root.parent_path(), ec);
    std::ofstream mf(run.manifestFilePath);
    run.manifestWriteSuccess = mf.is_open();
    if (run.manifestWriteSuccess) {
        mf << run.toJson();
        run.manifestWriteSuccess = mf.good();
    }
    return run;
}

} // namespace

EvaluationPackRun runEvaluationPackV1(const std::string& publicRoot, const std::string& sealedDir, std::uint64_t packSeed) {
    return runEvaluationPackImpl(1, publicRoot, sealedDir, packSeed);
}

EvaluationPackRun runEvaluationPackV2(const std::string& publicRoot, const std::string& sealedDir, std::uint64_t packSeed) {
    return runEvaluationPackImpl(2, publicRoot, sealedDir, packSeed);
}

EvaluationPackRun runEvaluationPackV3(const std::string& publicRoot, const std::string& sealedDir, std::uint64_t packSeed) {
    return runEvaluationPackImpl(3, publicRoot, sealedDir, packSeed);
}

EvaluationPackRun runEvaluationPackV4(const std::string& publicRoot, const std::string& sealedDir, std::uint64_t packSeed,
                                      std::uint64_t fixtureSeed) {
    return runEvaluationPackImpl(4, publicRoot, sealedDir, packSeed, fixtureSeed);
}

std::string EvaluationPackRun::toJson() const {
    json j;
    j["manifest_version"] = "1.0";
    j["scenario"] = scenario;
    if (isGroupedPackVersion(scenario)) {
        j["grouping_rule"] = groupingRule;
        j["musical_groups"] = musicalGroups;
        j["reference_groups"] = referenceGroups;
        j["expected_n_eff"] = {{"positives", expectedPositiveNeff}, {"negatives", expectedNegativeNeff}};
    }
    j["build_id"] = CYMATICA_BUILD_ID;
    j["verdict"] = status;
    j["gate"] = false;
    j["errors"] = errors;
    j["seed_commitment_sha256"] = packSeedCommitmentFor(scenario, packSeed);
    j["default_seed"] = defaultSeed;
    if (scenario == kEvaluationPackVersionV4) {
        j["fixture_seed_commitment_sha256"] = fixtureSeedCommitment;
        j["generator_checks"] = {{"t3_phrases", t3Phrases}, {"t3_rejected_phrases", t3RejectedPhrases},
                                 {"max_gain_reduction_db", maxGainReductionDb}, {"voice_drop_count", voiceDropCount}};
        json us = json::object();
        for (std::size_t r = 0; r < kRoleCount; ++r) {
            const auto& u = unitStructure[r];
            us[kRoleNames[r]] = {{"units", u.units}, {"positive_units", u.positiveUnits}, {"negative_units", u.negativeUnits},
                                 {"negative_units_removal_only", u.negativeUnitsRemovalOnly},
                                 {"distinct_assignments", u.distinctAssignments}, {"p_min", u.pMin}, {"ok", u.ok}};
        }
        j["unit_structure"] = {{"statistic", kPresenceStatsV2Profile}, {"ok", structureOk}, {"per_role", us}};
    }
    j["notes"] = notes;
    j["blind_windows"] = blindWindows;
    j["diagnostic_windows"] = diagnosticWindows;
    j["references"] = references;
    j["public_blind_files"] = publicBlindFiles;
    j["public_diagnostic_files"] = publicDiagnosticFiles;
    j["repeat_identical"] = repeatIdentical;
    j["public_blind_dir"] = publicBlindDir;
    j["public_diagnostic_dir"] = publicDiagnosticDir;
    j["sealed_dir"] = sealedDir;
    j["note"] = "hand only public_blind/ to a blind evaluator; sealed/ is for the checker (D-M2-15)";
    return dump(j);
}

CheckReport runEvaluationCheck(const std::string& resultPath, const std::string& sealedDir, const std::string& reportPath) {
    CheckReport rep;
    auto readAll = [](const std::filesystem::path& p) -> std::optional<std::string> {
        std::ifstream in(p, std::ios::binary);
        if (!in.is_open()) return std::nullopt;
        std::ostringstream s;
        s << in.rdbuf();
        return s.str();
    };
    const std::filesystem::path sealed(sealedDir);
    const auto sums = readAll(sealed / "SHA256SUMS");
    const auto truthText = readAll(sealed / "evaluation_truth.json");
    const auto resultText = readAll(resultPath);
    if (!sums || !truthText || !resultText) {
        rep.error = "cannot read the sealed truth, its SHA256SUMS or the result";
    } else {
        std::vector<std::string> sealedHashes{sha256Hex(std::string_view(*sums))};
        std::string expectedTruth;
        std::istringstream lines(*sums);
        std::string line;
        while (std::getline(lines, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.size() < 66) continue;
            sealedHashes.push_back(line.substr(0, 64));
            if (line.substr(66) == "evaluation_truth.json") expectedTruth = line.substr(0, 64);
        }
        std::string err;
        if (expectedTruth.empty() || sha256Hex(std::string_view(*truthText)) != expectedTruth) {
            rep.error = "sealed truth does not match sealed/SHA256SUMS";
        } else if (const auto truth = truthFromJson(*truthText, &err)) {
            rep = checkEvaluation(*truth, *resultText, sealedHashes);
        } else {
            rep.error = "sealed truth unreadable: " + err;
        }
    }
    if (!reportPath.empty()) {
        std::ofstream out(reportPath);
        out << rep.toJson();
        if (!out.good()) {
            rep.checked = false;
            rep.error = "cannot write the report " + reportPath;
        }
    }
    return rep;
}

} // namespace cymatica::cacp
