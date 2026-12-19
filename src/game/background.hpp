#pragma once

#include <array>
#include <vector>

#include "core/math.hpp"
#include "core/rng.hpp"

namespace shooter {

/// Simulation of the animated backdrop: parallax scroll, comets, supernovae
/// and tumbling asteroids. Rendering lives in the platform layer; this class
/// is pure data so it can be unit tested and replayed from a seed.
class BackgroundSim {
public:
    static constexpr float kWidth = 480.0f;
    static constexpr float kHeight = 720.0f;

    struct Comet {
        Vec2 pos;
        Vec2 vel;
        float scale = 1.0f;
    };
    struct Supernova {
        Vec2 pos;
        float age = 0.0f;       // seconds since ignition
        float lifetime = 4.0f;  // seconds
        [[nodiscard]] float progress() const { return age / lifetime; }
    };
    struct Asteroid {
        Vec2 pos;
        Vec2 vel;
        float angle = 0.0f;
        float spin = 0.0f;
        float scale = 1.0f;
        int variant = 0;
    };

    explicit BackgroundSim(std::uint64_t seed);

    void update(float dt);

    /// Scroll offsets (game units, wrapped to the layer height) per layer:
    /// 0 = backdrop, 1 = far stars, 2 = near stars.
    [[nodiscard]] float scroll(int layer) const { return scroll_[static_cast<std::size_t>(layer)]; }
    [[nodiscard]] const std::vector<Comet>& comets() const { return comets_; }
    [[nodiscard]] const std::vector<Supernova>& supernovae() const { return supernovae_; }
    [[nodiscard]] const std::vector<Asteroid>& asteroids() const { return asteroids_; }
    /// Which planet backdrop the current stage shows (0..4).
    [[nodiscard]] int planet() const { return planet_; }
    void set_planet(int planet) { planet_ = planet; }

private:
    void spawn_comet();
    void spawn_supernova();
    void spawn_asteroid();

    Rng rng_;
    std::array<float, 3> scroll_{};
    std::vector<Comet> comets_;
    std::vector<Supernova> supernovae_;
    std::vector<Asteroid> asteroids_;
    float comet_timer_ = 0.0f;
    float nova_timer_ = 0.0f;
    float asteroid_timer_ = 0.0f;
    int planet_ = 0;
};

}  // namespace shooter
