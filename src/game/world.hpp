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

    static constexpr int kMaxLives = 5;
    static constexpr int kMaxBombs = 5;
    static constexpr int kStartBombs = 2;
    static constexpr int kMaxShield = 3;
    static constexpr float kRapidSeconds = 10.0f;
    static constexpr float kRapidCooldownScale = 0.55f;
    static constexpr float kMissileSeconds = 15.0f;
    static constexpr float kMissileInterval = 0.6f;
    static constexpr float kChargePerDamage = 1.0f / 45.0f;  // special meter fill per point of damage dealt
    static constexpr float kGrazeCharge = 0.05f;             // Wisp: meter per grazed enemy shot
    static constexpr float kGrazeDistance = 16.0f;           // beyond the hitbox
    static constexpr float kLanceChargeSeconds = 1.0f;
    static constexpr float kBeamHalfWidth = 16.0f;
    static constexpr float kBeamDamage = 25.0f;
    static constexpr float kBeamSeconds = 0.35f;
    static constexpr float kDomeSeconds = 3.0f;
    static constexpr float kDomeRadius = 52.0f;
    static constexpr float kDashDistance = 120.0f;
    static constexpr float kDashSeconds = 0.3f;
    static constexpr float kBombDamage = 15.0f;
    static constexpr float kBombFlashSeconds = 0.6f;

    /// Everything the player has picked up or charged during the run.
    struct Loadout {
        int weapon_level = 1;
        int bombs = kStartBombs;
        int shield_hits = 0;
        float rapid_timer = 0.0f;
        float missile_timer = 0.0f;
        float missile_cooldown = 0.0f;
        float special_charge = 0.0f;  // 0..1; the special is ready at 1
    };

    struct Afterimage {
        Vec2 pos;
        float age = 0.0f;
        static constexpr float kLifetime = 0.5f;
    };

    /// State of the hull specials, for the simulation and for drawing.
    struct Specials {
        float lance_hold = 0.0f;   // seconds the special has been held with a full meter
        float beam_timer = 0.0f;   // Rail Lance beam still visible
        float beam_x = 0.0f;
        float beam_bottom = 0.0f;
        float dome_timer = 0.0f;   // Bulwark active
        std::vector<Afterimage> afterimages;
    };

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
    [[nodiscard]] const std::vector<PowerUp>& power_ups() const { return power_ups_; }
    [[nodiscard]] const Loadout& loadout() const { return loadout_; }
    [[nodiscard]] Loadout& loadout() { return loadout_; }
    [[nodiscard]] const Specials& specials() const { return specials_; }
    [[nodiscard]] Hull hull() const { return hull_; }
    /// Seconds left on the smart-bomb screen flash.
    [[nodiscard]] float bomb_flash() const { return bomb_flash_; }
    /// When off, the run stays finished after game over instead of restarting (the game
    /// returns to ship select).
    void set_auto_restart(bool on) { auto_restart_ = on; }
    /// Seeds press/release detection, so a button already held when the run starts
    /// (for example the one that confirmed the ship) doesn't count as a fresh press.
    void set_previous_input(const PlayerInput& input) { prev_input_ = input.without_edges(); }
    [[nodiscard]] bool run_finished() const { return run_finished_; }
    [[nodiscard]] std::uint64_t ticks() const { return ticks_; }
    [[nodiscard]] std::uint64_t score() const { return score_; }
    [[nodiscard]] int lives() const { return lives_; }
    [[nodiscard]] bool game_over() const { return game_over_timer_ > 0.0f || run_finished_; }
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
    void add_power_up(PowerUpKind kind, Vec2 pos);
    /// Turns the automatic spawner off (tests use this to set up exact scenes).
    void set_spawning(bool on) { spawning_ = on; }

private:
    void fire_primary();
    void fire_missiles(float dt);
    void update_specials(const PlayerInput& input, float dt);
    void fire_rail_lance();
    void phase_drift(Vec2 move);
    void use_bomb();
    void update_power_ups(float dt);
    void apply_power_up(PowerUpKind kind);
    void maybe_drop(Vec2 pos, float chance);
    void add_charge(float amount);
    /// Applies damage through the shield. Returns true if the ship was destroyed.
    bool damage_player(int damage);
    void damage_enemy(Enemy& e, float damage);
    void destroy_asteroid(BackgroundSim::Asteroid& a);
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
    std::vector<PowerUp> power_ups_;
    Loadout loadout_;
    Specials specials_;
    PlayerInput prev_input_;
    float bomb_flash_ = 0.0f;
    bool auto_restart_ = true;
    bool run_finished_ = false;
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
