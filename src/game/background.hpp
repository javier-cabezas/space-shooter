#pragma once

#include <array>
#include <vector>

#include "core/math.hpp"
#include "core/rng.hpp"
#include "game/field.hpp"

namespace shooter {

/// Simulation of the animated backdrop: parallax scroll, comets, supernovae
/// and tumbling asteroids. Rendering lives in the platform layer; this class
/// is pure data so it can be unit tested and replayed from a seed.
class BackgroundSim {
public:
    static constexpr float kWidth = kFieldWidth;
    static constexpr float kHeight = kFieldHeight;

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
        float hp = 1.0f;  // asteroids can be shot down
        /// Collision radius in game units (the sprites are 64 and 40 units across).
        [[nodiscard]] float radius() const { return (variant == 0 ? 28.0f : 17.0f) * scale; }
    };

    explicit BackgroundSim(std::uint64_t seed);

    void update(float dt);

    /// Scroll offsets (game units, wrapped to twice the screen height) per layer:
    /// 0 = backdrop, 1 = far stars, 2 = near stars.
    [[nodiscard]] float scroll(int layer) const { return scroll_[static_cast<std::size_t>(layer)]; }
    [[nodiscard]] const std::vector<Comet>& comets() const { return comets_; }
    [[nodiscard]] const std::vector<Supernova>& supernovae() const { return supernovae_; }
    [[nodiscard]] const std::vector<Asteroid>& asteroids() const { return asteroids_; }
    /// Mutable access so the world can damage asteroids; entries with hp <= 0 are removed on the next update.
    [[nodiscard]] std::vector<Asteroid>& asteroids() { return asteroids_; }
    /// Drops asteroids that were shot down (hp <= 0).
    void remove_destroyed_asteroids();
    /// Which planet the backdrop shows (0..kPlanetCount-1) and where its centre is.
    static constexpr int kPlanetCount = 5;
    static constexpr float kPlanetSpeed = 4.0f;    // units/s, slower than every star layer
    static constexpr float kPlanetMargin = 200.0f;  // how far off screen it starts and ends
    [[nodiscard]] int planet() const { return planet_; }
    [[nodiscard]] Vec2 planet_position() const { return planet_pos_; }
    [[nodiscard]] float planet_scale() const { return planet_scale_; }
    /// The colour the sky is seen through.
    [[nodiscard]] const std::array<float, 3>& sky() const { return sky_; }
    /// Stays at one planet, which hangs nearly still at `at`, under a sky of its own.
    void set_place(int planet, float scale, Vec2 at, const std::array<float, 3>& sky);
    static constexpr float kPlaceSpeed = 0.35f;  // units/s: it is still there at the end of a long mission
    /// The stars go by this many times as fast (1 is the usual drift), as in a race.
    void set_rush(float rush) { rush_ = 1.0f + 6.0f * rush; }
    void set_planet(int planet) { planet_ = ((planet % kPlanetCount) + kPlanetCount) % kPlanetCount; }

private:
    void spawn_comet();
    void spawn_supernova();
    void spawn_asteroid();

    Rng rng_;
    float rush_ = 1.0f;
    std::array<float, 3> scroll_{};
    std::vector<Comet> comets_;
    std::vector<Supernova> supernovae_;
    std::vector<Asteroid> asteroids_;
    float comet_timer_ = 0.0f;
    float nova_timer_ = 0.0f;
    float asteroid_timer_ = 0.0f;
    int planet_ = 0;
    float planet_scale_ = 1.0f;
    float planet_speed_ = kPlanetSpeed;
    std::array<float, 3> sky_{1.0f, 1.0f, 1.0f};
    Vec2 planet_pos_{kWidth * 0.72f, kHeight * 0.35f};
};

}  // namespace shooter
