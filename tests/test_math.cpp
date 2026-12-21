#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "core/math.hpp"
#include "core/rng.hpp"
#include "core/window_fit.hpp"

using namespace shooter;
using Catch::Approx;

TEST_CASE("Vec2 clamped keeps direction and caps length") {
    const Vec2 v = Vec2{3.0f, 4.0f}.clamped(1.0f);
    CHECK(v.length() == Approx(1.0f));
    CHECK(v.x == Approx(0.6f));
    CHECK(Vec2{0.3f, 0.4f}.clamped(1.0f) == Vec2{0.3f, 0.4f});
    CHECK(Vec2{}.normalized() == Vec2{});
}

TEST_CASE("wrap maps into [0, period)") {
    CHECK(wrap(725.0f, 720.0f) == Approx(5.0f));
    CHECK(wrap(-5.0f, 720.0f) == Approx(715.0f));
    CHECK(wrap(0.0f, 720.0f) == 0.0f);
}

TEST_CASE("clamp_to keeps points inside a rect") {
    const Rect r{10.0f, 20.0f, 100.0f, 50.0f};
    CHECK(clamp_to({0.0f, 100.0f}, r) == Vec2{10.0f, 70.0f});
    CHECK(clamp_to({50.0f, 30.0f}, r) == Vec2{50.0f, 30.0f});
}

TEST_CASE("Rng is deterministic and in range") {
    Rng a(42);
    Rng b(42);
    for (int i = 0; i < 1000; ++i) {
        const float x = a.range(-2.0f, 3.0f);
        CHECK(x == b.range(-2.0f, 3.0f));
        CHECK(x >= -2.0f);
        CHECK(x < 3.0f);
    }
    Rng c(43);
    CHECK(Rng(42).next_u32() != c.next_u32());
}

TEST_CASE("wrap never returns the period or negative zero") {
    CHECK(wrap(-1e-9f, 720.0f) < 720.0f);
    CHECK(wrap(-1e-9f, 720.0f) >= 0.0f);
    CHECK_FALSE(std::signbit(wrap(-0.0f, 720.0f)));
}

TEST_CASE("clamped with a non-positive length gives zero") {
    CHECK(Vec2{1.0f, 1.0f}.clamped(-1.0f) == Vec2{});
    CHECK(Vec2{1.0f, 1.0f}.clamped(0.0f) == Vec2{});
}

TEST_CASE("a stick flick counts once per push and gives the nearest direction") {
    StickFlick flick;
    const auto is = [](Vec2 got, float x, float y) { return got.x == x && got.y == y; };
    CHECK(is(flick.update({}), 0.0f, 0.0f));
    CHECK(is(flick.update({-0.5f, 0.0f}), 0.0f, 0.0f));  // on its way out
    CHECK(is(flick.update({-0.9f, 0.3f}), -1.0f, 0.0f));
    CHECK(is(flick.update({-1.0f, 0.0f}), 0.0f, 0.0f));  // held: no second flick
    CHECK(is(flick.update({-0.5f, 0.0f}), 0.0f, 0.0f));
    CHECK(is(flick.update({-1.0f, 0.0f}), 0.0f, 0.0f));  // never came back to the centre
    CHECK(is(flick.update({0.1f, 0.0f}), 0.0f, 0.0f));
    CHECK(is(flick.update({0.2f, 0.95f}), 0.0f, 1.0f));

    flick.reset({1.0f, 0.0f});  // already pushed out when the pad takes over
    CHECK(is(flick.update({1.0f, 0.0f}), 0.0f, 0.0f));
    CHECK(is(flick.update({}), 0.0f, 0.0f));
    CHECK(is(flick.update({0.0f, -1.0f}), 0.0f, -1.0f));
}

TEST_CASE("round stick dead zone: zero inside, rescaled outside, capped at full tilt") {
    constexpr float dz = 0.2f;
    CHECK(apply_round_dead_zone({0.1f, 0.1f}, dz).length() == 0.0f);
    CHECK(apply_round_dead_zone({0.0f, 0.0f}, dz).length() == 0.0f);
    CHECK(apply_round_dead_zone({1.0f, 0.0f}, 1.0f).length() == 0.0f);  // a zone of 1 or more: nothing gets out
    // Just past the edge starts near zero, not at 0.2.
    CHECK(apply_round_dead_zone({0.21f, 0.0f}, dz).x == Approx(0.0125f).margin(1e-4));
    // Full tilt reaches 1, and a corner reading (length above 1) is capped, keeping its direction.
    CHECK(apply_round_dead_zone({1.0f, 0.0f}, dz).x == Approx(1.0f));
    const Vec2 corner = apply_round_dead_zone({1.0f, -1.0f}, dz);
    CHECK(corner.length() == Approx(1.0f));
    CHECK(corner.x == Approx(-corner.y));
    // A diagonal just outside the zone keeps both axes (a square zone would drop one).
    const Vec2 diag = apply_round_dead_zone({0.15f, 0.15f}, dz);
    CHECK(diag.x > 0.0f);
    CHECK(diag.y > 0.0f);
}

TEST_CASE("the window fits the display at any size and density") {
    constexpr float kW = 600.0f;
    constexpr float kH = 900.0f;
    auto fits = [&](float uw, float uh) {
        const float s = window_fit_scale(uw, uh, kW, kH);
        CHECK(kW * s <= uw);
        CHECK(kH * s <= uh);
        return s;
    };
    CHECK(fits(1920.0f, 1032.0f) == Approx(0.85f * 1032.0f / 900.0f));  // 1080p with a taskbar
    CHECK(fits(1366.0f, 728.0f) == Approx(0.85f * 728.0f / 900.0f));    // small laptop
    CHECK(fits(3840.0f, 2112.0f) == Approx(0.85f * 2112.0f / 900.0f));  // 4K in pixels
    const float big = fits(5120.0f, 2800.0f);                           // 5K in pixels: no 2x cap
    CHECK(big == Approx(0.85f * 2800.0f / 900.0f));
    CHECK(big > 2.0f);
    CHECK(fits(1080.0f, 1880.0f) == Approx(0.85f * 1080.0f / 600.0f));  // portrait: width limits it
    CHECK(fits(3440.0f, 1400.0f) == Approx(0.85f * 1400.0f / 900.0f));  // ultrawide
    CHECK(fits(160.0f, 240.0f) == Approx(0.25f));                       // tiny: at least 0.25 if it fits
    CHECK(fits(120.0f, 160.0f) == Approx(160.0f / 900.0f));             // tinier still: never bigger than usable
    CHECK(window_fit_scale(0.0f, 0.0f, kW, kH) == 1.0f);                // unknown display
    CHECK(window_fit_scale(-5.0f, 900.0f, kW, kH) == 1.0f);
}
