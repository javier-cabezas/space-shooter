#include "platform/input.hpp"

#include <cmath>

namespace shooter {

namespace {
constexpr float kDeadZone = 0.2f;

bool is_fire_key(SDL_Scancode k) {
    return k == SDL_SCANCODE_SPACE || k == SDL_SCANCODE_J || k == SDL_SCANCODE_Z || k == SDL_SCANCODE_RETURN;
}
bool is_special_key(SDL_Scancode k) {
    return k == SDL_SCANCODE_LSHIFT || k == SDL_SCANCODE_K || k == SDL_SCANCODE_X;
}
bool is_bomb_key(SDL_Scancode k) {
    return k == SDL_SCANCODE_LCTRL || k == SDL_SCANCODE_L || k == SDL_SCANCODE_C;
}
bool is_left_key(SDL_Scancode k) { return k == SDL_SCANCODE_LEFT || k == SDL_SCANCODE_A; }
bool is_right_key(SDL_Scancode k) { return k == SDL_SCANCODE_RIGHT || k == SDL_SCANCODE_D; }

float axis(SDL_Gamepad* pad, SDL_GamepadAxis a) {
    const float v = static_cast<float>(SDL_GetGamepadAxis(pad, a)) / 32767.0f;
    return std::abs(v) < kDeadZone ? 0.0f : v;
}
}  // namespace

Input::Input() {
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
        if (count > 0) {
            open_pad(ids[0]);
        }
        SDL_free(ids);
    }
}

void Input::open_pad(SDL_JoystickID id) {
    gamepad_ = SDL_OpenGamepad(id);
    // A trigger already held when the pad appears isn't a fresh press.
    left_trigger_down_ = gamepad_ != nullptr && axis(gamepad_, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 0.5f;
    right_trigger_down_ = gamepad_ != nullptr && axis(gamepad_, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.5f;
}

Input::~Input() {
    if (gamepad_ != nullptr) {
        SDL_CloseGamepad(gamepad_);
    }
}

void Input::handle_event(const SDL_Event& event) {
    if (event.type == SDL_EVENT_GAMEPAD_ADDED && gamepad_ == nullptr) {
        open_pad(event.gdevice.which);
    } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED && from_active_pad(event.gdevice.which)) {
        SDL_CloseGamepad(gamepad_);
        gamepad_ = nullptr;
        left_trigger_down_ = right_trigger_down_ = false;
    }

    // Latch edges so a tap that starts and ends between two ticks still counts.
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
        const SDL_Scancode k = event.key.scancode;
        edges_.fire_pressed = edges_.fire_pressed || is_fire_key(k);
        edges_.special_pressed = edges_.special_pressed || is_special_key(k);
        edges_.bomb_pressed = edges_.bomb_pressed || is_bomb_key(k);
        edges_.left_pressed = edges_.left_pressed || is_left_key(k);
        edges_.right_pressed = edges_.right_pressed || is_right_key(k);
    } else if (event.type == SDL_EVENT_KEY_UP) {
        edges_.special_released = edges_.special_released || is_special_key(event.key.scancode);
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && from_active_pad(event.gbutton.which)) {
        switch (static_cast<SDL_GamepadButton>(event.gbutton.button)) {
        case SDL_GAMEPAD_BUTTON_SOUTH: edges_.fire_pressed = true; break;
        case SDL_GAMEPAD_BUTTON_EAST: edges_.special_pressed = true; break;
        case SDL_GAMEPAD_BUTTON_NORTH:
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: edges_.bomb_pressed = true; break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: edges_.left_pressed = true; break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: edges_.right_pressed = true; break;
        default: break;
        }
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_UP && from_active_pad(event.gbutton.which) &&
               static_cast<SDL_GamepadButton>(event.gbutton.button) == SDL_GAMEPAD_BUTTON_EAST) {
        edges_.special_released = true;
    } else if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && from_active_pad(event.gaxis.which)) {
        const bool down = static_cast<float>(event.gaxis.value) / 32767.0f > 0.5f;
        if (event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
            edges_.fire_pressed = edges_.fire_pressed || (down && !right_trigger_down_);
            right_trigger_down_ = down;
        } else if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) {
            edges_.special_pressed = edges_.special_pressed || (down && !left_trigger_down_);
            edges_.special_released = edges_.special_released || (!down && left_trigger_down_);
            left_trigger_down_ = down;
        }
    }
}

bool Input::from_active_pad(SDL_JoystickID which) const {
    return gamepad_ != nullptr && SDL_GetGamepadID(gamepad_) == which;
}

void Input::consume_edges() { edges_ = PlayerInput{}; }

PlayerInput Input::sample() const {
    const bool* keys = SDL_GetKeyboardState(nullptr);
    PlayerInput in;
    in.move.x = static_cast<float>((keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) -
                                   (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]));
    in.move.y = static_cast<float>((keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) -
                                   (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]));
    in.fire = keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_J] || keys[SDL_SCANCODE_Z] || keys[SDL_SCANCODE_RETURN];
    in.bomb = keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_L] || keys[SDL_SCANCODE_C];
    in.special = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_K] || keys[SDL_SCANCODE_X];

    if (gamepad_ != nullptr) {
        const Vec2 stick{axis(gamepad_, SDL_GAMEPAD_AXIS_LEFTX), axis(gamepad_, SDL_GAMEPAD_AXIS_LEFTY)};
        if (stick.length() > 0.0f) {
            in.move = stick;
        }
        if (SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_DPAD_LEFT)) { in.move.x = -1.0f; }
        if (SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) { in.move.x = 1.0f; }
        if (SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_DPAD_UP)) { in.move.y = -1.0f; }
        if (SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) { in.move.y = 1.0f; }
        in.fire = in.fire || SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_SOUTH) ||
                  axis(gamepad_, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.5f;
        in.bomb = in.bomb || SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_NORTH) ||
                  SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        in.special = in.special || SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_EAST) ||
                     axis(gamepad_, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 0.5f;
    }
    in.move = in.move.clamped(1.0f);
    in.fire_pressed = edges_.fire_pressed;
    in.special_pressed = edges_.special_pressed;
    in.special_released = edges_.special_released;
    in.bomb_pressed = edges_.bomb_pressed;
    in.left_pressed = edges_.left_pressed;
    in.right_pressed = edges_.right_pressed;
    return in;
}

}  // namespace shooter
