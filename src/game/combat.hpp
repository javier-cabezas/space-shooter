#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "core/math.hpp"
#include "core/rng.hpp"
#include "game/field.hpp"
#include "game/player.hpp"

namespace shooter {

[[nodiscard]] constexpr bool circles_overlap(Vec2 a, float ra, Vec2 b, float rb) {
    const Vec2 d = a - b;
    const float r = ra + rb;
    return d.x * d.x + d.y * d.y < r * r;
}

/// Unit vector from `from` toward `to`, or straight down when the points (nearly) coincide:
/// normalising a zero vector would give a shot that never moves.
[[nodiscard]] inline Vec2 aim_direction(Vec2 from, Vec2 to) {
    const Vec2 d = to - from;
    return d.length() > 1.0f ? d.normalized() : Vec2{0.0f, 1.0f};
}

// ---------------------------------------------------------------- bullets

enum class BulletKind { Laser, Flak, Bolt, Missile, EnemyOrb, EnemyOrbBig };

struct Bullet {
    BulletKind kind = BulletKind::Laser;
    Vec2 pos;
    Vec2 vel;
    float radius = 3.0f;
    float damage = 1.0f;
    float age = 0.0f;
    bool homing = false;  // Wisp bolts and missiles steer toward the nearest enemy
    // What a homing shot may seek: only what lies ahead of it, where "ahead" is the way the ship
    // pointed as it was fired, within an angle of that (by its cosine: 0 is anywhere ahead).
    Vec2 ahead{0.0f, -1.0f};
    float seek_cos = 0.0f;
    bool grazed = false;  // enemy shot that already charged the Wisp's meter by a near miss
    bool charges_special = true;  // false for shots made by a special, so specials can't refill themselves
    bool crit = false;    // primary shot rolled a critical hit
    float fuse = 0.0f;    // enemy shell: seconds until it bursts into a ring of shots (0: an ordinary shot)
    bool dead = false;

    static constexpr float kMaxLifetime = 8.0f;  // seconds; nothing should outlive this on screen

    [[nodiscard]] constexpr bool from_player() const {
        switch (kind) {
            case BulletKind::Laser:
            case BulletKind::Flak:
            case BulletKind::Bolt:
            case BulletKind::Missile:
                return true;
            case BulletKind::EnemyOrb:
            case BulletKind::EnemyOrbBig:
                return false;
        }
        return false;
    }
};

/// Seeking shots fired while aiming only go for what is within 60 degrees of the aim, so they
/// follow the player's choice of target; fired straight up the screen they take anything ahead.
inline constexpr float kAimedSeekCos = 0.5f;

/// One hull's primary weapon, fired while the fire button is held.
struct PrimaryWeapon {
    float cooldown;   // seconds between volleys
    int shots;        // bullets per volley
    float spread_deg; // angle between neighbouring shots
    float offset_x;   // horizontal distance between neighbouring muzzles
    float speed;
    float damage;
    float radius;
    BulletKind kind;
    bool homing;
};

inline constexpr std::array<PrimaryWeapon, 3> kPrimaryWeapons{{
    // Lance: twin pulse lasers, fastest fire rate
    {0.09f, 2, 0.0f, 9.0f, 760.0f, 1.0f, 3.0f, BulletKind::Laser, false},
    // Aegis: wide flak spread, heavy hits
    {0.17f, 3, 13.0f, 6.0f, 520.0f, 1.4f, 5.0f, BulletKind::Flak, false},
    // Wisp: seeking arc bolts
    {0.13f, 2, 16.0f, 12.0f, 560.0f, 1.0f, 4.0f, BulletKind::Bolt, true},
}};

[[nodiscard]] constexpr const PrimaryWeapon& primary_weapon(Hull h) {
    return kPrimaryWeapons[static_cast<std::size_t>(h)];
}

inline constexpr int kMaxWeaponLevel = 5;

/// One barrel of a volley: horizontal offset from the nose and angle from straight up.
struct Muzzle {
    float offset_x;
    float angle_deg;
};

/// The barrels a hull fires at weapon level 1..5. Each weapon power-up widens the pattern.
[[nodiscard]] std::vector<Muzzle> primary_volley(Hull hull, int level);

// ---------------------------------------------------------------- enemies

enum class EnemyKind {
    Drone,
    Dart,
    Fighter,
    Tank,
    Splitter,  // heavy and slow; breaks into two darts
    Sower,     // crosses sideways, dropping mines
    Mine,      // dropped by a sower: blinks, then bursts into a ring of shots
    Warden,    // its shield arc blocks shots for it and anything behind it
    Lancer,    // parks, shows an aiming line, then fires a beam straight down
};

struct EnemySpec {
    EnemyKind kind;
    std::string_view sprite;
    float hp;
    int score;
    float radius;
};

inline constexpr std::array<EnemySpec, 9> kEnemySpecs{{
    {EnemyKind::Drone, "drone", 3.0f, 100, 17.0f},
    {EnemyKind::Dart, "dart", 2.0f, 150, 14.0f},
    {EnemyKind::Fighter, "fighter", 8.0f, 300, 20.0f},
    {EnemyKind::Tank, "tank", 30.0f, 800, 32.0f},
    {EnemyKind::Splitter, "splitter", 14.0f, 400, 25.0f},
    {EnemyKind::Sower, "sower", 10.0f, 450, 22.0f},
    {EnemyKind::Mine, "mine", 1.0f, 20, 9.0f},
    {EnemyKind::Warden, "warden", 22.0f, 700, 25.0f},
    {EnemyKind::Lancer, "lancer", 12.0f, 600, 17.0f},
}};
static_assert([] {
    for (std::size_t i = 0; i < kEnemySpecs.size(); ++i) {
        if (static_cast<std::size_t>(kEnemySpecs[i].kind) != i) {
            return false;
        }
    }
    return true;
}(), "kEnemySpecs must be in EnemyKind order");

[[nodiscard]] constexpr const EnemySpec& enemy_spec(EnemyKind k) { return kEnemySpecs[static_cast<std::size_t>(k)]; }

struct Enemy {
    EnemyKind kind = EnemyKind::Drone;
    Vec2 pos;
    Vec2 vel;
    float hp = 1.0f;
    float age = 0.0f;
    float fire_timer = 0.0f;
    float phase = 0.0f;     // per-enemy offset for weaving
    float anchor_x = 0.0f;  // weave centre / strafe centre
    float anchor_y = 0.0f;  // sower: the height it crosses at
    float target_y = 0.0f;  // fighters stop here before strafing
    float hit_flash = 0.0f; // seconds of white flash after being hit
    float fire_scale = 1.0f;  // multiplier on fire intervals (the wave's difficulty)
    float shot_speed = 1.0f;  // multiplier on shot speed
    float shield = 0.0f;        // warden: shield points left (0 once broken)
    float shield_flash = 0.0f;  // warden: seconds of glow after the shield stops a shot
    enum class Lance { Tracking, Aiming, Firing };
    Lance lance = Lance::Tracking;  // lancer: what it is doing (fire_timer counts down each step)
    bool minion = false;      // launched by the boss: no score, no drops, destroyed with it
    bool dead = false;

    [[nodiscard]] const EnemySpec& spec() const { return enemy_spec(kind); }
    /// On screen enough to be shot at or targeted.
    [[nodiscard]] bool targetable() const {
        return pos.y > 0.0f && pos.y < kFieldHeight + spec().radius && pos.x > -spec().radius && pos.x < kFieldWidth + spec().radius;
    }
};

// ---------------------------------------------------------------- power-ups

enum class PowerUpKind { Weapon, Heal, Speed, Rapid, Shield, Missile, Bomb, Life };

struct PowerUpSpec {
    PowerUpKind kind;
    std::string_view sprite;  // static icon; the falling pickup animates through "<sprite>_00".."_15"
    int weight;               // relative drop frequency
    std::array<std::uint8_t, 3> color;  // core colour, matching the art
};

inline constexpr std::array<PowerUpSpec, 8> kPowerUps{{
    {PowerUpKind::Weapon, "pu_weapon", 26, {255, 150, 40}},
    {PowerUpKind::Heal, "pu_heal", 16, {70, 235, 110}},
    {PowerUpKind::Speed, "pu_speed", 12, {70, 160, 255}},
    {PowerUpKind::Rapid, "pu_rapid", 12, {255, 230, 60}},
    {PowerUpKind::Shield, "pu_shield", 10, {90, 240, 255}},
    {PowerUpKind::Missile, "pu_missile", 10, {200, 110, 255}},
    {PowerUpKind::Bomb, "pu_bomb", 10, {255, 70, 70}},
    {PowerUpKind::Life, "pu_life", 4, {255, 120, 200}},
}};  // colours match KINDS in tools/art/gen_powerup_options.py
static_assert([] {
    for (std::size_t i = 0; i < kPowerUps.size(); ++i) {
        if (kPowerUps[i].kind != static_cast<PowerUpKind>(i)) {
            return false;
        }
    }
    return true;
}(), "kPowerUps must list the kinds in enum order: it is indexed by kind");
inline constexpr int kPowerUpFrames = 16;          // animation frames per pickup in the atlas
inline constexpr float kPowerUpSpinSeconds = 1.1f;  // one full turn of the gimbal rings

[[nodiscard]] constexpr const PowerUpSpec& power_up_spec(PowerUpKind k) {
    return kPowerUps[static_cast<std::size_t>(k)];
}

/// The chance a kill drops a part crate: the tougher the enemy, the likelier.
[[nodiscard]] constexpr float part_drop_chance(EnemyKind k) {
    switch (k) {
        case EnemyKind::Tank:
        case EnemyKind::Warden:
        case EnemyKind::Lancer: return 0.04f;
        case EnemyKind::Fighter:
        case EnemyKind::Splitter:
        case EnemyKind::Sower: return 0.015f;
        case EnemyKind::Drone:
        case EnemyKind::Dart:
        case EnemyKind::Mine: return 0.004f;
    }
    return 0.0f;
}

/// Chance that a destroyed enemy of this kind drops a power-up.
[[nodiscard]] constexpr float drop_chance(EnemyKind k) {
    switch (k) {
        case EnemyKind::Drone: return 0.05f;
        case EnemyKind::Dart: return 0.07f;
        case EnemyKind::Fighter: return 0.2f;
        case EnemyKind::Tank: return 0.6f;
        case EnemyKind::Splitter: return 0.3f;
        case EnemyKind::Sower: return 0.4f;
        case EnemyKind::Mine: return 0.0f;
        case EnemyKind::Warden: return 0.6f;
        case EnemyKind::Lancer: return 0.45f;
    }
    return 0.0f;
}
inline constexpr float kAsteroidDropChance = 0.08f;

/// How generous a flight is with power-ups. Everything else (part crates, salvage, experience and
/// the enemies) is the same in both.
enum class Challenge {
    Normal,     // most power-ups are the ones a wave or a boss is sure to give
    SuperEasy,  // kills and asteroids drop plenty more, at the full chances above
};
inline constexpr int kChallenges = 2;

[[nodiscard]] constexpr std::string_view challenge_name(Challenge c) {
    return c == Challenge::SuperEasy ? "SUPER EASY" : "NORMAL";
}

/// What the chances of a random power-up (from kills and asteroids) are multiplied by.
[[nodiscard]] constexpr float drop_scale(Challenge c) { return c == Challenge::SuperEasy ? 1.0f : 0.2f; }

/// Weighted random power-up kind.
[[nodiscard]] PowerUpKind roll_power_up(Rng& rng);

struct PowerUp {
    PowerUpKind kind = PowerUpKind::Weapon;
    Vec2 pos;
    float age = 0.0f;
    float anchor_x = 0.0f;
    bool taken = false;
    static constexpr float kRadius = 20.0f;
    static constexpr float kFallSpeed = 55.0f;
    static constexpr float kSway = 10.0f;  // side-to-side drift either side of anchor_x
    /// Drops stay this far from the sides, so the rings (about 22 out) and the sway stay on screen.
    static constexpr float kEdgeMargin = 32.0f;
};
static_assert(PowerUp::kEdgeMargin >= PowerUp::kSway + 22.0f, "pickup rings would sway off screen");

/// The burst left behind when a power-up is collected.
struct PickupFlash {
    Vec2 pos;
    PowerUpKind kind = PowerUpKind::Weapon;
    float age = 0.0f;
    static constexpr float kLifetime = 0.4f;
    [[nodiscard]] constexpr float progress() const { return age / kLifetime; }
};

// ---------------------------------------------------------------- effects

struct Explosion {
    Vec2 pos;
    float size = 40.0f;  // final diameter in game units
    float age = 0.0f;
    float lifetime = 0.6f;
    [[nodiscard]] float progress() const { return age / lifetime; }
};

struct Spark {
    Vec2 pos;
    Vec2 vel;
    float age = 0.0f;
    float lifetime = 0.5f;
};

}  // namespace shooter
