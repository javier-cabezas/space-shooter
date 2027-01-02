#pragma once

// What flight.cpp and missions.cpp draw with.

#include <cmath>
#include <cstdint>
#include <numbers>

#include "flight.hpp"

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kUnit = 0.1f;  // of Godot's in one of the game's
inline constexpr Tint kGood{0.47f, 0.86f, 0.59f};
inline constexpr Tint kWarn{1.0f, 0.75f, 0.35f};
inline constexpr Tint kBad{0.94f, 0.31f, 0.27f};

inline shooter::Vec2 both(float k) { return {k, k}; }

/// A model's colour as the game darkens its pictures, for the light that Godot works in.
inline Tint shade(float k) {
    const float light = std::pow(k, 2.2f);
    return {light, light, light};
}

/// A number from 0 to 1 that is always the same for the same one.
inline float scatter(std::uint32_t n) {
    n = (n ^ (n >> 15U)) * 2246822519U;
    n = (n ^ (n >> 13U)) * 3266489917U;
    return static_cast<float>((n ^ (n >> 16U)) >> 8U) / 16777216.0f;
}
