#pragma once

#include <optional>
#include <span>

#include "game/world.hpp"

namespace shooter {

/// A simple autopilot for headless smoke runs, screenshots and attract mode:
/// holds fire, lines up under the nearest enemy and sidesteps close enemy shots.
[[nodiscard]] PlayerInput demo_input(const World& world);

/// Where a ship at `x` should go to be at least `clearance` from every beam column in `columns`
/// and 20 units from the walls: the nearest such spot. Nothing if it is already clear, or if
/// there is no such spot.
[[nodiscard]] std::optional<float> beam_escape(std::span<const float> columns, float x, float clearance);

}  // namespace shooter
