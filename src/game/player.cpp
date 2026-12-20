#include "game/player.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace shooter {

std::optional<Hull> parse_hull(std::string_view text) {
    std::string lower(text);
    std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const auto& spec : kHulls) {
        std::string name(spec.name);
        std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (name == lower) {
            return spec.hull;
        }
    }
    return std::nullopt;
}

Player::Player(Hull hull, Vec2 start) : hull_(hull), pos_(start) {}

float Player::max_speed() const {
    // Speed rating 1..5 maps to 180..340 units/s; each thrust level adds 12%.
    const float base = 140.0f + 40.0f * static_cast<float>(spec().speed);
    return base * (1.0f + 0.12f * static_cast<float>(thrust_level_));
}

void Player::update(const PlayerInput& input, float dt, const Rect& bounds) {
    const Vec2 stick = input.move.clamped(1.0f);
    const Vec2 target = stick * max_speed();
    // Critically damped-ish response: heavier hulls take longer to reach full speed.
    const float response = 6.0f + 3.0f * static_cast<float>(spec().speed);
    const float k = 1.0f - std::exp(-response * dt);
    vel_ += (target - vel_) * k;
    pos_ += vel_ * dt;

    const Vec2 clamped = clamp_to(pos_, bounds);
    if (clamped.x != pos_.x) {
        vel_.x = 0.0f;
    }
    if (clamped.y != pos_.y) {
        vel_.y = 0.0f;
    }
    pos_ = clamped;

    const float bank_k = 1.0f - std::exp(-10.0f * dt);
    bank_ += (stick.x - bank_) * bank_k;
}

}  // namespace shooter
