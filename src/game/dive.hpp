#pragma once

namespace shooter {

// A second level under the field, tried out in the Godot version (docs/design/DEPTH.md). It is off unless
// World::set_dives turns it on, and without it nothing below happens.

/// The ship's dive: held down it goes under the field, where nothing of the field can hit it and it can hit nothing of
/// the field, only what is down there with it. Its air runs out in a moment and comes back more slowly.
struct ShipDive {
    static constexpr float kAirSeconds = 1.3f;      // that it can stay down
    static constexpr float kRefillSeconds = 2.6f;   // from nothing to all of its air
    static constexpr float kLeastSeconds = 0.35f;   // that a tap of the button goes down for
    static constexpr float kSwing = 10.0f;          // how fast it goes down and up: half of the way in 0.17 s, nearly all in 0.45 s
    static constexpr float kUnder = 0.25f;          // from this depth on it is under the field
    static constexpr float kAirToDive = 0.3f;       // it takes at least this much to go down

    float depth = 0.0f;  // 0 on the field, 1 at the bottom
    float air = 1.0f;
    float speed = 0.0f;  // of the depth, in all of it a second: it gathers way and loses it again
    float since = 0.0f;  // the button went down, in seconds
    bool down = false;
    bool spent = false;  // it ran out: the button has to be let go first

    [[nodiscard]] bool below() const { return depth > kUnder; }
    void update(bool held, float dt) {
        spent = spent && held;
        since = down ? since + dt : 0.0f;
        down = down ? air > 0.0f && (held || since < kLeastSeconds) : held && !spent && air >= kAirToDive;
        spent = spent || (held && !down && air <= 0.0f);
        air += down ? -dt / kAirSeconds : dt / kRefillSeconds;
        air = air < 0.0f ? 0.0f : air > 1.0f ? 1.0f : air;
        // A spring without any bounce.
        const float to = down ? 1.0f : 0.0f;
        speed += (kSwing * kSwing * (to - depth) - 2.0f * kSwing * speed) * dt;
        depth += speed * dt;
        const float off = depth - to;
        if (off < 0.002f && off > -0.002f && speed < 0.05f && speed > -0.05f) {
            depth = to;
            speed = 0.0f;
        }
    }
};

/// Machines that come in under the field rise to it behind the ship, if they get that far.
inline constexpr float kSurfaceY = 560.0f;
inline constexpr float kSurfaceSeconds = 0.9f;

}  // namespace shooter
