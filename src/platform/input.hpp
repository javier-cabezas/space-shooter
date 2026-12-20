#pragma once

#include <SDL3/SDL.h>

#include "game/player.hpp"

namespace shooter {

/// Collects keyboard and gamepad state into a PlayerInput each frame.
class Input {
public:
    Input();
    ~Input();
    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;

    /// Feed every SDL event through here (hot-plugging gamepads).
    void handle_event(const SDL_Event& event);

    /// Held state plus every edge latched since the last consume_edges().
    [[nodiscard]] PlayerInput sample() const;

    /// Forget the latched edges once a simulation tick has seen them.
    void consume_edges();

private:
    SDL_Gamepad* gamepad_ = nullptr;
    PlayerInput edges_;  // only the *_pressed / *_released fields are used
    bool left_trigger_down_ = false;   // analog triggers count as buttons past half travel
    bool right_trigger_down_ = false;

    void open_pad(SDL_JoystickID id);
    [[nodiscard]] bool from_active_pad(SDL_JoystickID which) const;
};

}  // namespace shooter
