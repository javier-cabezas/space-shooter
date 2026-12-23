#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "game/demo_pilot.hpp"
#include "game/mission.hpp"
#include "game/world.hpp"

using namespace shooter;

namespace {

/// Alone with Kane, who is in place and fighting. The ship is kept safe unless a test wants it hit.
World kane_world(Hull hull = Hull::Lance) {
    World w(hull, 7);
    w.set_spawning(false);
    w.begin_mission(*find_mission("victory_lap"));
    w.start_wave(6);
    w.background().asteroids().clear();
    w.spawn_boss();
    for (int guard = 0; guard < 2000 && w.boss()->state == Boss::State::Entering; ++guard) {
        w.tick({});
    }
    return w;
}

void safe_tick(World& w, const PlayerInput& in = {}) {
    w.background().asteroids().clear();
    w.player().make_invulnerable(1.0f);
    w.tick(in);
}

void shoot(World& w, Vec2 at, float damage) {
    Bullet b;
    b.pos = at;
    b.damage = damage;
    w.add_bullet(b);
    safe_tick(w);
}

/// Flies the boss, holding its ordinary fire, to the first step of `phase` that is `move`.
void start_move(World& w, int phase, BossMove move) {
    Boss& b = *w.boss();
    if (phase > 0) {  // as if it had just finished the phase before
        b.phase = phase - 1;
        b.hp = b.phase_floor();
        b.state = Boss::State::Transition;
        b.state_time = Boss::kTransitionSeconds;
        safe_tick(w);
    }
    for (int guard = 0; guard < 120 * 60 && !b.doing(move); ++guard) {
        b.timer_a = b.timer_b = 100.0f;
        safe_tick(w);
    }
    b.timer_a = b.timer_b = 100.0f;
    REQUIRE(b.phase == phase);
    REQUIRE(b.doing(move));
}

/// Lets the ship's moment of safety run out while nothing else moves.
void end_safety(World& w) {
    for (int i = 0; i < 200 && w.player().invulnerable(); ++i) {
        w.player().update({}, 0.05f, World::play_bounds());
    }
    REQUIRE_FALSE(w.player().invulnerable());
}

int ticks_for(float seconds) { return static_cast<int>(std::ceil(seconds * 120.0f)) + 1; }

}  // namespace

TEST_CASE("every boss has a name and a script that keeps it busy in each phase") {
    for (const BossKind kind : {BossKind::Dreadnought, BossKind::Victory}) {
        const BossSpec& spec = boss_spec(kind);
        CHECK(spec.kind == kind);
        CHECK_FALSE(spec.name.empty());
        CHECK(spec.toughness > 0.0f);
        CHECK(spec.pace > 0.0f);
        for (const auto script : spec.script) {
            REQUIRE_FALSE(script.empty());
            for (const BossStep& step : script) {
                CHECK((step.move == BossMove::Drift) == (step.seconds > 0.0f));
                CHECK((step.move == BossMove::Spotlights) == (step.count > 0));
            }
        }
    }
}

TEST_CASE("Kane is tougher than the Dreadnought of the same wave") {
    const World w = kane_world();
    CHECK(w.boss()->kind == BossKind::Victory);
    CHECK(w.boss()->max_hp > difficulty(5).boss_hp);
}

TEST_CASE("only the guns can be hurt in the first phase") {
    World w = kane_world();
    const float hp = w.boss()->hp;
    shoot(w, w.boss()->pos, 5.0f);
    CHECK(w.boss()->hp == hp);
    CHECK(w.loadout().special_charge == 0.0f);
    shoot(w, w.boss()->gun_pos(1), 5.0f);
    CHECK(w.boss()->hp == Catch::Approx(hp - 5.0f));
    CHECK(w.boss()->gun_hp[1] == Catch::Approx(w.boss()->gun_max_hp() - 5.0f));
    CHECK(w.boss()->gun_hp[0] == w.boss()->gun_max_hp());
}

TEST_CASE("losing a gun makes Kane back off and complain, losing both ends the phase") {
    World w = kane_world();
    shoot(w, w.boss()->gun_pos(0), 1e6f);
    CHECK_FALSE(w.boss()->gun_working(0));
    CHECK(w.boss()->gun_working(1));
    CHECK(w.boss()->state == Boss::State::Reeling);
    CHECK(w.boss()->vulnerable());
    CHECK(w.mission()->radio == boss_call("victory_lap", BossCue::FirstGun));
    // Quiet while he checks the paint.
    const auto shots = [&] {
        return std::ranges::count_if(w.bullets(), [](const Bullet& b) { return !b.from_player() && b.age < 0.01f; });
    };
    while (w.boss()->state == Boss::State::Reeling) {
        safe_tick(w);
        CHECK(shots() == 0);
        REQUIRE(w.boss()->state_time <= Boss::kReelSeconds + 0.1f);
    }
    CHECK(w.boss()->state == Boss::State::Fighting);
    // A hit on the wreck does nothing.
    const float hp = w.boss()->hp;
    shoot(w, w.boss()->pos + Boss::kGunBoxes[0].offset, 5.0f);
    CHECK(w.boss()->hp == hp);

    const std::size_t pickups = w.power_ups().size();
    shoot(w, w.boss()->gun_pos(1), 1e6f);
    CHECK(w.boss()->state == Boss::State::Transition);
    CHECK(w.boss()->hp == Catch::Approx(w.boss()->max_hp * 2.0f / 3.0f));
    CHECK(w.mission()->radio == boss_call("victory_lap", BossCue::FirstPhase));
    CHECK(w.power_ups().size() == pickups + 1);
    // His line is gone before he fires again.
    CHECK(MissionState::kBossRadioSeconds < Boss::kTransitionSeconds + Boss::kLapWarnSeconds);
}

TEST_CASE("the endless run's boss has nothing to say") {
    World w(Hull::Lance, 7);
    w.set_spawning(false);
    w.start_wave(5);
    w.spawn_boss();
    CHECK(w.boss()->kind == BossKind::Dreadnought);
    while (w.boss()->state == Boss::State::Entering) {
        safe_tick(w);
    }
    shoot(w, w.boss()->gun_pos(0), 1e6f);
    CHECK(w.boss()->state == Boss::State::Reeling);
}

TEST_CASE("armour takes burst damage only in part, and recovers") {
    World w = kane_world();
    start_move(w, 1, BossMove::Lap);
    Boss& b = *w.boss();
    b.strain = 0.0f;
    float hp = b.hp;
    shoot(w, b.pos, 25.0f);  // a plain Rail Lance gets through whole
    CHECK(b.hp == Catch::Approx(hp - 25.0f));
    b.strain = 0.0f;
    hp = b.hp;
    shoot(w, b.pos, 150.0f);
    CHECK(b.hp == Catch::Approx(hp - Boss::kStrainRoom - (150.0f - Boss::kStrainRoom) * Boss::kStrainedShare).margin(0.1));
    // Straight after, hardly any of a hit does.
    hp = b.hp;
    shoot(w, b.pos, 10.0f);
    CHECK(hp - b.hp < 3.0f);
    CHECK(hp - b.hp > 0.0f);
    // The room comes back with time, at the pace of the whole fight.
    for (int i = 0; i < ticks_for(Boss::kStrainRoom * b.spec().pace / b.max_hp); ++i) {
        safe_tick(w);
    }
    CHECK(b.strain == Catch::Approx(0.0f).margin(0.2));
}

TEST_CASE("a spotlight follows the ship, stops, and the volley lands where it stopped") {
    World w = kane_world();
    start_move(w, 0, BossMove::Spotlights);
    Boss& b = *w.boss();
    REQUIRE(b.spotlights.size() == 1);
    w.player().teleport({300.0f, 700.0f}, World::play_bounds());
    while (!b.spotlights[0].locked()) {
        safe_tick(w);
    }
    CHECK(b.spotlights[0].pos.y > 400.0f);  // well on its way
    const Vec2 stopped = b.spotlights[0].pos;
    const bool stay = GENERATE(true, false);
    CAPTURE(stay);
    w.player().teleport(stay ? stopped : stopped + Vec2{Spotlight::kRadius + 30.0f, 0.0f}, World::play_bounds());
    end_safety(w);
    const int hull = w.player().hp();
    const int volley = ticks_for(Spotlight::kStrikeSeconds - b.spotlights[0].age);
    for (int i = 0; i < volley && !b.spotlights.empty(); ++i) {
        CHECK(b.spotlights[0].pos == stopped);
        w.tick({});
    }
    CHECK(b.doing(BossMove::Drift));  // and on to the next step
    CHECK(w.player().hp() == (stay ? hull - Spotlight::kDamage : hull));
}

TEST_CASE("each gun lost adds a spotlight") {
    World w = kane_world();
    shoot(w, w.boss()->gun_pos(0), 1e6f);
    start_move(w, 0, BossMove::Spotlights);
    CHECK(w.boss()->spotlights.size() == 2);
}

TEST_CASE("the Bulwark takes a volley") {
    World w = kane_world(Hull::Aegis);
    start_move(w, 0, BossMove::Spotlights);
    w.player().teleport({300.0f, 700.0f}, World::play_bounds());
    while (w.boss()->spotlights.front().age < Spotlight::kStrikeSeconds - 0.5f) {
        safe_tick(w);
    }
    end_safety(w);
    w.boss()->spotlights.front().pos = w.player().position();
    w.loadout().special_charge = 1.0f;
    PlayerInput dome;
    dome.special = true;
    const int hull = w.player().hp();
    while (!w.boss()->spotlights.empty()) {
        w.tick(dome);
    }
    CHECK(w.specials().dome_timer > 0.0f);
    CHECK(w.player().hp() == hull);
}

TEST_CASE("the lap is marked first, then goes all the way round and stays on screen") {
    World w = kane_world();
    const float player_x = GENERATE(100.0f, 500.0f);
    w.player().teleport({player_x, 700.0f}, World::play_bounds());
    start_move(w, 1, BossMove::Lap);
    Boss& b = *w.boss();
    CHECK(b.lap_warning());
    CHECK((b.lap_point(1).x > World::kWidth * 0.5f) == (player_x < World::kWidth * 0.5f));  // the other side first
    std::array<bool, 4> passed{};
    float seconds = 0.0f;
    while (b.doing(BossMove::Lap)) {
        safe_tick(w);
        seconds += static_cast<float>(World::kTickSeconds);
        REQUIRE(seconds < 15.0f);
        CHECK(b.pos.x >= Boss::kHalfWidth);
        CHECK(b.pos.x <= World::kWidth - Boss::kHalfWidth);
        CHECK(b.pos.y <= World::kHeight - 72.0f);
        CHECK((seconds < Boss::kLapWarnSeconds - 0.1f) <= b.lap_warning());
        for (int i = 0; i < 4; ++i) {
            const auto at = static_cast<std::size_t>(i);
            passed[at] = passed[at] || (b.pos - b.lap_point(i + 1)).length() < 5.0f;
        }
    }
    CHECK(std::ranges::all_of(passed, [](bool p) { return p; }));
}

TEST_CASE("a boss leans the way it goes, without a jerk") {
    World w = kane_world();
    start_move(w, 1, BossMove::Lap);
    float least = 0.0f;
    float most = 0.0f;
    float last = w.boss()->lean;
    float last_speed = 0.0f;
    for (int i = 0; i < 120 * 20 && w.boss()->doing(BossMove::Lap); ++i) {
        safe_tick(w);
        const Boss& b = *w.boss();
        CHECK(std::abs(b.lean - last) < 0.1f);
        if (std::abs(b.vel.x) > 1.0f && std::abs(last_speed - b.vel.x) < 1.0f) {
            CHECK((b.lean - last) * (std::clamp(b.vel.x / Boss::kLeanSpeed, -1.0f, 1.0f) - last) >= 0.0f);
        }
        last = b.lean;
        last_speed = b.vel.x;
        least = std::min(least, b.lean);
        most = std::max(most, b.lean);
    }
    CHECK(least < -0.8f);  // all the way over to one side along the top or the bottom
    CHECK(most > 0.8f);    // and to the other on the way back
    CHECK(std::max(-least, most) <= 1.0f);
}

TEST_CASE("the dive comes down the column it marked and climbs back") {
    World w = kane_world();
    w.player().teleport({450.0f, 700.0f}, World::play_bounds());
    start_move(w, 2, BossMove::Dive);
    Boss& b = *w.boss();
    while (b.step_time < Boss::kDiveTrackSeconds + 0.02f) {
        safe_tick(w);
    }
    CHECK(b.dive_x == Catch::Approx(450.0f).margin(1.0));
    // Moving away once it stands still is enough: it doesn't follow.
    w.player().teleport({150.0f, 700.0f}, World::play_bounds());
    float lowest = 0.0f;
    const std::size_t step = b.step;
    for (int guard = 0; guard < 120 * 10 && b.step == step; ++guard) {
        safe_tick(w);
        if (b.leg > 0 && b.step == step) {
            CHECK(b.pos.x == Catch::Approx(450.0f).margin(1.0));
            CHECK_FALSE(b.dive_warning());
        }
        lowest = std::max(lowest, b.pos.y);
    }
    CHECK(b.step != step);
    CHECK(lowest == Catch::Approx(Boss::kDiveBottom));
    CHECK(b.pos.y == Catch::Approx(Boss::kStationY).margin(3.0));
}

TEST_CASE("a firework bursts into a ring of shots") {
    World w(Hull::Aegis, 7);
    w.set_spawning(false);
    w.background().asteroids().clear();
    Bullet shell;
    shell.kind = BulletKind::EnemyOrbBig;
    shell.pos = {300.0f, 300.0f};
    shell.fuse = World::kShellFuse;
    w.add_bullet(shell);
    for (int i = 0; i < ticks_for(World::kShellFuse); ++i) {
        safe_tick(w);
    }
    CHECK(w.bullets().size() == static_cast<std::size_t>(World::kShellShots));
    CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return b.fuse > 0.0f; }));
}

TEST_CASE("the boss marks nothing and holds its fire once the run is lost") {
    World w = kane_world();
    start_move(w, 1, BossMove::Spotlights);
    w.set_auto_restart(false);
    while (!w.game_over()) {
        w.background().asteroids().clear();
        if (w.player().alive() && !w.player().invulnerable()) {
            Bullet orb;
            orb.kind = BulletKind::EnemyOrb;
            orb.pos = w.player().position();
            w.add_bullet(orb);
        }
        w.tick({});
    }
    w.tick({});
    CHECK(w.boss()->spotlights.empty());
}

TEST_CASE("Kane lasts long enough to show everything, and can be beaten in every class") {
    const Hull hull = GENERATE(Hull::Lance, Hull::Aegis, Hull::Wisp);
    CAPTURE(static_cast<int>(hull));
    int won = 0;
    for (const std::uint64_t seed : {1U, 2U, 3U}) {
        World w(hull, seed);
        w.set_auto_restart(false);
        w.begin_mission(*find_mission("victory_lap"));
        w.start_wave(6);
        w.loadout().weapon_level = 3;
        int ticks = 0;
        for (; ticks < 120 * 400 && !w.game_over() && !w.mission_won(); ++ticks) {
            w.tick(demo_input(w, DemoAim::Free));
        }
        won += w.mission_won() ? 1 : 0;
        CHECK((!w.mission_won() || ticks > 120 * 60));
    }
    CHECK(won >= 2);
}

TEST_CASE("overkill on a gun strains the armour only by what it dealt") {
    World w = kane_world();
    Boss& b = *w.boss();
    start_move(w, 0, BossMove::Drift);
    b.gun_hp[0] = 1.0f;
    b.strain = 0.0f;
    shoot(w, b.gun_pos(0), 25.0f);
    CHECK_FALSE(b.gun_working(0));
    CHECK(b.strain <= 1.0f);
}

TEST_CASE("many small hits end the first phase with nothing left of either gun") {
    World w = kane_world();
    Boss& b = *w.boss();
    for (int guard = 0; guard < 120 * 600 && b.phase == 0 && b.state != Boss::State::Transition; ++guard) {
        b.strain = 0.0f;
        shoot(w, *b.weak_point({}), 1.275f);
        CHECK(b.hp == Catch::Approx(b.max_hp * 2.0f / 3.0f + b.gun_hp[0] + b.gun_hp[1]));
    }
    REQUIRE(b.state == Boss::State::Transition);
    CHECK(b.gun_hp[0] == 0.0f);
    CHECK(b.gun_hp[1] == 0.0f);
}

TEST_CASE("a Rail Lance hurts the guns it goes through, and not the armour between them") {
    World w = kane_world();
    start_move(w, 0, BossMove::Drift);
    Boss& b = *w.boss();
    w.loadout().special_charge = 1.0f;
    PlayerInput hold;
    hold.special = true;
    for (int i = 0; i < ticks_for(World::kLanceChargeSeconds); ++i) {
        b.timer_a = b.timer_b = 100.0f;
        safe_tick(w, hold);
    }
    const float full = b.gun_max_hp();
    PlayerInput aim;
    SECTION("up through one") {
        w.player().teleport({b.gun_pos(1).x, 700.0f}, World::play_bounds());
        safe_tick(w, aim);
        CHECK(b.gun_hp[0] == full);
        CHECK(b.gun_hp[1] == Catch::Approx(full - World::kBeamDamage));
    }
    SECTION("up through the middle") {
        w.player().teleport({b.pos.x, 700.0f}, World::play_bounds());
        safe_tick(w, aim);
        CHECK(b.hp == b.max_hp);
    }
    SECTION("sideways through both, which share it") {
        w.player().teleport({20.0f, b.gun_pos(0).y}, World::play_bounds());
        for (int i = 0; i < 60; ++i) {  // turning takes a moment
            hold.aim = {1.0f, 0.0f};
            b.timer_a = b.timer_b = 100.0f;
            w.player().teleport({20.0f, b.gun_pos(0).y}, World::play_bounds());
            safe_tick(w, hold);
        }
        aim.aim = {1.0f, 0.0f};
        safe_tick(w, aim);
        CHECK(b.gun_hp[0] == Catch::Approx(full - World::kBeamDamage * 0.5f));
        CHECK(b.gun_hp[1] == Catch::Approx(full - World::kBeamDamage * 0.5f));
    }
}

TEST_CASE("the guns share a bomb, and the last one left takes it whole") {
    World w = kane_world();
    Boss& b = *w.boss();
    const float full = b.gun_max_hp();
    PlayerInput bomb;
    bomb.bomb_pressed = true;
    safe_tick(w, bomb);
    CHECK(b.gun_hp[0] == Catch::Approx(full - World::kBombDamage * 0.5f));
    CHECK(b.gun_hp[1] == Catch::Approx(full - World::kBombDamage * 0.5f));
    shoot(w, b.gun_pos(0), 1e6f);
    b.strain = 0.0f;
    safe_tick(w, bomb);
    CHECK(b.gun_hp[1] == Catch::Approx(full - World::kBombDamage * 1.5f));
}

TEST_CASE("a homing shot goes for the gun ahead of it, even if the other is closer") {
    World w = kane_world(Hull::Wisp);
    const Boss& b = *w.boss();
    Bullet bolt;
    bolt.kind = BulletKind::Bolt;
    bolt.homing = true;
    bolt.pos = b.pos + Vec2{-30.0f, 90.0f};  // nearer the port gun, but sent to starboard
    bolt.ahead = {1.0f, 0.0f};
    bolt.vel = {0.0f, 200.0f};
    w.add_bullet(bolt);
    safe_tick(w);
    const auto it = std::ranges::find(w.bullets(), BulletKind::Bolt, &Bullet::kind);
    REQUIRE(it != w.bullets().end());
    CHECK(it->vel.x > 0.0f);
}

TEST_CASE("each phase that ends drops guns while they are low, then repairs") {
    World w = kane_world();
    w.loadout().weapon_level = GENERATE(1, World::kSureWeaponLevel);
    const auto expected = w.loadout().weapon_level < World::kSureWeaponLevel ? PowerUpKind::Weapon : PowerUpKind::Heal;
    start_move(w, 1, BossMove::Drift);
    const std::size_t before = w.power_ups().size();
    shoot(w, w.boss()->pos, 1e6f);
    REQUIRE(w.boss()->state == Boss::State::Transition);
    CHECK(w.mission()->radio == boss_call("victory_lap", BossCue::SecondPhase));
    REQUIRE(w.power_ups().size() == before + 1);
    CHECK(w.power_ups().back().kind == expected);
}

TEST_CASE("Kane says his piece before he fires again") {
    World w = kane_world();
    shoot(w, w.boss()->gun_pos(0), 1e6f);
    w.boss()->timer_a = w.boss()->timer_b = 0.0f;  // about to fire as the gun went
    REQUIRE(w.mission()->radio != nullptr);
    while (w.mission()->radio != nullptr) {
        safe_tick(w);
        CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.from_player() && b.age < 0.01f; }));
    }
}

TEST_CASE("a boss beaten at the bottom of its dive leaves its reward within reach") {
    World w = kane_world();
    w.set_loot(true);
    start_move(w, 2, BossMove::Dive);
    while (w.boss()->leg < 2) {
        safe_tick(w);
    }
    shoot(w, w.boss()->pos, 1e6f);
    REQUIRE(w.boss()->state == Boss::State::Dying);
    while (w.boss()) {
        safe_tick(w);
    }
    REQUIRE(w.crates().size() == static_cast<std::size_t>(World::kBossCrates));
    for (const auto& crate : w.crates()) {
        CHECK(crate.pos.y < World::kHeight * 0.65f);
    }
}

TEST_CASE("a boss caught in its dive by the end of the run goes quietly home") {
    World w = kane_world();
    w.set_auto_restart(false);
    start_move(w, 2, BossMove::Dive);
    w.loadout().shield_hits = 0;
    while (!w.game_over()) {  // the last ship goes while the column is lit
        w.boss()->step_time = 0.0f;
        w.background().asteroids().clear();
        if (w.player().alive() && !w.player().invulnerable()) {
            Bullet orb;
            orb.kind = BulletKind::EnemyOrb;
            orb.pos = w.player().position();
            w.add_bullet(orb);
        }
        w.tick({});
    }
    while (!w.run_finished()) {
        w.tick({});
        CHECK(w.boss()->pos.y < Boss::kStationY + 40.0f);
        CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.from_player() && b.age < 0.01f; }));
    }
}

TEST_CASE("the Bulwark turns a firework back as plain flak") {
    World w(Hull::Aegis, 7);
    w.set_spawning(false);
    w.background().asteroids().clear();
    w.loadout().special_charge = 1.0f;
    PlayerInput dome;
    dome.special_pressed = true;
    safe_tick(w, dome);
    REQUIRE(w.specials().dome_timer > 0.0f);
    Bullet shell;
    shell.kind = BulletKind::EnemyOrbBig;
    shell.pos = w.player().position() + Vec2{0.0f, -30.0f};
    shell.vel = {0.0f, 100.0f};
    shell.fuse = 0.5f;
    w.add_bullet(shell);
    for (int i = 0; i < ticks_for(0.6f); ++i) {
        safe_tick(w);
    }
    REQUIRE(w.bullets().size() == 1);
    CHECK(w.bullets()[0].kind == BulletKind::Flak);
    CHECK(w.bullets()[0].fuse == 0.0f);
}
