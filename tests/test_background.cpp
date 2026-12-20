#include <catch2/catch_test_macros.hpp>

#include "game/background.hpp"

using namespace shooter;

TEST_CASE("background is deterministic for a seed") {
    BackgroundSim a(7);
    BackgroundSim b(7);
    for (int i = 0; i < 120 * 60; ++i) {
        a.update(1.0f / 120.0f);
        b.update(1.0f / 120.0f);
    }
    CHECK(a.comets().size() == b.comets().size());
    CHECK(a.asteroids().size() == b.asteroids().size());
    CHECK(a.scroll(2) == b.scroll(2));
}

TEST_CASE("background spawns and retires animated elements") {
    BackgroundSim bg(3);
    bool saw_comet = false;
    bool saw_nova = false;
    bool saw_asteroid = false;
    for (int i = 0; i < 120 * 90; ++i) {
        bg.update(1.0f / 120.0f);
        saw_comet = saw_comet || !bg.comets().empty();
        saw_nova = saw_nova || !bg.supernovae().empty();
        saw_asteroid = saw_asteroid || !bg.asteroids().empty();
        CHECK(bg.comets().size() < 20);
        CHECK(bg.asteroids().size() < 40);
    }
    CHECK(saw_comet);
    CHECK(saw_nova);
    CHECK(saw_asteroid);
    for (int layer = 0; layer < 3; ++layer) {
        CHECK(bg.scroll(layer) >= 0.0f);
        CHECK(bg.scroll(layer) < 2.0f * BackgroundSim::kHeight);
    }
}

TEST_CASE("planets drift down and cycle through every kind") {
    BackgroundSim bg(1);
    const float travel = BackgroundSim::kHeight + 2.0f * BackgroundSim::kPlanetMargin;
    const auto ticks_per_planet = static_cast<int>(travel / BackgroundSim::kPlanetSpeed * 120.0f) + 120;
    int previous = bg.planet();
    for (int k = 1; k <= BackgroundSim::kPlanetCount; ++k) {
        for (int i = 0; i < ticks_per_planet; ++i) {
            bg.update(1.0f / 120.0f);
        }
        CHECK(bg.planet() == (previous + 1) % BackgroundSim::kPlanetCount);
        previous = bg.planet();
    }
}

TEST_CASE("set_planet wraps negative and large indices") {
    BackgroundSim bg(1);
    bg.set_planet(-1);
    CHECK(bg.planet() == BackgroundSim::kPlanetCount - 1);
    bg.set_planet(BackgroundSim::kPlanetCount + 2);
    CHECK(bg.planet() == 2);
}
