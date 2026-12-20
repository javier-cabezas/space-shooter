#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/demo_pilot.hpp"
#include "game/world.hpp"

using namespace shooter;

namespace {

World quiet_world(Hull hull = Hull::Lance) {
    World w(hull, 1);
    w.set_spawning(false);
    return w;
}

void run(World& w, int ticks, const PlayerInput& in = {}) {
    for (int i = 0; i < ticks; ++i) {
        w.tick(in);
    }
}

PlayerInput firing() {
    PlayerInput in;
    in.fire = true;
    return in;
}

}  // namespace

TEST_CASE("circles_overlap") {
    CHECK(circles_overlap({0, 0}, 5, {9, 0}, 5));
    CHECK_FALSE(circles_overlap({0, 0}, 5, {10, 0}, 5));
}

TEST_CASE("each hull fires its own primary pattern at its own rate") {
    for (const auto& spec : kHulls) {
        World w = quiet_world(spec.hull);
        const PrimaryWeapon& weapon = primary_weapon(spec.hull);
        w.tick(firing());
        REQUIRE(static_cast<int>(w.bullets().size()) == weapon.shots);
        for (const auto& b : w.bullets()) {
            CHECK(b.from_player());
            CHECK(b.vel.y < 0.0f);
            CHECK(b.kind == weapon.kind);
        }
        // One second of held fire gives about 1 / cooldown volleys.
        World w2 = quiet_world(spec.hull);
        int volleys = 0;
        std::size_t last = 0;
        for (int i = 0; i < 120; ++i) {
            w2.tick(firing());
            if (w2.bullets().size() > last) {
                ++volleys;
            }
            last = w2.bullets().size();
        }
        CHECK(volleys == Catch::Approx(1.0f / weapon.cooldown).margin(1.5));
    }
}

TEST_CASE("no fire button, no bullets") {
    World w = quiet_world();
    run(w, 60);
    CHECK(w.bullets().empty());
}

TEST_CASE("shooting an enemy down awards its score and leaves an explosion") {
    World w = quiet_world();
    const Vec2 p = w.player().position();
    w.spawn_enemy(EnemyKind::Drone, {p.x, p.y - 200.0f});
    bool exploded = false;
    for (int i = 0; i < 240 && w.score() == 0; ++i) {
        w.tick(firing());
        exploded = exploded || !w.explosions().empty();
    }
    CHECK(w.score() == static_cast<std::uint64_t>(enemy_spec(EnemyKind::Drone).score));
    CHECK(w.enemies().empty());
    w.tick({});
    CHECK((exploded || !w.explosions().empty()));
}

TEST_CASE("tanks take many hits") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Tank, {240.0f, 300.0f});
    Bullet b;
    b.kind = BulletKind::Laser;
    b.radius = 3.0f;
    b.damage = 1.0f;
    for (int i = 0; i < 29; ++i) {
        b.pos = {240.0f, 300.0f};
        w.add_bullet(b);
        w.tick({});
    }
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies().front().hp == Catch::Approx(1.0f));
    b.pos = {240.0f, 300.0f};
    w.add_bullet(b);
    w.tick({});
    CHECK(w.enemies().empty());
    CHECK(w.score() == 800);
}

TEST_CASE("enemy shots damage the player, then grant invulnerability") {
    World w = quiet_world(Hull::Aegis);
    const int full = w.player().hp();
    REQUIRE(full == 7);
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = w.player().position();
    w.add_bullet(b);
    w.tick({});
    CHECK(w.player().hp() == full - 1);
    CHECK(w.player().invulnerable());
    // During invulnerability enemy shots pass straight through.
    b.pos = w.player().position();
    w.add_bullet(b);
    w.tick({});
    CHECK(w.player().hp() == full - 1);
    CHECK(w.bullets().size() == 1);
}

TEST_CASE("losing all hull points costs a life and respawns the ship") {
    World w = quiet_world(Hull::Lance);
    const int hp = w.player().hp();
    for (int i = 0; i < hp; ++i) {
        Bullet b;
        b.kind = BulletKind::EnemyOrb;
        b.radius = 5.0f;
        b.pos = w.player().position();
        w.add_bullet(b);
        w.tick({});
        if (i + 1 < hp) {
            run(w, static_cast<int>(Player::kHitInvulnerability * 120.0f) + 2);
        }
    }
    CHECK(w.lives() == World::kStartLives - 1);
    CHECK_FALSE(w.player().alive());
    run(w, static_cast<int>(World::kRespawnDelay * 120.0f) + 2);
    CHECK(w.player().alive());
    CHECK(w.player().hp() == w.player().max_hp());
    CHECK(w.player().invulnerable());
}

TEST_CASE("running out of lives ends the run, then a new run starts") {
    World w = quiet_world(Hull::Lance);
    w.spawn_enemy(EnemyKind::Drone, {100.0f, 100.0f});
    for (int life = 0; life < World::kStartLives; ++life) {
        while (w.player().alive()) {
            Bullet b;
            b.kind = BulletKind::EnemyOrb;
            b.radius = 5.0f;
            b.pos = w.player().position();
            w.add_bullet(b);
            run(w, 200);
        }
        if (!w.game_over()) {
            run(w, static_cast<int>(World::kRespawnDelay * 120.0f) + 2);
        }
    }
    CHECK(w.game_over());
    run(w, static_cast<int>(World::kGameOverDelay * 120.0f) + 2);
    CHECK_FALSE(w.game_over());
    CHECK(w.lives() == World::kStartLives);
    CHECK(w.score() == 0);
    CHECK(w.player().alive());
}

TEST_CASE("ramming an enemy hurts both") {
    World w = quiet_world(Hull::Aegis);
    w.spawn_enemy(EnemyKind::Drone, w.player().position());
    w.tick({});
    CHECK(w.player().hp() == w.player().max_hp() - 2);
    CHECK(w.enemies().empty());  // a drone has 3 hp, ramming does 10
}

TEST_CASE("asteroids can be shot down for points") {
    World w = quiet_world();
    auto& rocks = w.background().asteroids();
    rocks.clear();
    BackgroundSim::Asteroid a;
    a.pos = {240.0f, 200.0f};
    a.hp = 2.0f;
    rocks.push_back(a);
    Bullet b;
    b.kind = BulletKind::Laser;
    b.radius = 3.0f;
    b.damage = 1.0f;
    for (int i = 0; i < 2; ++i) {
        b.pos = rocks.empty() ? Vec2{240.0f, 200.0f} : rocks.front().pos;
        w.add_bullet(b);
        w.tick({});
    }
    CHECK(w.score() == 50);
}

TEST_CASE("wisp bolts home in on enemies") {
    World w = quiet_world(Hull::Wisp);
    const Vec2 p = w.player().position();
    w.spawn_enemy(EnemyKind::Tank, {p.x + 150.0f, p.y - 300.0f});
    w.tick(firing());
    run(w, 30);
    bool steering = false;
    for (const auto& b : w.bullets()) {
        steering = steering || b.vel.x > 50.0f;
    }
    CHECK(steering);
}

TEST_CASE("the spawner keeps enemies coming and is deterministic") {
    World a(Hull::Lance, 99);
    World b(Hull::Lance, 99);
    std::size_t peak = 0;
    for (int i = 0; i < 120 * 60; ++i) {
        a.tick(demo_input(a));
        b.tick(demo_input(b));
        peak = std::max(peak, a.enemies().size());
    }
    CHECK(peak >= 5);
    CHECK(a.score() == b.score());
    CHECK(a.enemies().size() == b.enemies().size());
    CHECK(a.score() > 0);  // the demo pilot shoots things down
}
