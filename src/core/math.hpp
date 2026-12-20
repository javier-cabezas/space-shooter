#pragma once

#include <algorithm>
#include <cmath>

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

}  // namespace shooter
