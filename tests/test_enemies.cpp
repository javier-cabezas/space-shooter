// The roadmap's enemies: splitter, sower and its mines, warden, lancer.

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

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

long count_kind(const World& w, EnemyKind kind) {
    return std::ranges::count_if(w.enemies(), [&](const Enemy& e) { return e.kind == kind && !e.dead; });
}

long enemy_shots(const World& w) {
    return std::ranges::count_if(w.bullets(), [](const Bullet& b) { return !b.from_player() && !b.dead; });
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

// ---------------------------------------------------------------- sower and mines

TEST_CASE("a sower crosses the field and lays mines only while it is on screen") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Sower, {-30.0f, 200.0f});
    const float r = enemy_spec(EnemyKind::Sower).radius;
    bool laid_offscreen = false;
    long most = 0;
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
    PlayerInput bomb;
    bomb.bomb_pressed = true;
    w.tick(bomb);
    const Enemy& warden = only(w, EnemyKind::Warden);
    CHECK(warden.hp == Catch::Approx(enemy_spec(EnemyKind::Warden).hp - World::kBombDamage));
    CHECK(warden.shield == Catch::Approx(World::kWardenShieldPoints));
}

TEST_CASE("the warden screen keeps its fighters behind the shield while they hold station") {
    World w = quiet_world();
    w.spawn_formation(Formation::WardenScreen, World::kWidth * 0.5f);
    REQUIRE(count_kind(w, EnemyKind::Warden) == 1);
    REQUIRE(count_kind(w, EnemyKind::Fighter) == 2);
    for (int t = 0; t < ticks_for(8.5f); ++t) {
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
    PlayerInput special;
    special.special_pressed = true;
    special.special = true;
    w.tick(special);
    REQUIRE(w.specials().dome_timer > 0.0f);
    run(w, ticks_for(World::kLancerAimSeconds) + 2);
    REQUIRE(only(w, EnemyKind::Lancer).lance == Enemy::Lance::Firing);
    const float end = w.lancer_beam_end(only(w, EnemyKind::Lancer));
    CHECK(end == Catch::Approx(w.player().position().y - World::kDomeRadius).margin(1.0f));
    CHECK(w.player().hp() == full);
}

TEST_CASE("a lancer pair takes turns") {
    World w = quiet_world();
    w.spawn_formation(Formation::LancerPair, World::kWidth * 0.5f);
    bool both_firing = false;
    bool any_fired = false;
    for (int t = 0; t < ticks_for(10.0f); ++t) {
        w.player().make_invulnerable(1.0f);
        w.tick({});
        const auto firing = std::ranges::count_if(w.enemies(), [](const Enemy& e) {
            return e.kind == EnemyKind::Lancer && e.lance == Enemy::Lance::Firing;
        });
        both_firing = both_firing || firing == 2;
        any_fired = any_fired || firing > 0;
    }
    CHECK(any_fired);
    CHECK_FALSE(both_firing);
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
