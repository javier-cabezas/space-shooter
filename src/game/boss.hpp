#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "core/math.hpp"
#include "game/field.hpp"

namespace shooter {

// Bosses. Each kind has a BossSpec: its name, how tough it is and a script for each of its three
// phases. A script is a list of steps gone through in turn, over and over, and each step is a move
// from the ones below with a pattern of fire. A new boss is a new spec, plus whatever new moves it
// needs. World flies them (world_boss.cpp), and docs/design/RPG.md has the rules and the numbers.

/// Which boss it is.
enum class BossKind {
    Dreadnought,  // the war machine that ends every fifth wave of the endless run
    Victory,      // the same class of ship with Viktor Kane in it
};

/// What a boss does during a step of its script.
enum class BossMove {
    Drift,       // sways at its station (in the last phase it follows the player across)
    Spotlights,  // `count` spotlights go looking for the player, and a volley lands where each stops
    Lap,         // a marked lap around the edge of the field
    Dive,        // lights up the player's column, then comes straight down it
};

/// What it fires meanwhile.
enum class BossFire {
    None,
    Guns,       // aimed fans from the wing guns still working, and slow rings
    Spiral,     // a double spiral in bursts, with drones launched between them
    Fireworks,  // shells that burst into rings of shots
    Rage,       // wide aimed fans and quicker rings
};

struct BossStep {
    BossMove move = BossMove::Drift;
    BossFire fire = BossFire::None;
    float seconds = 0.0f;  // Drift: how long. The other moves end by themselves
    int count = 0;         // Spotlights: how many
};

inline constexpr int kBossPhases = 3;

struct BossSpec {
    BossKind kind;
    std::string_view name;  // what the warning and the health bar call it
    float toughness;        // times the wave's boss hit points
    float pace;             // seconds of steady fire its armour can take in full from start to end
    std::array<std::span<const BossStep>, kBossPhases> script;
};
[[nodiscard]] const BossSpec& boss_spec(BossKind kind);

/// A light that follows the player, stops, and has a volley land in it.
struct Spotlight {
    static constexpr float kRadius = 62.0f;
    static constexpr float kFollowSeconds = 1.2f;
    static constexpr float kStrikeSeconds = 1.9f;  // from when it is lit: it stands still for 0.7 s first
    static constexpr float kSpeed = 270.0f;        // a stock Lance or Wisp can outrun it, an Aegis can't
    static constexpr float kApart = 0.3f;          // seconds between one lighting up and the next
    static constexpr int kDamage = 2;
    static constexpr int kShots = 10;  // thrown outwards as the volley lands
    static constexpr int kMostExtra = 3;  // from the show lights that got away: one for every two of them, rounded up
    static constexpr float kExtraWait = 1.5f;   // seconds after the others,
    static constexpr float kExtraApart = 0.9f;  // and between them
    Vec2 pos;
    Vec2 offset;       // from the player: the second and third cut off a way out
    float age = 0.0f;  // below zero until it is lit

    [[nodiscard]] bool lit() const { return age >= 0.0f; }
    [[nodiscard]] bool locked() const { return age >= kFollowSeconds; }
};

/// The boss in play. It fights in three phases, one per third of its hit points, with a short
/// invulnerable shudder between them. In the first only its two wing guns can be hurt.
struct Boss {
    enum class State {
        Entering,    // descending into place, invulnerable
        Fighting,
        Reeling,     // a gun has just been shot off: backs away with its guns quiet, still open to fire
        Transition,  // between phases: invulnerable, clears the screen of enemy shots
        Dying,       // chain explosions before the final blast
    };

    /// Hit circles relative to the sprite centre (the hull is about 210 x 144 units).
    struct Circle {
        Vec2 offset;
        float radius;
    };
    static constexpr std::array<Circle, 4> kHitboxes{{
        {{0.0f, -4.0f}, 52.0f},    // central hull and eye
        {{-70.0f, -6.0f}, 30.0f},  // port wing
        {{70.0f, -6.0f}, 30.0f},   // starboard wing
        {{0.0f, 42.0f}, 20.0f},    // prow
    }};
    /// The wing guns, port first: what the first phase is about.
    static constexpr int kGuns = 2;
    static constexpr std::array<Circle, kGuns> kGunBoxes{{
        {{-73.0f, 36.0f}, 24.0f},
        {{73.0f, 36.0f}, 24.0f},
    }};
    static constexpr Vec2 kEyeOffset{0.0f, -4.0f};
    static constexpr float kHalfWidth = 100.0f;  // half the hull's width, for keeping it on screen
    static constexpr float kEntryY = -90.0f;
    static constexpr float kStationY = 200.0f;  // clear of the boss bar, which the UI scale moves down
    static constexpr float kEntrySpeed = 75.0f;
    static constexpr float kLeanSpeed = 220.0f;  // moving this fast sideways, it leans all the way
    static constexpr float kReelSeconds = 2.7f;
    static constexpr float kReelY = 190.0f;  // it backs away to here
    static constexpr float kTransitionSeconds = 2.6f;
    static constexpr float kDyingSeconds = 2.4f;
    static constexpr int kPhases = kBossPhases;

    // Armour: damage beyond what it can take in at once only counts in part, so no single weapon
    // makes a boss a matter of seconds. `strain` fills with damage taken and empties at the rate
    // that BossSpec::pace gives.
    static constexpr float kStrainRoom = 30.0f;     // damage it takes in full at once
    static constexpr float kStrainedShare = 0.12f;  // of the damage beyond that

    // The lap: along the top, down one side, back along the bottom and up the other.
    static constexpr float kLapWarnSeconds = 1.3f;
    static constexpr float kLapSpeed = 270.0f;
    static constexpr float kLapMargin = 112.0f;  // from the sides
    static constexpr float kLapBottom = 775.0f;
    static constexpr int kLapPoints = 5;
    // The dive.
    static constexpr float kDiveTrackSeconds = 0.7f;  // its column follows the player
    static constexpr float kDiveWarnSeconds = 1.3f;   // until it comes down: the column stands still for 0.6 s
    static constexpr float kDiveSpeed = 640.0f;
    static constexpr float kDiveBottom = 780.0f;
    static constexpr float kDiveClimbSpeed = 250.0f;
    static constexpr int kDiveShots = 16;  // thrown outwards at the bottom

    BossKind kind = BossKind::Dreadnought;
    Vec2 pos{kFieldWidth * 0.5f, kEntryY};
    Vec2 vel;  // units per second it is moving at
    float lean = 0.0f;  // how far it leans into its moves, from -1 (to the left of the screen) to 1, for drawing it
    float hp = 1.0f;
    float max_hp = 1.0f;
    std::array<float, kGuns> gun_hp{};  // part of hp
    std::array<float, kGuns> gun_flash{};
    int phase = 0;  // 0, 1, 2
    State state = State::Entering;
    float state_time = 0.0f;  // seconds in the current state
    float fight_time = 0.0f;  // seconds fighting in the current phase
    float hit_flash = 0.0f;
    float strain = 0.0f;
    // The script.
    std::size_t step = 0;     // in the current phase's script
    float step_time = 0.0f;   // seconds into it
    int leg = 0;              // of a lap or a dive: 0 is the warning
    float lap_side = 1.0f;    // which way round: 1 goes right first
    float dive_x = 0.0f;
    std::vector<Spotlight> spotlights;
    // Attack timers; their meaning depends on the pattern.
    float timer_a = 0.0f;
    float timer_b = 0.0f;
    float spiral_angle = 0.0f;
    float explosion_timer = 0.0f;
    bool port_next = true;    // which gun fires the next aimed fan
    float fire_scale = 1.0f;  // multiplier on attack intervals, lower each time round
    float shot_speed = 1.0f;
    int loop = 0;  // bosses beaten before this one

    [[nodiscard]] const BossSpec& spec() const { return boss_spec(kind); }
    [[nodiscard]] const BossStep& current() const {
        const auto script = spec().script[static_cast<std::size_t>(phase)];
        return script[step % script.size()];
    }
    [[nodiscard]] bool doing(BossMove move) const { return state == State::Fighting && current().move == move; }
    /// Showing the way it is about to fly round, or the column it is about to come down.
    [[nodiscard]] bool lap_warning() const { return doing(BossMove::Lap) && leg == 0; }
    [[nodiscard]] bool dive_warning() const { return doing(BossMove::Dive) && leg == 0; }
    /// Where leg `n` (from 1) of its lap ends.
    [[nodiscard]] Vec2 lap_point(int n) const;

    [[nodiscard]] bool vulnerable() const { return state == State::Fighting || state == State::Reeling; }
    /// On screen and solid: stops shots and is struck by the Rail Lance and bombs (which only
    /// do damage while it is vulnerable).
    [[nodiscard]] bool targetable() const { return state != State::Dying && pos.y > 0.0f; }
    /// Only its guns can be hurt while the first phase lasts.
    [[nodiscard]] bool armoured() const { return phase == 0; }
    [[nodiscard]] bool gun_working(int i) const { return phase == 0 && gun_hp[static_cast<std::size_t>(i)] > 0.0f; }
    [[nodiscard]] int guns_working() const { return (gun_working(0) ? 1 : 0) + (gun_working(1) ? 1 : 0); }
    [[nodiscard]] Vec2 gun_pos(int i) const { return pos + kGunBoxes[static_cast<std::size_t>(i)].offset; }
    /// The hit points each gun starts with: the first phase's share, in two halves.
    [[nodiscard]] float gun_max_hp() const { return max_hp / static_cast<float>(kPhases * kGuns); }
    /// The closest place to `from` where a shot hurts it now, or nothing while it can't be hurt.
    [[nodiscard]] std::optional<Vec2> weak_point(Vec2 from) const;
    [[nodiscard]] float hp_fraction() const { return max_hp > 0.0f ? hp / max_hp : 0.0f; }
    /// Hit points at which the current phase ends (0 in the last phase).
    [[nodiscard]] float phase_floor() const {
        return phase >= kPhases - 1 ? 0.0f
                                    : max_hp * static_cast<float>(kPhases - 1 - phase) / static_cast<float>(kPhases);
    }
    /// Whether something of this size at `p` touches gun `i`, and it still works.
    [[nodiscard]] bool gun_touched(int i, Vec2 p, float r) const;
    [[nodiscard]] bool overlaps(Vec2 p, float r) const;
};

}  // namespace shooter
