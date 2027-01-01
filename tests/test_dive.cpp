// The ship's dive and what is under the field, which are only there where World::set_dives asks for them.

#include <algorithm>
#include <cmath>

#include <catch2/catch_test_macros.hpp>

#include "game/mission.hpp"
#include "game/world.hpp"

using namespace shooter;

namespace {

World field(bool dives) {
    World w(Hull::Lance, 11);
    w.set_auto_restart(false);
    w.set_spawning(false);
    w.set_dives(dives);
    w.player().respawn({300.0f, 700.0f});
    return w;
}

void run(World& w, float seconds, const PlayerInput& input = {}) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        w.background().asteroids().clear();
        w.tick(input);
    }
}

PlayerInput diving(bool fire = false) {
    PlayerInput in;
    in.dive = true;
    in.fire = fire;
    return in;
}

/// An enemy shot right on the ship.
void shoot_at_ship(World& w) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.pos = w.player().position();
    b.vel = {0.0f, 400.0f};
    b.radius = 5.0f;
    w.add_bullet(b);
}

}  // namespace

TEST_CASE("Without dives the button does nothing, and nothing comes under the field", "[dive]") {
    World w = field(false);
    run(w, 1.0f, diving());
    CHECK(w.dive().depth == 0.0f);
    for (int i = 0; i < 6; ++i) {
        w.spawn_formation(Formation::DroneColumn, 300.0f, EnemyVariant::Standard, false);
    }
    for (const Enemy& e : w.enemies()) {
        CHECK(e.depth == 0.0f);
    }
}

TEST_CASE("A dive goes under what is shot at the ship", "[dive]") {
    World w = field(true);
    run(w, Player::kSpawnInvulnerability + 0.1f);
    const int hp = w.player().hp();
    run(w, 0.3f, diving());
    REQUIRE(w.dive().below());
    shoot_at_ship(w);
    run(w, 0.05f, diving());
    CHECK(w.player().hp() == hp);
    run(w, 0.5f);
    REQUIRE_FALSE(w.dive().below());
    shoot_at_ship(w);
    run(w, 0.05f);
    CHECK(w.player().hp() < hp);
}

TEST_CASE("Its air runs out, and the button has to be let go before the next dive", "[dive]") {
    World w = field(true);
    run(w, ShipDive::kAirSeconds + 0.3f, diving());
    CHECK_FALSE(w.dive().below());
    run(w, ShipDive::kRefillSeconds, diving());
    CHECK_FALSE(w.dive().below());
    run(w, 0.05f);
    run(w, 0.3f, diving());
    CHECK(w.dive().below());
}

TEST_CASE("Shots stay on the level that they are fired on", "[dive]") {
    World w = field(true);
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 400.0f});
    Enemy& e = w.enemies().front();
    e.vel = {};
    e.depth = 1.0f;
    PlayerInput fire;
    fire.fire = true;
    run(w, 1.0f, fire);
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies().front().hp == w.enemies().front().max_hp);
    run(w, 1.5f);
    run(w, 1.0f, diving(true));
    CHECK((w.enemies().empty() || w.enemies().front().hp < w.enemies().front().max_hp));

    w.enemies().clear();
    run(w, 3.0f);
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 400.0f});
    w.enemies().front().vel = {};
    run(w, 0.3f, diving());
    run(w, 0.8f, diving(true));
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies().front().hp == w.enemies().front().max_hp);
}

TEST_CASE("What gets past under the field comes up behind the ship", "[dive]") {
    World w = field(true);
    w.spawn_enemy(EnemyKind::Drone, {100.0f, kSurfaceY - 10.0f});
    w.enemies().front().depth = 1.0f;
    CHECK_FALSE(w.enemies().front().targetable());
    run(w, kSurfaceSeconds + 0.3f);
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies().front().depth == 0.0f);
    CHECK(w.enemies().front().targetable());
}

TEST_CASE("Every other lot of Wren's targets hangs low, and a dive hits them", "[dive]") {
    World w(Hull::Lance, 11);
    w.set_auto_restart(false);
    w.set_dives(true);
    w.begin_mission(*find_mission("tryouts"));
    for (int i = 0; i < 120 * 30 && std::ranges::none_of(w.mission()->targets, [](const Target& t) { return t.low && t.on_screen(); }); ++i) {
        w.player().make_invulnerable(0.05f);
        w.tick({});
    }
    const auto low = std::ranges::find_if(w.mission()->targets, [](const Target& t) { return t.low && t.on_screen(); });
    REQUIRE(low != w.mission()->targets.end());
    const int hit = w.mission()->targets_hit;
    for (const bool deep : {false, true}) {
        Bullet b;
        b.pos = std::ranges::find_if(w.mission()->targets, [](const Target& t) { return t.low && t.on_screen(); })->pos;
        b.low = deep;
        w.add_bullet(b);
        w.tick({});
        CHECK(w.mission()->targets_hit == hit + (deep ? 1 : 0));
    }
}
