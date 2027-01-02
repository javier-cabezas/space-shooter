// The Ninth Seat: the ship ahead and how long it stays on the scope, the lamp, what sleeps in the yard and what watches it.

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/story.hpp"
#include "game/world.hpp"

using namespace shooter;
using Kind = LaneThing::Kind;
using Outcome = MissionState::Outcome;

namespace {

constexpr float kTick = 1.0f / 120.0f;
constexpr Vec2 kShip{300.0f, 600.0f};

const MissionSpec& night() {
    const auto it = std::ranges::find_if(missions(), [](const MissionSpec& m) { return !m.chases.empty(); });
    REQUIRE(it != missions().end());
    return *it;
}

Chase& chase(World& w) { return w.mission()->chase; }

bool said(const World& w, Cue cue) { return ((w.mission()->said >> static_cast<unsigned>(cue)) & 1U) != 0; }

void tick(World& w, const PlayerInput& in = {}) {
    w.background().asteroids().clear();
    w.tick(in);
}

void run(World& w, float seconds, const PlayerInput& in = {}) {
    for (int i = 0; i < static_cast<int>(std::lround(seconds / kTick)); ++i) {
        tick(w, in);
    }
}

/// In an act with nothing about but the ship and the one that it follows, and its announcement over.
World in_yard(int act = 0, Hull hull = Hull::Lance) {
    World w(hull, 5);
    w.set_auto_restart(false);
    if (act > 0) {
        w.resume_mission(night(), {.act = act});
    } else {
        w.begin_mission(night());
    }
    w.set_spawning(false);
    w.start_wave(night().acts[static_cast<std::size_t>(act)].first_wave + 1);
    w.mission()->act = act;
    while (w.player().invulnerable()) {
        tick(w);
    }
    MissionState& m = *w.mission();
    m.lane.things.clear();
    m.lane.leg = night().lane[static_cast<std::size_t>(act)].size();  // nothing more comes in
    m.lane.run = 0.0f;
    m.chase.blackouts = 99;  // nor does it put its lights out
    m.chase.dark = m.chase.blink = m.chase.bolt = 0.0f;
    m.chase.signal = 1.0f;
    m.chase.pos = {300.0f, 300.0f};
    m.chase.vel = {};
    w.player().teleport(kShip, World::play_bounds());
    return w;
}

/// For so long, with the ship ahead held where it is put.
void hold(World& w, Vec2 at, float seconds, const PlayerInput& in = {}) {
    for (int i = 0; i < static_cast<int>(std::lround(seconds / kTick)); ++i) {
        chase(w).pos = at;
        chase(w).vel = {};
        tick(w, in);
    }
}

LaneThing& put(World& w, Kind kind, Vec2 pos) {
    LaneThing t;
    t.kind = kind;
    t.pos = pos;
    t.anchor_x = pos.x;
    switch (kind) {
        case Kind::Sleeper: t.radius = LaneThing::kSleeperRadius, t.hp = LaneThing::kSleeperHp; break;
        case Kind::Watch: t.radius = LaneThing::kWatchRadius, t.hp = LaneThing::kWatchHp; break;
        case Kind::Wreck: t.radius = 17.0f, t.hp = LaneThing::kScrapHp; break;
        default: break;
    }
    return w.mission()->lane.things.emplace_back(t);
}

/// For so long, with everything in the lane held where it is.
void hold_things(World& w, float seconds, const PlayerInput& in = {}) {
    std::vector<Vec2> at;
    for (const LaneThing& t : w.mission()->lane.things) {
        at.push_back(t.pos);
    }
    for (int i = 0; i < static_cast<int>(std::lround(seconds / kTick)); ++i) {
        chase(w).signal = 1.0f;
        tick(w, in);
        auto& things = w.mission()->lane.things;
        if (things.size() != at.size()) {
            return;
        }
        for (std::size_t k = 0; k < at.size(); ++k) {
            things[k].pos = at[k];
        }
    }
}

void shoot(World& w, Vec2 pos, float damage = 1.0f, int wing = -1) {
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = pos;
    b.radius = 4.0f;
    b.damage = damage;
    b.wing = wing;
    w.add_bullet(b);
}

int things(const World& w, Kind kind) { return static_cast<int>(std::ranges::count(w.mission()->lane.things, kind, &LaneThing::kind)); }

void lose_ship(World& w) {
    while (w.player().alive()) {
        if (!w.player().invulnerable()) {
            put(w, Kind::Wreck, w.player().position());
        }
        w.mission()->chase.signal = 1.0f;
        tick(w);
    }
}

/// At the end of the last act, with the ship ahead about to stop.
World at_the_berth() {
    World w = in_yard(2);
    w.set_spawning(true);
    w.mission()->lane.run = lane_seconds(night().lane.back());
    tick(w);
    REQUIRE(chase(w).parting > 0.0f);
    return w;
}

}  // namespace

TEST_CASE("the yard is written down right, with something asleep in every act and Kane's lights in the last") {
    const MissionSpec& m = night();
    REQUIRE(m.chases.size() == m.acts.size());
    REQUIRE(m.lane.size() == m.acts.size());
    CHECK(m.heats.empty());
    CHECK(m.clock == 0.0f);
    CHECK(m.squad.empty());  // nobody else is out there
    for (std::size_t act = 0; act < m.lane.size(); ++act) {
        INFO("act " << act + 1);
        int asleep = 0;
        int lights = 0;
        for (const LaneLeg& leg : m.lane[act]) {
            float last = -1.0f;
            for (const LaneRow& row : leg.section->rows) {
                CHECK(row.cells.size() == static_cast<std::size_t>(kLaneCells));
                CHECK(row.cells.find_first_not_of(".#OoszW") == std::string_view::npos);
                CHECK(row.at > last);
                CHECK(row.at < leg.section->seconds);
                last = row.at;
                asleep += static_cast<int>(std::ranges::count(row.cells, 'z'));
                lights += static_cast<int>(std::ranges::count(row.cells, 'W'));
            }
        }
        CHECK(asleep >= 15);
        CHECK((lights > 0) == (act + 1 == m.lane.size()));
        CHECK(lane_seconds(m.lane[act]) > 120.0f);
        // Its lights are out for shorter than it takes to lose it, and on again before the act is over.
        const ChasePlan& plan = m.chases[act];
        CHECK((plan.blackouts > 0) == (act > 0));
        CHECK(plan.dark < Chase::kKeepSeconds);
        if (plan.blackouts > 0) {
            CHECK(plan.gap > 2.0f * plan.dark);
            CHECK(plan.first_blackout + plan.gap * static_cast<float>(plan.blackouts - 1) + 2.0f * plan.dark < lane_seconds(m.lane[act]));
        }
    }
}

TEST_CASE("there is a way through the yard past everything that sleeps in it") {
    constexpr float kStep = 4.0f;
    constexpr int kSpots = 141;
    constexpr float kDt = 1.0f / 60.0f;
    for (const HullSpec& hull : kHulls) {
        const World w(hull.hull, 1);
        const float r = w.player().spec().hitbox_radius;
        for (const LanePlan& plan : night().lane) {
            INFO(hull.name << " in act " << (&plan - night().lane.data()) + 1);
            Lane lane;
            lane.speed = Lane::throttle(kShip.y);
            std::vector<char> can(kSpots, 1);
            float carry = 0.0f;
            int least = kSpots;
            while (lane.run < lane_seconds(plan) - 0.01f) {
                lane.advance(plan, kShip.y, false, kDt);
                carry += w.player().max_speed() * 0.8f * kDt / kStep;
                const int step = static_cast<int>(carry);
                carry -= static_cast<float>(step);
                std::vector<char> next(kSpots, 0);
                int left = 0;
                for (int i = 0; i < kSpots; ++i) {
                    const auto from = can.begin() + std::max(i - step, 0);
                    const auto to = can.begin() + std::min(i + step, kSpots - 1) + 1;
                    const Vec2 at{20.0f + kStep * static_cast<float>(i), kShip.y};
                    const bool open = std::find(from, to, 1) != to && std::ranges::none_of(lane.things, [&](const LaneThing& t) { return t.touches(at, r); });
                    next[static_cast<std::size_t>(i)] = open ? 1 : 0;
                    left += open ? 1 : 0;
                }
                can = std::move(next);
                least = std::min(least, left);
            }
            CHECK(static_cast<float>(least) * kStep >= 40.0f);
        }
    }
}

TEST_CASE("the signal falls while the ship ahead is out of sight, and it is lost at nothing") {
    World w = in_yard();
    hold(w, {300.0f, -100.0f}, 2.0f);
    CHECK(chase(w).signal == Catch::Approx(1.0f - 2.0f / Chase::kKeepSeconds).margin(0.02));
    CHECK_FALSE(chase(w).seen);
    // In sight again it comes back, faster than it went.
    hold(w, {300.0f, 300.0f}, 0.4f);
    CHECK(chase(w).seen);
    CHECK(chase(w).signal == Catch::Approx(1.0f - 2.0f / Chase::kKeepSeconds + 0.4f / Chase::kFindSeconds).margin(0.02));
    hold(w, {300.0f, 300.0f}, Chase::kFindSeconds);
    CHECK(chase(w).signal == 1.0f);
    // Behind the ship and off the screen is no better.
    hold(w, {300.0f, World::kHeight + 40.0f}, 0.1f);
    CHECK_FALSE(chase(w).seen);
    hold(w, {300.0f, 300.0f}, 0.2f);
    CHECK(chase(w).signal == 1.0f);
    hold(w, {300.0f, -100.0f}, Chase::kKeepSeconds - 0.1f);
    CHECK(w.mission()->outcome == Outcome::Flying);
    hold(w, {300.0f, -100.0f}, 0.2f);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == MissionState::Loss::QuarryLost);
}

TEST_CASE("the bonus is for keeping at least half of the signal, and Wren says when it goes") {
    World w = in_yard();
    hold(w, {300.0f, -100.0f}, Chase::kKeepSeconds * 0.45f);
    CHECK_FALSE(w.mission()->bonus_missed);
    CHECK_FALSE(said(w, Cue::SignalLow));
    hold(w, {300.0f, -100.0f}, Chase::kKeepSeconds * 0.1f);
    CHECK(w.mission()->bonus_missed);
    CHECK(said(w, Cue::SignalLow));
}

TEST_CASE("nothing is lost of the signal without a ship, or while an act is announced") {
    World w = in_yard();
    hold(w, {300.0f, -100.0f}, 1.0f);
    lose_ship(w);
    REQUIRE_FALSE(w.player().alive());
    CHECK_FALSE(w.in_lamp(w.player().position()));  // the lamp is gone with it
    const float left = chase(w).signal;
    while (!w.player().alive()) {
        hold(w, {300.0f, -100.0f}, kTick);
        if (!w.player().alive()) {
            REQUIRE(chase(w).signal == left);
        }
    }
    World fresh(Hull::Lance, 5);
    fresh.set_auto_restart(false);
    fresh.begin_mission(night());
    REQUIRE(fresh.wave().phase == World::WavePhase::Intro);
    hold(fresh, {300.0f, -100.0f}, World::kMissionIntroSeconds * 0.8f);
    CHECK(chase(fresh).signal == 1.0f);
}

TEST_CASE("too close to it, it bolts, and it can't be overtaken") {
    World w = in_yard();
    chase(w).pos = {300.0f, kShip.y - Chase::kNear - 30.0f};
    tick(w);
    CHECK(chase(w).bolt == 0.0f);
    chase(w).pos = {300.0f, kShip.y - Chase::kNear + 5.0f};
    tick(w);
    CHECK(chase(w).bolt == Chase::kBoltSeconds);
    CHECK(said(w, Cue::QuarryBolts));
    const float from = chase(w).pos.y;
    run(w, Chase::kBoltSeconds);
    CHECK(chase(w).pos.y < from - 150.0f);
    CHECK(chase(w).bolt < 0.1f);

    // As fast as the ship may be.
    World fast = in_yard();
    fast.player().teleport({300.0f, Lane::kFastY}, World::play_bounds());
    chase(fast).pos = {300.0f, Lane::kFastY - Chase::kNear + 5.0f};
    run(fast, 1.5f);
    CHECK(fast.mission()->lane.pace() > 1.4f);
    const float then = chase(fast).pos.y;
    chase(fast).bolt = 1.0f;
    run(fast, 0.9f);
    CHECK(chase(fast).pos.y < then - 80.0f);

    // Off to the side and level with it is no better, nor is the top of the screen.
    World past = in_yard();
    past.player().teleport({40.0f, 310.0f}, World::play_bounds());
    chase(past).pos = {540.0f, 300.0f};
    PlayerInput up;
    up.move = {0.0f, -1.0f};
    for (int i = 0; i < 120 * 6; ++i) {
        tick(past, up);
        CHECK(chase(past).pos.y < 340.0f);
        chase(past).signal = 1.0f;
    }
    CHECK(chase(past).pos.y < past.player().position().y);
}

TEST_CASE("low down it gets away, and further up it is caught up with again") {
    World w = in_yard();
    w.player().teleport({300.0f, 860.0f}, World::play_bounds());
    for (int i = 0; i < 120 * 40; ++i) {
        chase(w).signal = 1.0f;
        w.mission()->lane.run = 0.0f;
        tick(w);
        REQUIRE(chase(w).pos.y >= Chase::kFarthest - 1.0f);
        REQUIRE(chase(w).pos.x >= 30.0f);
        REQUIRE(chase(w).pos.x <= World::kWidth - 30.0f);
    }
    CHECK(chase(w).pos.y < Chase::kFarthest + 60.0f);
    w.player().teleport({300.0f, Lane::kFastY}, World::play_bounds());
    float seconds = 0.0f;
    while (chase(w).pos.y < 60.0f && seconds < 20.0f) {
        chase(w).signal = 1.0f;
        w.mission()->lane.run = 0.0f;
        tick(w);
        seconds += kTick;
    }
    CHECK(seconds < Chase::kKeepSeconds);
}

TEST_CASE("a shot close by it makes it bolt, but not every one") {
    World w = in_yard();
    shoot(w, chase(w).pos + Vec2{Chase::kShotNear + 25.0f, 0.0f});
    tick(w);
    CHECK(chase(w).bolt == 0.0f);
    shoot(w, chase(w).pos + Vec2{Chase::kShotNear - 6.0f, 0.0f});
    tick(w);
    CHECK(chase(w).bolt > 0.0f);
    int bolts = 1;
    float before = chase(w).bolt;
    for (float t = 0.0f; t < Chase::kShotAgain - 0.5f; t += kTick) {
        chase(w).pos = {300.0f, 300.0f};
        shoot(w, chase(w).pos);
        tick(w);
        bolts += chase(w).bolt > before ? 1 : 0;
        before = chase(w).bolt;
    }
    CHECK(bolts == 1);
    for (float t = 0.0f; t < 1.0f; t += kTick) {
        chase(w).pos = {300.0f, 300.0f};
        shoot(w, chase(w).pos);
        tick(w);
        bolts += chase(w).bolt > before ? 1 : 0;
        before = chase(w).bolt;
    }
    CHECK(bolts == 2);
}

TEST_CASE("it puts its lights out as often as planned, after a flicker, and only the lamp finds it then") {
    World w = in_yard(1);
    const ChasePlan& plan = night().chases[1];
    chase(w).blackouts = 0;
    w.mission()->lane.run = plan.first_blackout - 0.1f;
    const int all = plan.blackouts;
    hold(w, {300.0f, 300.0f}, 0.3f);
    CHECK(chase(w).blackouts == 1);
    CHECK(chase(w).blink > 0.0f);
    CHECK(chase(w).dark == 0.0f);
    hold(w, {300.0f, 300.0f}, Chase::kBlinkSeconds);
    CHECK(chase(w).dark > 0.0f);
    CHECK_FALSE(chase(w).lights());
    CHECK(said(w, Cue::QuarryDark));
    // The nose is up, so the lamp is on it there, and it isn't off to the side.
    CHECK(chase(w).seen);
    hold(w, {520.0f, 300.0f}, 0.1f);
    CHECK_FALSE(chase(w).seen);
    hold(w, {300.0f, kShip.y - Chase::kLampReach - 30.0f}, 0.1f);
    CHECK_FALSE(chase(w).seen);
    hold(w, {520.0f, 300.0f}, plan.dark);
    CHECK(chase(w).dark == 0.0f);
    CHECK(chase(w).seen);
    // The next is as long after that as planned.
    w.mission()->lane.run = plan.first_blackout + plan.gap - 1.0f;
    hold(w, {300.0f, 300.0f}, 0.2f);
    CHECK(chase(w).blackouts == 1);
    w.mission()->lane.run = plan.first_blackout + plan.gap;
    hold(w, {300.0f, 300.0f}, 0.1f);
    CHECK(chase(w).blackouts == 2);
    // As far as the end of the act, and no more often than planned.
    w.mission()->lane.run = lane_seconds(night().lane[1]) - 8.0f;
    hold(w, {300.0f, 300.0f}, 2.0f);
    CHECK(chase(w).blackouts <= all);
    chase(w).blackouts = all;
    chase(w).dark = chase(w).blink = 0.0f;
    hold(w, {300.0f, 300.0f}, 1.0f);
    CHECK(chase(w).blackouts == all);
    CHECK(chase(w).blink == 0.0f);
}

TEST_CASE("the lamp shines where the nose points, and a little all round") {
    World w = in_yard();
    const Vec2 at = w.player().position();
    CHECK(w.in_lamp(at + Vec2{0.0f, -Chase::kLampReach + 5.0f}));
    CHECK_FALSE(w.in_lamp(at + Vec2{0.0f, -Chase::kLampReach - 5.0f}));
    CHECK(w.in_lamp(at + from_angle(Chase::kLampHalfDeg * 0.9f * kDegToRad, 300.0f)));
    CHECK_FALSE(w.in_lamp(at + from_angle(Chase::kLampHalfDeg * 1.1f * kDegToRad, 300.0f)));
    CHECK(w.in_lamp(at + Vec2{0.0f, Chase::kHalo - 5.0f}));
    CHECK_FALSE(w.in_lamp(at + Vec2{0.0f, Chase::kHalo + 5.0f}));
    PlayerInput right;
    right.aim_at = at + Vec2{400.0f, 0.0f};
    run(w, 1.0f, right);
    CHECK(w.in_lamp(w.player().position() + Vec2{300.0f, 0.0f}));
    CHECK_FALSE(w.in_lamp(w.player().position() + Vec2{0.0f, -300.0f}));
}

TEST_CASE("a sleeper wakes up if the lamp stays on it, and sleeps on if it is only glanced at") {
    World w = in_yard();
    put(w, Kind::Sleeper, {300.0f, 300.0f});
    put(w, Kind::Sleeper, {540.0f, 300.0f});  // beside the light
    hold_things(w, Chase::kStirSeconds * 0.8f);
    CHECK(things(w, Kind::Sleeper) == 2);
    CHECK(w.mission()->lane.things[0].age == Catch::Approx(0.8f).margin(0.03));
    CHECK(w.mission()->lane.things[1].age == 0.0f);
    PlayerInput away;
    away.aim_at = Vec2{40.0f, 700.0f};
    hold_things(w, Chase::kCalmSeconds * 0.8f + 0.5f, away);
    CHECK(w.mission()->lane.things[0].age == 0.0f);
    CHECK(chase(w).woken == 0);
    CHECK_FALSE(said(w, Cue::SleeperWakes));
    w.enemies().clear();
    PlayerInput back;
    back.aim_at = Vec2{300.0f, 100.0f};
    hold_things(w, Chase::kStirSeconds + 0.6f, back);
    CHECK(things(w, Kind::Sleeper) == 1);
    CHECK(chase(w).woken == 1);
    CHECK(said(w, Cue::SleeperWakes));
    REQUIRE(w.enemies().size() == 1);
    CHECK((w.enemies().front().pos - Vec2{300.0f, 300.0f}).length() < 60.0f);
    CHECK(w.enemies().front().hp == Catch::Approx(w.enemies().front().spec().hp * w.wave().difficulty.enemy_hp));
}

TEST_CASE("sleepers hear guns that are close, if they go on") {
    for (const Hull hull : {Hull::Lance, Hull::Aegis, Hull::Wisp}) {
        INFO(static_cast<int>(hull));
        World w = in_yard(0, hull);
        chase(w).pos = {40.0f, 200.0f};
        put(w, Kind::Sleeper, kShip + Vec2{Chase::kShotHeard - 20.0f, 0.0f});
        put(w, Kind::Sleeper, kShip + Vec2{-Chase::kShotHeard - 20.0f, 0.0f});
        PlayerInput fire;
        fire.fire = true;
        hold_things(w, Chase::kShotSeconds * 0.5f, fire);
        CHECK(things(w, Kind::Sleeper) == 2);
        hold_things(w, Chase::kCalmSeconds);  // it goes back to sleep
        CHECK(w.mission()->lane.things[0].age < 0.05f);
        hold_things(w, Chase::kShotSeconds + 0.3f, fire);
        REQUIRE(things(w, Kind::Sleeper) == 1);
        CHECK(w.mission()->lane.things.front().pos.x < kShip.x);  // too far off to hear it
        CHECK(w.mission()->lane.things.front().age == 0.0f);
    }
}

TEST_CASE("something blown up wakes what sleeps close to it, and nothing that isn't on the screen yet") {
    World w = in_yard();
    put(w, Kind::Wreck, {500.0f, 100.0f});
    put(w, Kind::Sleeper, {500.0f, 250.0f});
    put(w, Kind::Sleeper, {500.0f, 500.0f});  // too far
    put(w, Kind::Sleeper, {500.0f, -40.0f});  // not in yet
    shoot(w, {500.0f, 100.0f}, 1000.0f);
    tick(w);
    tick(w);
    CHECK(things(w, Kind::Wreck) == 0);
    CHECK(things(w, Kind::Sleeper) == 2);
    CHECK(chase(w).woken == 1);
    const LaneThing& above = w.mission()->lane.things.back();
    REQUIRE(above.pos.y < 0.0f);
    CHECK(above.age == 0.0f);
    // The lamp reaches past the top of the screen, but does nothing there.
    World high = in_yard();
    high.player().teleport({300.0f, 300.0f}, World::play_bounds());
    chase(high).pos = {40.0f, 60.0f};
    put(high, Kind::Sleeper, {300.0f, -50.0f});
    REQUIRE(high.in_lamp({300.0f, -50.0f}));
    hold_things(high, 0.5f);
    CHECK(high.mission()->lane.things.front().age == 0.0f);
}

TEST_CASE("the Rail Lance wakes the yard, and it is charged without a sound") {
    World w = in_yard();
    chase(w).pos = {40.0f, 200.0f};
    put(w, Kind::Sleeper, kShip + Vec2{-250.0f, -180.0f});
    w.loadout().special_charge = 1.0f;
    PlayerInput in;
    in.special = true;
    in.aim_at = Vec2{560.0f, 100.0f};
    hold_things(w, World::kLanceChargeSeconds + 0.1f, in);
    REQUIRE(things(w, Kind::Sleeper) == 1);
    CHECK(w.mission()->lane.things.front().age == 0.0f);
    in.special = false;
    run(w, 0.05f, in);
    CHECK(things(w, Kind::Sleeper) == 0);
    CHECK(chase(w).woken == 1);
}

TEST_CASE("the patrols come when they are due, however few are left") {
    World w = in_yard();
    w.set_spawning(true);
    const MissionWave& wave = night().waves[1];
    REQUIRE(wave.groups.size() == 2);
    const float due = wave.groups[0].delay + wave.groups[1].delay;
    int came = 0;
    for (float t = 0.0f; t < due - 0.5f; t += kTick) {
        came += w.enemies().empty() ? 0 : 1;
        w.enemies().clear();
        chase(w).signal = 1.0f;
        tick(w);
    }
    CHECK(came == 1);
}

TEST_CASE("a sleeper that is shot dies in its sleep, or wakes up with what is left of it") {
    World w = in_yard();
    put(w, Kind::Sleeper, {500.0f, 300.0f});
    shoot(w, {500.0f, 300.0f}, 1000.0f);
    run(w, 0.1f);
    CHECK(things(w, Kind::Sleeper) == 0);
    CHECK(w.enemies().empty());
    CHECK(chase(w).woken == 0);

    put(w, Kind::Sleeper, {500.0f, 300.0f});
    shoot(w, {500.0f, 300.0f}, LaneThing::kSleeperHp * 0.5f * w.wave().difficulty.enemy_hp);
    run(w, 0.1f);
    CHECK(things(w, Kind::Sleeper) == 0);
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies().front().hp == Catch::Approx(0.5f * w.enemies().front().spec().hp * w.wave().difficulty.enemy_hp));
}

TEST_CASE("flying into a sleeper costs a hull point, and it is gone") {
    World w = in_yard();
    const int hp = w.player().hp();
    put(w, Kind::Sleeper, w.player().position());
    tick(w);
    tick(w);
    CHECK(w.player().hp() == hp - 1);
    CHECK(things(w, Kind::Sleeper) == 0);
    CHECK(w.enemies().empty());
}

TEST_CASE("a watch light raises the alarm if it has the ship for a moment, and is out for a while then") {
    World w = in_yard(2);
    LaneThing& t = put(w, Kind::Watch, {300.0f, 400.0f});
    t.angle = 180.0f;  // down, at the ship
    put(w, Kind::Sleeper, {560.0f, 200.0f});
    put(w, Kind::Sleeper, {560.0f, -40.0f});
    hold_things(w, Chase::kWatchSeconds * 0.7f);
    CHECK(w.enemies().empty());
    hold_things(w, Chase::kWatchSeconds * 0.5f);
    CHECK(said(w, Cue::Watched));
    CHECK(things(w, Kind::Sleeper) == 1);  // what is on the screen is up
    CHECK(w.enemies().size() > 1);         // and there is company
    REQUIRE(w.mission()->lane.things.front().kind == Kind::Watch);
    CHECK(w.mission()->lane.things.front().age < 0.0f);
    w.enemies().clear();
    w.player().make_invulnerable(0.0f);
    std::erase_if(w.mission()->lane.things, [](const LaneThing& s) { return s.kind == Kind::Sleeper; });
    hold_things(w, Chase::kWatchBlind - 0.3f);
    CHECK(w.enemies().empty());
    hold_things(w, Chase::kWatchSeconds + 0.6f);
    CHECK_FALSE(w.enemies().empty());
}

TEST_CASE("behind a watch light, or far enough from it, there is nothing to fear") {
    for (const auto& [angle, pos] : {std::pair{0.0f, Vec2{300.0f, 400.0f}}, std::pair{180.0f, Vec2{300.0f, 600.0f - Chase::kWatchReach - 10.0f}},
                                     std::pair{180.0f + Chase::kWatchHalfDeg + 3.0f, Vec2{300.0f, 400.0f}}, std::pair{180.0f - Chase::kWatchHalfDeg - 3.0f, Vec2{300.0f, 400.0f}}}) {
        INFO(angle << " at " << pos.y);
        World w = in_yard(2);
        put(w, Kind::Watch, pos).angle = angle;
        hold_things(w, 2.0f);
        CHECK(w.enemies().empty());
        CHECK(w.mission()->lane.things.front().age == 0.0f);
    }
}

TEST_CASE("the lights turn as they come down the lane, those on the two sides opposite ways") {
    Lane lane;
    lane.speed = 1.0f;
    static constexpr std::array kRows{LaneRow{0.0f, "W........W"}};
    static constexpr LaneSection kSection{2.0f, kRows};
    static constexpr std::array kPlan{LaneLeg{&kSection}};
    lane.advance(kPlan, 600.0f, false, kTick);
    REQUIRE(lane.things.size() == 2);
    const float left = lane.things[0].angle;
    const float right = lane.things[1].angle;
    CHECK(left == Catch::Approx(90.0f).margin(1.0));  // inwards, both
    CHECK(right == Catch::Approx(270.0f).margin(1.0));
    lane.advance(kPlan, 600.0f, false, 1.0f);
    CHECK(lane.things[0].angle - left == Catch::Approx(Chase::kWatchTurn).margin(0.5));
    CHECK(right - lane.things[1].angle == Catch::Approx(Chase::kWatchTurn).margin(0.5));
}

TEST_CASE("there is no clock in the yard, and an act ends where its lane does") {
    World w = in_yard();
    const float clock = w.mission()->clock;
    w.spawn_enemy(EnemyKind::Drone, {500.0f, 200.0f});
    w.enemies().back().elite = true;
    shoot(w, {500.0f, 200.0f}, 10000.0f);
    run(w, 0.2f);
    REQUIRE(w.enemies().empty());
    CHECK(w.mission()->lane.notes.empty());
    CHECK(w.mission()->clock == clock);
    hold(w, {300.0f, 300.0f}, 5.0f);
    CHECK(w.mission()->outcome == Outcome::Flying);

    chase(w).signal = 0.2f;
    chase(w).pos = {300.0f, -200.0f};
    w.mission()->lane.run = lane_seconds(night().lane[0]) - 0.01f;
    run(w, 0.1f);
    CHECK(w.mission()->act == 1);
    CHECK(chase(w).blackouts == 0);
    CHECK(chase(w).signal == 1.0f);  // it is found again as the act is announced
    CHECK(chase(w).pos.y < -100.0f);  // it hasn't jumped,
    run(w, World::kMissionIntroSeconds);
    CHECK(chase(w).pos.y > 100.0f);  // but it is back in sight as the act begins
}

TEST_CASE("a later act of the chase begins with the ship ahead in its place") {
    World w(Hull::Aegis, 5);
    w.set_auto_restart(false);
    w.resume_mission(night(), {.act = 2});
    CHECK(chase(w).signal == 1.0f);
    CHECK(chase(w).pos.y == Chase::kPlace);
    CHECK(w.mission()->lane.behind == Catch::Approx(lane_seconds(night().lane[0]) + lane_seconds(night().lane[1])));
}

TEST_CASE("at the end it stops, leaves a crate, flickers and goes, and the crate is what wins") {
    World w = at_the_berth();
    chase(w).pos = {80.0f, -200.0f};  // from as far off as may be
    chase(w).parting = kTick;
    float seconds = 0.0f;
    while (!chase(w).crate && seconds < 12.0f) {
        tick(w);
        seconds += kTick;
        REQUIRE(w.mission()->outcome == Outcome::Flying);
    }
    REQUIRE(chase(w).crate);
    CHECK(said(w, Cue::CrateLeft));
    CHECK((chase(w).pos - Vec2{300.0f, Chase::kStopY}).length() < 45.0f);
    CHECK(chase(w).blink > 0.0f);
    CHECK(w.enemies().empty());  // nothing more comes
    run(w, 4.0f);
    CHECK(chase(w).gone);
    CHECK(chase(w).dark == 0.0f);
    CHECK(w.mission()->outcome == Outcome::Flying);
    w.player().teleport({300.0f, Chase::kCrateY + 20.0f}, World::play_bounds());
    tick(w);
    CHECK(w.mission_won());
    CHECK_FALSE(w.mission()->bonus_missed);
}

TEST_CASE("where the crate will be there is nothing to win yet, and nobody bolts from there") {
    World w = at_the_berth();
    w.player().teleport({300.0f, Chase::kCrateY}, World::play_bounds());
    chase(w).pos = {300.0f, Chase::kStopY};
    tick(w);
    CHECK_FALSE(w.mission_won());
    CHECK(chase(w).bolt == 0.0f);
    shoot(w, chase(w).pos);
    tick(w);
    CHECK(chase(w).bolt == 0.0f);
}

TEST_CASE("a ship that is lost at the berth comes back to the crate") {
    World w = at_the_berth();
    lose_ship(w);
    REQUIRE_FALSE(w.player().alive());
    run(w, 12.0f);
    CHECK(w.player().alive());
    CHECK(chase(w).crate);
    CHECK(w.mission()->outcome == Outcome::Flying);
    w.player().teleport({300.0f, Chase::kCrateY}, World::play_bounds());
    tick(w);
    CHECK(w.mission_won());
}

TEST_CASE("once it is lost nothing wakes any more, and the ship ahead flies on") {
    World w = in_yard();
    chase(w).signal = 0.001f;
    hold(w, {300.0f, -100.0f}, 0.1f);
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    put(w, Kind::Sleeper, {300.0f, 300.0f});
    const float y = chase(w).pos.y;
    hold_things(w, Chase::kStirSeconds + 0.2f);
    CHECK(things(w, Kind::Sleeper) == 1);
    CHECK(chase(w).pos.y < y);
    put(w, Kind::Wreck, {500.0f, 200.0f});
    put(w, Kind::Sleeper, {500.0f, 260.0f});
    shoot(w, {500.0f, 200.0f}, 1000.0f);
    tick(w);
    CHECK(w.mission()->lane.things.back().age == 0.0f);
}

TEST_CASE("with the crate aboard the ship flies off in full view") {
    World w = at_the_berth();
    chase(w).crate = true;
    w.player().teleport({300.0f, Chase::kCrateY}, World::play_bounds());
    tick(w);
    REQUIRE(w.mission_won());
    while (w.mission()->won_age() < MissionState::kWaggleAt + 0.6f) {
        tick(w);
    }
    CHECK(w.player().position().y > World::kHeight * 0.45f);
    while (w.mission()->won_age() < MissionState::kWonSeconds - 0.1f) {
        tick(w);
    }
    CHECK(w.player().position().y < 0.0f);
}

TEST_CASE("the ship ahead says goodbye and leaves however soon the crate is picked up") {
    World w = at_the_berth();
    w.player().teleport({300.0f, Chase::kCrateY}, World::play_bounds());
    chase(w).pos = {300.0f, Chase::kStopY};
    for (float t = 0.0f; !w.mission_won() && t < 4.0f; t += kTick) {
        tick(w);
    }
    REQUIRE(w.mission_won());
    CHECK(chase(w).blink > Chase::kBlinkSeconds - 0.1f);
    CHECK_FALSE(chase(w).gone);
    while (w.mission()->won_age() < MissionState::kWonSeconds - 0.5f) {
        tick(w);
    }
    CHECK(chase(w).gone);
}

TEST_CASE("a sleeper that has left the screen sleeps on") {
    World w = in_yard(2);
    put(w, Kind::Watch, {300.0f, 400.0f}).angle = 180.0f;
    put(w, Kind::Sleeper, {560.0f, World::kHeight + 15.0f});
    put(w, Kind::Sleeper, {560.0f, World::kHeight - 15.0f});
    hold_things(w, Chase::kWatchSeconds + 0.1f);
    REQUIRE(said(w, Cue::Watched));
    REQUIRE(things(w, Kind::Sleeper) == 1);
    CHECK(w.mission()->lane.things.back().pos.y > World::kHeight);

    World loud = in_yard();
    put(loud, Kind::Sleeper, {500.0f, World::kHeight + 15.0f});
    put(loud, Kind::Wreck, {500.0f, World::kHeight - 60.0f});
    shoot(loud, {500.0f, World::kHeight - 60.0f}, 1000.0f);
    tick(loud);
    REQUIRE(things(loud, Kind::Wreck) == 0);
    REQUIRE(things(loud, Kind::Sleeper) == 1);
    CHECK(loud.mission()->lane.things.front().age == 0.0f);
}

TEST_CASE("a machine that is shot down wakes nothing") {
    World w = in_yard();
    put(w, Kind::Sleeper, {500.0f, 260.0f});
    w.spawn_enemy(EnemyKind::Drone, {500.0f, 200.0f});
    shoot(w, {500.0f, 200.0f}, 10000.0f);
    run(w, 0.2f);
    REQUIRE(w.enemies().empty());
    REQUIRE(things(w, Kind::Sleeper) == 1);
    CHECK(w.mission()->lane.things.front().age == 0.0f);
}

TEST_CASE("the scope shows that the ship ahead is in sight while an act is announced as well") {
    World w = in_yard();
    hold(w, {300.0f, -200.0f}, 0.1f);
    REQUIRE_FALSE(chase(w).seen);
    w.mission()->lane.run = lane_seconds(night().lane[0]) - 0.001f;
    hold(w, {300.0f, -200.0f}, 0.05f);
    REQUIRE(w.mission()->act == 1);
    CHECK_FALSE(chase(w).seen);
    hold(w, {300.0f, 300.0f}, 0.1f);
    CHECK(chase(w).seen);
    CHECK(chase(w).signal == 1.0f);
}

TEST_CASE("it doesn't put its lights out while an act is announced") {
    World w(Hull::Lance, 5);
    w.set_auto_restart(false);
    w.resume_mission(night(), {.act = 1});
    w.mission()->lane.run = night().chases[1].first_blackout + 0.1f;
    run(w, World::kMissionIntroSeconds - 0.2f);
    CHECK(chase(w).blackouts == 0);
    run(w, 0.4f);
    CHECK(chase(w).blackouts == 1);
}

TEST_CASE("the ship ahead steers round what is in its way") {
    World w = in_yard();
    float nearest = 1000.0f;
    int passed = 0;
    for (int i = 0; i < 120 * 20; ++i) {
        if (i % 240 == 0) {
            w.mission()->lane.things.clear();
            put(w, Kind::Wreck, {chase(w).pos.x, chase(w).pos.y - 260.0f});
            ++passed;
        }
        chase(w).signal = 1.0f;
        tick(w);
        for (const LaneThing& t : w.mission()->lane.things) {
            nearest = std::min(nearest, (t.pos - chase(w).pos).length());
        }
    }
    CHECK(passed == 10);
    CHECK(nearest > 17.0f + Chase::kRoom * 0.6f);
}

TEST_CASE("a bolt is faster than it flies otherwise, however slow the ship is") {
    float y[2]{};
    for (const int bolting : {0, 1}) {
        World w = in_yard();
        w.player().teleport({300.0f, 860.0f}, World::play_bounds());
        run(w, 1.0f);
        chase(w).pos = {300.0f, 560.0f};
        chase(w).bolt = bolting == 1 ? Chase::kBoltSeconds : 0.0f;
        run(w, 1.6f);
        y[bolting] = chase(w).pos.y;
    }
    CHECK(y[0] - y[1] > Chase::kBoltPace * Lane::kFlow * 1.2f);
    CHECK(y[0] - y[1] < Chase::kBoltPace * Lane::kFlow * 1.7f);
}

TEST_CASE("every third machine that wakes up is a fighter") {
    World w = in_yard();
    std::vector<EnemyKind> kinds;
    for (int i = 0; i < 6; ++i) {
        put(w, Kind::Sleeper, {560.0f, 200.0f}).age = 1.0f;
        tick(w);
        REQUIRE(w.enemies().size() == 1);
        kinds.push_back(w.enemies().front().kind);
        w.enemies().clear();
    }
    constexpr EnemyKind kDart = EnemyKind::Dart;
    constexpr EnemyKind kFighter = EnemyKind::Fighter;
    CHECK(kinds == std::vector{kDart, kDart, kFighter, kDart, kDart, kFighter});
}

TEST_CASE("a watch light forgets the ship again, and doesn't see one that can't be hit") {
    World w = in_yard(2);
    put(w, Kind::Watch, {300.0f, 400.0f}).angle = 180.0f;
    hold_things(w, Chase::kWatchSeconds * 0.7f);
    w.mission()->lane.things.front().angle = 0.0f;
    hold_things(w, 0.6f);
    CHECK(w.mission()->lane.things.front().age < 0.05f);
    w.mission()->lane.things.front().angle = 180.0f;
    hold_things(w, Chase::kWatchSeconds * 0.7f);
    CHECK_FALSE(said(w, Cue::Watched));

    World safe = in_yard(2);
    put(safe, Kind::Watch, {300.0f, 400.0f}).angle = 180.0f;
    safe.player().make_invulnerable(3.0f);
    hold_things(safe, 1.0f);
    CHECK_FALSE(said(safe, Cue::Watched));
    CHECK(safe.mission()->lane.things.front().age == 0.0f);
}

TEST_CASE("sleepers don't hear the guns of others, nor shots that left long ago") {
    for (const int whose : {0, 1, 2}) {
        INFO(whose);
        World w = in_yard();
        put(w, Kind::Sleeper, kShip + Vec2{Chase::kShotHeard - 40.0f, 0.0f});
        for (float t = 0.0f; t < Chase::kShotSeconds + 0.3f && things(w, Kind::Sleeper) == 1; t += kTick) {
            Bullet b;
            b.kind = BulletKind::Laser;
            b.pos = {60.0f, 700.0f};
            b.radius = 4.0f;
            b.wing = whose == 1 ? 0 : -1;
            b.age = whose == 2 ? 0.5f : 0.0f;
            w.add_bullet(b);
            hold_things(w, kTick);
        }
        CHECK(things(w, Kind::Sleeper) == (whose == 0 ? 0 : 1));
    }
}

TEST_CASE("the crate is only picked up by a ship that is there") {
    World w = at_the_berth();
    lose_ship(w);
    w.player().teleport({300.0f, Chase::kCrateY}, World::play_bounds());
    REQUIRE_FALSE(w.player().alive());
    REQUIRE((w.player().position() - Vec2{300.0f, Chase::kCrateY}).length() < Chase::kCrateRadius);
    chase(w).crate = true;
    for (int i = 0; i < 20 && !w.player().alive(); ++i) {
        tick(w);
        CHECK_FALSE(w.mission_won());
    }
}
