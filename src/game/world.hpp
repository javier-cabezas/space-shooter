#pragma once

#include <cstdint>

#include "game/background.hpp"
#include "game/player.hpp"

namespace shooter {

/// The whole simulation state for one run. Deterministic for a given seed and
/// input sequence: no clocks, no platform calls.
class World {
public:
    static constexpr float kWidth = BackgroundSim::kWidth;
    static constexpr float kHeight = BackgroundSim::kHeight;
    static constexpr double kTickSeconds = 1.0 / 120.0;

    World(Hull hull, std::uint64_t seed);

    void tick(const PlayerInput& input);

    [[nodiscard]] const Player& player() const { return player_; }
    [[nodiscard]] Player& player() { return player_; }
    [[nodiscard]] const BackgroundSim& background() const { return background_; }
    [[nodiscard]] std::uint64_t ticks() const { return ticks_; }
    /// Area the player's centre may occupy.
    [[nodiscard]] static constexpr Rect play_bounds() { return {16.0f, 48.0f, kWidth - 32.0f, kHeight - 72.0f}; }

private:
    Player player_;
    BackgroundSim background_;
    std::uint64_t ticks_ = 0;
};

}  // namespace shooter
