#include "screens.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <cmath>
#include <utility>

using namespace godot;
using namespace shooter;

namespace {

constexpr float kHalf = 110.0f;  // of the picture of the turntable, in units of a ship at scale 1

}  // namespace

ShooterScreens::~ShooterScreens() {
    renderer_.reset();  // its pictures first
    canvas_.reset();
}

void ShooterScreens::set_prompts(bool pad, int family, int south, int east, int north) {
    prompts_ = {pad ? Prompts::Device::Gamepad : Prompts::Device::Keyboard, static_cast<Prompts::Family>(family), static_cast<SDL_GamepadButtonLabel>(south),
                static_cast<SDL_GamepadButtonLabel>(east), static_cast<SDL_GamepadButtonLabel>(north)};
}

void ShooterScreens::render(const Rect2& field) {
    if (!canvas_) {
        canvas_ = std::make_unique<SDL_Renderer>(get_canvas_item());
        auto made = Renderer::create(canvas_.get(), {}, Renderer::Art::Screens);
        if (!made) {
            UtilityFunctions::push_error(String::utf8(made.error().c_str()));
            return;
        }
        renderer_.emplace(std::move(*made));
        renderer_->set_turntable([this](Hull hull, const Outfit& outfit, Vec2 at, float scale) {
            const std::string_view ship = paint_sprite(hull, outfit.paint);
            shown_["ship"] = String::utf8(ship.data(), static_cast<int64_t>(ship.size()));
            shown_["hull"] = static_cast<int>(hull);
            shown_["pixels"] = canvas_->scaled({0.0f, 0.0f, 2.0f * kHalf * scale, 0.0f}).size.x;
            shown_["trail"] = static_cast<int>(trail_index(outfit.trail));
            if (ship_.is_valid()) {
                const float half = kHalf * scale;
                draw_picture(*canvas_, ship_->get_rid(), canvas_->scaled({at.x - half, at.y - half, 2.0f * half, 2.0f * half}));
            }
        });
    }
    if (!renderer_ || flight_ == nullptr || flight_->game() == nullptr) {
        return;
    }
    shown_.clear();
    canvas_->begin(field, {Vector2(), get_size()});
    renderer_->draw_over(*flight_->game(), static_cast<float>(flight_->elapsed()), prompts_);
    canvas_->end();
}

Dictionary ShooterScreens::turntable() const { return shown_; }

void ShooterScreens::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_flight", "flight"), &ShooterScreens::set_flight);
    ClassDB::bind_method(D_METHOD("set_turntable", "picture"), &ShooterScreens::set_turntable);
    ClassDB::bind_method(D_METHOD("set_prompts", "pad", "family", "south", "east", "north"), &ShooterScreens::set_prompts);
    ClassDB::bind_method(D_METHOD("render", "field"), &ShooterScreens::render);
    ClassDB::bind_method(D_METHOD("turntable"), &ShooterScreens::turntable);
}
