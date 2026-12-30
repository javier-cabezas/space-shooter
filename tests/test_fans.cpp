// Fan Club: everything firing twice as often, the applause, the photographs that stop shots, the fans who
// throw them, and the two presidents who shoot at each other.

#include <algorithm>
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

const MissionSpec& fan_club() {
    const MissionSpec* spec = find_mission("fan_club");
    REQUIRE(spec != nullptr);
    return *spec;
}

/// An act of it with nobody coming, for setting up exact scenes.
World scene(int act = 0, Hull hull = Hull::Lance) {
    World w(hull, 11);
    w.set_auto_restart(false);
    if (act == 0) {
        w.begin_mission(fan_club());
    } else {
        w.resume_mission(fan_club(), {.act = act});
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

int points() { return fan_club().applause.points; }

Photo& hang_photo(World& w, Vec2 pos, float hp = 24.0f) {
    Photo p;
    p.pos = pos;
    p.hp = p.max_hp = hp;
    p.age = Photo::kBendSeconds;  // it hangs still
    return w.mission()->photos.emplace_back(p);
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

/// Both presidents alone on the field, in their places.
World with_presidents() {
    World w = scene(2);
    w.spawn_formation(Formation::PresidentPair, 300.0f);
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

TEST_CASE("everything fires twice as often in Fan Club, the ship included") {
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
        CHECK((m.tempo == 1.0f) == (m.id != "fan_club"));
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

// ---------------------------------------------------------------- applause

TEST_CASE("the applause grows with what is shot down, and brings the house down") {
    World w = scene();
    Applause& a = w.mission()->applause;
    shoot_down(w, 1);
    CHECK(a.level == Catch::Approx(1.0f / static_cast<float>(points())));
    shoot_down(w, points() - 2);
    CHECK(a.house == 0.0f);
    CHECK(a.houses == 0);
    shoot_down(w, 2);
    CHECK(a.houses == 1);
    CHECK(a.house > Applause::kHouseSeconds - 0.1f);
    CHECK(a.party < 0.1f);
    CHECK(w.fire_tempo() == 2.0f * Applause::kHouseRate);
    REQUIRE(w.mission()->radio != nullptr);
    CHECK(w.mission()->radio == cue_call("fan_club", Cue::HouseDown));

    // It can't get any louder, and once it is over it starts from nothing.
    shoot_down(w, points());
    CHECK(a.houses == 1);
    run(w, Applause::kHouseSeconds);
    CHECK(a.house == 0.0f);
    CHECK(a.level == 0.0f);
    CHECK(w.fire_tempo() == 2.0f);
}

TEST_CASE("larger things are worth more to the crowd, and a mine nothing") {
    const auto worth = [](EnemyKind kind, bool elite) {
        World w = scene();
        w.spawn_enemy(kind, {300.0f, 300.0f});
        if (elite) {
            Enemy& e = w.enemies().back();
            w.make_elite(e);
        }
        shoot(w, {300.0f, 300.0f}, 100000.0f);
        tick(w);
        return w.mission()->applause.level * static_cast<float>(points());
    };
    CHECK(worth(EnemyKind::Mine, false) == 0.0f);
    CHECK(worth(EnemyKind::Dart, false) == Catch::Approx(1.0f));
    CHECK(worth(EnemyKind::Dart, true) == Catch::Approx(2.0f));
    CHECK(worth(EnemyKind::Fighter, false) == Catch::Approx(2.0f));
    CHECK(worth(EnemyKind::Tank, false) == Catch::Approx(4.0f));
    CHECK(worth(EnemyKind::Warden, false) == Catch::Approx(4.0f));
    CHECK(worth(EnemyKind::President, false) == Catch::Approx(12.0f));
}

TEST_CASE("the applause dies down while there is something to shoot at and nobody does") {
    World w = scene();
    Applause& a = w.mission()->applause;
    a.level = 0.8f;
    run(w, Applause::kPatience + 3.0f);
    CHECK(a.level == 0.8f);  // there was nothing to shoot at

    a.quiet = 0.0f;
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 100.0f});
    run(w, Applause::kPatience - 0.1f);
    CHECK(a.level == 0.8f);
    run(w, 2.1f);
    CHECK(a.level == Catch::Approx(0.8f - 2.0f * Applause::kFade).margin(0.01));
    // One more shot down, and it waits again.
    const float left = a.level;
    w.spawn_enemy(EnemyKind::Drone, {500.0f, 200.0f});
    shoot(w, {500.0f, 200.0f});
    run(w, Applause::kPatience - 0.1f);
    CHECK(a.level == Catch::Approx(left + 1.0f / static_cast<float>(points())));
    run(w, 30.0f);
    CHECK(a.level >= 0.0f);

    // Something that is not on the screen yet is no reason either.
    World out = scene();
    out.mission()->applause.level = 0.8f;
    for (int i = 0; i < 120 * 4; ++i) {
        out.enemies().clear();
        out.spawn_enemy(EnemyKind::Tank, {300.0f, -60.0f});
        out.player().make_invulnerable(0.05f);
        tick(out);
    }
    CHECK(out.mission()->applause.level == 0.8f);
}

TEST_CASE("a hit on the hull halves the applause, and one on the shield doesn't") {
    World w = scene();
    expose(w);
    Applause& a = w.mission()->applause;
    a.level = 0.8f;
    w.player().teleport({300.0f, 700.0f}, World::play_bounds());
    enemy_shot(w, w.player().position());
    tick(w);
    CHECK(w.mission()->hull_hits == 1);
    CHECK(a.level == Catch::Approx(0.4f));
    CHECK(a.booed > 0.0f);

    // With the house down there is no booing.
    World loud = scene();
    expose(loud);
    loud.mission()->applause.house = Applause::kHouseSeconds;
    enemy_shot(loud, loud.player().position());
    tick(loud);
    CHECK(loud.mission()->hull_hits == 1);
    CHECK(loud.mission()->applause.booed == 0.0f);
    CHECK(loud.mission()->applause.level > 0.9f);

    World safe = scene();
    safe.add_power_up(PowerUpKind::Shield, safe.player().position());
    expose(safe);
    REQUIRE(safe.loadout().shield_hits > 0);
    const int layers = safe.loadout().shield_hits;
    safe.mission()->applause.level = 0.8f;
    enemy_shot(safe, safe.player().position());
    tick(safe);
    CHECK(safe.loadout().shield_hits == layers - 1);
    CHECK(safe.mission()->applause.level == 0.8f);
}

TEST_CASE("the bonus of Fan Club is for bringing the house down often enough") {
    const auto fly = [](int houses) {
        World w = scene();
        w.mission()->applause.houses = houses;
        w.start_wave(static_cast<int>(fan_club().waves.size()));
        w.set_spawning(true);
        for (int i = 0; i < 120 * 200 && w.mission()->outcome == Outcome::Flying; ++i) {
            for (const Enemy& e : w.enemies()) {
                if (e.targetable()) {
                    shoot(w, e.pos, 100000.0f);
                }
            }
            w.mission()->applause.level = 0.0f;  // none of this counts
            w.mission()->photos.clear();
            hang_photo(w, {570.0f, 870.0f});  // out of the way, and still there at the end
            w.player().make_invulnerable(0.05f);
            tick(w);
        }
        REQUIRE(w.mission_won());
        CHECK(w.mission()->photos.empty());
        Applause& a = w.mission()->applause;
        a.house = Applause::kHouseSeconds;
        a.level = a.sweep = 1.0f;
        const float party = a.party;
        run(w, Applause::kSweepSeconds * 0.5f);
        CHECK(a.party == Catch::Approx(party + Applause::kSweepSeconds * 0.5f).margin(0.02));  // the confetti falls on
        CHECK(a.level == Catch::Approx(0.5f).margin(0.03));
        run(w, Applause::kSweepSeconds * 0.5f + 0.1f);
        CHECK(a.house == 0.0f);
        CHECK(a.level == 0.0f);
        return w.mission()->bonus_won;
    };
    CHECK(fly(fan_club().applause.houses));
    CHECK_FALSE(fly(fan_club().applause.houses - 1));
}

TEST_CASE("the crowd goes home once the mission is decided") {
    World lost = scene();
    lost.mission()->applause.house = Applause::kHouseSeconds;
    lost.mission()->outcome = Outcome::Lost;
    run(lost, Applause::kSweepSeconds + 0.1f);
    CHECK(lost.mission()->applause.house == 0.0f);
}

TEST_CASE("there is a crowd nowhere else") {
    World w(Hull::Lance, 11);
    w.begin_mission(*find_mission("home_field"));
    w.set_spawning(false);
    w.spawn_enemy(EnemyKind::Drone, {300.0f, 200.0f});
    shoot(w, {300.0f, 200.0f});
    tick(w);
    CHECK(w.mission()->applause.level == 0.0f);
    CHECK_FALSE(w.mission()->bonus_missed);
    expose(w);
    enemy_shot(w, w.player().position());
    tick(w);
    CHECK(w.mission()->hull_hits == 1);
    CHECK(w.mission()->applause.booed == 0.0f);
}

// ---------------------------------------------------------------- photographs

TEST_CASE("a photograph stops shots from both sides until it is in pieces") {
    World w = scene();
    hang_photo(w, {300.0f, 400.0f}, 10.0f);
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 400.0f});
    const float whole = w.enemies().front().hp;
    shoot(w, {300.0f, 400.0f}, 4.0f);
    tick(w);
    CHECK(w.mission()->photos.front().hp == 6.0f);
    CHECK(w.enemies().front().hp == whole);
    enemy_shot(w, {300.0f, 400.0f});
    tick(w);
    CHECK(w.bullets().empty());
    CHECK(w.mission()->photos.front().hp < 6.0f);
    shoot(w, {300.0f, 400.0f}, 50.0f);
    tick(w);
    CHECK(w.mission()->photos.empty());
    CHECK(w.enemies().front().hp == whole);
    shoot(w, {300.0f, 400.0f}, 4.0f);
    tick(w);
    CHECK(w.enemies().front().hp < whole);
}

TEST_CASE("a photograph sticks to the nose, stops the ship's own shots, and comes off") {
    World w = scene();
    expose(w);
    w.player().teleport({300.0f, 600.0f}, World::play_bounds());
    const int hull = w.player().hp();
    hang_photo(w, {300.0f, 600.0f}, 30.0f);
    tick(w);
    REQUIRE(w.mission()->photos.size() == 1);
    CHECK(w.mission()->photos.front().stuck > 0.0f);
    CHECK(w.player().hp() == hull);  // it only gets in the way
    CHECK(w.mission()->radio == cue_call("fan_club", Cue::PhotoStuck));

    // It goes where the nose goes.
    w.player().teleport({200.0f, 500.0f}, World::play_bounds());
    tick(w);
    CHECK((w.mission()->photos.front().pos - w.player().mount({0.0f, -Photo::kNose})).length() < 1.0f);

    // A second one doesn't stick on top of it.
    hang_photo(w, w.player().position());
    tick(w);
    CHECK(std::ranges::count_if(w.mission()->photos, [](const Photo& p) { return p.stuck > 0.0f; }) == 1);
    w.mission()->photos.pop_back();

    // The guns see to it, and nothing gets past it before that.
    PlayerInput in;
    in.fire = true;
    w.spawn_enemy(EnemyKind::Tank, w.player().position() + Vec2{0.0f, -250.0f});
    const float whole = w.enemies().front().hp;
    bool through = false;
    for (int i = 0; i < 240 && !w.mission()->photos.empty(); ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w, in);
        through = through || w.enemies().front().hp < whole;
    }
    CHECK(w.mission()->photos.empty());
    CHECK_FALSE(through);
}

TEST_CASE("a photograph blows off by itself in the end, and doesn't come back") {
    World w = scene();
    expose(w);
    w.player().teleport({300.0f, 500.0f}, World::play_bounds());
    hang_photo(w, {300.0f, 500.0f});
    tick(w);
    REQUIRE(w.mission()->photos.front().stuck > 0.0f);
    for (int i = 0; i < 120 * 12 && !w.mission()->photos.empty(); ++i) {
        tick(w);
        if (!w.mission()->photos.empty() && w.mission()->photos.front().fallen) {
            CHECK(w.mission()->photos.front().stuck == 0.0f);
        }
    }
    CHECK(w.mission()->photos.empty());
}

TEST_CASE("a photograph that is shot to pieces as it arrives doesn't stick") {
    World w = scene();
    expose(w);
    w.player().teleport({300.0f, 600.0f}, World::play_bounds());
    hang_photo(w, {300.0f, 570.0f}).hp = 0.0f;
    tick(w);
    CHECK(w.mission()->photos.empty());
    CHECK((w.mission()->said & (1u << static_cast<unsigned>(Cue::PhotoStuck))) == 0);
}

TEST_CASE("a photograph is as tough as the wave, and pays a little") {
    World w = scene(2);
    w.spawn_enemy(EnemyKind::Fan, {300.0f, 300.0f}, 0.0f);
    w.enemies().front().fire_timer = 0.0f;
    tick(w);
    REQUIRE(w.mission()->photos.size() == 1);
    CHECK(w.wave().difficulty.enemy_hp > 1.0f);
    CHECK(w.mission()->photos.front().hp == Catch::Approx(Photo::kHp * w.wave().difficulty.enemy_hp));
    const auto score = w.score();
    shoot(w, w.mission()->photos.front().pos);
    tick(w);
    CHECK(w.mission()->photos.empty());
    CHECK(w.score() == score + 50);
}

TEST_CASE("a photograph comes off a ship that is lost") {
    World w = scene();
    expose(w);
    w.player().take_hit(w.player().hp() - 1);
    expose(w);
    w.player().teleport({300.0f, 500.0f}, World::play_bounds());
    hang_photo(w, {300.0f, 500.0f}, 1000.0f);
    tick(w);
    tick(w);
    REQUIRE(w.mission()->photos.front().stuck > 0.0f);
    enemy_shot(w, w.player().position());
    tick(w);
    REQUIRE_FALSE(w.player().alive());
    tick(w);
    CHECK(w.mission()->photos.front().fallen);
}

TEST_CASE("the Rail Lance goes through a photograph") {
    World w = scene();
    hang_photo(w, {300.0f, 300.0f});
    hang_photo(w, {100.0f, 300.0f});
    w.player().teleport({300.0f, 700.0f}, World::play_bounds());
    w.loadout().special_charge = 1.0f;
    PlayerInput in;
    in.special = in.special_pressed = true;
    tick(w, in);
    in.special_pressed = false;
    run(w, w.lance_charge_seconds() + 0.2f, true, in);
    run(w, 0.3f);
    REQUIRE(w.mission()->photos.size() == 1);
    CHECK(w.mission()->photos.front().pos.x == 100.0f);
}

TEST_CASE("a photograph passes a ship that can't be hit") {
    World w = scene();
    w.player().make_invulnerable(1.0f);
    hang_photo(w, w.player().position());
    tick(w);
    CHECK(w.mission()->photos.front().stuck == 0.0f);
}

TEST_CASE("a bomb takes the photographs with it") {
    World w = scene();
    hang_photo(w, {100.0f, 300.0f});
    hang_photo(w, {500.0f, 500.0f});
    PlayerInput in;
    in.bomb_pressed = true;
    REQUIRE(w.loadout().bombs > 0);
    tick(w, in);
    tick(w);
    CHECK(w.mission()->photos.empty());
}

TEST_CASE("the Bulwark burns a photograph up") {
    World w = scene(0, Hull::Aegis);
    hang_photo(w, w.player().position() + Vec2{0.0f, -70.0f});
    w.loadout().special_charge = 1.0f;
    PlayerInput in;
    in.special = in.special_pressed = true;
    tick(w, in);
    REQUIRE(w.specials().dome_timer > 1.0f);
    run(w, 1.0f);
    CHECK(w.mission()->photos.empty());
}

TEST_CASE("the Bulwark burns the photograph on its own nose, and lets no other stick") {
    World w = scene(0, Hull::Aegis);
    expose(w);
    hang_photo(w, w.player().position());
    tick(w);
    REQUIRE(w.mission()->photos.front().stuck > 0.0f);
    w.loadout().special_charge = 1.0f;
    PlayerInput in;
    in.special = in.special_pressed = true;
    tick(w, in);
    REQUIRE(w.specials().dome_timer > 1.0f);
    run(w, 1.0f, false);
    CHECK(w.mission()->photos.empty());
    REQUIRE(w.specials().dome_timer > 0.1f);
    hang_photo(w, w.player().position());
    tick(w);
    REQUIRE(w.mission()->photos.size() == 1);
    CHECK(w.mission()->photos.front().stuck == 0.0f);
}

// ---------------------------------------------------------------- the fans

TEST_CASE("fans come from three sides, crowd round the ship and never run into it") {
    for (const Vec2 at : {Vec2{300.0f, 750.0f}, Vec2{30.0f, 860.0f}, Vec2{570.0f, 300.0f}, Vec2{300.0f, 60.0f}, Vec2{30.0f, 60.0f}}) {
        INFO("ship at " << at.x << " " << at.y);
        World w = scene(1);
        w.player().teleport(at, World::play_bounds());
        w.spawn_formation(Formation::FanCrowd, 300.0f);
        REQUIRE(w.enemies().size() == 3);
        CHECK(std::ranges::count_if(w.enemies(), &Enemy::inbound) == 2);
        run(w, 6.0f);
        REQUIRE(w.enemies().size() == 3);
        for (int i = 0; i < 600; ++i) {
            w.mission()->photos.clear();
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

TEST_CASE("a fan throws photographs, never too many, and leaves in the end") {
    World w = scene(1);
    w.spawn_formation(Formation::FanCrowd, 300.0f);
    std::size_t most = 0;
    for (int i = 0; i < 120 * 14; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
        most = std::max(most, w.mission()->photos.size());
        for (Photo& p : w.mission()->photos) {
            p.vel = {};  // none of them gets away
        }
    }
    CHECK(most == static_cast<std::size_t>(Photo::kMost));
    run(w, 8.0f);
    CHECK(w.enemies().empty());
}

TEST_CASE("a photograph bends towards the ship at first, and is gone once it is off the screen") {
    World w = scene(1);
    w.player().teleport({500.0f, 800.0f}, World::play_bounds());
    Photo p;
    p.pos = {300.0f, 200.0f};
    p.vel = {0.0f, Photo::kSpeed};
    w.mission()->photos.push_back(p);
    run(w, 1.0f);
    CHECK(w.mission()->photos.front().vel.x > 10.0f);
    CHECK(w.mission()->photos.front().vel.length() == Catch::Approx(Photo::kSpeed));
    run(w, Photo::kBendSeconds - 1.0f);
    // From then on it goes straight, wherever the ship is.
    const Vec2 way = w.mission()->photos.front().vel;
    w.player().teleport({40.0f, 800.0f}, World::play_bounds());
    run(w, 1.0f);
    CHECK((w.mission()->photos.front().vel - way).length() < 0.5f);
    run(w, 12.0f);
    CHECK(w.mission()->photos.empty());
}

// ---------------------------------------------------------------- the presidents

TEST_CASE("a president's shots hit the other one, and nobody else") {
    World w = with_presidents();
    const float whole = w.enemies()[0].hp;
    REQUIRE(w.enemies()[0].phase < 0.0f);
    enemy_shot(w, w.enemies()[0].pos, -1);  // its own
    enemy_shot(w, w.enemies()[0].pos, 0);   // anybody's
    tick(w);
    CHECK(w.enemies()[0].hp == whole);
    enemy_shot(w, w.enemies()[0].pos, 1);
    tick(w);
    CHECK(w.enemies()[0].hp == Catch::Approx(whole - World::kPresidentHit * w.wave().difficulty.enemy_hp));
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 600.0f});
    enemy_shot(w, {300.0f, 600.0f}, 1);
    tick(w);
    CHECK(w.enemies().back().hp == w.enemies().back().max_hp);
}

TEST_CASE("the presidents turn on each other, after a warning, and it shows") {
    World w = with_presidents();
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

TEST_CASE("whatever a president fires is marked as its own, and the last one fires more") {
    // How many shots each of its volleys has, and how long the shortest wait between two of them is.
    struct Watched {
        std::vector<int> volleys;
        float wait = 100.0f;
    };
    const auto watch = [](World& w, float phase) {
        Watched seen;
        int last = -1;
        for (int i = 0; i < 120 * 12; ++i) {
            std::erase_if(w.enemies(), [](const Enemy& e) { return e.kind != EnemyKind::President; });
            w.mission()->photos.clear();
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
    World both = with_presidents();
    const float every = World::kPresidentFireSeconds * both.enemies()[0].fire_scale;
    const Watched usual = watch(both, both.enemies()[0].phase);
    CHECK(std::ranges::max(usual.volleys) == 12);
    CHECK(usual.wait == Catch::Approx(every).margin(0.02));
    World w = with_presidents();
    const float phase = w.enemies()[1].phase;
    shoot(w, w.enemies()[0].pos, 100000.0f);
    tick(w);
    const Watched alone = watch(w, phase);
    CHECK(std::ranges::max(alone.volleys) == 18);
    CHECK(alone.wait == Catch::Approx(every * 0.8f).margin(0.02));
}

TEST_CASE("the last president calls the club and stops quarrelling") {
    World w = with_presidents();
    for (int i = 0; i < 120 * 30 && w.enemies()[1].quarrel != Quarrel::Firing; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    REQUIRE(w.enemies()[1].quarrel == Quarrel::Firing);
    shoot(w, w.enemies()[0].pos, 100000.0f);
    tick(w);
    tick(w);
    CHECK(w.mission()->radio == cue_call("fan_club", Cue::OnePresident));
    const auto count = [&](EnemyKind kind) { return std::ranges::count(w.enemies(), kind, &Enemy::kind); };
    CHECK(count(EnemyKind::President) == 1);
    CHECK(count(EnemyKind::Fan) == 3);
    for (int i = 0; i < 120 * 20; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
        for (const Enemy& e : w.enemies()) {
            REQUIRE((e.kind != EnemyKind::President || e.quarrel == Quarrel::None));
        }
    }
    CHECK(count(EnemyKind::President) == 1);  // it neither leaves nor calls again
    CHECK(count(EnemyKind::Fan) == 0);
}

TEST_CASE("both presidents at once are no trouble") {
    World w = with_presidents();
    shoot(w, w.enemies()[0].pos, 100000.0f);
    shoot(w, w.enemies()[1].pos, 100000.0f);
    tick(w);
    CHECK(w.enemies().empty());
    run(w, 1.0f);
    CHECK(w.enemies().empty());
}

TEST_CASE("the last wave of Fan Club waits for the presidents") {
    World w = scene(2);
    w.start_wave(static_cast<int>(fan_club().waves.size()));
    w.set_spawning(true);
    bool seen = false;
    for (int i = 0; i < 120 * 150; ++i) {
        for (const Enemy& e : w.enemies()) {
            seen = seen || e.kind == EnemyKind::President;
            if (e.targetable() && e.kind != EnemyKind::President) {
                shoot(w, e.pos, 100000.0f);
            }
        }
        for (Enemy& e : w.enemies()) {
            if (e.kind == EnemyKind::President) {
                e.hp = e.max_hp;
            }
        }
        w.mission()->photos.clear();
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    CHECK(seen);
    CHECK(w.mission()->outcome == Outcome::Flying);
    CHECK((w.mission()->said & (1u << static_cast<unsigned>(Cue::Presidents))) != 0);
}
