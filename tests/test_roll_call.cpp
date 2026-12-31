// Roll Call: Kane's scow, the flight recorders it throws, the bundles that come apart, the mines among them, and
// the squadrons that they are found for.

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <utility>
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

constexpr int kEighth = 7;
constexpr int kNinth = 8;

const MissionSpec& roll_call() {
    const MissionSpec* spec = find_mission("roll_call");
    REQUIRE(spec != nullptr);
    return *spec;
}

/// An act of it with nobody coming, for setting up exact scenes. `quiet` keeps the scow from throwing.
World scene(int act = 0, bool quiet = true) {
    World w(Hull::Lance, 11);
    w.set_auto_restart(false);
    if (act == 0) {
        w.begin_mission(roll_call());
    } else {
        w.resume_mission(roll_call(), {.act = act});
    }
    w.set_spawning(false);
    w.background().asteroids().clear();
    if (quiet) {
        w.mission()->roll.scow->timer = 1000.0f;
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

RollCall& roll(World& w) { return w.mission()->roll; }

int found(World& w) { return std::accumulate(roll(w).found.begin(), roll(w).found.end(), 0); }

Recorder casing(int squadron, Vec2 pos, int pieces = 1) {
    Recorder d;
    d.squadron = squadron;
    d.pieces = pieces;
    d.pos = pos;
    d.anchor_x = pos.x;
    d.fall = pieces > 1 ? Recorder::kBundleFall : Recorder::kFall;
    return d;
}

/// A scene past the words that open the act, with the scow in its place.
World flying(int act = 0) {
    World w = scene(act);
    run(w, 5.0f);
    REQUIRE(roll(w).scow->there());
    REQUIRE(roll(w).recorders.empty());
    return w;
}

/// Drops one right onto the ship.
void hand_over(World& w, int squadron, int pieces = 1) {
    roll(w).recorders.push_back(casing(squadron, w.player().position(), pieces));
    tick(w);
}

void mine_at(World& w, Vec2 pos) {
    Parcel p;
    p.gift = true;
    p.pos = pos;
    p.anchor_x = pos.x;
    w.mission()->parcels.push_back(p);
}

void shoot(World& w, Vec2 pos, float damage = 5.0f) {
    Bullet b;
    b.pos = pos;
    b.radius = 4.0f;
    b.damage = damage;
    w.add_bullet(b);
}

void enemy_shot(World& w, Vec2 pos) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = pos;
    w.add_bullet(b);
}

}  // namespace

// ---------------------------------------------------------------- the plan

TEST_CASE("the acts bring back all nine squadrons, one after another, with recorders to spare") {
    const auto plans = roll_call().rolls;
    REQUIRE(plans.size() == roll_call().acts.size());
    int next = 0;
    for (const RollPlan& plan : plans) {
        CHECK(plan.first == next);
        next += plan.squadrons;
        CHECK(plan.load * 2 >= plan.squadrons * RollCall::kPieces * 3);  // a good third of it can be lost
    }
    CHECK(next == RollCall::kSquadrons);
    CHECK(plans[1].bundle > 1);
    for (const RollPlan& plan : plans) {
        CHECK(plan.mines >= 4);
        CHECK(plan.mines <= 6);
    }
    CHECK(Recorder::kNinthFall > Recorder::kFall * 1.25f);
    CHECK(plans.back().shot_at);
    CHECK(plans.back().last);
}

// ---------------------------------------------------------------- the scow

TEST_CASE("Kane's scow flies in and throws the recorders of the act's squadrons") {
    World w = scene(0, false);
    CHECK_FALSE(roll(w).scow->there());
    CHECK(roll(w).scow->load == roll_call().rolls[0].load);
    std::vector<int> seen(RollCall::kSquadrons);
    std::array<int, 3> kinds{};
    std::size_t before = 0;
    for (int i = 0; i < 120 * 60 && w.mission()->outcome == Outcome::Flying; ++i) {
        w.player().make_invulnerable(0.05f);
        const bool there = roll(w).scow->there();
        tick(w);
        CHECK((there || roll(w).recorders.empty()));
        if (roll(w).recorders.size() > before) {
            const Recorder& d = roll(w).recorders.back();
            ++seen[static_cast<std::size_t>(d.squadron)];
            ++kinds[static_cast<std::size_t>(d.kind)];
            CHECK(d.pieces == 1);
            CHECK(roll(w).scow->touches(d.pos, 12.0f));
        }
        before = roll(w).recorders.size();
        CHECK(roll(w).scow->pos.x >= Scow::kHalfWidth);
        CHECK(roll(w).scow->pos.x <= World::kWidth - Scow::kHalfWidth);
    }
    for (int s = 0; s < RollCall::kSquadrons; ++s) {
        CHECK(std::ranges::all_of(kinds, [](int n) { return n > 0; }));
        CHECK((seen[static_cast<std::size_t>(s)] > 0) == (s < roll_call().rolls[0].squadrons));
    }
}

TEST_CASE("every recorder is aboard, in the air, found, or lost, and there are no more than nine of a squadron") {
    for (int act = 0; act < 3; ++act) {
        INFO("act " << act);
        World w = scene(act, false);
        const RollPlan& plan = roll_call().rolls[static_cast<std::size_t>(act)];
        const int before = found(w);
        int left = plan.load;
        for (int i = 0; i < 120 * 45 && w.mission()->act == act && w.mission()->outcome == Outcome::Flying; ++i) {
            w.player().make_invulnerable(0.05f);
            PlayerInput in = demo_input(w);
            in.bomb = false;
            tick(w, in);
            if (w.mission()->act != act) {
                break;
            }
            int air = 0;
            for (int s = 0; s < RollCall::kSquadrons; ++s) {
                air += roll(w).falling(s);
                REQUIRE(roll(w).wanted(s) >= 0);
            }
            const int now = roll(w).scow->load + air + found(w) - before;
            REQUIRE(now <= left);  // what is lost stays lost
            left = now;
        }
        CHECK(found(w) > before);
    }
}

TEST_CASE("shooting the scow shakes more out of it, but not one after another") {
    World w = flying();
    const RollPlan& plan = roll_call().rolls[0];
    const float kHard = difficulty(roll_call().waves.front().threat).enemy_hp;
    Scow& scow = *roll(w).scow;
    scow.throws = 0;
    const auto hit = [&](float damage) {
        shoot(w, roll(w).scow->pos, damage);
        tick(w);
    };
    scow.since = 100.0f;
    hit(Scow::kShake * 0.5f * kHard);
    CHECK(scow.flash > 0.0f);
    run(w, 0.1f);
    CHECK(roll(w).recorders.empty());
    hit(Scow::kShake * 0.6f * kHard);
    run(w, 0.1f);
    CHECK(roll(w).recorders.size() == 1);
    // The next one can't come yet, however hard it is hit.
    scow.timer = 1000.0f;
    hit(Scow::kShake * 50.0f);
    run(w, 0.1f);
    CHECK(roll(w).recorders.size() == 1);
    CHECK(Scow::kLeastGap * plan.gap > 2.0f);
    scow.since = Scow::kLeastGap * plan.gap;
    hit(1.0f);
    run(w, 0.1f);
    CHECK(roll(w).recorders.size() == 2);
    // And it takes as much again after each.
    scow.timer = 1000.0f;
    scow.since = 100.0f;
    hit(Scow::kShake * 0.5f);
    run(w, 0.1f);
    CHECK(roll(w).recorders.size() == 2);
}

TEST_CASE("nothing is shaken out while an act is announced, nor right after a mine") {
    World w = flying(1);
    const auto thrown = [&] { return roll(w).recorders.size() + w.mission()->parcels.size(); };
    std::ranges::fill_n(roll(w).found.begin(), 7, 9);
    tick(w);
    REQUIRE(w.mission()->act == 2);
    roll(w).scow->timer = 1000.0f;
    for (float t = 0.0f; t < World::kMissionIntroSeconds; t += 0.2f) {
        shoot(w, roll(w).scow->pos, 1000.0f);
        run(w, 0.2f);
        CHECK(thrown() == 0);
    }
    const RollPlan& plan = roll_call().rolls[2];
    REQUIRE(Scow::kLeastGap * plan.gap < World::kMissionIntroSeconds);
    run(w, Scow::kLeastGap * plan.gap);
    shoot(w, roll(w).scow->pos, 1.0f);
    run(w, 0.05f);
    CHECK(thrown() == 0);  // nor saved up for later
    shoot(w, roll(w).scow->pos, 1000.0f);
    run(w, 0.05f);
    CHECK(thrown() == 1);

    roll(w).recorders.clear();
    roll(w).scow->throws = plan.mines - 1;
    roll(w).scow->timer = 0.0f;
    roll(w).scow->since = 100.0f;
    tick(w);
    REQUIRE(w.mission()->parcels.size() == 1);
    shoot(w, roll(w).scow->pos, 1000.0f);
    run(w, 0.5f);
    CHECK(roll(w).recorders.empty());
}

TEST_CASE("the scow is hit all along its length by whatever hits it") {
    for (const float x : {-50.0f, 0.0f, 50.0f}) {
        INFO(x);
        World w = flying();
        Scow& scow = *roll(w).scow;
        w.loadout().special_charge = 1.0f;
        PlayerInput charge;
        charge.special = true;
        for (int i = 0; i < 120 * 2; ++i) {
            w.player().teleport({scow.pos.x + x, 700.0f}, {0.0f, 0.0f, World::kWidth, World::kHeight});
            scow.flash = 0.0f;
            tick(w, i < 121 ? charge : PlayerInput{});
            if (scow.flash > 0.0f) {
                break;
            }
        }
        CHECK(scow.flash > 0.0f);
    }
}

TEST_CASE("the scow goes from side to side") {
    World w = flying();
    float left = World::kWidth;
    float right = 0.0f;
    for (int i = 0; i < 160; ++i) {
        run(w, 0.1f);
        left = std::min(left, roll(w).scow->pos.x);
        right = std::max(right, roll(w).scow->pos.x);
    }
    CHECK(left < 150.0f);
    CHECK(right > 450.0f);
}

TEST_CASE("the scow is harder to shake in the later acts") {
    World w = flying(2);
    REQUIRE(difficulty(roll_call().waves[static_cast<std::size_t>(roll_call().acts[2].first_wave - 1)].threat).enemy_hp > 1.1f);
    roll(w).scow->since = 100.0f;
    shoot(w, roll(w).scow->pos, Scow::kShake * 1.05f);
    tick(w);
    CHECK(roll(w).scow->timer > 900.0f);
    shoot(w, roll(w).scow->pos, Scow::kShake);
    tick(w);
    CHECK(roll(w).scow->timer < 900.0f);
}

TEST_CASE("a bomb shakes the scow too, and none of it counts before it is in its place") {
    World w = flying();
    roll(w).scow->since = 100.0f;
    roll(w).scow->shaken = Scow::kShake * 0.8f;
    PlayerInput bomb;
    bomb.bomb = true;
    tick(w, bomb);
    run(w, 0.5f);
    CHECK((roll(w).recorders.size() == 1 || found(w) == 1));

    World early = scene();
    early.mission()->roll.scow->pos.y = 100.0f;
    early.mission()->roll.scow->since = 100.0f;
    run(early, 0.1f);
    shoot(early, early.mission()->roll.scow->pos, 10000.0f);
    tick(early);
    run(early, 0.2f);
    CHECK(early.mission()->roll.recorders.empty());
    CHECK(early.mission()->roll.scow->timer > 900.0f);
    // Nor once it is.
    run(early, 5.0f);
    REQUIRE(early.mission()->roll.scow->age > Scow::kFirstThrow);
    shoot(early, early.mission()->roll.scow->pos, 1.0f);
    run(early, 0.2f);
    CHECK(early.mission()->roll.recorders.empty());
    CHECK(early.mission()->roll.scow->timer > 900.0f);
}

TEST_CASE("the scow stops the ship's shots, wherever they hit it") {
    World w = flying();
    for (const Vec2 off : {Vec2{0.0f, 0.0f}, Vec2{Scow::kHalfWidth, 0.0f}, Vec2{-Scow::kHalfWidth, 0.0f}, Vec2{0.0f, Scow::kHalfHeight}}) {
        roll(w).scow->flash = 0.0f;
        shoot(w, roll(w).scow->pos + off);
        tick(w);
        CHECK(w.bullets().empty());
        CHECK(roll(w).scow->flash > 0.0f);
    }
    roll(w).scow->flash = 0.0f;
    shoot(w, roll(w).scow->pos + Vec2{Scow::kHalfWidth + 12.0f, 0.0f});
    tick(w);
    CHECK(roll(w).scow->flash == 0.0f);
}

// ---------------------------------------------------------------- catching

TEST_CASE("a recorder that is caught counts for its squadron") {
    World w = flying();
    const auto score = w.score();
    hand_over(w, 1);
    CHECK(roll(w).found[1] == 1);
    CHECK(found(w) == 1);
    CHECK(roll(w).recorders.empty());
    CHECK(w.score() == score + 50);
    REQUIRE(roll(w).filed.size() == 1);
    CHECK(roll(w).filed.front().squadron == 1);
    run(w, Filed::kSeconds + 0.1f);
    CHECK(roll(w).filed.empty());
}

TEST_CASE("a recorder can be caught at both edges of the field") {
    for (const float side : {-1.0f, 1.0f}) {
        World w = flying();
        const float x = side < 0.0f ? 34.0f : World::kWidth - 34.0f;
        for (int i = 0; i < 120 * 4; ++i) {
            PlayerInput over;
            over.move = {std::clamp((x - w.player().position().x) / 40.0f, -1.0f, 1.0f), 0.0f};
            run(w, 0.008f, true, over);
        }
        roll(w).recorders.push_back(casing(0, {side < 0.0f ? 0.0f : World::kWidth, 300.0f}));
        run(w, 7.0f);
        CHECK(found(w) == 1);
    }
}

TEST_CASE("a tractor module draws in recorders") {
    for (const bool tractor : {false, true}) {
        Outfit outfit = stock_outfit(Hull::Lance);
        if (tractor) {
            outfit.parts.at(6) = standard_part(PartKind::Module, 0, 3);
        }
        World w(Hull::Lance, 11, 1, outfit);
        w.begin_mission(roll_call());
        w.set_spawning(false);
        const float x = w.player().position().x + 70.0f;
        roll(w).scow->timer = 1000.0f;
        run(w, 5.0f);  // past the announcement of the act
        roll(w).recorders.push_back(casing(0, w.player().position() + Vec2{70.0f, -30.0f}));
        run(w, 0.05f);
        REQUIRE(roll(w).recorders.size() == 1);
        CHECK((roll(w).recorders.front().anchor_x < x - 3.0f) == tractor);
    }
}

TEST_CASE("a ship that is down catches nothing") {
    World w = flying();
    for (int i = 0; w.player().alive(); ++i) {
        REQUIRE(i < 120 * 60);
        if (!w.player().invulnerable()) {
            enemy_shot(w, w.player().position());
        }
        tick(w);
    }
    roll(w).recorders.push_back(casing(0, w.player().position()));
    tick(w);
    CHECK(found(w) == 0);
    CHECK(roll(w).recorders.size() == 1);
}

TEST_CASE("nine recorders complete a squadron, which lights up once") {
    World w = flying();
    roll(w).found[0] = 8;
    const auto score = w.score();
    hand_over(w, 0);
    CHECK(roll(w).done(0));
    CHECK(roll(w).squadrons_found() == 1);
    CHECK(roll(w).lit[0] > 1.0f);
    CHECK(w.score() == score + 550);
    run(w, RollCall::kLitSeconds + 0.1f);
    CHECK(roll(w).lit[0] == 0.0f);
    hand_over(w, 0);  // one too many changes nothing
    CHECK(roll(w).found[0] == RollCall::kPieces);
    CHECK(roll(w).lit[0] == 0.0f);
}

TEST_CASE("what goes by is lost, and too many of them lose the mission") {
    World w = flying();
    const RollPlan& plan = roll_call().rolls[0];
    roll(w).scow->load = 26;  // one short of the 27, with one in the air
    roll(w).recorders.push_back(casing(0, {60.0f, World::kHeight}));
    CHECK(roll(w).spare(plan) == 0);
    tick(w);
    CHECK(w.mission()->outcome == Outcome::Flying);
    run(w, 0.5f);
    CHECK(roll(w).recorders.empty());
    CHECK(roll(w).spare(plan) == -1);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::RecordersLost);
    CHECK_FALSE(w.explosions().empty());
}

TEST_CASE("a scow that is empty throws nothing, so a mission that can't be done is lost at once") {
    for (int act = 0; act < 2; ++act) {
        World w = flying(act);
        const RollPlan& plan = roll_call().rolls[static_cast<std::size_t>(act)];
        for (int s = plan.first; s < plan.first + plan.squadrons; ++s) {
            roll(w).found[static_cast<std::size_t>(s)] = 9;
        }
        roll(w).found[static_cast<std::size_t>(plan.first)] = 8;
        roll(w).scow->load = 0;
        roll(w).scow->timer = 0.0f;
        roll(w).recorders.push_back(casing(plan.first, {60.0f, World::kHeight + 24.0f}));
        w.player().teleport(roll(w).scow->pos + Vec2{0.0f, 30.0f}, {0.0f, 0.0f, World::kWidth, World::kHeight});
        tick(w);
        CHECK(w.mission()->outcome == Outcome::Lost);
        CHECK(roll(w).scow->load == 0);
        CHECK(roll(w).recorders.empty());
    }
}

TEST_CASE("the last of the recorders are thrown harder, and the air stops them from flying off to the side") {
    World w = scene(2, false);
    for (int i = 0; roll(w).falling(kEighth) == 0 || roll(w).falling(kNinth) == 0; ++i) {
        REQUIRE(i < 120 * 60);
        run(w, 0.008f);
        for (const Recorder& d : roll(w).recorders) {
            CHECK(d.fall == (d.squadron == kNinth ? Recorder::kNinthFall : Recorder::kFall));
        }
    }
    World still = flying();
    Recorder d = casing(0, {200.0f, 100.0f});
    d.drift = 120.0f;
    roll(still).recorders.push_back(d);
    run(still, 5.0f);
    CHECK(roll(still).recorders.front().anchor_x == Approx(320.0f).margin(3.0f));
}

// ---------------------------------------------------------------- bundles

TEST_CASE("a bundle is caught whole while its strap holds") {
    World w = flying(1);
    const int before = found(w);
    hand_over(w, 3, 5);
    CHECK(found(w) == before + 5);
    CHECK(roll(w).filed.size() == 5);
}

TEST_CASE("a bundle that nobody catches shakes, and comes apart into a fan") {
    World w = flying(1);
    roll(w).recorders.push_back(casing(4, {300.0f, 300.0f}, 5));
    float most = 0.0f;
    run(w, 0.5f);
    const float early = std::abs(roll(w).recorders.front().strain());
    CHECK(early < 5.0f);
    for (int i = 0; roll(w).recorders.size() == 1; ++i) {
        REQUIRE(i < 120 * 4);
        most = std::max(most, std::abs(roll(w).recorders.front().strain()));
        run(w, 0.009f);
    }
    CHECK(most > 15.0f);
    REQUIRE(roll(w).recorders.size() == 5);
    CHECK(roll(w).falling(4) == 5);
    CHECK(roll(w).recorders.front().pos.y == Approx(300.0f + Recorder::kStrapSeconds * Recorder::kBundleFall).margin(20.0f));
    run(w, 1.0f);
    const auto [left, right] = std::ranges::minmax(roll(w).recorders, {}, [](const Recorder& d) { return d.pos.x; });
    CHECK(left.pos.x < 250.0f);
    CHECK(right.pos.x > 350.0f);
    for (const Recorder& d : roll(w).recorders) {
        CHECK(d.pieces == 1);
        CHECK(d.squadron == 4);
    }
}

TEST_CASE("a bundle that comes apart at the edge stays on the field") {
    World w = flying(1);
    for (const float x : {34.0f, World::kWidth - 34.0f}) {
        roll(w).recorders.push_back(casing(4, {x, 300.0f}, 5));
        roll(w).recorders.back().age = Recorder::kStrapSeconds;
    }
    run(w, 0.1f);
    REQUIRE(roll(w).recorders.size() == 10);
    for (int i = 0; i < 120 * 3; ++i) {
        run(w, 0.008f);
        for (const Recorder& d : roll(w).recorders) {
            REQUIRE(d.pos.x > 0.0f);
            REQUIRE(d.pos.x < World::kWidth);
        }
    }
}

// ---------------------------------------------------------------- shots

TEST_CASE("the machines' shots break recorders, and the ship's go by them") {
    World w = flying();
    roll(w).recorders.push_back(casing(0, {100.0f, 500.0f}));
    shoot(w, {100.0f, 500.0f});
    tick(w);
    CHECK(roll(w).recorders.size() == 1);
    CHECK(w.bullets().size() == 1);
    const Vec2 at = roll(w).recorders.front().pos;
    enemy_shot(w, at + Vec2{Recorder::kRadius + 2.0f, 0.0f});  // it only grazes
    tick(w);
    CHECK(roll(w).recorders.size() == 1);
    enemy_shot(w, roll(w).recorders.front().pos);
    tick(w);
    CHECK(roll(w).recorders.empty());
    CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.from_player() && b.pos.x < 105.0f; }));
    CHECK(std::ranges::any_of(w.explosions(), [](const Explosion& e) { return e.kind == Blast::Casing; }));
}

TEST_CASE("a shot into a bundle breaks one of it and frees the rest") {
    World w = flying(1);
    roll(w).recorders.push_back(casing(5, {300.0f, 400.0f}, 5));
    enemy_shot(w, {300.0f, 400.0f});
    tick(w);
    tick(w);
    CHECK(roll(w).recorders.size() == 4);
    CHECK(roll(w).falling(5) == 4);
}

TEST_CASE("a bundle that is shot as its strap gives comes apart only once") {
    World w = flying(1);
    roll(w).found[3] = 4;
    roll(w).recorders.push_back(casing(3, {300.0f, 400.0f}, 5));
    roll(w).recorders.back().age = Recorder::kStrapSeconds - 0.001f;
    enemy_shot(w, {300.0f, 400.0f});
    tick(w);
    CHECK(roll(w).falling(3) == 4);
    CHECK(roll(w).wanted(3) == 1);

    // And one that is shot as it leaves is lost once.
    World end = flying(2);
    end.mission()->bonus_missed = false;
    roll(end).recorders.push_back(casing(kEighth, {60.0f, World::kHeight + 24.0f}));
    enemy_shot(end, {60.0f, World::kHeight + 19.0f});  // any lower and the shot is gone first
    const auto before = end.explosions().size();
    tick(end);
    CHECK(end.explosions().size() == before + 1);
}

TEST_CASE("a bundle that is twisted to one side spills most of it there") {
    for (const float way : {-1.0f, 1.0f}) {
        World w = flying(1);
        Recorder d = casing(4, {300.0f, 300.0f}, 5);
        d.age = 0.6f * Recorder::kStrapSeconds;
        while (d.strain() * way < 4.0f) {
            d.age += 0.01f;
            REQUIRE(d.age < Recorder::kStrapSeconds);
        }
        roll(w).recorders.push_back(d);
        enemy_shot(w, d.pos);
        run(w, 1.5f);
        REQUIRE(roll(w).recorders.size() == 4);
        float middle = 0.0f;
        for (const Recorder& r : roll(w).recorders) {
            middle += r.pos.x / 4.0f;
        }
        CHECK((middle - 300.0f) * way > 10.0f);
    }
}

TEST_CASE("what is the Ninth's has been hit before, and holds out one more") {
    World w = scene(2, false);
    while (roll(w).falling(kEighth) == 0 || roll(w).falling(kNinth) == 0) {
        run(w, 0.008f);
        REQUIRE(w.mission()->outcome == Outcome::Flying);
        for (const Recorder& d : roll(w).recorders) {
            CHECK(d.patched == (d.squadron == kNinth));
        }
    }
    roll(w).scow->timer = 1000.0f;
    w.mission()->bonus_missed = false;
    std::erase_if(roll(w).recorders, [](const Recorder& d) { return d.squadron != kNinth; });
    REQUIRE(roll(w).recorders.size() == 1);
    roll(w).recorders.front().pos.y = 300.0f;
    enemy_shot(w, roll(w).recorders.front().pos);
    tick(w);
    REQUIRE(roll(w).recorders.size() == 1);
    CHECK(roll(w).recorders.front().cracked);
    CHECK_FALSE(w.mission()->bonus_missed);
    CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.from_player(); }));
    enemy_shot(w, roll(w).recorders.front().pos);
    tick(w);
    CHECK(roll(w).recorders.empty());
    CHECK(w.mission()->bonus_missed);
}

TEST_CASE("in the last act the machines aim at what falls, if it is closer than the ship") {
    for (int act = 0; act < 3; ++act) {
        INFO("act " << act);
        World w = flying(act);
        const Vec2 gun{100.0f, 300.0f};
        CHECK_FALSE(w.recorder_target(gun).has_value());
        roll(w).recorders.push_back(casing(roll_call().rolls[static_cast<std::size_t>(act)].first, {150.0f, 400.0f}));
        const auto at = w.recorder_target(gun);
        REQUIRE(at.has_value() == (act == 2));
        if (act != 2) {
            continue;
        }
        CHECK(at->x == Approx(150.0f));
        CHECK(at->y > 400.0f);  // where it will be
        CHECK_FALSE(w.recorder_target({150.0f, 150.0f}).has_value());  // too far off
        CHECK(w.recorder_target({150.0f, 170.0f}).has_value());
        roll(w).recorders.push_back(casing(kNinth, {500.0f, -10.0f}));
        CHECK_FALSE(w.recorder_target({500.0f, 20.0f}).has_value());  // nor one that isn't on the screen yet
        roll(w).recorders.pop_back();
        CHECK_FALSE(w.recorder_target(w.player().position() + Vec2{0.0f, -60.0f}).has_value());
        roll(w).recorders.push_back(casing(kNinth, {100.0f, 340.0f}));
        roll(w).recorders.push_back(casing(kNinth, {100.0f, 440.0f}));
        CHECK(w.recorder_target(gun)->x == Approx(100.0f));  // the closest of them
        CHECK(w.recorder_target(gun)->y < 400.0f);
        roll(w).recorders.pop_back();
        // The ship is within reach as well, and closer.
        const Vec2 beside = w.player().position() + Vec2{0.0f, -100.0f};
        roll(w).recorders.push_back(casing(kNinth, beside + Vec2{150.0f, 0.0f}));
        CHECK_FALSE(w.recorder_target(beside).has_value());
        roll(w).recorders.pop_back();
        // And that is where a fighter shoots.
        roll(w).recorders.erase(roll(w).recorders.begin());
        roll(w).recorders.front().fall = 0.0f;
        w.spawn_enemy(EnemyKind::Fighter, {100.0f, 200.0f});
        for (int i = 0; std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.from_player(); }); ++i) {
            REQUIRE(i < 120 * 5);
            REQUIRE_FALSE(w.enemies().empty());
            w.enemies().front().pos = {100.0f, 200.0f};
            run(w, 0.008f);
        }
        const auto shot = std::ranges::find_if(w.bullets(), [](const Bullet& b) { return !b.from_player(); });
        const Vec2 way = (roll(w).recorders.front().pos - shot->pos).normalized();
        CHECK(shot->vel.x / shot->vel.length() == Approx(way.x).margin(0.1));
        REQUIRE(w.recorder_target(gun).has_value());
        w.mission()->outcome = Outcome::Lost;
        CHECK_FALSE(w.recorder_target(gun).has_value());
    }
}

// ---------------------------------------------------------------- mines

TEST_CASE("one throw in so many is one of Kane's mines") {
    World w = scene(0, false);
    int mines = 0;
    std::size_t before = 0;
    const int every = roll_call().rolls[0].mines;
    while (roll(w).scow->throws < every * 2) {
        w.player().make_invulnerable(0.05f);
        tick(w);
        REQUIRE(w.mission()->outcome == Outcome::Flying);
        mines += w.mission()->parcels.size() > before ? 1 : 0;
        before = w.mission()->parcels.size();
        for (const Parcel& p : w.mission()->parcels) {
            CHECK(p.gift);
        }
    }
    CHECK(mines == 2);
}

TEST_CASE("a mine that is caught costs the fullest open squadron two recorders") {
    World w = flying();
    roll(w).found = {5, 7, 6};
    mine_at(w, w.player().position());
    tick(w);
    CHECK(roll(w).found[0] == 5);
    CHECK(roll(w).found[1] == 5);
    CHECK(roll(w).found[2] == 6);
    roll(w).found = {9, 3, 5};
    mine_at(w, w.player().position());
    tick(w);
    CHECK(roll(w).found[0] == 9);
    CHECK(roll(w).found[1] == 3);
    CHECK(roll(w).found[2] == 3);
    CHECK(w.mission()->parcels.empty());
    CHECK_FALSE(w.mission()->bonus_missed);
    roll(w).found = {9, 0, 1};
    mine_at(w, w.player().position());
    tick(w);
    CHECK(roll(w).found[2] == 0);
    mine_at(w, w.player().position());  // and nothing if there is nothing
    tick(w);
    CHECK(found(w) == 9);
    CHECK(w.mission()->outcome == Outcome::Flying);
}

TEST_CASE("a mine that is shot, or falls by, does no harm") {
    World w = flying();
    roll(w).found = {4, 4, 4};
    mine_at(w, {200.0f, 300.0f});
    shoot(w, {200.0f, 300.0f});
    tick(w);
    tick(w);
    CHECK(w.mission()->parcels.empty());
    mine_at(w, {60.0f, World::kHeight});
    run(w, 1.0f);
    CHECK(w.mission()->parcels.empty());
    CHECK(found(w) == 12);
}

// ---------------------------------------------------------------- the acts

TEST_CASE("an act ends once its squadrons are found, and the next one starts with them") {
    World w = flying();
    roll(w).found = {9, 9, 8};
    hand_over(w, 2);
    CHECK(w.mission()->act == 1);
    CHECK(roll(w).squadrons_found() == 3);
    CHECK(found(w) == 27);
    CHECK(roll(w).scow->there());
    CHECK(roll(w).scow->load == roll_call().rolls[1].load);
    // Nothing is thrown over the words that open it, and then the bundles come.
    run(w, World::kMissionIntroSeconds);
    CHECK(roll(w).recorders.empty());
    for (int i = 0; roll(w).recorders.empty(); ++i) {
        REQUIRE(i < 120 * 6);
        run(w, 0.008f);
    }
    CHECK(roll(w).recorders.front().pieces == roll_call().rolls[1].bundle);
    CHECK(roll(w).recorders.front().fall == Recorder::kBundleFall);
}

TEST_CASE("a bundle holds no more than its squadron still wants") {
    World w = scene(1, false);
    roll(w).found = {9, 9, 9, 7, 9, 9, 9};
    for (int i = 0; roll(w).recorders.empty(); ++i) {
        REQUIRE(i < 120 * 12);
        run(w, 0.008f);
    }
    CHECK(roll(w).recorders.front().squadron == 3);
    CHECK(roll(w).recorders.front().pieces == 2);
    const Recorder thrown = roll(w).recorders.front();
    roll(w).scow->timer = 0.0f;
    run(w, 0.5f);
    CHECK(roll(w).recorders.size() == 1);  // nothing else is wanted while that may still be caught
    CHECK(roll(w).recorders.front().squadron == thrown.squadron);
}

TEST_CASE("Kane's own recorder comes last, again if it is broken, and ends the mission once it is caught") {
    World w = scene(2, false);
    const auto last_ones = [&] { return std::ranges::count(roll(w).recorders, RecorderKind::Kane, &Recorder::kind); };
    run(w, 12.0f);
    CHECK(last_ones() == 0);  // there is still a squadron to find
    roll(w).recorders.clear();
    w.mission()->parcels.clear();
    roll(w).found.fill(9);
    roll(w).found[kEighth] = 8;
    roll(w).recorders.push_back(casing(kEighth, {60.0f, 0.0f}));
    roll(w).scow->timer = 0.0f;
    run(w, 1.0f);
    CHECK(last_ones() == 0);  // nor while the last of it is in the air
    roll(w).recorders.clear();
    roll(w).found.fill(9);
    tick(w);
    CHECK(w.mission()->outcome == Outcome::Flying);
    const auto next_last = [&] {
        for (int i = 0; last_ones() == 0; ++i) {
            REQUIRE(i < 120 * 12);
            run(w, 0.008f);
        }
    };
    next_last();
    run(w, 7.0f);
    CHECK(last_ones() == 1);  // one at a time
    CHECK(roll(w).falling(kNinth) == 0);
    w.mission()->bonus_missed = false;
    CHECK(roll(w).recorders.front().patched);
    roll(w).recorders.front().pos.y = World::kHeight + 30.0f;
    run(w, 0.02f);
    CHECK(last_ones() == 0);
    CHECK(w.mission()->bonus_missed);
    CHECK(w.mission()->outcome == Outcome::Flying);
    next_last();
    Recorder& his = roll(w).recorders.front();
    his.pos = w.player().position();
    his.anchor_x = his.pos.x;
    tick(w);
    CHECK(roll(w).last);
    CHECK(w.mission()->outcome == Outcome::Won);
    CHECK(found(w) == RollCall::kSquadrons * RollCall::kPieces);
}

// ---------------------------------------------------------------- the bonus

TEST_CASE("the bonus is paid for a flight from the start, and not for one from a later act") {
    for (const int from : {0, 2}) {
        World w = flying(from);
        CHECK(w.mission()->retried == (from > 0));
        w.mission()->act = 2;
        w.mission()->bonus_missed = false;
        roll(w).recorders.clear();
        roll(w).found.fill(9);
        Recorder his = casing(kNinth, w.player().position());
        his.kind = RecorderKind::Kane;
        const auto score = w.score();
        roll(w).recorders.push_back(his);
        tick(w);
        REQUIRE(w.mission()->outcome == Outcome::Won);
        CHECK(w.score() == score + 50);
        CHECK(w.mission()->bonus_won == (from == 0));
    }
}

TEST_CASE("a mine can cost the mission") {
    World w = flying();
    roll(w).found = {9, 9, 8};
    roll(w).scow->load = 2;
    mine_at(w, w.player().position());
    tick(w);
    run(w, 0.02f);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::RecordersLost);
}

TEST_CASE("a recorder that is caught is heard") {
    World w = flying();
    (void)w.take_sounds();
    hand_over(w, 0);
    const std::vector<SoundCue> heard = w.take_sounds();
    CHECK(std::ranges::any_of(heard, [](const SoundCue& c) { return c.sound == Sound::Catch; }));
}

TEST_CASE("only what belongs to the Ninth costs the bonus") {
    for (const int squadron : {kEighth, kNinth}) {
        World w = flying(2);
        w.mission()->bonus_missed = false;
        roll(w).recorders.push_back(casing(squadron, {60.0f, World::kHeight}));
        run(w, 0.5f);
        CHECK(w.mission()->bonus_missed == (squadron == kNinth));
        CHECK((w.mission()->radio == mishap_call("roll_call")) == (squadron == kNinth));
        w.mission()->radio = nullptr;
        roll(w).recorders.push_back(casing(squadron, {60.0f, World::kHeight}));
        run(w, 0.5f);
        CHECK(w.mission()->radio == nullptr);  // Bear says it once
    }
    // A mine can break it, too.
    World w = flying(2);
    w.mission()->bonus_missed = false;
    roll(w).found[kEighth] = 1;
    roll(w).found[kNinth] = 4;
    mine_at(w, w.player().position());
    tick(w);
    CHECK(roll(w).found[kNinth] == 2);
    CHECK(w.mission()->bonus_missed);
}

// ---------------------------------------------------------------- the end

TEST_CASE("the scow leaves once all are found, with nothing left in the air") {
    World w = flying(2);
    roll(w).found.fill(9);
    roll(w).last = true;
    roll(w).recorders.push_back(casing(kNinth, {100.0f, 200.0f}));
    mine_at(w, {100.0f, 100.0f});
    w.mission()->bonus_missed = false;
    tick(w);
    REQUIRE(w.mission()->outcome == Outcome::Won);
    CHECK(roll(w).recorders.empty());
    CHECK(w.mission()->parcels.empty());
    const float y = roll(w).scow->pos.y;
    shoot(w, roll(w).scow->pos, 1000.0f);
    tick(w);
    CHECK(roll(w).scow->flash == 0.0f);
    run(w, 1.0f);
    CHECK(roll(w).scow->pos.y < y - 100.0f);
    CHECK(roll(w).recorders.empty());
    CHECK_FALSE(w.mission()->bonus_missed);
}

TEST_CASE("after a loss the rest falls, and nothing of it counts") {
    World w = flying(1);
    roll(w).scow->load = 0;
    roll(w).recorders.push_back(casing(3, {300.0f, 200.0f}, 5));
    tick(w);
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::RecordersLost);
    const int before = found(w);
    hand_over(w, 3);
    CHECK(found(w) == before);
    CHECK(roll(w).recorders.size() == 2);
    const float y = roll(w).recorders.back().pos.y;
    run(w, 0.2f);
    CHECK(roll(w).recorders.back().pos.y > y + 10.0f);
    const int broken = roll(w).scow->throws;
    run(w, 5.0f);  // the result comes, and nothing more is thrown
    CHECK(roll(w).scow->throws == broken);
}

// ---------------------------------------------------------------- what is said, and the edges of it all

TEST_CASE("a finished squadron, a broken strap and Kane's own recorder are each called out") {
    const auto said = [](const World& w, Cue cue) { return ((w.mission()->said >> static_cast<unsigned>(cue)) & 1U) != 0; };
    World w = flying(1);
    hand_over(w, 3);
    CHECK_FALSE(said(w, Cue::SquadronFound));
    roll(w).found[3] = 8;
    hand_over(w, 3);
    CHECK(said(w, Cue::SquadronFound));
    CHECK_FALSE(said(w, Cue::BundleBroke));
    roll(w).recorders.push_back(casing(4, {100.0f, 300.0f}, 5));
    roll(w).recorders.back().age = Recorder::kStrapSeconds;
    run(w, 0.05f);
    CHECK(said(w, Cue::BundleBroke));

    World end = flying(2);
    roll(end).found.fill(9);
    CHECK_FALSE(said(end, Cue::LastThrown));
    roll(end).scow->timer = 0.0f;
    run(end, 0.05f);
    REQUIRE(roll(end).recorders.size() == 1);
    CHECK(said(end, Cue::LastThrown));
}

TEST_CASE("Tanaka has something to say once a recorder is shot out of the scow") {
    const auto said = [](const World& w) { return ((w.mission()->said >> static_cast<unsigned>(Cue::ScowShaken)) & 1U) != 0; };
    World w = flying();
    Scow& scow = *roll(w).scow;
    scow.since = 100.0f;
    shoot(w, scow.pos, Scow::kShake * w.wave().difficulty.enemy_hp * 0.5f);
    tick(w);
    CHECK_FALSE(said(w));
    shoot(w, roll(w).scow->pos, Scow::kShake * w.wave().difficulty.enemy_hp * 0.6f);
    tick(w);
    CHECK(said(w));
}

TEST_CASE("each recorder of a bundle scores, and the next throw follows a mine sooner") {
    World w = flying(1);
    const auto score = w.score();
    hand_over(w, 4, 5);
    CHECK(w.score() == score + 250);

    const RollPlan& plan = roll_call().rolls[0];
    World mined = flying();
    roll(mined).scow->throws = plan.mines - 1;
    roll(mined).scow->timer = 0.0f;
    tick(mined);
    REQUIRE(mined.mission()->parcels.size() == 1);
    CHECK(roll(mined).scow->timer == Approx(0.6f * plan.gap).margin(0.02));
}

TEST_CASE("a bundle isn't thrown as far to the side as a recorder is") {
    World w = scene(1, false);
    float most = 0.0f;
    for (int bundles = 0; bundles < 40; ++bundles) {
        roll(w).recorders.clear();
        w.mission()->parcels.clear();
        roll(w).scow->load = 200;
        roll(w).scow->timer = std::min(roll(w).scow->timer, 0.0f);
        run(w, bundles == 0 ? 6.0f : 0.009f);
        for (const Recorder& d : roll(w).recorders) {
            most = d.pieces > 1 ? std::max(most, std::abs(d.drift)) : most;
        }
    }
    CHECK(most > 60.0f);
    CHECK(most <= 122.0f);  // half of as far as it can be from the scow
}

TEST_CASE("nothing breaks a recorder above the screen, and nobody aims at one that is about to leave it") {
    World w = flying(2);
    roll(w).recorders.push_back(casing(kEighth, {60.0f, -12.0f}));
    roll(w).recorders.back().fall = 0.0f;
    enemy_shot(w, {60.0f, -8.0f});
    tick(w);
    CHECK(roll(w).recorders.size() == 1);
    roll(w).recorders.front().pos = {60.0f, World::kHeight - 30.0f};
    CHECK_FALSE(w.recorder_target({60.0f, World::kHeight - 120.0f}).has_value());
    roll(w).recorders.front().pos.y = World::kHeight - 60.0f;
    CHECK(w.recorder_target({60.0f, World::kHeight - 120.0f}).has_value());
}

TEST_CASE("a mine passes by a ship that is down, and the bonus isn't missed once it is over") {
    World w = flying();
    roll(w).found = {4, 4, 4};
    while (w.player().alive()) {
        if (!w.player().invulnerable()) {
            enemy_shot(w, w.player().position());
        }
        tick(w);
    }
    mine_at(w, w.player().position());
    tick(w);
    CHECK(w.mission()->parcels.size() == 1);
    CHECK(found(w) == 12);

    World lost = flying(2);
    lost.mission()->bonus_missed = false;
    lost.mission()->outcome = Outcome::Lost;
    roll(lost).recorders.push_back(casing(kNinth, {60.0f, World::kHeight + 23.0f}));
    run(lost, 0.05f);
    CHECK(roll(lost).recorders.empty());
    CHECK_FALSE(lost.mission()->bonus_missed);
}

TEST_CASE("the autopilot gets under what falls, and up to a bundle") {
    World w = flying(1);
    roll(w).recorders.push_back(casing(3, {120.0f, 420.0f}));
    CHECK(demo_input(w).move.x < 0.0f);
    roll(w).recorders.push_back(casing(3, {480.0f, 330.0f}, 5));
    CHECK(demo_input(w).move.x > 0.0f);
    CHECK(demo_input(w).move.y < 0.0f);
}
