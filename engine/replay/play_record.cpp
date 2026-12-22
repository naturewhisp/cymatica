#include "play_record.h"

#include <nlohmann/json.hpp>

#include <charconv>
#include <cstdio>
#include <stdexcept>

namespace cymatica::replay {

namespace {

using nlohmann::json;

[[noreturn]] void refuse(const std::string& why) { throw std::runtime_error("PlayRecord: " + why); }

const json& field(const json& j, const char* name) {
    if (!j.is_object() || !j.contains(name)) refuse(std::string("missing field ") + name);
    return j.at(name);
}

std::uint64_t readU64(const json& j, const char* name) {
    const json& v = field(j, name);
    if (!v.is_number_unsigned()) refuse(std::string(name) + " must be a whole number, not negative");
    return v.get<std::uint64_t>();
}

bool readBool(const json& j, const char* name) {
    const json& v = field(j, name);
    if (!v.is_boolean()) refuse(std::string(name) + " must be true or false");
    return v.get<bool>();
}

const json& readArray(const json& j, const char* name) {
    const json& v = field(j, name);
    if (!v.is_array()) refuse(std::string(name) + " must be a list");
    return v;
}

std::int8_t readAxis(const json& j, const char* name) {
    const json& v = field(j, name);
    if (!v.is_number_integer()) refuse(std::string(name) + " must be a whole number");
    const auto n = v.get<std::int64_t>();
    if (n < -core::kAxisMax || n > core::kAxisMax) refuse(std::string(name) + " is out of [-127, 127]");
    return static_cast<std::int8_t>(n);
}

void checkVersion(const json& j, std::uint32_t expected, const char* what) {
    if (field(j, "schema") != std::string(what) + "_v" + std::to_string(expected)) refuse(std::string("not a ") + what);
    const std::uint64_t version = readU64(j, "schema_version");
    if (version != expected) refuse(std::string("unsupported version of ") + what + ": " + std::to_string(version));
}

json traceJson(const core::InputTrace& trace) {
    json entries = json::array();
    for (const auto& e : trace.entries) {
        entries.push_back({{"tick", e.tick}, {"move_x", static_cast<int>(e.moveX)}, {"move_y", static_cast<int>(e.moveY)}, {"dash", e.dashPressed}});
    }
    json j{{"schema", "input_trace_v1"}, {"schema_version", trace.schemaVersion}, {"entries", std::move(entries)}, {"closed", trace.closed}};
    if (trace.closed) j["closed_at_tick"] = trace.closedAtTick;
    if (trace.technicalSuspensionOccurred) j["technical_suspension_tick"] = trace.technicalSuspensionTick;
    return j;
}

core::InputTrace readTrace(const json& j) {
    checkVersion(j, core::kInputTraceSchemaVersion, "input_trace");
    core::InputTrace trace;
    for (const json& e : readArray(j, "entries")) {
        const core::InputTraceEntry entry{.tick = readU64(e, "tick"), .moveX = readAxis(e, "move_x"), .moveY = readAxis(e, "move_y"), .dashPressed = readBool(e, "dash")};
        if (!trace.entries.empty() && entry.tick <= trace.entries.back().tick) refuse("the commands are not in order of tick");
        trace.entries.push_back(entry);
    }
    trace.closed = readBool(j, "closed");
    if (trace.closed) {
        trace.closedAtTick = readU64(j, "closed_at_tick");
        if (!trace.entries.empty() && trace.entries.back().tick >= trace.closedAtTick) refuse("a command after the end of the recording");
    } else if (j.contains("closed_at_tick")) {
        refuse("an end in a recording that is not closed");
    }
    if (j.contains("technical_suspension_tick")) {
        trace.technicalSuspensionOccurred = true;
        trace.technicalSuspensionTick = readU64(j, "technical_suspension_tick");
        if (trace.closed && trace.technicalSuspensionTick >= trace.closedAtTick) refuse("a suspension after the end of the recording");
    }
    return trace;
}

// A digest is text: many readers of JSON round whole numbers above 2^53.
std::string hex(std::uint64_t value) {
    char text[19];
    std::snprintf(text, sizeof text, "0x%016llx", static_cast<unsigned long long>(value));
    return text;
}

std::uint64_t readHex(const json& j, const char* name) {
    const json& v = field(j, name);
    const std::string s = v.is_string() ? v.get<std::string>() : std::string();
    std::uint64_t value = 0;
    if (s.size() != 18 || !s.starts_with("0x")) refuse(std::string(name) + " must be 0x plus 16 hexadecimal digits");
    const auto [stop, error] = std::from_chars(s.data() + 2, s.data() + s.size(), value, 16);
    if (error != std::errc{} || stop != s.data() + s.size()) refuse(std::string(name) + " must be 0x plus 16 hexadecimal digits");
    return value;
}

json parse(std::string_view text) {
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded()) refuse("not a JSON text");
    return j;
}

} // namespace

std::string inputTraceToJson(const core::InputTrace& trace) { return traceJson(trace).dump(1); }

core::InputTrace inputTraceFromJson(std::string_view text) { return readTrace(parse(text)); }

std::string PlayRecord::toJson() const {
    json hitList = json::array();
    for (const PlayHit& h : hits) hitList.push_back({{"tick", h.tick}, {"event_id", h.eventId}, {"pattern", h.patternTag}});
    return json{{"schema", "play_record_v1"},
                {"schema_version", kPlayRecordSchemaVersion},
                {"player_profile_version", playerProfileVersion},
                {"finished", finished},
                {"reproducible", reproducible()}, // for the reader: computed again from the rest
                {"state_digest", hex(stateDigest)},
                {"hits", std::move(hitList)},
                {"dash_ticks", dashTicks},
                {"input_trace", traceJson(input)},
                {"run", json::parse(run.toJson())}}
        .dump(1);
}

PlayRecord PlayRecord::fromJson(std::string_view text) {
    const json j = parse(text);
    checkVersion(j, kPlayRecordSchemaVersion, "play_record");
    PlayRecord r;
    r.run = RunRecord::fromJson(field(j, "run").dump());
    r.input = readTrace(field(j, "input_trace"));
    const std::uint64_t profile = readU64(j, "player_profile_version");
    if (profile > UINT32_MAX) refuse("player_profile_version is too large");
    r.playerProfileVersion = static_cast<std::uint32_t>(profile);
    r.finished = readBool(j, "finished");
    r.stateDigest = readHex(j, "state_digest");
    for (const json& h : readArray(j, "hits")) {
        const json& pattern = field(h, "pattern");
        if (!pattern.is_string()) refuse("pattern must be a text");
        r.hits.push_back({.tick = readU64(h, "tick"), .eventId = readU64(h, "event_id"), .patternTag = pattern.get<std::string>()});
    }
    for (const json& t : readArray(j, "dash_ticks")) {
        if (!t.is_number_unsigned()) refuse("dash_ticks must be whole numbers");
        r.dashTicks.push_back(t.get<std::uint64_t>());
    }
    // Two threats may hit in the same tick; two dashes never start together.
    const auto beforeEnd = [&](std::uint64_t tick) { return !r.input.closed || tick < r.input.closedAtTick; };
    for (std::size_t i = 0; i < r.hits.size(); ++i) {
        if (!beforeEnd(r.hits[i].tick) || (i > 0 && r.hits[i].tick < r.hits[i - 1].tick)) refuse("the hits are not in order of tick, or after the end");
    }
    for (std::size_t i = 0; i < r.dashTicks.size(); ++i) {
        if (!beforeEnd(r.dashTicks[i]) || (i > 0 && r.dashTicks[i] <= r.dashTicks[i - 1])) refuse("the dashes are not in order of tick, or after the end");
    }
    if (readBool(j, "reproducible") != r.reproducible()) refuse("reproducible does not agree with the rest");
    return r;
}

} // namespace cymatica::replay
