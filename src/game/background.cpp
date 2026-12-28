#include "game/background.hpp"

#include <algorithm>
#include <numbers>

namespace shooter {

namespace {
constexpr std::array<float, 3> kScrollSpeed{6.0f, 22.0f, 55.0f};  // units/s
constexpr float kMargin = 80.0f;
constexpr float kCometMargin = 150.0f;  // its head is up to 130 ahead of its middle, and comes in from above the screen
static_assert(kCometMargin < 2.0f * kMargin);  // or it would be gone at once

bool off_screen(Vec2 p) {
    return p.x < -kMargin * 2 || p.x > BackgroundSim::kWidth + kMargin * 2 || p.y < -kMargin * 2 ||
           p.y > BackgroundSim::kHeight + kMargin * 2;
}
}  // namespace

BackgroundSim::BackgroundSim(std::uint64_t seed) : rng_(seed) {
    comet_timer_ = rng_.range(2.0f, 6.0f);
    nova_timer_ = rng_.range(8.0f, 16.0f);
    asteroid_timer_ = rng_.range(1.0f, 3.0f);
}

void BackgroundSim::update(float dt) {
    for (std::size_t i = 0; i < scroll_.size(); ++i) {
        scroll_[i] = wrap(scroll_[i] + kScrollSpeed[i] * rush_ * dt, 2.0f * kHeight);  // 2x: mirrored layers
    }

    planet_pos_.y += planet_speed_ * dt;
    if (planet_pos_.y > kHeight + kPlanetMargin * planet_scale_) {
        // The next planet rises in from the top on the other side.
        planet_ = (planet_ + 1) % kPlanetCount;
        planet_pos_ = {planet_pos_.x > kWidth * 0.5f ? kWidth * 0.28f : kWidth * 0.72f, -kPlanetMargin};
    }

    for (auto& c : comets_) {
        c.pos += c.vel * dt;
    }
    for (auto& n : supernovae_) {
        n.age += dt;
    }
    for (auto& a : asteroids_) {
        a.pos += a.vel * dt;
        a.angle = wrap(a.angle + a.spin * dt, 2.0f * std::numbers::pi_v<float>);
    }
    std::erase_if(comets_, [](const Comet& c) { return off_screen(c.pos); });
    std::erase_if(supernovae_, [](const Supernova& n) { return n.age >= n.lifetime; });
    std::erase_if(asteroids_, [](const Asteroid& a) { return a.hp <= 0.0f || off_screen(a.pos); });

    if ((comet_timer_ -= dt) <= 0.0f) {
        spawn_comet();
        comet_timer_ = rng_.range(6.0f, 14.0f);
    }
    if ((nova_timer_ -= dt) <= 0.0f) {
        spawn_supernova();
        nova_timer_ = rng_.range(18.0f, 34.0f);
    }
    if ((asteroid_timer_ -= dt) <= 0.0f) {
        spawn_asteroid();
        asteroid_timer_ = rng_.range(2.5f, 6.0f);
    }
}

void BackgroundSim::set_place(int planet, float scale, Vec2 at, const std::array<float, 3>& sky) {
    set_planet(planet);
    planet_scale_ = scale;
    planet_speed_ = kPlaceSpeed;
    planet_pos_ = at;
    sky_ = sky;
}

void BackgroundSim::remove_destroyed_asteroids() {
    std::erase_if(asteroids_, [](const Asteroid& a) { return a.hp <= 0.0f; });
}

void BackgroundSim::spawn_comet() {
    // Enter from the top edge, travel diagonally down and across.
    const bool from_left = rng_.unit() < 0.5f;
    Comet c;
    c.pos = {from_left ? rng_.range(-kMargin, kWidth * 0.4f) : rng_.range(kWidth * 0.6f, kWidth + kMargin),
             -kCometMargin};
    const float speed = rng_.range(70.0f, 140.0f);
    c.vel = Vec2{from_left ? 0.55f : -0.55f, 1.0f}.normalized() * speed;
    c.scale = rng_.range(0.6f, 1.0f);
    comets_.push_back(c);
}

void BackgroundSim::spawn_supernova() {
    supernovae_.push_back({{rng_.range(40.0f, kWidth - 40.0f), rng_.range(40.0f, kHeight * 0.6f)},
                           0.0f,
                           rng_.range(3.5f, 5.5f)});
}

void BackgroundSim::spawn_asteroid() {
    Asteroid a;
    a.pos = {rng_.range(20.0f, kWidth - 20.0f), -kMargin * 0.5f};
    a.vel = {rng_.range(-15.0f, 15.0f), rng_.range(40.0f, 90.0f)};
    a.spin = rng_.range(-1.2f, 1.2f);
    a.scale = rng_.range(0.5f, 1.1f);
    a.variant = rng_.unit() < 0.5f ? 0 : 1;
    a.hp = (a.variant == 0 ? 8.0f : 4.0f) * a.scale;
    asteroids_.push_back(a);
}

}  // namespace shooter
