#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "core/math.hpp"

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

/// Parses "lance", "aegis" or "wisp" (any case).
[[nodiscard]] std::optional<Hull> parse_hull(std::string_view text);

/// Movement intent for one tick, already normalised to [-1, 1] per axis.
struct PlayerInput {
    Vec2 move;
    bool fire = false;
    bool special = false;
};

class Player {
public:
    explicit Player(Hull hull, Vec2 start);

    void update(const PlayerInput& input, float dt, const Rect& bounds);

    [[nodiscard]] const HullSpec& spec() const { return hull_spec(hull_); }
    [[nodiscard]] Hull hull() const { return hull_; }
    [[nodiscard]] Vec2 position() const { return pos_; }
    [[nodiscard]] Vec2 velocity() const { return vel_; }
    /// -1 (banking left) .. 1 (banking right), eased toward the stick.
    [[nodiscard]] float bank() const { return bank_; }
    /// Top speed in game units per second; grows with thrust power-ups.
    [[nodiscard]] float max_speed() const;

    void add_thrust_level() { if (thrust_level_ < 3) { ++thrust_level_; } }
    [[nodiscard]] int thrust_level() const { return thrust_level_; }

private:
    Hull hull_;
    Vec2 pos_;
    Vec2 vel_;
    float bank_ = 0.0f;
    int thrust_level_ = 0;
};

}  // namespace shooter
