// Bring It Back: Bear on the end of a line, what he is swung into, the raiders who cut it, and Kane's mines.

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

const MissionSpec& bring() {
    const MissionSpec* spec = find_mission("bring_it_back");
    REQUIRE(spec != nullptr);
    return *spec;
}

Tow& tow(World& w) { return w.mission()->tow; }

/// An act of it with nobody coming and nothing in the way, for setting up exact scenes.
World scene(int act = 1, Hull hull = Hull::Lance) {
    World w(hull, 11);
    w.set_auto_restart(false);
    if (act == 0) {
        w.begin_mission(bring());
    } else {
        w.resume_mission(bring(), {.act = act});
    }
    w.set_spawning(false);
    tow(w).rock_timer = tow(w).mine_timer = 1000.0f;
    return w;
}

/// `safe` keeps the ship from harm meanwhile.
void run(World& w, float seconds, const PlayerInput& in = {}, bool safe = true) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        if (safe) {
            w.player().make_invulnerable(0.05f);
        }
        w.tick(in);
    }
}

PlayerInput go(Vec2 way) {
    PlayerInput in;
    in.move = way;
    return in;
}

/// The words that open an act only go by while the waves run.
void pass_intro(World& w) {
    w.set_spawning(true);
    while (w.wave().phase == World::WavePhase::Intro) {
        run(w, kTick);
    }
    w.set_spawning(false);
    w.enemies().clear();
}

/// Past the words that open the act, with Bear hanging still under the ship.
World flying(int act = 1, Hull hull = Hull::Lance) {
    World w = scene(act, hull);
    pass_intro(w);
    w.player().teleport({300.0f, 500.0f}, World::play_bounds());
    Tow& t = tow(w);
    t.end = {300.0f, 500.0f};
    t.pos = {300.0f, 500.0f + Tow::kLine * 0.8f};
    t.vel = {};
    t.hooked = true;
    w.mission()->radio = nullptr;
    return w;
}

/// Bear alone, a long way from the ship: cut off a moment ago.
World adrift(Vec2 at = {150.0f, 250.0f}) {
    World w = flying();
    Tow& t = tow(w);
    t.hooked = false;
    t.adrift = true;
    t.pos = at;
    return w;
}

float gap(World& w) { return (tow(w).pos - w.player().position()).length(); }

TowHazard rock_at(Vec2 pos, float radius = 24.0f) {
    TowHazard h;
    h.pos = pos;
    h.radius = radius;
    h.hp = radius * TowHazard::kRockHp;
    return h;
}

/// A whole row of mines, hanging still.
void row_at(World& w, float y, int row = 1) {
    for (int i = 0; i < 10; ++i) {
        TowHazard h;
        h.mine = true;
        h.row = row;
        h.pos = {30.0f + TowHazard::kMineApart * static_cast<float>(i), y};
        tow(w).hazards.push_back(h);
    }
}

int mines(World& w) {
    return static_cast<int>(std::ranges::count_if(tow(w).hazards, [](const TowHazard& h) { return h.mine && !h.gone; }));
}

void shot(World& w, Vec2 pos, bool ours, float damage = 5.0f) {
    Bullet b;
    if (!ours) {
        b.kind = BulletKind::EnemyOrb;
    }
    b.pos = pos;
    b.radius = 4.0f;
    b.damage = damage;
    w.add_bullet(b);
}

/// A raider beside the middle of the line, from the side `phase`.
void raider(World& w, float phase) {
    w.spawn_enemy(EnemyKind::Raider, tow(w).middle() - Vec2{phase * 27.0f, 0.0f}, phase);
    w.enemies().back().hp = 1000.0f;
}

bool said(const World& w, Cue cue) { return ((w.mission()->said >> static_cast<unsigned>(cue)) & 1U) != 0; }

void lose_ship(World& w) {
    while (w.player().alive()) {
        shot(w, w.player().position(), false);
        w.tick({});
    }
}

}  // namespace

// ---------------------------------------------------------------- the plan

TEST_CASE("each act of the tow has its own trouble: rocks, cutters, mines") {
    const MissionSpec& spec = bring();
    REQUIRE(spec.tows.size() == spec.acts.size());
    CHECK(spec.tows[0].rocks > 0.0f);
    CHECK(spec.tows[0].mines == 0.0f);
    CHECK(spec.tows[1].rocks > 0.0f);
    CHECK(spec.tows[2].mines > 0.0f);
    const auto raids = [&](std::size_t from, std::size_t to) {
        int n = 0;
        for (std::size_t i = from; i < to; ++i) {
            n += static_cast<int>(std::ranges::count(spec.waves[i].groups, Formation::RaidPair, &WaveGroup::formation));
        }
        return n;
    };
    CHECK(raids(0, 4) == 0);
    CHECK(raids(4, 8) >= 5);
    CHECK(raids(8, 12) >= 2);
    float all = 0.0f;
    for (const TowPlan& plan : spec.tows) {
        all += plan.seconds;
    }
    CHECK(all >= 280.0f);
    CHECK(all <= 340.0f);
}

TEST_CASE("nobody is on a line in the other missions, or once it is over") {
    for (const MissionSpec& spec : missions()) {
        INFO(spec.id);
        World w(Hull::Lance, 3);
        w.begin_mission(spec);
        CHECK((w.towed() != nullptr) == (spec.kind == MissionKind::Tow));
        CHECK((spec.kind == MissionKind::Tow) == !spec.tows.empty());
    }
    World w = flying();
    w.mission()->outcome = Outcome::Won;
    CHECK(w.towed() == nullptr);
}

// ---------------------------------------------------------------- the line

TEST_CASE("Bear waits where he broke down until the ship is close enough to hook him") {
    World w = scene(0);
    pass_intro(w);
    run(w, 2.0f);
    CHECK_FALSE(tow(w).hooked);
    CHECK(tow(w).hauled == 0.0f);  // nothing counts without him
    CHECK(w.mission()->outcome == Outcome::Flying);  // and there is no hurry yet
    const Vec2 at = tow(w).pos;
    w.player().teleport(at + Vec2{0.0f, Tow::kHook + 6.0f}, World::play_bounds());
    run(w, kTick);
    CHECK_FALSE(tow(w).hooked);
    w.player().teleport(at + Vec2{0.0f, Tow::kHook - 4.0f}, World::play_bounds());
    run(w, kTick);
    CHECK(tow(w).hooked);
    CHECK(said(w, Cue::Hooked));
    CHECK_FALSE(w.mission()->bonus_missed);
    run(w, 1.0f);
    CHECK(tow(w).hauled == Approx(1.0f).margin(0.05f));
}

TEST_CASE("the line never stretches, whichever way the ship pulls") {
    World w = flying();
    float furthest = 0.0f;
    float fastest = 0.0f;
    for (int i = 0; i < 1200; ++i) {
        const float a = static_cast<float>(i / 45) * 2.4f;
        run(w, kTick, go({std::cos(a), std::sin(a)}));
        furthest = std::max(furthest, gap(w));
        fastest = std::max(fastest, tow(w).vel.length());
        REQUIRE(tow(w).pos.x >= Tow::kMargin);
        REQUIRE(tow(w).pos.x <= World::kWidth - Tow::kMargin);
        REQUIRE(tow(w).pos.y >= Tow::kMargin);
        REQUIRE(tow(w).pos.y <= World::kHeight - Tow::kMargin);
    }
    CHECK(furthest <= Tow::kLine + 0.1f);
    CHECK(fastest > Tow::kSwing);
    CHECK(fastest <= Tow::kFastest);
    tow(w).vel = {2000.0f, 0.0f};
    run(w, kTick);
    CHECK(tow(w).vel.length() <= Tow::kFastest);
}

TEST_CASE("he hangs behind the way the ship goes, and goes on when it stops") {
    World w = flying();
    run(w, 1.0f, go({0.0f, -1.0f}));
    CHECK(tow(w).pos.y > w.player().position().y + Tow::kLine * 0.8f);
    // Then past him, and he is above.
    run(w, 1.6f, go({0.0f, 1.0f}));
    CHECK(tow(w).pos.y < w.player().position().y - Tow::kLine * 0.6f);

    World side = flying();
    run(side, 0.8f, go({1.0f, 0.0f}));
    const float speed = tow(side).vel.x;
    CHECK(speed > 100.0f);
    run(side, 0.15f);
    CHECK(tow(side).vel.x > speed * 0.5f);  // nothing out here stops him
}

TEST_CASE("left alone he hangs there: nothing pulls him down") {
    World w = flying();
    const Vec2 at = tow(w).pos;
    run(w, 3.0f);
    CHECK((tow(w).pos - at).length() < 3.0f);
}

TEST_CASE("the ship is slower with him behind it") {
    const auto way = [](bool hooked, Hull hull = Hull::Lance) {
        World w = flying(1, hull);
        tow(w).hooked = hooked;
        tow(w).pos = {300.0f, 860.0f};
        if (hooked) {
            tow(w).pos = {300.0f, 540.0f};
        }
        run(w, 0.8f, go({1.0f, 0.0f}));
        return w.player().position().x - 300.0f;
    };
    CHECK(way(true) < way(false) * 0.95f);
    CHECK(way(true) > way(false) * 0.7f);
    CHECK(way(true, Hull::Wisp) < way(false, Hull::Wisp) * 0.95f);
    CHECK(way(true, Hull::Aegis) == way(false, Hull::Aegis));  // she is heavy enough herself
}

// ---------------------------------------------------------------- the shield

TEST_CASE("his shield stops shots, goes out, and comes back once nothing hits him") {
    World w = flying();
    shot(w, tow(w).pos, false);
    run(w, kTick);
    CHECK(tow(w).shield == Approx(Tow::kCharge - 1.0f));
    CHECK(tow(w).hits == Tow::kHits);
    CHECK(w.bullets().empty());
    shot(w, tow(w).pos, true);  // the ship's own go past him
    run(w, kTick);
    CHECK(tow(w).shield == Approx(Tow::kCharge - 1.0f));

    tow(w).shield = 1.0f;
    shot(w, tow(w).pos, false);
    run(w, kTick);
    CHECK(tow(w).shield_down);
    CHECK(said(w, Cue::TowShieldDown));
    run(w, Tow::kCalm - 0.2f);
    CHECK(tow(w).shield == 0.0f);
    run(w, 0.2f + Tow::kCharge * Tow::kBack / Tow::kRecharge - 0.2f);
    CHECK(tow(w).shield_down);  // it has to fill up a little first
    run(w, 0.4f);
    CHECK_FALSE(tow(w).shield_down);
    run(w, 10.0f);
    CHECK(tow(w).shield == Tow::kCharge);
}

TEST_CASE("without it shots reach the ship, which is smaller, and enough of them end the mission") {
    World w = flying();
    tow(w).shield_down = true;
    tow(w).shield = 0.0f;
    tow(w).hits = 2;
    shot(w, tow(w).pos + Vec2{Tow::kHull + 8.0f, 0.0f}, false);
    run(w, kTick);
    CHECK(tow(w).hits == 2);
    shot(w, tow(w).pos, false);
    run(w, kTick);
    CHECK(tow(w).hits == 1);
    CHECK(w.mission()->outcome == Outcome::Flying);
    shot(w, tow(w).pos, false);
    run(w, kTick);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::BearDown);
}

TEST_CASE("a new act gives his hull back, but not the shield") {
    World w = flying();
    tow(w).hits = 3;
    tow(w).shield = 5.0f;
    tow(w).calm = 0.0f;
    tow(w).hauled = bring().tows[1].seconds;
    run(w, kTick);
    REQUIRE(w.mission()->act == 2);
    CHECK(tow(w).hits == Tow::kHits);
    CHECK(tow(w).shield == Approx(5.0f));
    CHECK(tow(w).hooked);
    CHECK(tow(w).hauled < 0.1f);
}

TEST_CASE("a machine shoots at Bear when he is closer than the ship") {
    for (const bool closer : {true, false}) {
        INFO(closer);
        World w = flying();
        const Vec2 from{100.0f, 300.0f};
        tow(w).pos = closer ? Vec2{190.0f, 420.0f} : Vec2{190.0f, 640.0f};
        w.player().teleport({190.0f, 530.0f}, World::play_bounds());
        tow(w).end = w.player().position();
        w.spawn_enemy(EnemyKind::Fighter, from);
        Enemy& e = w.enemies().back();
        e.target_y = from.y;
        e.fire_timer = 0.01f;
        e.facing = Enemy::kDown;
        e.vel = {};
        run(w, 0.1f);
        const auto fired = std::ranges::find_if(w.bullets(), [](const Bullet& b) { return !b.from_player(); });
        REQUIRE(fired != w.bullets().end());
        const Vec2 at = closer ? tow(w).pos : w.player().position();
        const Vec2 way = (at - fired->pos).normalized();
        const Vec2 heading = fired->vel.normalized();
        CHECK(way.x * heading.x + way.y * heading.y > 0.985f);
    }
}

// ---------------------------------------------------------------- swinging

TEST_CASE("swung fast enough he breaks a small machine and his shield keeps its charge") {
    for (const bool fast : {true, false}) {
        INFO(fast);
        World w = flying();
        tow(w).pos = {300.0f, 440.0f};
        tow(w).vel = {fast ? Tow::kSwing + 90.0f : Tow::kSwing * 0.5f, 0.0f};
        w.spawn_enemy(EnemyKind::Drone, tow(w).pos + Vec2{Tow::kShield, 0.0f});
        w.enemies().back().hp = 60.0f;
        run(w, kTick);
        CHECK(w.enemies().empty() == fast);
        CHECK(tow(w).shield == Approx(fast ? Tow::kCharge : Tow::kCharge - 1.0f));
        CHECK(said(w, Cue::TowSwings) == fast);
    }
}

TEST_CASE("he bounces off something large and hurts it once a blow") {
    World w = flying();
    tow(w).pos = {300.0f, 440.0f};
    tow(w).vel = {0.0f, -300.0f};
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 440.0f - Tow::kShield - 20.0f});
    w.enemies().back().hp = 1000.0f;
    run(w, kTick);
    REQUIRE(w.enemies().size() == 1);
    const float after = w.enemies().front().hp;
    CHECK(after < 1000.0f - Tow::kSwingDamage * 0.8f);
    CHECK(tow(w).vel.y > 60.0f);
    CHECK(tow(w).shield == Tow::kCharge);
    tow(w).vel = {0.0f, -300.0f};
    run(w, kTick);
    CHECK(w.enemies().front().hp == after);
}

TEST_CASE("without the shield he breaks nothing, however fast") {
    World w = flying();
    tow(w).shield_down = true;
    tow(w).shield = 0.0f;
    tow(w).pos = {300.0f, 440.0f};
    tow(w).vel = {400.0f, 0.0f};
    CHECK_FALSE(tow(w).swinging());
    w.spawn_enemy(EnemyKind::Drone, tow(w).pos);
    w.enemies().back().hp = 60.0f;
    run(w, kTick);
    CHECK(w.enemies().size() == 1);
    CHECK(tow(w).hits == Tow::kHits - 1);
}

// ---------------------------------------------------------------- rocks

TEST_CASE("a rock can be shot, and swung through, and hurts the ship and a slow Bear") {
    World w = flying(0);
    tow(w).hazards = {rock_at({100.0f, 200.0f})};
    const float whole = tow(w).hazards.front().hp;
    shot(w, {100.0f, 200.0f}, true, 2.0f);
    run(w, kTick);
    REQUIRE(tow(w).hazards.size() == 1);
    CHECK(tow(w).hazards.front().hp < whole);
    shot(w, {100.0f, 200.0f}, true, 100.0f);
    run(w, 2.0f * kTick);
    CHECK(tow(w).hazards.empty());

    tow(w).hazards = {rock_at(tow(w).pos)};
    run(w, 2.0f * kTick);
    CHECK(tow(w).hazards.empty());
    CHECK(tow(w).shield == Approx(Tow::kCharge - 2.0f));

    World fast = flying(0);
    tow(fast).pos = {300.0f, 440.0f};
    tow(fast).vel = {Tow::kSwing + 90.0f, 0.0f};
    tow(fast).hazards = {rock_at(tow(fast).pos)};
    run(fast, 2.0f * kTick);
    CHECK(tow(fast).hazards.empty());
    CHECK(tow(fast).shield == Tow::kCharge);

    World hit = flying(0);
    run(hit, 0.2f, {}, false);
    const int hull = hit.player().hp();
    tow(hit).hazards = {rock_at(hit.player().position())};
    run(hit, kTick, {}, false);
    CHECK(hit.player().hp() == hull - 1);
}

TEST_CASE("rocks come down inside the field, and none is only for show") {
    World w = flying(0);
    tow(w).rock_timer = 0.0f;
    int seen = 0;
    std::size_t before = 0;
    for (int i = 0; i < 120 * 30; ++i) {
        tow(w).pos = {30.0f, 870.0f};
        tow(w).shield = Tow::kCharge;
        w.player().teleport({30.0f, 860.0f}, World::play_bounds());
        run(w, kTick);
        seen += tow(w).hazards.size() > before ? 1 : 0;
        before = tow(w).hazards.size();
        CHECK(w.background().asteroids().empty());
        for (const TowHazard& h : tow(w).hazards) {
            REQUIRE_FALSE(h.mine);
            REQUIRE(h.radius >= 20.0f);
            REQUIRE(h.pos.y <= World::kHeight + h.radius);
        }
    }
    CHECK(seen >= 6);
}

// ---------------------------------------------------------------- mines

TEST_CASE("Bear opens a gap in a row of mines that the ship fits through") {
    World w = flying(2);
    row_at(w, 300.0f);
    row_at(w, 100.0f, 2);
    tow(w).pos = {270.0f, 300.0f + Tow::kShield};
    w.player().teleport({270.0f, 300.0f + Tow::kShield + 90.0f}, World::play_bounds());
    tow(w).end = w.player().position();
    run(w, kTick);
    CHECK(said(w, Cue::MinesOpened));
    CHECK(tow(w).shield == Approx(Tow::kCharge - 2.0f));
    CHECK(tow(w).hits == Tow::kHits);
    CHECK(mines(w) == 19);
    // The ones beside it follow, one after another, and those of the other row don't.
    run(w, TowHazard::kChainSeconds * 1.5f);
    CHECK(mines(w) == 17);
    run(w, TowHazard::kChainSeconds * 4.0f);
    CHECK(mines(w) == 20 - (1 + 2 * TowHazard::kChain));
    std::vector<float> left;
    for (const TowHazard& h : tow(w).hazards) {
        if (h.row == 1) {
            left.push_back(h.pos.x);
        }
    }
    CHECK(left == std::vector{30.0f, 90.0f, 450.0f, 510.0f, 570.0f});
}

TEST_CASE("no shot gets through a mine's plates, and Tanaka says so") {
    World w = flying(2);
    row_at(w, 300.0f);
    shot(w, {270.0f, 300.0f}, true, 1000.0f);
    run(w, kTick);
    CHECK(mines(w) == 10);
    CHECK(w.bullets().empty());
    CHECK(said(w, Cue::MinesPlated));
}

TEST_CASE("a row of mines leaves no room for the ship to slip by") {
    World w = flying(2);
    tow(w).mine_timer = 0.0f;
    run(w, kTick);
    REQUIRE(mines(w) == 10);
    CHECK(said(w, Cue::MinesAhead));
    for (const HullSpec& hull : kHulls) {
        for (float x = 14.0f; x <= World::kWidth - 14.0f; x += 1.0f) {
            const bool met = std::ranges::any_of(tow(w).hazards, [&](const TowHazard& h) {
                return std::abs(h.pos.x - x) < TowHazard::kMineReach + hull.hitbox_radius;
            });
            REQUIRE(met);
        }
    }
}

TEST_CASE("the ship sets a mine off too, and pays for it") {
    World w = flying(2);
    run(w, 0.2f, {}, false);
    const int hull = w.player().hp();
    w.player().teleport({270.0f, 500.0f}, World::play_bounds());
    tow(w).pos = {270.0f, 600.0f};
    row_at(w, 480.0f);
    run(w, kTick, {}, false);
    CHECK(w.player().hp() == hull - 1);
    CHECK(mines(w) == 9);
    run(w, TowHazard::kChainSeconds * 6.0f, {}, true);
    CHECK(mines(w) == 7);  // a smaller gap than his
}

TEST_CASE("a mine that goes off hurts the machines beside it") {
    World w = flying(2);
    row_at(w, 300.0f);
    w.spawn_enemy(EnemyKind::Tank, {270.0f, 260.0f});
    w.enemies().back().hp = 1000.0f;
    tow(w).pos = {270.0f, 300.0f + Tow::kShield};
    w.player().teleport({270.0f, 430.0f}, World::play_bounds());
    run(w, kTick);
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies().front().hp < 1000.0f);
}

TEST_CASE("a bomb clears a row of mines") {
    World w = flying(2);
    row_at(w, 300.0f);
    PlayerInput in;
    in.bomb = true;
    run(w, 0.5f, in);
    CHECK(mines(w) == 0);
}

TEST_CASE("the last rows of mines come early enough to be dealt with") {
    World w = flying(2);
    tow(w).mine_timer = 0.0f;
    tow(w).hauled = bring().tows[2].seconds - 5.0f;
    run(w, 1.0f);
    CHECK(mines(w) == 0);
}

// ---------------------------------------------------------------- the cutters

TEST_CASE("a raider at the line cuts it, two are twice as quick, and it mends once they are gone") {
    const auto after = [](int raiders) {
        World w = flying();
        for (int i = 0; i < raiders; ++i) {
            raider(w, i == 0 ? 1.0f : -1.0f);
        }
        run(w, 0.6f);
        CHECK(w.enemies().front().cutting);
        return tow(w).cut;
    };
    CHECK(after(1) == Approx(0.6f / Tow::kCutSeconds).margin(0.03f));
    CHECK(after(2) == Approx(1.2f / Tow::kCutSeconds).margin(0.05f));

    World w = flying();
    raider(w, 1.0f);
    run(w, 1.0f);
    const float cut = tow(w).cut;
    w.enemies().clear();
    run(w, 0.5f);
    CHECK(tow(w).cut == Approx(cut - 0.5f * Tow::kMend).margin(0.02f));
    run(w, 3.0f);
    CHECK(tow(w).cut == 0.0f);
}

TEST_CASE("raiders come for the line from the side, and follow it") {
    World w = flying();
    w.spawn_enemy(EnemyKind::Raider, {40.0f, 560.0f}, 1.0f);
    w.enemies().back().hp = 1000.0f;
    w.enemies().back().fire_timer = 0.0f;
    bool cutting = false;
    for (int i = 0; i < 120 * 4 && !cutting; ++i) {
        run(w, kTick);
        cutting = !w.enemies().empty() && w.enemies().front().cutting;
    }
    REQUIRE(cutting);
    CHECK((w.enemies().front().pos - tow(w).middle()).length() < 60.0f);
}

TEST_CASE("once the line is cut Bear drifts, the raiders leave, and the bonus is gone") {
    World w = flying();
    raider(w, 1.0f);
    raider(w, -1.0f);
    run(w, Tow::kCutSeconds * 0.5f + 0.3f);
    CHECK(tow(w).adrift);
    CHECK_FALSE(tow(w).hooked);
    CHECK(tow(w).cuts == 1);
    CHECK(w.mission()->bonus_missed);
    CHECK(said(w, Cue::LineCut));
    const float hauled = tow(w).hauled;
    w.player().teleport({60.0f, 800.0f}, World::play_bounds());
    run(w, 6.0f);
    CHECK(w.enemies().empty());
    CHECK(tow(w).hauled == hauled);  // the way home stands still without him
    CHECK(w.mission()->outcome == Outcome::Flying);
    w.player().teleport(tow(w).pos, World::play_bounds());
    run(w, kTick);
    CHECK(tow(w).hooked);
    CHECK_FALSE(tow(w).adrift);
    CHECK(tow(w).cut == 0.0f);
    CHECK(said(w, Cue::HookedAgain));
}

TEST_CASE("raiders who are leaving don't turn back when he is hooked again") {
    World w = flying();
    raider(w, 1.0f);
    tow(w).cut = 0.999f;
    run(w, 0.05f);
    REQUIRE(tow(w).adrift);
    run(w, Tow::kLoose + 0.05f);
    REQUIRE_FALSE(w.enemies().empty());
    w.player().teleport(tow(w).pos, World::play_bounds());
    run(w, 0.05f);
    REQUIRE(tow(w).hooked);
    const float y = w.enemies().front().pos.y;
    run(w, 0.4f);
    CHECK(w.enemies().front().pos.y < y - 40.0f);
    CHECK(tow(w).cut == 0.0f);

    // Nor when the ship is lost after that, and he hangs there without a line.
    REQUIRE_FALSE(w.enemies().empty());
    w.enemies().front().pos = {300.0f, 400.0f};
    w.player().teleport({500.0f, 850.0f}, World::play_bounds());
    tow(w).hooked = tow(w).adrift = false;
    run(w, 0.4f);
    REQUIRE_FALSE(w.enemies().empty());
    CHECK(w.enemies().front().pos.y < 360.0f);
}

TEST_CASE("he can't be hooked in the moment that the line is cut") {
    World w = flying();
    raider(w, 1.0f);
    tow(w).cut = 0.999f;
    tow(w).pos = w.player().position() + Vec2{0.0f, 40.0f};
    run(w, 0.05f);
    REQUIRE(tow(w).adrift);
    run(w, Tow::kLoose * 0.5f);
    CHECK(tow(w).adrift);
}

TEST_CASE("left adrift too long he is lost, unless there is no ship to fetch him") {
    World w = adrift();
    run(w, Tow::kReach - 0.2f);
    CHECK(w.mission()->outcome == Outcome::Flying);
    run(w, 0.3f);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::BearAdrift);
    CHECK_FALSE(mission_loss_text(Loss::BearAdrift).empty());

    World gone = adrift();
    lose_ship(gone);
    for (int i = 0; i < 60 && !gone.player().alive(); ++i) {
        const float away = tow(gone).away;
        run(gone, kTick, {}, false);
        if (!gone.player().alive()) {
            CHECK(tow(gone).away == away);
        }
    }
}

TEST_CASE("adrift he stays inside the field and can always be reached") {
    for (const Vec2 from : {Vec2{40.0f, 40.0f}, Vec2{560.0f, 860.0f}, Vec2{300.0f, 860.0f}, Vec2{30.0f, 500.0f}}) {
        World w = adrift(from);
        w.player().teleport(from.x < 300.0f ? Vec2{560.0f, 450.0f} : Vec2{40.0f, 450.0f}, World::play_bounds());
        run(w, Tow::kReach - 0.5f);
        const Vec2 at = tow(w).pos;
        CHECK(at.x >= Tow::kMargin);
        CHECK(at.x <= World::kWidth - Tow::kMargin);
        CHECK(at.y >= Tow::kMargin);
        CHECK(at.y <= World::kHeight - Tow::kMargin);
        w.player().teleport(at, World::play_bounds());
        run(w, 0.1f, go({0.0f, 1.0f}));
        CHECK(tow(w).hooked);
    }
}

TEST_CASE("when the ship is lost Bear waits for the next one, and that is no cut") {
    World w = flying();
    const int lives = w.lives();
    while (w.player().hp() > 1 || w.player().invulnerable()) {
        if (!w.player().invulnerable()) {
            shot(w, w.player().position(), false);
        }
        w.tick({});
    }
    tow(w).cut = 0.5f;
    lose_ship(w);
    REQUIRE(w.lives() == lives - 1);
    CHECK_FALSE(tow(w).hooked);
    CHECK_FALSE(tow(w).adrift);
    CHECK(tow(w).cut == 0.0f);
    CHECK(tow(w).cuts == 0);
    CHECK_FALSE(w.mission()->bonus_missed);
    w.enemies().clear();
    w.player().teleport({60.0f, 100.0f}, World::play_bounds());
    run(w, Tow::kReach + 5.0f);
    CHECK(w.mission()->outcome == Outcome::Flying);
}

// ---------------------------------------------------------------- the end

TEST_CASE("the act ends with the way home done, and the mission with the last act") {
    World w = flying(2);
    tow(w).hauled = bring().tows[2].seconds - 0.05f;
    row_at(w, 300.0f);
    run(w, 0.02f);
    CHECK(w.mission()->outcome == Outcome::Flying);
    run(w, 0.1f);
    CHECK(w.mission()->outcome == Outcome::Won);
    run(w, 0.1f);
    CHECK(tow(w).hazards.empty());  // nothing is left to fly into
    CHECK(tow(w).hooked);
    for (int i = 0; i < 120 * 12 && !w.run_finished(); ++i) {
        w.tick({});
    }
    CHECK(w.run_finished());
    CHECK(gap(w) <= Tow::kLine + 0.1f);  // they leave together
    CHECK(tow(w).pos.y < Tow::kMargin);
    CHECK(w.mission()->bonus_won == false);  // taken up at the last act
}

TEST_CASE("nothing counts towards the way home while the act is announced") {
    World w = scene(1);
    run(w, 1.0f);
    CHECK(tow(w).hooked);
    CHECK(tow(w).hauled == 0.0f);
}

TEST_CASE("after Bear is lost nothing hurts him any more, and nobody asks for a hook") {
    World w = flying();
    tow(w).hits = 1;
    tow(w).shield = 0.0f;
    tow(w).shield_down = true;
    shot(w, tow(w).pos, false);
    row_at(w, 300.0f);
    run(w, kTick);
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    CHECK(tow(w).hits == 0);
    CHECK(w.towed() == nullptr);

    World far = adrift();
    tow(far).shield = 0.0f;
    tow(far).shield_down = true;
    tow(far).away = Tow::kReach;
    run(far, kTick);
    REQUIRE(far.mission()->loss == Loss::BearAdrift);
    shot(far, tow(far).pos, false);
    run(far, 0.5f);
    CHECK(tow(far).hits == Tow::kHits);
}

TEST_CASE("a ship that is lost in the last moment of the way brings nobody home, and that is no cut") {
    for (const bool cut : {false, true}) {
        INFO(cut);
        World w = flying(2);
        while (w.player().hp() > 1 || w.player().invulnerable()) {
            if (!w.player().invulnerable()) {
                shot(w, w.player().position(), false);
            }
            w.tick({});
        }
        if (cut) {
            raider(w, 1.0f);
            run(w, 0.1f);
            w.player().make_invulnerable(0.0f);
            while (w.player().invulnerable()) {
                w.tick({});
            }
            REQUIRE(tow(w).cut > 0.0f);
            tow(w).cut = 0.9999f;
        } else {
            tow(w).hauled = bring().tows[2].seconds - 0.001f;
        }
        tow(w).hazards = {rock_at(w.player().position())};
        w.tick({});
        REQUIRE_FALSE(w.player().alive());
        CHECK(w.mission()->outcome == Outcome::Flying);
        CHECK(tow(w).cuts == 0);
        CHECK_FALSE(w.mission()->bonus_missed);
        CHECK_FALSE(tow(w).hooked);  // at once: the line has nothing to hang on
        CHECK(tow(w).cut == 0.0f);
        run(w, 0.1f);
        CHECK_FALSE(tow(w).hooked);
        CHECK_FALSE(tow(w).adrift);
    }
}

TEST_CASE("there is no place in a row of mines where a ship that stands still is safe") {
    for (const HullSpec& hull : kHulls) {
        for (float x = 240.0f; x <= 360.0f; x += 7.5f) {
            INFO(hull.name << " at " << x);
            World w = flying(2, hull.hull);
            run(w, 0.2f, {}, false);
            tow(w).hooked = false;
            tow(w).pos = {60.0f, 840.0f};
            w.player().teleport({x, 500.0f}, World::play_bounds());
            row_at(w, 450.0f);
            for (std::size_t i = 0; i < tow(w).hazards.size(); ++i) {
                tow(w).hazards[i].pos.y -= i % 2 == 0 ? 0.0f : 12.0f;
                tow(w).hazards[i].vel.y = TowHazard::kMineFall;
            }
            const int before = w.player().hp();
            run(w, 2.0f, {}, false);
            CHECK(w.player().hp() < before);
        }
    }
}

TEST_CASE("Bear pays once for a row of mines, wherever he goes into it") {
    for (float x = 240.0f; x <= 300.0f; x += 5.0f) {
        INFO(x);
        World w = flying(2);
        w.player().teleport({x, 500.0f}, World::play_bounds());
        tow(w).end = {x, 500.0f};
        tow(w).pos = {x, 600.0f};
        row_at(w, 610.0f);
        run(w, 1.0f);
        CHECK(tow(w).shield == Approx(Tow::kCharge - 2.0f));
        CHECK(mines(w) == 5);
    }
    World bare = flying(2);
    tow(bare).shield = 0.0f;
    tow(bare).shield_down = true;
    row_at(bare, tow(bare).pos.y);
    run(bare, kTick);
    CHECK(tow(bare).hits == Tow::kHits - 3);
}

TEST_CASE("he hits an elite of a small kind once a blow, and one that is slower hurts him no more often") {
    World w = flying();
    w.spawn_enemy(EnemyKind::Drone, {300.0f, 300.0f});
    w.enemies().back().elite = true;
    w.enemies().back().hp = 1000.0f;
    const auto hold = [&](float seconds, Vec2 vel) {
        for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
            tow(w).pos = w.enemies().front().pos;
            tow(w).end = w.player().position();
            tow(w).hooked = false;
            tow(w).vel = vel;
            run(w, kTick);
        }
    };
    hold(0.3f, {310.0f, 0.0f});
    const float blow = 1000.0f - w.enemies().front().hp;
    const float once = Tow::kSwingDamage * w.wave().difficulty.enemy_hp;
    CHECK(blow > once * 0.9f);
    CHECK(blow < once * 1.1f);
    CHECK(tow(w).shield == Tow::kCharge);
    hold(0.15f, {});
    tow(w).bump = 0.0f;
    hold(0.3f, {});
    CHECK(tow(w).shield == Tow::kCharge - 2.0f);
    hold(0.2f, {});
    CHECK(tow(w).shield == Tow::kCharge - 3.0f);
}

TEST_CASE("a rock that is shot to pieces scores, and one that ends the mission doesn't") {
    World w = flying(0);
    tow(w).hazards = {rock_at({100.0f, 200.0f})};
    const std::uint64_t before = w.score();
    shot(w, {100.0f, 200.0f}, true, 100.0f);
    run(w, 2.0f * kTick);
    CHECK(w.score() == before + 60);

    World last = flying(0);
    tow(last).hits = 1;
    tow(last).shield = 0.0f;
    tow(last).shield_down = true;
    tow(last).hazards = {rock_at(tow(last).pos), rock_at(tow(last).pos)};
    const std::uint64_t then = last.score();
    run(last, 2.0f * kTick);
    REQUIRE(last.mission()->loss == Loss::BearDown);
    CHECK(last.score() == then);
}

TEST_CASE("nothing can be hit that isn't on the screen yet") {
    World w = flying(2);
    row_at(w, -8.0f);
    tow(w).hazards.push_back(rock_at({300.0f, -14.0f}));
    const float whole = tow(w).hazards.back().hp;
    shot(w, {300.0f, -14.0f}, true, 1.0f);
    run(w, kTick);
    CHECK(tow(w).hazards.back().hp == whole);
    PlayerInput bomb;
    bomb.bomb = true;
    run(w, 0.5f, bomb);
    CHECK(mines(w) == 10);
}

TEST_CASE("neither rocks nor mines come while an act is announced") {
    for (const int act : {0, 2}) {
        World w(Hull::Lance, 11);
        w.set_auto_restart(false);
        if (act == 0) {
            w.begin_mission(bring());
        } else {
            w.resume_mission(bring(), {.act = act});
        }
        run(w, World::kMissionIntroSeconds + 1.9f);
        CHECK(tow(w).hazards.empty());
        run(w, 0.2f);
        CHECK(tow(w).hazards.empty() == (act == 2));
        run(w, bring().tows[static_cast<std::size_t>(act)].first_mines - 2.2f);
        CHECK(mines(w) == 0);
        run(w, 0.2f);
        CHECK(mines(w) == (act == 2 ? 10 : 0));
    }
}

TEST_CASE("Bear loses a little of his way by himself, and floats off once he is cut loose") {
    World w = flying();
    tow(w).pos = w.player().position();
    tow(w).vel = {0.0f, 100.0f};
    run(w, 1.0f);
    CHECK(tow(w).vel.y == Approx(100.0f * std::exp(-Tow::kDrag)).epsilon(0.02));

    World cut = adrift({150.0f, 250.0f});
    run(cut, 3.0f);
    CHECK(tow(cut).pos.x < 95.0f);
    CHECK(tow(cut).pos.y > 285.0f);
}

TEST_CASE("each time that the line is cut there is as long to get him back") {
    World w = adrift({300.0f, 400.0f});
    tow(w).away = Tow::kReach - 1.0f;
    w.player().teleport({300.0f, 420.0f}, World::play_bounds());
    run(w, kTick);
    REQUIRE(tow(w).hooked);
    raider(w, 1.0f);
    for (int i = 0; i < 120 && !tow(w).adrift; ++i) {
        tow(w).cut = 0.9999f;
        run(w, kTick);
    }
    REQUIRE(tow(w).adrift);
    CHECK(tow(w).away < 0.1f);
}

TEST_CASE("Bear pays once for a row that he sweeps along, however fast") {
    for (const float speed : {170.0f, 250.0f, 350.0f, 500.0f}) {
        for (const bool bare : {false, true}) {
            for (float x = 60.0f; x <= 300.0f; x += 24.0f) {
                INFO(speed << " from " << x);
                World w = flying(2);
                w.player().teleport({x, 860.0f}, World::play_bounds());
                Tow& t = tow(w);
                t.hooked = false;
                t.loose = 1000.0f;
                t.pos = {x, 440.0f};
                t.vel = {speed, 0.0f};
                t.shield_down = bare;
                t.shield = bare ? 0.0f : Tow::kCharge;
                row_at(w, 400.0f, 1);
                run(w, 1.0f);
                CHECK(mines(w) <= 7);  // fewer are beside it at the edge
                CHECK(t.hits == Tow::kHits - (bare ? 3 : 0));
                if (!bare) {
                    CHECK(t.shield == Approx(Tow::kCharge - 2.0f));
                }
                // The next row costs him again.
                t.pos = {270.0f, 420.0f};
                t.vel = {};
                t.calm = 0.0f;
                t.hazards.clear();
                row_at(w, 400.0f, 2);
                run(w, 0.1f);
                CHECK((bare ? t.hits == Tow::kHits - 6 : t.shield == Approx(Tow::kCharge - 4.0f)));
            }
        }
    }
}

TEST_CASE("nobody talks over how to open a chain of mines") {
    World w = flying(2);
    w.mission()->radio = nullptr;
    tow(w).mine_timer = 0.0f;
    run(w, kTick);
    const Speech* words = w.mission()->radio;
    REQUIRE(words != nullptr);
    CHECK(words->who == Speaker::Bear);
    const auto plates = [&] {  // a shot at one of them
        tow(w).mine_timer = 1000.0f;
        tow(w).hazards.front().pos = {100.0f, 200.0f};
        shot(w, {100.0f, 200.0f}, true);
        run(w, kTick);
    };
    plates();
    CHECK(w.mission()->radio == words);
    w.mission()->radio = nullptr;  // he is done
    plates();
    REQUIRE(w.mission()->radio != nullptr);
    CHECK(w.mission()->radio->who == Speaker::Tanaka);
}

TEST_CASE("Bear pays for neither of two rows twice, whichever he goes back to") {
    World w = flying(2);
    tow(w).hooked = false;
    tow(w).loose = 1000.0f;
    row_at(w, 100.0f, 2);
    row_at(w, 800.0f, 1);
    const auto touch = [&](float x, int row) {
        const auto h = std::ranges::find_if(tow(w).hazards, [&](const TowHazard& o) { return o.row == row && !o.gone && o.fuse <= 0.0f && std::abs(o.pos.x - x) < 31.0f; });
        REQUIRE(h != tow(w).hazards.end());
        tow(w).pos = h->pos;
        tow(w).vel = {};
        run(w, kTick);
    };
    touch(90.0f, 2);
    touch(90.0f, 1);
    touch(510.0f, 2);
    touch(510.0f, 1);
    CHECK(tow(w).shield >= Tow::kCharge - 4.0f);
    CHECK(tow(w).shield <= Tow::kCharge - 2.0f);
}

TEST_CASE("the line goes with the last ship at once") {
    World w = flying(1);
    while (w.lives() > 1 || w.player().hp() > 1 || !w.player().alive() || w.player().invulnerable()) {
        if (w.player().alive() && !w.player().invulnerable()) {
            shot(w, w.player().position(), false);
        }
        w.tick({});
        REQUIRE(w.mission()->outcome == Outcome::Flying);
    }
    tow(w).hooked = true;
    tow(w).cut = 0.5f;
    tow(w).pos = w.player().position() + Vec2{0.0f, 100.0f};
    tow(w).hazards = {rock_at(w.player().position())};
    w.tick({});
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    CHECK_FALSE(tow(w).hooked);
    CHECK(tow(w).cut == 0.0f);
}

TEST_CASE("Bear doesn't talk about his swing while somebody speaks") {
    World w = flying(1);
    const Speech* words = cue_call("bring_it_back", Cue::Hooked);
    REQUIRE(words != nullptr);
    w.mission()->radio = words;
    w.mission()->radio_age = 0.0f;
    w.spawn_enemy(EnemyKind::Drone, tow(w).pos);
    tow(w).vel = {Tow::kSwing * 1.5f, 0.0f};
    w.tick({});
    CHECK(w.enemies().empty());
    CHECK(w.mission()->radio == words);
    CHECK_FALSE(said(w, Cue::TowSwings));
}

TEST_CASE("the moment in which the line snaps brings nobody closer to home") {
    World w = flying(1);
    raider(w, 1.0f);
    run(w, 0.1f);
    REQUIRE(tow(w).cut > 0.0f);
    tow(w).cut = 0.9999f;
    const float hauled = tow(w).hauled;
    run(w, kTick);
    REQUIRE(tow(w).adrift);
    CHECK(tow(w).hauled == hauled);
}

TEST_CASE("a cut that was begun is over as they are home") {
    World w = flying(2);
    tow(w).cut = 0.5f;
    tow(w).hauled = bring().tows[2].seconds - 0.001f;
    run(w, kTick);
    REQUIRE(w.mission_won());
    CHECK(tow(w).cut == 0.0f);
}

TEST_CASE("the demo pilot brings him home") {
    int won = 0;
    for (unsigned seed = 31; seed < 34; ++seed) {
        World w(static_cast<Hull>(seed % 3), seed);
        w.set_auto_restart(false);
        w.begin_mission(bring());
        for (int i = 0; i < 120 * 900 && !w.run_finished(); ++i) {
            w.tick(demo_input(w, DemoAim::Free));
        }
        won += w.mission_won() ? 1 : 0;
    }
    CHECK(won >= 2);
}

TEST_CASE("a ship that never swings him and shoots at nobody doesn't get him home") {
    for (const int act : {0, 1, 2}) {
        World w(Hull::Lance, 5);
        w.set_auto_restart(false);
        if (act == 0) {
            w.begin_mission(bring());
        } else {
            w.resume_mission(bring(), {.act = act});
        }
        for (int i = 0; i < 120 * 300 && !w.run_finished() && w.mission()->act == act; ++i) {
            const Vec2 way = tow(w).hooked ? Vec2{} : tow(w).pos - w.player().position();
            w.tick(go(way.clamped(1.0f)));
        }
        CHECK(w.mission()->act == act);
        CHECK_FALSE(w.mission_won());
    }
}
