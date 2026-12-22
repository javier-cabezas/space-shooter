#pragma once

#include <SDL3/SDL.h>

#include <vector>

#include "core/mouse_aim.hpp"
#include "game/player.hpp"
#include "game/world.hpp"

namespace shooter {

/// Which button pictures to show in prompts: the keyboard's, or those of the pad in use.
struct Prompts {
    enum class Device { Keyboard, Gamepad };
    enum class Family { Xbox, PlayStation, Nintendo, Generic };
    Device device = Device::Keyboard;
    Family family = Family::Xbox;
    /// What is printed on the face buttons SDL calls south (fire / confirm), east (special / back)
    /// and north (bomb). Nintendo pads swap A and B compared with Xbox ones.
    SDL_GamepadButtonLabel south = SDL_GAMEPAD_BUTTON_LABEL_A;
    SDL_GamepadButtonLabel east = SDL_GAMEPAD_BUTTON_LABEL_B;
    SDL_GamepadButtonLabel north = SDL_GAMEPAD_BUTTON_LABEL_Y;
};

/// Collects keyboard, mouse and gamepad state into a PlayerInput each frame.
class Input {
public:
    Input();
    ~Input();
    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;

    /// Feed every SDL event through here (hot-plugging gamepads). Mouse events must already be in
    /// game units (SDL_ConvertEventToRenderCoordinates).
    void handle_event(const SDL_Event& event);

    /// The mouse aims and shoots only in flight; the menus don't use it.
    void set_flying(bool flying);
    /// Every flight starts pointing up the screen, until the mouse is moved or clicked again.
    void release_mouse() { mouse_.release(); }
    /// Whether the mouse is what aims now.
    [[nodiscard]] bool mouse_aims() const { return flying_ && mouse_.point().has_value(); }

    /// Held state plus every edge latched since the last consume_edges().
    [[nodiscard]] PlayerInput sample() const;

    /// Forget the latched edges once a simulation tick has seen them.
    void consume_edges();

    /// True once after the pad in use was unplugged (the game pauses).
    [[nodiscard]] bool take_pad_lost();

    /// Button pictures for the device used last.
    [[nodiscard]] const Prompts& prompts() const { return prompts_; }

    /// Plays a rumble on the pad in use, if it has motors and the player is using it.
    void rumble(const World::Rumble& r);
    /// Stops any rumble still running (on pause, or when rumble is turned off).
    void stop_rumble();

private:
    std::vector<SDL_Gamepad*> pads_;  // every connected pad, so any of them can take over
    SDL_Gamepad* gamepad_ = nullptr;  // the one in use: the last to press a button
    PlayerInput edges_;  // only the *_pressed / *_released fields are used
    Prompts prompts_;
    bool left_trigger_down_ = false;  // analog triggers count as buttons past half travel
    bool right_trigger_down_ = false;
    Vec2 stick_raw_;           // the left stick as its events arrive, so no quick flick is missed
    StickFlick stick_flick_;
    bool pad_lost_ = false;
    MouseAim mouse_;
    bool flying_ = false;
    bool left_button_ = false;  // held since a press in flight
    bool right_button_ = false;

    void add_pad(SDL_JoystickID id);
    void remove_pad(SDL_JoystickID id);
    void activate(SDL_Gamepad* pad);
    [[nodiscard]] SDL_Gamepad* find_pad(SDL_JoystickID id) const;
    [[nodiscard]] bool from_active_pad(SDL_JoystickID which) const;
};

}  // namespace shooter
