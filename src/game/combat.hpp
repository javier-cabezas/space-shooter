#pragma once

#include <array>
#include <string_view>

#include "core/math.hpp"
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

enum class BulletKind { Laser, Flak, Bolt, EnemyOrb, EnemyOrbBig };

struct Bullet {
    BulletKind kind = BulletKind::Laser;
    Vec2 pos;
    Vec2 vel;
    float radius = 3.0f;
    float damage = 1.0f;
    float age = 0.0f;
    bool homing = false;  // Wisp bolts steer toward the nearest enemy
    bool dead = false;

    static constexpr float kMaxLifetime = 8.0f;  // seconds; nothing should outlive this on screen

    [[nodiscard]] constexpr bool from_player() const {
        switch (kind) {
            case BulletKind::Laser:
            case BulletKind::Flak:
            case BulletKind::Bolt:
                return true;
            case BulletKind::EnemyOrb:
            case BulletKind::EnemyOrbBig:
                return false;
        }
        return false;
    }
};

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
    {0.09f, 2, 0.0f, 16.0f, 760.0f, 1.0f, 3.0f, BulletKind::Laser, false},
    // Aegis: wide flak spread, heavy hits
    {0.17f, 3, 13.0f, 6.0f, 520.0f, 1.4f, 5.0f, BulletKind::Flak, false},
    // Wisp: seeking arc bolts
    {0.13f, 2, 16.0f, 12.0f, 560.0f, 1.0f, 4.0f, BulletKind::Bolt, true},
}};

[[nodiscard]] constexpr const PrimaryWeapon& primary_weapon(Hull h) {
    return kPrimaryWeapons[static_cast<std::size_t>(h)];
}

// ---------------------------------------------------------------- enemies

enum class EnemyKind { Drone, Dart, Fighter, Tank };

struct EnemySpec {
    EnemyKind kind;
    std::string_view sprite;
    float hp;
    int score;
    float radius;
};

inline constexpr std::array<EnemySpec, 4> kEnemySpecs{{
    {EnemyKind::Drone, "drone", 3.0f, 100, 17.0f},
    {EnemyKind::Dart, "dart", 2.0f, 150, 14.0f},
    {EnemyKind::Fighter, "fighter", 8.0f, 300, 20.0f},
    {EnemyKind::Tank, "tank", 30.0f, 800, 32.0f},
}};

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
    float target_y = 0.0f;  // fighters stop here before strafing
    float hit_flash = 0.0f; // seconds of white flash after being hit
    bool dead = false;

    [[nodiscard]] const EnemySpec& spec() const { return enemy_spec(kind); }
    /// On screen enough to be shot at or targeted.
    [[nodiscard]] bool targetable() const { return pos.y > 0.0f; }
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
