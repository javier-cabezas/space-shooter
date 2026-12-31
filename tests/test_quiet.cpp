// Hale's Hour: a ship that drifts while its engine is off, machines that only see the ones that are on, the wrecks that
// stop their light, and Hale, who has to be kept in sight.

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/demo_pilot.hpp"
#include "game/mission.hpp"
#include "game/story.hpp"
#include "game/world.hpp"

using namespace shooter;
using Catch::Approx;
using Kind = QuietThing::Kind;
using Outcome = MissionState::Outcome;
using Loss = MissionState::Loss;

namespace {

constexpr float kTick = 1.0f / 120.0f;

const MissionSpec& hour() {
    const MissionSpec* spec = find_mission("hales_hour");
    REQUIRE(spec != nullptr);
    return *spec;
}

Quiet& quiet(World& w) { return w.mission()->quiet; }
bool said(World& w, Cue cue) { return w.mission()->said.test(static_cast<std::size_t>(cue)); }

void run(World& w, float seconds, const PlayerInput& in = {}) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        w.tick(in);
    }
}

/// The same with the ship held where it is.
void hold(World& w, float seconds, const PlayerInput& in = {}) {
    const Vec2 at = w.player().position();
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        w.player().teleport(at, World::play_bounds());
        w.tick(in);
    }
}

PlayerInput towards(Vec2 way) {
    PlayerInput in;
    in.move = way;
    return in;
}

/// An act past the words that open it, with nothing in it and the ship at `at`.
World scene(int act = 0, Vec2 at = {300.0f, 600.0f}) {
    World w(Hull::Lance, 5);
    w.set_auto_restart(false);
    if (act == 0) {
        w.begin_mission(hour());
    } else {
        w.resume_mission(hour(), {.act = act});
    }
    while (w.wave().phase == World::WavePhase::Intro) {
        w.tick({});
    }
    quiet(w).next = hour().quiets[static_cast<std::size_t>(act)].things.size();
    quiet(w).hulks.clear();
    quiet(w).searchers.clear();
    quiet(w).behind = 0.0f;
    w.mission()->said.reset();
    w.player().teleport(at, World::play_bounds());
    return w;
}

/// A light at `at` that shines down and stays as it is.
Searcher& lamp(World& w, Vec2 at, float angle = 180.0f) {
    quiet(w).searchers.push_back({.kind = Kind::Post, .pos = at, .angle = angle, .base = angle});
    return quiet(w).searchers.back();
}

}  // namespace

// ---------------------------------------------------------------- the plan

TEST_CASE("Hale's Hour has three acts in which nobody fights, and ends at 21:14") {
    const MissionSpec& m = hour();
    CHECK(m.kind == MissionKind::Quiet);
    CHECK(m.role == MissionRole::Character);
    REQUIRE(m.quiets.size() == m.acts.size());
    CHECK(20 * 60 + m.quiets.back().to == 21 * 60 + 14);
    for (std::size_t i = 0; i < m.quiets.size(); ++i) {
        const QuietPlan& plan = m.quiets[i];
        CHECK(plan.from < plan.to);
        CHECK((i == 0 || m.quiets[i - 1].to == plan.from));
        CHECK(std::ranges::is_sorted(plan.things, {}, &QuietThing::at));
        CHECK(plan.things.back().at < plan.seconds);
        for (const QuietThing& t : plan.things) {
            CHECK(t.x >= 0.0f);
            CHECK(t.x <= World::kWidth);
            CHECK((t.kind == Kind::Hulk) == (t.size > 0.0f));
        }
        const auto count = [&](auto... kinds) { return std::ranges::count_if(plan.things, [&](const QuietThing& t) { return ((t.kind == kinds) || ...); }); };
        CHECK((count(Kind::Across, Kind::Down) > 0) == (i > 0));
        CHECK((count(Kind::Wall) > 0) == (i == 2));
        CHECK((i != 2 || count(Kind::Hulk) <= 1));  // hardly any cover
    }
    World other(Hull::Lance, 1);
    other.begin_mission(*find_mission("tryouts"));
    CHECK(other.quiet() == nullptr);
}

// ---------------------------------------------------------------- the ship

TEST_CASE("the engine is warm while the ship is steered, and cold a moment after") {
    World w = scene();
    CHECK(quiet(w).cold());
    run(w, 0.05f, towards({1.0f, 0.0f}));
    CHECK_FALSE(quiet(w).cold());
    CHECK(quiet(w).heat < 0.7f);
    run(w, 0.8f, towards({1.0f, 0.0f}));
    CHECK(quiet(w).heat == 1.0f);
    CHECK(w.player().velocity().x == Approx(w.player().max_speed() * Quiet::kSpeedScale).margin(3.0f));
    run(w, Quiet::kCoolSeconds - 0.05f);
    CHECK_FALSE(quiet(w).cold());
    run(w, 0.1f);
    CHECK(quiet(w).cold());
}

TEST_CASE("a cold ship keeps its way to the side and falls back") {
    World w = scene(0, {60.0f, 450.0f});
    run(w, 0.5f, towards({1.0f, 0.0f}));
    const float across = w.player().velocity().x;
    REQUIRE(across > 150.0f);
    const Vec2 at = w.player().position();
    run(w, 1.0f);
    CHECK(w.player().velocity().x > across * 0.7f);
    CHECK(w.player().velocity().x < across);
    CHECK(w.player().position().x > at.x + 100.0f);
    CHECK(w.player().position().y > at.y + 8.0f);
    run(w, 3.5f);
    CHECK(w.player().velocity().y > Quiet::kFall * 0.85f);
    CHECK(w.player().velocity().y <= Quiet::kFall);
}

TEST_CASE("nothing on the ship shoots, whatever is pressed") {
    for (const Hull hull : {Hull::Lance, Hull::Wisp, Hull::Aegis}) {
        World w(hull, 5);
        w.set_auto_restart(false);
        w.begin_mission(hour());
        w.loadout().special_charge = 1.0f;
        w.loadout().missile_timer = 10.0f;
        w.loadout().bombs = 2;
        for (int i = 0; i < 120 * 6; ++i) {
            PlayerInput in;
            in.fire = in.bomb = true;
            in.fire_pressed = in.bomb_pressed = i % 40 == 0;
            in.special = i % 80 < 60;
            w.tick(in);
            REQUIRE(w.bullets().empty());
        }
        CHECK(w.loadout().bombs == 2);
        CHECK(w.loadout().special_charge == 1.0f);
        CHECK(w.enemies().empty());
        CHECK(w.power_ups().empty());
    }
}

TEST_CASE("the ship stays behind Hale") {
    World w = scene();
    run(w, 4.0f, towards({0.0f, -1.0f}));
    CHECK(w.player().position().y == Quiet::kHighest);
    CHECK(quiet(w).hale.y < Quiet::kHighest - 50.0f);
}

TEST_CASE("a ship that never steers falls behind and loses him") {
    World w(Hull::Lance, 5);
    w.set_auto_restart(false);
    w.begin_mission(hour());
    while (w.wave().phase == World::WavePhase::Intro) {
        w.tick({});
    }
    CHECK(w.player().position().y < Quiet::kBehindY);
    CHECK(quiet(w).behind == 0.0f);
    quiet(w).next = 1000;
    w.player().teleport({300.0f, Quiet::kBehindY + 20.0f}, World::play_bounds());
    hold(w, 1.1f);
    CHECK(said(w, Cue::FallsBehind));
    hold(w, Quiet::kBehindSeconds - 1.4f);
    CHECK(w.mission()->outcome == Outcome::Flying);
    // Catching up takes half as long as falling behind did.
    w.player().teleport({300.0f, 500.0f}, World::play_bounds());
    const float behind = quiet(w).behind;
    hold(w, 1.0f);
    CHECK(quiet(w).behind == Approx(behind - 2.0f).margin(0.05f));
    w.player().teleport({300.0f, Quiet::kBehindY + 20.0f}, World::play_bounds());
    hold(w, 2.5f);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::HaleLost);
}

// ---------------------------------------------------------------- the light

TEST_CASE("a light reaches so far, so wide, and not through a wreck") {
    Quiet q;
    const Searcher s{.kind = Kind::Post, .pos = {300.0f, 200.0f}, .angle = 180.0f};
    CHECK(q.lights(s, {300.0f, 210.0f}));
    CHECK(q.lights(s, {300.0f, 200.0f + Searcher::kPostReach - 2.0f}));
    CHECK_FALSE(q.lights(s, {300.0f, 200.0f + Searcher::kPostReach + 2.0f}));
    CHECK_FALSE(q.lights(s, {300.0f, 100.0f}));  // behind it
    const float edge = 200.0f * std::tan(Searcher::kPostHalfDeg * kDegToRad);
    CHECK(q.lights(s, {300.0f + edge + 5.0f, 400.0f}));  // the edge of the ship
    CHECK_FALSE(q.lights(s, {300.0f + edge + 12.0f, 400.0f}));
    q.hulks.push_back({{300.0f, 320.0f}, 20.0f});
    CHECK_FALSE(q.lights(s, {300.0f, 400.0f}));
    CHECK(q.lights(s, {300.0f, 260.0f}));  // in front of it
    q.hulks.push_back({{300.0f, 150.0f}, 30.0f});
    CHECK(q.lights(s, {300.0f, 260.0f}));  // nor does one behind the lamp
    CHECK(q.lights(s, {344.0f, 450.0f}));  // and past its side
    // A patrol's is wider and shorter.
    const Searcher p{.kind = Kind::Across, .pos = {100.0f, 600.0f}, .angle = 90.0f};
    CHECK(q.lights(p, {100.0f + Searcher::kPatrolReach - 2.0f, 600.0f}));
    CHECK_FALSE(q.lights(p, {100.0f + Searcher::kPatrolReach + 2.0f, 600.0f}));
    // The wall is the whole way across, wrecks or not.
    Searcher wall{.kind = Kind::Wall, .pos = {300.0f, 400.0f}, .way = {0.0f, 1.0f}};
    CHECK(q.lights(wall, {20.0f, 400.0f}));
    CHECK(q.lights(wall, {300.0f, 400.0f + Searcher::kWallHalf}));
    CHECK_FALSE(q.lights(wall, {300.0f, 400.0f + Searcher::kWallHalf + 10.0f}));
    wall.wait = 0.5f;
    CHECK_FALSE(q.lights(wall, {300.0f, 400.0f}));
}

TEST_CASE("a cold ship in the light is taken for a wreck, and that counts once for each of them") {
    World w = scene();
    lamp(w, {300.0f, 400.0f});
    const auto score = w.score();
    hold(w, 2.0f);
    CHECK(quiet(w).lit);
    CHECK(quiet(w).notice == 0.0f);
    CHECK(quiet(w).seen == 0);
    CHECK_FALSE(w.mission()->bonus_missed);
    CHECK(w.score() == score + 150);
    CHECK(said(w, Cue::TakenForWreck));
    lamp(w, {200.0f, 600.0f}, 90.0f);
    hold(w, 1.0f);
    CHECK(w.score() == score + 300);
}

TEST_CASE("a warm one is seen after half a second, and forgotten if it goes cold before that") {
    World w = scene();
    lamp(w, {300.0f, 400.0f});
    const PlayerInput steer = towards({0.0f, 0.3f});
    const auto score = w.score();
    hold(w, 0.2f, steer);
    CHECK(w.score() == score);  // nobody takes that for a wreck
    CHECK(quiet(w).notice > 0.2f);
    hold(w, Quiet::kCoolSeconds);
    CHECK(quiet(w).notice > 0.6f);  // it still showed as it cooled down
    hold(w, Quiet::kForgetSeconds * 0.4f);
    CHECK(w.score() == score + 150);  // and now it does pass for one
    CHECK(quiet(w).notice > 0.1f);
    hold(w, Quiet::kForgetSeconds * 0.7f);
    CHECK(quiet(w).notice == 0.0f);
    CHECK(quiet(w).seen == 0);
    World again = scene();
    lamp(again, {300.0f, 400.0f});
    hold(again, 0.6f, steer);
    CHECK(quiet(again).seen == 1);
    CHECK(again.mission()->bonus_missed);
    CHECK(quiet(again).alarm > 0.0f);
    CHECK(said(again, Cue::Spotted));
    CHECK(again.mission()->outcome == Outcome::Flying);
}

TEST_CASE("the engine in the dark is not seen") {
    World w = scene();
    lamp(w, {300.0f, 400.0f}, 0.0f);
    hold(w, 2.0f, towards({0.0f, 0.3f}));
    CHECK(quiet(w).notice == 0.0f);
    CHECK_FALSE(quiet(w).lit);
}

TEST_CASE("the third time in one act Hale turns back, and there is a pause after each") {
    World w = scene();
    lamp(w, {300.0f, 400.0f});
    const auto watched = [&](float seconds) {
        for (float t = 0.0f; t < seconds; t += kTick) {
            quiet(w).searchers.front().pos = {300.0f, 400.0f};  // or it would come down on the ship
            w.player().teleport({300.0f, 600.0f}, World::play_bounds());
            w.tick(towards({0.0f, 0.3f}));
        }
    };
    watched(0.6f);
    REQUIRE(quiet(w).seen == 1);
    watched(Quiet::kAlarmSeconds - 0.3f);
    CHECK(quiet(w).seen == 1);
    watched(0.9f);
    CHECK(quiet(w).seen == 2);
    // A new act starts counting again.
    World next = scene();
    quiet(next).seen = 2;
    quiet(next).notice = 0.8f;
    quiet(next).run = hour().quiets[0].seconds;
    run(next, 0.05f);
    REQUIRE(next.mission()->act == 1);
    CHECK(quiet(next).seen == 0);
    CHECK(quiet(next).notice == 0.0f);
    CHECK(next.power_ups().empty());  // there is nothing to pick up out here
    watched(Quiet::kAlarmSeconds - 0.4f);
    CHECK(w.mission()->outcome == Outcome::Flying);
    watched(1.0f);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::HaleTurnedBack);
}

// ---------------------------------------------------------------- the machines

TEST_CASE("a post swings to both sides of its middle and comes down with the wrecks") {
    World w = scene();
    Searcher& s = lamp(w, {300.0f, 100.0f}, 200.0f);
    s.swing = 40.0f;
    quiet(w).hulks.push_back({{100.0f, 100.0f}, 30.0f});
    float least = 1000.0f;
    float most = 0.0f;
    for (int i = 0; i < 120 * 11; ++i) {
        w.player().teleport({40.0f, 860.0f}, World::play_bounds());
        quiet(w).behind = 0.0f;
        w.tick({});
        REQUIRE(quiet(w).searchers.size() == 1);
        least = std::min(least, quiet(w).searchers.front().angle);
        most = std::max(most, quiet(w).searchers.front().angle);
    }
    CHECK(least == Approx(160.0f).margin(1.0f));
    CHECK(most == Approx(240.0f).margin(1.0f));
    CHECK(quiet(w).searchers.front().pos.y == Approx(100.0f + 11.0f * Quiet::kFlow).margin(1.0f));
    CHECK(quiet(w).hulks.front().pos.y == Approx(100.0f + 11.0f * Quiet::kFlow).margin(1.0f));
    hold(w, 5.0f);
    CHECK(quiet(w).searchers.empty());
    CHECK(quiet(w).hulks.empty());
}

TEST_CASE("a patrol flies in, turns round and flies back out") {
    for (const Kind kind : {Kind::Across, Kind::Down}) {
        const QuietThing thing{.at = 0.0f, .kind = kind, .x = kind == Kind::Across ? 600.0f : 200.0f, .y = 400.0f};
        World w = scene(0, {560.0f, 860.0f});
        Searcher s{.kind = kind, .pos = kind == Kind::Across ? Vec2{640.0f, thing.y} : Vec2{thing.x, -40.0f}, .angle = kind == Kind::Across ? 270.0f : 180.0f,
                   .way = kind == Kind::Across ? Vec2{-1.0f, 0.0f} : Vec2{0.0f, 1.0f}, .turn_at = kind == Kind::Across ? Searcher::kFarSide : 400.0f};
        const float first = s.angle;
        Vec2 far = s.pos;
        float seconds = 0.0f;
        for (; !s.gone && seconds < 40.0f; seconds += kTick) {
            s.advance(kTick);
            far = {std::min(far.x, s.pos.x), std::max(far.y, s.pos.y)};
        }
        CHECK(s.gone);
        CHECK(seconds > 8.0f);
        CHECK(seconds < 20.0f);
        CHECK((kind == Kind::Across ? far.x : far.y) == Approx(kind == Kind::Across ? Searcher::kFarSide : 400.0f).margin(30.0f));
        CHECK(std::abs(wrap(s.angle - first + 180.0f, 360.0f) - 180.0f) == Approx(180.0f).margin(1.0f));
    }
}

TEST_CASE("the script brings each kind where it says") {
    World w(Hull::Lance, 5);
    w.set_auto_restart(false);
    w.resume_mission(hour(), {.act = 1});
    while (w.wave().phase == World::WavePhase::Intro) {
        w.tick({});
    }
    CHECK(quiet(w).hulks.empty());
    const auto things = hour().quiets[1].things;
    for (std::size_t i = 0; i < things.size(); ++i) {
        const std::size_t before = quiet(w).hulks.size() + quiet(w).searchers.size();
        quiet(w).hulks.clear();
        quiet(w).searchers.clear();
        (void)before;
        quiet(w).run = things[i].at - 0.02f;
        hold(w, kTick);
        CHECK(quiet(w).next == i);
        hold(w, 0.03f);
        REQUIRE(quiet(w).next == i + 1);
        const QuietThing& t = things[i];
        if (t.kind == Kind::Hulk) {
            REQUIRE(quiet(w).hulks.size() == 1);
            CHECK(quiet(w).hulks.front().pos.x == t.x);
            CHECK(quiet(w).hulks.front().radius == t.size);
            CHECK(quiet(w).hulks.front().pos.y < -t.size + 5.0f);
            continue;
        }
        REQUIRE(quiet(w).searchers.size() == 1);
        const Searcher& s = quiet(w).searchers.front();
        CHECK(s.kind == t.kind);
        if (t.kind == Kind::Across) {
            CHECK(s.pos.y == t.y);
            CHECK(std::abs(s.pos.x - t.x) < 42.0f);
            CHECK((s.way.x > 0.0f) == (t.x < 300.0f));
        } else {
            CHECK(s.pos.x == t.x);
            CHECK((t.kind != Kind::Down || s.turn_at == t.y));
            CHECK(s.pos.y < 0.0f);
        }
    }
}

TEST_CASE("a patrol hears an engine close by and looks there, but not a cold ship") {
    for (const bool warm : {false, true}) {
        World w = scene();
        quiet(w).searchers.push_back({.kind = Kind::Across, .pos = {300.0f, 600.0f - Searcher::kHears + 15.0f}, .angle = 90.0f, .way = {1.0f, 0.0f}, .turn_at = 480.0f});
        hold(w, 0.6f, warm ? towards({0.0f, 0.3f}) : PlayerInput{});
        const Searcher& s = quiet(w).searchers.front();
        CHECK((s.listens > 0.0f) == warm);
        CHECK((s.angle > 120.0f) == warm);
        CHECK((s.pos.x > 340.0f) == !warm);  // and it stops for it
        CHECK(said(w, Cue::Heard) == warm);
        if (warm) {
            hold(w, Quiet::kCoolSeconds + Searcher::kListens + 0.1f);
            CHECK(quiet(w).searchers.front().listens == 0.0f);  // it goes on
        }
    }
    // One that is looking that way already stops where it is.
    World ahead = scene();
    quiet(ahead).searchers.push_back({.kind = Kind::Down, .pos = {300.0f, 600.0f - Searcher::kHears + 15.0f}, .angle = 180.0f, .way = {0.0f, 1.0f}, .turn_at = 700.0f});
    hold(ahead, 0.4f, towards({0.0f, 0.3f}));
    CHECK(quiet(ahead).searchers.front().pos.y < 600.0f - Searcher::kHears + 17.0f);
    World w = scene();
    quiet(w).searchers.push_back({.kind = Kind::Across, .pos = {300.0f, 600.0f - Searcher::kHears - 25.0f}, .angle = 0.0f, .way = {1.0f, 0.0f}, .turn_at = 480.0f});
    hold(w, 0.1f, towards({0.0f, 0.3f}));
    CHECK(quiet(w).searchers.front().listens == 0.0f);
}

TEST_CASE("a wall of light waits at the edge, and then goes over everything") {
    for (const bool up : {false, true}) {
        World w = scene(2);
        const auto things = hour().quiets[2].things;
        const auto it = std::ranges::find_if(things, [&](const QuietThing& t) { return t.kind == Kind::Wall && (t.y > 0.0f) == up; });
        REQUIRE(it != things.end());
        quiet(w).next = static_cast<std::size_t>(it - things.begin());
        quiet(w).run = it->at;
        run(w, kTick);
        REQUIRE(quiet(w).searchers.size() == 1);
        quiet(w).next = things.size();
        CHECK(said(w, Cue::WallComes));
        CHECK((quiet(w).searchers.front().pos.y > 450.0f) == up);
        const float from = quiet(w).searchers.front().pos.y;
        hold(w, Searcher::kWallWarn - 0.1f);
        CHECK(quiet(w).searchers.front().pos.y == from);
        bool lit = false;
        for (int i = 0; i < 120 * 9 && !quiet(w).searchers.empty(); ++i) {
            hold(w, kTick);
            lit = lit || quiet(w).lit;
        }
        CHECK(lit);
        CHECK(quiet(w).searchers.empty());
    }
}

TEST_CASE("running into a wreck or a machine costs hull and throws the ship back") {
    for (const bool wreck : {true, false}) {
        World w = scene();
        const Vec2 at{300.0f, 480.0f};
        if (wreck) {
            quiet(w).hulks.push_back({at, 40.0f});
        } else {
            lamp(w, at, 0.0f);
        }
        run(w, 0.0f);
        w.player().make_invulnerable(0.0f);
        for (int i = 0; i < 120 * 4 && w.player().invulnerable(); ++i) {
            hold(w, kTick);
        }
        (wreck ? quiet(w).hulks.front().pos : quiet(w).searchers.front().pos) = at;
        const int hp = w.player().hp();
        run(w, 0.7f, towards({0.0f, -1.0f}));
        CHECK(w.player().hp() == hp - 1);
        CHECK(said(w, Cue::Knocked));
        const Vec2 now = wreck ? quiet(w).hulks.front().pos : quiet(w).searchers.front().pos;
        CHECK(w.player().position().y > now.y + (wreck ? 35.0f : 18.0f));
    }
}

// ---------------------------------------------------------------- Hale

TEST_CASE("Hale goes cold before a light gets to him, and on again after it") {
    World w = scene();
    run(w, 1.0f);
    CHECK(quiet(w).hale_dark == 0.0f);
    quiet(w).searchers.push_back({.kind = Kind::Wall, .pos = {300.0f, 40.0f}, .way = {0.0f, 1.0f}});
    bool ever_lit = false;
    bool went = false;
    for (int i = 0; i < 120 * 8; ++i) {
        w.player().teleport({300.0f, 600.0f}, World::play_bounds());
        w.tick({});
        const Quiet& q = quiet(w);
        if (!went && q.hale_dark > 0.0f) {
            went = true;
            REQUIRE_FALSE(q.searchers.empty());
            CHECK(q.searchers.front().pos.y + Searcher::kWallHalf < q.hale.y - 60.0f);  // well before
        }
        ever_lit = ever_lit || (q.searched(q.hale) && q.hale_dark <= 0.0f);
    }
    CHECK(went);
    CHECK_FALSE(ever_lit);
    CHECK(said(w, Cue::HaleDark));
    CHECK(quiet(w).hale_dark == 0.0f);
}

TEST_CASE("nothing ever catches Hale with his engine on, and he flies into nothing") {
    for (const int act : {0, 1, 2}) {
        World w(Hull::Lance, 9);
        w.set_auto_restart(false);
        if (act == 0) {
            w.begin_mission(hour());
        } else {
            w.resume_mission(hour(), {.act = act});
        }
        int caught = 0;
        while (w.mission()->act == act && w.mission()->outcome == Outcome::Flying && quiet(w).stopped <= 0.0f) {
            w.player().teleport({300.0f, 700.0f}, World::play_bounds());
            w.player().make_invulnerable(1.0f);
            w.tick({});
            const Quiet& q = quiet(w);
            caught = q.hale_dark <= 0.0f && q.searched(q.hale) ? caught + 1 : 0;
            REQUIRE(caught <= 1);  // a light that came out from behind a wreck
            REQUIRE(q.hale.x > 30.0f);
            REQUIRE(q.hale.x < 570.0f);
            for (const Hulk& h : q.hulks) {
                REQUIRE((h.pos - q.hale).length() > h.radius * 0.8f + 14.0f);
            }
        }
        CHECK((act == 2 ? quiet(w).stopped > 0.0f : w.mission()->act == act + 1));
    }
}

TEST_CASE("Hale gets round a wreck even while he is cold") {
    World w = scene();
    quiet(w).hale = {300.0f, Quiet::kHaleY};
    quiet(w).hale_vel = {};
    quiet(w).hulks.push_back({{305.0f, -20.0f}, 44.0f});
    for (int i = 0; i < 120 * 8; ++i) {
        quiet(w).hale_dark = 0.5f;
        hold(w, kTick);
        for (const Hulk& h : quiet(w).hulks) {
            REQUIRE((h.pos - quiet(w).hale).length() > h.radius * 0.8f + 14.0f);
        }
    }
}

TEST_CASE("at 21:14 he stops and calls eight squadrons, and nothing sees either of them") {
    World w = scene(2, {300.0f, 560.0f});
    lamp(w, {300.0f, 460.0f});
    CHECK(w.music() == Music::Hangar);
    quiet(w).run = hour().quiets[2].seconds;
    run(w, 0.05f);
    REQUIRE(quiet(w).stopped > 0.0f);
    CHECK(w.music() == Music::None);
    const auto calls = find_story("hales_hour")->calls;
    REQUIRE(calls.size() >= 9);
    std::vector<const Speech*> heard;
    const auto score = w.score();
    bool wall = false;
    int i = 0;
    while (w.mission()->outcome == Outcome::Flying) {
        w.player().teleport({300.0f, 560.0f}, World::play_bounds());
        w.tick(i++ % 120 < 20 ? towards({0.2f, 0.0f}) : PlayerInput{});  // with the engine on, in the light, and cold
        wall = wall || std::ranges::any_of(quiet(w).searchers, &Searcher::wall);
        REQUIRE((w.mission()->outcome != Outcome::Flying || w.score() == score));
        REQUIRE(w.run_time() < 120.0f);
        if (const Speech* now = w.mission()->radio; now != nullptr && (heard.empty() || heard.back() != now)) {
            heard.push_back(now);
        }
    }
    CHECK(w.mission()->outcome == Outcome::Won);
    CHECK(wall);  // one more goes over them both
    CHECK(w.mission()->radio_seconds == Quiet::kCallSeconds);  // so the last one is gone by now
    CHECK_FALSE(w.mission()->bonus_missed);
    CHECK(quiet(w).seen == 0);
    REQUIRE(heard.size() == calls.size());
    for (std::size_t k = 0; k < calls.size(); ++k) {
        CHECK(heard[k] == &calls[k]);
        CHECK(calls[k].who == Speaker::Hale);
    }
    constexpr std::array<std::string_view, 8> kSquadrons{"FIRST", "SECOND", "THIRD", "FOURTH", "FIFTH", "SIXTH", "SEVENTH", "EIGHTH"};
    for (std::size_t k = 0; k < kSquadrons.size(); ++k) {
        CHECK(calls[k].text.starts_with(std::string(kSquadrons[k]) + " SQUADRON"));
    }
}

TEST_CASE("a button goes on to his next call, but doesn't skip the wait before the first") {
    World w = scene(2, {300.0f, 560.0f});
    quiet(w).run = hour().quiets[2].seconds;
    run(w, 0.05f);
    PlayerInput press;
    press.fire_pressed = true;
    run(w, 0.5f, press);
    CHECK(quiet(w).calls == 0);
    run(w, Quiet::kStopSeconds);
    REQUIRE(quiet(w).calls == 1);
    run(w, MissionState::kSkipAfter);
    CHECK(quiet(w).calls == 1);
    w.tick(press);
    CHECK(quiet(w).calls == 2);
    w.tick(press);
    CHECK(quiet(w).calls == 2);  // not one that has only just begun
}

// ---------------------------------------------------------------- where it went wrong before

TEST_CASE("being seen as the next thing comes up reads the light that saw, not the list as it was") {
    World w = scene(2);
    Quiet& q = quiet(w);
    lamp(w, {240.0f, 400.0f}, 163.0f);
    lamp(w, {560.0f, 400.0f}, 0.0f);  // which doesn't see it
    q.searchers.shrink_to_fit();  // so that one more moves them all
    const auto things = hour().quiets[2].things;
    const auto it = std::ranges::find_if(things, [](const QuietThing& t) { return t.kind == Kind::Wall; });
    REQUIRE(it != things.end());
    q.next = static_cast<std::size_t>(it - things.begin());
    q.run = it->at;
    q.heat = 1.0f;
    q.notice = 0.999f;
    (void)w.take_sounds();
    hold(w, kTick, towards({0.0f, 0.3f}));
    CHECK(q.seen == 1);
    CHECK(q.searchers.size() == 3);
    // The warning comes from where that light is, on the left.
    const auto sounds = w.take_sounds();
    const auto warning = std::ranges::find(sounds, Sound::Warning, &SoundCue::sound);
    REQUIRE(warning != sounds.end());
    CHECK(warning->pan == Approx(240.0f / (kFieldWidth * 0.5f) - 1.0f));
}

TEST_CASE("nothing hurts the ship once Hale has stopped") {
    World w = scene(2, {300.0f, 560.0f});
    quiet(w).run = hour().quiets[2].seconds;
    run(w, 0.05f);
    REQUIRE(quiet(w).stopped > 0.0f);
    for (int i = 0; i < 120 * 4 && w.player().invulnerable(); ++i) {
        hold(w, kTick);
    }
    REQUIRE_FALSE(w.player().invulnerable());
    quiet(w).hulks.push_back({w.player().position() + Vec2{0.0f, -20.0f}, 40.0f});
    const int hp = w.player().hp();
    run(w, 0.5f);
    CHECK(w.player().hp() == hp);
    CHECK_FALSE(said(w, Cue::Knocked));
    CHECK(w.player().position().y > 575.0f);  // it is still pushed out of it
}

TEST_CASE("a ship at rest stays where it is once Hale has stopped") {
    World w = scene(2, {300.0f, 560.0f});
    quiet(w).run = hour().quiets[2].seconds;
    quiet(w).notice = 0.6f;
    quiet(w).behind = 3.0f;
    run(w, 0.02f);
    REQUIRE(quiet(w).stopped > 0.0f);
    CHECK(quiet(w).notice == 0.0f);
    CHECK(quiet(w).behind == 0.0f);
    run(w, 3.0f);
    CHECK(w.player().position().y == Approx(560.0f).margin(3.0f));
}

TEST_CASE("the ship keeps no way upwards at the line behind Hale, and isn't knocked past it") {
    World w = scene(0, {300.0f, 380.0f});
    run(w, 1.0f, towards({0.0f, -1.0f}));
    CHECK(w.player().position().y == Quiet::kHighest);
    CHECK(w.player().velocity().y == 0.0f);
    run(w, 0.5f);
    CHECK(w.player().position().y > Quiet::kHighest + 1.0f);  // it falls back at once
    // Nor does it glide past it.
    World glide = scene(0, {300.0f, 560.0f});
    run(glide, 0.3f, towards({0.0f, -1.0f}));
    glide.player().teleport({300.0f, Quiet::kHighest + 5.0f}, World::play_bounds());
    for (int i = 0; i < 60; ++i) {
        run(glide, kTick);
        REQUIRE(glide.player().position().y >= Quiet::kHighest);
    }
    World hit = scene(0, {300.0f, Quiet::kHighest});
    quiet(hit).hulks.push_back({{300.0f, Quiet::kHighest + 30.0f}, 40.0f});
    for (int i = 0; i < 60; ++i) {
        run(hit, kTick);
        CHECK(hit.player().position().y >= Quiet::kHighest);
    }
}

TEST_CASE("a look ahead sees a wall that is still waiting where it will be") {
    Searcher wall{.kind = Kind::Wall, .pos = {300.0f, -40.0f}, .way = {0.0f, 1.0f}, .wait = 0.5f};
    Searcher small = wall;
    wall.advance(0.8f);
    CHECK(wall.pos.y == Approx(-40.0f + 0.3f * Searcher::kWallSpeed));
    CHECK(wall.wait == 0.0f);
    for (int i = 0; i < 96; ++i) {
        small.advance(kTick);
    }
    CHECK(small.pos.y == Approx(wall.pos.y).margin(0.01f));
}

TEST_CASE("a ship that is lost leaves no warm engine behind") {
    World w = scene();
    for (int i = 0; i < 120 * 20 && w.player().alive(); ++i) {
        quiet(w).behind = 0.0f;
        quiet(w).hulks.clear();
        quiet(w).hulks.push_back({w.player().position() + Vec2{0.0f, 10.0f}, 30.0f});
        w.tick(towards({0.2f, 0.0f}));
    }
    REQUIRE_FALSE(w.player().alive());
    CHECK(quiet(w).cold());
}

TEST_CASE("Hale starts in the middle, and goes on from where he is in the next act") {
    World w(Hull::Lance, 5);
    w.set_auto_restart(false);
    w.begin_mission(hour());
    CHECK(quiet(w).hale == Vec2{World::kWidth * 0.5f, Quiet::kHaleY});
    World next = scene();
    quiet(next).hale = {200.0f, 260.0f};
    quiet(next).run = hour().quiets[0].seconds;
    run(next, kTick);
    REQUIRE(next.mission()->act == 1);
    CHECK((quiet(next).hale - Vec2{200.0f, 260.0f}).length() < 3.0f);
}

TEST_CASE("Hale stays cold for half a second after the light has gone") {
    World w = scene();
    run(w, 0.5f);
    lamp(w, quiet(w).hale + Vec2{0.0f, 200.0f}, 0.0f);
    run(w, 0.1f);
    CHECK(quiet(w).hale_dark == Quiet::kHaleWaits);
    quiet(w).searchers.clear();
    run(w, Quiet::kHaleWaits - 0.1f);
    CHECK(quiet(w).hale_dark > 0.0f);
    run(w, 0.15f);
    CHECK(quiet(w).hale_dark == 0.0f);
}

TEST_CASE("Hale flies off when it is won") {
    World w = scene(2, {300.0f, 560.0f});
    quiet(w).run = hour().quiets[2].seconds;
    run(w, 0.05f);
    quiet(w).calls = static_cast<int>(find_story("hales_hour")->calls.size());
    quiet(w).stopped = 1000.0f;
    run(w, kTick);
    REQUIRE(w.mission()->outcome == Outcome::Won);
    const float y = quiet(w).hale.y;
    run(w, 2.0f);
    CHECK(quiet(w).hale.y < y - 150.0f);
    CHECK(quiet(w).hale_dark == 0.0f);
}

TEST_CASE("a patrol hears nothing before it is on the field, and doesn't turn after a cold ship") {
    World w = scene(0, {30.0f, 600.0f});
    quiet(w).searchers.push_back({.kind = Kind::Across, .pos = {-39.0f, 560.0f}, .angle = 90.0f, .way = {1.0f, 0.0f}, .turn_at = 480.0f});
    hold(w, 0.2f, towards({0.0f, 0.3f}));
    REQUIRE(quiet(w).searchers.front().pos.x < 0.0f);
    CHECK(quiet(w).searchers.front().listens == 0.0f);
    // One that goes on looking for what it heard looks where it heard it.
    World cold = scene();
    quiet(cold).searchers.push_back(
        {.kind = Kind::Across, .pos = {300.0f, 500.0f}, .angle = 90.0f, .way = {1.0f, 0.0f}, .turn_at = 480.0f, .listens = 1.0f});
    hold(cold, 0.5f);
    CHECK(quiet(cold).searchers.front().angle == 90.0f);
}

TEST_CASE("nobody takes the ship for a wreck while they look for it") {
    World w = scene();
    lamp(w, {300.0f, 400.0f});
    quiet(w).alarm = 1.0f;
    const auto score = w.score();
    hold(w, 0.9f);
    CHECK(w.score() == score);
    hold(w, 0.2f);
    CHECK(w.score() == score + 150);
}

TEST_CASE("a ship that can't be hit isn't noticed either") {
    World w = scene();
    lamp(w, {300.0f, 400.0f});
    const Vec2 at = w.player().position();
    for (int i = 0; i < 90; ++i) {
        w.player().make_invulnerable(0.1f);
        w.player().teleport(at, World::play_bounds());
        w.tick(towards({0.0f, 0.3f}));
    }
    CHECK(quiet(w).notice == 0.0f);
    CHECK(quiet(w).seen == 0);
}

// ---------------------------------------------------------------- whole flights

TEST_CASE("the demo pilot follows him all the way, in every hull") {
    for (const Hull hull : {Hull::Lance, Hull::Wisp, Hull::Aegis}) {
        World w(hull, 3);
        w.set_auto_restart(false);
        w.begin_mission(hour());
        for (int i = 0; i < 120 * 420 && !w.run_finished(); ++i) {
            w.tick(demo_input(w, DemoAim::Free));
        }
        CHECK(w.mission_won());
        CHECK(w.xp() >= hour().xp);
    }
}

TEST_CASE("following him with the engine always on doesn't work in any act") {
    for (const int act : {0, 1, 2}) {
        World w(Hull::Lance, 3);
        w.set_auto_restart(false);
        if (act == 0) {
            w.begin_mission(hour());
        } else {
            w.resume_mission(hour(), {.act = act});
        }
        for (int i = 0; i < 120 * 200 && !w.run_finished() && w.mission()->act == act; ++i) {
            const Vec2 to = quiet(w).hale + Vec2{0.0f, 250.0f} - w.player().position();
            w.tick(towards(Vec2{to.x / 40.0f, to.y / 40.0f}.clamped(1.0f)));
        }
        CHECK(w.mission()->act == act);
        CHECK_FALSE(w.mission_won());
    }
}
