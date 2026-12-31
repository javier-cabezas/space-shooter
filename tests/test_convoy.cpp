// Straight Through: the freighters that only move with the ship beside them, raiders at their sides, Kane's toll gates,
// and the damaged one of the last act.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/demo_pilot.hpp"
#include "game/mission.hpp"
#include "game/story.hpp"
#include "game/world.hpp"

using namespace shooter;
using Catch::Approx;

namespace {

using Outcome = MissionState::Outcome;
using Loss = MissionState::Loss;

constexpr float kTick = 1.0f / 120.0f;

const MissionSpec& through() {
    const MissionSpec* spec = find_mission("straight_through");
    REQUIRE(spec != nullptr);
    return *spec;
}

Convoy& convoy(World& w) { return w.mission()->convoy; }
float scale(const World& w) { return w.wave().difficulty.enemy_hp; }
/// The world only lends them out to look at, but a scene has to be cleared of them.
std::vector<Bullet>& shots_of(World& w) { return const_cast<std::vector<Bullet>&>(w.bullets()); }

/// `safe` keeps the ship from harm meanwhile.
void run(World& w, float seconds, bool safe = true) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        if (safe) {
            w.player().make_invulnerable(0.05f);
        }
        w.tick({});
    }
}

/// The same with the ship kept in the middle of them.
void follow(World& w, float seconds) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        w.player().teleport(convoy(w).middle(), World::play_bounds());
        run(w, kTick);
    }
}

World opened(int act, Hull hull = Hull::Lance) {
    World w(hull, 11);
    w.set_auto_restart(false);
    if (act == 0) {
        w.begin_mission(through());
    } else {
        w.resume_mission(through(), {.act = act});
    }
    return w;
}

/// An act past the words that open it, with nobody coming, and the freighters at their places.
World scene(int act) {
    World w = opened(act);
    while (w.wave().phase == World::WavePhase::Intro) {
        run(w, kTick);
    }
    w.set_spawning(false);
    w.player().teleport({300.0f, 60.0f}, World::play_bounds());  // too far away, so that nothing moves on
    run(w, 4.0f);
    w.enemies().clear();
    shots_of(w).clear();
    convoy(w).moved = 0.0f;
    convoy(w).gate.reset();
    convoy(w).gates = 0;
    w.mission()->said = 0;
    w.mission()->radio = nullptr;
    return w;
}

void shot(World& w, Vec2 at, bool ours, float damage = 1.0f, Vec2 vel = {}) {
    Bullet b;
    if (!ours) {
        b.kind = BulletKind::EnemyOrb;
    }
    b.pos = at;
    b.vel = vel;
    b.radius = 3.0f;
    b.damage = damage;
    w.add_bullet(b);
}

int shots(World& w, bool ours) {
    return static_cast<int>(std::ranges::count_if(w.bullets(), [&](const Bullet& b) { return !b.dead && b.from_player() == ours; }));
}

/// Shoots a freighter down.
void sink(World& w, int i) {
    convoy(w).ships[static_cast<std::size_t>(i)].hull = 0.5f;
    shot(w, convoy(w).ships[static_cast<std::size_t>(i)].pos, false);
    run(w, kTick);
}

/// The second act with a gate at `y`, and its guns quiet.
World gated(float y = 200.0f) {
    World w = scene(1);
    convoy(w).gate.emplace();
    convoy(w).gates = 1;
    convoy(w).gate->y = y;
    for (TollGate::Gun& gun : convoy(w).gate->guns) {
        gun.timer = 1000.0f;
    }
    return w;
}

bool said(const World& w, Cue cue) { return ((w.mission()->said >> static_cast<unsigned>(cue)) & 1U) != 0; }

}  // namespace

// ---------------------------------------------------------------- the plan

TEST_CASE("Straight Through takes three freighters to the town in three acts") {
    const MissionSpec& m = through();
    CHECK(m.kind == MissionKind::Escort);
    CHECK(m.role == MissionRole::Character);
    REQUIRE(m.convoys.size() == m.acts.size());
    CHECK(m.convoys[0].gates == 0);
    CHECK(m.convoys[1].gates > 0);
    CHECK_FALSE(m.convoys[1].lame);
    CHECK(m.convoys[2].lame);
    // The last gate comes well before the end of its act.
    CHECK(m.convoys[1].first_gate + m.convoys[1].gate_every * static_cast<float>(m.convoys[1].gates - 1) < m.convoys[1].seconds - 10.0f);
    World other(Hull::Lance, 1);
    other.begin_mission(*find_mission("blackout"));
    CHECK(other.convoy() == nullptr);
    CHECK(other.toll_marks().empty());
}

TEST_CASE("the freighters stay on the field and apart from each other, whichever way they sway") {
    Convoy c;
    for (const int lame : {-1, 1}) {
        c.lame = lame;
        for (c.course = 0.0f; c.course < 400.0f; c.course += 0.1f) {
            const Vec2 at = c.middle();
            const float side = lame >= 0 ? 0.0f : 88.0f;
            CHECK(at.x - side - Freighter::kRadius > 20.0f);
            CHECK(at.x + side + Freighter::kRadius < World::kWidth - 20.0f);
            CHECK(at.y + 110.0f < World::kHeight);
            // The ship has room behind them, and still counts as with them there.
            const Vec2 low = clamp_to(at + Vec2{0.0f, 1000.0f}, World::play_bounds());
            CHECK(low.y - at.y > 100.0f);
            CHECK(c.near() > 100.0f);
        }
    }
}

TEST_CASE("the freighters keep their places among each other") {
    for (const int act : {0, 2}) {
        World w = scene(act);
        Convoy& c = convoy(w);
        c.stall_in = 1000.0f;
        if (act == 2) {
            c.moved = through().convoys[2].seconds * 0.5f;
        }
        for (int i = 0; i < 60; ++i) {
            follow(w, 1.0f);
            w.enemies().clear();
            c.moved = std::min(c.moved, through().convoys[static_cast<std::size_t>(act)].seconds * 0.6f);
            REQUIRE(w.mission()->act == act);
            for (int a = 0; a < Convoy::kShips; ++a) {
                for (int b = a + 1; b < Convoy::kShips; ++b) {
                    const Freighter& one = c.ships[static_cast<std::size_t>(a)];
                    const Freighter& two = c.ships[static_cast<std::size_t>(b)];
                    if (one.here() && two.here() && i > 9) {
                        const Vec2 off = one.pos - two.pos;
                        CHECK((std::abs(off.x) > 2.0f * Freighter::kRadius || std::abs(off.y) > 2.0f * (Freighter::kRadius + Freighter::kHalfLength)));
                        CHECK(off.length() < 200.0f);
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------- on the way

TEST_CASE("they come up from below while the act is announced, and only go on after that") {
    World w = opened(0);
    w.set_spawning(false);
    CHECK(convoy(w).ships[0].pos.y > World::kHeight);
    for (int i = 0; i < 100; ++i) {
        w.player().teleport(convoy(w).middle(), World::play_bounds());
        run(w, kTick);
    }
    CHECK(convoy(w).moved == 0.0f);
    CHECK(convoy(w).ships[0].pos.y < World::kHeight);
    CHECK_FALSE(said(w, Cue::ConvoyWaits));
    // Nor do they call for a ship that is far away then.
    World far = opened(0);
    far.set_spawning(false);
    far.player().teleport({40.0f, 60.0f}, World::play_bounds());
    run(far, 2.0f);
    CHECK_FALSE(said(far, Cue::ConvoyWaits));
}

TEST_CASE("they move while the ship is close, and stop when it leaves") {
    World w = scene(0);
    Convoy& c = convoy(w);
    follow(w, 2.0f);
    CHECK(c.moving);
    CHECK(c.moved == Approx(2.0f).margin(0.05f));
    // Right at the edge, and just past it.
    w.player().teleport(c.middle() + Vec2{0.0f, c.near() - 4.0f}, World::play_bounds());
    run(w, kTick);
    CHECK(c.moving);
    w.player().teleport(c.middle() + Vec2{0.0f, -c.near() - 4.0f}, World::play_bounds());
    const float moved = c.moved;
    const Vec2 middle = c.middle();
    run(w, 1.4f);
    CHECK_FALSE(c.moving);
    CHECK(c.moved == moved);
    CHECK(c.middle() == middle);
    CHECK_FALSE(said(w, Cue::ConvoyWaits));
    run(w, 0.2f);
    CHECK(said(w, Cue::ConvoyWaits));
    follow(w, 0.1f);
    CHECK(c.moving);
    CHECK(c.alone == 0.0f);
}

TEST_CASE("the act ends when they are through, and what is damaged is half mended") {
    World w = scene(0);
    Convoy& c = convoy(w);
    c.ships[1].hull = Freighter::kHull - 20.0f;
    c.ships[0].hull = Freighter::kBearHull - 10.0f;
    c.moved = through().convoys[0].seconds - 0.1f;
    follow(w, 0.05f);
    CHECK(w.mission()->act == 0);
    follow(w, 0.1f);
    REQUIRE(w.mission()->act == 1);
    CHECK(c.moved < 1.0f);
    CHECK(c.ships[1].hull == Approx(Freighter::kHull - 10.0f));
    CHECK(c.ships[0].hull == Approx(Freighter::kBearHull - 5.0f));
}

TEST_CASE("a shot that hits a freighter costs it hull, and one of ours flies over") {
    World w = scene(0);
    Convoy& c = convoy(w);
    for (Freighter& f : c.ships) {
        const float hull = f.hull;
        for (const Vec2 off : {Vec2{}, Vec2{0.0f, 40.0f}, Vec2{0.0f, -40.0f}, Vec2{22.0f, 0.0f}}) {
            shot(w, f.pos + off, false);
        }
        shot(w, f.pos + Vec2{0.0f, 52.0f}, false);  // just past its engines
        shot(w, f.pos, true);
        run(w, kTick);
        CHECK(f.hull == Approx(hull - 4.0f));
        CHECK(shots(w, false) == 1);
        CHECK(shots(w, true) == 1);
        shots_of(w).clear();
    }
}

TEST_CASE("machines aim at whichever ship is closest") {
    World w = scene(0);
    Convoy& c = convoy(w);
    const Vec2 bear = c.ships[0].pos;
    w.player().teleport({40.0f, 860.0f}, World::play_bounds());
    CHECK(w.enemy_target(bear + Vec2{0.0f, -200.0f}) == bear);
    CHECK(w.enemy_target(Vec2{40.0f, 840.0f}) == w.player().position());
    w.player().teleport(bear + Vec2{0.0f, -150.0f}, World::play_bounds());
    CHECK(w.enemy_target(bear + Vec2{0.0f, -200.0f}) == w.player().position());  // you can stand in the way
}

TEST_CASE("a raider goes to the side of the closest one and cuts its way in until it is shot") {
    World w = scene(0);
    Convoy& c = convoy(w);
    w.spawn_enemy(EnemyKind::Raider, {30.0f, 640.0f}, 1.0f);
    w.enemies().back().fire_timer = 0.0f;
    const float hull = c.ships[1].hull;
    bool there = false;
    for (int i = 0; i < 120 * 4 && !there; ++i) {
        run(w, kTick);
        there = w.enemies().front().cutting;
    }
    REQUIRE(there);
    CHECK(said(w, Cue::Boarded));
    CHECK(std::abs(w.enemies().front().pos.x - c.ships[1].pos.x) < 70.0f);
    CHECK(w.enemies().front().pos.x < c.ships[1].pos.x);
    run(w, Convoy::kBoardSeconds * 4.0f);
    CHECK(c.ships[1].hull <= hull - 4.0f);
    CHECK(c.ships[1].hull >= hull - 6.0f);
    CHECK(c.ships[0].hull == c.ships[0].whole);
    w.enemies().clear();
    const float left = c.ships[1].hull;
    run(w, 2.0f);
    CHECK(c.ships[1].hull == left);
}

TEST_CASE("small machines break up on a freighter, and larger ones bump it now and then") {
    World w = scene(0);
    Convoy& c = convoy(w);
    const float hull = c.ships[0].hull;
    w.spawn_enemy(EnemyKind::Drone, c.ships[0].pos);
    run(w, kTick);
    CHECK(w.enemies().empty());
    CHECK(c.ships[0].hull == Approx(hull - 2.0f));
    w.spawn_enemy(EnemyKind::Tank, c.ships[0].pos);
    w.enemies().back().hp = 1000.0f;
    w.enemies().back().fire_timer = 100.0f;
    run(w, Freighter::kBumpSeconds * 0.8f);
    CHECK(c.ships[0].hull == Approx(hull - 4.0f));
    CHECK(w.enemies().size() == 1);
    run(w, Freighter::kBumpSeconds * 0.5f);
    CHECK(c.ships[0].hull == Approx(hull - 6.0f));
    // A raider that flies over one doesn't bump it.
    w.enemies().clear();
    run(w, 1.0f);
    w.spawn_enemy(EnemyKind::Raider, c.ships[0].pos, 1.0f);
    w.enemies().back().fire_timer = 100.0f;
    run(w, kTick);
    CHECK(c.ships[0].hull == Approx(hull - 6.0f));
}

TEST_CASE("a machine that breaks up on a freighter pays nothing, and none does before it is on the field") {
    World w = scene(0);
    Convoy& c = convoy(w);
    const auto score = w.score();
    w.spawn_enemy(EnemyKind::Drone, c.ships[0].pos);
    run(w, kTick);
    REQUIRE(w.enemies().empty());
    CHECK(w.score() == score);
    CHECK(w.power_ups().empty());
    // Off to the side it can't be shot either.
    const float hull = c.ships[1].hull;
    c.ships[1].pos = {-22.0f, 500.0f};
    w.spawn_enemy(EnemyKind::Drone, {-30.0f, 500.0f});
    w.enemies().back().vel = {1.0f, 0.0f};  // crossing
    w.enemies().back().anchor_y = 500.0f;
    REQUIRE_FALSE(w.enemies().back().targetable());
    run(w, kTick);
    CHECK(c.ships[1].hull == hull);
    w.enemies().back().pos.x = -10.0f;
    run(w, kTick);
    CHECK(c.ships[1].hull < hull);
}

TEST_CASE("once the mission is lost nothing more breaks up on them") {
    World w = scene(0);
    Convoy& c = convoy(w);
    c.ships[0].hull = 1.0f;
    w.spawn_enemy(EnemyKind::Drone, c.ships[0].pos);
    w.spawn_enemy(EnemyKind::Drone, c.ships[1].pos);
    run(w, kTick);
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    CHECK(w.enemies().size() == 1);
}

TEST_CASE("machines don't aim at a freighter below the screen") {
    World w = scene(0);
    Convoy& c = convoy(w);
    for (Freighter& f : c.ships) {
        f.pos.y = World::kHeight + 60.0f;
    }
    w.player().teleport({300.0f, 60.0f}, World::play_bounds());
    CHECK(w.enemy_target(Vec2{300.0f, 890.0f}) == w.player().position());
}

TEST_CASE("a raider that has run for it doesn't come back, and is gone past the top") {
    World w = scene(0);
    w.spawn_enemy(EnemyKind::Raider, {200.0f, 300.0f}, 1.0f);
    w.enemies().back().fleeing = true;
    run(w, 0.5f);
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies().front().pos.y < 300.0f);
    CHECK_FALSE(w.enemies().front().cutting);
    const auto score = w.score();
    run(w, 3.0f);
    CHECK(w.enemies().empty());
    CHECK(w.score() == score);
}

// ---------------------------------------------------------------- losing them

TEST_CASE("one of the two others may be lost, which costs the bonus") {
    for (const int first : {1, 2}) {
        World w = scene(0);
        CHECK_FALSE(w.mission()->bonus_missed);
        sink(w, first);
        CHECK(convoy(w).left() == 2);
        CHECK(convoy(w).ships[static_cast<std::size_t>(first)].lost);
        CHECK(w.mission()->bonus_missed);
        CHECK(said(w, Cue::FreighterLost));
        CHECK(w.mission()->outcome == Outcome::Flying);
        // Shots go through where it was, and nobody aims there.
        const Vec2 there = convoy(w).ships[static_cast<std::size_t>(first)].pos;
        shot(w, there, false);
        run(w, kTick);
        CHECK(shots(w, false) == 1);
        CHECK(w.enemy_target(there) != there);
        sink(w, 3 - first);
        CHECK(w.mission()->outcome == Outcome::Lost);
        CHECK(w.mission()->loss == Loss::ConvoyLost);
    }
    CHECK_FALSE(mission_loss_text(Loss::ConvoyLost).empty());
}

TEST_CASE("without Bear it is over") {
    World w = scene(0);
    sink(w, 0);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::BearDown);
    // Nothing is hurt after that.
    const float hull = convoy(w).ships[1].hull;
    shot(w, convoy(w).ships[1].pos, false);
    run(w, 0.1f);
    CHECK(convoy(w).ships[1].hull == hull);
}

TEST_CASE("one that is lost stays lost in the next act") {
    World w = scene(0);
    sink(w, 2);
    convoy(w).moved = through().convoys[0].seconds;
    follow(w, 0.1f);
    REQUIRE(w.mission()->act == 1);
    CHECK(convoy(w).ships[2].lost);
    CHECK(convoy(w).left() == 2);
}

// ---------------------------------------------------------------- the toll

TEST_CASE("gates come one after another while they move, each down to its place by itself") {
    World w = scene(1);
    Convoy& c = convoy(w);
    const ConvoyPlan& plan = through().convoys[1];
    c.moved = plan.first_gate - 0.5f;
    follow(w, 0.3f);
    CHECK_FALSE(c.gate);
    follow(w, 0.4f);
    REQUIRE(c.gate);
    CHECK(said(w, Cue::GateAhead));
    CHECK(c.gates == 1);
    CHECK(c.gate->guns[0].hp == Approx(TollGate::kGunHp * scale(w)));
    w.player().teleport({300.0f, 60.0f}, World::play_bounds());
    run(w, 4.0f);
    CHECK(c.gate->y == Approx(TollGate::kArriveY).margin(6.0f));  // and no closer while they wait
    const float y = c.gate->y;
    follow(w, 1.0f);
    CHECK(c.gate->y == Approx(y + TollGate::kFlow).margin(0.5f));
    // The next one is not there before this one is out of the way.
    c.moved = plan.first_gate + plan.gate_every + 1.0f;
    follow(w, 0.1f);
    CHECK(c.gates == 1);
    c.gate.reset();
    follow(w, 0.1f);
    CHECK(c.gates == 2);
    CHECK(c.gate);
    c.gate.reset();
    follow(w, 0.1f);
    CHECK(c.gates == 2);  // the third is not due
}

TEST_CASE("they stop in front of a shut gate, and the act can't end before it is open") {
    World w = gated();
    Convoy& c = convoy(w);
    follow(w, 12.0f);
    CHECK_FALSE(c.moving);
    const float bear = c.ships[0].pos.y;
    CHECK(c.gate->curtain() < bear);
    CHECK(c.gate->curtain() > bear - 80.0f);
    CHECK(c.alone == 0.0f);
    c.moved = through().convoys[1].seconds + 1.0f;
    c.gate->y = 200.0f;
    follow(w, 0.5f);
    CHECK(w.mission()->act == 1);
    for (TollGate::Gun& gun : c.gate->guns) {
        gun.hp = 0.0f;
    }
    c.gate->open = 0.1f;
    follow(w, 0.1f);
    CHECK(w.mission()->act == 2);
}

TEST_CASE("no shot of the ship's gets through the curtain, in or out, and theirs do") {
    World w = gated();
    const float hem = convoy(w).gate->curtain();
    shot(w, {300.0f, hem - 20.0f}, true, 1.0f, {0.0f, 600.0f});  // from inside, where the ship is
    shot(w, {400.0f, hem - 20.0f}, false, 1.0f, {0.0f, 300.0f});
    run(w, 0.02f);
    CHECK(shots(w, true) == 1);
    run(w, 0.2f);
    CHECK(shots(w, true) == 0);
    CHECK(shots(w, false) == 1);
    CHECK_FALSE(said(w, Cue::CurtainHit));
    w.player().teleport({300.0f, 800.0f}, World::play_bounds());
    shot(w, {200.0f, hem + 20.0f}, true, 1.0f, {0.0f, -600.0f});
    run(w, 0.02f);
    CHECK(shots(w, true) == 1);
    run(w, 0.2f);
    CHECK(shots(w, true) == 0);
    CHECK(said(w, Cue::CurtainHit));
    w.player().teleport({300.0f, 60.0f}, World::play_bounds());
    // Along it, or once the gate is open, nothing stops them.
    shot(w, {100.0f, hem - 20.0f}, true, 1.0f, {600.0f, 0.0f});
    run(w, 0.2f);
    CHECK(shots(w, true) == 1);
    shots_of(w).clear();
    convoy(w).gate->open = 0.1f;
    shot(w, {200.0f, hem + 20.0f}, true, 1.0f, {0.0f, -600.0f});
    run(w, 0.2f);
    CHECK(shots(w, true) == 1);
}

TEST_CASE("the curtain stops a shot from just outside it, and while the gate comes down") {
    World w = gated();
    const float hem = convoy(w).gate->curtain();
    // The nose of the ship is inside, but the ship isn't.
    w.player().teleport({230.0f, hem + 8.0f}, World::play_bounds());
    const float hp = convoy(w).gate->guns[1].hp;
    PlayerInput in;
    in.fire = true;
    for (int i = 0; i < 120; ++i) {
        w.player().make_invulnerable(0.05f);
        w.tick(in);
        CHECK(std::ranges::none_of(w.bullets(), [&](const Bullet& b) { return !b.dead && b.from_player() && b.pos.y < hem; }));
    }
    CHECK(convoy(w).gate->guns[1].hp == hp);
    // Nobody says a word about one that is caught above the screen.
    World early = gated(-35.0f);
    early.player().teleport({300.0f, 800.0f}, World::play_bounds());
    shot(early, {100.0f, -12.0f}, true, 1.0f, {0.0f, -600.0f});
    run(early, 0.05f);
    CHECK(shots(early, true) == 0);
    CHECK_FALSE(said(early, Cue::CurtainHit));
    // One that hangs still is caught as the curtain comes down to it.
    World down = gated(20.0f);
    down.player().teleport({300.0f, 800.0f}, World::play_bounds());
    shot(down, {100.0f, convoy(down).gate->curtain() + 10.0f}, true);
    run(down, 0.05f);
    CHECK(shots(down, true) == 1);
    run(down, 0.2f);
    CHECK(shots(down, true) == 0);
}

TEST_CASE("a shot from inside still counts after the ship has left") {
    World w = gated();
    const float hp = convoy(w).gate->guns[1].hp;
    shot(w, convoy(w).gate->gun_pos(1) + Vec2{0.0f, 80.0f}, true, 3.0f, {0.0f, -600.0f});
    run(w, kTick);
    w.player().teleport({300.0f, 800.0f}, World::play_bounds());
    run(w, 0.2f);
    CHECK(convoy(w).gate->guns[1].hp == Approx(hp - 3.0f));
}

TEST_CASE("the echoes of a blink across the curtain hit what is on their side") {
    // Down and out from the guns, and up and in from a machine outside.
    for (const bool out : {true, false}) {
        INFO(out);
        World wisp = opened(1, Hull::Wisp);
        while (wisp.wave().phase == World::WavePhase::Intro) {
            run(wisp, kTick);
        }
        wisp.set_spawning(false);
        wisp.enemies().clear();
        wisp.mission()->radio = nullptr;
        wisp.mission()->said = 0;
        TollGate& gate = convoy(wisp).gate.emplace();
        gate.y = 200.0f;
        for (TollGate::Gun& gun : gate.guns) {
            gun.timer = 1000.0f;
        }
        const float hem = gate.curtain();
        wisp.player().teleport({230.0f, out ? hem - 60.0f : hem + 60.0f}, World::play_bounds());
        shots_of(wisp).clear();
        const float hp = gate.guns[1].hp;
        wisp.loadout().special_charge = 1.0f;
        PlayerInput in;
        in.special = in.special_pressed = true;
        in.move = {0.0f, out ? 1.0f : -1.0f};
        wisp.tick(in);
        REQUIRE((wisp.player().position().y > hem) == out);
        const auto on = [&](int side) {
            return std::ranges::count_if(wisp.bullets(), [&](const Bullet& b) { return !b.dead && b.from_player() && b.side == side; });
        };
        CHECK(on(1) > 0);
        CHECK(on(-1) > 0);
        run(wisp, 0.6f);
        CHECK((gate.guns[1].hp < hp || !out));
    }
}

TEST_CASE("the guns neither shoot nor can be shot while the gate is above the screen") {
    World w = gated(-30.0f);
    w.player().teleport({230.0f, 48.0f}, World::play_bounds());  // as far up as it gets
    REQUIRE_FALSE(convoy(w).gate->inside(w.player().position()));
    const float hp = convoy(w).gate->guns[1].hp;
    for (TollGate::Gun& gun : convoy(w).gate->guns) {
        gun.timer = 0.01f;
    }
    PlayerInput fire;
    fire.fire = true;
    for (int i = 0; i < 30; ++i) {
        w.player().make_invulnerable(0.05f);
        w.tick(fire);
    }
    REQUIRE(convoy(w).gate->y < 0.0f);
    CHECK(convoy(w).gate->guns[1].hp == hp);
    CHECK(shots(w, false) == 0);
    run(w, 1.0f);
    REQUIRE(convoy(w).gate->y > 10.0f);
    CHECK(shots(w, false) > 0);
}

TEST_CASE("the curtain comes down with the gate, and nobody talks over what they say about it") {
    World w = scene(1);
    Convoy& c = convoy(w);
    c.moved = through().convoys[1].first_gate - 0.1f;
    w.mission()->radio = nullptr;
    PlayerInput fire;
    fire.fire = true;
    float last = 0.0f;
    const Speech* words = nullptr;
    int heard = 0;
    for (int i = 0; i < 120 * 20; ++i) {
        // Behind Bear and shooting at first, and then up close to the curtain.
        w.player().teleport(i < 60 ? c.middle() : Vec2{300.0f, 420.0f}, World::play_bounds());
        w.player().make_invulnerable(0.05f);
        w.tick(fire);
        if (!c.gate) {
            continue;
        }
        if (words == nullptr) {
            CHECK(c.gate->curtain() < 0.0f);  // rolled up, above the screen
            words = w.mission()->radio;
            REQUIRE(words != nullptr);
            CHECK(words->who == Speaker::Tanaka);
        } else {
            CHECK(c.gate->curtain() - last < 2.0f);
        }
        last = c.gate->curtain();
        heard += w.mission()->radio == words ? 1 : 0;
    }
    CHECK(static_cast<float>(heard) * kTick > MissionState::kRadioSeconds - 0.1f);  // to the end
    CHECK(said(w, Cue::CurtainHit));
    CHECK(said(w, Cue::ConvoyWaits));
    CHECK(c.gate->curtain() - c.gate->y == TollGate::kCurtain);
}

TEST_CASE("a ship at the guns of a gate isn't called back") {
    World w = gated();
    w.player().teleport({300.0f, 250.0f}, World::play_bounds());
    w.mission()->radio = nullptr;
    run(w, 3.0f);
    CHECK(convoy(w).alone > 1.5f);
    CHECK_FALSE(said(w, Cue::ConvoyWaits));
}

TEST_CASE("how often its guns shoot goes with the wave") {
    for (const float slow : {1.0f, 1.8f}) {
        World w = gated();
        const_cast<Difficulty&>(w.wave().difficulty).fire_interval = slow;
        convoy(w).gate->guns[1].timer = 0.001f;
        w.player().teleport({230.0f, 330.0f}, World::play_bounds());
        run(w, kTick);
        CHECK(convoy(w).gate->guns[1].timer == Approx(TollGate::kFireSeconds * slow).margin(0.02f));
    }
}

TEST_CASE("the guns are hit from inside the curtain, and the last of them opens the gate") {
    World w = gated();
    Convoy& c = convoy(w);
    const float hp = c.gate->guns[1].hp;
    shot(w, c.gate->gun_pos(1), true, 3.0f);
    run(w, kTick);
    CHECK(c.gate->guns[1].hp == Approx(hp - 3.0f));
    CHECK(shots(w, true) == 0);
    const auto score = w.score();
    for (int i = 0; i < TollGate::kGuns; ++i) {
        CHECK(c.gate->shut());
        shot(w, c.gate->gun_pos(i), true, 1000.0f);
        run(w, kTick);
        CHECK(c.gate->guns[static_cast<std::size_t>(i)].gone());
    }
    CHECK_FALSE(c.gate->shut());
    CHECK(w.score() - score == 1200);
    CHECK(said(w, Cue::GateOpen));
    // It goes by without anybody waiting for it, however close it is.
    c.gate->y = 460.0f;
    follow(w, 0.1f);
    CHECK(c.moving);
    run(w, 25.0f);
    CHECK_FALSE(c.gate);
}

TEST_CASE("the flak of the heavy ship hurts the guns of a gate twice as much") {
    World w = gated();
    const float hp = convoy(w).gate->guns[1].hp;
    Bullet b;
    b.kind = BulletKind::Flak;
    b.pos = convoy(w).gate->gun_pos(1);
    b.damage = 3.0f;
    w.add_bullet(b);
    run(w, kTick);
    CHECK(convoy(w).gate->guns[1].hp == Approx(hp - 6.0f));
}

TEST_CASE("its guns shoot at what is close enough, and the wrecks of them don't") {
    World w = gated(200.0f);
    Convoy& c = convoy(w);
    w.player().teleport({300.0f, 880.0f}, World::play_bounds());
    const auto fire = [&] {
        shots_of(w).clear();
        for (TollGate::Gun& gun : c.gate->guns) {
            gun.timer = 0.01f;
        }
        run(w, 0.05f);
        return shots(w, false);
    };
    CHECK(fire() == 0);  // they are all too far away
    w.player().teleport({300.0f, 330.0f}, World::play_bounds());
    CHECK(fire() == 4);
    c.gate->guns[0].hp = c.gate->guns[3].hp = 0.0f;
    CHECK(fire() == 2);
    w.player().teleport({300.0f, 880.0f}, World::play_bounds());
    c.gate->y = c.ships[0].pos.y - TollGate::kReach + 40.0f;
    CHECK(fire() > 0);  // Bear is
}

TEST_CASE("bombs reach the guns only from inside the curtain") {
    const auto bombed = [](float y) {
        World w = gated();
        w.player().teleport({300.0f, y}, World::play_bounds());
        const float hp = convoy(w).gate->guns[1].hp;
        PlayerInput in;
        in.bomb = in.bomb_pressed = true;
        w.tick(in);
        for (int i = 0; i < 90; ++i) {
            w.tick({});
        }
        return !convoy(w).gate || convoy(w).gate->guns[1].hp < hp;
    };
    CHECK(bombed(300.0f));
    CHECK_FALSE(bombed(500.0f));
}

TEST_CASE("a Phase Mine that is left inside the curtain hurts the guns, wherever the ship is by then") {
    for (const float at : {240.0f, 420.0f}) {
        World w = gated();
        const float hp = convoy(w).gate->guns[1].hp;
        const_cast<World::Specials&>(w.specials()).phase_mines.push_back({{convoy(w).gate->gun_pos(1).x, at}, 0.05f, 9.0f, 400.0f});
        w.player().teleport({300.0f, at < 370.0f ? 800.0f : 300.0f}, World::play_bounds());
        run(w, 0.1f);
        CHECK((convoy(w).gate->guns[1].hp < hp) == (at < 370.0f));
    }
}

TEST_CASE("the guns are marked while the ship is inside the curtain") {
    World w = gated();
    w.player().teleport({300.0f, 500.0f}, World::play_bounds());
    CHECK(w.toll_marks().empty());
    w.player().teleport({300.0f, 300.0f}, World::play_bounds());
    CHECK(w.toll_marks().size() == 4);
    CHECK(convoy(w).at_gate(w.player().position()));
    CHECK_FALSE(convoy(w).at_gate({300.0f, 500.0f}));
    convoy(w).gate->guns[2].hp = 0.0f;
    CHECK(w.toll_marks().size() == 3);
    convoy(w).gate->open = 0.1f;
    CHECK(w.toll_marks().empty());
    CHECK_FALSE(convoy(w).at_gate(w.player().position()));
}

// ---------------------------------------------------------------- the last mile

TEST_CASE("the last act is about the worse of the two, and the others go on ahead") {
    for (const int worse : {1, 2}) {
        World w = scene(1);
        convoy(w).ships[static_cast<std::size_t>(worse)].hull = 10.0f;
        convoy(w).moved = through().convoys[1].seconds;
        convoy(w).gates = 4;
        follow(w, 0.1f);
        REQUIRE(w.mission()->act == 2);
        Convoy& c = convoy(w);
        CHECK(c.lame == worse);
        CHECK(c.near() == Convoy::kNearLame);
        CHECK(c.ships[static_cast<std::size_t>(worse)].here());
        CHECK_FALSE(c.ships[0].here());
        run(w, 7.0f);
        CHECK(c.ships[0].pos.y < -60.0f);
        CHECK(c.left() == 3);
    }
    // One that is lost can't be the one.
    World w = scene(1);
    sink(w, 2);
    convoy(w).moved = through().convoys[1].seconds;
    convoy(w).gates = 4;
    follow(w, 0.1f);
    CHECK(convoy(w).lame == 1);
}

TEST_CASE("its engine cuts out now and then, and runs again by itself") {
    World w = scene(2);
    Convoy& c = convoy(w);
    c.stall_in = 0.05f;
    follow(w, 0.1f);
    CHECK(c.stall > 0.0f);
    CHECK(said(w, Cue::EngineOut));
    follow(w, 0.1f);
    CHECK_FALSE(c.moving);
    const float moved = c.moved;
    follow(w, Convoy::kStallSeconds - 0.5f);
    CHECK(c.moved == moved);
    follow(w, 0.5f);
    CHECK(c.moving);
    CHECK(c.moved > moved);
    CHECK(c.stall_in > Convoy::kStallEvery - 1.0f);
}

TEST_CASE("Bear comes back halfway and flies in front of it") {
    World w = scene(2);
    Convoy& c = convoy(w);
    c.moved = through().convoys[2].seconds * 0.5f - 0.05f;
    c.stall_in = 1000.0f;
    CHECK_FALSE(c.ships[0].here());
    follow(w, 0.1f);
    CHECK(c.turned);
    CHECK(c.ships[0].here());
    CHECK(said(w, Cue::BearTurns));
    follow(w, 8.0f);
    const Vec2 off = c.ships[0].pos - c.ships[static_cast<std::size_t>(c.lame)].pos;
    CHECK(std::abs(off.x) < 20.0f);
    CHECK(off.y < -80.0f);
    CHECK(off.y > -130.0f);
}

TEST_CASE("if the damaged one is lost the other one has to be seen home, and then it is over") {
    World w = scene(2);
    Convoy& c = convoy(w);
    const int first = c.lame;
    sink(w, first);
    CHECK(w.mission()->outcome == Outcome::Flying);
    CHECK(c.lame == 3 - first);
    CHECK(c.ships[static_cast<std::size_t>(c.lame)].here());
    run(w, 9.0f);
    CHECK((c.ships[static_cast<std::size_t>(c.lame)].pos - c.middle()).length() < 5.0f);
    sink(w, c.lame);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::ConvoyLost);
}

TEST_CASE("one that turns round in sight does so from where it is, and is out of reach above the screen") {
    World w = scene(1);
    convoy(w).course = 70.0f;
    convoy(w).moved = through().convoys[1].seconds;
    convoy(w).gates = 4;
    follow(w, 0.1f);
    REQUIRE(w.mission()->act == 2);
    CHECK(convoy(w).course < 0.2f);  // a new way to go, from the middle of the lane
    Convoy& c = convoy(w);
    const auto other = static_cast<std::size_t>(3 - c.lame);
    run(w, 1.0f);
    const Vec2 at = c.ships[other].pos;
    REQUIRE(at.y > 100.0f);
    c.stall = 3.0f;
    sink(w, c.lame);
    CHECK(c.stall == 0.0f);  // its engine runs
    CHECK((c.ships[other].pos - at).length() < 5.0f);
    CHECK(c.ships[other].here());

    World late = scene(2);
    Convoy& l = convoy(late);
    const auto far = static_cast<std::size_t>(3 - l.lame);
    run(late, 4.0f);
    sink(late, l.lame);
    REQUIRE(l.ships[far].pos.y < -40.0f);
    CHECK(l.ships[far].pos.y > -75.0f);
    const float hull = l.ships[far].hull;
    late.spawn_enemy(EnemyKind::Drone, {l.ships[far].pos.x, 3.0f});
    l.ships[far].pos.y = -20.0f;
    shot(late, {l.ships[far].pos.x, 2.0f}, false);  // at its tail
    late.player().teleport({300.0f, 860.0f}, World::play_bounds());
    CHECK(late.enemy_target(Vec2{l.ships[far].pos.x, 5.0f}) == late.player().position());
    run(late, kTick);
    CHECK(l.ships[far].hull == hull);
}

TEST_CASE("at the end of the last act it is won, with the bonus only if all three are there") {
    for (const bool lose : {false, true}) {
        World w = scene(2);
        if (lose) {
            sink(w, convoy(w).lame);
        }
        convoy(w).moved = through().convoys[2].seconds;
        follow(w, 0.1f);
        REQUIRE(w.mission()->outcome == Outcome::Won);
        CHECK(w.mission()->bonus_missed == lose);
        // Nothing can hurt them now, and they fly off.
        const float hull = convoy(w).ships[static_cast<std::size_t>(convoy(w).lame)].hull;
        shot(w, convoy(w).ships[static_cast<std::size_t>(convoy(w).lame)].pos, false);
        run(w, kTick);
        CHECK(convoy(w).ships[static_cast<std::size_t>(convoy(w).lame)].hull == hull);
        w.spawn_enemy(EnemyKind::Tank, convoy(w).ships[static_cast<std::size_t>(convoy(w).lame)].pos);
        run(w, kTick);
        CHECK(convoy(w).ships[static_cast<std::size_t>(convoy(w).lame)].hull == hull);
        const float y = convoy(w).ships[static_cast<std::size_t>(convoy(w).lame)].pos.y;
        run(w, 1.0f);
        CHECK(convoy(w).ships[static_cast<std::size_t>(convoy(w).lame)].pos.y < y - 100.0f);
    }
}

TEST_CASE("they wait while there is no ship") {
    World w = scene(0);
    w.player().teleport(convoy(w).middle(), World::play_bounds());
    while (w.player().alive()) {
        if (!w.player().invulnerable()) {
            shot(w, w.player().position(), false);
        }
        w.tick({});
    }
    const float moved = convoy(w).moved;
    for (int i = 0; i < 20 && !w.player().alive(); ++i) {
        w.tick({});
    }
    CHECK(convoy(w).moved == moved);
    CHECK_FALSE(convoy(w).moving);
}

// ---------------------------------------------------------------- whole flights

TEST_CASE("the demo pilot sees them through") {
    int won = 0;
    for (unsigned seed = 31; seed < 34; ++seed) {
        World w(static_cast<Hull>(seed % 3), seed);
        w.set_auto_restart(false);
        w.begin_mission(through());
        for (int i = 0; i < 120 * 900 && !w.run_finished(); ++i) {
            w.tick(demo_input(w, DemoAim::Free));
        }
        won += w.mission_won() ? 1 : 0;
    }
    CHECK(won >= 2);
}

TEST_CASE("a ship that stays with them and never shoots doesn't get them through") {
    for (const int act : {0, 1, 2}) {
        World w = opened(act);
        for (int i = 0; i < 120 * 400 && !w.run_finished() && w.mission()->act == act; ++i) {
            PlayerInput in;
            in.move = ((convoy(w).middle() + Vec2{0.0f, 90.0f} - w.player().position()) * (1.0f / 30.0f)).clamped(1.0f);
            w.player().make_invulnerable(0.05f);
            w.tick(in);
        }
        CHECK_FALSE(w.mission_won());
        CHECK(w.mission()->act == act);
    }
}
