#include "platform/input.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <utility>

namespace shooter {

namespace {
constexpr float kDeadZone = 0.2f;
// Wider for the aim: a barely tilted stick points anywhere, and one let go swings past the middle.
constexpr float kAimDeadZone = 0.35f;
constexpr float kTriggerDown = 0.5f;

bool is_fire_key(SDL_Scancode k) {
    return k == SDL_SCANCODE_SPACE || k == SDL_SCANCODE_J || k == SDL_SCANCODE_Z || k == SDL_SCANCODE_RETURN ||
           k == SDL_SCANCODE_KP_ENTER;
}
bool is_special_key(SDL_Scancode k) {
    return k == SDL_SCANCODE_LSHIFT || k == SDL_SCANCODE_K || k == SDL_SCANCODE_X;
}
bool is_bomb_key(SDL_Scancode k) {
    return k == SDL_SCANCODE_LCTRL || k == SDL_SCANCODE_L || k == SDL_SCANCODE_C;
}
bool is_left_key(SDL_Scancode k) { return k == SDL_SCANCODE_LEFT || k == SDL_SCANCODE_A; }
bool is_right_key(SDL_Scancode k) { return k == SDL_SCANCODE_RIGHT || k == SDL_SCANCODE_D; }
bool is_up_key(SDL_Scancode k) { return k == SDL_SCANCODE_UP || k == SDL_SCANCODE_W; }
bool is_down_key(SDL_Scancode k) { return k == SDL_SCANCODE_DOWN || k == SDL_SCANCODE_S; }
bool is_arrow_key(SDL_Scancode k) {
    return k == SDL_SCANCODE_LEFT || k == SDL_SCANCODE_RIGHT || k == SDL_SCANCODE_UP || k == SDL_SCANCODE_DOWN;
}
bool is_pause_key(SDL_Scancode k) { return k == SDL_SCANCODE_ESCAPE || k == SDL_SCANCODE_P; }
bool is_back_key(SDL_Scancode k) { return k == SDL_SCANCODE_ESCAPE || k == SDL_SCANCODE_BACKSPACE; }
bool is_cargo_key(SDL_Scancode k) { return k == SDL_SCANCODE_I || k == SDL_SCANCODE_TAB; }

float raw_axis(SDL_Gamepad* pad, SDL_GamepadAxis a) {
    return static_cast<float>(SDL_GetGamepadAxis(pad, a)) / 32767.0f;
}

Vec2 stick(SDL_Gamepad* pad) {
    return apply_round_dead_zone({raw_axis(pad, SDL_GAMEPAD_AXIS_LEFTX), raw_axis(pad, SDL_GAMEPAD_AXIS_LEFTY)},
                                 kDeadZone);
}

Vec2 aim_stick(SDL_Gamepad* pad) {
    return apply_round_dead_zone({raw_axis(pad, SDL_GAMEPAD_AXIS_RIGHTX), raw_axis(pad, SDL_GAMEPAD_AXIS_RIGHTY)},
                                 kAimDeadZone);
}

double seconds(Uint64 timestamp_ns) { return static_cast<double>(timestamp_ns) * 1e-9; }

bool is_bound_key(SDL_Scancode k) {
    return is_fire_key(k) || is_special_key(k) || is_bomb_key(k) || is_left_key(k) || is_right_key(k) ||
           is_up_key(k) || is_down_key(k) || is_pause_key(k) || is_back_key(k) || is_cargo_key(k);
}

/// Axes that count on their own: the left stick and the triggers. The right stick has its own rule.
bool is_used_axis(Uint8 axis) {
    return axis == SDL_GAMEPAD_AXIS_LEFTX || axis == SDL_GAMEPAD_AXIS_LEFTY ||
           axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
}

Prompts::Family family_of(SDL_Gamepad* pad) {
    switch (SDL_GetGamepadType(pad)) {
        case SDL_GAMEPAD_TYPE_XBOX360:
        case SDL_GAMEPAD_TYPE_XBOXONE: return Prompts::Family::Xbox;
        case SDL_GAMEPAD_TYPE_PS3:
        case SDL_GAMEPAD_TYPE_PS4:
        case SDL_GAMEPAD_TYPE_PS5: return Prompts::Family::PlayStation;
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return Prompts::Family::Nintendo;
        default: return Prompts::Family::Generic;
    }
}

SDL_GamepadButtonLabel label_or(SDL_Gamepad* pad, SDL_GamepadButton b, SDL_GamepadButtonLabel fallback) {
    const SDL_GamepadButtonLabel l = SDL_GetGamepadButtonLabel(pad, b);
    return l == SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN ? fallback : l;
}

}  // namespace

Input::Input() {
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
        for (int i = 0; i < count; ++i) {
            add_pad(ids[i]);
        }
        SDL_free(ids);
    }
}

Input::~Input() {
    stop_rumble();  // quitting mid-rumble must not leave a pad buzzing
    for (SDL_Gamepad* pad : pads_) {
        SDL_CloseGamepad(pad);
    }
}

void Input::add_pad(SDL_JoystickID id) {
    if (find_pad(id) != nullptr) {
        return;
    }
    SDL_Gamepad* pad = SDL_OpenGamepad(id);
    if (pad == nullptr) {
        return;
    }
    pads_.push_back(pad);
    if (gamepad_ == nullptr) {
        activate(pad);
    }
}

void Input::remove_pad(SDL_JoystickID id) {
    SDL_Gamepad* pad = find_pad(id);
    if (pad == nullptr) {
        return;
    }
    std::erase(pads_, pad);
    const bool was_active = pad == gamepad_;
    SDL_CloseGamepad(pad);
    if (!was_active) {
        return;
    }
    gamepad_ = nullptr;
    // Pause only if the player was using it: an idle pad switching off mid-run is no reason.
    pad_lost_ = pad_lost_ || prompts_.device == Prompts::Device::Gamepad;
    if (!pads_.empty()) {
        activate(pads_.front());  // carry on with another connected pad
    } else {
        left_trigger_down_ = right_trigger_down_ = false;
        stick_raw_ = {};
        stick_flick_.reset();
        prompts_.device = Prompts::Device::Keyboard;
    }
}

void Input::activate(SDL_Gamepad* pad) {
    stop_rumble();  // the pad being left behind stops too
    gamepad_ = pad;
    // A trigger already held when the pad takes over isn't a fresh press.
    left_trigger_down_ = raw_axis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kTriggerDown;
    right_trigger_down_ = raw_axis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kTriggerDown;
    // Nor is a stick already pushed out.
    stick_raw_ = {raw_axis(pad, SDL_GAMEPAD_AXIS_LEFTX), raw_axis(pad, SDL_GAMEPAD_AXIS_LEFTY)};
    stick_flick_.reset(apply_round_dead_zone(stick_raw_, kDeadZone));
    prompts_.family = family_of(pad);
    prompts_.south = label_or(pad, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_LABEL_A);
    prompts_.east = label_or(pad, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_LABEL_B);
    prompts_.north = label_or(pad, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_LABEL_Y);
}

SDL_Gamepad* Input::find_pad(SDL_JoystickID id) const {
    const auto it = std::ranges::find_if(pads_, [id](SDL_Gamepad* p) { return SDL_GetGamepadID(p) == id; });
    return it == pads_.end() ? nullptr : *it;
}

void Input::stop_rumble() {
    for (SDL_Gamepad* pad : pads_) {
        SDL_RumbleGamepad(pad, 0, 0, 0);
    }
}

bool Input::take_pad_lost() { return std::exchange(pad_lost_, false); }

void Input::rumble(const World::Rumble& r) {
    if (gamepad_ == nullptr || prompts_.device != Prompts::Device::Gamepad) {
        return;  // don't rattle a pad lying on the desk while playing on the keyboard
    }
    auto motor = [](float v) { return static_cast<Uint16>(std::clamp(v, 0.0f, 1.0f) * 65535.0f); };
    SDL_RumbleGamepad(gamepad_, motor(r.low), motor(r.high), static_cast<Uint32>(std::max(r.seconds, 0.0f) * 1000.0f));
}

void Input::handle_event(const SDL_Event& event) {
    if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
        add_pad(event.gdevice.which);
        return;
    }
    if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
        remove_pad(event.gdevice.which);
        return;
    }
    if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && !from_active_pad(event.gbutton.which)) {
        if (SDL_Gamepad* pad = find_pad(event.gbutton.which)) {
            activate(pad);  // whoever presses a button takes over
        }
    }

    // Latch edges so a tap that starts and ends between two ticks still counts.
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
        const SDL_Scancode k = event.key.scancode;
        if (is_bound_key(k)) {
            prompts_.device = Prompts::Device::Keyboard;  // not F11, Alt-Tab or media keys
        }
        if (is_arrow_key(k)) {
            mouse_.arrow_key(seconds(event.key.timestamp));
        }
        edges_.fire_pressed = edges_.fire_pressed || is_fire_key(k);
        edges_.special_pressed = edges_.special_pressed || is_special_key(k);
        edges_.bomb_pressed = edges_.bomb_pressed || is_bomb_key(k);
        edges_.left_pressed = edges_.left_pressed || is_left_key(k);
        edges_.right_pressed = edges_.right_pressed || is_right_key(k);
        edges_.up_pressed = edges_.up_pressed || is_up_key(k);
        edges_.down_pressed = edges_.down_pressed || is_down_key(k);
        edges_.pause_pressed = edges_.pause_pressed || is_pause_key(k);
        edges_.back_pressed = edges_.back_pressed || is_back_key(k);
        edges_.cargo_pressed = edges_.cargo_pressed || is_cargo_key(k);
    } else if (event.type == SDL_EVENT_KEY_UP) {
        edges_.special_released = edges_.special_released || is_special_key(event.key.scancode);
    } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
        // With a pad in use a move alone may be a knock of the desk: only a click takes over.
        mouse_.moved({event.motion.x, event.motion.y}, seconds(event.motion.timestamp),
                     flying_ && prompts_.device == Prompts::Device::Keyboard);
    } else if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
        mouse_.left();
    } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && flying_ &&
               (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT)) {
        prompts_.device = Prompts::Device::Keyboard;
        mouse_.clicked({event.button.x, event.button.y}, seconds(event.button.timestamp));
        if (event.button.button == SDL_BUTTON_LEFT) {
            left_button_ = edges_.fire_pressed = true;
        } else {
            right_button_ = edges_.special_pressed = true;
        }
    } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
        if (event.button.button == SDL_BUTTON_LEFT) {
            left_button_ = false;
        } else if (event.button.button == SDL_BUTTON_RIGHT && std::exchange(right_button_, false)) {
            edges_.special_released = true;
        }
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && from_active_pad(event.gbutton.which)) {
        prompts_.device = Prompts::Device::Gamepad;
        switch (static_cast<SDL_GamepadButton>(event.gbutton.button)) {
            case SDL_GAMEPAD_BUTTON_SOUTH: edges_.fire_pressed = true; break;
            case SDL_GAMEPAD_BUTTON_EAST:
                edges_.special_pressed = true;
                edges_.back_pressed = true;  // menus only; in a run it is the special
                break;
            case SDL_GAMEPAD_BUTTON_NORTH:
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: edges_.bomb_pressed = true; break;
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: edges_.cargo_pressed = true; break;
            case SDL_GAMEPAD_BUTTON_DPAD_LEFT: edges_.left_pressed = true; break;
            case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: edges_.right_pressed = true; break;
            case SDL_GAMEPAD_BUTTON_DPAD_UP: edges_.up_pressed = true; break;
            case SDL_GAMEPAD_BUTTON_DPAD_DOWN: edges_.down_pressed = true; break;
            case SDL_GAMEPAD_BUTTON_START:
                edges_.pause_pressed = true;
                edges_.start_pressed = true;
                break;
            case SDL_GAMEPAD_BUTTON_BACK: edges_.back_pressed = true; break;
            default: break;
        }
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_UP && from_active_pad(event.gbutton.which) &&
               static_cast<SDL_GamepadButton>(event.gbutton.button) == SDL_GAMEPAD_BUTTON_EAST) {
        edges_.special_released = true;
    } else if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && from_active_pad(event.gaxis.which)) {
        const float value = static_cast<float>(event.gaxis.value) / 32767.0f;
        const bool down = value > kTriggerDown;
        const bool aim_axis =
            event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHTX || event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHTY;
        // The right stick counts as in use as soon as it aims, whichever way it is pushed.
        if ((std::abs(value) > kTriggerDown && is_used_axis(event.gaxis.axis)) ||
            (aim_axis && aim_stick(gamepad_).length() > 0.0f)) {
            prompts_.device = Prompts::Device::Gamepad;
        }
        if (event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
            edges_.fire_pressed = edges_.fire_pressed || (down && !right_trigger_down_);
            right_trigger_down_ = down;
        } else if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) {
            edges_.special_pressed = edges_.special_pressed || (down && !left_trigger_down_);
            edges_.special_released = edges_.special_released || (!down && left_trigger_down_);
            left_trigger_down_ = down;
        } else if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) {
            stick_raw_.x = value;
        } else if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) {
            stick_raw_.y = value;
        }
    } else if (event.type == SDL_EVENT_GAMEPAD_UPDATE_COMPLETE && from_active_pad(event.gdevice.which)) {
        // Both axes are in now, so a diagonal push isn't read as its first axis alone.
        if (const Vec2 flick = stick_flick_.update(apply_round_dead_zone(stick_raw_, kDeadZone)); flick.length() > 0.0f) {
            edges_.flick = flick;
        }
    }
    if (prompts_.device == Prompts::Device::Gamepad) {
        mouse_.release();  // the pad aims from here on
    }
}

void Input::set_flying(bool flying) {
    if (flying_ && !flying) {
        left_button_ = right_button_ = false;  // held into a menu, a button is no press there
    }
    flying_ = flying;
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
    in.fire = keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_J] || keys[SDL_SCANCODE_Z] || keys[SDL_SCANCODE_RETURN] ||
              keys[SDL_SCANCODE_KP_ENTER];
    in.bomb = keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_L] || keys[SDL_SCANCODE_C];
    in.special = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_K] || keys[SDL_SCANCODE_X];

    if (gamepad_ != nullptr) {
        if (const Vec2 s = stick(gamepad_); s.length() > 0.0f) {
            in.move = s;
        }
        if (SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_DPAD_LEFT)) { in.move.x = -1.0f; }
        if (SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) { in.move.x = 1.0f; }
        if (SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_DPAD_UP)) { in.move.y = -1.0f; }
        if (SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) { in.move.y = 1.0f; }
        in.fire = in.fire || SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_SOUTH) ||
                  raw_axis(gamepad_, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kTriggerDown;
        in.bomb = in.bomb || SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_NORTH) ||
                  SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        in.special = in.special || SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_EAST) ||
                     raw_axis(gamepad_, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kTriggerDown;
    }
    if (flying_) {
        in.fire = in.fire || left_button_;
        in.special = in.special || right_button_;
        in.aim_at = mouse_.point();
        if (gamepad_ != nullptr && !in.aim_at) {
            in.aim = aim_stick(gamepad_);
        }
    }
    in.move = in.move.clamped(1.0f);
    in.fire_pressed = edges_.fire_pressed;
    in.special_pressed = edges_.special_pressed;
    in.special_released = edges_.special_released;
    in.bomb_pressed = edges_.bomb_pressed;
    in.left_pressed = edges_.left_pressed;
    in.right_pressed = edges_.right_pressed;
    in.up_pressed = edges_.up_pressed;
    in.down_pressed = edges_.down_pressed;
    in.flick = edges_.flick;
    in.pause_pressed = edges_.pause_pressed;
    in.back_pressed = edges_.back_pressed;
    in.start_pressed = edges_.start_pressed;
    in.cargo_pressed = edges_.cargo_pressed;
    return in;
}

}  // namespace shooter
