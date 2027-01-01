#pragma once

namespace shooter {

// A second level under the field, tried out in the Godot version (docs/design/DEPTH.md). It is off unless
// World::set_dives turns it on, and without it nothing below happens.

/// The ship's dive: held down it goes under the field, where nothing of the field can hit it and it can hit nothing of
/// the field, only what is down there with it. Its air runs out in a moment and comes back more slowly.
struct ShipDive {
    static constexpr float kAirSeconds = 1.3f;      // that it can stay down
    static constexpr float kRefillSeconds = 2.6f;   // from nothing to all of its air
    static constexpr float kSinkSeconds = 0.16f;    // from the field to the bottom, and back
    static constexpr float kAirToDive = 0.3f;       // it takes at least this much to go down

    float depth = 0.0f;  // 0 on the field, 1 at the bottom
    float air = 1.0f;
    bool down = false;
    bool spent = false;  // it ran out: the button has to be let go first

    [[nodiscard]] bool below() const { return depth > 0.5f; }
    void update(bool held, float dt) {
        spent = spent && held;
        down = held && !spent && (down ? air > 0.0f : air >= kAirToDive);
        spent = spent || (held && !down && air <= 0.0f);
        air += down ? -dt / kAirSeconds : dt / kRefillSeconds;
        air = air < 0.0f ? 0.0f : air > 1.0f ? 1.0f : air;
        depth += (down ? dt : -dt) / kSinkSeconds;
        depth = depth < 0.0f ? 0.0f : depth > 1.0f ? 1.0f : depth;
    }
};

/// Machines that come in under the field rise to it behind the ship, if they get that far.
inline constexpr float kSurfaceY = 560.0f;
inline constexpr float kSurfaceSeconds = 0.9f;

}  // namespace shooter
