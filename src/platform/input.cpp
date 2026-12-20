#include "platform/input.hpp"

#include <cmath>

namespace shooter {

namespace {
constexpr float kDeadZone = 0.2f;

float axis(SDL_Gamepad* pad, SDL_GamepadAxis a) {
    const float v = static_cast<float>(SDL_GetGamepadAxis(pad, a)) / 32767.0f;
    return std::abs(v) < kDeadZone ? 0.0f : v;
}
}  // namespace

Input::Input() {
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
        if (count > 0) {
            gamepad_ = SDL_OpenGamepad(ids[0]);
        }
        SDL_free(ids);
    }
}

Input::~Input() {
    if (gamepad_ != nullptr) {
        SDL_CloseGamepad(gamepad_);
    }
}

void Input::handle_event(const SDL_Event& event) {
    if (event.type == SDL_EVENT_GAMEPAD_ADDED && gamepad_ == nullptr) {
        gamepad_ = SDL_OpenGamepad(event.gdevice.which);
    } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED && gamepad_ != nullptr &&
               SDL_GetGamepadID(gamepad_) == event.gdevice.which) {
        SDL_CloseGamepad(gamepad_);
        gamepad_ = nullptr;
    }
}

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
    return in;
}

}  // namespace shooter
