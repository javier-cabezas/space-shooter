// Variants, elites, attacks from the sides and from behind, and how waves are given them.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <tuple>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/demo_pilot.hpp"
#include "game/mission.hpp"
#include "game/world.hpp"

using namespace shooter;

namespace {

World quiet_world(Hull hull = Hull::Lance) {
    World w(hull, 1);
    w.set_spawning(false);
    w.background().asteroids().clear();
    return w;
}

int ticks_for(float seconds) { return static_cast<int>(std::ceil(seconds * 120.0f)); }

/// Flies on with the ship safe and out of any ram.
void run(World& w, float seconds) {
    for (int i = 0; i < ticks_for(seconds); ++i) {
        w.player().make_invulnerable(1.0f);
        w.tick({});
    }
}

std::ptrdiff_t enemy_shots(const World& w) {
    return std::ranges::count_if(w.bullets(), [](const Bullet& b) { return !b.from_player() && !b.dead; });
}

void shoot(World& w, Vec2 pos, float damage) {
    Bullet b;
    b.pos = pos;
    b.damage = damage;
    w.add_bullet(b);
    w.tick({});
}

/// The most shots on screen over a while.
std::ptrdiff_t most_shots(World& w, float seconds) {
    std::ptrdiff_t most = 0;
    for (int i = 0; i < ticks_for(seconds); ++i) {
        w.player().make_invulnerable(1.0f);
        w.tick({});
        most = std::max(most, enemy_shots(w));
    }
    return most;
}

World with(Formation f, EnemyVariant v = EnemyVariant::Standard, bool elite = false, Hull hull = Hull::Lance) {
    World w = quiet_world(hull);
    w.spawn_formation(f, World::kWidth * 0.5f, v, elite);
    return w;
}

}  // namespace

// ---------------------------------------------------------------- what makes a variant

TEST_CASE("a variant only goes on machines of its kind, tougher and worth more") {
    for (const VariantSpec& v : kVariants) {
        for (const FormationSpec& f : kFormations) {
            if (v.variant == EnemyVariant::Flanker || f.formation == Formation::FighterFlank) {
                continue;  // they come together, whatever is asked for
            }
            World plain = with(f.formation);
            World w = with(f.formation, v.variant);
            REQUIRE(w.enemies().size() == plain.enemies().size());
            bool any = false;
            for (std::size_t i = 0; i < w.enemies().size(); ++i) {
                const Enemy& e = w.enemies()[i];
                const Enemy& p = plain.enemies()[i];
                CHECK(e.hp == e.max_hp);
                if (e.variant == EnemyVariant::Standard) {
                    CHECK(e.max_hp == p.max_hp);
                    CHECK(e.score() == p.score());
                    continue;
                }
                any = true;
                CHECK(e.kind == v.kind);
                CHECK(e.max_hp == Catch::Approx(p.max_hp * v.hp));
                CHECK(e.score() > p.score());
            }
            CHECK(any == formation_has(f.formation, v.kind));
        }
    }
}

TEST_CASE("gunner drones shoot and plain ones don't") {
    World plain = with(Formation::DroneColumn);
    CHECK(most_shots(plain, 6.0f) == 0);
    World gunners = with(Formation::DroneColumn, EnemyVariant::Gunner);
    CHECK(most_shots(gunners, 6.0f) > 0);
}

TEST_CASE("weavers swing wider than a plain drone and stay on the field") {
    const auto reach = [](EnemyVariant v, float x) {
        World w = quiet_world();
        w.spawn_formation(Formation::DroneColumn, x, v);
        float most = 0.0f;
        for (int i = 0; i < ticks_for(6.0f); ++i) {
            w.player().make_invulnerable(1.0f);
            w.tick({});
            for (const Enemy& e : w.enemies()) {
                CHECK(e.pos.x >= e.radius());
                CHECK(e.pos.x <= World::kWidth - e.radius());
                most = std::max(most, std::abs(e.pos.x - x));
            }
        }
        return most;
    };
    CHECK(reach(EnemyVariant::Weaver, 300.0f) > 2.0f * reach(EnemyVariant::Standard, 300.0f));
    CHECK(reach(EnemyVariant::Weaver, 83.0f) > 40.0f);
}

TEST_CASE("a returner turns round below the screen, warns, and dives up once") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Dart, {300.0f, 10.0f});
    w.fit_variant(w.enemies().front(), EnemyVariant::Returner);
    int guard = 0;
    for (; guard < ticks_for(8.0f) && !w.enemies().front().inbound; ++guard) {
        run(w, 1.0f / 120.0f);
        REQUIRE_FALSE(w.enemies().empty());
    }
    REQUIRE(w.enemies().front().inbound);
    CHECK(w.enemies().front().pos.y > World::kHeight);
    run(w, World::kAmbushWarnSeconds - 0.1f);
    CHECK(w.enemies().front().vel.length() == 0.0f);  // the warning comes first
    run(w, 0.4f);
    CHECK(w.enemies().front().vel.y < 0.0f);
    CHECK_FALSE(w.enemies().front().inbound);
    run(w, 6.0f);
    CHECK(w.enemies().empty());  // out of the top, for good
}

TEST_CASE("a burst fighter fires three in a row") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Fighter, {300.0f, 200.0f});
    w.fit_variant(w.enemies().front(), EnemyVariant::Burst);
    for (int guard = 0; guard < ticks_for(4.0f) && enemy_shots(w) == 0; ++guard) {
        run(w, 1.0f / 120.0f);
    }
    REQUIRE(enemy_shots(w) == 1);
    run(w, World::kBurstGapSeconds * 2.0f + 0.05f);
    CHECK(enemy_shots(w) == World::kBurstShots);
    run(w, 0.5f);
    CHECK(enemy_shots(w) == World::kBurstShots);  // then it waits
}

TEST_CASE("a siege tank fires a ring after each fan") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 200.0f});
    w.fit_variant(w.enemies().front(), EnemyVariant::Siege);
    const auto next_volley = [&] {
        const auto before = enemy_shots(w);
        for (int guard = 0; guard < ticks_for(4.0f); ++guard) {
            run(w, 1.0f / 120.0f);
            if (enemy_shots(w) > before) {
                return enemy_shots(w) - before;
            }
        }
        return std::ptrdiff_t{0};
    };
    CHECK(next_volley() == 5);
    CHECK(next_volley() == World::kSiegeShells);
}

TEST_CASE("a cluster splitter breaks into four darts") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Splitter, {300.0f, 200.0f});
    w.fit_variant(w.enemies().front(), EnemyVariant::Cluster);
    shoot(w, {300.0f, 200.0f}, 100.0f);
    REQUIRE(w.enemies().size() == 4);
    CHECK(std::ranges::all_of(w.enemies(), [](const Enemy& e) { return e.kind == EnemyKind::Dart; }));
}

TEST_CASE("a seeker's mines drift towards the ship") {
    for (const float side : {-1.0f, 1.0f}) {
        World w = quiet_world();
        w.player().teleport({300.0f + side * 200.0f, 760.0f}, World::play_bounds());
        w.spawn_enemy(EnemyKind::Sower, {300.0f, 200.0f});
        w.fit_variant(w.enemies().front(), EnemyVariant::Seeker);
        const auto mine = [&] { return std::ranges::find(w.enemies(), EnemyKind::Mine, &Enemy::kind); };
        for (int guard = 0; guard < ticks_for(3.0f) && mine() == w.enemies().end(); ++guard) {
            run(w, 1.0f / 120.0f);
        }
        REQUIRE(mine() != w.enemies().end());
        const float x = mine()->pos.x;
        run(w, 1.0f);
        CHECK((mine()->pos.x - x) * side == Catch::Approx(World::kSeekerMineSpeed).margin(1.0f));
        CHECK(mine()->score() == enemy_spec(EnemyKind::Mine).score);
    }
}

TEST_CASE("a turret warden turns its shield to the ship, slower than the ship can go round") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Warden, {300.0f, 400.0f});
    Enemy& e = w.enemies().front();
    w.fit_variant(e, EnemyVariant::Turret);
    w.player().teleport({300.0f, 100.0f}, World::play_bounds());  // behind it
    CHECK_FALSE(World::shield_covers(w.enemies().front(), w.enemies().front().pos + Vec2{0.0f, -40.0f}));
    run(w, 1.0f);
    CHECK_FALSE(World::shield_covers(w.enemies().front(), w.enemies().front().pos + Vec2{0.0f, -40.0f}));
    run(w, 3.0f);
    const Vec2 pos = w.enemies().front().pos;
    CHECK(World::shield_covers(w.enemies().front(), pos + aim_direction(pos, w.player().position()) * 40.0f));
}

TEST_CASE("a sweeper's beam follows the ship, slower than the ship flies") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Lancer, {300.0f, 190.0f});
    w.fit_variant(w.enemies().front(), EnemyVariant::Sweeper);
    for (int guard = 0; guard < ticks_for(6.0f) && w.enemies().front().lance != Enemy::Lance::Firing; ++guard) {
        run(w, 1.0f / 120.0f);
    }
    REQUIRE(w.enemies().front().lance == Enemy::Lance::Firing);
    w.player().teleport({500.0f, 760.0f}, World::play_bounds());
    const float x = w.enemies().front().pos.x;
    run(w, 0.5f);
    CHECK(w.enemies().front().lance == Enemy::Lance::Firing);
    CHECK(w.enemies().front().pos.x - x == Catch::Approx(World::kSweepSpeed * 0.5f).margin(1.5f));
    for (const HullSpec& hull : kHulls) {
        CHECK(quiet_world(hull.hull).player().max_speed() > 1.5f * World::kSweepSpeed);
    }
}

TEST_CASE("a pair of sweepers still takes turns, with an elite too") {
    for (const bool elite : {false, true}) {
        World w = with(Formation::LancerPair, EnemyVariant::Sweeper, elite);
        int shots = 0;
        for (int i = 0; i < ticks_for(World::kLancerLeaveSeconds); ++i) {
            run(w, 1.0f / 120.0f);
            const auto firing =
                std::ranges::count_if(w.enemies(), [](const Enemy& e) { return e.lance == Enemy::Lance::Firing; });
            CHECK(firing <= 1);
            shots += static_cast<int>(firing);
        }
        CHECK(shots > 0);
    }
}

// ---------------------------------------------------------------- from the sides and behind

TEST_CASE("what comes from a side or from behind is announced at the edge first") {
    for (const Formation f : {Formation::DroneCross, Formation::DartAmbush, Formation::FighterFlank}) {
        INFO("formation " << static_cast<int>(f));
        World w = with(f);
        CHECK(std::ranges::any_of(w.enemies(), &Enemy::inbound));
        run(w, 0.8f);
        CHECK(std::ranges::none_of(w.enemies(), &Enemy::targetable));  // time to turn round
        run(w, 1.7f);
        CHECK(std::ranges::any_of(w.enemies(), &Enemy::targetable));
        CHECK(std::ranges::none_of(w.enemies(), &Enemy::inbound));
        run(w, 14.0f);
        CHECK(w.enemies().empty());  // and none stays for good
    }
}

TEST_CASE("an ambush dives up at a ship that is above it") {
    World w = quiet_world();
    w.player().teleport({300.0f, 300.0f}, World::play_bounds());
    w.spawn_formation(Formation::DartAmbush, 300.0f);
    run(w, World::kAmbushWarnSeconds + 0.2f);
    CHECK(std::ranges::any_of(w.enemies(), [](const Enemy& e) { return e.vel.y < -100.0f; }));
}

TEST_CASE("flankers hold a side level with the ship and face it") {
    World w = quiet_world();
    w.player().teleport({300.0f, 600.0f}, World::play_bounds());
    w.spawn_formation(Formation::FighterFlank, 300.0f);
    run(w, 7.0f);
    REQUIRE(w.enemies().size() == 2);
    for (const Enemy& e : w.enemies()) {
        CHECK(e.variant == EnemyVariant::Flanker);
        CHECK(std::min(e.pos.x, World::kWidth - e.pos.x) == Catch::Approx(World::kFlankerInset).margin(0.5f));
        CHECK(e.pos.y == Catch::Approx(600.0f).margin(1.0f));
        CHECK(e.forward().x * (300.0f - e.pos.x) > 0.0f);
    }
}

TEST_CASE("darts that come back keep off the station in a Defend mission") {
    World w(Hull::Lance, 1);
    w.begin_mission(*find_mission("home_field"));
    w.set_spawning(false);
    w.background().asteroids().clear();
    w.player().teleport({40.0f, 400.0f}, World::play_bounds());
    for (const float x : {40.0f, 560.0f}) {
        w.spawn_enemy(EnemyKind::Dart, {x, 840.0f});
        Enemy& e = w.enemies().back();
        w.fit_variant(e, EnemyVariant::Returner);
        e.fire_timer = 0.0f;
        e.vel = {0.0f, 290.0f};
    }
    const int hp = w.mission()->station.hp;
    run(w, 0.4f);
    REQUIRE(w.enemies().size() == 2);
    CHECK(std::ranges::all_of(w.enemies(), [](const Enemy& e) {
        return e.inbound && e.pos.y < World::kHeight - Station::kHeight && (e.pos.x < 0.0f || e.pos.x > World::kWidth);
    }));
    CHECK(w.mission()->station.hp == hp);
}

// ---------------------------------------------------------------- elites

TEST_CASE("an elite leads its formation: one, the toughest, larger and worth more") {
    for (const FormationSpec& f : kFormations) {
        INFO("formation " << static_cast<int>(f.formation));
        const World plain = with(f.formation);
        const World w = with(f.formation, EnemyVariant::Standard, true);
        CHECK(std::ranges::count_if(w.enemies(), &Enemy::elite) == 1);
        const auto e = std::ranges::find_if(w.enemies(), &Enemy::elite);
        for (const Enemy& other : w.enemies()) {
            CHECK(e->spec().hp >= other.spec().hp);
        }
        const auto i = static_cast<std::size_t>(e - w.enemies().begin());
        const Enemy& was = plain.enemies()[i];
        CHECK(e->max_hp == Catch::Approx(was.max_hp * kEliteHp + kEliteHpBonus));
        CHECK(e->hp == e->max_hp);
        CHECK(e->radius() == Catch::Approx(was.radius() * kEliteSize));
        CHECK(e->score() == was.score() * kEliteScore);
    }
}

TEST_CASE("every elite but a mine has a gun, but doesn't use it point-blank") {
    for (const EnemySpec& spec : kEnemySpecs) {
        if (spec.kind == EnemyKind::Mine || spec.kind == EnemyKind::Dart) {
            continue;  // a dart is gone too soon to count on it
        }
        INFO(spec.sprite);
        World w = quiet_world();
        w.player().teleport({300.0f, 800.0f}, World::play_bounds());
        w.spawn_enemy(spec.kind, {300.0f, 150.0f});
        w.make_elite(w.enemies().front());
        CHECK(most_shots(w, 3.0f) >= 3);
    }
    World w = quiet_world();
    w.player().teleport({300.0f, 300.0f}, World::play_bounds());
    w.spawn_enemy(EnemyKind::Splitter, {300.0f, 200.0f});
    w.make_elite(w.enemies().front());
    w.enemies().front().vel = {};
    CHECK(most_shots(w, 5.0f) == 0);
}

TEST_CASE("the boss's escorts are plain drones") {
    World w(Hull::Lance, 7);
    w.set_spawning(false);
    w.start_wave(20);
    w.spawn_enemy(EnemyKind::Drone, {300.0f, 200.0f});
    CHECK_FALSE(w.enemies().back().elite);
    CHECK(w.enemies().back().variant == EnemyVariant::Standard);
}

// ---------------------------------------------------------------- fitting out a wave

TEST_CASE("waves get variants they have unlocked and elites by their threat") {
    std::set<EnemyVariant> seen;
    for (std::uint64_t seed = 1; seed <= 60; ++seed) {
        Rng rng(seed);
        for (int n = 1; n <= 14; ++n) {
            WavePlan plan = make_wave(n, rng);
            fit_out_wave(plan, n, rng);
            if (plan.boss) {
                CHECK(plan.groups.empty());
                continue;
            }
            int elites = 0;
            for (const WaveGroup& g : plan.groups) {
                elites += g.elite ? 1 : 0;
                CHECK_FALSE((g.elite && g.formation == Formation::DartAmbush));
                if (const VariantSpec* v = variant_spec(g.variant)) {
                    CHECK(v->min_threat <= n);
                    CHECK(formation_has(g.formation, v->kind));
                    seen.insert(g.variant);
                }
            }
            CHECK(elites <= elite_count(n));
            CHECK((elites > 0) == (elite_count(n) > 0));
        }
    }
    CHECK(seen.size() == kVariants.size() - 1);  // all but the flanker, which has its own formation
    CHECK(elite_count(1) == 0);
    CHECK(elite_count(2) == 1);
    CHECK(elite_count(5) == 2);
    CHECK(elite_count(30) == 3);
}

TEST_CASE("a mission's waves come with variants and elites too, the same for the same seed") {
    const auto outline = [](std::uint64_t seed) {
        World w(Hull::Lance, seed);
        w.begin_mission(*find_mission("tryouts"));
        w.start_wave(8);
        std::vector<std::tuple<Formation, EnemyVariant, bool>> out;
        for (const WaveGroup& g : w.wave().plan.groups) {
            out.emplace_back(g.formation, g.variant, g.elite);
        }
        return out;
    };
    CHECK(outline(4) == outline(4));
    const auto plan = outline(4);
    CHECK(std::ranges::any_of(plan, [](const auto& g) { return std::get<2>(g); }));
    CHECK(std::ranges::any_of(plan, [](const auto& g) { return std::get<1>(g) != EnemyVariant::Standard; }));
}
