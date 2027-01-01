// Keeping Count: the race with Tanaka for Kane's beacons, his messengers and the mast at the end.

#include <algorithm>
#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/world.hpp"

using namespace shooter;
using Kind = LaneThing::Kind;
using Outcome = MissionState::Outcome;

namespace {

constexpr float kTick = 1.0f / 120.0f;

const MissionSpec& count() {
    const auto it = std::ranges::find_if(missions(), [](const MissionSpec& m) { return !m.heats.empty(); });
    REQUIRE(it != missions().end());
    return *it;
}

void tick(World& w, const PlayerInput& in = {}) {
    w.background().asteroids().clear();
    w.tick(in);
}

void run(World& w, float seconds, const PlayerInput& in = {}) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds / kTick)); ++i) {
        tick(w, in);
    }
}

/// In a heat with nothing about but the ship and Tanaka, who holds her fire for now, and its announcement over.
World in_heat(int act, Hull hull = Hull::Lance) {
    World w(hull, 5);
    w.set_auto_restart(false);
    if (act > 0) {
        w.resume_mission(count(), {.act = act});
    } else {
        w.begin_mission(count());
    }
    w.set_spawning(false);
    w.start_wave(count().acts[static_cast<std::size_t>(act)].first_wave + 1);
    w.mission()->act = act;
    while (w.player().invulnerable()) {
        tick(w);
    }
    MissionState& m = *w.mission();
    m.lane.things.clear();
    m.lane.notes.clear();
    m.lane.leg = count().lane[static_cast<std::size_t>(act)].size();  // nothing more comes in
    m.lane.run = 0.0f;
    m.race.runners = 99;  // nor does a messenger
    m.clock = 50.0f;
    REQUIRE(m.wingman(Wing::Tanaka) != nullptr);
    m.squad.front().cooldown = 1000.0f;
    return w;
}

LaneThing& put(World& w, Kind kind, Vec2 pos) {
    LaneThing t;
    t.kind = kind;
    t.pos = pos;
    t.anchor_x = pos.x;
    switch (kind) {
        case Kind::Beacon: t.radius = LaneThing::kBeaconRadius, t.hp = LaneThing::kBeaconHp; break;
        case Kind::Lamp: t.radius = LaneThing::kLampRadius, t.hp = LaneThing::kLampHp; break;
        case Kind::Runner: t.radius = LaneThing::kRunnerRadius, t.hp = LaneThing::kRunnerHp, t.passed = true; break;
        case Kind::Wreck: t.radius = 31.0f; break;
        default: break;
    }
    return w.mission()->lane.things.emplace_back(t);
}

void shoot(World& w, Vec2 pos, float damage = 1000.0f, int wing = -1) {
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = pos;
    b.radius = 4.0f;
    b.damage = damage;
    b.wing = wing;
    w.add_bullet(b);
}

Wingman& tanaka(World& w) {
    const auto it = std::ranges::find(w.mission()->squad, Wing::Tanaka, &Wingman::who);
    REQUIRE(it != w.mission()->squad.end());
    return *it;
}

int things(const World& w, Kind kind) {
    return static_cast<int>(std::ranges::count(w.mission()->lane.things, kind, &LaneThing::kind));
}

}  // namespace

TEST_CASE("the lane of beacons is written down right, with enough of them in every heat") {
    const MissionSpec& m = count();
    REQUIRE(m.heats.size() == static_cast<std::size_t>(BeaconRace::kHeats));
    REQUIRE(m.lane.size() == m.heats.size());
    for (std::size_t act = 0; act < m.lane.size(); ++act) {
        INFO("heat " << act + 1);
        int beacons = 0;
        int lamps = 0;
        for (const LaneLeg& leg : m.lane[act]) {
            float last = -1.0f;
            for (const LaneRow& row : leg.section->rows) {
                CHECK(row.cells.size() == static_cast<std::size_t>(kLaneCells));
                CHECK(row.cells.find_first_not_of(".#=OosBL") == std::string_view::npos);
                CHECK(row.at > last);
                CHECK(row.at < leg.section->seconds);
                last = row.at;
                beacons += static_cast<int>(std::ranges::count(row.cells, 'B'));
                lamps += static_cast<int>(std::ranges::count(row.cells, 'L'));
            }
        }
        CHECK(beacons >= 45);
        CHECK(lamps == (act == 2 ? 6 : 0));
        const HeatPlan& heat = m.heats[act];
        CHECK(heat.first_runner + heat.gap * static_cast<float>(heat.runners) < lane_seconds(m.lane[act]));  // time for each
    }
}

TEST_CASE("a beacon counts for whoever puts it out, and keeps the alarm back") {
    for (const bool hers : {false, true}) {
        World w = in_heat(0);
        put(w, Kind::Beacon, {200.0f, 300.0f});
        const float clock = w.mission()->clock;
        const auto score = w.score();
        shoot(w, {200.0f, 300.0f}, 1000.0f, hers ? static_cast<int>(Wing::Tanaka) : -1);
        run(w, 2.0f * kTick);
        const BeaconRace& r = w.mission()->race;
        CHECK(r.own == (hers ? 0 : 1));
        CHECK(r.hers == (hers ? 1 : 0));
        CHECK(things(w, Kind::Beacon) == 0);
        CHECK(w.score() == score + (hers ? 0 : 150));
        CHECK(w.mission()->clock == Catch::Approx(clock + (hers ? BeaconRace::kHerSeconds : BeaconRace::kOwnSeconds)).margin(0.05));
        REQUIRE(w.mission()->lane.notes.size() == 1);
        CHECK(w.mission()->lane.notes.front().hers == hers);
    }
}

TEST_CASE("a beacon takes several shots, from either of them, and the last one counts") {
    World w = in_heat(0);
    put(w, Kind::Beacon, {200.0f, 300.0f});
    const float half = LaneThing::kBeaconHp * 0.6f * w.wave().difficulty.enemy_hp;
    shoot(w, {200.0f, 300.0f}, half, static_cast<int>(Wing::Tanaka));
    run(w, 2.0f * kTick);
    REQUIRE(things(w, Kind::Beacon) == 1);
    CHECK(w.mission()->race.hers == 0);
    shoot(w, w.mission()->lane.things.front().pos, half);
    run(w, 2.0f * kTick);
    CHECK(things(w, Kind::Beacon) == 0);
    CHECK(w.mission()->race.own == 1);
    CHECK(w.mission()->race.hers == 0);
}

TEST_CASE("a beacon that is left lit brings the alarm closer, once, and Wren says so") {
    World w = in_heat(0);
    put(w, Kind::Beacon, {60.0f, World::kHeight + 10.0f});
    const float clock = w.mission()->clock;
    run(w, 0.3f);
    CHECK(w.mission()->race.lit == 1);
    CHECK(w.mission()->clock == Catch::Approx(clock - 0.3f - BeaconRace::kLitSeconds).margin(0.05));
    CHECK((w.mission()->said & (1u << static_cast<unsigned>(Cue::LeftLit))) != 0);
    REQUIRE(w.mission()->lane.notes.size() == 1);
    CHECK(w.mission()->lane.notes.front().seconds == -static_cast<int>(BeaconRace::kLitSeconds));
    run(w, 1.0f);
    CHECK(w.mission()->race.lit == 1);
    CHECK(w.mission()->race.own + w.mission()->race.hers == 0);
}

TEST_CASE("flying into a beacon costs a hull point and counts for nobody") {
    World w = in_heat(0);
    put(w, Kind::Beacon, w.player().position() - Vec2{0.0f, 20.0f});
    const int hp = w.player().hp();
    run(w, 0.2f);
    CHECK(w.player().hp() == hp - 1);
    CHECK(things(w, Kind::Beacon) == 0);
    CHECK(w.mission()->race.own + w.mission()->race.hers == 0);
    CHECK(w.mission()->race.lit == 0);
    CHECK(w.mission()->lane.drag > 0.0f);
}

TEST_CASE("Tanaka flies into things as the ship does, and it costs her speed") {
    const auto height = [](Kind kind) {  // where she is a second after flying into it
        World w = in_heat(0);
        tanaka(w).pos = {300.0f, 500.0f};
        tanaka(w).vel = {};
        put(w, kind, {300.0f, kind == Kind::Gate ? -500.0f : 495.0f});
        tick(w);
        CHECK(w.mission()->lane.things.size() == (kind == Kind::Gate ? 1u : 0u));
        CHECK((w.mission()->race.drag > 0.0f) == (kind != Kind::Gate));
        CHECK(w.mission()->race.hers == 0);
        run(w, 1.0f);
        return tanaka(w).pos.y;
    };
    const float clear = height(Kind::Gate);
    CHECK(height(Kind::Beacon) > clear + 10.0f);
    CHECK(height(Kind::Wreck) > clear + 40.0f);
}

TEST_CASE("Tanaka shoots beacons by herself, and never one behind shutters") {
    World w = in_heat(0);
    w.player().teleport({500.0f, 800.0f}, World::play_bounds());
    tanaka(w).pos = {200.0f, 600.0f};
    tanaka(w).cooldown = 0.0f;
    put(w, Kind::Beacon, {200.0f, 250.0f});
    for (int i = 0; i < 360 && things(w, Kind::Beacon) > 0; ++i) {
        tick(w);
    }
    CHECK(w.mission()->race.hers == 1);

    World shut = in_heat(2);
    tanaka(shut).pos = {200.0f, 600.0f};
    tanaka(shut).cooldown = 0.0f;
    put(shut, Kind::Lamp, {200.0f, 250.0f}).swing = LaneThing::kOpen + 0.1f;
    tick(shut);
    CHECK(tanaka(shut).cooldown == 0.0f);
    shut.mission()->lane.things.front().swing = 0.0f;
    tick(shut);
    CHECK(tanaka(shut).cooldown > 0.0f);
}

TEST_CASE("Tanaka shoots faster behind and slower ahead, within bounds") {
    const auto rest = [](int own, int hers) {
        World w = in_heat(0);
        w.mission()->race.own = own;
        w.mission()->race.hers = hers;
        tanaka(w).pos = {200.0f, 600.0f};
        tanaka(w).cooldown = 0.0f;
        put(w, Kind::Beacon, {200.0f, 250.0f});
        tick(w);
        return tanaka(w).cooldown;
    };
    CHECK(rest(4, 4) == Catch::Approx(BeaconRace::kCooldown));
    CHECK(rest(6, 4) == Catch::Approx(BeaconRace::kCooldown * (1.0f - 2.0f * BeaconRace::kKeen)));
    CHECK(rest(4, 6) == Catch::Approx(BeaconRace::kCooldown * (1.0f + 2.0f * BeaconRace::kKeen)));
    CHECK(rest(60, 4) == Catch::Approx(BeaconRace::kCooldown * (1.0f - BeaconRace::kMostKeen)));
    CHECK(rest(4, 60) == Catch::Approx(BeaconRace::kCooldown * (1.0f + BeaconRace::kMostKeen)));
}

TEST_CASE("Tanaka stays on the screen however fast or slowly the ship flies, and out of its way") {
    for (const float y : {Lane::kFastY, 600.0f, Lane::kSlowY}) {
        for (const auto& [own, hers] : {std::pair{0, 30}, std::pair{30, 0}}) {
            World w = in_heat(0);
            w.player().make_invulnerable(1000.0f);
            w.mission()->race.own = own;
            w.mission()->race.hers = hers;
            w.player().teleport({300.0f, y}, World::play_bounds());
            run(w, 4.0f);
            for (int i = 0; i < 120 * 12; ++i) {
                w.mission()->clock = 50.0f;
                tick(w);
                const Vec2 at = tanaka(w).pos;
                REQUIRE(at.x >= 29.0f);
                REQUIRE(at.x <= World::kWidth - 29.0f);
                REQUIRE(at.y >= BeaconRace::kFront - 21.0f);
                REQUIRE(at.y <= BeaconRace::kBack + 1.0f);
                REQUIRE((at - w.player().position()).length() > 40.0f);
            }
        }
    }
}

TEST_CASE("Tanaka comes to rest at the bottom of her stretch, without trembling") {
    World w = in_heat(0);
    w.player().make_invulnerable(1000.0f);
    w.mission()->race.hers = 30;
    w.player().teleport({300.0f, Lane::kFastY}, World::play_bounds());
    run(w, 8.0f);
    int turns = 0;
    float before = tanaka(w).vel.y;
    for (int i = 0; i < 120 * 5; ++i) {
        w.mission()->clock = 50.0f;
        tick(w);
        turns += tanaka(w).vel.y * before < 0.0f ? 1 : 0;
        before = tanaka(w).vel.y;
    }
    CHECK(tanaka(w).pos.y > BeaconRace::kBack - 80.0f);
    CHECK(turns < 2);
}

TEST_CASE("right behind Tanaka the lane goes by faster") {
    const auto pace = [](Vec2 behind) {
        World w = in_heat(0);
        w.player().make_invulnerable(100.0f);
        for (int i = 0; i < 180; ++i) {
            const Vec2 at = tanaka(w).pos = {300.0f, 400.0f};
            w.player().teleport(at + behind, World::play_bounds());
            tick(w);
        }
        return w.mission()->lane.speed - Lane::throttle(400.0f + behind.y);
    };
    CHECK(pace({0.0f, 150.0f}) == Catch::Approx(Lane::kWake).margin(0.02));
    CHECK(pace({BeaconRace::kWakeHalf + 5.0f, 150.0f}) == Catch::Approx(0.0f).margin(0.02));
    CHECK(pace({0.0f, BeaconRace::kWakeFar + 10.0f}) == Catch::Approx(0.0f).margin(0.02));
    CHECK(pace({0.0f, -100.0f}) == Catch::Approx(0.0f).margin(0.02));
}

TEST_CASE("Tanaka drops back to a ship that is down to its last hull point, once a heat") {
    World w = in_heat(0);
    while (w.player().hp() > 1) {
        put(w, Kind::Wreck, w.player().position());
        do {
            CHECK(w.mission()->race.help == 0.0f);
            tick(w);
        } while (w.player().invulnerable() && w.player().hp() > 1);
    }
    tick(w);
    REQUIRE(w.player().alive());
    CHECK(w.mission()->race.help > BeaconRace::kHelpSeconds - 0.1f);
    w.player().make_invulnerable(30.0f);
    run(w, 4.0f);
    CHECK(std::abs(tanaka(w).pos.y - w.player().position().y) < 40.0f);
    CHECK(std::abs(tanaka(w).pos.x - w.player().position().x) < Wingman::kApart + 30.0f);
    run(w, 3.0f);
    CHECK(w.mission()->race.help == 0.0f);
    w.mission()->race.last_hull = 3;  // as if it had been mended and hurt again
    tick(w);
    CHECK(w.mission()->race.help == 0.0f);
}

TEST_CASE("a ship that is lost in one hit leaves Tanaka's help for the next one") {
    World w = in_heat(0);
    MissionState& m = *w.mission();
    while (w.player().alive()) {
        m.race.last_hull = 3;
        m.race.helped = true;  // whatever happens on the way there
        put(w, Kind::Wreck, w.player().position());
        if (w.player().hp() == 1) {
            m.race.helped = false;
            m.race.last_hull = 1;
        }
        tick(w);
    }
    CHECK_FALSE(m.race.helped);
    m.lane.things.clear();
    while (!w.player().alive() || w.player().invulnerable()) {
        m.clock = 50.0f;
        tick(w);
    }
    REQUIRE(w.player().hp() > 1);
    CHECK_FALSE(m.race.helped);
    while (w.player().hp() > 1) {
        put(w, Kind::Wreck, w.player().position());
        tick(w);
        m.clock = 50.0f;
    }
    tick(w);
    CHECK(m.race.help > 0.0f);
}

TEST_CASE("Tanaka leaves the beacons alone while she helps") {
    World w = in_heat(0);
    w.player().make_invulnerable(100.0f);
    w.player().teleport({500.0f, 600.0f}, World::play_bounds());
    tanaka(w).pos = {200.0f, 600.0f};
    tanaka(w).cooldown = 0.0f;
    w.mission()->race.help = 1.0f;
    put(w, Kind::Beacon, {200.0f, 250.0f});
    tick(w);
    CHECK(tanaka(w).cooldown == 0.0f);
    w.mission()->race.help = 0.0f;
    tick(w);
    CHECK(tanaka(w).cooldown > 0.0f);
}

TEST_CASE("what Tanaka shoots out of her way is no score of yours") {
    for (const bool hers : {true, false}) {
        World w = in_heat(1);
        LaneThing& t = put(w, Kind::Poster, {300.0f, 300.0f});
        t.hp = 0.1f;
        Bullet b;
        b.pos = {300.0f, 300.0f};
        b.radius = 4.0f;
        b.damage = 5.0f;
        b.wing = hers ? 0 : -1;
        const auto score = w.score();
        w.add_bullet(b);
        tick(w);
        CHECK(things(w, Kind::Poster) == 0);
        CHECK(w.score() == score + (hers ? 0U : 50U));
    }
}

TEST_CASE("Tanaka's lead on a lamp ends where the lane does") {
    const auto aim = [](float left) {
        World w = in_heat(2);
        w.mission()->lane.run = lane_seconds(count().lane[2]) - left;
        w.mission()->lane.speed = 1.0f;
        tanaka(w).pos = {300.0f, 600.0f};
        tanaka(w).cooldown = 0.0f;
        put(w, Kind::Lamp, {400.0f, 300.0f});
        w.player().teleport({60.0f, 850.0f}, World::play_bounds());
        tick(w);
        const auto shot = std::ranges::find_if(w.bullets(), [](const Bullet& b) { return b.wing >= 0; });
        REQUIRE(shot != w.bullets().end());
        const LaneThing& lamp = w.mission()->lane.things.front();
        // Where it would be at the height of the lamp, from where she stands.
        return shot->pos.x + shot->vel.x * (lamp.pos.y - shot->pos.y) / shot->vel.y - lamp.pos.x;
    };
    CHECK(std::abs(aim(0.0f)) < 4.0f);
    CHECK(aim(5.0f) > 15.0f);
}

TEST_CASE("the messengers of a heat come one after another, announced, from behind and not under the ship") {
    for (const float x : {60.0f, 300.0f, 540.0f}) {
        World w = in_heat(1);
        MissionState& m = *w.mission();
        const HeatPlan& heat = count().heats[1];
        m.race.runners = 0;
        w.player().teleport({x, 700.0f}, World::play_bounds());
        for (int n = 0; n < heat.runners; ++n) {
            m.lane.run = heat.first_runner + heat.gap * static_cast<float>(n) - 0.05f;
            tick(w);
            REQUIRE(m.race.warning == 0.0f);
            while (m.race.warning == 0.0f) {
                REQUIRE(m.lane.run < heat.first_runner + heat.gap * static_cast<float>(n) + 0.05f);
                tick(w);
            }
            CHECK(m.race.runners == n + 1);
            CHECK(things(w, Kind::Runner) == 0);
            CHECK(m.race.runner_x >= 50.0f);
            CHECK(m.race.runner_x <= World::kWidth - 50.0f);
            CHECK(std::abs(m.race.runner_x - w.player().position().x) >= 109.0f);
            run(w, BeaconRace::kRunnerWarn + 0.02f);
            REQUIRE(things(w, Kind::Runner) == 1);
            CHECK(m.lane.things.back().pos.y > World::kHeight);
            m.lane.things.clear();
        }
        m.lane.run = lane_seconds(count().lane[1]) - 5.0f;
        run(w, 2.0f);
        CHECK(m.race.runners == heat.runners);
        CHECK(m.race.warning == 0.0f);
    }
}

TEST_CASE("a messenger counts for three, and one that gets away brings the alarm closer") {
    World w = in_heat(1);
    put(w, Kind::Runner, {300.0f, 300.0f});
    shoot(w, {300.0f, 300.0f});
    const float clock = w.mission()->clock;
    run(w, 2.0f * kTick);
    CHECK(w.mission()->race.own == BeaconRace::kRunnerWorth);
    CHECK(w.mission()->clock == Catch::Approx(clock + 3.0f * BeaconRace::kOwnSeconds).margin(0.05));

    World away = in_heat(1);
    put(away, Kind::Runner, {300.0f, -25.0f});
    away.player().teleport({300.0f, 860.0f}, World::play_bounds());
    const float before = away.mission()->clock;
    run(away, 0.4f);
    CHECK(away.mission()->race.escaped == 1);
    CHECK(things(away, Kind::Runner) == 0);
    CHECK(away.mission()->clock == Catch::Approx(before - 0.4f - BeaconRace::kEscapeSeconds).margin(0.05));
}

TEST_CASE("a messenger outruns a slow ship, and a fast one keeps up with it for longer") {
    const auto seconds = [](float y) {
        World w = in_heat(1);
        w.player().make_invulnerable(100.0f);
        w.player().teleport({300.0f, y}, World::play_bounds());
        run(w, 1.0f);
        put(w, Kind::Runner, {300.0f, BeaconRace::kRunnerLow});
        int n = 0;
        while (w.mission()->race.escaped == 0) {
            w.mission()->clock = 50.0f;
            for (const LaneThing& t : w.mission()->lane.things) {
                REQUIRE(t.pos.x >= 30.0f);
                REQUIRE(t.pos.x <= World::kWidth - 30.0f);
                REQUIRE(t.pos.y <= BeaconRace::kRunnerLow);
            }
            tick(w);
            REQUIRE(++n < 120 * 60);
        }
        return static_cast<float>(n) * kTick;
    };
    const float slow = seconds(Lane::kSlowY);
    const float fast = seconds(Lane::kFastY);
    CHECK(slow > 2.0f);
    CHECK(slow < 6.0f);
    CHECK(fast > slow * 2.5f);
}

TEST_CASE("neither a lamp nor a messenger stops the ship") {
    for (const Kind kind : {Kind::Lamp, Kind::Runner}) {
        World w = in_heat(1);
        const int hp = w.player().hp();
        put(w, kind, w.player().position());
        run(w, 0.3f);
        CHECK(w.player().hp() == hp);
        CHECK(w.mission()->lane.drag == 0.0f);
    }
}

TEST_CASE("a lamp can only be hurt while its shutters are open, but it always stops a shot") {
    World w = in_heat(2);
    put(w, Kind::Lamp, {300.0f, 300.0f}).swing = LaneThing::kOpen + 0.2f;
    shoot(w, {300.0f, 300.0f}, 5.0f);
    run(w, 2.0f * kTick);
    REQUIRE(things(w, Kind::Lamp) == 1);
    CHECK(w.mission()->lane.things.front().hp == LaneThing::kLampHp);
    CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.dead; }));
    w.mission()->lane.things.front().swing = 0.0f;
    shoot(w, w.mission()->lane.things.front().pos, 5.0f);
    run(w, 2.0f * kTick);
    CHECK(w.mission()->lane.things.front().hp < LaneThing::kLampHp);
}

TEST_CASE("what is left of a heat goes out with it and counts for nobody, but a messenger flies on") {
    World w = in_heat(1);
    MissionState& m = *w.mission();
    m.race.warning = 1.0f;
    m.race.help = 3.0f;
    m.race.own = 4;
    put(w, Kind::Beacon, {120.0f, 300.0f});
    put(w, Kind::Beacon, {500.0f, World::kHeight + 10.0f});
    put(w, Kind::Wreck, {60.0f, 200.0f});
    put(w, Kind::Runner, {300.0f, 400.0f});
    m.lane.run = lane_seconds(count().lane[1]) - 0.001f;
    const int lit = m.race.lit;
    tick(w);
    REQUIRE(m.act == 2);
    CHECK(m.race.warning == 0.0f);
    CHECK(m.race.help == 0.0f);
    run(w, 0.5f);
    CHECK(things(w, Kind::Beacon) == 0);
    CHECK(things(w, Kind::Runner) == 1);
    CHECK(things(w, Kind::Wreck) >= 1);
    CHECK(m.race.own == 0);
    CHECK(m.race.hers == 0);
    CHECK(m.race.lit == lit);
}

TEST_CASE("a beacon that is past already doesn't go out with its heat") {
    World w = in_heat(1);
    MissionState& m = *w.mission();
    put(w, Kind::Beacon, {500.0f, World::kHeight + 25.0f}).missed = true;
    m.lane.run = lane_seconds(count().lane[1]) - 0.001f;
    tick(w);
    REQUIRE(m.act == 2);
    REQUIRE(things(w, Kind::Beacon) == 1);
    CHECK_FALSE(m.lane.things.front().gone);
}

TEST_CASE("nobody steers round what is gone") {
    World w = in_heat(0);
    LaneThing& wreck = put(w, Kind::Wreck, {300.0f, 300.0f});
    const Lane& lane = w.mission()->lane;
    CHECK(lane.way_through({300.0f, 400.0f}, 300.0f, 200.0f, 30.0f) != 300.0f);
    wreck.gone = true;
    CHECK(lane.way_through({300.0f, 400.0f}, 300.0f, 200.0f, 30.0f) == 300.0f);
}

TEST_CASE("the lamps of the mast don't open and shut in step") {
    World w = in_heat(2);
    Lane lane;
    for (const LaneLeg& leg : count().lane[2]) {
        for (const LaneRow& row : leg.section->rows) {
            if (row.cells.find('L') != std::string_view::npos) {
                lane.place(row, leg.mirrored);
            }
        }
    }
    std::erase_if(lane.things, [](const LaneThing& t) { return t.kind != Kind::Lamp; });
    REQUIRE(lane.things.size() == 6);
    for (float t = 0.0f; t < 8.0f; t += 0.05f) {
        const auto open = std::ranges::count_if(lane.things, &LaneThing::open);
        CHECK(open > 0);
        CHECK(open < 6);
        for (LaneThing& lamp : lane.things) {
            lamp.swing += Lane::kSwingRate * 0.05f;
        }
    }
}

TEST_CASE("each heat goes to whoever has put out more, and the next starts from nothing") {
    for (const auto& [own, hers] : {std::pair{12, 9}, std::pair{9, 12}, std::pair{9, 9}}) {
        World w = in_heat(0);
        MissionState& m = *w.mission();
        m.race.own = own;
        m.race.hers = hers;
        m.race.helped = true;
        m.lane.run = lane_seconds(count().lane[0]) - 0.02f;
        run(w, 0.1f);
        CHECK(m.act == 1);
        CHECK(m.race.heats[0] == (own > hers ? 1 : (own < hers ? -1 : 0)));
        CHECK(m.race.own == 0);
        CHECK(m.race.hers == 0);
        CHECK(m.race.runners == 0);
        CHECK_FALSE(m.race.helped);
        CHECK(((m.said >> static_cast<unsigned>(Cue::HeatWon)) & 1u) == (own > hers ? 1u : 0u));
        CHECK(((m.said >> static_cast<unsigned>(Cue::HeatLost)) & 1u) == (own < hers ? 1u : 0u));
        CHECK_FALSE(m.bonus_missed);
    }
}

TEST_CASE("the bonus is two heats of the three, and is missed as soon as that can't be done") {
    const auto after = [](int first, int second) {
        World w = in_heat(1);
        MissionState& m = *w.mission();
        m.bonus_missed = false;
        m.race.heats = {first, 0, 0};
        m.race.own = second > 0 ? 5 : 0;
        m.race.hers = second < 0 ? 5 : 0;
        m.lane.run = lane_seconds(count().lane[1]) - 0.02f;
        run(w, 0.1f);
        REQUIRE(m.act == 2);
        return !m.bonus_missed;
    };
    CHECK(after(1, 1));
    CHECK(after(1, -1));
    CHECK(after(-1, 1));
    CHECK_FALSE(after(-1, -1));
    CHECK_FALSE(after(0, 0));
}

TEST_CASE("the lane ends at the mast, and the race is over once its last lamp is out") {
    World w = in_heat(2);
    MissionState& m = *w.mission();
    put(w, Kind::Lamp, {200.0f, 300.0f});
    put(w, Kind::Lamp, {400.0f, 300.0f});
    m.race.own = 4;
    m.race.heats = {1, -1, 0};
    m.bonus_missed = false;
    m.lane.run = lane_seconds(count().lane[2]) - 0.02f;
    run(w, 1.0f);
    CHECK(m.outcome == Outcome::Flying);
    CHECK(m.lane.mast_y(count().lane[2]) == Catch::Approx(Lane::kMastY).margin(0.5));
    const auto shoot_one = [&] {
        m.lane.things.front().swing = 0.0f;
        shoot(w, m.lane.things.front().pos);
        run(w, 2.0f * kTick);
    };
    shoot_one();
    CHECK(m.outcome == Outcome::Flying);
    shoot_one();
    CHECK(m.outcome == Outcome::Won);
    CHECK(m.race.own == 6);
    CHECK(m.race.heats[2] == 1);
    CHECK_FALSE(m.bonus_missed);
}

TEST_CASE("the alarm gets through once the clock runs out, even in front of the mast") {
    World w = in_heat(2);
    put(w, Kind::Lamp, {200.0f, 300.0f});
    w.mission()->lane.run = lane_seconds(count().lane[2]) - 0.01f;
    w.mission()->clock = 0.2f;
    run(w, 0.15f);
    CHECK(w.mission()->outcome == Outcome::Flying);
    run(w, 0.15f);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == MissionState::Loss::AlarmRaised);
}

TEST_CASE("nothing counts for either of them once the race is decided") {
    World w = in_heat(2);
    w.mission()->clock = 0.01f;
    run(w, 0.05f);
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    const auto score = w.score();
    put(w, Kind::Beacon, {200.0f, 300.0f});
    put(w, Kind::Beacon, {60.0f, World::kHeight + 25.0f});
    put(w, Kind::Runner, {300.0f, -40.0f});
    tanaka(w).cooldown = 0.0f;
    shoot(w, {200.0f, 300.0f});
    run(w, 0.2f);
    const BeaconRace& r = w.mission()->race;
    CHECK(r.own + r.hers + r.lit + r.escaped == 0);
    CHECK(things(w, Kind::Runner) == 0);  // it flies on all the same
    CHECK(w.score() == score);
    CHECK(tanaka(w).cooldown == 0.0f);
}

TEST_CASE("the race goes on without a ship, and Tanaka doesn't wait for the next one") {
    World w = in_heat(1);
    while (w.player().alive()) {
        if (!w.player().invulnerable()) {
            put(w, Kind::Wreck, w.player().position());
        }
        tick(w);
    }
    MissionState& m = *w.mission();
    m.lane.things.clear();
    m.race.runners = 0;
    m.lane.run = count().heats[1].first_runner - 0.05f;
    tanaka(w).pos = {300.0f, 500.0f};
    tanaka(w).cooldown = 0.0f;
    put(w, Kind::Beacon, {300.0f, 250.0f});
    run(w, 0.3f);
    REQUIRE_FALSE(w.player().alive());
    CHECK(m.race.warning > 0.0f);
    CHECK(tanaka(w).cooldown > 0.0f);
    CHECK(m.lane.wake == 0.0f);
}

TEST_CASE("nobody but the ship is shot at in this lane") {
    const MissionSpec& m = count();
    CHECK(m.bonus.text == "WIN TWO HEATS OF THE THREE");
    CHECK(m.clock > 0.0f);
    CHECK(m.after.size() == 1);
    World w = in_heat(0);
    tanaka(w).pos = {300.0f, 400.0f};
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.pos = {300.0f, 390.0f};
    b.vel = {0.0f, 100.0f};
    b.radius = 5.0f;
    w.add_bullet(b);
    const int hull = tanaka(w).hull;
    run(w, 0.3f);
    CHECK(tanaka(w).hull == hull);
    CHECK(std::ranges::any_of(w.bullets(), [](const Bullet& s) { return !s.from_player() && !s.dead; }));
    // And a machine right beside her aims at the ship.
    World aims = in_heat(0);
    aims.player().make_invulnerable(100.0f);
    aims.player().teleport({500.0f, 800.0f}, World::play_bounds());
    tanaka(aims).pos = {120.0f, 420.0f};
    aims.spawn_enemy(EnemyKind::Fighter, {120.0f, 250.0f}, 0.0f);
    Enemy& e = aims.enemies().back();
    e.age = 5.0f;
    e.fire_timer = 0.01f;
    e.facing = Enemy::kDown;
    run(aims, 0.1f);
    const auto shot = std::ranges::find_if(aims.bullets(), [](const Bullet& s) { return !s.from_player(); });
    REQUIRE(shot != aims.bullets().end());
    const Vec2 way = (aims.player().position() - shot->pos).normalized();
    const Vec2 heading = shot->vel.normalized();
    CHECK(way.x * heading.x + way.y * heading.y > 0.95f);
}

TEST_CASE("Tanaka presses on when she is behind and eases off when she is ahead, but keeps to her place") {
    const auto height = [](int own, int hers, float from) {
        World w = in_heat(0);
        w.player().make_invulnerable(100.0f);
        w.mission()->race.own = own;
        w.mission()->race.hers = hers;
        // About as fast as she is, so that she is free to go either way.
        w.player().teleport({500.0f, 520.0f}, World::play_bounds());
        run(w, 1.0f);
        tanaka(w).pos = {100.0f, from};
        run(w, 14.0f);
        return tanaka(w).pos.y;
    };
    CHECK(height(5, 0, 540.0f) < height(0, 0, 540.0f) - 40.0f);
    CHECK(height(0, 5, 540.0f) > height(0, 0, 540.0f) + 40.0f);
    CHECK(std::abs(height(0, 0, 400.0f) - height(0, 0, 700.0f)) < 60.0f);
}

TEST_CASE("Tanaka eases off before the top of the screen, and under the lamps of the mast") {
    World w = in_heat(0);
    w.player().make_invulnerable(100.0f);
    w.mission()->race.own = 40;
    float top = World::kHeight;
    for (int i = 0; i < 120 * 14; ++i) {
        tick(w);
        top = std::min(top, tanaka(w).pos.y);
    }
    CHECK(top > BeaconRace::kFront - 5.0f);
    CHECK(top < BeaconRace::kFront + 60.0f);

    World end = in_heat(2);
    end.player().make_invulnerable(100.0f);
    put(end, Kind::Lamp, {200.0f, Lane::kMastY});
    end.mission()->lane.run = lane_seconds(count().lane[2]);
    run(end, 8.0f);
    CHECK(tanaka(end).pos.y > Lane::kMastY + BeaconRace::kMastRoom - 5.0f);
    CHECK(tanaka(end).pos.y < Lane::kMastY + BeaconRace::kMastRoom + 60.0f);
}

TEST_CASE("Tanaka goes round the ship when it is where she is going") {
    World w = in_heat(0);
    w.player().teleport({300.0f, 540.0f}, World::play_bounds());
    tanaka(w).pos = {310.0f, 540.0f};
    run(w, 1.0f);
    CHECK((tanaka(w).pos - w.player().position()).length() > Wingman::kApart - 10.0f);
}

TEST_CASE("Tanaka leaves the beacon in front of the ship to it, and a lamp that is shut for later") {
    const auto goes_to = [](Kind kind, float ship_x, float swing) {
        World w = in_heat(2);
        w.player().teleport({ship_x, 800.0f}, World::play_bounds());
        tanaka(w).pos = {300.0f, 540.0f};
        tanaka(w).vel = {};
        put(w, kind, {200.0f, 300.0f}).swing = swing;
        put(w, kind, {430.0f, 300.0f}).swing = 0.0f;
        run(w, 0.4f);
        return tanaka(w).pos.x < 300.0f ? 200 : 430;
    };
    CHECK(goes_to(Kind::Beacon, 500.0f, 0.0f) == 200);
    CHECK(goes_to(Kind::Beacon, 200.0f, 0.0f) == 430);
    CHECK(goes_to(Kind::Lamp, 560.0f, 0.0f) == 200);
    CHECK(goes_to(Kind::Lamp, 560.0f, LaneThing::kOpen + 0.1f) == 430);
}

TEST_CASE("Tanaka shoots cloth out of her way, and ahead of what the lane carries down") {
    World w = in_heat(1);
    tanaka(w).pos = {300.0f, 600.0f};
    tanaka(w).cooldown = 0.0f;
    put(w, Kind::Poster, {300.0f, 300.0f}).hp = LaneThing::kPosterHp;
    tick(w);
    CHECK(tanaka(w).cooldown > 0.0f);

    World aside = in_heat(0);
    tanaka(aside).pos = {200.0f, 600.0f};
    tanaka(aside).vel = {};
    tanaka(aside).cooldown = 0.0f;
    put(aside, Kind::Beacon, {300.0f, 300.0f});
    tick(aside);
    const auto shot = std::ranges::find_if(aside.bullets(), [](const Bullet& b) { return b.wing >= 0; });
    REQUIRE(shot != aside.bullets().end());
    CHECK(std::abs(shot->vel.x / shot->vel.y) > 100.0f / 300.0f + 0.02f);
}

TEST_CASE("the wake is felt little by little, and a ship that is lost is out of it at once") {
    World w = in_heat(0);
    w.player().make_invulnerable(100.0f);
    const auto behind = [&] {
        tanaka(w).pos = {300.0f, 400.0f};
        w.player().teleport({300.0f, 550.0f}, World::play_bounds());
        tick(w);
    };
    behind();
    CHECK(w.mission()->lane.wake > 0.0f);
    CHECK(w.mission()->lane.wake < 0.1f);
    for (int i = 0; i < 80; ++i) {
        behind();
    }
    CHECK(w.mission()->lane.wake == Catch::Approx(1.0f));
    World lost = in_heat(0);
    while (lost.player().alive()) {
        if (!lost.player().invulnerable()) {
            put(lost, Kind::Wreck, lost.player().position());
        }
        tick(lost);
    }
    lost.mission()->lane.wake = 1.0f;
    for (int i = 0; i < 80; ++i) {
        tanaka(lost).pos = lost.player().position() - Vec2{0.0f, 150.0f};
        tick(lost);
    }
    REQUIRE_FALSE(lost.player().alive());
    CHECK(lost.mission()->lane.wake < 0.05f);
}

TEST_CASE("the messengers and the mast are called out as they come, and as one gets away") {
    const auto said = [](const World& w, Cue cue) { return ((w.mission()->said >> static_cast<unsigned>(cue)) & 1u) != 0; };
    World w = in_heat(1);
    w.mission()->race.runners = 0;
    w.mission()->lane.run = count().heats[1].first_runner;
    tick(w);
    CHECK_FALSE(said(w, Cue::RunnerHere));
    run(w, BeaconRace::kRunnerWarn + 0.05f);
    CHECK(said(w, Cue::RunnerHere));
    CHECK_FALSE(said(w, Cue::RunnerAway));
    put(w, Kind::Runner, {300.0f, -29.0f});
    run(w, 0.3f);
    CHECK(said(w, Cue::RunnerAway));

    World end = in_heat(2);
    put(end, Kind::Lamp, {200.0f, 300.0f});
    run(end, 0.1f);
    CHECK_FALSE(said(end, Cue::MastInSight));
    end.mission()->lane.run = lane_seconds(count().lane[2]) - 1.0f;
    run(end, 0.1f);
    CHECK(said(end, Cue::MastInSight));
}

TEST_CASE("no messenger sets off while a heat is being announced") {
    World w(Hull::Lance, 5);
    w.resume_mission(count(), {.act = 1});
    w.set_spawning(false);
    MissionState& m = *w.mission();
    m.lane.run = count().heats[1].first_runner + 1.0f;
    run(w, 1.0f);
    REQUIRE(w.wave().phase == World::WavePhase::Intro);
    CHECK(m.race.runners == 0);
    CHECK(m.race.warning == 0.0f);
}

TEST_CASE("the Rail Lance hurts a lamp only while it is open") {
    for (const bool open : {true, false}) {
        World w = in_heat(2);
        w.player().make_invulnerable(100.0f);
        put(w, Kind::Lamp, {300.0f, 300.0f});
        w.loadout().special_charge = 1.0f;
        PlayerInput in;
        in.special = in.special_pressed = true;
        bool fired = false;
        for (float t = 0.0f; t < w.lance_charge_seconds() + 0.3f; t += kTick) {
            w.player().teleport({300.0f, 700.0f}, World::play_bounds());
            w.mission()->lane.things.front().swing = open ? 0.0f : LaneThing::kOpen + 0.1f;
            tick(w, in);
            in.special_pressed = false;
            in.special = t < w.lance_charge_seconds() + 0.1f;
            fired = fired || w.specials().beam_timer > 0.0f;
            if (things(w, Kind::Lamp) == 0) {
                break;
            }
        }
        REQUIRE(fired);
        CHECK((things(w, Kind::Lamp) == 0 || w.mission()->lane.things.front().hp < LaneThing::kLampHp) == open);
    }
}

TEST_CASE("a bomb hurts a lamp only while it is open, and a homing shot finds it only then") {
    for (const bool open : {true, false}) {
        World w = in_heat(2);
        w.player().teleport({300.0f, 600.0f}, World::play_bounds());
        put(w, Kind::Lamp, {300.0f, 300.0f}).swing = open ? 0.0f : LaneThing::kOpen + 0.1f;
        PlayerInput in;
        in.bomb = true;
        w.tick(in);
        CHECK((things(w, Kind::Lamp) == 0 || w.mission()->lane.things.front().hp < LaneThing::kLampHp) == open);

        World seek = in_heat(2);
        seek.player().teleport({60.0f, 800.0f}, World::play_bounds());
        put(seek, Kind::Lamp, {420.0f, 200.0f}).swing = open ? 0.0f : LaneThing::kOpen + 0.1f;
        Bullet b;
        b.kind = BulletKind::Bolt;
        b.pos = {200.0f, 700.0f};
        b.vel = {0.0f, -500.0f};
        b.homing = true;
        seek.add_bullet(b);
        run(seek, 0.4f);
        const auto shot = std::ranges::find_if(seek.bullets(), &Bullet::homing);
        REQUIRE(shot != seek.bullets().end());
        CHECK((shot->vel.x > 20.0f) == open);
    }
}

TEST_CASE("once the mast is dark the ship flies off, with Tanaka") {
    World w = in_heat(2);
    w.mission()->lane.run = lane_seconds(count().lane[2]);
    w.player().teleport({300.0f, 700.0f}, World::play_bounds());
    tick(w);
    REQUIRE(w.mission()->outcome == Outcome::Won);
    while (w.mission()->won_age() < MissionState::kWaggleAt + 0.6f) {
        tick(w);
    }
    CHECK(w.player().position().y > World::kHeight * 0.55f);  // in full view first
    while (w.mission()->won_age() < MissionState::kWonSeconds - 0.1f) {
        tick(w);
    }
    CHECK(w.player().position().y < 0.0f);
    CHECK(w.mission()->squad.empty());
}
