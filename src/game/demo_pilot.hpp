#pragma once

#include "game/world.hpp"

namespace shooter {

/// A simple autopilot for headless smoke runs, screenshots and attract mode:
/// holds fire, lines up under the nearest enemy and sidesteps close enemy shots.
[[nodiscard]] PlayerInput demo_input(const World& world);

}  // namespace shooter
