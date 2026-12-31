// Crossfire: everything firing twice as often, the charge in the guns, the armour patches that stop shots, the
// riveters who throw them, and the two sentries that shoot at whatever is in front of them.

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/mission.hpp"
#include "game/story.hpp"
#include "game/world.hpp"

using namespace shooter;

namespace {

using Outcome = MissionState::Outcome;
using Quarrel = Enemy::Quarrel;

const MissionSpec& crossfire() {
    const MissionSpec* spec = find_mission("crossfire");
    REQUIRE(spec != nullptr);
    return *spec;
}

/// An act of it with nobody coming, for setting up exact scenes.
World scene(int act = 0, Hull hull = Hull::Lance, std::uint64_t seed = 11) {
    World w(hull, seed);
    w.set_auto_restart(false);
    if (act == 0) {
        w.begin_mission(crossfire());
    } else {
        w.resume_mission(crossfire(), {.act = act});
    }
    w.set_spawning(false);
    w.background().asteroids().clear();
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

void shoot(World& w, Vec2 pos, float damage = 1000.0f) {
    Bullet b;
    b.pos = pos;
    b.radius = 4.0f;
    b.damage = damage;
    w.add_bullet(b);
}

void enemy_shot(World& w, Vec2 pos, int rival = 0) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = pos;
    b.vel = {0.0f, 240.0f};
    b.rival = rival;
    w.add_bullet(b);
}

/// The ship as it is once the grace of its arrival is over.
void expose(World& w) {
    run(w, 4.0f);
    run(w, 0.2f, false);
    REQUIRE_FALSE(w.player().invulnerable());
}

/// Shoots down `count` drones, one a tick.
void shoot_down(World& w, int count, EnemyKind kind = EnemyKind::Drone) {
    for (int i = 0; i < count; ++i) {
        w.spawn_enemy(kind, {300.0f, 200.0f});
        shoot(w, {300.0f, 200.0f});
        tick(w);
        REQUIRE(w.enemies().empty());
    }
}

int points() { return crossfire().overdrive.points; }

Patch& hang_patch(World& w, Vec2 pos, float hp = 24.0f) {
    Patch p;
    p.pos = pos;
    p.hp = p.max_hp = hp;
    p.age = Patch::kBendSeconds;  // it hangs still
    return w.mission()->patches.emplace_back(p);
}

/// Shots the ship fires in ten seconds.
int volleys(World& w) {
    PlayerInput in;
    in.fire = true;
    int fired = 0;
    std::size_t before = 0;
    for (int i = 0; i < 1200; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w, in);
        const auto young = std::ranges::count_if(w.bullets(), [](const Bullet& b) { return b.age < 1.5f / 120.0f; });
        fired += static_cast<int>(young);
        before = w.bullets().size();
    }
    CHECK(before > 0);
    return fired;
}

/// Both sentries alone on the field, in their places.
World with_sentries() {
    World w = scene(2);
    w.spawn_formation(Formation::SentryPair, 300.0f);
    REQUIRE(w.enemies().size() == 2);
    for (int i = 0; i < 1200 && !(w.enemies()[0].settled && w.enemies()[1].settled); ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    REQUIRE(w.enemies()[0].settled);
    REQUIRE(w.enemies()[1].settled);
    return w;
}

}  // namespace

// ---------------------------------------------------------------- twice as fast

TEST_CASE("everything fires twice as often in Crossfire, the ship included") {
    World quick = scene();
    World usual(Hull::Lance, 11);
    usual.set_spawning(false);
    CHECK(quick.fire_tempo() == 2.0f);
    CHECK(usual.fire_tempo() == 1.0f);
    CHECK(static_cast<float>(volleys(quick)) == Catch::Approx(static_cast<float>(volleys(usual)) * 2.0f).epsilon(0.12));
    for (const MissionSpec& m : missions()) {
        INFO(m.id);
        World w(Hull::Lance, 3);
        w.begin_mission(m);
        CHECK(w.wave().difficulty.fire_interval == Catch::Approx(difficulty(w.wave().threat).fire_interval / m.tempo));
        CHECK((m.tempo == 1.0f) == (m.id != "crossfire"));
    }
}

TEST_CASE("missiles keep up with it") {
    World w = scene();
    w.add_power_up(PowerUpKind::Missile, w.player().position());
    int seen = 0;
    float last = -1.0f;
    float gap = 0.0f;
    for (int i = 0; i < 360; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
        if (std::ranges::any_of(w.bullets(), [](const Bullet& b) { return b.kind == BulletKind::Missile && b.age < 1.5f / 120.0f; })) {
            const float now = static_cast<float>(i) / 120.0f;
            gap = last >= 0.0f ? now - last : 0.0f;
            last = now;
            ++seen;
        }
    }
    CHECK(seen >= 5);
    CHECK(gap == Catch::Approx(World::kMissileInterval / 2.0f).margin(0.02));
}

// ---------------------------------------------------------------- overdrive

TEST_CASE("the guns charge with what is shot down, and go into overdrive when they are full") {
    World w = scene();
    Overdrive& a = w.mission()->overdrive;
    shoot_down(w, 1);
    CHECK(a.level == Catch::Approx(1.0f / static_cast<float>(points())));
    shoot_down(w, points() - 2);
    CHECK(a.burn == 0.0f);
    CHECK(a.surges == 0);
    shoot_down(w, 2);
    CHECK(a.surges == 1);
    CHECK(a.burn > Overdrive::kBurnSeconds - 0.1f);
    CHECK(a.lit < 0.1f);
    CHECK(w.fire_tempo() == 2.0f * Overdrive::kBurnRate);
    REQUIRE(w.mission()->radio != nullptr);
    CHECK(w.mission()->radio == cue_call("crossfire", Cue::Overdriven));

    // Nothing more goes in while it lasts, and once it is over it starts from nothing.
    shoot_down(w, points());
    CHECK(a.surges == 1);
    CHECK(a.burn > Overdrive::kBurnSeconds - 1.0f);
    run(w, Overdrive::kBurnSeconds);
    CHECK(a.burn == 0.0f);
    CHECK(a.level == 0.0f);
    CHECK(w.fire_tempo() == 2.0f);
}

TEST_CASE("larger things charge the guns more, and a mine doesn't") {
    const auto worth = [](EnemyKind kind, bool elite) {
        World w = scene();
        w.spawn_enemy(kind, {300.0f, 300.0f});
        if (elite) {
            Enemy& e = w.enemies().back();
            w.make_elite(e);
        }
        shoot(w, {300.0f, 300.0f}, 100000.0f);
        tick(w);
        return w.mission()->overdrive.level * static_cast<float>(points());
    };
    CHECK(worth(EnemyKind::Mine, false) == 0.0f);
    CHECK(worth(EnemyKind::Dart, false) == Catch::Approx(1.0f));
    CHECK(worth(EnemyKind::Dart, true) == Catch::Approx(2.0f));
    CHECK(worth(EnemyKind::Fighter, false) == Catch::Approx(2.0f));
    CHECK(worth(EnemyKind::Tank, false) == Catch::Approx(4.0f));
    CHECK(worth(EnemyKind::Warden, false) == Catch::Approx(4.0f));
    CHECK(worth(EnemyKind::Sentry, false) == Catch::Approx(12.0f));
}

TEST_CASE("the charge runs down while there is something to shoot at and nobody does") {
    World w = scene();
    Overdrive& a = w.mission()->overdrive;
    a.level = 0.8f;
    run(w, Overdrive::kPatience + 3.0f);
    CHECK(a.level == 0.8f);  // there was nothing to shoot at

    a.quiet = 0.0f;
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 100.0f});
    run(w, Overdrive::kPatience - 0.1f);
    CHECK(a.level == 0.8f);
    run(w, 2.1f);
    CHECK(a.level == Catch::Approx(0.8f - 2.0f * Overdrive::kFade).margin(0.01));
    // One more shot down, and it waits again.
    const float left = a.level;
    w.spawn_enemy(EnemyKind::Drone, {500.0f, 200.0f});
    shoot(w, {500.0f, 200.0f});
    run(w, Overdrive::kPatience - 0.1f);
    CHECK(a.level == Catch::Approx(left + 1.0f / static_cast<float>(points())));
    run(w, 30.0f);
    CHECK(a.level == 0.0f);

    // The wait doesn't go on either while there is nothing.
    World calm = scene();
    calm.mission()->overdrive.level = 0.8f;
    run(calm, Overdrive::kPatience + 1.0f);
    calm.spawn_enemy(EnemyKind::Tank, {300.0f, 100.0f});
    run(calm, Overdrive::kPatience - 0.1f);
    CHECK(calm.mission()->overdrive.level == 0.8f);
    run(calm, 0.5f);
    CHECK(calm.mission()->overdrive.level < 0.8f);

    // Something that is not on the screen yet is no reason either.
    World out = scene();
    out.mission()->overdrive.level = 0.8f;
    for (int i = 0; i < 120 * 4; ++i) {
        out.enemies().clear();
        out.spawn_enemy(EnemyKind::Tank, {300.0f, -60.0f});
        out.player().make_invulnerable(0.05f);
        tick(out);
    }
    CHECK(out.mission()->overdrive.level == 0.8f);
}

TEST_CASE("a hit on the hull halves the charge, and one on the shield doesn't") {
    World w = scene();
    expose(w);
    Overdrive& a = w.mission()->overdrive;
    a.level = 0.8f;
    w.player().teleport({300.0f, 700.0f}, World::play_bounds());
    enemy_shot(w, w.player().position());
    tick(w);
    CHECK(w.mission()->hull_hits == 1);
    CHECK(a.level == Catch::Approx(0.4f));
    CHECK(a.jolted > 0.0f);

    // An overdrive goes on through it.
    World hot = scene();
    expose(hot);
    hot.mission()->overdrive.level = 1.0f;
    hot.mission()->overdrive.burn = Overdrive::kBurnSeconds;
    enemy_shot(hot, hot.player().position());
    tick(hot);
    CHECK(hot.mission()->hull_hits == 1);
    CHECK(hot.mission()->overdrive.jolted == 0.0f);
    CHECK(hot.mission()->overdrive.burn > Overdrive::kBurnSeconds - 0.02f);
    CHECK(hot.mission()->overdrive.level > 0.9f);

    World safe = scene();
    safe.add_power_up(PowerUpKind::Shield, safe.player().position());
    expose(safe);
    REQUIRE(safe.loadout().shield_hits > 0);
    const int layers = safe.loadout().shield_hits;
    safe.mission()->overdrive.level = 0.8f;
    enemy_shot(safe, safe.player().position());
    tick(safe);
    CHECK(safe.loadout().shield_hits == layers - 1);
    CHECK(safe.mission()->overdrive.level == 0.8f);
}

TEST_CASE("the bonus of Crossfire is for charging the guns full often enough") {
    const auto fly = [](int surges) {
        World w = scene();
        w.mission()->overdrive.surges = surges;
        w.start_wave(static_cast<int>(crossfire().waves.size()));
        w.set_spawning(true);
        for (int i = 0; i < 120 * 200 && w.mission()->outcome == Outcome::Flying; ++i) {
            for (const Enemy& e : w.enemies()) {
                if (e.targetable()) {
                    shoot(w, e.pos, 100000.0f);
                }
            }
            w.mission()->overdrive.level = 0.0f;  // none of this counts
            w.mission()->patches.clear();
            hang_patch(w, {570.0f, 870.0f});  // out of the way, and still there at the end
            w.player().make_invulnerable(0.05f);
            tick(w);
        }
        REQUIRE(w.mission_won());
        CHECK(w.mission()->patches.empty());
        Overdrive& a = w.mission()->overdrive;
        a.burn = Overdrive::kBurnSeconds;
        a.level = a.sweep = 1.0f;
        const float lit = a.lit;
        run(w, Overdrive::kSweepSeconds * 0.5f);
        CHECK(a.lit == Catch::Approx(lit + Overdrive::kSweepSeconds * 0.5f).margin(0.02));  // what is drawn of it goes on
        CHECK(a.level == Catch::Approx(0.5f).margin(0.03));
        run(w, Overdrive::kSweepSeconds * 0.5f + 0.1f);
        CHECK(a.burn == 0.0f);
        CHECK(a.level == 0.0f);
        return w.mission()->bonus_won;
    };
    CHECK(fly(crossfire().overdrive.surges));
    CHECK_FALSE(fly(crossfire().overdrive.surges - 1));
}

TEST_CASE("the overdrive ends once the mission is decided") {
    World lost = scene();
    lost.mission()->overdrive.burn = Overdrive::kBurnSeconds;
    lost.mission()->outcome = Outcome::Lost;
    run(lost, Overdrive::kSweepSeconds + 0.1f);
    CHECK(lost.mission()->overdrive.burn == 0.0f);
}

TEST_CASE("the depot goes up once the mission is won, and only then") {
    const auto blasts = [](const char* id, Outcome outcome) {
        World w(Hull::Lance, 11);
        w.set_auto_restart(false);
        w.begin_mission(*find_mission(id));
        w.set_spawning(false);
        run(w, 1.0f);
        w.mission()->outcome = outcome;
        w.mission()->won_timer = MissionState::kWonSeconds;
        std::size_t most = 0;
        std::array<int, 3> where{};  // on the left, in the middle and on the right
        for (int i = 0; i < 120; ++i) {
            run(w, 0.008f);
            most = std::max(most, w.explosions().size());
            for (const Explosion& e : w.explosions()) {
                ++where[e.pos.x < 180.0f ? 0 : e.pos.x > 420.0f ? 2 : 1];
            }
        }
        if (most > 0) {
            CHECK(where[0] > 0);
            CHECK(where[1] == 0);  // the ship and the words are there
            CHECK(where[2] > 0);
        }
        return most;
    };
    CHECK(blasts("crossfire", Outcome::Won) <= 7);
    CHECK(blasts("crossfire", Outcome::Won) >= 3);
    CHECK(blasts("crossfire", Outcome::Lost) == 0);
    CHECK(blasts("crossfire", Outcome::Flying) == 0);
    CHECK(blasts("tryouts", Outcome::Won) == 0);
}

TEST_CASE("the guns charge nowhere else") {
    World w(Hull::Lance, 11);
    w.begin_mission(*find_mission("home_field"));
    w.set_spawning(false);
    w.spawn_enemy(EnemyKind::Drone, {300.0f, 200.0f});
    shoot(w, {300.0f, 200.0f});
    tick(w);
    CHECK(w.mission()->overdrive.level == 0.0f);
    CHECK_FALSE(w.mission()->bonus_missed);
    expose(w);
    enemy_shot(w, w.player().position());
    tick(w);
    CHECK(w.mission()->hull_hits == 1);
    CHECK(w.mission()->overdrive.jolted == 0.0f);
}

// ---------------------------------------------------------------- patches

TEST_CASE("a patch stops shots from both sides until it is in pieces") {
    World w = scene();
    hang_patch(w, {300.0f, 400.0f}, 10.0f);
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 400.0f});
    const float whole = w.enemies().front().hp;
    shoot(w, {300.0f, 400.0f}, 4.0f);
    tick(w);
    CHECK(w.mission()->patches.front().hp == 6.0f);
    CHECK(w.enemies().front().hp == whole);
    enemy_shot(w, {300.0f, 400.0f});
    tick(w);
    CHECK(w.bullets().empty());
    CHECK(w.mission()->patches.front().hp == Catch::Approx(6.0f - Patch::kEnemyShot * w.wave().difficulty.enemy_hp));
    shoot(w, {300.0f, 400.0f}, 50.0f);
    tick(w);
    CHECK(w.mission()->patches.empty());
    CHECK(w.enemies().front().hp == whole);
    shoot(w, {300.0f, 400.0f}, 4.0f);
    tick(w);
    CHECK(w.enemies().front().hp < whole);
}

TEST_CASE("a patch sticks to the nose, stops the ship's own shots, and comes off") {
    World w = scene();
    expose(w);
    w.player().teleport({300.0f, 600.0f}, World::play_bounds());
    const int hull = w.player().hp();
    hang_patch(w, {300.0f, 600.0f}, 30.0f);
    tick(w);
    REQUIRE(w.mission()->patches.size() == 1);
    CHECK(w.mission()->patches.front().stuck > 0.0f);
    CHECK((w.mission()->patches.front().pos - w.player().mount({0.0f, -Patch::kNose})).length() < 0.01f);  // at once
    CHECK(w.player().hp() == hull);  // it only gets in the way
    CHECK(w.mission()->radio == cue_call("crossfire", Cue::PatchStuck));

    // It goes where the nose goes.
    w.player().teleport({200.0f, 500.0f}, World::play_bounds());
    tick(w);
    CHECK((w.mission()->patches.front().pos - w.player().mount({0.0f, -Patch::kNose})).length() < 1.0f);

    // A second one doesn't stick on top of it.
    hang_patch(w, w.player().position());
    tick(w);
    CHECK(std::ranges::count_if(w.mission()->patches, [](const Patch& p) { return p.stuck > 0.0f; }) == 1);
    w.mission()->patches.pop_back();

    // The guns see to it, and nothing gets past it before that.
    PlayerInput in;
    in.fire = true;
    w.spawn_enemy(EnemyKind::Tank, w.player().position() + Vec2{0.0f, -250.0f});
    const float whole = w.enemies().front().hp;
    bool through = false;
    for (int i = 0; i < 240 && !w.mission()->patches.empty(); ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w, in);
        through = through || w.enemies().front().hp < whole;
    }
    CHECK(w.mission()->patches.empty());
    CHECK_FALSE(through);
}

TEST_CASE("a patch blows off by itself in the end, and doesn't come back") {
    World w = scene();
    expose(w);
    w.player().teleport({300.0f, 500.0f}, World::play_bounds());
    hang_patch(w, {300.0f, 500.0f});
    w.mission()->patches.front().turn = 78.0f;
    tick(w);
    REQUIRE(w.mission()->patches.front().stuck > 0.0f);
    CHECK(w.mission()->patches.front().turn == Catch::Approx(0.0f).margin(0.01));  // square on it from the start
    run(w, Patch::kStuckSeconds - 0.1f);
    CHECK(w.mission()->patches.front().stuck > 0.0f);
    run(w, 0.2f);
    CHECK(w.mission()->patches.front().fallen);
    for (int i = 0; i < 120 * 12 && !w.mission()->patches.empty(); ++i) {
        tick(w);
        if (!w.mission()->patches.empty() && w.mission()->patches.front().fallen) {
            CHECK(w.mission()->patches.front().stuck == 0.0f);
        }
    }
    CHECK(w.mission()->patches.empty());
}

TEST_CASE("a patch that is shot to pieces as it arrives doesn't stick") {
    World w = scene();
    expose(w);
    w.player().teleport({300.0f, 600.0f}, World::play_bounds());
    hang_patch(w, {300.0f, 570.0f}).hp = 0.0f;
    tick(w);
    CHECK(w.mission()->patches.empty());
    CHECK((w.mission()->said & (1u << static_cast<unsigned>(Cue::PatchStuck))) == 0);
}

TEST_CASE("a patch is as tough as the wave, and pays a little") {
    World w = scene(2);
    w.spawn_enemy(EnemyKind::Riveter, {300.0f, 300.0f}, 0.0f);
    w.enemies().front().fire_timer = 0.0f;
    tick(w);
    REQUIRE(w.mission()->patches.size() == 1);
    CHECK(w.wave().difficulty.enemy_hp > 1.0f);
    CHECK(w.mission()->patches.front().hp == Catch::Approx(Patch::kHp * w.wave().difficulty.enemy_hp));
    const auto score = w.score();
    shoot(w, w.mission()->patches.front().pos);
    tick(w);
    CHECK(w.mission()->patches.empty());
    CHECK(w.score() == score + 50);
}

TEST_CASE("a patch comes off a ship that is lost") {
    World w = scene();
    expose(w);
    w.player().take_hit(w.player().hp() - 1);
    expose(w);
    w.player().teleport({300.0f, 500.0f}, World::play_bounds());
    hang_patch(w, {300.0f, 500.0f}, 1000.0f);
    tick(w);
    tick(w);
    REQUIRE(w.mission()->patches.front().stuck > 0.0f);
    enemy_shot(w, w.player().position());
    tick(w);
    REQUIRE_FALSE(w.player().alive());
    tick(w);
    CHECK(w.mission()->patches.front().fallen);
}

TEST_CASE("the Rail Lance goes through a patch") {
    World w = scene();
    hang_patch(w, {300.0f, 300.0f});
    hang_patch(w, {100.0f, 300.0f});
    w.player().teleport({300.0f, 700.0f}, World::play_bounds());
    w.loadout().special_charge = 1.0f;
    PlayerInput in;
    in.special = in.special_pressed = true;
    tick(w, in);
    in.special_pressed = false;
    run(w, w.lance_charge_seconds() + 0.2f, true, in);
    run(w, 0.3f);
    REQUIRE(w.mission()->patches.size() == 1);
    CHECK(w.mission()->patches.front().pos.x == 100.0f);
}

TEST_CASE("a patch passes a ship that can't be hit") {
    World w = scene();
    w.player().make_invulnerable(1.0f);
    hang_patch(w, w.player().position());
    tick(w);
    CHECK(w.mission()->patches.front().stuck == 0.0f);
}

TEST_CASE("a bomb takes the patches with it") {
    World w = scene();
    hang_patch(w, {100.0f, 300.0f});
    hang_patch(w, {500.0f, 500.0f});
    PlayerInput in;
    in.bomb_pressed = true;
    REQUIRE(w.loadout().bombs > 0);
    tick(w, in);
    tick(w);
    CHECK(w.mission()->patches.empty());
}

TEST_CASE("the Bulwark burns a patch up") {
    World w = scene(0, Hull::Aegis);
    hang_patch(w, w.player().position() + Vec2{0.0f, -70.0f});
    w.loadout().special_charge = 1.0f;
    PlayerInput in;
    in.special = in.special_pressed = true;
    tick(w, in);
    REQUIRE(w.specials().dome_timer > 1.0f);
    run(w, 1.0f);
    CHECK(w.mission()->patches.empty());
}

TEST_CASE("the Bulwark burns the patch on its own nose, and lets no other stick") {
    World w = scene(0, Hull::Aegis);
    expose(w);
    hang_patch(w, w.player().position());
    tick(w);
    REQUIRE(w.mission()->patches.front().stuck > 0.0f);
    w.loadout().special_charge = 1.0f;
    PlayerInput in;
    in.special = in.special_pressed = true;
    tick(w, in);
    REQUIRE(w.specials().dome_timer > 1.0f);
    run(w, 1.0f, false);
    CHECK(w.mission()->patches.empty());
    REQUIRE(w.specials().dome_timer > 0.1f);
    hang_patch(w, w.player().position());
    tick(w);
    REQUIRE(w.mission()->patches.size() == 1);
    CHECK(w.mission()->patches.front().stuck == 0.0f);
}

// ---------------------------------------------------------------- the riveters

TEST_CASE("riveters come from three sides, stay round the ship and never run into it") {
    for (const Vec2 at : {Vec2{300.0f, 750.0f}, Vec2{30.0f, 860.0f}, Vec2{570.0f, 300.0f}, Vec2{300.0f, 60.0f}, Vec2{30.0f, 60.0f}}) {
        INFO("ship at " << at.x << " " << at.y);
        World w = scene(1);
        w.player().teleport(at, World::play_bounds());
        w.spawn_formation(Formation::RiveterCrew, 300.0f);
        REQUIRE(w.enemies().size() == 3);
        CHECK(std::ranges::count_if(w.enemies(), &Enemy::inbound) == 2);
        run(w, 6.0f);
        REQUIRE(w.enemies().size() == 3);
        for (int i = 0; i < 600; ++i) {
            w.mission()->patches.clear();
            w.player().make_invulnerable(0.05f);
            tick(w);
            for (const Enemy& e : w.enemies()) {
                const float far = (e.pos - w.player().position()).length();
                REQUIRE(far > 70.0f);
                REQUIRE(far < 420.0f);
                REQUIRE(e.targetable());
            }
        }
    }
}

TEST_CASE("a riveter throws patches, never too many, and leaves in the end") {
    World w = scene(1);
    w.spawn_formation(Formation::RiveterCrew, 300.0f);
    std::size_t most = 0;
    for (int i = 0; i < 120 * 14; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
        most = std::max(most, w.mission()->patches.size());
        for (Patch& p : w.mission()->patches) {
            p.vel = {};  // none of them gets away
        }
    }
    CHECK(most == static_cast<std::size_t>(Patch::kMost));
    run(w, 8.0f);
    CHECK(w.enemies().empty());
}

TEST_CASE("a patch bends towards the ship at first, and is gone once it is off the screen") {
    World w = scene(1);
    w.player().teleport({500.0f, 800.0f}, World::play_bounds());
    Patch p;
    p.pos = {300.0f, 200.0f};
    p.vel = {0.0f, Patch::kSpeed};
    w.mission()->patches.push_back(p);
    run(w, 1.0f);
    CHECK(w.mission()->patches.front().vel.x > 10.0f);
    CHECK(w.mission()->patches.front().vel.length() == Catch::Approx(Patch::kSpeed));
    run(w, Patch::kBendSeconds - 1.0f);
    // From then on it goes straight, wherever the ship is.
    const Vec2 way = w.mission()->patches.front().vel;
    w.player().teleport({40.0f, 800.0f}, World::play_bounds());
    run(w, 1.0f);
    CHECK((w.mission()->patches.front().vel - way).length() < 0.5f);
    run(w, 12.0f);
    CHECK(w.mission()->patches.empty());
}

// ---------------------------------------------------------------- the sentries

TEST_CASE("a sentry's shots hit the other one, and any machine in their way, but not itself") {
    World w = with_sentries();
    const float whole = w.enemies()[0].hp;
    REQUIRE(w.enemies()[0].phase < 0.0f);
    enemy_shot(w, w.enemies()[0].pos, -1);  // its own
    enemy_shot(w, w.enemies()[0].pos, 0);   // anybody's
    tick(w);
    CHECK(w.enemies()[0].hp == whole);
    enemy_shot(w, w.enemies()[0].pos, 1);
    tick(w);
    CHECK(w.enemies()[0].hp == Catch::Approx(whole - World::kSentryHit * w.wave().difficulty.enemy_hp));
    for (const int rival : {-1, 1}) {
        w.spawn_enemy(EnemyKind::Tank, {300.0f, 600.0f});
        const float tank = w.enemies().back().hp;
        enemy_shot(w, {300.0f, 600.0f}, 0);
        tick(w);
        CHECK(w.enemies().back().hp == tank);
        enemy_shot(w, {300.0f, 600.0f}, rival);
        tick(w);
        CHECK(w.enemies().back().hp == Catch::Approx(tank - World::kSentryHit * w.wave().difficulty.enemy_hp));
        w.enemies().pop_back();
    }
    // One that isn't on the screen yet is as safe from them as it is from the ship.
    w.spawn_enemy(EnemyKind::Tank, {300.0f, -20.0f});
    REQUIRE(!w.enemies().back().targetable());
    const float outside = w.enemies().back().hp;
    enemy_shot(w, w.enemies().back().pos, 1);
    tick(w);
    CHECK(w.enemies().back().hp == outside);
    w.enemies().pop_back();
    // It charges the guns, whoever shot it down.
    w.spawn_enemy(EnemyKind::Drone, {300.0f, 600.0f});
    w.mission()->overdrive.level = 0.0f;
    for (int i = 0; i < 10 && w.enemies().back().kind == EnemyKind::Drone; ++i) {
        enemy_shot(w, w.enemies().back().pos, 1);
        tick(w);
    }
    CHECK(w.enemies().back().kind == EnemyKind::Sentry);
    CHECK(w.mission()->overdrive.level > 0.0f);
}

TEST_CASE("the sentries turn on each other, after a warning, and it shows") {
    World w = with_sentries();
    w.player().teleport({300.0f, 860.0f}, World::play_bounds());
    const float whole = w.enemies()[0].hp;
    float warned = 0.0f;
    int quarrels = 0;
    for (int i = 0; i < 120 * 20; ++i) {
        const Quarrel before = w.enemies()[0].quarrel;
        w.player().make_invulnerable(0.05f);
        tick(w);
        REQUIRE(w.enemies().size() == 2);
        warned = w.enemies()[0].quarrel == Quarrel::Warning ? warned + 1.0f / 120.0f : (before == Quarrel::Warning ? warned : 0.0f);
        if (before == Quarrel::Warning && w.enemies()[0].quarrel == Quarrel::Firing) {
            CHECK(warned == Catch::Approx(World::kQuarrelWarnSeconds).margin(0.03));
            ++quarrels;
        }
    }
    CHECK(quarrels >= 2);
    CHECK(w.enemies()[0].hp < whole);
    CHECK(w.enemies()[1].hp < whole);
    CHECK(w.enemies()[0].hp > whole * 0.3f);  // but the ship isn't let off
}

TEST_CASE("whatever a sentry fires is marked as its own, and the last one fires more") {
    // How many shots each of its volleys has, and how long the shortest wait between two of them is.
    struct Watched {
        std::vector<int> volleys;
        float wait = 100.0f;
    };
    const auto watch = [](World& w, float phase) {
        Watched seen;
        int last = -1;
        for (int i = 0; i < 120 * 12; ++i) {
            std::erase_if(w.enemies(), [](const Enemy& e) { return e.kind != EnemyKind::Sentry; });
            w.mission()->patches.clear();
            w.player().make_invulnerable(0.05f);
            tick(w);
            int own = 0;
            for (const Bullet& b : w.bullets()) {
                if (b.from_player() || b.age > 1.5f / 120.0f) {
                    continue;
                }
                REQUIRE(b.rival != 0);
                own += b.rival == (phase < 0.0f ? -1 : 1) ? 1 : 0;
            }
            if (own > 1 && (last < 0 || i - last > 5)) {
                seen.volleys.push_back(own);
                seen.wait = last < 0 ? seen.wait : std::min(seen.wait, static_cast<float>(i - last) / 120.0f);
                last = i;
            }
        }
        REQUIRE(seen.volleys.size() >= 3);
        return seen;
    };
    World both = with_sentries();
    const float every = World::kSentryFireSeconds * both.enemies()[0].fire_scale;
    const Watched usual = watch(both, both.enemies()[0].phase);
    CHECK(std::ranges::max(usual.volleys) == 12);
    CHECK(usual.wait == Catch::Approx(every).margin(0.02));
    World w = with_sentries();
    const float phase = w.enemies()[1].phase;
    shoot(w, w.enemies()[0].pos, 100000.0f);
    tick(w);
    const Watched alone = watch(w, phase);
    CHECK(std::ranges::max(alone.volleys) == 18);
    CHECK(alone.wait == Catch::Approx(every * 0.8f).margin(0.02));
}

TEST_CASE("the last sentry is joined by riveters and stops quarrelling") {
    World w = with_sentries();
    for (int i = 0; i < 120 * 30 && w.enemies()[1].quarrel != Quarrel::Firing; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    REQUIRE(w.enemies()[1].quarrel == Quarrel::Firing);
    shoot(w, w.enemies()[0].pos, 100000.0f);
    tick(w);
    tick(w);
    CHECK(w.mission()->radio == cue_call("crossfire", Cue::OneSentry));
    const auto count = [&](EnemyKind kind) { return std::ranges::count(w.enemies(), kind, &Enemy::kind); };
    CHECK(count(EnemyKind::Sentry) == 1);
    CHECK(count(EnemyKind::Riveter) == 3);
    for (int i = 0; i < 120 * 20; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
        for (const Enemy& e : w.enemies()) {
            REQUIRE((e.kind != EnemyKind::Sentry || e.quarrel == Quarrel::None));
        }
    }
    CHECK(count(EnemyKind::Sentry) == 1);  // it neither leaves nor calls again
    CHECK(count(EnemyKind::Riveter) == 0);
}

TEST_CASE("both sentries at once are no trouble") {
    World w = with_sentries();
    shoot(w, w.enemies()[0].pos, 100000.0f);
    shoot(w, w.enemies()[1].pos, 100000.0f);
    tick(w);
    CHECK(w.enemies().empty());
    run(w, 1.0f);
    CHECK(w.enemies().empty());
}

TEST_CASE("the last wave of Crossfire waits for the sentries") {
    World w = scene(2);
    w.start_wave(static_cast<int>(crossfire().waves.size()));
    w.set_spawning(true);
    bool seen = false;
    for (int i = 0; i < 120 * 150; ++i) {
        for (const Enemy& e : w.enemies()) {
            seen = seen || e.kind == EnemyKind::Sentry;
            if (e.targetable() && e.kind != EnemyKind::Sentry) {
                shoot(w, e.pos, 100000.0f);
            }
        }
        for (Enemy& e : w.enemies()) {
            if (e.kind == EnemyKind::Sentry) {
                e.hp = e.max_hp;
            }
        }
        w.mission()->patches.clear();
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    CHECK(seen);
    CHECK(w.mission()->outcome == Outcome::Flying);
    CHECK((w.mission()->said & (1u << static_cast<unsigned>(Cue::Sentries))) != 0);
}

TEST_CASE("the riveters wait for the next ship when one is lost, and throw nothing meanwhile") {
    World w = scene(1);
    expose(w);
    w.spawn_formation(Formation::RiveterCrew, 300.0f);
    run(w, 1.0f);  // still on their way in
    while (w.player().hp() > 1) {
        w.player().take_hit(1);
        run(w, 3.0f, false);
        w.enemies().clear();
    }
    w.mission()->patches.clear();
    w.spawn_formation(Formation::RiveterCrew, 300.0f);
    run(w, 0.5f, false);
    enemy_shot(w, w.player().position());
    tick(w);
    REQUIRE_FALSE(w.player().alive());
    for (Enemy& e : w.enemies()) {
        e.fire_timer = 0.1f;
    }
    while (!w.player().alive()) {
        tick(w);
        CHECK(w.mission()->patches.empty());
        CHECK(std::ranges::none_of(w.enemies(), &Enemy::fleeing));
    }
    run(w, 0.4f);
    CHECK(w.mission()->patches.empty());  // nor is it met with one
    run(w, 2.6f);
    CHECK(std::ranges::count(w.enemies(), EnemyKind::Riveter, &Enemy::kind) == 3);
    CHECK(std::ranges::all_of(w.enemies(), &Enemy::targetable));
    CHECK_FALSE(w.mission()->patches.empty());
}

TEST_CASE("a riveter throws its patch at the ship, and only from the screen") {
    World w = scene(1);
    w.player().teleport({500.0f, 700.0f}, World::play_bounds());
    w.spawn_enemy(EnemyKind::Riveter, {200.0f, 400.0f}, 0.0f);
    w.enemies().front().fire_timer = 0.0f;
    w.player().make_invulnerable(0.05f);
    tick(w);
    REQUIRE(w.mission()->patches.size() == 1);
    const Patch& p = w.mission()->patches.front();
    const Vec2 way = (w.player().position() - Vec2{200.0f, 400.0f}).normalized();
    CHECK(p.vel.length() == Catch::Approx(Patch::kSpeed));
    CHECK((p.vel.normalized() - way).length() < 0.05f);
    for (const Vec2 at : {Vec2{-10.0f, 400.0f}, Vec2{610.0f, 400.0f}, Vec2{300.0f, -10.0f}}) {
        World out = scene(1);
        out.spawn_enemy(EnemyKind::Riveter, at, 0.0f);
        out.enemies().front().vel = {};
        out.enemies().front().fire_timer = 0.0f;
        tick(out);
        CHECK(out.mission()->patches.empty());
    }
}

TEST_CASE("a riveter that is pushed to the side stays on the screen") {
    World w = scene(1);
    w.spawn_enemy(EnemyKind::Riveter, {300.0f, 300.0f}, 1.0f);
    run(w, World::kRiveterArriveSeconds + 0.1f);
    for (int i = 0; i < 120 * 8; ++i) {
        REQUIRE(w.enemies().size() == 1);
        // Always right beside it, so that it backs into a corner.
        w.player().teleport(w.enemies().front().pos + Vec2{-60.0f, 60.0f}, World::play_bounds());
        w.player().make_invulnerable(0.05f);
        w.mission()->patches.clear();
        tick(w);
        const Vec2 at = w.enemies().front().pos;
        REQUIRE((at.x >= 19.9f && at.x <= World::kWidth - 19.9f && at.y >= 19.9f));
    }
}

TEST_CASE("a bomb scores each patch once") {
    World w = scene();
    run(w, 0.1f);
    hang_patch(w, {100.0f, 300.0f});
    hang_patch(w, {500.0f, 500.0f});
    const auto score = w.score();
    PlayerInput in;
    in.bomb_pressed = true;
    tick(w, in);
    run(w, 1.0f);
    CHECK(w.mission()->patches.empty());
    CHECK(w.score() == score + 100);
}

TEST_CASE("two shots at the last of a patch: one breaks it and the other goes on") {
    World w = scene();
    hang_patch(w, {300.0f, 400.0f}, 1.0f);
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 400.0f});
    const float whole = w.enemies().front().hp;
    shoot(w, {300.0f, 400.0f}, 4.0f);
    shoot(w, {300.0f, 400.0f}, 4.0f);
    tick(w);
    CHECK(w.mission()->patches.empty());
    CHECK(w.enemies().front().hp == Catch::Approx(whole - 4.0f));
}

TEST_CASE("a sentry's shot is used up by what it hits, once") {
    World w = with_sentries();
    enemy_shot(w, w.enemies()[0].pos, 1);
    const std::size_t shots = w.bullets().size();
    const float whole = w.enemies()[0].hp;
    w.enemies()[0].fire_timer = w.enemies()[1].fire_timer = 5.0f;
    tick(w);
    CHECK(w.bullets().size() < shots);
    w.enemies()[0].fire_timer = w.enemies()[1].fire_timer = 5.0f;
    run(w, 0.1f);
    CHECK(w.enemies()[0].hp == Catch::Approx(whole - World::kSentryHit * w.wave().difficulty.enemy_hp));
}

TEST_CASE("the sentries fire in turn: a wide fan, a narrow one, a ring, a wide fan, and then at each other") {
    World w = with_sentries();
    w.player().teleport({300.0f, 860.0f}, World::play_bounds());
    CHECK(w.enemies()[1].fire_timer > w.enemies()[0].fire_timer + 0.5f);  // one after the other
    std::vector<int> volleys;
    int shots = 0;
    bool quarrelled = false;
    for (int i = 0; i < 120 * 20 && !(quarrelled && w.enemies()[0].quarrel == Quarrel::None); ++i) {
        w.player().make_invulnerable(0.05f);
        w.enemies()[1].fire_timer = 5.0f;  // only the first one fires
        w.enemies()[1].quarrel = Quarrel::None;
        tick(w);
        const auto young = static_cast<int>(std::ranges::count_if(w.bullets(), [](const Bullet& b) { return !b.from_player() && b.age < 0.5f / 120.0f; }));
        quarrelled = quarrelled || w.enemies()[0].quarrel == Quarrel::Firing;
        if (quarrelled) {
            CHECK(young <= 1);
            shots += young;
        } else if (young > 0) {
            volleys.push_back(young);
        }
    }
    CHECK(volleys == std::vector{5, 3, 12, 5});
    CHECK(shots == World::kQuarrelShots);
}

TEST_CASE("nothing charges, is thrown or scored once the raid is decided") {
    for (const Outcome outcome : {Outcome::Won, Outcome::Lost}) {
        World w = scene(1);
        run(w, 0.1f);
        while (outcome == Outcome::Lost && w.mission()->outcome == Outcome::Flying) {  // to the last ship
            if (w.player().alive() && !w.player().invulnerable()) {
                enemy_shot(w, w.player().position());
            }
            tick(w);
        }
        hang_patch(w, {300.0f, 400.0f}, 1.0f);
        w.spawn_enemy(EnemyKind::Riveter, {200.0f, 300.0f}, 0.0f);
        w.enemies().front().fire_timer = 0.0f;
        w.spawn_enemy(EnemyKind::Drone, {500.0f, 300.0f});
        w.mission()->outcome = outcome;
        w.mission()->won_timer = MissionState::kWonSeconds;
        const auto score = w.score();
        shoot(w, {300.0f, 400.0f});
        shoot(w, {500.0f, 300.0f});
        tick(w);
        CHECK(w.mission()->patches.empty());
        CHECK(w.score() == score);
        CHECK(w.mission()->overdrive.level == 0.0f);
    }
}

TEST_CASE("Crossfire is the contract that follows Special Delivery, and says how its guns work") {
    const MissionSpec& m = crossfire();
    REQUIRE(m.after.size() == 1);
    CHECK(m.after.front() == "special_delivery");
    CHECK(m.role == MissionRole::Contract);
    CHECK(m.overdrive.points == 45);
    CHECK(m.overdrive.surges == 12);
    CHECK(m.bonus.text.contains("TWELVE"));
    CHECK(opening_objective(m) == m.acts.front().objective);
}

TEST_CASE("the depot's machines are never elites, and drop what their size is worth") {
    CHECK(part_drop_chance(EnemyKind::Riveter) == 0.03f);
    CHECK(part_drop_chance(EnemyKind::Sentry) == 0.15f);
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        for (int wave = 6; wave <= 13; ++wave) {
            World w = scene(wave >= 10 ? 2 : 1, Hull::Lance, seed);
            w.start_wave(wave);
            for (const WaveGroup& g : w.wave().plan.groups) {
                if (g.formation == Formation::RiveterCrew || g.formation == Formation::SentryPair) {
                    CHECK_FALSE(g.elite);
                }
            }
        }
    }
}

TEST_CASE("the charge waits for the next ship") {
    World w = scene();
    expose(w);
    while (w.player().hp() > 1) {
        w.player().take_hit(1);
        run(w, 3.0f, false);
    }
    w.mission()->overdrive.level = 0.8f;
    w.mission()->overdrive.quiet = Overdrive::kPatience + 1.0f;
    enemy_shot(w, w.player().position());
    tick(w);
    REQUIRE_FALSE(w.player().alive());
    const float level = w.mission()->overdrive.level;
    CHECK(level > 0.3f);
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 200.0f});
    while (!w.player().alive()) {
        CHECK(w.mission()->overdrive.level == level);
        tick(w);
    }
    run(w, 0.5f);
    CHECK(w.mission()->overdrive.level < level);
}

TEST_CASE("the objective shown first copes with a mission without acts") {
    MissionSpec m = crossfire();
    m.acts = {};
    CHECK(opening_objective(m) == mission_objective(m));
}
