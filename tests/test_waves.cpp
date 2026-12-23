#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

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

/// Shoots what can be hurt, far harder than it can take, until the boss's phase is over.
void finish_phase(World& w) {
    for (int guard = 0; guard < 4 && w.boss()->vulnerable(); ++guard) {
        w.add_bullet(laser_at(*w.boss()->weak_point({}), 1e6f));
        w.tick({});
    }
}

/// Starts the boss off in `phase`.
void set_phase(World& w, int phase) {
    w.boss()->phase = phase;
    w.boss()->step = 0;
    w.boss()->hp = w.boss()->max_hp * static_cast<float>(Boss::kPhases - phase) / static_cast<float>(Boss::kPhases);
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
        CHECK(d.enemy_hp <= 4.0f);
        CHECK(d.fire_interval >= 0.5f);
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
            CHECK(pa.groups[i].breather == pb.groups[i].breather);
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

TEST_CASE("formations spawn their whole group off screen") {
    for (const auto& f : kFormations) {
        World w(Hull::Lance, 1);
        w.set_spawning(false);
        w.spawn_formation(f.formation, World::kWidth * 0.5f);
        REQUIRE_FALSE(w.enemies().empty());
        // formation_half_width covers every member, plus the weave for drones.
        const float half = formation_half_width(f.formation);
        for (const auto& e : w.enemies()) {
            if (e.kind == EnemyKind::Sower || f.formation == Formation::DroneCross ||
                f.formation == Formation::DartAmbush || f.formation == Formation::FighterFlank) {
                // These come in from the sides, clear of the HUD; only the ambush from low down.
                CHECK((e.pos.x + e.spec().radius < 0.0f || e.pos.x - e.spec().radius > World::kWidth));
                CHECK(e.pos.y > 100.0f);
                CHECK((e.pos.y < World::kHeight * 0.5f) == (f.formation != Formation::DartAmbush));
                continue;
            }
            CHECK(e.pos.y < 0.0f);
            CHECK(e.pos.x > 0.0f);
            CHECK(e.pos.x < World::kWidth);
            const float weave = e.kind == EnemyKind::Drone ? 46.0f : 0.0f;
            CHECK(std::abs(e.pos.x - World::kWidth * 0.5f) + e.spec().radius + weave <= half + 1e-3f);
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

    // Shots pass through its prow while its centre is still above the screen...
    for (int guard = 0; guard < 2000 && w.boss()->pos.y < -40.0f; ++guard) {
        w.tick({});
    }
    REQUIRE_FALSE(w.boss()->targetable());
    Bullet up = laser_at({w.boss()->pos.x, 5.0f}, 50.0f);
    up.vel = {0.0f, -760.0f};
    REQUIRE(w.boss()->overlaps(up.pos, up.radius));
    const auto sparks_before = w.sparks().size();
    w.add_bullet(up);
    w.tick({});
    CHECK(std::ranges::any_of(w.bullets(), [](const Bullet& b) { return b.from_player(); }));  // not stopped
    CHECK(w.sparks().size() == sparks_before);
    // ...and bounce off its armour once it is in view but still arriving.
    for (int guard = 0; guard < 2000 && w.boss()->pos.y < 60.0f; ++guard) {
        w.tick({});
    }
    REQUIRE(w.boss()->state == Boss::State::Entering);
    REQUIRE(w.bullets().empty());  // the first shot has left the screen
    const float hp = w.boss()->hp;
    const auto sparks = w.sparks().size();
    w.add_bullet(laser_at(w.boss()->pos + Vec2{0.0f, 30.0f}, 50.0f));
    w.tick({});
    CHECK(w.boss()->hp == hp);
    CHECK(w.bullets().empty());
    CHECK(w.sparks().size() > sparks);

    // The warning can't bring in a second boss once it's spent.
    run(w, ticks_for(World::kBossWarningSeconds));
    CHECK(w.boss()->pos.y > 60.0f);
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
        // Leave enemy shots on screen, then knock the boss past the next threshold.
        run(w, 240);
        REQUIRE(enemy_shots(w) > 0);
        finish_phase(w);
        CHECK(w.boss()->hp == Catch::Approx(w.boss()->max_hp * (1.0f - static_cast<float>(next) / 3.0f)));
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
        set_phase(w, phase);
        run(w, 600);
        CHECK(enemy_shots(w) > 0);
        if (phase == 1) {
            CHECK_FALSE(w.enemies().empty());  // launches drones from its wings
        }
    }
}

TEST_CASE("defeating the boss scores and drops rewards before the next wave") {
    const auto challenge = GENERATE(Challenge::Normal, Challenge::SuperEasy);
    World w = boss_world();
    w.set_challenge(challenge);
    w.set_spawning(true);
    REQUIRE(w.wave().phase == World::WavePhase::Boss);
    const auto score = w.score();
    // However hard it is hit, each phase has to be finished in turn.
    std::size_t earlier = 0;
    for (int hit = 0; hit < 3; ++hit) {
        REQUIRE(w.boss()->vulnerable());
        CHECK(w.boss()->phase == hit);
        finish_phase(w);
        if (hit < 2) {
            REQUIRE(w.boss()->state == Boss::State::Transition);
            run(w, ticks_for(Boss::kTransitionSeconds));
        }
    }
    REQUIRE(w.boss()->state == Boss::State::Dying);
    CHECK(w.boss()->max_hp == Catch::Approx(difficulty(5).boss_hp));  // still the same boss
    earlier = w.power_ups().size();
    CHECK(earlier == 2);  // one as each phase ended
    run(w, ticks_for(Boss::kDyingSeconds));
    CHECK_FALSE(w.boss().has_value());
    CHECK(w.score() >= score + static_cast<std::uint64_t>(World::kBossScore));
    // A weapon level and repairs; Super easy adds a third.
    CHECK(w.power_ups().size() - earlier == (challenge == Challenge::SuperEasy ? 3U : 2U));
    CHECK(std::ranges::count(w.power_ups(), PowerUpKind::Weapon, &PowerUp::kind) >= 1);
    CHECK(std::ranges::count(w.power_ups(), PowerUpKind::Heal, &PowerUp::kind) >= 1);
    w.tick({});
    CHECK(w.wave().number == 6);
    CHECK(w.wave().phase == World::WavePhase::Intro);
    CHECK(w.wave().boss_defeated);
}

TEST_CASE("jumping to the wave after a boss isn't a victory") {
    World w(Hull::Lance, 1, 6);
    CHECK(w.wave().number == 6);
    CHECK_FALSE(w.wave().boss_defeated);
}

TEST_CASE("the second boss is tougher and worth more") {
    World w(Hull::Lance, 7);
    w.set_spawning(false);
    w.start_wave(10);
    w.spawn_boss();
    const Boss& b = *w.boss();
    CHECK(b.loop == 1);
    CHECK(b.max_hp > difficulty(5).boss_hp);
    CHECK(b.fire_scale < 1.0f);
    CHECK(b.shot_speed > 1.0f);
    for (int guard = 0; guard < 2000 && w.boss()->state == Boss::State::Entering; ++guard) {
        w.tick({});
    }
    const auto score = w.score();
    for (int hit = 0; hit < 3; ++hit) {
        finish_phase(w);
        run(w, ticks_for(Boss::kTransitionSeconds));
    }
    run(w, ticks_for(Boss::kDyingSeconds));
    CHECK_FALSE(w.boss().has_value());
    CHECK(w.score() >= score + 2 * static_cast<std::uint64_t>(World::kBossScore));
}

TEST_CASE("a boss destroyed after game over gives nothing") {
    World w = boss_world();
    w.set_auto_restart(false);
    w.set_spawning(true);
    for (int hit = 0; hit < 2; ++hit) {
        finish_phase(w);
        run(w, ticks_for(Boss::kTransitionSeconds));
    }
    // Lose every life, then land the final blow with a shot already in flight.
    for (int guard = 0; guard < 20000 && !w.game_over(); ++guard) {
        if (w.player().alive() && !w.player().invulnerable()) {
            Bullet orb;
            orb.kind = BulletKind::EnemyOrb;
            orb.radius = 5.0f;
            orb.pos = w.player().position();
            w.add_bullet(orb);
        }
        w.tick({});
    }
    REQUIRE(w.game_over());
    REQUIRE(w.boss().has_value());
    const auto score = w.score();
    REQUIRE(w.boss()->vulnerable());
    finish_phase(w);
    run(w, ticks_for(Boss::kDyingSeconds) + 2);
    REQUIRE_FALSE(w.boss().has_value());
    CHECK(w.score() == score);
    CHECK(w.power_ups().empty());
    CHECK(w.wave().number == 5);
}

TEST_CASE("a wave ends after the timeout even with stragglers left") {
    World w(Hull::Lance, 3);
    for (int guard = 0; guard < 120 * 60 && w.wave().phase != World::WavePhase::Clearing; ++guard) {
        w.tick({});
    }
    REQUIRE(w.wave().phase == World::WavePhase::Clearing);
    w.spawn_enemy(EnemyKind::Tank, {240.0f, -3000.0f});  // far above: alive the whole time, never in reach
    int ticks = 0;
    while (w.wave().number == 1 && ticks < 120 * 40) {
        w.tick({});
        ++ticks;
    }
    CHECK(w.wave().number == 2);
    CHECK(static_cast<float>(ticks) / 120.0f == Catch::Approx(World::kClearTimeout).margin(0.05));
}

TEST_CASE("wave four leads into the boss warning") {
    World w(Hull::Aegis, 8, 4);
    for (int guard = 0; guard < 120 * 120 && w.wave().number == 4; ++guard) {
        w.tick(demo_input(w));
    }
    CHECK(w.wave().number == 5);
    CHECK(w.wave().phase == World::WavePhase::BossWarning);
    CHECK_FALSE(w.boss().has_value());
}

TEST_CASE("boss escorts give no score or drops and go down with the boss") {
    World w = boss_world();
    w.boss()->phase = 1;
    for (int guard = 0; guard < 2000 && w.enemies().empty(); ++guard) {
        w.tick({});
    }
    REQUIRE_FALSE(w.enemies().empty());
    CHECK(w.enemies().front().minion);
    const auto score = w.score();
    const auto before = w.enemies().size();
    const Vec2 at = w.enemies().front().pos;
    w.add_bullet(laser_at(at, 100.0f));
    w.tick({});
    REQUIRE(w.enemies().size() == before - 1);
    CHECK(w.score() == score);
    CHECK(w.power_ups().empty());
    // The rest are destroyed with the boss.
    for (int guard = 0; guard < 2000 && w.enemies().empty(); ++guard) {
        w.tick({});
    }
    REQUIRE_FALSE(w.enemies().empty());
    w.boss()->hp = 1.0f;
    w.boss()->phase = 2;
    w.add_bullet(laser_at(w.boss()->pos, 10.0f));
    w.tick({});
    run(w, ticks_for(Boss::kDyingSeconds));
    CHECK_FALSE(w.boss().has_value());
    CHECK(std::ranges::none_of(w.enemies(), [](const Enemy& e) { return e.minion; }));
}

TEST_CASE("a restarted run begins at the start wave again") {
    Game game({.seed = 2, .start_hull = Hull::Lance, .auto_restart = true, .start_wave = 5});
    World& w = game.world();
    w.set_spawning(false);
    for (int guard = 0; guard < 40000; ++guard) {
        if (w.player().alive() && !w.player().invulnerable()) {
            Bullet orb;
            orb.kind = BulletKind::EnemyOrb;
            orb.radius = 5.0f;
            orb.pos = w.player().position();
            w.add_bullet(orb);
        }
        game.tick({});
        if (w.game_over()) {
            break;
        }
    }
    REQUIRE(w.game_over());
    run(w, ticks_for(World::kGameOverDelay) + 2);  // auto restart
    CHECK(w.wave().number == 5);
    CHECK(w.lives() == World::kStartLives);
}

TEST_CASE("a hit that crosses a threshold stops there") {
    World w = boss_world();
    set_phase(w, 1);
    w.add_bullet(laser_at(w.boss()->pos, 1e6f));
    w.tick({});
    CHECK(w.boss()->state == Boss::State::Transition);
    CHECK(w.boss()->hp == Catch::Approx(w.boss()->max_hp / 3.0f));
    CHECK(w.boss()->phase == 1);  // the next phase only starts after the shudder
}

TEST_CASE("damage to the boss charges the special meter") {
    World w = boss_world();
    w.add_bullet(laser_at(w.boss()->gun_pos(0), 9.0f));
    w.tick({});
    CHECK(w.loadout().special_charge == Catch::Approx(9.0f * World::kChargePerDamage));
}

TEST_CASE("the Rail Lance and bombs do nothing to an invulnerable boss") {
    World w = boss_world(Hull::Lance);
    w.boss()->state = Boss::State::Transition;
    w.boss()->state_time = -100.0f;  // hold the shudder
    const float hp = w.boss()->hp;
    w.loadout().special_charge = 1.0f;
    w.player().teleport({w.boss()->pos.x, 600.0f}, World::play_bounds());
    PlayerInput hold;
    hold.special = true;
    run(w, ticks_for(World::kLanceChargeSeconds), hold);
    w.tick({});
    REQUIRE(w.specials().beam_timer > 0.0f);
    PlayerInput bomb;
    bomb.bomb_pressed = true;
    w.tick(bomb);
    REQUIRE(w.bomb_flash() > 0.0f);
    CHECK(w.boss()->hp == hp);
}

TEST_CASE("homing shots ignore an invulnerable boss") {
    World w = boss_world(Hull::Wisp);
    w.boss()->state = Boss::State::Transition;
    w.boss()->state_time = -100.0f;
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
    CHECK(it->vel.x == 0.0f);  // flies straight
}

TEST_CASE("the Rail Lance hits the boss's wings") {
    World w = boss_world(Hull::Lance);
    set_phase(w, 1);
    w.loadout().special_charge = 1.0f;
    PlayerInput hold;
    hold.special = true;
    run(w, ticks_for(World::kLanceChargeSeconds), hold);
    const float hp = w.boss()->hp;
    // Right under the port wing, outside the hull's centre.
    w.player().teleport({w.boss()->pos.x - 90.0f, 600.0f}, World::play_bounds());
    w.tick({});
    CHECK(w.boss()->hp == Catch::Approx(hp - World::kBeamDamage));
}

TEST_CASE("the Rail Lance and smart bombs hurt the boss") {
    {
        World w = boss_world(Hull::Lance);
        set_phase(w, 1);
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
        World w = boss_world();  // in its first phase the two guns share the bomb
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

TEST_CASE("ramming a fighting boss doesn't hurt it; a dying one is harmless") {
    World w = boss_world();
    w.boss()->state = Boss::State::Transition;
    w.boss()->state_time = -100.0f;
    run(w, 600);  // spawn protection wears off without boss fire
    w.boss()->state = Boss::State::Fighting;
    w.boss()->state_time = 0.0f;
    const float boss_hp = w.boss()->hp;
    const int player_hp = w.player().hp();
    w.player().teleport(w.boss()->pos + Vec2{0.0f, 40.0f}, {0.0f, 0.0f, World::kWidth, World::kHeight});
    w.tick({});
    CHECK(w.player().hp() < player_hp);  // the ram happened
    CHECK(w.boss()->hp == boss_hp);

    World d = boss_world();
    d.boss()->state = Boss::State::Transition;
    d.boss()->state_time = -100.0f;
    run(d, 600);
    d.boss()->state = Boss::State::Dying;
    d.boss()->state_time = -100.0f;  // keep it breaking up
    const int hp = d.player().hp();
    d.player().teleport(d.boss()->pos, {0.0f, 0.0f, World::kWidth, World::kHeight});
    d.tick({});
    CHECK(d.player().hp() == hp);
}

TEST_CASE("formations stay on screen as they weave") {
    for (const auto& f : kFormations) {
        for (const float edge : {0.0f, 1.0f}) {
            World w(Hull::Lance, 1);
            w.set_spawning(false);
            const float half = formation_half_width(f.formation);
            const float x = edge == 0.0f ? half + 20.0f : World::kWidth - half - 20.0f;  // the plan's extremes
            w.spawn_formation(f.formation, x);
            for (int i = 0; i < 600; ++i) {
                w.tick({});
                for (const auto& e : w.enemies()) {
                    if (e.kind == EnemyKind::Drone && e.vel.x == 0.0f && e.pos.y > 0.0f) {  // a crossing one goes from edge to edge
                        CHECK(e.pos.x >= e.spec().radius);
                        CHECK(e.pos.x <= World::kWidth - e.spec().radius);
                    }
                }
            }
        }
    }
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
    set_phase(w, 1);
    w.boss()->hp = w.boss()->phase_floor() + 2.0f;
    w.add_bullet(laser_at(w.boss()->pos, 10.0f));
    w.tick({});
    CHECK(w.boss()->state == Boss::State::Transition);
    CHECK(w.loadout().special_charge == Catch::Approx(2.0f * World::kChargePerDamage));
}

TEST_CASE("the boss stays on screen and clear of its health bar in every phase") {
    // The boss bar's bottom edge, 84 UI units down, in game units (the UI is scaled to the field).
    constexpr float kBarBottom = 84.0f * std::min(World::kWidth / 480.0f, World::kHeight / 720.0f);
    constexpr float kHullTop = 72.0f;  // from the boss's centre to the top of its sprite, glow included
    for (int phase = 0; phase < Boss::kPhases; ++phase) {
        for (const float player_x : {40.0f, World::kWidth - 40.0f}) {  // phase 3 shadows the player
            INFO("phase " << phase << ", player at " << player_x);
            World w = boss_world();
            set_phase(w, phase);
            w.boss()->state = Boss::State::Fighting;
            w.boss()->state_time = 0.0f;
            w.boss()->fight_time = 0.0f;
            w.player().teleport({player_x, World::kHeight - 100.0f}, World::play_bounds());
            float min_x = World::kWidth;
            float max_x = 0.0f;
            float min_y = World::kHeight;
            for (int i = 0; i < 120 * 30; ++i) {
                w.player().make_invulnerable(1.0f);
                w.tick({});
                min_x = std::min(min_x, w.boss()->pos.x);
                max_x = std::max(max_x, w.boss()->pos.x);
                min_y = std::min(min_y, w.boss()->pos.y);
            }
            CHECK(min_x >= Boss::kHalfWidth);
            CHECK(max_x <= World::kWidth - Boss::kHalfWidth);
            CHECK(min_y - kHullTop > kBarBottom);
        }
    }
}

TEST_CASE("an unshot tank pair crosses, firing, before the wave times out") {
    World w(Hull::Aegis, 1);
    w.set_spawning(false);
    w.background().asteroids().clear();
    w.start_wave(9);  // where tank pairs first come
    w.spawn_formation(Formation::TankPair, World::kWidth * 0.5f);
    int ticks = 0;
    bool fired_late = false;  // still firing past the old 30 s cutoff, while on screen
    for (; ticks < 120 * 60 && !w.enemies().empty(); ++ticks) {
        w.player().make_invulnerable(1.0f);
        const std::size_t before = enemy_shots(w);
        w.tick({});
        fired_late = fired_late || (ticks >= 120 * 30 && enemy_shots(w) > before);
    }
    CHECK(w.enemies().empty());
    CHECK(static_cast<float>(ticks) / 120.0f < World::kClearTimeout);
    CHECK(fired_late);
}

TEST_CASE("waves last long enough, and longer as the run goes on") {
    // The demo pilot, kept alive, flies waves 1 to 9 on a few seeds. It clears waves faster than
    // most players, so these are floors for what a player sees as much as targets. One wave can be
    // short by luck (few enemies drawn, a lucky pickup), so the bands are for the average of a wave
    // over the seeds, and a single one only has to stay near them.
    struct Band {
        int first;
        int last;
        float min_seconds;
        float max_seconds;
    };
    constexpr std::array<Band, 3> kBands{{{1, 2, 18.0f, 34.0f}, {3, 4, 20.0f, 42.0f}, {6, 9, 24.0f, 55.0f}}};
    constexpr float kLuck = 10.0f;  // seconds a single wave may fall outside its band
    constexpr int kSeeds = 12;
    const auto challenge = GENERATE(Challenge::Normal, Challenge::SuperEasy);
    INFO(challenge_name(challenge));
    std::array<float, 10> total{};  // seconds in each wave, over all seeds
    for (int seed = 1; seed <= kSeeds; ++seed) {
        World w(Hull::Lance, static_cast<std::uint64_t>(seed));
        w.set_challenge(challenge);
        int wave = w.wave().number;
        int start = 0;
        for (int t = 0; t < 120 * 600 && w.wave().number <= 9; ++t) {
            w.player().make_invulnerable(1.0f);
            w.tick(demo_input(w));
            if (w.wave().number == wave) {
                continue;
            }
            const float seconds = static_cast<float>(t - start) / 120.0f;
            for (const Band& b : kBands) {
                if (wave >= b.first && wave <= b.last) {
                    INFO("seed " << seed << ", wave " << wave << ": " << seconds << " s");
                    CHECK(seconds >= b.min_seconds - kLuck);
                    CHECK(seconds <= b.max_seconds + kLuck);
                }
            }
            total.at(static_cast<std::size_t>(wave)) += seconds;
            wave = w.wave().number;
            start = t;
        }
        REQUIRE(wave == 10);  // got through all nine
    }
    for (const Band& b : kBands) {
        for (int wave = b.first; wave <= b.last; ++wave) {
            const float average = total.at(static_cast<std::size_t>(wave)) / static_cast<float>(kSeeds);
            INFO("wave " << wave << ": " << average << " s on average");
            CHECK(average >= b.min_seconds);
            CHECK(average <= b.max_seconds);
        }
    }
    // On average a late wave runs well past an early one.
    CHECK((total[6] + total[7] + total[8] + total[9]) / 4.0f > 1.15f * (total[1] + total[2]) / 2.0f);
}

TEST_CASE("each wave has two halves, the second opening with its signature formation") {
    Rng rng(5);
    for (int n = 1; n <= 30; ++n) {
        if (is_boss_wave(n)) {
            continue;
        }
        INFO("wave " << n);
        const WavePlan plan = make_wave(n, rng);
        const auto breathers = std::ranges::count_if(plan.groups, &WaveGroup::breather);
        REQUIRE(breathers == 1);
        const auto it = std::ranges::find_if(plan.groups, &WaveGroup::breather);
        CHECK(it != plan.groups.begin());  // there is a first half
        CHECK(it->delay == 0.0f);
        // The signature is the latest unlock: nothing unlocked later was affordable instead.
        const auto spec = std::ranges::find(kFormations, it->formation, &FormationSpec::formation);
        REQUIRE(spec != kFormations.end());
        for (const auto& f : kFormations) {
            if (f.min_wave <= n) {
                CHECK((f.min_wave <= spec->min_wave || f.cost > difficulty(n).budget));
            }
        }
        if (std::next(it) != plan.groups.end()) {
            CHECK(std::next(it)->delay > 0.0f);  // nothing enters alongside the signature
        }
    }
}

TEST_CASE("from wave 3, formations can enter side by side without overlapping") {
    int pairs = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed) {  // many seeds, so rare pairings come up
        Rng rng(seed);
        for (int n = 1; n <= 20; ++n) {
            if (is_boss_wave(n)) {
                continue;
            }
            const WavePlan plan = make_wave(n, rng);
            for (std::size_t i = 1; i < plan.groups.size(); ++i) {
                const WaveGroup& g = plan.groups[i];
                if (g.delay > 0.0f || g.breather) {
                    continue;
                }
                INFO("seed " << seed << ", wave " << n << ", group " << i);
                CHECK(n >= kPairFromWave);
                const WaveGroup& prev = plan.groups[i - 1];
                const float gap = std::abs(g.x - prev.x) - formation_half_width(g.formation) -
                                  formation_half_width(prev.formation);
                CHECK(gap >= 10.0f - 1e-3f);
                CHECK_FALSE(prev.breather);  // the signature formation enters on its own
                CHECK((i < 2 || prev.delay > 0.0f));  // never three at once
                CHECK_FALSE((is_heavy(g.formation) && is_heavy(prev.formation)));
                ++pairs;
            }
        }
    }
    CHECK(pairs > 0);
}

namespace {

/// Flies wave `n` with an invulnerable, idle ship until the breather starts.
World world_at_breather(int n) {
    World w(Hull::Lance, 3);
    w.background().asteroids().clear();
    w.start_wave(n);
    for (int guard = 0; guard < 120 * 60 && w.wave().phase != World::WavePhase::Breather; ++guard) {
        w.player().make_invulnerable(1.0f);
        w.tick({});
    }
    return w;
}

bool any_alive(const World& w) {
    return std::ranges::any_of(w.enemies(), [](const Enemy& e) { return !e.dead; });
}

/// The breather's pickup, on the tick it appears: brand new, at its height, mid-field.
bool has_breather_pickup(const World& w) {
    return std::ranges::any_of(w.power_ups(), [](const PowerUp& p) {
        return p.age == 0.0f && p.pos.y == Catch::Approx(World::kBreatherPickupY) && p.pos.x >= World::kWidth * 0.3f &&
               p.pos.x <= World::kWidth * 0.7f;
    });
}

}  // namespace

TEST_CASE("on Normal the breather's pickup is guns until they are strong enough") {
    for (const Challenge challenge : {Challenge::Normal, Challenge::SuperEasy}) {
        for (const int level : {1, World::kSureWeaponLevel}) {
            INFO(challenge_name(challenge) << " at weapon level " << level);
            int weapons = 0;
            constexpr int kSeeds = 20;
            for (std::uint64_t seed = 1; seed <= kSeeds; ++seed) {
                World w(Hull::Lance, seed, 2);
                w.set_challenge(challenge);
                w.loadout().weapon_level = level;
                while (!w.wave().calm) {
                    w.player().make_invulnerable(1.0f);
                    w.tick({});  // nobody shoots, so nothing drops and the guns stay as they are
                }
                REQUIRE(has_breather_pickup(w));
                weapons += w.power_ups().back().kind == PowerUpKind::Weapon ? 1 : 0;
            }
            const bool sure = challenge == Challenge::Normal && level < World::kSureWeaponLevel;
            CHECK((weapons == kSeeds) == sure);
        }
    }
}

TEST_CASE("the breather waits for the first half, drops a pickup, then brings the second") {
    World w = world_at_breather(2);
    REQUIRE(w.wave().phase == World::WavePhase::Breather);
    CHECK_FALSE(w.wave().calm);
    CHECK(any_alive(w));  // the first half is still here
    // The pilot clears the screen: the calm starts and a pickup comes in.
    int guard = 0;
    for (; guard < ticks_for(World::kBreatherWait) && !w.wave().calm; ++guard) {
        w.player().make_invulnerable(1.0f);
        w.tick(demo_input(w));
    }
    REQUIRE(w.wave().calm);
    CHECK(guard < ticks_for(World::kBreatherWait) - 2);  // cleared, not timed out
    CHECK_FALSE(any_alive(w));
    CHECK(has_breather_pickup(w));
    const std::size_t spawned = w.wave().next_group;
    run(w, ticks_for(World::kBreatherSeconds));
    CHECK(w.wave().phase != World::WavePhase::Breather);
    CHECK(w.wave().breather_done);
    CHECK(w.wave().next_group > spawned);  // the signature formation is in
}

TEST_CASE("the breather moves on after a while even if the first half lingers") {
    World w = world_at_breather(2);
    REQUIRE(w.wave().phase == World::WavePhase::Breather);
    w.spawn_formation(Formation::TankEscort, World::kWidth * 0.5f);  // a straggler that takes a long time
    for (int i = 0; i < ticks_for(World::kBreatherWait) - 3; ++i) {
        w.player().make_invulnerable(1.0f);
        w.tick({});
    }
    CHECK_FALSE(w.wave().calm);  // still waiting
    for (int i = 0; i < 4 && !w.wave().calm; ++i) {
        w.tick({});
    }
    REQUIRE(w.wave().calm);
    CHECK(any_alive(w));  // it timed out with the tank still there
    run(w, ticks_for(World::kBreatherSeconds));
    CHECK(w.wave().breather_done);
}

TEST_CASE("starting a wave mid-breather starts it cleanly") {
    enum class Stage { Waiting, Calm, SecondHalf };
    for (const Stage stage : {Stage::Waiting, Stage::Calm, Stage::SecondHalf}) {
        for (const int next : {3, 5, 7}) {  // a normal wave, a boss wave, a later one
            INFO("stage " << static_cast<int>(stage) << ", next wave " << next);
            World w = world_at_breather(2);
            REQUIRE(w.wave().phase == World::WavePhase::Breather);
            if (stage != Stage::Waiting) {
                for (int g = 0; g < ticks_for(World::kBreatherWait) && !w.wave().calm; ++g) {
                    w.player().make_invulnerable(1.0f);
                    w.tick({});
                }
                REQUIRE(w.wave().calm);
            }
            if (stage == Stage::SecondHalf) {
                for (int g = 0; g < ticks_for(World::kBreatherSeconds); ++g) {
                    w.player().make_invulnerable(1.0f);
                    w.tick({});
                }
                REQUIRE(w.wave().breather_done);
            }
            w.start_wave(next);
            CHECK(w.wave().number == next);
            CHECK_FALSE(w.wave().calm);
            CHECK_FALSE(w.wave().breather_done);
            CHECK(w.wave().next_group == 0);
            CHECK(w.wave().phase == (is_boss_wave(next) ? World::WavePhase::BossWarning : World::WavePhase::Intro));
        }
    }
}

TEST_CASE("tanks, the strike group, the warden screen and the lancer pair are the heavy formations") {
    for (const auto& f : kFormations) {
        const bool heavy = f.formation == Formation::TankEscort || f.formation == Formation::TankPair ||
                           f.formation == Formation::WardenScreen || f.formation == Formation::LancerPair ||
                           f.formation == Formation::StrikeGroup;
        CHECK(is_heavy(f.formation) == heavy);
    }
}

TEST_CASE("the signature formation is the latest affordable unlock") {
    auto sig = [](int number, int budget) {
        const FormationSpec* f = signature_formation(number, budget);
        REQUIRE(f != nullptr);
        return *f;
    };
    CHECK(sig(1, 100).formation == Formation::DroneColumn);  // ties go to the costlier
    CHECK(sig(1, 3).formation == Formation::DartPair);       // or what fits
    CHECK(sig(4, 100).formation == Formation::SplitterDrop);
    CHECK(sig(4, 10).formation == Formation::TankEscort);  // the splitters don't fit
    CHECK(sig(4, 9).formation == Formation::FighterFlank);
    CHECK(sig(4, 7).min_wave == 3);  // no wave 4 unlock fits: wave 3's
    CHECK(sig(4, 7).cost == 5);
    CHECK(sig(6, 100).formation == Formation::SowerRun);
    CHECK(sig(8, 100).formation == Formation::WardenScreen);
    CHECK(sig(9, 100).formation == Formation::TankPair);
    CHECK(sig(11, 100).formation == Formation::LancerPair);
    CHECK(signature_formation(9, 2) == nullptr);    // nothing that cheap
    CHECK(signature_formation(0, 100) == nullptr);  // no wave 0
}

TEST_CASE("a game over freezes the breather, and a restart resets it") {
    for (const bool restart : {false, true}) {
        INFO("auto-restart " << restart);
        World w = world_at_breather(2);
        REQUIRE(w.wave().phase == World::WavePhase::Breather);
        w.set_auto_restart(restart);
        // Lose every life to point-blank shots. The waves carry on between lives.
        for (int guard = 0; guard < 120 * 120 && !w.game_over(); ++guard) {
            if (w.player().alive() && !w.player().invulnerable()) {
                Bullet b;
                b.kind = BulletKind::EnemyOrb;
                b.radius = 5.0f;
                b.pos = w.player().position();
                w.add_bullet(b);
            }
            w.tick({});
        }
        REQUIRE(w.game_over());
        const World::WaveState frozen = w.wave();
        const std::size_t pickups = w.power_ups().size();
        run(w, ticks_for(World::kGameOverDelay) - 2);  // nothing moves while the run is over
        CHECK(w.wave().number == frozen.number);
        CHECK(w.wave().phase == frozen.phase);
        CHECK(w.wave().calm == frozen.calm);
        CHECK(w.wave().breather_done == frozen.breather_done);
        CHECK(w.wave().timer == frozen.timer);
        CHECK(w.power_ups().size() <= pickups);  // no breather pickup while it's over
        run(w, 4);
        if (restart) {  // a new run from its first wave, with no breather state left over
            CHECK(w.wave().number == 1);
            CHECK(w.wave().phase == World::WavePhase::Intro);
            CHECK_FALSE(w.wave().calm);
            CHECK_FALSE(w.wave().breather_done);
        } else {
            CHECK(w.run_finished());
        }
    }
}
