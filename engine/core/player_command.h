#pragma once

#include <cstddef>
#include <cstdint>

namespace cymatica::core {

inline constexpr std::int16_t kAxisMax = 127;
inline constexpr std::size_t kMaxAgentBatchEntries = 4096;

// The only thing the simulation reads from any source, one per tick (D-M3-02). Integers: replay is exact.
// moveX grows to the right, moveY downwards, as in world space. The simulation divides the pair by the greater of
// kAxisMax and its norm, so no source exceeds the maximum speed.
struct PlayerCommand {
    std::uint64_t tick{0};
    std::uint32_t inputSession{0}; // owned by the coordinator; not the audio epoch
    std::int8_t moveX{0};          // [-127, 127]; -128 is invalid
    std::int8_t moveY{0};
    bool dashPressed{false};       // true only in the tick that receives the press

    [[nodiscard]] constexpr bool operator==(const PlayerCommand&) const noexcept = default;
};

[[nodiscard]] constexpr bool isValid(const PlayerCommand& c) noexcept {
    return c.moveX >= -kAxisMax && c.moveY >= -kAxisMax;
}

// Why an agent batch was refused; a batch is applied whole or not at all.
enum class BatchRejection : std::uint8_t {
    None = 0,
    TooManyEntries,
    NotInTickOrder,
    LateEntry,
    InvalidEntry,
    StaleSession,
    DuplicateAction, // two entries for one action in one tick
    DuplicateBatchId
};

// input_trace_v1: the commands actually delivered to the steps. An entry holds from its tick until the next one;
// its dash holds for its own tick only. A technical suspension makes the run not reproducible and sets the flag.
inline constexpr std::uint32_t kInputTraceSchemaVersion = 1;
struct InputTraceEntry {
    std::uint64_t tick{0};
    std::int8_t moveX{0};
    std::int8_t moveY{0};
    bool dashPressed{false};

    [[nodiscard]] constexpr bool operator==(const InputTraceEntry&) const noexcept = default;
};

} // namespace cymatica::core
