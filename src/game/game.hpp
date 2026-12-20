#pragma once

#include <cstdint>
#include <optional>

#include "game/background.hpp"
#include "game/world.hpp"

namespace shooter {

/// Top-level flow: the ship-select screen, then a run, then back to select after game over.
class Game {
public:
    enum class Screen { Select, Playing };

    struct Options {
        std::uint64_t seed = 1;
        std::optional<Hull> start_hull;  // skip ship select and start straight away
        bool auto_restart = false;       // after game over, restart instead of returning to select
        int start_wave = 1;              // first wave of each run (for trying out later waves and bosses)
    };

    explicit Game(const Options& options);

    void tick(const PlayerInput& input);

    [[nodiscard]] Screen screen() const { return screen_; }
    [[nodiscard]] Hull selected() const { return selected_; }
    /// The current run; only valid while playing.
    [[nodiscard]] const World& world() const { return *world_; }
    [[nodiscard]] World& world() { return *world_; }
    [[nodiscard]] bool has_world() const { return world_.has_value(); }
    /// Backdrop for the select screen.
    [[nodiscard]] const BackgroundSim& menu_background() const { return menu_background_; }
    /// Seconds on the current screen, for menu animation.
    [[nodiscard]] float screen_time() const { return screen_time_; }

private:
    /// `held` is the input on the confirming tick; buttons held then aren't fresh presses.
    void start_run(Hull hull, const PlayerInput& held);

    Options options_;
    Screen screen_ = Screen::Select;
    Hull selected_ = Hull::Lance;
    std::optional<World> world_;
    BackgroundSim menu_background_;
    PlayerInput prev_;
    float screen_time_ = 0.0f;
    float repeat_timer_ = 0.0f;
    std::uint64_t runs_ = 0;
    bool armed_ = false;  // fire must be released once before it can confirm
};

}  // namespace shooter
