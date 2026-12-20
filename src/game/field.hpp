#pragma once

namespace shooter {

/// The playfield in game units. Everything in the simulation (and the world's art, which is
/// drawn at one game unit per design unit) lives in this rectangle; the window letterboxes it.
/// The HUD and menus are laid out separately, on a card scaled to fit (see Renderer::kUiScale).
inline constexpr float kFieldWidth = 600.0f;
inline constexpr float kFieldHeight = 900.0f;

}  // namespace shooter
