#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

#include "core/math.hpp"
#include "game/combat.hpp"
#include "game/field.hpp"

namespace shooter {

// Who flies beside you, and what is there to shoot at that isn't an enemy: Wren's painted targets and
// the lights of Kane's show. World flies them (world_squad.cpp).

/// Those of the squadron who fly.
enum class Wing { Tanaka, Bear, Hale };

/// How each of them flies and shoots.
struct WingSpec {
    Wing who;
    std::string_view callsign;
    std::string_view sprite;  // its 3D model (assets/baked/models)
    BulletKind shot;
    float cooldown;   // seconds between shots
    float damage;     // times the wave's enemy hit point scale, so they are as useful in every wave
    float speed;      // of the ship, units a second
    float height;     // where it keeps to, from the top of the field
    float reach_deg;  // how far to either side of straight up it can shoot
};
inline constexpr std::array<WingSpec, 3> kWings{{
    {Wing::Tanaka, "TANAKA", "wing_tanaka", BulletKind::Laser, 0.26f, 1.5f, 250.0f, 640.0f, 24.0f},
    {Wing::Bear, "BEAR", "wing_bear", BulletKind::Flak, 0.55f, 2.4f, 120.0f, 700.0f, 34.0f},
    {Wing::Hale, "HALE", "wing_hale", BulletKind::Laser, 0.42f, 3.0f, 170.0f, 580.0f, 16.0f},
}};
[[nodiscard]] constexpr const WingSpec& wing_spec(Wing w) { return kWings[static_cast<std::size_t>(w)]; }

/// Tanaka while she is being counted: that is when she shows what she can do.
inline constexpr float kCountCooldown = 0.18f;
inline constexpr float kCountDamage = 3.0f;  // a drone a shot
inline constexpr float kCountReachDeg = 38.0f;
inline constexpr float kCountHeight = 560.0f;

/// One of them in flight. Nothing hits them, except Bear while he is the one to look after.
struct Wingman {
    static constexpr float kRadius = 25.0f;
    static constexpr float kApart = 84.0f;  // they keep this far from the ship and from each other
    static constexpr float kFlashSeconds = 0.12f;
    static constexpr float kNamedSeconds = 4.0f;  // their callsign is under them this long
    // Bear's shield while he is looked after. It stops shots for whoever is inside, and only charges with the
    // ship close by.
    static constexpr float kShieldRadius = 92.0f;
    static constexpr float kShield = 16.0f;       // shots it takes
    static constexpr float kShieldCharge = 2.2f;  // of those a second
    static constexpr float kShieldBack = 0.35f;   // how full it has to be to come back on
    static constexpr float kEscortY = 560.0f;     // where he keeps to meanwhile
    static constexpr int kHull = 36;              // hits he can take without it
    static constexpr float kBumpSeconds = 0.4f;

    Wing who = Wing::Tanaka;
    Vec2 pos;
    Vec2 vel;
    float age = 0.0f;
    float cooldown = 0.0f;
    bool leaving = false;
    int kills = 0;  // while they are being counted
    float shield = kShield;
    bool shield_down = false;
    float shield_flash = 0.0f;
    int hull = kHull;
    float flash = 0.0f;  // seconds of glow after a hit
    float bump = 0.0f;   // until something large that he is in contact with hurts him again

    [[nodiscard]] const WingSpec& spec() const { return wing_spec(who); }
    /// How far it leans, from -1 (to the left of the screen) to 1.
    [[nodiscard]] float lean() const { return std::clamp(vel.x / spec().speed, -1.0f, 1.0f); }
};

/// A piece of old scrap with a target that Wren has painted on it.
struct Target {
    static constexpr float kRadius = 20.0f;
    static constexpr float kEvery = 2.6f;     // seconds between one pattern of them and the next
    static constexpr float kWarnSeconds = 1.0f;  // that the edge blinks where some come in from below
    Vec2 pos;
    Vec2 vel;
    float turn = 0.0f;    // degrees
    float spin = 0.0f;    // and how many a second
    float wait = 0.0f;    // until it sets off
    bool rising = false;  // from below, behind the ship
    bool face = false;    // Wren got carried away
    bool low = false;     // under the field (see dive.hpp)
    bool hit = false;

    /// Where it can be shot at.
    [[nodiscard]] bool on_screen() const {
        return !hit && wait <= 0.0f && pos.x > -kRadius && pos.x < kFieldWidth + kRadius && pos.y > 0.0f && pos.y < kFieldHeight;
    }
};

/// One of the lights of Kane's show, in the stands. Its beam goes after the ship, and what it holds is fired at.
struct ShowLight {
    static constexpr float kRadius = 22.0f;
    static constexpr float kHp = 46.0f;    // times the wave's enemy hit point scale
    static constexpr float kPool = 54.0f;  // radius of the light it throws
    static constexpr float kSpeed = 86.0f;  // much slower than any ship
    static constexpr float kHoldSeconds = 1.25f;  // in the light before the volley comes
    static constexpr float kDarkSeconds = 2.4f;  // after one
    static constexpr float kArriveSeconds = 2.0f;
    static constexpr float kInset = 34.0f;  // from the side of the field
    static constexpr float kFlashSeconds = 0.08f;
    static constexpr int kScore = 500;
    Vec2 home;  // where it stands once it has come down
    Vec2 pos;
    Vec2 pool;
    float hp = 1.0f;
    float max_hp = 1.0f;
    float age = 0.0f;
    float held = 0.0f;  // seconds the ship has been in it
    float dark = 0.0f;  // seconds until it is lit again
    float flash = 0.0f;
    bool leaving = false;  // off to join Kane

    [[nodiscard]] bool there() const { return !leaving && hp > 0.0f && age >= kArriveSeconds; }
    [[nodiscard]] bool lit() const { return there() && dark <= 0.0f; }
};

}  // namespace shooter
