#pragma once

#include "hazard.h"
#include "simulation_view.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// What to draw, decided without a GPU: plate placement, phase of each threat, state of the Seme, grains.
namespace cymatica::graphics {

// World to screen: the plate is centred, with the same scale on both axes.
struct PlateLayout {
    float scale{1.0f}; // pixels per u
    float centreX{0.0f};
    float centreY{0.0f};

    [[nodiscard]] constexpr float x(float worldX) const noexcept { return centreX + worldX * scale; }
    [[nodiscard]] constexpr float y(float worldY) const noexcept { return centreY + worldY * scale; }
};
inline constexpr float kViewSizeU = 816.0f;         // the plate, its vibrating outer line and a margin
inline constexpr float kOuterLineU = 403.0f;        // centre of the outer line, 2 u wide, before its vibration
inline constexpr float kBorderVibrationU = 1.0f;    // only the outer line moves, so 405 u at most
[[nodiscard]] PlateLayout layoutFor(int width, int height) noexcept;

// A threat dissolves for 0.15 s after its end; purely visual, its pool slot is already free.
inline constexpr std::uint64_t kDissolveTicks = 18;
// The ring of the Seme stays broken for a quarter of a second after a hit (D-M3-10).
inline constexpr std::uint32_t kHitTicks = 30;

enum class ThreatPhase : std::uint8_t { Telegraph = 0, Active, Dissolving };

struct ThreatDraw {
    core::PlannedHazard hazard;
    core::HazardPose pose{};
    ThreatPhase phase{ThreatPhase::Telegraph};
    float progress{0.0f}; // [0, 1]: telegraph filled, or dissolve elapsed
};

// Turns the live threats into draw items. It remembers the threats of the previous call, with their planned timing:
// this is how the sign breaks in the very tick of the end (D-M3-01), when the pool has already freed the slot.
// Memory is allocated at construction only.
class ThreatScene {
public:
    static constexpr std::size_t kCapacity = core::kDiscPoolCapacity + core::kExtendedPoolCapacity;

    ThreatScene();
    // The items are valid until the next call. A tick lower than the last one starts over.
    [[nodiscard]] std::span<const ThreatDraw> update(std::span<const core::PlannedHazard> live, std::uint64_t tick,
                                                     float interpolation);

private:
    std::vector<ThreatDraw> items_;
    std::vector<core::PlannedHazard> seen_;   // drawn in the last call
    std::vector<core::PlannedHazard> ended_;  // dissolving
    std::uint64_t lastTick_{0};
};

struct SemeDraw {
    float x{0.0f};
    float y{0.0f};
    float ringCharge{1.0f};   // [0, 1], 1 = the dash is ready
    bool dashing{false};      // the sign of the dash: all the ticks of SimulationView::invulnerable, and only those
    bool broken{false};       // hit a moment ago
    float beatPhase{0.0f};
};
[[nodiscard]] SemeDraw semeOf(const gameplay::SimulationView& view) noexcept;

struct Grain {
    float x{0.0f};
    float y{0.0f};
};
inline constexpr std::size_t kGrainCount = 2'600; // of the 3000 of D-M3-06
// Grains settled on the nodal lines of the figure, or scattered when the plate is at rest. Same figure, same grains;
// cosmetic, so it does not touch the random streams of the run. In u, inside the border.
void settleGrains(core::ChladniFigure figure, std::span<Grain, kGrainCount> grains) noexcept;
// cos(n pi x) cos(m pi y) - cos(m pi x) cos(n pi y), with the plate as [0, 1]; 0 on the nodal lines.
[[nodiscard]] float chladniValue(core::ChladniFigure figure, float worldX, float worldY) noexcept;

} // namespace cymatica::graphics
