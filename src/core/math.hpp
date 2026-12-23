#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace shooter {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float k) const { return {x * k, y * k}; }
    constexpr Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    constexpr Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }
    constexpr Vec2& operator*=(float k) { x *= k; y *= k; return *this; }
    constexpr bool operator==(const Vec2&) const = default;

    [[nodiscard]] float length() const { return std::hypot(x, y); }

    [[nodiscard]] Vec2 normalized() const {
        const float len = length();
        return len > 0.0f ? Vec2{x / len, y / len} : Vec2{};
    }

    /// Scales the vector down so its length is at most `max_len`.
    [[nodiscard]] Vec2 clamped(float max_len) const {
        if (!(max_len > 0.0f)) {
            return {};
        }
        const float len = length();
        return len > max_len && len > 0.0f ? *this * (max_len / len) : *this;
    }
};

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

[[nodiscard]] constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }

[[nodiscard]] constexpr Vec2 clamp_to(Vec2 p, const Rect& r) {
    return {std::clamp(p.x, r.x, r.x + r.w), std::clamp(p.y, r.y, r.y + r.h)};
}

/// `v` turned clockwise on screen by `radians`. A ship's own frame has its nose along -y, so this
/// takes a point given for a ship pointing up to where it is once the ship has turned.
[[nodiscard]] inline Vec2 rotated(Vec2 v, float radians) {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}

inline constexpr float kDegToRad = std::numbers::pi_v<float> / 180.0f;

/// The velocity of something going at `speed` along a heading of `radians`: see heading_of().
[[nodiscard]] inline Vec2 from_angle(float radians, float speed) {
    return {std::sin(radians) * speed, -std::cos(radians) * speed};
}

/// The heading of `v`: 0 is up, and it grows clockwise, in (-pi, pi].
[[nodiscard]] inline float heading_of(Vec2 v) { return std::atan2(v.x, -v.y); }

/// Turns heading `from` the short way towards `to`, by at most `max_step` (all in radians).
[[nodiscard]] inline float turn_towards(float from, float to, float max_step) {
    constexpr float kPi = std::numbers::pi_v<float>;
    float diff = to - from;
    while (diff > kPi) { diff -= 2.0f * kPi; }
    while (diff < -kPi) { diff += 2.0f * kPi; }
    return from + std::clamp(diff, -max_step, max_step);
}

/// How far it is from `from`, a point in `r`, to the edge of `r` going along the unit vector `dir`.
[[nodiscard]] inline float distance_to_edge(Vec2 from, Vec2 dir, const Rect& r) {
    auto axis = [&](float at, float step, float low, float size) {
        if (std::abs(step) < 1e-4f) {
            return r.w + r.h;  // never leaves this way
        }
        return std::max((step > 0.0f ? low + size - at : low - at) / step, 0.0f);
    };
    return std::min(axis(from.x, dir.x, r.x, r.w), axis(from.y, dir.y, r.y, r.h));
}

/// Wraps `v` into [0, period).
[[nodiscard]] inline float wrap(float v, float period) {
    float m = std::fmod(v, period);
    if (m < 0.0f) {
        m += period;  // can round up to exactly `period` for tiny negative v
    }
    return m >= period ? 0.0f : m + 0.0f;  // + 0.0f turns -0 into +0
}

/// A stick reading with a round dead zone, rescaled so output starts from zero at the zone's
/// edge and full tilt still reaches 1 (a square per-axis zone snaps diagonals to the axes).
[[nodiscard]] inline Vec2 apply_round_dead_zone(Vec2 raw, float dead_zone) {
    const float len = raw.length();
    if (dead_zone >= 1.0f || len <= dead_zone || len <= 0.0f) {
        return {};
    }
    const float scaled = std::min((len - dead_zone) / (1.0f - dead_zone), 1.0f);
    return raw * (scaled / len);
}

/// Spots flicks of an analog stick: a push from near the centre out towards the rim. Each push
/// counts once, and the stick must come back near the centre before the next one does.
class StickFlick {
public:
    static constexpr float kPush = 0.7f;
    static constexpr float kRest = 0.35f;

    /// Feeds the stick's position (after its dead zone). Returns the flick's direction, the
    /// nearest of left, right, up and down as a unit vector, or zero when there is none.
    Vec2 update(Vec2 stick) {
        const float len = stick.length();
        if (len <= kRest) {
            ready_ = true;
        }
        if (!ready_ || len < kPush) {
            return {};
        }
        ready_ = false;
        if (std::abs(stick.x) >= std::abs(stick.y)) {
            return {stick.x < 0.0f ? -1.0f : 1.0f, 0.0f};
        }
        return {0.0f, stick.y < 0.0f ? -1.0f : 1.0f};
    }

    /// Starts over from `stick`: one already pushed out isn't a fresh flick.
    void reset(Vec2 stick = {}) { ready_ = stick.length() <= kRest; }

private:
    bool ready_ = true;
};

}  // namespace shooter
