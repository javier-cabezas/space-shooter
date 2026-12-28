#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>

#include "game/mission.hpp"
#include "game/player.hpp"

namespace shooter {

struct AppOptions {
    std::optional<Hull> hull;  // set: skip ship select and start with this hull
    std::uint64_t seed = 1;
    std::optional<int> max_frames;  // quit after N frames (smoke tests)
    bool fullscreen = false;
    bool demo = false;  // autopilot instead of keyboard/gamepad
    const MissionSpec* mission = nullptr;  // fly this mission straight away (--mission)
    int start_act = 0;  // from this act of it, from 0 (--act, which counts from 1)
    int start_wave = 1;  // first wave of a run (--wave)
    std::filesystem::path screenshot;  // save the last frame as PNG (with max_frames)
    std::filesystem::path asset_dir;
};

/// Opens the window and runs the game loop. Returns the process exit code.
int run_app(const AppOptions& options);

}  // namespace shooter
