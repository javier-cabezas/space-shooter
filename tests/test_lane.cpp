// The lane of a Race mission: that it can be flown, and what the gates, walls and doors do.

#include <algorithm>
#include <cmath>
#include <string_view>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/world.hpp"

using namespace shooter;
using Kind = LaneThing::Kind;
using Outcome = MissionState::Outcome;

namespace {

constexpr float kTick = 1.0f / 120.0f;

const MissionSpec& race() {
    const auto it = std::ranges::find(missions(), MissionKind::Race, &MissionSpec::kind);
    REQUIRE(it != missions().end());
    return *it;
}

/// In an act of the race with nothing about, its announcement over and the lane still empty.
World in_act(int act, Hull hull = Hull::Lance) {
    World w(hull, 5);
    w.set_auto_restart(false);
    if (act > 0) {
        w.resume_mission(race(), {.act = act});
    } else {
        w.begin_mission(race());
    }
    w.set_spawning(false);
    w.start_wave(race().acts[static_cast<std::size_t>(act)].first_wave + 1);  // not one that is announced
    w.mission()->act = act;
    while (w.player().invulnerable()) {
        w.background().asteroids().clear();
        w.tick({});
    }
    w.mission()->lane.things.clear();
    w.mission()->lane.leg = race().lane[static_cast<std::size_t>(act)].size();  // nothing more comes in
    w.mission()->clock = 60.0f;
    return w;
}

void run(World& w, float seconds, const PlayerInput& in = {}) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds / kTick)); ++i) {
        w.background().asteroids().clear();
        w.tick(in);
    }
}

/// Puts something in the lane, this far above the ship.
void put(World& w, Kind kind, float above, float beside = 0.0f) {
    LaneThing t;
    t.kind = kind;
    t.pos = w.player().position() + Vec2{beside, -above};
    t.anchor_x = t.pos.x;
    t.radius = kind == Kind::Wreck ? 31.0f : 0.0f;
    t.hp = kind == Kind::Poster ? LaneThing::kPosterHp : 0.0f;
    w.mission()->lane.things.push_back(t);
}

/// The end of the last act, with the doors standing in front of the ship.
World at_the_doors(float clock) {
    World w = in_act(2);
    Lane& lane = w.mission()->lane;
    lane.run = lane_seconds(race().lane.back()) - 0.02f;
    w.player().teleport({World::kWidth * 0.5f, 600.0f}, World::play_bounds());
    run(w, 0.1f);
    lane.things.clear();
    REQUIRE(lane.door_y(race().lane.back()) == Catch::Approx(Lane::kDoorY).margin(0.5));
    w.mission()->clock = clock;
    lane.seen = 0.0f;
    return w;
}

/// Every act of every mission with a lane.
struct LaneOf {
    std::string_view mission;
    int act = 0;
    LanePlan plan;
};
std::vector<LaneOf> lanes() {
    std::vector<LaneOf> all;
    for (const MissionSpec& m : missions()) {
        for (const LanePlan& plan : m.lane) {
            all.push_back({m.id, static_cast<int>(&plan - m.lane.data()) + 1, plan});
        }
    }
    return all;
}

void shoot(World& w, Vec2 pos, BulletKind kind, float damage = 1.0f) {
    Bullet b;
    b.kind = kind;
    b.pos = pos;
    b.radius = 4.0f;
    b.damage = damage;
    w.add_bullet(b);
}

}  // namespace

TEST_CASE("every row of the lane is ten cells wide and in order, and every act has gates") {
    for (const LanePlan& plan : race().lane) {
        int gates = 0;
        for (const LaneLeg& leg : plan) {
            float last = -1.0f;
            for (const LaneRow& row : leg.section->rows) {
                CHECK(row.cells.size() == static_cast<std::size_t>(kLaneCells));
                CHECK(row.cells.find_first_not_of(".#=OosG") == std::string_view::npos);
                CHECK(row.at > last);
                CHECK(row.at < leg.section->seconds);
                last = row.at;
                gates += static_cast<int>(std::ranges::count(row.cells, 'G'));
            }
        }
        CHECK(gates >= 20);
        CHECK(lane_seconds(plan) > 120.0f);
    }
}

TEST_CASE("there is a way through every lane for every ship, however fast it goes") {
    constexpr float kStep = 2.0f;
    constexpr float kLeft = 20.0f;
    constexpr int kSpots = 281;
    constexpr float kDt = 1.0f / 60.0f;
    for (const HullSpec& hull : kHulls) {
        const World w(hull.hull, 1);
        const float r = w.player().spec().hitbox_radius;
        for (const float y : {Lane::kFastY, 600.0f, Lane::kSlowY}) {
            for (const auto& [mission, act, plan] : lanes()) {
                INFO(hull.name << " at " << y << " in act " << act << " of " << mission);
                Lane lane;
                lane.speed = Lane::throttle(y);
                // Everywhere the ship can have got to without flying into anything but cloth.
                std::vector<char> can(kSpots, 1);
                float carry = 0.0f;
                int least = kSpots;
                // To the end of the lane, and on until the last of it is past the ship.
                const auto coming = [&] {
                    return std::ranges::any_of(lane.things, [&](const LaneThing& t) { return t.pos.y < y + 60.0f; });
                };
                while (lane.run < lane_seconds(plan) - 0.01f || coming()) {
                    const bool on = lane.run < lane_seconds(plan) - 0.01f;
                    lane.advance(on ? plan : LanePlan{}, y, !on, kDt);
                    if (!on) {  // the next act has begun, at the same speed
                        lane.speed = Lane::throttle(y);
                    }
                    carry += w.player().max_speed() * 0.9f * kDt / kStep;
                    const int step = static_cast<int>(carry);
                    carry -= static_cast<float>(step);
                    std::vector<char> next(kSpots, 0);
                    int left = 0;
                    for (int i = 0; i < kSpots; ++i) {
                        const auto from = can.begin() + std::max(i - step, 0);
                        const auto to = can.begin() + std::min(i + step, kSpots - 1) + 1;
                        const Vec2 at{kLeft + kStep * static_cast<float>(i), y};
                        const bool open = std::find(from, to, 1) != to && std::ranges::none_of(lane.things, [&](const LaneThing& t) {
                                              return t.hp <= 0.0f && t.touches(at, r);
                                          });
                        next[static_cast<std::size_t>(i)] = open ? 1 : 0;
                        left += open ? 1 : 0;
                    }
                    can = std::move(next);
                    least = std::min(least, left);
                }
                CHECK(static_cast<float>(least) * kStep >= 30.0f);
            }
        }
    }
}

TEST_CASE("the higher the ship flies, the faster the lane goes by") {
    const auto gone_by = [](float y) {
        World w = in_act(0);
        w.player().teleport({300.0f, y}, World::play_bounds());
        run(w, 1.0f);  // to get up to speed
        const float from = w.mission()->lane.run;
        w.player().make_invulnerable(3.0f);
        run(w, 1.0f);
        return w.mission()->lane.run - from;
    };
    CHECK(gone_by(Lane::kSlowY) == Catch::Approx(Lane::kSlowest).margin(0.02));
    CHECK(gone_by(Lane::kFastY) == Catch::Approx(Lane::kFastest).margin(0.02));
}

TEST_CASE("flying through a gate adds time, and flying past it doesn't") {
    for (const float beside : {0.0f, LaneThing::kGateHalf - 6.0f, LaneThing::kGateHalf + 6.0f}) {
        World w = in_act(0);
        put(w, Kind::Gate, 20.0f, beside);
        const float clock = w.mission()->clock;
        run(w, 0.5f);
        const bool through = beside < LaneThing::kGateHalf;
        CHECK(w.mission()->lane.gates == (through ? 1 : 0));
        CHECK(w.mission()->lane.gates_missed == (through ? 0 : 1));
        CHECK(w.mission()->clock == Catch::Approx(clock - 0.5f + (through ? Lane::kGateSeconds : 0.0f)).margin(0.02));
    }
}

TEST_CASE("the clock never holds more than it can") {
    World w = in_act(0);
    w.mission()->clock = Lane::kMostClock - 1.0f;
    put(w, Kind::Gate, 20.0f);
    run(w, 0.3f);
    CHECK(w.mission()->lane.gates == 1);
    CHECK(w.mission()->clock <= Lane::kMostClock);
}

TEST_CASE("flying into a wall costs a hull point and speed, and the wall gives way") {
    World w = in_act(1);
    put(w, Kind::Barrier, 40.0f);
    const int hp = w.player().hp();
    const float pace = w.mission()->lane.pace();
    run(w, 0.3f);
    CHECK(w.player().hp() == hp - 1);
    CHECK(w.mission()->lane.pace() < pace * 0.7f);
    CHECK(std::ranges::none_of(w.mission()->lane.things, [](const LaneThing& t) { return t.kind == Kind::Barrier; }));
    run(w, Lane::kCrashSeconds);
    CHECK(w.mission()->lane.drag == 0.0f);
}

TEST_CASE("a ship that can't be hurt still loses speed to a wall") {
    World w = in_act(1);
    w.player().make_invulnerable(5.0f);
    put(w, Kind::Barrier, 40.0f);
    const int hp = w.player().hp();
    run(w, 0.3f);
    CHECK(w.player().hp() == hp);
    CHECK(w.mission()->lane.drag > 0.0f);
}

TEST_CASE("cloth can be shot away and a wall can't, and both stop shots from either side") {
    for (const Kind kind : {Kind::Poster, Kind::Barrier}) {
        World w = in_act(1);
        w.player().teleport({300.0f, 800.0f}, World::play_bounds());
        put(w, kind, 400.0f);
        const Vec2 at = w.mission()->lane.things.front().pos;
        shoot(w, at, BulletKind::EnemyOrb);
        w.tick({});
        CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.from_player() && !b.dead; }));
        REQUIRE(w.mission()->lane.things.size() == 1);
        shoot(w, w.mission()->lane.things.front().pos, BulletKind::Laser, 1000.0f);
        run(w, 2.0f * kTick);
        CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.dead; }));
        const bool there = std::ranges::any_of(w.mission()->lane.things, [&](const LaneThing& t) { return t.kind == kind; });
        CHECK(there == (kind == Kind::Barrier));
    }
}

TEST_CASE("an act of the race ends where its lane does, and the next begins with more time") {
    World w = in_act(0);
    Lane& lane = w.mission()->lane;
    lane.run = lane_seconds(race().lane[0]) - 0.05f;
    put(w, Kind::Gate, 400.0f);  // still on its way when the act changes
    const float clock = w.mission()->clock;
    run(w, 0.3f);
    CHECK(w.mission()->act == 1);
    CHECK(w.wave().act_start);
    CHECK(lane.run == 0.0f);
    CHECK(lane.behind == Catch::Approx(lane_seconds(race().lane[0])).margin(0.01));
    CHECK(w.mission()->clock == Catch::Approx(clock + Lane::kActSeconds).margin(0.1));
    REQUIRE(w.checkpoint().has_value());
    CHECK(w.checkpoint()->clock == Catch::Approx(w.mission()->clock).margin(0.01));
    w.player().make_invulnerable(10.0f);
    run(w, 3.0f);
    CHECK(lane.gates + lane.gates_missed == 1);  // it came by all the same
}

TEST_CASE("a later act is begun again with a fair clock, as far down the lane as it was") {
    World w(Hull::Lance, 3);
    w.resume_mission(race(), {.act = 2, .clock = 3.0f});
    CHECK(w.mission()->clock == Lane::kLeastClock);
    CHECK(w.mission()->lane_done() > 0.6f);
    w.resume_mission(race(), {.act = 1, .clock = 70.0f});
    CHECK(w.mission()->clock == 70.0f);
}

TEST_CASE("the last ship lost as an act ends is still a loss, and the next act isn't reached") {
    World w = in_act(0);
    w.player().teleport({40.0f, 600.0f}, World::play_bounds());
    for (int guard = 0; guard < 120 * 60 && !(w.lives() == 1 && w.player().alive() && w.player().hp() == 1); ++guard) {
        w.mission()->clock = 60.0f;
        w.mission()->lane.run = 0.0f;
        if (w.player().alive() && !w.player().invulnerable()) {
            put(w, Kind::Barrier, 0.0f);
        }
        w.tick({});
    }
    while (w.player().invulnerable()) {
        w.tick({});
    }
    REQUIRE(w.lives() == 1);
    REQUIRE(w.player().hp() == 1);
    w.mission()->lane.run = lane_seconds(race().lane[0]) - 0.0001f;
    put(w, Kind::Barrier, 0.0f);
    w.tick({});
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->act == 0);
    CHECK_FALSE(w.checkpoint().has_value());
}

TEST_CASE("a gate that comes by while there is no ship is there for the next one") {
    World w = in_act(0);
    w.player().teleport({300.0f, 200.0f}, World::play_bounds());
    const int lives = w.lives();
    while (w.lives() == lives) {
        if (!w.player().invulnerable()) {
            put(w, Kind::Barrier, 0.0f);
        }
        w.tick({});
    }
    REQUIRE_FALSE(w.player().alive());
    w.mission()->lane.things.clear();
    put(w, Kind::Gate, 40.0f);
    run(w, World::kRespawnDelay + 0.1f);
    REQUIRE(w.player().alive());
    REQUIRE(w.mission()->lane.things.size() == 1);
    CHECK_FALSE(w.mission()->lane.things.front().missed);
    run(w, 3.0f);
    CHECK(w.mission()->lane.gates == 1);
    CHECK(w.mission()->lane.gates_missed == 0);
}

TEST_CASE("a ship that got through near the top isn't pulled back through the doors") {
    World w = at_the_doors(60.0f);
    Lane& lane = w.mission()->lane;
    lane.run -= (Lane::kDoorY - 90.0f) / Lane::kFlow;  // they have only just come in
    w.player().teleport({300.0f, 60.0f}, World::play_bounds());
    w.tick({});
    REQUIRE(w.mission_won());
    const float time = lane.time;
    while (w.mission()->won_age() < 0.85f) {  // when they shut
        w.tick({});
        REQUIRE(w.player().position().y <= 62.0f);
    }
    CHECK(lane.door_y(race().lane.back()) == Catch::Approx(Lane::kDoorY).margin(1.0));
    CHECK(lane.time == time);
}

TEST_CASE("time won at the doors frees them, and they stick for as long the next time") {
    World w = at_the_doors(0.01f);
    run(w, Lane::kStickSeconds * 0.8f);
    REQUIRE(w.mission()->lane.stuck > 0.0f);
    w.mission()->clock = 1.0f;
    w.tick({});
    CHECK(w.mission()->lane.stuck == 0.0f);
    run(w, 1.0f + Lane::kStickSeconds * 0.8f);
    CHECK(w.mission()->outcome == Outcome::Flying);
}

TEST_CASE("a bomb leaves what is off the screen alone") {
    World w = in_act(1);
    w.player().teleport({300.0f, 700.0f}, World::play_bounds());
    put(w, Kind::Poster, -(World::kHeight + 20.0f - 700.0f), 200.0f);
    put(w, Kind::Poster, 300.0f, 200.0f);
    const auto score = w.score();
    PlayerInput in{};
    in.bomb = true;
    w.tick(in);
    CHECK(w.score() == score + 50);
}

TEST_CASE("the Rail Lance goes through walls, and leaves what is off the screen alone") {
    World w = in_act(1);
    w.player().teleport({300.0f, 500.0f}, World::play_bounds());
    const auto fire = [&](Vec2 at, float below) {
        w.mission()->lane.things.clear();
        put(w, Kind::Poster, -below);
        const auto score = w.score();
        w.loadout().special_charge = 1.0f;
        PlayerInput in{};
        in.aim_at = at;
        run(w, 0.5f, in);  // to turn round
        w.mission()->lane.things.clear();
        put(w, Kind::Poster, -below);
        in.special = true;
        for (int i = 0; i < static_cast<int>((World::kLanceChargeSeconds + 0.2f) / kTick); ++i) {
            for (LaneThing& t : w.mission()->lane.things) {
                t.pos.y = w.player().position().y + below;
            }
            w.tick(in);
        }
        in.special = false;
        run(w, 2.0f * kTick, in);
        REQUIRE(w.loadout().special_charge < 0.5f);
        return w.score() - score;
    };
    CHECK(fire({300.0f, 0.0f}, -300.0f) == 50);
    CHECK(fire({300.0f, 890.0f}, World::kHeight + 20.0f - 500.0f) == 0);
}

TEST_CASE("the bonus is for getting there before Tanaka, from the start") {
    World again = at_the_doors(60.0f);
    REQUIRE(again.mission()->retried);
    PlayerInput on{};
    on.move.y = -1.0f;
    run(again, 3.0f, on);
    REQUIRE(again.mission_won());
    CHECK_FALSE(again.mission()->bonus_won);
    for (const bool late : {false, true}) {
        World w = at_the_doors(60.0f);
        w.mission()->retried = false;
        w.mission()->lane.behind -= 4.0f;  // the ship can be through a little before the lane has come to rest
        w.mission()->lane.time = race().par + (late ? 0.0f : -2.0f);
        PlayerInput up{};
        up.move.y = -1.0f;
        run(w, 3.0f, up);
        REQUIRE(w.mission_won());
        CHECK(w.mission()->bonus_won == !late);
        CHECK(w.mission()->ahead() == !late);
    }
}

TEST_CASE("the doors let the ship through the gap and nowhere else") {
    PlayerInput up{};
    up.move.y = -1.0f;
    World through = at_the_doors(60.0f);
    run(through, 3.0f, up);
    CHECK(through.mission_won());

    for (const float x : {40.0f, 130.0f, 470.0f, 560.0f}) {
        INFO(x);
        World w = at_the_doors(20.0f);
        w.player().teleport({x, 600.0f}, World::play_bounds());
        run(w, 3.0f, up);
        CHECK_FALSE(w.mission_won());
        CHECK(w.player().position().y > Lane::kDoorY + Lane::kDoorHalf);
    }
}

TEST_CASE("the doors push a ship between them into the gap as they close, and it can always go on") {
    World w = at_the_doors(30.0f);
    const float edge = w.mission()->lane.door_gap(30.0f) * 0.5f - w.player().spec().hitbox_radius;
    w.player().teleport({300.0f + edge - 1.0f, Lane::kDoorY + 10.0f}, World::play_bounds());
    w.mission()->clock = 28.5f;  // they have come in a little
    w.tick({});
    CHECK(w.player().position().x < 300.0f + edge - 1.0f);
    PlayerInput up{};
    up.move.y = -1.0f;
    run(w, 1.0f, up);
    CHECK(w.mission_won());
}

TEST_CASE("the doors close as the ship gets to them, however much time is left, and stay open a little") {
    World w = at_the_doors(80.0f);
    CHECK(w.mission()->lane.door_gap(80.0f) == Lane::kDoorOpen);
    run(w, Lane::kDoorCloses * 0.5f);
    CHECK(w.mission()->lane.door_gap(80.0f) < Lane::kDoorOpen * 0.7f);
    run(w, Lane::kDoorCloses);
    CHECK(w.mission()->lane.door_gap(w.mission()->clock) == Lane::kDoorStuck);
    CHECK(w.mission()->outcome == Outcome::Flying);
}

TEST_CASE("the doors stick when the clock runs out, for a while") {
    World w = at_the_doors(0.01f);
    run(w, Lane::kStickSeconds - 0.3f);
    CHECK(w.mission()->outcome == Outcome::Flying);
    CHECK(w.mission()->lane.door_gap(0.0f) == Lane::kDoorStuck);
    World late = w;
    PlayerInput up{};
    up.move.y = -1.0f;
    w.player().teleport({300.0f, Lane::kDoorY + 60.0f}, World::play_bounds());
    run(w, 0.29f, up);
    run(w, 0.4f, up);
    run(late, 0.5f);
    CHECK(w.mission_won());
    CHECK(late.mission()->outcome == Outcome::Lost);
    CHECK(late.mission()->loss == MissionState::Loss::OutOfTime);
}

TEST_CASE("out of sight of the doors, running out of time is the end") {
    World w = in_act(2);
    w.mission()->clock = 0.01f;
    run(w, 0.1f);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == MissionState::Loss::OutOfTime);
}

TEST_CASE("the doors stop shots, and the gap between them doesn't") {
    World w = at_the_doors(30.0f);
    shoot(w, {60.0f, Lane::kDoorY - 30.0f}, BulletKind::EnemyOrb);  // well inside them, but not at their middle
    shoot(w, {300.0f, Lane::kDoorY}, BulletKind::EnemyOrb);
    w.tick({});
    CHECK(std::ranges::count_if(w.bullets(), [](const Bullet& b) { return !b.dead; }) == 1);
}

TEST_CASE("the doors stop a shot that is fired from under the field too", "[dive]") {
    for (const float x : {80.0f, 300.0f}) {  // against a leaf, and through the gap
        World w = at_the_doors(60.0f);
        w.set_dives(true);
        Bullet b;
        b.pos = {x, Lane::kDoorY + Lane::kDoorHalf + 20.0f};
        b.vel = {0.0f, -600.0f};
        b.low = true;
        w.add_bullet(b);
        run(w, 0.15f);
        CHECK(w.bullets().empty() == (x < 300.0f));
    }
}
