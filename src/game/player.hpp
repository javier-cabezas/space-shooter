#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "core/math.hpp"
#include "game/parts.hpp"

namespace shooter {

enum class Hull { Lance, Aegis, Wisp };

/// Static description of a hull. Ratings are 1..5 as shown on the ship-select screen.
struct HullSpec {
    Hull hull;
    std::string_view name;     // "Lance"
    std::string_view sprite;   // atlas region
    std::string_view special;  // special weapon name
    int speed;
    int armour;
    int firepower;
    int special_rating;
    float hitbox_radius;  // game units
};

inline constexpr std::array<HullSpec, 3> kHulls{{
    {Hull::Lance, "Lance", "player_lance", "Rail Lance", 5, 2, 3, 5, 4.0f},
    {Hull::Aegis, "Aegis", "player_aegis", "Bulwark", 2, 5, 5, 3, 7.0f},
    {Hull::Wisp, "Wisp", "player_wisp", "Phase Drift", 4, 3, 3, 4, 5.0f},
}};

[[nodiscard]] constexpr const HullSpec& hull_spec(Hull h) { return kHulls[static_cast<std::size_t>(h)]; }

/// The four ratings a hull is built with, and which the hangar can raise.
enum class Stat { Speed, Armour, Firepower, Special };
inline constexpr int kStatCount = 4;

/// The rating a hull is built with for `stat` (1..5, as on the select screen).
[[nodiscard]] constexpr int base_rating(Hull h, Stat stat) {
    const HullSpec& s = hull_spec(h);
    switch (stat) {
        case Stat::Speed: return s.speed;
        case Stat::Armour: return s.armour;
        case Stat::Firepower: return s.firepower;
        case Stat::Special: return s.special_rating;
    }
    return 0;
}

/// Parses "lance", "aegis" or "wisp" (any case).
[[nodiscard]] std::optional<Hull> parse_hull(std::string_view text);

/// Movement intent for one tick, already normalised to [-1, 1] per axis.
struct PlayerInput {
    Vec2 move;
    // Where to aim, apart from the movement: at a point on the field (the mouse), or else in a
    // direction (the right stick). With neither, the ship points straight up the screen.
    std::optional<Vec2> aim_at;
    Vec2 aim;
    bool fire = false;
    bool special = false;
    bool bomb = false;

    // Edges latched from input events since the last simulation tick, so a tap shorter
    // than a frame (or on a frame that runs no tick) is never lost. Held state above is
    // also compared tick to tick, so either source triggers an action.
    bool fire_pressed = false;
    bool special_pressed = false;
    bool special_released = false;
    bool bomb_pressed = false;
    bool left_pressed = false;
    bool right_pressed = false;
    bool up_pressed = false;
    bool down_pressed = false;
    // A flick of the analog stick (a unit left, right, up or down), for double taps in flight.
    // Menus step on `move` instead, which has its own repeat and diagonal rules.
    Vec2 flick;
    // Menu edges. Esc gives pause and back; a gamepad's Start gives pause and start, its B back.
    bool pause_pressed = false;
    bool back_pressed = false;
    bool start_pressed = false;
    bool cargo_pressed = false;

    [[nodiscard]] PlayerInput without_edges() const {
        PlayerInput held = *this;
        held.fire_pressed = held.special_pressed = held.special_released = false;
        held.bomb_pressed = held.left_pressed = held.right_pressed = false;
        held.up_pressed = held.down_pressed = false;
        held.flick = {};
        held.pause_pressed = held.back_pressed = held.start_pressed = held.cargo_pressed = false;
        return held;
    }
};

class Player {
public:
    explicit Player(Hull hull, Vec2 start, const ShipStats& stats = {});

    void update(const PlayerInput& input, float dt, const Rect& bounds, float speed_scale = 1.0f);
    /// Drifts with the engine off, towards the speed `fall` at `rate` a second, across and along. It turns all the same.
    void drift(Vec2 fall, Vec2 rate, const PlayerInput& input, float dt, const Rect& bounds);
    /// Put at `pos` by something it has run into, and thrown back off it along `out`.
    void bounce(Vec2 pos, Vec2 out, const Rect& bounds);
    /// Flies by itself, nose up the screen: settles at `hold`, rolled to `bank`.
    void coast_to(Vec2 hold, float bank, float dt);
    /// Races off the top of the screen.
    void fly_off(float dt);

    [[nodiscard]] const HullSpec& spec() const { return hull_spec(hull_); }
    [[nodiscard]] Hull hull() const { return hull_; }
    [[nodiscard]] Vec2 position() const { return pos_; }
    [[nodiscard]] Vec2 velocity() const { return vel_; }
    /// -1 (banking to its left) .. 1 (banking to its right), eased toward the stick.
    [[nodiscard]] float bank() const { return bank_; }
    /// The way the nose points, and every shot goes: 0 is up the screen, clockwise, in radians.
    [[nodiscard]] float facing() const { return facing_; }
    /// The unit vector of that heading.
    [[nodiscard]] Vec2 forward() const { return rotated({0.0f, -1.0f}, facing_); }
    /// Whether the player is aiming, rather than leaving the ship to point up the screen.
    [[nodiscard]] bool aiming() const { return aiming_; }
    /// A point of the ship (as drawn pointing up, from its centre) out on the field.
    [[nodiscard]] Vec2 mount(Vec2 offset) const { return pos_ + rotated(offset, facing_); }

    static constexpr float kFlyOffThrust = 2300.0f;  // units per second, per second
    static constexpr float kGoneY = -300.0f;         // it stops here, well out of sight
    static constexpr float kTurnRate = 15.0f;  // radians per second: about 0.2 s to turn right round
    /// A pointer this close to the ship's centre says nothing about a direction.
    static constexpr float kAimRestRadius = 14.0f;
    /// Top speed in game units per second; grows with thrust power-ups.
    [[nodiscard]] float max_speed() const;

    static constexpr int kMaxThrust = 3;
    void add_thrust_level() { if (thrust_level_ < kMaxThrust) { ++thrust_level_; } }
    void lose_thrust_level() { if (thrust_level_ > 0) { --thrust_level_; } }
    [[nodiscard]] int thrust_level() const { return thrust_level_; }

    // ------------------------------------------------ combat state
    static constexpr float kHitInvulnerability = 1.5f;  // seconds after taking a hit
    static constexpr float kSpawnInvulnerability = 3.0f;

    /// Hull points: 2 + armour rating (Lance 4, Wisp 5, Aegis 7), plus what the plating adds.
    [[nodiscard]] int max_hp() const { return 2 + spec().armour + stats_.get(PartStat::HullPoints); }
    /// What the installed parts add.
    [[nodiscard]] const ShipStats& stats() const { return stats_; }
    /// Refitted mid-run: the new parts' stats, with the hull points lost so far still lost
    /// (never below one while alive).
    void refit(const ShipStats& stats);
    [[nodiscard]] int hp() const { return hp_; }
    [[nodiscard]] bool alive() const { return hp_ > 0; }
    [[nodiscard]] bool invulnerable() const { return invulnerable_ > 0.0f; }
    [[nodiscard]] float invulnerable_time() const { return invulnerable_; }

    /// Applies damage unless invulnerable. Returns true if this hit destroyed the ship.
    bool take_hit(int damage);
    /// Back to full health at `pos`, briefly invulnerable.
    void respawn(Vec2 pos);
    /// Restores up to `amount` hull points.
    void heal(int amount);
    /// Grants invulnerability for at least `seconds`.
    void make_invulnerable(float seconds);
    /// Moves instantly (Wisp's blink dash), keeping speed but clamped to `bounds`.
    void teleport(Vec2 pos, const Rect& bounds);

    /// Counts down the weapon cooldown; returns true when a volley should fire now.
    bool tick_weapon(bool fire_held, float cooldown, float dt);

private:
    void turn(const PlayerInput& input, float dt);

    Hull hull_;
    ShipStats stats_;
    Vec2 pos_;
    Vec2 vel_;
    float bank_ = 0.0f;
    float facing_ = 0.0f;
    bool aiming_ = false;
    int thrust_level_ = 0;
    int hp_ = 0;
    float invulnerable_ = 0.0f;
    float weapon_cooldown_ = 0.0f;
};

}  // namespace shooter
