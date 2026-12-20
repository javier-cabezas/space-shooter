#pragma once

#include <cmath>
#include <cstdint>

namespace shooter {

/// Small deterministic PCG32 generator: same seed, same game.
class Rng {
public:
    constexpr explicit Rng(std::uint64_t seed = 0x853c49e6748fea9bULL) { reseed(seed); }

    constexpr void reseed(std::uint64_t seed) {
        state_ = 0;
        next_u32();
        state_ += seed;
        next_u32();
    }

    constexpr std::uint32_t next_u32() {
        const std::uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + inc_;
        const auto xorshifted = static_cast<std::uint32_t>(((old >> 18U) ^ old) >> 27U);
        const auto rot = static_cast<std::uint32_t>(old >> 59U);
        return (xorshifted >> rot) | (xorshifted << ((32U - rot) & 31U));
    }

    /// Uniform float in [0, 1).
    constexpr float unit() { return static_cast<float>(next_u32() >> 8) * (1.0f / 16777216.0f); }

    /// Uniform float in [lo, hi).
    float range(float lo, float hi) {
        const float v = lo + (hi - lo) * unit();
        return v < hi ? v : std::nextafter(hi, lo);  // rounding can otherwise reach hi
    }

private:
    std::uint64_t state_ = 0;
    std::uint64_t inc_ = 1442695040888963407ULL;
};

}  // namespace shooter
