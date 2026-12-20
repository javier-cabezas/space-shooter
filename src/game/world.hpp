#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "core/rng.hpp"
#include "game/background.hpp"
#include "game/combat.hpp"
#include "game/player.hpp"

namespace shooter {

/// The whole simulation state for one run. Deterministic for a given seed and
/// input sequence: no clocks, no platform calls.
class World {
public:
    static constexpr float kWidth = BackgroundSim::kWidth;
    static constexpr float kHeight = BackgroundSim::kHeight;
    static constexpr double kTickSeconds = 1.0 / 120.0;
    static constexpr int kStartLives = 3;
    static constexpr float kRespawnDelay = 1.5f;   // seconds between death and respawn
    static constexpr float kGameOverDelay = 4.0f;  // seconds the game-over state lasts before a new run

    World(Hull hull, std::uint64_t seed);

    void tick(const PlayerInput& input);

    [[nodiscard]] const Player& player() const { return player_; }
    [[nodiscard]] Player& player() { return player_; }
    [[nodiscard]] const BackgroundSim& background() const { return background_; }
    [[nodiscard]] BackgroundSim& background() { return background_; }
    [[nodiscard]] const std::vector<Bullet>& bullets() const { return bullets_; }
    [[nodiscard]] const std::vector<Enemy>& enemies() const { return enemies_; }
    [[nodiscard]] const std::vector<Explosion>& explosions() const { return explosions_; }
    [[nodiscard]] const std::vector<Spark>& sparks() const { return sparks_; }
    [[nodiscard]] std::uint64_t ticks() const { return ticks_; }
    [[nodiscard]] std::uint64_t score() const { return score_; }
    [[nodiscard]] int lives() const { return lives_; }
    [[nodiscard]] bool game_over() const { return game_over_timer_ > 0.0f; }
    /// Seconds since this run started (resets after game over).
    [[nodiscard]] float run_time() const { return static_cast<float>(run_ticks_) * static_cast<float>(kTickSeconds); }

    /// Area the player's centre may occupy.
    [[nodiscard]] static constexpr Rect play_bounds() { return {16.0f, 48.0f, kWidth - 32.0f, kHeight - 72.0f}; }
    [[nodiscard]] static constexpr Vec2 player_start() { return {kWidth * 0.5f, kHeight - 110.0f}; }

    // Test and tooling hooks: place entities directly.
    /// `weave_phase` sets where in its weave or strafe cycle the enemy starts; a wave
    /// shares one phase so its members move together. Defaults to random.
    void spawn_enemy(EnemyKind kind, Vec2 pos, std::optional<float> weave_phase = std::nullopt);
    void add_bullet(const Bullet& bullet) { bullets_.push_back(bullet); }
    /// Turns the automatic spawner off (tests use this to set up exact scenes).
    void set_spawning(bool on) { spawning_ = on; }

private:
    void fire_primary();
    void update_bullets(float dt);
    void update_enemies(float dt);
    void enemy_fire(Enemy& e);
    void resolve_collisions();
    void update_effects(float dt);
    void update_spawner(float dt);
    void spawn_wave();
    void explode(Vec2 pos, float size, int sparks);
    void kill_enemy(Enemy& e);
    void player_destroyed();
    void start_run();
    [[nodiscard]] const Enemy* nearest_enemy(Vec2 from) const;
    float random_weave_phase();

    Hull hull_;
    Rng rng_;
    Player player_;
    BackgroundSim background_;
    std::vector<Bullet> bullets_;
    std::vector<Enemy> enemies_;
    std::vector<Explosion> explosions_;
    std::vector<Spark> sparks_;
    std::uint64_t ticks_ = 0;
    std::uint64_t score_ = 0;
    int lives_ = kStartLives;
    std::uint64_t run_ticks_ = 0;
    float spawn_timer_ = 2.0f;
    float respawn_timer_ = 0.0f;
    float game_over_timer_ = 0.0f;
    bool spawning_ = true;
};

}  // namespace shooter
