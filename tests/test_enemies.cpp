// The roadmap's enemies: splitter, sower and its mines, warden, lancer.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <utility>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "assets/atlas_manifest.hpp"
#include "core/utf8_path.hpp"
#include "game/demo_pilot.hpp"
#include "game/world.hpp"
#include "test_paths.hpp"

using namespace shooter;

namespace {

World quiet_world(Hull hull = Hull::Lance) {
    World w(hull, 1);
    w.set_spawning(false);
    w.background().asteroids().clear();
    return w;
}

void run(World& w, int ticks, const PlayerInput& in = {}) {
    for (int i = 0; i < ticks; ++i) {
        w.tick(in);
    }
}

int ticks_for(float seconds) { return static_cast<int>(std::ceil(seconds * 120.0f)); }

/// A player shot sitting still at `pos`, so it lands on whatever is there this tick.
Bullet shot_at(Vec2 pos, float damage) {
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = pos;
    b.radius = 3.0f;
    b.damage = damage;
    return b;
}

std::ptrdiff_t count_kind(const World& w, EnemyKind kind) {
    return std::ranges::count_if(w.enemies(), [&](const Enemy& e) { return e.kind == kind && !e.dead; });
}

std::ptrdiff_t enemy_shots(const World& w) {
    return std::ranges::count_if(w.bullets(), [](const Bullet& b) { return !b.from_player() && !b.dead; });
}

PlayerInput bomb() {
    PlayerInput in;
    in.bomb_pressed = true;
    return in;
}

PlayerInput special(bool held) {
    PlayerInput in;
    in.special = held;
    return in;
}

const Enemy& only(const World& w, EnemyKind kind) {
    const auto it = std::ranges::find_if(w.enemies(), [&](const Enemy& e) { return e.kind == kind; });
    REQUIRE(it != w.enemies().end());
    return *it;
}

}  // namespace

// ---------------------------------------------------------------- splitter

TEST_CASE("a destroyed splitter breaks into two darts that fly apart and dive") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Splitter, {300.0f, 200.0f});
    w.add_bullet(shot_at({300.0f, 200.0f}, 100.0f));
    w.tick({});
    CHECK(count_kind(w, EnemyKind::Splitter) == 0);
    REQUIRE(count_kind(w, EnemyKind::Dart) == 2);
    CHECK(w.score() == static_cast<std::uint64_t>(enemy_spec(EnemyKind::Splitter).score));
    float left = 0.0f;
    float right = 0.0f;
    for (const auto& e : w.enemies()) {
        (e.vel.x < 0.0f ? left : right) += 1.0f;
        CHECK(e.hp == Catch::Approx(enemy_spec(EnemyKind::Dart).hp));
    }
    CHECK(left == 1.0f);
    CHECK(right == 1.0f);
    // Shortly after, both dive at the ship, faster than they flew out.
    run(w, ticks_for(0.6f));
    for (const auto& e : w.enemies()) {
        CHECK(e.vel.length() > 200.0f);
        CHECK(e.vel.y > 0.0f);
    }
}

TEST_CASE("a splitter that escapes leaves nothing behind") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Splitter, {300.0f, World::kHeight + 50.0f});
    run(w, ticks_for(1.0f));
    CHECK(w.enemies().empty());
    CHECK(w.score() == 0);
}

TEST_CASE("a splitter's darts keep the breather waiting when it is the last enemy to go") {
    // Wave 1 up to its breather, with an idle, invulnerable ship, until everything left of the
    // first half is on screen and a bomb can clear it.
    World w(Hull::Lance, 3);
    w.background().asteroids().clear();
    w.start_wave(1);
    auto ready = [&] {
        return w.wave().phase == World::WavePhase::Breather && !w.wave().calm &&
               std::ranges::all_of(w.enemies(), [](const Enemy& e) { return e.targetable(); });
    };
    for (int guard = 0; guard < 120 * 60 && !ready(); ++guard) {
        w.player().make_invulnerable(1.0f);
        w.tick({});
    }
    REQUIRE(ready());
    w.spawn_enemy(EnemyKind::Splitter, {300.0f, 200.0f});
    w.loadout().bombs = 1;
    w.tick(bomb());  // everything goes, the splitter last of all
    REQUIRE(count_kind(w, EnemyKind::Splitter) == 0);
    CHECK(count_kind(w, EnemyKind::Dart) == 2);
    CHECK(w.wave().phase == World::WavePhase::Breather);
    CHECK_FALSE(w.wave().calm);  // its darts are still to be dealt with
}

// ---------------------------------------------------------------- sower and mines

TEST_CASE("a sower crosses the field and lays mines only while it is on screen") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Sower, {-30.0f, 200.0f});
    const float r = enemy_spec(EnemyKind::Sower).radius;
    bool laid_offscreen = false;
    std::ptrdiff_t most = 0;
    for (int t = 0; t < ticks_for(14.0f); ++t) {
        const auto before = count_kind(w, EnemyKind::Mine);
        w.tick({});
        const auto after = count_kind(w, EnemyKind::Mine);
        if (after > before) {
            const auto it = std::ranges::find_if(w.enemies(), [](const Enemy& e) { return e.kind == EnemyKind::Sower; });
            if (it != w.enemies().end() && (it->pos.x <= r || it->pos.x >= World::kWidth - r)) {
                laid_offscreen = true;
            }
            for (const auto& m : w.enemies()) {
                if (m.kind == EnemyKind::Mine) {
                    CHECK(m.pos.x > 0.0f);
                    CHECK(m.pos.x < World::kWidth);
                }
            }
        }
        most = std::max(most, after);
    }
    CHECK_FALSE(laid_offscreen);
    CHECK(most >= 2);
    CHECK(count_kind(w, EnemyKind::Sower) == 0);  // crossed and left
}

TEST_CASE("a sower can't be shot before it comes on screen") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Sower, {-30.0f, 200.0f});
    // Close enough to overlap it, and still inside the arena so the shot lives this tick.
    w.add_bullet(shot_at({-10.0f, 200.0f}, 100.0f));
    w.tick({});
    CHECK(count_kind(w, EnemyKind::Sower) == 1);
}

TEST_CASE("a mine blinks, then bursts into a ring of shots for no score") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Mine, {300.0f, 300.0f});
    run(w, ticks_for(World::kMineFuseSeconds) - 2);
    REQUIRE(count_kind(w, EnemyKind::Mine) == 1);
    CHECK(enemy_shots(w) == 0);
    run(w, 3);
    CHECK(count_kind(w, EnemyKind::Mine) == 0);
    CHECK(enemy_shots(w) == World::kMineShots);
    CHECK(w.score() == 0);
}

TEST_CASE("a bomb on the tick a mine would burst defuses it") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Mine, {300.0f, 300.0f});
    // Find the tick it bursts on by trying the next tick on a copy.
    for (int guard = 0; guard < ticks_for(World::kMineFuseSeconds) + 10; ++guard) {
        World next = w;
        next.tick({});
        if (count_kind(next, EnemyKind::Mine) == 0) {
            break;
        }
        w.tick({});
    }
    REQUIRE(count_kind(w, EnemyKind::Mine) == 1);
    w.tick(bomb());
    CHECK(count_kind(w, EnemyKind::Mine) == 0);
    CHECK(enemy_shots(w) == 0);
}

TEST_CASE("one shot defuses a mine at any wave") {
    World w = quiet_world();
    w.start_wave(26);
    w.spawn_enemy(EnemyKind::Mine, {300.0f, 300.0f});
    w.add_bullet(shot_at({300.0f, 300.0f}, 1.0f));
    w.tick({});
    CHECK(count_kind(w, EnemyKind::Mine) == 0);
}

TEST_CASE("shooting a mine defuses it") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Mine, {300.0f, 300.0f});
    run(w, 10);
    w.add_bullet(shot_at(only(w, EnemyKind::Mine).pos, 1.0f));
    w.tick({});
    CHECK(count_kind(w, EnemyKind::Mine) == 0);
    run(w, ticks_for(World::kMineFuseSeconds));
    CHECK(enemy_shots(w) == 0);
    CHECK(w.score() == static_cast<std::uint64_t>(enemy_spec(EnemyKind::Mine).score));
}

// ---------------------------------------------------------------- warden

TEST_CASE("a warden's shield takes shots from below until it breaks") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Warden, {300.0f, 300.0f});
    const float points = World::kWardenShieldPoints * difficulty(1).enemy_hp;
    const float hp = enemy_spec(EnemyKind::Warden).hp;
    REQUIRE(only(w, EnemyKind::Warden).shield == Catch::Approx(points));
    const int hits = static_cast<int>(points);
    for (int i = 0; i < hits - 1; ++i) {
        w.add_bullet(shot_at(only(w, EnemyKind::Warden).pos + Vec2{0.0f, 45.0f}, 1.0f));
        w.tick({});
    }
    CHECK(only(w, EnemyKind::Warden).shield == Catch::Approx(1.0f));
    CHECK(only(w, EnemyKind::Warden).shield_flash > 0.0f);
    CHECK(only(w, EnemyKind::Warden).hp == Catch::Approx(hp));
    w.add_bullet(shot_at(only(w, EnemyKind::Warden).pos + Vec2{0.0f, 45.0f}, 1.0f));
    w.tick({});
    CHECK(only(w, EnemyKind::Warden).shield == 0.0f);
    // Broken: the same shot now passes, and a shot at the hull lands.
    CHECK_FALSE(World::shield_covers(only(w, EnemyKind::Warden), only(w, EnemyKind::Warden).pos + Vec2{0.0f, 45.0f}));
    w.add_bullet(shot_at(only(w, EnemyKind::Warden).pos, 1.0f));
    w.tick({});
    CHECK(only(w, EnemyKind::Warden).hp == Catch::Approx(hp - 1.0f));
}

TEST_CASE("the shield covers what is behind the warden, but not its back or flanks") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Warden, {300.0f, 300.0f});
    const Enemy& warden = only(w, EnemyKind::Warden);
    const float r = World::kWardenShieldRadius;
    CHECK(World::shield_covers(warden, warden.pos + Vec2{0.0f, r - 1.0f}));
    CHECK(World::shield_covers(warden, warden.pos + Vec2{r * 0.8f, r * 0.45f}));  // 60 degrees off
    CHECK_FALSE(World::shield_covers(warden, warden.pos + Vec2{0.0f, r + 1.0f}));     // past the arc
    CHECK_FALSE(World::shield_covers(warden, warden.pos + Vec2{r * 0.95f, r * 0.2f}));  // the flank
    CHECK_FALSE(World::shield_covers(warden, warden.pos + Vec2{0.0f, -20.0f}));       // its back

    // A shot from behind hits the hull and leaves the shield alone.
    const float shield = warden.shield;
    w.add_bullet(shot_at(warden.pos + Vec2{0.0f, -20.0f}, 1.0f));
    w.tick({});
    CHECK(only(w, EnemyKind::Warden).shield == shield);
    CHECK(only(w, EnemyKind::Warden).hp == Catch::Approx(enemy_spec(EnemyKind::Warden).hp - 1.0f));
}

TEST_CASE("bombs ignore the warden's shield") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Warden, {300.0f, 300.0f});
    REQUIRE(w.loadout().bombs > 0);
    w.tick(bomb());
    const Enemy& warden = only(w, EnemyKind::Warden);
    CHECK(warden.hp == Catch::Approx(enemy_spec(EnemyKind::Warden).hp - World::kBombDamage));
    CHECK(warden.shield == Catch::Approx(World::kWardenShieldPoints));
}

TEST_CASE("the Rail Lance goes straight through the warden's shield") {
    World w = quiet_world(Hull::Lance);
    const Vec2 p = w.player().position();
    w.loadout().special_charge = 1.0f;
    run(w, ticks_for(World::kLanceChargeSeconds) + 2, special(true));
    // Placed after charging, so it hasn't strafed out of the column.
    w.spawn_enemy(EnemyKind::Warden, {p.x, 300.0f});
    REQUIRE(World::kBeamDamage >= enemy_spec(EnemyKind::Warden).hp);
    w.tick(special(false));
    REQUIRE(w.specials().beam_timer > 0.0f);
    CHECK(count_kind(w, EnemyKind::Warden) == 0);
}

TEST_CASE("the warden screen keeps its fighters behind the shield while they hold station") {
    const float half = formation_half_width(Formation::WardenScreen);
    for (const float x : {half + 20.0f, World::kWidth * 0.5f, World::kWidth - half - 20.0f}) {
        INFO("x " << x);
        World w = quiet_world();
        w.spawn_formation(Formation::WardenScreen, x);
        REQUIRE(count_kind(w, EnemyKind::Warden) == 1);
        REQUIRE(count_kind(w, EnemyKind::Fighter) == 2);
        for (int t = 0; t < ticks_for(8.5f); ++t) {
            w.player().make_invulnerable(1.0f);
            w.tick({});
            const Enemy& warden = only(w, EnemyKind::Warden);
            for (const auto& e : w.enemies()) {
                if (e.kind == EnemyKind::Fighter) {
                    INFO("tick " << t);
                    CHECK(e.pos.y < warden.pos.y);  // above it, behind the shield
                    CHECK(std::abs(std::abs(e.pos.x - warden.pos.x) - World::kWardenEscortOffset) < 0.01f);
                }
            }
        }
    }
}

TEST_CASE("a shot from below at a screened fighter stops on the shield") {
    World w = quiet_world();
    w.spawn_formation(Formation::WardenScreen, World::kWidth * 0.5f);
    run(w, ticks_for(5.0f));  // all three at their stations
    const Enemy& warden = only(w, EnemyKind::Warden);
    REQUIRE(warden.pos.y == Catch::Approx(warden.target_y));
    const Enemy& fighter = only(w, EnemyKind::Fighter);
    const float fighter_hp = fighter.hp;
    const float shield = warden.shield;
    Bullet b = shot_at({fighter.pos.x, warden.pos.y + 90.0f}, 1.0f);
    b.vel = {0.0f, -600.0f};
    w.add_bullet(b);
    run(w, 30);
    CHECK(only(w, EnemyKind::Fighter).hp == fighter_hp);
    CHECK(only(w, EnemyKind::Warden).shield == Catch::Approx(shield - 1.0f));
}

TEST_CASE("a warden's shield can't be hit before it is on screen") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Warden, {300.0f, -40.0f});
    const Enemy& warden = only(w, EnemyKind::Warden);
    CHECK_FALSE(World::shield_covers(warden, warden.pos + Vec2{0.0f, 50.0f}));
}

// ---------------------------------------------------------------- lancer

namespace {

/// A lancer parked over the ship, and how many ticks it took to start aiming.
int park_lancer(World& w) {
    w.spawn_enemy(EnemyKind::Lancer, {w.player().position().x, -40.0f});
    int t = 0;
    for (; t < ticks_for(10.0f) && only(w, EnemyKind::Lancer).lance != Enemy::Lance::Aiming; ++t) {
        w.tick({});
    }
    return t;
}

}  // namespace

TEST_CASE("a lancer parks, aims, then fires down the column") {
    World w = quiet_world(Hull::Aegis);
    const int full = w.player().hp();
    const int to_aim = park_lancer(w);
    REQUIRE(only(w, EnemyKind::Lancer).lance == Enemy::Lance::Aiming);
    const Enemy& lancer = only(w, EnemyKind::Lancer);
    CHECK(lancer.pos.y == Catch::Approx(lancer.target_y));
    CHECK(to_aim > ticks_for(World::kLancerTrackSeconds));
    CHECK(w.player().hp() == full);  // the aiming line is only a warning

    run(w, ticks_for(World::kLancerAimSeconds) + 2);
    CHECK(only(w, EnemyKind::Lancer).lance == Enemy::Lance::Firing);
    CHECK(w.player().hp() == full - 1);
    CHECK(w.lancer_beam_end(only(w, EnemyKind::Lancer)) == World::kHeight);

    run(w, ticks_for(World::kLancerBeamSeconds));
    CHECK(only(w, EnemyKind::Lancer).lance == Enemy::Lance::Tracking);
}

TEST_CASE("stepping out of the aiming line dodges the beam") {
    World w = quiet_world(Hull::Aegis);
    const int full = w.player().hp();
    park_lancer(w);
    const float x = only(w, EnemyKind::Lancer).pos.x;
    // The lancer holds its aim, so a short sidestep is enough.
    w.player().teleport({x + World::kLancerBeamHalfWidth + w.player().spec().hitbox_radius + 2.0f,
                         w.player().position().y},
                        World::play_bounds());
    run(w, ticks_for(World::kLancerAimSeconds) + 2);
    REQUIRE(only(w, EnemyKind::Lancer).lance == Enemy::Lance::Firing);
    CHECK(only(w, EnemyKind::Lancer).pos.x == x);
    run(w, ticks_for(World::kLancerBeamSeconds));
    CHECK(w.player().hp() == full);
}

TEST_CASE("a lancer drifts towards the ship's x while it tracks") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Lancer, {300.0f, -40.0f});
    w.player().teleport({420.0f, w.player().position().y}, World::play_bounds());
    run(w, ticks_for(3.0f));
    const Enemy& lancer = only(w, EnemyKind::Lancer);
    CHECK(lancer.pos.x > 300.0f);
    CHECK(lancer.pos.x <= 300.0f + World::kLancerRange);
}

TEST_CASE("the Bulwark dome stops a lancer's beam") {
    World w = quiet_world(Hull::Aegis);
    const int full = w.player().hp();
    park_lancer(w);
    w.loadout().special_charge = 1.0f;
    PlayerInput special_press;
    special_press.special_pressed = true;
    special_press.special = true;
    w.tick(special_press);
    REQUIRE(w.specials().dome_timer > 0.0f);
    run(w, ticks_for(World::kLancerAimSeconds) + 2);
    REQUIRE(only(w, EnemyKind::Lancer).lance == Enemy::Lance::Firing);
    const float end = w.lancer_beam_end(only(w, EnemyKind::Lancer));
    CHECK(end == Catch::Approx(w.player().position().y - World::kDomeRadius).margin(1.0f));
    CHECK(w.player().hp() == full);
}

TEST_CASE("a lancer pair takes turns at every difficulty") {
    for (const int wave : {1, 11, 14, 29}) {
        for (std::uint64_t seed = 1; seed <= 8; ++seed) {
            INFO("wave " << wave << ", seed " << seed);
            World w(Hull::Lance, seed);
            w.set_spawning(false);
            w.background().asteroids().clear();
            w.start_wave(wave);
            w.spawn_formation(Formation::LancerPair, World::kWidth * 0.5f);
            REQUIRE(w.enemies().size() == 2);
            // One station for both, and the second half a cycle behind.
            const Enemy& a = w.enemies()[0];
            const Enemy& b = w.enemies()[1];
            CHECK(a.target_y == b.target_y);
            CHECK(b.fire_timer - a.fire_timer == Catch::Approx(0.5f * World::lancer_cycle(b)));
            bool both_firing = false;
            int shots = 0;
            for (int t = 0; t < ticks_for(World::kLancerLeaveSeconds); ++t) {
                w.player().make_invulnerable(1.0f);
                const auto before = std::ranges::count_if(w.enemies(), [](const Enemy& e) {
                    return e.kind == EnemyKind::Lancer && e.lance == Enemy::Lance::Firing;
                });
                w.tick({});
                const auto firing = std::ranges::count_if(w.enemies(), [](const Enemy& e) {
                    return e.kind == EnemyKind::Lancer && e.lance == Enemy::Lance::Firing;
                });
                both_firing = both_firing || firing == 2;
                shots += firing > before ? 1 : 0;
            }
            CHECK(shots >= 4);
            CHECK_FALSE(both_firing);
        }
    }
}

TEST_CASE("the Bulwark dome stops a beam off centre, and one right under the muzzle") {
    World w = quiet_world(Hull::Aegis);
    park_lancer(w);
    w.loadout().special_charge = 1.0f;
    PlayerInput special_press;
    special_press.special_pressed = true;
    special_press.special = true;
    w.tick(special_press);
    REQUIRE(w.specials().dome_timer > 0.0f);
    const Enemy& lancer = only(w, EnemyKind::Lancer);
    const float y = w.player().position().y;
    w.player().teleport({lancer.pos.x + 30.0f, y}, World::play_bounds());
    const float dy = std::sqrt(World::kDomeRadius * World::kDomeRadius - 30.0f * 30.0f);
    CHECK(w.lancer_beam_end(lancer) == Catch::Approx(y - dy));
    // So close the dome reaches above the muzzle: the beam ends at the muzzle.
    w.player().teleport({lancer.pos.x, lancer.pos.y + 40.0f}, World::play_bounds());
    REQUIRE(w.player().position().y == Catch::Approx(lancer.pos.y + 40.0f));
    CHECK(w.lancer_beam_end(lancer) == Catch::Approx(lancer.pos.y + World::kLancerMuzzle));
}

TEST_CASE("the demo pilot gets out of a lancer's line") {
    World w = quiet_world(Hull::Aegis);
    const int full = w.player().hp();
    park_lancer(w);
    for (int t = 0; t < ticks_for(World::kLancerAimSeconds + World::kLancerBeamSeconds) + 4; ++t) {
        w.tick(demo_input(w));
    }
    CHECK(w.player().hp() == full);
}

TEST_CASE("the demo pilot gets out of a lancer's line by the wall") {
    World w = quiet_world(Hull::Aegis);
    const int full = w.player().hp();
    w.player().teleport({40.0f, w.player().position().y}, World::play_bounds());
    park_lancer(w);
    for (int t = 0; t < ticks_for(World::kLancerAimSeconds + World::kLancerBeamSeconds) + 4; ++t) {
        w.tick(demo_input(w));
    }
    CHECK(w.player().position().x > only(w, EnemyKind::Lancer).pos.x);
    CHECK(w.player().hp() == full);
}

TEST_CASE("the demo pilot's beam escape avoids every column and the walls") {
    const std::array<float, 2> two{300.0f, 360.0f};
    // Right of 300 runs into 360's column; past 360 is further than left of 300.
    REQUIRE(beam_escape(two, 310.0f, 40.0f).has_value());
    CHECK(*beam_escape(two, 310.0f, 40.0f) == Catch::Approx(259.0f));
    CHECK_FALSE(beam_escape(two, 200.0f, 40.0f).has_value());  // already clear
    const std::array<float, 1> wall{30.0f};
    CHECK(*beam_escape(wall, 35.0f, 40.0f) == Catch::Approx(71.0f));  // no room on the left
}

TEST_CASE("the demo pilot bombs on its last hull point under a firing beam") {
    World w = quiet_world(Hull::Lance);
    // Down to one hull point first, and wait out the grace after each hit.
    while (w.player().hp() > 1) {
        Bullet b;
        b.kind = BulletKind::EnemyOrb;
        b.radius = 5.0f;
        b.pos = w.player().position();
        w.add_bullet(b);
        w.tick({});
        for (int guard = 0; guard < 120 * 5 && w.player().invulnerable(); ++guard) {
            w.tick({});
        }
    }
    REQUIRE(w.player().alive());
    park_lancer(w);
    // The beam comes on one tick and hurts from the next: ask the pilot in between.
    for (int guard = 0; guard < ticks_for(World::kLancerAimSeconds) + 5 &&
                        only(w, EnemyKind::Lancer).lance != Enemy::Lance::Firing;
         ++guard) {
        w.tick({});
    }
    REQUIRE(only(w, EnemyKind::Lancer).lance == Enemy::Lance::Firing);
    REQUIRE(w.player().hp() == 1);
    REQUIRE_FALSE(w.player().invulnerable());
    CHECK(demo_input(w).bomb);
}

TEST_CASE("the demo pilot gets through waves 11 to 14, the same way every time") {
    auto fly = [] {
        World w(Hull::Lance, 5, 11);
        for (int t = 0; t < 120 * 240 && w.wave().number < 15; ++t) {
            w.player().make_invulnerable(1.0f);
            w.tick(demo_input(w));
        }
        return std::pair{w.wave().number, w.score()};
    };
    const auto first = fly();
    CHECK(first.first == 15);
    CHECK(fly() == first);
}

TEST_CASE("lancers and wardens leave after a while") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Lancer, {200.0f, -40.0f});
    w.spawn_enemy(EnemyKind::Warden, {400.0f, -40.0f});
    for (int t = 0; t < ticks_for(World::kClearTimeout) && !w.enemies().empty(); ++t) {
        w.player().make_invulnerable(1.0f);
        w.tick({});
    }
    CHECK(w.enemies().empty());
}

// ---------------------------------------------------------------- art

TEST_CASE("every enemy and its effects are in the baked atlas") {
    std::ifstream in(path_from_utf8(test::kSourceDir) / "assets" / "baked" / "atlas.txt");
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    const auto atlas = parse_atlas_manifest(text.str());
    REQUIRE(atlas);
    for (const auto& spec : kEnemySpecs) {
        INFO(spec.sprite);
        CHECK(atlas->find(spec.sprite) != nullptr);
    }
    CHECK(atlas->find("fx_shield") != nullptr);
    CHECK(atlas->find("fx_beam") != nullptr);
}
