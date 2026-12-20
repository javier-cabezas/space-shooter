#pragma once

#include <array>

#include "core/math.hpp"
#include "game/field.hpp"

namespace shooter {

/// The dreadnought that ends every fifth wave. It fights in three phases, one per third of
/// its hit points, with a short invulnerable shudder between them.
struct Boss {
    enum class State {
        Entering,    // descending into place, invulnerable
        Fighting,
        Transition,  // between phases: invulnerable, clears the screen of enemy shots
        Dying,       // chain explosions before the final blast
    };

    /// Hit circles relative to the sprite centre (the sprite is 210 x 144 units).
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
    static constexpr Vec2 kEyeOffset{0.0f, -4.0f};
    static constexpr Vec2 kPortCannon{-73.0f, 40.0f};
    static constexpr Vec2 kStarboardCannon{73.0f, 40.0f};
    static constexpr float kHalfWidth = 100.0f;  // half the hull's width, for keeping it on screen
    static constexpr float kEntryY = -90.0f;
    static constexpr float kStationY = 200.0f;  // clear of the boss bar, which the UI scale moves down
    static constexpr float kEntrySpeed = 75.0f;
    static constexpr float kTransitionSeconds = 1.6f;
    static constexpr float kDyingSeconds = 2.4f;
    static constexpr int kPhases = 3;

    Vec2 pos{kFieldWidth * 0.5f, kEntryY};
    float hp = 1.0f;
    float max_hp = 1.0f;
    int phase = 0;  // 0, 1, 2
    State state = State::Entering;
    float state_time = 0.0f;  // seconds in the current state
    float fight_time = 0.0f;  // seconds fighting in the current phase
    float hit_flash = 0.0f;
    // Attack timers; their meaning depends on the phase.
    float timer_a = 0.0f;
    float timer_b = 0.0f;
    float timer_c = 0.0f;
    float spiral_angle = 0.0f;
    float explosion_timer = 0.0f;
    int burst_left = 0;     // shots left in a cannon burst (phase 3)
    bool port_next = true;  // which cannon fires the next aimed fan (phase 1)
    float fire_scale = 1.0f;  // multiplier on attack intervals, lower each time round
    float shot_speed = 1.0f;
    int loop = 0;  // bosses beaten before this one

    [[nodiscard]] bool vulnerable() const { return state == State::Fighting; }
    /// On screen and solid: stops shots and is struck by the Rail Lance and bombs (which only
    /// do damage while it is vulnerable).
    [[nodiscard]] bool targetable() const { return state != State::Dying && pos.y > 0.0f; }
    [[nodiscard]] float hp_fraction() const { return max_hp > 0.0f ? hp / max_hp : 0.0f; }
    /// Hit points at which the current phase ends (0 in the last phase).
    [[nodiscard]] float phase_floor() const {
        return phase >= kPhases - 1 ? 0.0f
                                    : max_hp * static_cast<float>(kPhases - 1 - phase) / static_cast<float>(kPhases);
    }
    [[nodiscard]] bool overlaps(Vec2 p, float r) const {
        for (const auto& c : kHitboxes) {
            const Vec2 d = p - (pos + c.offset);
            const float rr = r + c.radius;
            if (d.x * d.x + d.y * d.y < rr * rr) {
                return true;
            }
        }
        return false;
    }
};

}  // namespace shooter
