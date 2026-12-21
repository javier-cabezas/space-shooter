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

Player::Player(Hull hull, Vec2 start, const ShipStats& stats)
    : hull_(hull), stats_(stats), pos_(start), hp_(max_hp()) {}

bool Player::take_hit(int damage) {
    if (!alive() || invulnerable() || damage <= 0) {
        return false;
    }
    hp_ = std::max(hp_ - damage, 0);
    invulnerable_ = kHitInvulnerability;
    return hp_ == 0;
}

void Player::respawn(Vec2 pos) {
    pos_ = pos;
    vel_ = {};
    bank_ = 0.0f;
    hp_ = max_hp();
    invulnerable_ = kSpawnInvulnerability;
    weapon_cooldown_ = 0.0f;
}

void Player::heal(int amount) {
    if (alive() && amount > 0) {
        hp_ = std::min(hp_ + amount, max_hp());
    }
}

void Player::refit(const ShipStats& stats) {
    const int lost = max_hp() - hp_;
    stats_ = stats;
    if (hp_ > 0) {
        hp_ = std::clamp(max_hp() - lost, 1, max_hp());
    }
}

void Player::make_invulnerable(float seconds) { invulnerable_ = std::max(invulnerable_, seconds); }

void Player::teleport(Vec2 pos, const Rect& bounds) { pos_ = clamp_to(pos, bounds); }

bool Player::tick_weapon(bool fire_held, float cooldown, float dt) {
    weapon_cooldown_ = std::max(weapon_cooldown_ - dt, 0.0f);
    if (!fire_held || !alive() || weapon_cooldown_ > 0.0f) {
        return false;
    }
    weapon_cooldown_ += cooldown;
    return true;
}

float Player::max_speed() const {
    // Speed rating 1..5 maps to 180..340 units/s; each thrust level adds 12%, and the engine
    // and wings their percentage.
    const float base = 140.0f + 40.0f * static_cast<float>(spec().speed);
    return base * (1.0f + 0.12f * static_cast<float>(thrust_level_)) * stats_.scale(PartStat::Speed);
}

void Player::update(const PlayerInput& input, float dt, const Rect& bounds, float speed_scale) {
    const Vec2 stick = input.move.clamped(1.0f);
    const Vec2 target = stick * (max_speed() * speed_scale);
    // Critically damped-ish response: heavier hulls take longer to reach full speed.
    // Handling from the wings and engine makes it quicker.
    const float response = (6.0f + 3.0f * static_cast<float>(spec().speed)) * stats_.scale(PartStat::Handling);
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

    invulnerable_ = std::max(invulnerable_ - dt, 0.0f);
    const float bank_k = 1.0f - std::exp(-10.0f * dt);
    bank_ += (stick.x - bank_) * bank_k;
}

}  // namespace shooter
