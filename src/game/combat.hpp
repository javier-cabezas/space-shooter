#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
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
    bool station = false;  // fired by a station's gun, so it goes through a breaker's plates
    int rival = 0;         // -1 or 1 if one of the two sentries fired it: it hits the other machines too
    int wing = -1;         // which of the squadron fired it (a Wing), or -1
    bool crit = false;    // primary shot rolled a critical hit
    float fuse = 0.0f;    // enemy shell: seconds until it bursts into a ring of shots (0: an ordinary shot)
    // Where a homing bolt has just been, the latest first, for the ribbon drawn behind it. Missiles leave smoke.
    static constexpr float kWakeSeconds = 1.0f / 60.0f;  // from one point to the next
    std::array<Vec2, 6> wake{};
    int wake_points = 0;
    bool low = false;  // fired from under the field (see dive.hpp), where it stays
    float from_depth = 1.0f;  // how deep a low one left the ship: only for its picture, which goes to the bottom from there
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
    Raider,    // cuts at a station's guns, or at Dov's drivers and hauler, until it is shot down
    Breaker,   // a heavy ship that shells a station; only a station's guns get through its plates
    Thief,     // hooks a hose to a fuel ring, fills its tank and makes off with it
    Captain,   // leads the raiders: fans, rings, a dive down a marked column, and a call for help
    Riveter,   // a repair machine that stays round the ship and throws armour patches at it, which stop shots
    Sentry,    // one of the two gunships of the depot: they shoot at each other as well as at the ship
};

struct EnemySpec {
    EnemyKind kind;
    std::string_view sprite;
    float hp;
    int score;
    float radius;
};

inline constexpr std::array<EnemySpec, 15> kEnemySpecs{{
    {EnemyKind::Drone, "drone", 3.0f, 100, 17.0f},
    {EnemyKind::Dart, "dart", 2.0f, 150, 14.0f},
    {EnemyKind::Fighter, "fighter", 8.0f, 300, 20.0f},
    {EnemyKind::Tank, "tank", 30.0f, 800, 32.0f},
    {EnemyKind::Splitter, "splitter", 14.0f, 400, 25.0f},
    {EnemyKind::Sower, "sower", 10.0f, 450, 22.0f},
    {EnemyKind::Mine, "mine", 1.0f, 20, 9.0f},
    {EnemyKind::Warden, "warden", 22.0f, 700, 25.0f},
    {EnemyKind::Lancer, "lancer", 12.0f, 600, 17.0f},
    {EnemyKind::Raider, "raider", 20.0f, 350, 19.0f},
    {EnemyKind::Breaker, "breaker", 480.0f, 3000, 42.0f},
    {EnemyKind::Thief, "thief", 22.0f, 350, 20.0f},
    {EnemyKind::Captain, "captain", 520.0f, 4000, 38.0f},
    {EnemyKind::Riveter, "riveter", 34.0f, 400, 19.0f},
    {EnemyKind::Sentry, "sentry_red", 1000.0f, 4000, 36.0f},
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

/// How a machine is fitted out. Every kind has its standard fit and one or two others that ask for a
/// different answer; docs/design/STORY.md describes them.
enum class EnemyVariant {
    Standard,
    Gunner,    // drone with a gun
    Weaver,    // drone that swings wide and comes down faster
    Returner,  // dart that turns round below the screen and dives again
    Burst,     // fighter that fires three in a row
    Flanker,   // fighter that comes in from a side and holds level with the ship
    Siege,     // tank that fires a ring of shells between its fans
    Cluster,   // splitter that breaks into four darts
    Seeker,    // sower whose mines drift towards the ship
    Turret,    // warden whose shield turns to face the ship
    Sweeper,   // lancer whose beam follows the ship while it burns
};

/// What is left of a hit on a breaker's plates, from anything but a station's gun.
inline constexpr float kBreakerArmour = 0.35f;

struct VariantSpec {
    EnemyVariant variant;
    EnemyKind kind;
    std::string_view sprite;  // its 3D model (assets/baked/models)
    int min_threat;           // the first wave whose formations can come fitted like this
    float hp;                 // multiplier on the kind's hit points
    float score;              // and on its score
};

inline constexpr std::array<VariantSpec, 10> kVariants{{
    {EnemyVariant::Gunner, EnemyKind::Drone, "drone_gunner", 2, 1.3f, 1.5f},
    {EnemyVariant::Weaver, EnemyKind::Drone, "drone_weaver", 3, 1.0f, 1.5f},
    {EnemyVariant::Returner, EnemyKind::Dart, "dart_returner", 3, 1.5f, 1.5f},
    {EnemyVariant::Burst, EnemyKind::Fighter, "fighter_burst", 3, 1.25f, 1.4f},
    {EnemyVariant::Flanker, EnemyKind::Fighter, "fighter_flanker", 4, 1.0f, 1.3f},
    {EnemyVariant::Siege, EnemyKind::Tank, "tank_siege", 4, 1.2f, 1.4f},
    {EnemyVariant::Cluster, EnemyKind::Splitter, "splitter_cluster", 5, 1.2f, 1.4f},
    {EnemyVariant::Seeker, EnemyKind::Sower, "sower_seeker", 5, 1.0f, 1.4f},
    {EnemyVariant::Turret, EnemyKind::Warden, "warden_turret", 6, 1.0f, 1.4f},
    {EnemyVariant::Sweeper, EnemyKind::Lancer, "lancer_sweeper", 6, 1.0f, 1.4f},
}};
static_assert([] {
    for (std::size_t i = 0; i < kVariants.size(); ++i) {
        if (static_cast<std::size_t>(kVariants[i].variant) != i + 1) {
            return false;
        }
    }
    return true;
}(), "kVariants must be in EnemyVariant order, without Standard");

/// The row of a variant, or nullptr for a standard machine.
[[nodiscard]] constexpr const VariantSpec* variant_spec(EnemyVariant v) {
    return v == EnemyVariant::Standard ? nullptr : &kVariants[static_cast<std::size_t>(v) - 1];
}

/// An elite is a machine an ace keeps for show: larger, tougher, with an extra gun, and worth more.
/// These hold for every kind, on top of its variant.
inline constexpr float kEliteHp = 2.5f;        // times its hit points, plus
inline constexpr float kEliteHpBonus = 18.0f;  // this many (times the wave's scale), so a small one lasts too
inline constexpr float kEliteSize = 1.3f;
inline constexpr float kEliteFire = 0.75f;     // multiplier on fire intervals
inline constexpr int kEliteScore = 4;
inline constexpr float kElitePowerUpChance = 0.35f;  // the same at every difficulty
inline constexpr float kEliteCrateChance = 0.10f;

struct Enemy {
    static constexpr float kDown = std::numbers::pi_v<float>;  // the heading of the art, nose down the screen

    EnemyKind kind = EnemyKind::Drone;
    EnemyVariant variant = EnemyVariant::Standard;
    bool elite = false;
    Vec2 pos;
    Vec2 vel;
    float facing = kDown;  // heading of its nose, as heading_of() gives it
    float max_hp = 1.0f;
    float hp = 1.0f;
    float age = 0.0f;
    float fire_timer = 0.0f;
    float phase = 0.0f;     // per-enemy offset for weaving
    float anchor_x = 0.0f;  // weave centre / strafe centre
    float anchor_y = 0.0f;  // sower: the height it crosses at
    float target_y = 0.0f;  // fighters stop here before strafing
    float swing = 46.0f;    // drones swing this far either side of their lane
    float gun_timer = 0.0f; // elites: until the extra gun fires
    int volley = 0;         // shots left in a burst, or volleys a siege tank has fired
    int passes = 0;         // darts: how many more times it turns round for another dive
    bool rising = false;    // darts: diving from below or the side, so it may fly up the screen
    bool inbound = false;   // about to come in from a side or from below: the edge shows a warning
    float hit_flash = 0.0f; // seconds of white flash after being hit
    float fire_scale = 1.0f;  // multiplier on fire intervals (the wave's difficulty)
    float shot_speed = 1.0f;  // multiplier on shot speed
    float shield = 0.0f;        // warden: shield points left (0 once broken)
    float max_shield = 0.0f;
    float shield_flash = 0.0f;  // warden: seconds of glow after the shield stops a shot
    enum class Lance { Tracking, Aiming, Firing };
    Lance lance = Lance::Tracking;  // lancer: what it is doing (fire_timer counts down each step)
    bool cutting = false;     // raider: at a gun or a ship of Dov's, with its torch on. Thief: fuel is coming through its hose
    Vec2 grip;                // where that torch, or a thief's hose, is on what it is working on
    float hose = 0.0f;        // thief: how far its hose is out, from 0 to 1, when it is hooked on
    float stolen = 0.0f;      // thief: seconds of fuel in its tank
    float dry = 0.0f;         // thief: seconds it has been waiting at a dry ring, or for a part. Raider: its torch has been on Wren's line
    int loot = -1;            // thief: the kind of the part that it has, or -1
    bool fleeing = false;     // thief: off with it. Riveter: it has no patches left
    enum class Dive { None, Warning, Down, Up };
    Dive dive = Dive::None;   // captain: diving down the column at anchor_x, or about to
    int calls = 0;            // captain: how often it has called for help. Sentry: whether it is alone now, and has said so
    enum class Quarrel { None, Warning, Firing };
    Quarrel quarrel = Quarrel::None;  // sentry: turning on the other one, or shooting at them
    int bursts = 0;           // sentry: shots left of that
    bool settled = false;     // sentry: in its place
    float depth = 0.0f;       // how far under the field it is, from 0 to 1 (see dive.hpp)
    bool minion = false;      // launched by the boss: no score, no drops, destroyed with it
    bool dead = false;

    [[nodiscard]] const EnemySpec& spec() const { return enemy_spec(kind); }
    [[nodiscard]] float radius() const { return spec().radius * (elite ? kEliteSize : 1.0f); }
    [[nodiscard]] int score() const {
        const VariantSpec* v = variant_spec(variant);
        const float base = static_cast<float>(spec().score) * (v != nullptr && v->kind == kind ? v->score : 1.0f);
        return static_cast<int>(base) * (elite ? kEliteScore : 1);
    }
    /// It neither leaves nor runs out of shells: the wave isn't over before it is beaten.
    [[nodiscard]] bool stays() const { return kind == EnemyKind::Breaker || kind == EnemyKind::Captain || kind == EnemyKind::Sentry; }
    [[nodiscard]] float hp_fraction() const { return max_hp > 0.0f ? std::clamp(hp / max_hp, 0.0f, 1.0f) : 0.0f; }
    /// The unit vector its nose points along.
    [[nodiscard]] Vec2 forward() const { return {std::sin(facing), -std::cos(facing)}; }
    /// Under the field: it can only be hit from there, and neither shoots nor rams.
    [[nodiscard]] bool deep() const { return depth > 0.5f; }
    /// On screen enough to be shot at or targeted, from its own level.
    [[nodiscard]] bool on_screen() const {
        const float r = radius();
        return pos.y > 0.0f && pos.y < kFieldHeight + r && pos.x > -r && pos.x < kFieldWidth + r;
    }
    /// The same, from the field.
    [[nodiscard]] bool targetable() const { return !deep() && on_screen(); }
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
        case EnemyKind::Lancer: return 0.02f;
        case EnemyKind::Riveter: return 0.03f;
        case EnemyKind::Breaker:
        case EnemyKind::Sentry:
        case EnemyKind::Captain: return 0.15f;
        case EnemyKind::Raider:
        case EnemyKind::Thief:
        case EnemyKind::Fighter:
        case EnemyKind::Splitter:
        case EnemyKind::Sower: return 0.0075f;
        case EnemyKind::Drone:
        case EnemyKind::Dart:
        case EnemyKind::Mine: return 0.002f;
    }
    return 0.0f;
}

/// Chance that a destroyed enemy of this kind drops a power-up.
[[nodiscard]] constexpr float drop_chance(EnemyKind k) {
    switch (k) {
        case EnemyKind::Drone: return 0.025f;
        case EnemyKind::Dart: return 0.035f;
        case EnemyKind::Fighter: return 0.1f;
        case EnemyKind::Tank: return 0.3f;
        case EnemyKind::Splitter: return 0.15f;
        case EnemyKind::Sower: return 0.2f;
        case EnemyKind::Mine: return 0.0f;
        case EnemyKind::Warden: return 0.3f;
        case EnemyKind::Lancer: return 0.22f;
        case EnemyKind::Raider:
        case EnemyKind::Thief: return 0.1f;
        case EnemyKind::Riveter: return 0.08f;
        case EnemyKind::Breaker:
        case EnemyKind::Sentry:
        case EnemyKind::Captain: return 1.0f;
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

}  // namespace shooter
