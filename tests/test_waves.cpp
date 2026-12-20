#include <algorithm>
#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/demo_pilot.hpp"
#include "game/game.hpp"
#include "game/waves.hpp"
#include "game/world.hpp"

using namespace shooter;

namespace {

void run(World& w, int ticks, const PlayerInput& in = {}) {
    for (int i = 0; i < ticks; ++i) {
        w.tick(in);
    }
}

int ticks_for(float seconds) { return static_cast<int>(std::ceil(seconds * 120.0f)) + 1; }

/// A world with only a boss in it, already in place and fighting.
World boss_world(Hull hull = Hull::Lance) {
    World w(hull, 7);
    w.set_spawning(false);
    w.background().asteroids().clear();
    w.start_wave(5);
    w.spawn_boss();
    for (int guard = 0; guard < 2000 && w.boss()->state == Boss::State::Entering; ++guard) {
        w.tick({});
    }
    return w;
}

Bullet laser_at(Vec2 pos, float damage) {
    Bullet b;
    b.kind = BulletKind::Laser;
    b.radius = 3.0f;
    b.damage = damage;
    b.pos = pos;
    return b;
}

std::size_t enemy_shots(const World& w) {
    return static_cast<std::size_t>(std::ranges::count_if(w.bullets(), [](const Bullet& b) { return !b.from_player(); }));
}

int cheapest_unlocked(int wave) {
    int best = 1000;
    for (const auto& f : kFormations) {
        if (f.min_wave <= wave) {
            best = std::min(best, f.cost);
        }
    }
    return best;
}

}  // namespace

// ---------------------------------------------------------------- wave table

TEST_CASE("every fifth wave is a boss wave") {
    for (int n = 1; n <= 30; ++n) {
        CHECK(is_boss_wave(n) == (n % 5 == 0));
    }
    CHECK_FALSE(is_boss_wave(0));
    Rng rng(1);
    const WavePlan boss = make_wave(10, rng);
    CHECK(boss.boss);
    CHECK(boss.groups.empty());
}

TEST_CASE("the difficulty curve rises and levels off") {
    Difficulty prev = difficulty(1);
    CHECK(prev.enemy_hp == 1.0f);
    CHECK(prev.fire_interval == 1.0f);
    CHECK(prev.shot_speed == 1.0f);
    CHECK(prev.loop == 0);
    for (int n = 2; n <= 80; ++n) {
        const Difficulty d = difficulty(n);
        CHECK(d.budget >= prev.budget);
        CHECK(d.enemy_hp >= prev.enemy_hp);
        CHECK(d.fire_interval <= prev.fire_interval);
        CHECK(d.shot_speed >= prev.shot_speed);
        CHECK(d.group_gap <= prev.group_gap);
        CHECK(d.boss_hp >= prev.boss_hp);
        CHECK(d.enemy_hp <= 3.0f);
        CHECK(d.fire_interval >= 0.55f);
        CHECK(d.shot_speed <= 1.5f);
        CHECK(d.group_gap >= 0.9f);
        prev = d;
    }
    CHECK(difficulty(5).loop == 0);
    CHECK(difficulty(6).loop == 1);
    CHECK(difficulty(10).boss_hp > difficulty(5).boss_hp);
}

TEST_CASE("waves spend their budget on unlocked formations that fit on screen") {
    Rng rng(42);
    for (int n = 1; n <= 40; ++n) {
        if (is_boss_wave(n)) {
            continue;
        }
        const WavePlan plan = make_wave(n, rng);
        REQUIRE_FALSE(plan.groups.empty());
        CHECK(plan.groups.front().delay == 0.0f);
        int spent = 0;
        for (const auto& g : plan.groups) {
            const auto spec = std::ranges::find(kFormations, g.formation, &FormationSpec::formation);
            REQUIRE(spec != kFormations.end());
            CHECK(spec->min_wave <= n);
            spent += spec->cost;
            const float half = formation_half_width(g.formation);
            CHECK(g.x - half >= 0.0f);
            CHECK(g.x + half <= World::kWidth);
            CHECK(g.delay >= 0.0f);
        }
        const int budget = difficulty(n).budget;
        CHECK(spent <= budget);
        CHECK(budget - spent < cheapest_unlocked(n));  // nothing affordable was left unspent
    }
}

TEST_CASE("wave plans are deterministic") {
    Rng a(9);
    Rng b(9);
    for (int n = 1; n <= 12; ++n) {
        const WavePlan pa = make_wave(n, a);
        const WavePlan pb = make_wave(n, b);
        REQUIRE(pa.groups.size() == pb.groups.size());
        for (std::size_t i = 0; i < pa.groups.size(); ++i) {
            CHECK(pa.groups[i].formation == pb.groups[i].formation);
            CHECK(pa.groups[i].x == pb.groups[i].x);
            CHECK(pa.groups[i].delay == pb.groups[i].delay);
        }
    }
}

// ---------------------------------------------------------------- wave flow

TEST_CASE("a wave opens with its banner, then its formations enter") {
    World w(Hull::Lance, 3);
    REQUIRE(w.wave().number == 1);
    CHECK(w.wave().phase == World::WavePhase::Intro);
    run(w, ticks_for(World::kWaveIntroSeconds) - 5);
    CHECK(w.enemies().empty());  // nothing during the banner
    run(w, 10);
    CHECK(w.wave().phase != World::WavePhase::Intro);
    CHECK_FALSE(w.enemies().empty());
}

TEST_CASE("clearing a wave brings the next one") {
    World w(Hull::Aegis, 5);
    for (int guard = 0; guard < 120 * 120 && w.wave().number < 3; ++guard) {
        w.tick(demo_input(w));
    }
    CHECK(w.wave().number >= 3);
}

TEST_CASE("formations spawn their whole group above the screen") {
    for (const auto& f : kFormations) {
        World w(Hull::Lance, 1);
        w.set_spawning(false);
        w.spawn_formation(f.formation, World::kWidth * 0.5f);
        REQUIRE_FALSE(w.enemies().empty());
        for (const auto& e : w.enemies()) {
            CHECK(e.pos.y < 0.0f);
            CHECK(e.pos.x > 0.0f);
            CHECK(e.pos.x < World::kWidth);
        }
    }
}

TEST_CASE("later waves send tougher enemies") {
    World w(Hull::Lance, 1);
    w.set_spawning(false);
    w.start_wave(11);
    w.spawn_enemy(EnemyKind::Drone, {100.0f, 100.0f});
    CHECK(w.enemies().back().hp == Catch::Approx(enemy_spec(EnemyKind::Drone).hp * difficulty(11).enemy_hp));
    CHECK(w.enemies().back().fire_scale < 1.0f);
    CHECK(w.enemies().back().shot_speed > 1.0f);
}

TEST_CASE("a boss wave warns, then the boss descends invulnerable") {
    World w(Hull::Lance, 2);
    w.start_wave(5);
    CHECK(w.wave().phase == World::WavePhase::BossWarning);
    CHECK_FALSE(w.boss().has_value());
    run(w, ticks_for(World::kBossWarningSeconds));
    REQUIRE(w.boss().has_value());
    CHECK(w.wave().phase == World::WavePhase::Boss);
    CHECK(w.boss()->state == Boss::State::Entering);
    CHECK_FALSE(w.boss()->vulnerable());
    const float hp = w.boss()->hp;
    w.add_bullet(laser_at(w.boss()->pos, 50.0f));
    w.tick({});
    CHECK(w.boss()->hp == hp);
    CHECK(w.bullets().empty());  // the armour stops the shot
}

TEST_CASE("the start wave option begins runs at a later wave") {
    Game game({.seed = 1, .start_hull = Hull::Wisp, .auto_restart = true, .start_wave = 5});
    CHECK(game.world().wave().number == 5);
    CHECK(game.world().wave().phase == World::WavePhase::BossWarning);
}

// ---------------------------------------------------------------- boss

TEST_CASE("the boss fights in three phases with a breather between them") {
    World w = boss_world();
    REQUIRE(w.boss()->state == Boss::State::Fighting);
    CHECK(w.boss()->phase == 0);
    CHECK(w.boss()->hp == Catch::Approx(difficulty(5).boss_hp));

    for (int next = 1; next <= 2; ++next) {
        Boss& b = *w.boss();
        // Leave enemy shots on screen, then knock the boss past the next threshold.
        run(w, 240);
        REQUIRE(enemy_shots(w) > 0);
        const float to_threshold = b.hp - b.max_hp * (1.0f - static_cast<float>(next) / 3.0f);
        w.add_bullet(laser_at(b.pos, to_threshold + 1.0f));
        w.tick({});
        REQUIRE(w.boss()->state == Boss::State::Transition);
        CHECK(enemy_shots(w) == 0);  // the screen is cleared
        CHECK(w.boss()->phase == next - 1);
        // Invulnerable while it shudders.
        const float hp = w.boss()->hp;
        w.add_bullet(laser_at(w.boss()->pos, 10.0f));
        w.tick({});
        CHECK(w.boss()->hp == hp);
        run(w, ticks_for(Boss::kTransitionSeconds));
        CHECK(w.boss()->state == Boss::State::Fighting);
        CHECK(w.boss()->phase == next);
    }
}

TEST_CASE("each boss phase attacks") {
    for (int phase = 0; phase < Boss::kPhases; ++phase) {
        World w = boss_world();
        w.boss()->phase = phase;
        run(w, 600);
        CHECK(enemy_shots(w) > 0);
        if (phase == 1) {
            CHECK_FALSE(w.enemies().empty());  // launches drones from its wings
        }
    }
}

TEST_CASE("defeating the boss scores and drops rewards before the next wave") {
    World w = boss_world();
    w.set_spawning(true);
    const auto score = w.score();
    w.add_bullet(laser_at(w.boss()->pos, w.boss()->hp + 10.0f));
    w.tick({});
    // One big hit can't skip the phases: it stops at the first threshold.
    REQUIRE(w.boss()->state == Boss::State::Transition);
    for (int guard = 0; guard < 20 && w.boss() && w.boss()->state != Boss::State::Dying; ++guard) {
        run(w, ticks_for(Boss::kTransitionSeconds));
        if (w.boss()->vulnerable()) {
            w.add_bullet(laser_at(w.boss()->pos, w.boss()->hp + 10.0f));
            w.tick({});
        }
    }
    REQUIRE(w.boss()->state == Boss::State::Dying);
    run(w, ticks_for(Boss::kDyingSeconds));
    CHECK_FALSE(w.boss().has_value());
    CHECK(w.score() >= score + static_cast<std::uint64_t>(World::kBossScore));
    CHECK(w.power_ups().size() == 3);
    w.tick({});
    CHECK(w.wave().number == 6);
    CHECK(w.wave().phase == World::WavePhase::Intro);
}

TEST_CASE("a hit that crosses a threshold stops there") {
    World w = boss_world();
    const float max = w.boss()->max_hp;
    w.add_bullet(laser_at(w.boss()->pos, max * 0.9f));
    w.tick({});
    CHECK(w.boss()->state == Boss::State::Transition);
    CHECK(w.boss()->phase == 0);  // the next phase only starts after the shudder
}

TEST_CASE("damage to the boss charges the special meter") {
    World w = boss_world();
    w.add_bullet(laser_at(w.boss()->pos, 9.0f));
    w.tick({});
    CHECK(w.loadout().special_charge == Catch::Approx(9.0f * World::kChargePerDamage));
}

TEST_CASE("the Rail Lance and smart bombs hurt the boss") {
    {
        World w = boss_world(Hull::Lance);
        w.player().teleport({w.boss()->pos.x, 600.0f}, World::play_bounds());
        w.loadout().special_charge = 1.0f;
        PlayerInput hold;
        hold.special = true;
        run(w, ticks_for(World::kLanceChargeSeconds), hold);
        const float hp = w.boss()->hp;
        w.player().teleport({w.boss()->pos.x, 600.0f}, World::play_bounds());  // the boss has moved
        w.tick({});
        CHECK(w.boss()->hp == Catch::Approx(hp - World::kBeamDamage));
    }
    {
        World w = boss_world();
        const float hp = w.boss()->hp;
        PlayerInput bomb;
        bomb.bomb_pressed = true;
        w.tick(bomb);
        CHECK(w.boss()->hp == Catch::Approx(hp - World::kBombDamage));
    }
}

TEST_CASE("homing shots go after the boss") {
    World w = boss_world(Hull::Wisp);
    const Vec2 eye = w.boss()->pos + Boss::kEyeOffset;
    Bullet bolt;
    bolt.kind = BulletKind::Bolt;
    bolt.radius = 4.0f;
    bolt.damage = 1.0f;
    bolt.homing = true;
    bolt.pos = {eye.x + 150.0f, 600.0f};
    bolt.vel = {0.0f, -500.0f};
    w.add_bullet(bolt);
    run(w, 20);
    const auto it = std::ranges::find_if(w.bullets(), [](const Bullet& b) { return b.kind == BulletKind::Bolt; });
    REQUIRE(it != w.bullets().end());
    CHECK(it->vel.x < 0.0f);  // turned towards the boss
}

TEST_CASE("flying into the boss hurts the ship") {
    World w = boss_world();
    // Hold the boss in a long shudder so it doesn't shoot while spawn protection wears off.
    w.boss()->state = Boss::State::Transition;
    w.boss()->state_time = -100.0f;
    run(w, 600);
    REQUIRE(enemy_shots(w) == 0);
    REQUIRE_FALSE(w.player().invulnerable());
    const int hp = w.player().hp();
    w.player().teleport(w.boss()->pos, {0.0f, 0.0f, World::kWidth, World::kHeight});
    w.tick({});
    CHECK(w.player().hp() < hp);
}

TEST_CASE("the demo pilot can beat the first boss") {
    World w(Hull::Aegis, 3);
    w.start_wave(5);
    for (int guard = 0; guard < 120 * 150 && w.wave().number == 5; ++guard) {
        w.tick(demo_input(w));
    }
    CHECK(w.wave().number == 6);
}

TEST_CASE("runs through waves and bosses are deterministic") {
    World a(Hull::Lance, 77);
    World b(Hull::Lance, 77);
    a.start_wave(4);
    b.start_wave(4);
    for (int i = 0; i < 120 * 90; ++i) {
        a.tick(demo_input(a));
        b.tick(demo_input(b));
    }
    CHECK(a.score() == b.score());
    CHECK(a.wave().number == b.wave().number);
    CHECK(a.boss().has_value() == b.boss().has_value());
}

TEST_CASE("damage past a phase threshold doesn't charge the meter") {
    World w = boss_world();
    w.boss()->hp = w.boss()->phase_floor() + 2.0f;
    w.add_bullet(laser_at(w.boss()->pos, 10.0f));
    w.tick({});
    CHECK(w.boss()->state == Boss::State::Transition);
    CHECK(w.loadout().special_charge == Catch::Approx(2.0f * World::kChargePerDamage));
}
