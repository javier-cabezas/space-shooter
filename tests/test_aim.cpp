#include <algorithm>
#include <cmath>
#include <numbers>
#include <cstddef>
#include <cstdint>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/mouse_aim.hpp"
#include "game/demo_pilot.hpp"
#include "game/mission.hpp"
#include "game/world.hpp"

using namespace shooter;
using Catch::Approx;

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr Vec2 kMiddle{300.0f, 450.0f};

/// A world with nothing in it and the ship in the middle of the field, facing up.
World quiet_world(Hull hull) {
    World w(hull, 1);
    w.set_spawning(false);
    w.background().asteroids().clear();
    w.player().teleport(kMiddle, World::play_bounds());
    return w;
}

void run(World& w, int ticks, const PlayerInput& in = {}) {
    for (int i = 0; i < ticks; ++i) {
        w.tick(in);
        w.background().asteroids().clear();
    }
}

PlayerInput aim_stick(Vec2 aim) {
    PlayerInput in;
    in.aim = aim;
    return in;
}

/// A quiet world whose pilot has every skill at its top rank.
World skilled_world(Hull hull) {
    SkillRanks all{};
    all.fill(kMaxSkillRank);
    World w(hull, 5, 1, stock_outfit(hull), all);
    w.set_spawning(false);
    w.background().asteroids().clear();
    w.player().teleport(kMiddle, World::play_bounds());
    return w;
}

/// The mean direction of the player's shots.
Vec2 volley_direction(const World& w) {
    Vec2 sum;
    for (const Bullet& b : w.bullets()) {
        if (b.from_player()) {
            sum += b.vel.normalized();
        }
    }
    return sum.normalized();
}

void check_direction(Vec2 got, Vec2 want) {
    CHECK(got.x == Approx(want.x).margin(1e-3));
    CHECK(got.y == Approx(want.y).margin(1e-3));
}

}  // namespace

// ---------------------------------------------------------------- headings

TEST_CASE("headings grow clockwise from straight up") {
    CHECK(heading_of({0.0f, -1.0f}) == 0.0f);
    CHECK(heading_of({1.0f, 0.0f}) == Approx(kPi / 2.0f));
    CHECK(heading_of({-1.0f, 0.0f}) == Approx(-kPi / 2.0f));
    CHECK(std::abs(heading_of({0.0f, 1.0f})) == Approx(kPi));
    // Turning the way up to a heading gives that heading.
    for (const float a : {-3.0f, -1.2f, 0.0f, 0.4f, 2.9f}) {
        CHECK(heading_of(rotated({0.0f, -1.0f}, a)) == Approx(a).margin(1e-5));
    }
    CHECK(rotated({3.0f, -7.0f}, 0.0f) == Vec2{3.0f, -7.0f});  // exactly
}

TEST_CASE("turning takes the short way round") {
    CHECK(turn_towards(0.0f, 1.0f, 0.25f) == Approx(0.25f));
    CHECK(turn_towards(0.0f, 0.1f, 0.25f) == Approx(0.1f));
    CHECK(turn_towards(3.0f, -3.0f, 0.1f) == Approx(3.1f));    // on through straight down
    CHECK(turn_towards(-3.0f, 3.0f, 0.1f) == Approx(-3.1f));
}

// ---------------------------------------------------------------- the mouse

TEST_CASE("a clear move or a click makes the mouse aim, a nudge doesn't") {
    MouseAim m;
    m.moved({100.0f, 100.0f}, 1.0, true);
    CHECK_FALSE(m.point());
    m.moved({105.0f, 100.0f}, 1.05, true);  // a nudge
    CHECK_FALSE(m.point());
    for (int i = 1; i <= 10; ++i) {  // nudges with rests between them never add up
        m.moved({105.0f + 8.0f * static_cast<float>(i), 100.0f}, 2.0 * i, true);
    }
    CHECK_FALSE(m.point());
    m.moved({205.0f, 100.0f}, 20.1, true);
    REQUIRE(m.point());
    CHECK(*m.point() == Vec2{205.0f, 100.0f});
    m.moved({206.0f, 100.0f}, 60.0, true);  // from then on every move counts
    CHECK(*m.point() == Vec2{206.0f, 100.0f});

    MouseAim clicked;
    clicked.clicked({40.0f, 50.0f}, 1.0);
    REQUIRE(clicked.point());
    CHECK(*clicked.point() == Vec2{40.0f, 50.0f});
}

TEST_CASE("one quick move of the mouse is enough, however few events it comes in") {
    MouseAim m;
    m.moved({100.0f, 100.0f}, 1.0, true);
    m.moved({160.0f, 100.0f}, 5.0, true);
    CHECK(m.point());
}

TEST_CASE("moves outside a flight, or with a pad in use, don't make the mouse aim") {
    MouseAim m;
    m.moved({100.0f, 100.0f}, 1.0, false);
    m.moved({300.0f, 100.0f}, 1.1, false);
    CHECK_FALSE(m.point());
    m.moved({301.0f, 100.0f}, 1.15, true);  // and what was moved then isn't held over
    CHECK_FALSE(m.point());
}

TEST_CASE("the arrow keys take the aim back only from a mouse lying still") {
    MouseAim m;
    m.clicked({40.0f, 50.0f}, 10.0);
    m.arrow_key(11.0);
    CHECK(m.point());
    m.arrow_key(10.0 + MouseAim::kIdleSeconds);
    CHECK_FALSE(m.point());
    m.moved({44.0f, 50.0f}, 20.0, true);
    CHECK_FALSE(m.point());  // a nudge doesn't bring it back
    m.moved({100.0f, 50.0f}, 20.1, true);
    CHECK(m.point());
}

TEST_CASE("a pointer coming back into the window hasn't been moved across it") {
    MouseAim m;
    m.moved({10.0f, 100.0f}, 1.0, true);
    m.left();
    m.moved({590.0f, 100.0f}, 5.0, true);
    CHECK_FALSE(m.point());
    m.moved({560.0f, 100.0f}, 5.1, true);
    REQUIRE(m.point());
    m.left();  // while it aims, it goes on aiming
    CHECK(m.point());
    m.release();  // but once something else has taken over, coming back in doesn't undo that
    m.moved({10.0f, 100.0f}, 9.0, true);
    CHECK_FALSE(m.point());
}

// ---------------------------------------------------------------- the ship

TEST_CASE("the ship turns to face the aim, and back up when there is none") {
    World w = quiet_world(Hull::Lance);
    CHECK(w.player().facing() == 0.0f);
    w.tick(aim_stick({1.0f, 0.0f}));
    CHECK(w.player().aiming());
    CHECK(w.player().facing() > 0.0f);
    CHECK(w.player().facing() < kPi / 2.0f);  // it takes a moment
    run(w, 30, aim_stick({1.0f, 0.0f}));
    CHECK(w.player().facing() == heading_of({1.0f, 0.0f}));  // and gets there exactly
    CHECK(w.player().position() == kMiddle);                 // aiming doesn't move the ship
    run(w, 30);
    CHECK_FALSE(w.player().aiming());
    CHECK(w.player().facing() == 0.0f);

    // Right round, past straight down, stays within one turn.
    for (int i = 0; i < 400; ++i) {
        const float a = static_cast<float>(i) * 0.05f;
        w.tick(aim_stick(rotated({0.0f, -1.0f}, a)));
        CHECK(std::abs(w.player().facing()) <= kPi);
    }
}

TEST_CASE("moving and aiming don't affect each other") {
    World a = quiet_world(Hull::Lance);
    World b = quiet_world(Hull::Lance);
    PlayerInput move;
    move.move = {-1.0f, 0.4f};
    PlayerInput both = move;
    both.aim = {1.0f, 1.0f};
    run(a, 60, move);
    run(b, 60, both);
    CHECK(a.player().position() == b.player().position());
    CHECK(b.player().facing() == Approx(heading_of({1.0f, 1.0f})));
}

TEST_CASE("the mouse aims at a point, so the ship keeps facing it as it moves") {
    World w = quiet_world(Hull::Lance);
    PlayerInput in;
    in.aim_at = Vec2{500.0f, 450.0f};
    in.aim = {0.0f, -1.0f};  // the point wins over a stick
    in.move = {0.0f, -1.0f};
    run(w, 60, in);
    const Vec2 to = *in.aim_at - w.player().position();
    REQUIRE(to.y > 40.0f);
    CHECK(w.player().facing() == Approx(heading_of(to)));

    // On top of the ship the pointer gives no direction: the ship holds the one it has.
    const float before = w.player().facing();
    in.move = {};
    in.aim_at = w.player().position() + Vec2{-3.0f, 2.0f};
    w.tick(in);
    CHECK(w.player().facing() == before);
}

TEST_CASE("the aim marker is at the mouse, or ahead of the ship, and gone without an aim") {
    World w = quiet_world(Hull::Wisp);
    w.tick({});
    CHECK_FALSE(w.aim_mark());
    run(w, 30, aim_stick({0.0f, 1.0f}));
    REQUIRE(w.aim_mark());
    CHECK(w.aim_mark()->x == Approx(kMiddle.x).margin(0.01));
    CHECK(w.aim_mark()->y == Approx(kMiddle.y + World::kStickAimDistance));
    PlayerInput in;
    in.aim_at = Vec2{20.0f, 30.0f};
    w.tick(in);
    REQUIRE(w.aim_mark());
    CHECK(*w.aim_mark() == Vec2{20.0f, 30.0f});
    w.tick({});
    CHECK_FALSE(w.aim_mark());
}

TEST_CASE("a pointer beside the field aims at the field's edge, where the marker is") {
    World w = quiet_world(Hull::Lance);
    PlayerInput in;
    in.aim_at = Vec2{1100.0f, 200.0f};
    run(w, 40, in);
    REQUIRE(w.aim_mark());
    CHECK(*w.aim_mark() == Vec2{World::kWidth, 200.0f});
    CHECK(w.player().facing() == Approx(heading_of(*w.aim_mark() - w.player().position())));
}

TEST_CASE("near an edge the stick's marker comes closer but stays on the line of fire") {
    World w = quiet_world(Hull::Lance);
    w.player().teleport({World::kWidth - 60.0f, 450.0f}, World::play_bounds());
    const Vec2 way = Vec2{3.0f, -1.0f}.normalized();
    run(w, 40, aim_stick(way));
    REQUIRE(w.aim_mark());
    const Vec2 to = *w.aim_mark() - w.player().position();
    CHECK(w.aim_mark()->x < World::kWidth);
    CHECK(to.length() > 20.0f);
    CHECK(to.length() < World::kStickAimDistance);
    check_direction(to.normalized(), way);
}

TEST_CASE("the ship leans to whichever of its own sides it moves to") {
    PlayerInput in = aim_stick({1.0f, 0.0f});  // facing right, its right side is down the screen
    in.move = {0.0f, 1.0f};
    World w = quiet_world(Hull::Lance);
    run(w, 40, in);
    CHECK(w.player().bank() > 0.8f);
    in.move = {1.0f, 0.0f};
    run(w, 60, in);
    CHECK(std::abs(w.player().bank()) < 0.05f);
}

// ---------------------------------------------------------------- the weapons

TEST_CASE("every class's main guns fire where the ship points") {
    for (const HullSpec& hull : kHulls) {
        for (int level = 1; level <= kMaxWeaponLevel; ++level) {
            INFO(hull.name << " at weapon level " << level);
            for (const Vec2 way : {Vec2{0.0f, -1.0f}, Vec2{1.0f, 0.0f}, Vec2{-1.0f, 0.0f}, Vec2{0.0f, 1.0f}}) {
                World w = quiet_world(hull.hull);
                w.loadout().weapon_level = level;
                run(w, 40, aim_stick(way));
                PlayerInput in = aim_stick(way);
                in.fire = true;
                w.tick(in);
                REQUIRE_FALSE(w.bullets().empty());
                check_direction(volley_direction(w), way);
                for (const Bullet& b : w.bullets()) {  // out of the nose, not the ship's back
                    const Vec2 d = b.pos - w.player().position();
                    CHECK(d.x * way.x + d.y * way.y > 15.0f);
                }
            }
        }
    }
}

TEST_CASE("aiming at a point hits what is there, in any direction") {
    for (const HullSpec& hull : kHulls) {
        for (const Vec2 off : {Vec2{180.0f, 60.0f}, Vec2{-150.0f, 150.0f}, Vec2{10.0f, 260.0f}, Vec2{-60.0f, -220.0f}}) {
            INFO(hull.name << " aiming " << off.x << ", " << off.y);
            World w = quiet_world(hull.hull);
            w.spawn_enemy(EnemyKind::Tank, kMiddle + off);
            const float hp = w.enemies().front().hp;
            for (int i = 0; i < 300 && !w.enemies().empty(); ++i) {
                PlayerInput in;
                in.fire = true;
                in.aim_at = w.enemies().front().pos;
                w.tick(in);
            }
            CAPTURE(w.enemies().empty() ? 0.0f : w.enemies().front().hp, hp);
            CHECK((w.enemies().empty() || w.enemies().front().hp < hp * 0.7f));
        }
    }
}

TEST_CASE("with every skill, a turned ship's shots are the same shots turned") {
    // The same fight twice, once facing up and once turned with everything in it: main guns with
    // Triple Laser, Side Cannons and Full Salvo, missiles, the dome's flak, Tempest Graze, and
    // a blink with its bolts, Firing Echoes and Echo Swarm.
    for (const HullSpec& hull : kHulls) {
        for (const float turn : {kPi / 2.0f, kPi / 4.0f, -2.0f}) {
            INFO(hull.name << " turned by " << turn);
            World up = skilled_world(hull.hull);
            World turned = skilled_world(hull.hull);
            auto play = [&](World& w, float by) {
                auto way = [by](Vec2 v) { return rotated(v, by); };
                PlayerInput in = aim_stick(way({0.0f, -1.0f}));
                run(w, 40, in);
                w.loadout().special_charge = 1.0f;
                w.loadout().missile_timer = 5.0f;
                in.fire = true;
                in.move = way({0.5f, 0.0f});
                in.special_pressed = hull.hull != Hull::Lance;
                w.tick(in);
                in.special_pressed = false;
                in.move = {};
                for (int i = 0; i < 6; ++i) {  // one shot into the dome, or past the ship
                    Bullet orb;
                    orb.kind = BulletKind::EnemyOrb;
                    orb.radius = 5.0f;
                    orb.pos = w.player().position() + way({18.0f, -4.0f});
                    orb.vel = way({30.0f, 60.0f});
                    w.add_bullet(orb);
                    w.tick(in);
                }
                run(w, 28, in);  // short enough for every shot to be on the field still
            };
            play(up, 0.0f);
            play(turned, turn);
            const auto& a = up.bullets();
            const auto& b = turned.bullets();
            REQUIRE(a.size() > 8);
            REQUIRE(a.size() == b.size());
            for (std::size_t i = 0; i < a.size(); ++i) {
                REQUIRE(a[i].kind == b[i].kind);
                const Vec2 pos = rotated(a[i].pos - up.player().position(), turn);
                const Vec2 got = b[i].pos - turned.player().position();
                CHECK((got - pos).length() < 1.0f);
                CHECK((b[i].vel - rotated(a[i].vel, turn)).length() < 1.0f);
            }
        }
    }
}

TEST_CASE("Shrapnel Kill bursts on along the aim") {
    World w = skilled_world(Hull::Lance);
    run(w, 40, aim_stick({1.0f, 0.0f}));
    w.spawn_enemy(EnemyKind::Mine, {420.0f, 450.0f}, 0.0f);
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = w.enemies().front().pos;
    w.add_bullet(b);
    w.tick(aim_stick({1.0f, 0.0f}));
    REQUIRE(w.bullets().size() == 2);
    check_direction(volley_direction(w), {1.0f, 0.0f});
}

TEST_CASE("Twin Lance's side beams run beside a turned beam, and nothing off the field is struck") {
    World w = skilled_world(Hull::Lance);
    PlayerInput in = aim_stick({1.0f, 0.0f});
    w.loadout().special_charge = 1.0f;
    in.special = true;
    run(w, static_cast<int>(w.lance_charge_seconds() * 120.0f) + 5, in);
    const Vec2 p = w.player().position();
    w.spawn_enemy(EnemyKind::Tank, p + Vec2{120.0f, -World::kTwinBeamOffset - 20.0f}, 0.0f);
    w.spawn_enemy(EnemyKind::Tank, p + Vec2{200.0f, World::kTwinBeamOffset + 20.0f}, 0.0f);
    w.spawn_enemy(EnemyKind::Tank, p + Vec2{120.0f, -150.0f}, 0.0f);
    w.spawn_enemy(EnemyKind::Tank, p + Vec2{-120.0f, 0.0f}, 0.0f);
    for (const float x : {World::kWidth - 60.0f, World::kWidth + 120.0f}) {
        BackgroundSim::Asteroid rock;
        rock.pos = {x, p.y};
        rock.hp = 5.0f;
        w.background().asteroids().push_back(rock);
    }
    in.special = false;
    w.tick(in);
    REQUIRE(w.specials().beam_timer > 0.0f);
    const float full = enemy_spec(EnemyKind::Tank).hp;
    // The two beside the beam are hurt; the one well off to the side and the one behind are not.
    REQUIRE(w.enemies().size() >= 2);
    CHECK(w.enemies().back().hp == full);
    CHECK(w.enemies()[w.enemies().size() - 2].hp == full);
    for (std::size_t i = 0; i + 2 < w.enemies().size(); ++i) {
        CHECK(w.enemies()[i].hp < full);
    }
    REQUIRE(w.background().asteroids().size() == 1);
    CHECK(w.background().asteroids().front().pos.x > World::kWidth);
}

TEST_CASE("missiles leave the way the ship points") {
    World w = quiet_world(Hull::Lance);
    run(w, 40, aim_stick({0.0f, 1.0f}));
    w.loadout().missile_timer = 1.0f;
    w.tick(aim_stick({0.0f, 1.0f}));
    REQUIRE(w.bullets().size() == 2);
    check_direction(volley_direction(w), {0.0f, 1.0f});
}

TEST_CASE("the Rail Lance fires along the aim, both ways across the field") {
    World w = quiet_world(Hull::Lance);
    // Two tanks on the line down and to the right, one straight ahead and one behind the ship.
    const Vec2 way = Vec2{1.0f, 1.0f}.normalized();
    for (const Vec2 at : {kMiddle + way * 120.0f, kMiddle + way * 300.0f, kMiddle + Vec2{0.0f, -200.0f},
                          kMiddle - way * 200.0f}) {
        w.spawn_enemy(EnemyKind::Tank, at, 0.0f);
    }
    w.loadout().special_charge = 1.0f;
    PlayerInput in = aim_stick(way);
    in.special = true;
    // The tanks drift down a little while it charges, so the aim follows the first of them.
    auto to_first = [&] { return w.enemies().front().pos - w.player().position(); };
    for (int i = 0; i < static_cast<int>(World::kLanceChargeSeconds * 120.0f) + 5; ++i) {
        in.aim = to_first();
        w.tick(in);
    }
    REQUIRE(w.enemies().size() == 4);
    const float full = w.enemies().front().hp;
    in.special = false;
    const Vec2 to = to_first();
    in.aim = to;
    w.tick(in);
    REQUIRE(w.specials().beam_timer > 0.0f);
    CHECK(w.specials().beam_facing == Approx(heading_of(to)));
    for (const Enemy& e : w.enemies()) {
        CHECK((e.hp < full) == (e.pos.x > kMiddle.x + 30.0f));  // both on the line, neither of the others
    }
}

TEST_CASE("the dome sends shots back the way the ship points") {
    for (const Vec2 way : {Vec2{0.0f, -1.0f}, Vec2{1.0f, 0.0f}, Vec2{0.0f, 1.0f}}) {
        World w = quiet_world(Hull::Aegis);
        w.loadout().special_charge = 1.0f;
        PlayerInput in = aim_stick(way);
        in.special = true;
        run(w, 40, in);
        REQUIRE(w.specials().dome_timer > 0.0f);
        Bullet orb;
        orb.kind = BulletKind::EnemyOrb;
        orb.radius = 5.0f;
        orb.pos = w.player().position() + Vec2{0.0f, -40.0f};
        orb.vel = {0.0f, 150.0f};
        w.add_bullet(orb);
        w.tick(in);
        REQUIRE(w.bullets().size() == 1);
        const Bullet& b = w.bullets().front();
        CHECK(b.kind == BulletKind::Flak);
        CHECK(b.vel.x * way.x + b.vel.y * way.y >= 219.0f);
        const Vec2 own = rotated(b.vel, -heading_of(way));
        const Vec2 came = rotated({0.0f, 150.0f}, -heading_of(way));
        CHECK(own.x == Approx(came.x * 0.5f).margin(0.01));  // half its drift to the side
    }
}

TEST_CASE("Phase Drift follows the movement while its bolts follow the aim") {
    World w = quiet_world(Hull::Wisp);
    run(w, 40, aim_stick({0.0f, 1.0f}));
    w.loadout().special_charge = 1.0f;
    PlayerInput in = aim_stick({0.0f, 1.0f});
    in.move = {-1.0f, 0.0f};
    in.special = true;
    w.tick(in);
    CHECK(w.player().position().x < kMiddle.x - World::kDashDistance * 0.8f);
    CHECK(w.player().position().y == Approx(kMiddle.y).margin(1.0));
    check_direction(volley_direction(w), {0.0f, 1.0f});

    // Without a movement it goes the way the ship points.
    World still = quiet_world(Hull::Wisp);
    run(still, 40, aim_stick({0.0f, 1.0f}));
    still.loadout().special_charge = 1.0f;
    in.move = {};
    still.tick(in);
    CHECK(still.player().position().y > kMiddle.y + World::kDashDistance * 0.8f);
}

TEST_CASE("seeking bolts go for what the player aims at, not for whatever is nearest") {
    // A drone close by on the left and a tank far off to the right: aiming right picks the tank.
    World w = quiet_world(Hull::Wisp);
    w.spawn_enemy(EnemyKind::Tank, {520.0f, 450.0f}, 0.0f);
    w.spawn_enemy(EnemyKind::Mine, {300.0f, 330.0f}, 0.0f);
    run(w, 30, aim_stick({1.0f, 0.0f}));
    PlayerInput in = aim_stick({1.0f, 0.0f});
    in.fire = true;
    const float tank = w.enemies().front().hp;
    run(w, 80, in);
    REQUIRE(w.enemies().size() == 2);  // the mine takes one hit, and got none
    CHECK(w.enemies().front().hp < tank);

    // Left to point up the screen, they seek anything ahead, however far to the side.
    World ahead = quiet_world(Hull::Wisp);
    ahead.spawn_enemy(EnemyKind::Tank, {470.0f, 380.0f}, 0.0f);
    PlayerInput fire;
    fire.fire = true;
    ahead.tick(fire);
    REQUIRE_FALSE(ahead.bullets().empty());
    const float vx = ahead.bullets().back().vel.x;
    run(ahead, 10);
    REQUIRE_FALSE(ahead.bullets().empty());
    CHECK(ahead.bullets().back().vel.x > vx);
}

TEST_CASE("an enemy that has left the bottom of the screen can't be sought or hit") {
    Enemy e;
    e.pos = {300.0f, World::kHeight + e.spec().radius + 1.0f};
    CHECK_FALSE(e.targetable());
    e.pos.y = World::kHeight;
    CHECK(e.targetable());
}

// ---------------------------------------------------------------- whole flights

TEST_CASE("every mission can be won aiming freely, in every hull") {
    for (const MissionSpec& spec : missions()) {
        for (const HullSpec& hull : kHulls) {
            INFO(spec.id << " in the " << hull.name);
            bool won = false;
            for (std::uint64_t seed = 1; seed <= 4 && !won; ++seed) {
                World w(hull.hull, seed);
                w.set_auto_restart(false);
                w.begin_mission(spec);
                for (int guard = 0; guard < 120 * 900 && !w.run_finished(); ++guard) {
                    w.tick(demo_input(w, DemoAim::Free));
                }
                REQUIRE(w.run_finished());
                won = w.mission_won();
            }
            CHECK(won);
        }
    }
}

TEST_CASE("flights with free aiming are the same for the same seed") {
    World a(Hull::Wisp, 9);
    World b(Hull::Wisp, 9);
    for (int i = 0; i < 120 * 40; ++i) {
        a.tick(demo_input(a, DemoAim::Free));
        b.tick(demo_input(b, DemoAim::Free));
    }
    CHECK(a.score() == b.score());
    CHECK(a.player().position() == b.player().position());
    CHECK(a.player().facing() == b.player().facing());
}
