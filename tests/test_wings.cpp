// Both Wings: Wren at her welding, whom the machines shoot at, the parts that are caught and brought to her, the
// thieves after those, and the raiders after her line.

#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/attempts.hpp"
#include "game/demo_pilot.hpp"
#include "game/mission.hpp"
#include "game/story.hpp"
#include "game/world.hpp"

using namespace shooter;
using Catch::Approx;

namespace {

using Outcome = MissionState::Outcome;
using Loss = MissionState::Loss;

const MissionSpec& wings() {
    const MissionSpec* spec = find_mission("both_wings");
    REQUIRE(spec != nullptr);
    return *spec;
}

/// An act of it with nobody coming, for setting up exact scenes. `quiet` keeps parts from drifting past.
World scene(int act = 0, bool quiet = true, Hull hull = Hull::Lance) {
    World w(hull, 11);
    w.set_auto_restart(false);
    if (act == 0) {
        w.begin_mission(wings());
    } else {
        w.resume_mission(wings(), {.act = act});
    }
    w.set_spawning(false);
    w.background().asteroids().clear();
    if (quiet) {
        w.mission()->yard.timer = 1000.0f;
    }
    return w;
}

void tick(World& w, const PlayerInput& in = {}) {
    w.background().asteroids().clear();
    w.tick(in);
}

/// `safe` keeps the ship from harm meanwhile.
void run(World& w, float seconds, bool safe = true, const PlayerInput& in = {}) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        if (safe) {
            w.player().make_invulnerable(0.05f);
        }
        tick(w, in);
    }
}

Yard& yard(World& w) { return w.mission()->yard; }
Welder& wren(World& w) { return w.mission()->yard.wren; }

void enemy_shot(World& w, Vec2 pos, Vec2 vel = {}) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = pos;
    b.vel = vel;
    w.add_bullet(b);
}

Enemy& put(World& w, EnemyKind kind, Vec2 pos, float phase = 0.0f) {
    w.spawn_enemy(kind, pos, phase);
    Enemy& e = w.enemies().back();
    e.age = 5.0f;  // past any warning
    e.fire_timer = 100.0f;
    return e;
}

/// Puts the ship there, as good as new and at rest.
void move_to(World& w, Vec2 pos) { w.player() = Player(w.hull(), pos); }

/// Shoots this one down.
void shoot_down(World& w, Enemy& e) {
    e.hp = 0.5f;
    Bullet b;
    b.pos = e.pos;
    b.radius = 4.0f;
    b.damage = 5.0f;
    w.add_bullet(b);
}

LoosePart adrift(int kind, Vec2 pos) {
    LoosePart p;
    p.kind = kind;
    p.pos = pos;
    return p;
}

/// Hands her the part of this kind.
void deliver(World& w, int kind) {
    LoosePart p = adrift(kind, w.player().position());
    yard(w).carried = p;
    move_to(w, wren(w).pos + Vec2{0.0f, 40.0f});
    tick(w);
}

}  // namespace

// ---------------------------------------------------------------- the plan

TEST_CASE("the acts weld every seam of the fifth ship once, and only the right wing needs parts") {
    const auto plans = wings().welds;
    REQUIRE(plans.size() == wings().acts.size());
    int next = 0;
    for (const WeldPlan& plan : plans) {
        CHECK(plan.first == next);
        CHECK(plan.seconds > 0.0f);
        next += plan.seams;
    }
    CHECK(next == static_cast<int>(Frame::kSeams.size()));
    CHECK_FALSE(plans[0].parts);
    CHECK(plans[1].parts);
    CHECK_FALSE(plans[2].parts);
    CHECK(plans[1].seams == LoosePart::kKinds);  // one of each
    CHECK(plans[0].seams == Frame::kWing);
    CHECK(plans[1].seams == Frame::kWing);
    for (int i = 0; i < next; ++i) {
        const Vec2 at = Frame::seam(i);
        CHECK(at.x > Welder::kReach);  // the ship can get to her from every side
        CHECK(at.x < kFieldWidth - Welder::kReach);
        CHECK(at.y < kFieldHeight - 150.0f);
    }
}

TEST_CASE("the script of an act starts over until its seams are done") {
    CHECK(mission_repeats(wings()));
    CHECK_FALSE(mission_repeats(*find_mission("home_field")));
}

// ---------------------------------------------------------------- welding

TEST_CASE("Wren welds one seam after another, and is slower than the plan only by her way to the next") {
    World w = scene();
    const WeldPlan& plan = wings().welds[0];
    CHECK(wren(w).pos.x == Frame::seam(0).x);
    run(w, 1.0f);
    CHECK(wren(w).working);
    CHECK(wren(w).welded == Approx(1.0f / plan.seconds).margin(0.002f));
    run(w, plan.seconds - 0.9f);
    CHECK(wren(w).seam == 1);
    CHECK_FALSE(wren(w).working);  // on her way
    CHECK(wren(w).welded == 0.0f);
    run(w, 1.2f);
    CHECK(wren(w).pos.x == Frame::seam(1).x);
    CHECK(wren(w).working);
    CHECK(w.mission()->act == 0);
    CHECK(yard(w).progress(plan) > 0.2f);
    CHECK(yard(w).progress(plan) < 0.4f);
}

TEST_CASE("an act ends with its last seam, and the mission with the last act") {
    World w = scene();
    for (int act = 0; act < 3; ++act) {
        INFO(act);
        const WeldPlan& plan = wings().welds[static_cast<std::size_t>(act)];
        REQUIRE(w.mission()->act == act);
        REQUIRE(wren(w).seam == plan.first);
        wren(w).seam = plan.first + plan.seams - 1;
        wren(w).parts = plan.parts ? plan.seams : 0;
        wren(w).pos = Frame::seam(wren(w).seam);
        wren(w).welded = 0.999f;
        run(w, 0.3f);
    }
    CHECK(w.mission_won());
    CHECK(w.mission()->loss == Loss::None);
    run(w, 1.0f);  // and nothing goes wrong as it flies
    CHECK(w.mission_won());
}

TEST_CASE("she walks from the left wing to the right one instead of jumping there") {
    World w = scene();
    wren(w).seam = 4;
    wren(w).pos = Frame::seam(4);
    wren(w).welded = 0.999f;
    run(w, 0.2f);
    REQUIRE(w.mission()->act == 1);
    CHECK(wren(w).seam == 5);
    CHECK(std::abs(wren(w).pos.x - Frame::seam(4).x) < 12.0f);
    CHECK(wren(w).pos.x > Frame::seam(4).x);
}

// ---------------------------------------------------------------- what stops her

TEST_CASE("a shot that comes close makes her stop, costs a patch, and is used up") {
    World w = scene();
    run(w, 1.0f);
    const float before = wren(w).welded;
    enemy_shot(w, wren(w).pos + Vec2{Welder::kRadius, 0.0f});
    tick(w);
    CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.from_player(); }));
    CHECK(wren(w).suit == Welder::kSuit - 1);
    CHECK(wren(w).stops == 1);
    CHECK(wren(w).hide > 0.0f);
    run(w, Welder::kHideSeconds - 0.2f);
    CHECK(wren(w).welded == Approx(before).margin(0.002f));  // what she has done stays done
    CHECK_FALSE(wren(w).working);
    run(w, 0.5f);
    CHECK(wren(w).working);
    CHECK(wren(w).welded > before);
}

TEST_CASE("a shot that passes her by does nothing, and neither do the ship's own") {
    World w = scene();
    run(w, 0.5f);
    enemy_shot(w, wren(w).pos + Vec2{Welder::kRadius + 8.0f, 0.0f});
    Bullet own;
    own.pos = wren(w).pos;
    own.radius = 4.0f;
    w.add_bullet(own);
    tick(w);
    CHECK(wren(w).stops == 0);
    CHECK(wren(w).suit == Welder::kSuit);
}

TEST_CASE("behind the wing and as she comes out again nothing hurts her") {
    World w = scene();
    run(w, 0.5f);
    enemy_shot(w, wren(w).pos);
    tick(w);
    REQUIRE(wren(w).stops == 1);
    for (int i = 0; i < 5; ++i) {
        run(w, Welder::kHideSeconds / 5.0f);
        enemy_shot(w, wren(w).pos);
    }
    run(w, 0.3f);
    enemy_shot(w, wren(w).pos);  // she is out, with a moment of grace
    tick(w);
    CHECK(wren(w).hide == 0.0f);
    CHECK(wren(w).stops == 1);
    run(w, Welder::kPeekSeconds);
    enemy_shot(w, wren(w).pos);
    tick(w);
    CHECK(wren(w).stops == 2);
}

TEST_CASE("a machine that flies into her stops her too") {
    World w = scene();
    run(w, 0.5f);
    put(w, EnemyKind::Tank, wren(w).pos);
    tick(w);
    CHECK(wren(w).stops == 1);
}

TEST_CASE("two shots at once are one stop") {
    World w = scene();
    run(w, 0.5f);
    enemy_shot(w, wren(w).pos);
    enemy_shot(w, wren(w).pos + Vec2{6.0f, 0.0f});
    tick(w);
    CHECK(wren(w).stops == 1);
    CHECK(wren(w).suit == Welder::kSuit - 1);
}

TEST_CASE("a thief or a raider that flies past her does not stop her by that alone") {
    for (const EnemyKind kind : {EnemyKind::Thief, EnemyKind::Raider}) {
        World w = scene(2);
        run(w, 0.5f);
        put(w, kind, wren(w).pos);
        tick(w);
        CHECK(wren(w).stops == 0);
    }
}

TEST_CASE("each finished seam mends a patch, and a new act all of them") {
    World w = scene();
    run(w, 0.5f);
    wren(w).suit = 4;
    wren(w).welded = 0.999f;
    run(w, 0.3f);
    CHECK(wren(w).seam == 1);
    CHECK(wren(w).suit == 5);
    wren(w).seam = 2;
    wren(w).pos = Frame::seam(2);
    wren(w).suit = Welder::kSuit;
    wren(w).welded = 0.999f;
    run(w, 0.3f);
    CHECK(wren(w).suit == Welder::kSuit);  // there are no more than that
    wren(w).seam = 4;
    wren(w).pos = Frame::seam(4);
    wren(w).suit = 2;
    wren(w).welded = 0.999f;
    run(w, 0.3f);
    REQUIRE(w.mission()->act == 1);
    CHECK(wren(w).suit == Welder::kSuit);
}

TEST_CASE("without a patch left she has to come in, and the mission is lost") {
    World w = scene();
    run(w, 0.5f);
    wren(w).suit = 1;
    enemy_shot(w, wren(w).pos);
    tick(w);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::WrenIn);
    CHECK(mission_loss_text(Loss::WrenIn) == "WREN HAD TO COME IN");
    const int suit = wren(w).suit;
    enemy_shot(w, wren(w).pos);
    run(w, 1.0f);
    CHECK(wren(w).suit == suit);  // it is decided
}

TEST_CASE("a hit on her suit says how many patches are left, whatever else it costs") {
    const auto hit = [](World& w) {
        wren(w).hide = wren(w).peek = 0.0f;
        enemy_shot(w, wren(w).pos);
        tick(w);
    };
    World w = scene();
    run(w, 0.5f);
    hit(w);
    CHECK(w.mission()->radio == cue_call("both_wings", Cue::WrenHides));
    wren(w).suit = Welder::kLow + 1;
    wren(w).stops = MissionBonus::kStops;  // and this one takes the bonus as well
    hit(w);
    CHECK(wren(w).suit == Welder::kLow);
    CHECK(w.mission()->bonus_missed);
    CHECK(w.mission()->radio == cue_call("both_wings", Cue::SuitLow));
    CHECK(cue_call("both_wings", Cue::SuitLow)->text.find("TWO PATCHES") != std::string_view::npos);
    CHECK(Welder::kLow == 2);

    // With that said once before, the bonus has its line.
    World again = scene();
    run(again, 0.5f);
    wren(again).suit = Welder::kLow + 1;
    hit(again);
    REQUIRE(again.mission()->radio == cue_call("both_wings", Cue::SuitLow));
    wren(again).suit = Welder::kLow + 1;
    wren(again).stops = MissionBonus::kStops;
    hit(again);
    CHECK(again.mission()->radio == mishap_call("both_wings"));
}

TEST_CASE("the bonus allows her so many stops and no more") {
    World w = scene();
    run(w, 0.5f);
    wren(w).stops = MissionBonus::kStops - 1;
    enemy_shot(w, wren(w).pos);
    tick(w);
    CHECK(wren(w).stops == MissionBonus::kStops);
    CHECK_FALSE(w.mission()->bonus_missed);
    CHECK(wings().bonus.text.find(std::to_string(MissionBonus::kStops)) != std::string_view::npos);
    wren(w).hide = wren(w).peek = 0.0f;
    enemy_shot(w, wren(w).pos);
    tick(w);
    CHECK(w.mission()->bonus_missed);
    CHECK(w.mission()->radio == mishap_call("both_wings"));
}

// ---------------------------------------------------------------- whom they shoot at

TEST_CASE("a machine near Wren shoots at her unless the ship is closer") {
    World w = scene();
    move_to(w, {520.0f, 820.0f});
    const Vec2 from = wren(w).pos + Vec2{0.0f, -200.0f};
    REQUIRE(w.welder_target(from));
    CHECK(w.welder_target(from)->x == wren(w).pos.x);
    move_to(w, from + Vec2{120.0f, 0.0f});
    CHECK_FALSE(w.welder_target(from));
    move_to(w, {520.0f, 820.0f});
    CHECK_FALSE(w.welder_target(wren(w).pos + Vec2{0.0f, -Welder::kDrawsFire - 5.0f}));  // too far to see her
    wren(w).hide = 1.0f;
    CHECK_FALSE(w.welder_target(from));
}

TEST_CASE("the shots themselves go for her") {
    World w = scene();
    run(w, 0.5f);
    move_to(w, {40.0f, 860.0f});
    Enemy& e = put(w, EnemyKind::Fighter, wren(w).pos + Vec2{-120.0f, -210.0f});
    e.target_y = e.pos.y;
    e.fire_timer = 0.01f;
    e.facing = Enemy::kDown;
    e.vel = {};
    tick(w);
    run(w, 0.1f);
    const auto shot = std::ranges::find_if(w.bullets(), [](const Bullet& b) { return !b.from_player(); });
    REQUIRE(shot != w.bullets().end());
    const Vec2 way = (wren(w).pos - shot->pos).normalized();
    const Vec2 heading = shot->vel.normalized();
    CHECK(way.x * heading.x + way.y * heading.y > 0.95f);
}

TEST_CASE("nobody is outside in the other missions") {
    World w(Hull::Lance, 3);
    w.begin_mission(*find_mission("home_field"));
    CHECK(w.welder() == nullptr);
    CHECK_FALSE(w.welder_target({300.0f, 400.0f}));
}

TEST_CASE("once the ship is lost they shoot at Wren, however close the wreck is") {
    World w = scene();
    run(w, 0.5f);
    const Vec2 from = wren(w).pos + Vec2{0.0f, -200.0f};
    move_to(w, from);
    REQUIRE_FALSE(w.welder_target(from));
    while (w.player().alive()) {
        enemy_shot(w, w.player().position());
        run(w, 0.05f, false);
    }
    CHECK(w.welder_target(from));
}

// ---------------------------------------------------------------- the parts

TEST_CASE("the right wing waits for its parts") {
    World w = scene(1);
    run(w, 3.0f);
    CHECK_FALSE(wren(w).working);
    CHECK(wren(w).welded == 0.0f);
    deliver(w, 3);
    CHECK(wren(w).parts == 1);
    CHECK_FALSE(yard(w).carried);
    run(w, 1.0f);
    CHECK(wren(w).working);
    run(w, wings().welds[1].seconds + 1.0f);
    CHECK(wren(w).seam == 6);
    CHECK_FALSE(wren(w).working);  // and that was for one seam
}

TEST_CASE("she takes parts ahead of time") {
    World w = scene(1);
    run(w, 0.5f);
    deliver(w, 0);
    deliver(w, 1);
    CHECK(wren(w).parts == 2);
    run(w, wings().welds[1].seconds + 2.0f);
    CHECK(wren(w).seam == 6);
    CHECK(wren(w).working);
}

TEST_CASE("parts drift past in the second act only, and none is left over from it") {
    for (const int act : {0, 2}) {
        World w = scene(act, false);
        run(w, World::kMissionIntroSeconds + Yard::kFirstPart + 2.0f);
        CHECK(yard(w).loose.empty());
    }
    World w = scene(1);
    run(w, 0.5f);
    move_to(w, {60.0f, 860.0f});
    yard(w).carried = adrift(1, w.player().position());
    yard(w).loose = {adrift(2, {200.0f, 300.0f})};
    wren(w).seam = 9;
    wren(w).pos = Frame::seam(9);
    wren(w).parts = 5;
    wren(w).welded = 0.999f;
    run(w, 0.2f);
    REQUIRE(w.mission()->act == 2);
    CHECK(yard(w).loose.empty());
    CHECK_FALSE(yard(w).carried);
}

TEST_CASE("she takes a part only from close by, and it pays") {
    World w = scene(1);
    run(w, 0.5f);
    yard(w).carried = adrift(1, {});
    move_to(w, wren(w).pos + Vec2{0.0f, Welder::kReach + 3.0f});
    tick(w);
    CHECK(wren(w).parts == 0);
    REQUIRE(yard(w).carried);
    const auto score = w.score();
    move_to(w, wren(w).pos + Vec2{0.0f, Welder::kReach - 3.0f});
    tick(w);
    CHECK(wren(w).parts == 1);
    CHECK(w.score() == score + 200);
    CHECK(w.mission()->radio == cue_call("both_wings", Cue::PartGiven));
    wren(w).welded = 0.999f;
    run(w, 0.3f);
    REQUIRE(wren(w).seam == 6);
    CHECK(w.score() == score + 500);
}

TEST_CASE("a tractor module draws in a part, but only one, and not at once after a hit") {
    const Outfit plain = stock_outfit(Hull::Lance);
    Outfit pulls = plain;
    pulls.parts.at(6) = standard_part(PartKind::Module, 0, 3);
    for (const bool tractor : {false, true}) {
        World w(Hull::Lance, 11, 1, tractor ? pulls : plain);
        w.set_auto_restart(false);
        w.resume_mission(wings(), {.act = 1});
        w.set_spawning(false);
        yard(w).timer = 1000.0f;
        run(w, 0.5f);
        const Vec2 at{100.0f, 300.0f};
        const auto beside = [&](float free) {
            move_to(w, at);
            yard(w).loose = {adrift(1, at + Vec2{60.0f, 0.0f})};
            yard(w).loose[0].free = free;
        };
        beside(0.0f);
        run(w, 0.1f);
        CHECK((yard(w).loose.empty() || yard(w).loose[0].pos.x < at.x + 59.0f) == tractor);
        beside(0.8f);
        run(w, 0.1f);
        CHECK(yard(w).loose.at(0).pos.x == at.x + 60.0f);
        yard(w).carried = adrift(0, at);
        beside(0.0f);
        run(w, 0.5f);
        CHECK(yard(w).loose.at(0).pos.x == at.x + 60.0f);  // it has one on the rope
        yard(w).carried.reset();
        w.set_dives(true);
        const auto dive = [&](int ticks, bool down) {
            for (int i = 0; i < ticks; ++i) {
                PlayerInput in;
                in.dive = down;
                w.tick(in);
            }
        };
        dive(48, true);
        beside(0.0f);
        dive(12, true);
        REQUIRE(w.dive().below());
        CHECK(yard(w).loose.at(0).pos.x == at.x + 60.0f);  // it is on the field, and the ship isn't
        yard(w).loose.clear();
        dive(120, false);
        beside(0.0f);
        while (w.player().alive()) {
            enemy_shot(w, w.player().position());
            run(w, 0.05f, false);
        }
        yard(w).carried.reset();
        yard(w).loose = {adrift(1, at + Vec2{60.0f, 0.0f})};
        run(w, 0.1f, false);
        CHECK(yard(w).loose.at(0).pos.x == at.x + 60.0f);  // and there is nobody to pull

        World lost(Hull::Lance, 11, 1, tractor ? pulls : plain);
        lost.set_auto_restart(false);
        lost.resume_mission(wings(), {.act = 1});
        lost.set_spawning(false);
        yard(lost).timer = 1000.0f;
        run(lost, 0.5f);
        wren(lost).suit = 1;
        enemy_shot(lost, wren(lost).pos);
        tick(lost);
        REQUIRE(lost.mission()->outcome == Outcome::Lost);
        move_to(lost, at);
        yard(lost).loose = {adrift(1, at + Vec2{60.0f, 0.0f})};
        tick(lost);
        REQUIRE(lost.player().alive());
        CHECK(yard(lost).loose.at(0).pos.x == at.x + 60.0f);
    }
}

TEST_CASE("the ship catches a part, one at a time, and is slower with it") {
    World w = scene(1);
    run(w, 0.5f);
    move_to(w, {100.0f, 300.0f});
    PlayerInput right;
    right.move = {1.0f, 0.0f};
    run(w, 0.5f, true, right);
    const float fast = w.player().velocity().x;
    yard(w).loose = {adrift(0, w.player().position()), adrift(1, w.player().position())};
    tick(w);
    REQUIRE(yard(w).carried);
    CHECK(w.mission()->radio == cue_call("both_wings", Cue::PartCaught));
    CHECK(yard(w).loose.size() == 1);
    run(w, 0.6f, true, right);
    CHECK(w.player().velocity().x == Approx(fast * Yard::kLoaded).margin(1.0f));
    CHECK((yard(w).carried->pos - w.player().position()).length() < 90.0f);
    CHECK(yard(w).loose.size() == 1);
}

TEST_CASE("a hit on the hull shakes the part off, and it can be caught again") {
    World w = scene(1);
    run(w, 0.5f);
    move_to(w, {110.0f, 300.0f});
    yard(w).carried = adrift(2, {110.0f, 340.0f});
    run(w, 1.0f);
    REQUIRE(yard(w).carried);
    enemy_shot(w, w.player().position());
    run(w, 0.1f, false);
    REQUIRE(w.mission()->hull_hits == 1);
    CHECK_FALSE(yard(w).carried);
    REQUIRE(yard(w).loose.size() == 1);
    CHECK(yard(w).loose[0].kind == 2);
    CHECK(yard(w).loose[0].free > 0.0f);
    move_to(w, yard(w).loose[0].pos);
    tick(w);
    CHECK_FALSE(yard(w).carried);  // not at once
    run(w, LoosePart::kFree);
    yard(w).loose[0].pos = w.player().position();
    tick(w);
    CHECK(yard(w).carried);
}

TEST_CASE("a ship that is lost lets go of its part") {
    World w = scene(1);
    run(w, 0.5f);
    move_to(w, {110.0f, 300.0f});
    yard(w).carried = adrift(4, {110.0f, 340.0f});
    while (w.player().alive()) {
        enemy_shot(w, w.player().position());
        run(w, 0.05f, false);
        if (w.player().alive()) {
            yard(w).carried = adrift(4, w.player().position());
        }
    }
    run(w, 0.1f, false);
    CHECK_FALSE(yard(w).carried);
}

TEST_CASE("the last ship lets go of its part too") {
    World w = scene(1);
    run(w, 0.5f);
    while (w.mission()->outcome == Outcome::Flying) {
        if (w.player().alive()) {
            yard(w).loose.clear();
            yard(w).carried = adrift(4, w.player().position());
            enemy_shot(w, w.player().position());
        }
        run(w, 0.05f, false);
    }
    CHECK_FALSE(yard(w).carried);
    CHECK(yard(w).loose.size() == 1);
}

TEST_CASE("every part comes, one of each kind, and those that are missed come again") {
    World w = scene(1, false);
    std::set<int> kinds;
    run(w, World::kMissionIntroSeconds + Yard::kFirstPart + 0.2f);
    REQUIRE(yard(w).loose.size() == 1);
    CHECK(yard(w).loose[0].pos.y < 0.0f);
    run(w, Yard::kPartGap * 3.0f);
    CHECK(yard(w).loose.size() == Yard::kAdrift);  // no more than that at once
    CHECK(yard(w).loose[0].kind != yard(w).loose[1].kind);
    run(w, 30.0f);
    CHECK_FALSE(yard(w).loose.empty());  // the first two are long gone
    for (int i = 0; i < 5; ++i) {
        for (int k = 0; k < 5000 && yard(w).loose.empty(); ++k) {
            run(w, 0.01f);
        }
        REQUIRE_FALSE(yard(w).loose.empty());
        const int kind = yard(w).loose[0].kind;
        CHECK(kinds.insert(kind).second);
        yard(w).loose.erase(yard(w).loose.begin());
        deliver(w, kind);
        move_to(w, {40.0f, 860.0f});
    }
    CHECK(kinds.size() == 5);
    yard(w).loose.clear();
    wren(w).welded = 0.0f;
    run(w, Yard::kPartGap * 2.0f);
    CHECK(yard(w).loose.empty());  // she has them all
}

TEST_CASE("a sixth part is one too many") {
    World w = scene(1);
    run(w, 0.5f);
    for (int i = 0; i < 5; ++i) {
        deliver(w, i);
    }
    REQUIRE(wren(w).parts == 5);
    deliver(w, 0);
    CHECK(wren(w).parts == 5);
    CHECK(yard(w).carried);
}

TEST_CASE("the parts that thieves have count among those adrift") {
    World w = scene(1, false);
    w.mission()->station.guns.clear();
    run(w, World::kMissionIntroSeconds + 1.0f);
    move_to(w, {40.0f, 850.0f});
    for (int i = 0; i < Yard::kAdrift; ++i) {
        put(w, EnemyKind::Thief, {200.0f + 100.0f * static_cast<float>(i), 860.0f}, 1.0f).loot = i;
    }
    run(w, Yard::kPartGap);
    REQUIRE(w.enemies().size() == Yard::kAdrift);
    CHECK(yard(w).loose.empty());
}

TEST_CASE("the part on the rope counts among those adrift too") {
    World w = scene(1, false);
    run(w, World::kMissionIntroSeconds + 1.0f);
    move_to(w, {40.0f, 850.0f});
    yard(w).carried = adrift(0, {40.0f, 850.0f});
    yard(w).loose = {adrift(1, {300.0f, 200.0f})};
    run(w, Yard::kPartGap + 1.0f);
    REQUIRE(yard(w).carried);
    CHECK(yard(w).loose.size() == Yard::kAdrift - 1);
}

TEST_CASE("parts drift all the way down inside the field") {
    for (unsigned seed = 1; seed < 40; ++seed) {
        World w(Hull::Lance, seed);
        w.set_auto_restart(false);
        w.resume_mission(wings(), {.act = 1});
        w.set_spawning(false);
        move_to(w, {seed % 2 == 0 ? 60.0f : 540.0f, 850.0f});
        for (int i = 0; i < 120 * 24; ++i) {
            tick(w);
            for (const LoosePart& p : yard(w).loose) {
                REQUIRE(p.pos.x > 0.0f);
                REQUIRE(p.pos.x < kFieldWidth);
            }
        }
    }
}

// ---------------------------------------------------------------- the thieves

TEST_CASE("a thief hooks a part and climbs away with it, and lets go when it is shot") {
    World w = scene(1);
    run(w, 0.5f);
    move_to(w, {540.0f, 850.0f});
    w.mission()->station.guns.clear();  // the left wing's would shoot it
    yard(w).loose = {adrift(3, {200.0f, 300.0f})};
    put(w, EnemyKind::Thief, {120.0f, 280.0f}, -1.0f);
    run(w, 3.0f);
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies()[0].loot == 3);
    CHECK(w.mission()->radio == cue_call("both_wings", Cue::PartStolen));
    CHECK(yard(w).loose.empty());
    const float y = w.enemies()[0].pos.y;
    run(w, 0.5f);
    CHECK(w.enemies()[0].pos.y < y);
    const Vec2 at = w.enemies()[0].pos;
    shoot_down(w, w.enemies()[0]);
    tick(w);
    REQUIRE(yard(w).loose.size() == 1);
    CHECK(yard(w).loose[0].kind == 3);
    CHECK((yard(w).loose[0].pos - at).length() < 20.0f);
}

TEST_CASE("a part that a thief gets away with turns up again") {
    World w = scene(1, false);
    w.mission()->station.guns.clear();  // the left wing's would shoot it
    yard(w).timer = 0.2f;
    move_to(w, {40.0f, 850.0f});
    Enemy& e = put(w, EnemyKind::Thief, {300.0f, 120.0f}, 1.0f);
    e.loot = 0;
    run(w, 0.5f);
    CHECK(std::ranges::none_of(yard(w).loose, [](const LoosePart& p) { return p.kind == 0; }));  // it has that one
    for (int i = 0; i < 1000 && !w.enemies().empty(); ++i) {
        run(w, 0.02f);
    }
    REQUIRE(w.enemies().empty());
    yard(w).loose.clear();
    run(w, Yard::kPartGap + 0.2f);
    REQUIRE_FALSE(yard(w).loose.empty());
    CHECK(yard(w).loose[0].kind == 0);
}

TEST_CASE("a thief hooks a part at the edge from inside the field") {
    for (const float side : {-1.0f, 1.0f}) {
        World w = scene(1);
        run(w, 0.5f);
        w.mission()->station.guns.clear();
        move_to(w, {300.0f, 850.0f});
        LoosePart p = adrift(3, {side < 0.0f ? 8.0f : kFieldWidth - 8.0f, 300.0f});
        yard(w).loose = {p};
        put(w, EnemyKind::Thief, {300.0f, 280.0f}, side);
        for (int i = 0; i < 120 * 5 && w.enemies()[0].loot < 0; ++i) {
            run(w, 0.008f);
            REQUIRE(w.enemies()[0].pos.x > 20.0f);
            REQUIRE(w.enemies()[0].pos.x < kFieldWidth - 20.0f);
        }
        CHECK(w.enemies()[0].loot == 3);
    }
}

TEST_CASE("thieves that are still outside as the wing is done turn back") {
    World w = scene(1);
    run(w, 0.5f);
    w.mission()->station.guns.clear();
    put(w, EnemyKind::Thief, {-78.0f, 300.0f}, -1.0f).fleeing = true;
    put(w, EnemyKind::Thief, {kFieldWidth + 78.0f, 300.0f}, 1.0f).fleeing = true;
    put(w, EnemyKind::Thief, {28.0f, 300.0f}, 1.0f).fleeing = true;
    put(w, EnemyKind::Thief, {10.0f, 500.0f}, 1.0f).fleeing = true;  // half in already
    run(w, 0.05f);
    REQUIRE(w.enemies().size() == 2);
    const auto score = w.score();
    for (int i = 0; i < 120; ++i) {
        std::array<Vec2, 2> before{w.enemies()[0].pos, w.enemies()[1].pos};
        tick(w);
        REQUIRE(w.enemies().size() == 2);
        REQUIRE(w.enemies()[0].pos.x >= 26.0f);
        REQUIRE(w.enemies()[1].pos.x == Approx(10.0f).margin(0.5f));
        for (std::size_t k = 0; k < 2; ++k) {
            REQUIRE(((w.enemies()[k].pos - before[k]) * 120.0f - w.enemies()[k].vel).length() < 1.0f);
        }
    }
    CHECK(w.score() == score);
    CHECK(yard(w).loose.empty());
}

TEST_CASE("what flies in the yard has the speed that the guns of the wings aim by") {
    for (const EnemyKind kind : {EnemyKind::Thief, EnemyKind::Raider}) {
        World w = scene(2);
        run(w, 0.5f);
        w.mission()->station.guns.clear();
        put(w, kind, {120.0f, 280.0f}, 1.0f);
        yard(w).loose = {adrift(3, {420.0f, 350.0f})};
        for (int i = 0; i < 100; ++i) {
            const Vec2 before = w.enemies()[0].pos;
            tick(w);
            const Vec2 went = (w.enemies()[0].pos - before) * 120.0f;
            REQUIRE((went - w.enemies()[0].vel).length() < 1.0f);
        }
        CHECK(w.enemies()[0].vel.length() > 40.0f);
    }
    World waits = scene(1);
    run(waits, 0.5f);
    waits.mission()->station.guns.clear();
    put(waits, EnemyKind::Thief, {300.0f, 100.0f}, 1.0f);
    for (int i = 0; i < 60; ++i) {
        const Vec2 before = waits.enemies()[0].pos;
        tick(waits);
        REQUIRE(((waits.enemies()[0].pos - before) * 120.0f - waits.enemies()[0].vel).length() < 1.0f);
    }
    CHECK(waits.enemies()[0].vel.length() > 40.0f);
}

TEST_CASE("a thief with nothing to steal goes home in the end") {
    World w = scene(1);
    move_to(w, {540.0f, 850.0f});
    w.mission()->station.guns.clear();  // the left wing's would shoot it
    put(w, EnemyKind::Thief, {120.0f, 280.0f}, -1.0f);
    run(w, World::kThiefPatience + 12.0f);
    CHECK(w.enemies().empty());
}

TEST_CASE("a thief on its way with a part when the wing is done leaves without it") {
    World w = scene(1);
    run(w, 0.5f);
    w.mission()->station.guns.clear();  // the left wing's would shoot it
    Enemy& e = put(w, EnemyKind::Thief, {300.0f, 400.0f}, 1.0f);
    e.loot = 2;
    wren(w).seam = 9;
    wren(w).pos = Frame::seam(9);
    wren(w).parts = 5;
    wren(w).welded = 0.999f;
    run(w, 0.2f);
    REQUIRE(w.mission()->act == 2);
    REQUIRE_FALSE(w.enemies().empty());
    CHECK(w.enemies()[0].loot == -1);
    shoot_down(w, w.enemies()[0]);
    tick(w);
    CHECK(yard(w).loose.empty());
}

// ---------------------------------------------------------------- the raiders

TEST_CASE("a raider on her line stops the weld, and hurts her if it is left there") {
    World w = scene(2);
    run(w, 1.0f);
    move_to(w, {540.0f, 850.0f});
    REQUIRE(wren(w).working);
    put(w, EnemyKind::Raider, wren(w).pos + Vec2{66.0f, -46.0f}, 1.0f);
    run(w, 0.2f);
    CHECK(yard(w).cut);
    CHECK(w.enemies()[0].cutting);
    const float left = wren(w).welded;
    run(w, Yard::kTorchSeconds - 0.6f);
    CHECK(wren(w).welded == Approx(left).margin(0.001f));
    CHECK(wren(w).stops == 0);
    run(w, 0.6f);
    CHECK(wren(w).stops == 1);
    run(w, Yard::kTorchSeconds - 0.5f);
    CHECK(wren(w).stops == 1);
    run(w, 0.5f);
    CHECK(wren(w).stops == 2);  // and goes on
    shoot_down(w, w.enemies()[0]);
    run(w, Welder::kHideSeconds + 0.3f);
    CHECK_FALSE(yard(w).cut);
    CHECK(wren(w).working);
}

TEST_CASE("the raiders of a pair stay where the ship can see and shoot them, at every seam") {
    for (int seam = 0; seam < static_cast<int>(Frame::kSeams.size()); ++seam) {
        World w = scene(2);
        run(w, 0.2f);
        wren(w).seam = seam;
        wren(w).pos = Frame::seam(seam);
        move_to(w, {540.0f, 850.0f});
        put(w, EnemyKind::Raider, {-20.0f, 500.0f}, -1.0f);
        put(w, EnemyKind::Raider, {-40.0f, 520.0f}, 1.0f);
        run(w, 4.5f);
        REQUIRE(w.enemies().size() == 2);
        for (const Enemy& e : w.enemies()) {
            CHECK(e.targetable());
            CHECK(e.pos.x > 20.0f);
            CHECK(e.pos.x < kFieldWidth - 20.0f);
        }
        CHECK((w.enemies()[0].pos - w.enemies()[1].pos).length() > 40.0f);
    }
}

// ---------------------------------------------------------------- the guns of the wings

TEST_CASE("each wing that is on brings its gun") {
    for (int act = 0; act < 3; ++act) {
        World w = scene(act);
        REQUIRE(w.mission()->station.guns.size() == 2);
        CHECK(w.mission()->station.guns_on() == act);
        CHECK(w.mission()->station.guns[0].pos.x < Frame::kPos.x);
        CHECK(w.mission()->station.guns[1].pos.x > Frame::kPos.x);
        run(w, 1.0f);
        CHECK(w.mission()->station.guns_on() == act);  // nobody mends those
    }
    World w = scene(1);
    move_to(w, {540.0f, 850.0f});
    Enemy& e = put(w, EnemyKind::Tank, w.mission()->station.guns[0].pos + Vec2{0.0f, -260.0f});
    const float hp = e.hp;
    run(w, 2.0f);
    REQUIRE_FALSE(w.enemies().empty());
    CHECK(w.enemies()[0].hp < hp);
}

// ---------------------------------------------------------------- the whole of it

TEST_CASE("an act tried again starts with what the acts before it have built") {
    World w = scene(2);
    CHECK(wren(w).seam == 10);
    CHECK(wren(w).pos.x == Frame::seam(10).x);
    CHECK(wren(w).suit == Welder::kSuit);
    CHECK(w.mission()->retried);
}

TEST_CASE("the first wing makes Wren call out, over the line that the act opens with") {
    World w = scene();
    wren(w).seam = 4;
    wren(w).pos = Frame::seam(4);
    wren(w).welded = 0.999f;
    run(w, 0.2f);
    REQUIRE(w.mission()->act == 1);
    REQUIRE(w.mission()->radio != nullptr);
    CHECK(w.mission()->radio->text.find("LEFT WING") != std::string_view::npos);
    CHECK(w.mission()->radio_next == radio_call("both_wings", 4));
}

TEST_CASE("an attempt that ends with Wren coming in says so") {
    Attempt a;
    a.mission = "both_wings";
    a.loss = Loss::WrenIn;
    CHECK(format_attempt(a, "now").find("wren_in") != std::string::npos);
}

TEST_CASE("the demo pilot gets the wings on, and leaving Wren alone loses her") {
    World w(Hull::Wisp, 537);
    w.set_auto_restart(false);
    w.begin_mission(wings());
    for (int i = 0; i < 120 * 500 && w.mission()->outcome == Outcome::Flying; ++i) {
        w.tick(demo_input(w, DemoAim::Free));
    }
    CHECK(w.mission_won());
    World alone(Hull::Lance, 5);
    alone.set_auto_restart(false);
    alone.begin_mission(wings());
    for (int i = 0; i < 120 * 300 && alone.mission()->outcome == Outcome::Flying; ++i) {
        move_to(alone, {560.0f, 860.0f});
        alone.player().make_invulnerable(0.05f);
        alone.tick({});
    }
    CHECK(alone.mission()->loss == Loss::WrenIn);
}
