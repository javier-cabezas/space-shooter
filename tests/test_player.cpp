#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/world.hpp"

using namespace shooter;

TEST_CASE("parse_hull accepts any case") {
    CHECK(parse_hull("lance") == Hull::Lance);
    CHECK(parse_hull("AEGIS") == Hull::Aegis);
    CHECK(parse_hull("Wisp") == Hull::Wisp);
    CHECK_FALSE(parse_hull("x-wing"));
}

TEST_CASE("hull stats follow the design table") {
    CHECK(hull_spec(Hull::Lance).speed > hull_spec(Hull::Wisp).speed);
    CHECK(hull_spec(Hull::Wisp).speed > hull_spec(Hull::Aegis).speed);
    CHECK(hull_spec(Hull::Aegis).armour == 5);
    CHECK(hull_spec(Hull::Lance).hitbox_radius < hull_spec(Hull::Aegis).hitbox_radius);
}

TEST_CASE("player accelerates toward the stick and stays in bounds") {
    World world(Hull::Lance, 1);
    const Vec2 start = world.player().position();
    PlayerInput right;
    right.move = {1.0f, 0.0f};
    for (int i = 0; i < 12; ++i) {
        world.tick(right);
    }
    CHECK(world.player().position().x > start.x);
    CHECK(world.player().bank() > 0.3f);
    for (int i = 0; i < 1200; ++i) {
        world.tick(right);
    }
    const Rect b = World::play_bounds();
    CHECK(world.player().position().x == Catch::Approx(b.x + b.w));
    CHECK(world.player().velocity().x == 0.0f);
}

TEST_CASE("faster hulls cover more ground") {
    auto distance = [](Hull h) {
        World w(h, 1);
        PlayerInput up;
        up.move = {0.0f, -1.0f};
        const float y0 = w.player().position().y;
        for (int i = 0; i < 30; ++i) {
            w.tick(up);
        }
        return y0 - w.player().position().y;
    };
    CHECK(distance(Hull::Lance) > distance(Hull::Wisp));
    CHECK(distance(Hull::Wisp) > distance(Hull::Aegis));
}

TEST_CASE("thrust power-ups raise top speed, capped at 3") {
    Player p(Hull::Aegis, {});
    const float base = p.max_speed();
    for (int i = 0; i < 5; ++i) {
        p.add_thrust_level();
    }
    CHECK(p.thrust_level() == 3);
    CHECK(p.max_speed() == Catch::Approx(base * 1.36f));
}
