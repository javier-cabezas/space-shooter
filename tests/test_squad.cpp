// The squadron beside you in Tryouts and Victory Lap, and what those two ask for: painted targets, Bear and
// his shield, the count against Tanaka, the captain of the raiders and the lights of Kane's show.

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
using Phase = World::WavePhase;

const MissionSpec& spec_of(std::string_view id) {
    const MissionSpec* spec = find_mission(id);
    REQUIRE(spec != nullptr);
    return *spec;
}

/// One act of a mission with no enemies coming, for setting up exact scenes.
World scene(std::string_view id, int act, Hull hull = Hull::Lance) {
    World w(hull, 11);
    w.set_auto_restart(false);
    if (act == 0) {
        w.begin_mission(spec_of(id));
    } else {
        w.resume_mission(spec_of(id), {.act = act});
    }
    w.set_spawning(false);
    w.background().asteroids().clear();
    return w;
}

void tick(World& w) {
    w.background().asteroids().clear();
    w.tick({});
}

/// `safe` keeps the ship from harm meanwhile.
void run(World& w, float seconds, bool safe = true) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        if (safe) {
            w.player().make_invulnerable(0.05f);
        }
        tick(w);
    }
}

void shoot(World& w, Vec2 pos, float damage = 1000.0f, int wing = -1) {
    Bullet b;
    b.pos = pos;
    b.radius = 4.0f;
    b.damage = damage;
    b.wing = wing;
    b.charges_special = wing < 0;
    w.add_bullet(b);
}

void enemy_shot(World& w, Vec2 pos) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = pos;
    b.vel = {0.0f, 240.0f};
    w.add_bullet(b);
}

Wingman& wing(World& w, Wing who) {
    auto& squad = w.mission()->squad;
    const auto it = std::ranges::find(squad, who, &Wingman::who);
    REQUIRE(it != squad.end());
    return *it;
}

/// Bear's act with him in his place, and the ship where it is no company.
World with_bear() {
    World w = scene("tryouts", 1);
    w.player().teleport({40.0f, 860.0f}, World::play_bounds());
    run(w, 4.0f);
    REQUIRE(w.mission()->escorted() != nullptr);
    return w;
}

void beside_bear(World& w) { w.player().teleport(wing(w, Wing::Bear).pos + Vec2{0.0f, 50.0f}, World::play_bounds()); }

/// Destroys whatever comes until the script of the wave has run out.
void until_clearing(World& w) {
    w.set_spawning(true);
    for (int i = 0; i < 120 * 120 && w.wave().phase != Phase::Clearing; ++i) {
        for (const Enemy& e : w.enemies()) {
            if (e.targetable()) {
                shoot(w, e.pos);
            }
        }
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    REQUIRE(w.wave().phase == Phase::Clearing);
}

/// Whoever is aboard for wave `n` of the script.
std::vector<Wing> roll_call(World& w, int n) {
    w.start_wave(n);
    std::vector<Wing> here;
    for (const Wing who : {Wing::Tanaka, Wing::Bear, Wing::Hale}) {
        if (w.mission()->wingman(who) != nullptr) {
            here.push_back(who);
        }
    }
    return here;
}

/// The captain of the raiders alone on the field, in his place.
Enemy& captain(World& w) {
    w.spawn_enemy(EnemyKind::Captain, {300.0f, -50.0f});
    for (int i = 0; i < 1200 && w.enemies().front().pos.y < World::kCaptainLine; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    REQUIRE(w.enemies().front().pos.y == World::kCaptainLine);
    return w.enemies().front();
}

/// Until he starts to mark his dive, with the ship held at `ship`.
void until_dive(World& w, Vec2 ship) {
    for (int i = 0; i < 120 * 20 && w.enemies().front().dive != Enemy::Dive::Warning; ++i) {
        w.player().teleport(ship, World::play_bounds());
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    REQUIRE(w.enemies().front().dive == Enemy::Dive::Warning);
}

}  // namespace

// ---------------------------------------------------------------- what the missions say

TEST_CASE("an act's tasks and the squadron's waves fit the script") {
    for (const MissionSpec& m : missions()) {
        INFO(m.id);
        CHECK((m.tasks.empty() || m.tasks.size() == m.acts.size()));
        for (std::size_t i = 0; i < m.squad.size(); ++i) {
            const WingPlan& p = m.squad[i];
            CHECK(p.first_wave >= 1);
            CHECK(p.last_wave >= p.first_wave);
            CHECK(p.last_wave <= static_cast<int>(m.waves.size()));
            for (std::size_t j = 0; j < i; ++j) {  // nobody is there twice
                CHECK((m.squad[j].who != p.who || m.squad[j].last_wave < p.first_wave));
            }
        }
        for (std::size_t a = 0; a < m.tasks.size(); ++a) {
            const int first = m.acts[a].first_wave;
            const int last = a + 1 < m.acts.size() ? m.acts[a + 1].first_wave - 1 : static_cast<int>(m.waves.size());
            const auto there = [&](Wing who) {
                return std::ranges::any_of(m.squad, [&](const WingPlan& p) { return p.who == who && p.first_wave <= first && p.last_wave >= last; });
            };
            CHECK((!m.tasks[a].escort || there(Wing::Bear)));
            CHECK((!m.tasks[a].contest || there(Wing::Tanaka)));
            CHECK(m.tasks[a].lights <= 2 * (last - first + 1));  // two come with each wave
        }
    }
}

TEST_CASE("the squadron joins and leaves with the waves of the script") {
    World w = scene("tryouts", 0);
    CHECK(roll_call(w, 2).empty());
    CHECK(roll_call(w, 3) == std::vector{Wing::Bear});
    CHECK(roll_call(w, 5) == std::vector{Wing::Bear});
    CHECK(roll_call(w, 6) == std::vector{Wing::Tanaka});
    CHECK(roll_call(w, 7) == std::vector{Wing::Tanaka, Wing::Bear});  // though Bear may still be on his way out
    CHECK(std::ranges::count(w.mission()->squad, Wing::Bear, &Wingman::who) == 1);
    CHECK(roll_call(w, 10) == std::vector{Wing::Tanaka, Wing::Bear, Wing::Hale});
    World lap = scene("victory_lap", 0);
    CHECK(roll_call(lap, 3) == std::vector{Wing::Tanaka, Wing::Bear});
    CHECK(roll_call(lap, 4) == std::vector{Wing::Tanaka, Wing::Hale});
    CHECK(roll_call(lap, 7).empty());  // Kane is yours alone
    run(lap, 4.0f);
    CHECK(lap.mission()->squad.empty());
}

TEST_CASE("the squadron stays on the field and out of the ship's way, and leaves with it once the mission is won") {
    World w = scene("tryouts", 3);
    w.start_wave(10);
    run(w, 4.0f);
    for (const float x : {5.0f, 300.0f, 595.0f}) {
        INFO("ship at " << x);
        w.spawn_enemy(EnemyKind::Tank, {x, 90.0f});
        for (int i = 0; i < 120 * 5; ++i) {
            w.player().teleport({x, 640.0f}, World::play_bounds());
            w.player().make_invulnerable(0.05f);
            tick(w);
            for (const Wingman& m : w.mission()->squad) {
                CHECK(m.pos.x >= 0.0f);
                CHECK(m.pos.x <= World::kWidth);
                CHECK(m.pos.y > 400.0f);
                if (i > 240) {
                    CHECK((m.pos - w.player().position()).length() > 30.0f);
                }
            }
        }
        w.enemies().clear();
    }
    until_clearing(w);
    for (int i = 0; i < 120 * 20 && !w.mission_won(); ++i) {
        for (const Enemy& e : w.enemies()) {
            shoot(w, e.pos);
        }
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    REQUIRE(w.mission_won());
    CHECK(w.mission()->squad.size() == 3);
    run(w, MissionState::kBurnAt + 1.4f);
    CHECK(w.mission()->squad.empty());
}

TEST_CASE("what the squadron shoots down is theirs, and never charges the ship") {
    World w = scene("tryouts", 2);
    run(w, 3.0f);
    w.mission()->squad.clear();
    w.mission()->squad.emplace_back().who = Wing::Tanaka;
    w.mission()->squad.back().pos = {30.0f, 560.0f};
    w.spawn_enemy(EnemyKind::Drone, {300.0f, 300.0f});
    w.spawn_enemy(EnemyKind::Drone, {400.0f, 300.0f});
    shoot(w, w.enemies()[0].pos, 1000.0f, static_cast<int>(Wing::Tanaka));
    tick(w);
    shoot(w, w.enemies().back().pos);
    tick(w);
    CHECK(w.mission()->own_kills == 1);
    CHECK(wing(w, Wing::Tanaka).kills == 1);
    // And on her own, with one right above her.
    const float charge = w.loadout().special_charge;
    w.enemies().clear();
    w.spawn_enemy(EnemyKind::Drone, {wing(w, Wing::Tanaka).pos.x, 200.0f});
    run(w, 2.0f);
    CHECK(wing(w, Wing::Tanaka).kills == 2);
    CHECK(w.mission()->own_kills == 1);
    CHECK(w.loadout().special_charge == charge);
}

// ---------------------------------------------------------------- Wren's targets

TEST_CASE("the targets come from every side, and each crosses the field and is gone") {
    World w = scene("tryouts", 0);
    bool down = false;
    bool up = false;
    bool left = false;
    bool right = false;
    std::size_t most = 0;
    w.set_spawning(true);
    for (int i = 0; i < 120 * 60; ++i) {
        w.enemies().clear();
        w.player().make_invulnerable(0.05f);
        tick(w);
        for (const Target& t : w.mission()->targets) {
            down = down || t.vel.y > 0.0f;
            up = up || t.vel.y < 0.0f;
            left = left || t.vel.x < 0.0f;
            right = right || t.vel.x > 0.0f;
            CHECK(t.rising == (t.vel.y < 0.0f));
            if (t.wait <= 0.0f) {
                CHECK(t.pos.x > -60.0f);
                CHECK(t.pos.x < World::kWidth + 60.0f);
                CHECK(t.pos.y > -60.0f);
                CHECK(t.pos.y < World::kHeight + 60.0f);
            }
        }
        most = std::max(most, w.mission()->targets.size());
    }
    CHECK((down && up && left && right));
    CHECK(most <= 14);
    CHECK(w.mission()->targets_hit == 0);  // they don't count by themselves
}

TEST_CASE("the first act doesn't end before its targets are hit, and then it does") {
    World w = scene("tryouts", 0);
    w.start_wave(2);
    until_clearing(w);
    run(w, 30.0f);
    CHECK(w.wave().number == 2);
    CHECK(w.wave().phase == Phase::Clearing);
    CHECK_FALSE(w.mission()->targets.empty());  // more of them come for as long as it takes
    const int wanted = w.mission()->task().targets;
    for (int i = 0; i < 120 * 90 && w.mission()->targets_wanted(); ++i) {
        for (const Target& t : w.mission()->targets) {
            if (t.on_screen()) {
                shoot(w, t.pos);
                break;
            }
        }
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    CHECK(w.mission()->targets_hit == wanted);
    w.enemies().clear();
    run(w, 5.0f);
    CHECK(w.wave().number == 3);
    CHECK(w.mission()->act == 1);
}

TEST_CASE("only the ship's own shots, beams and bombs hit a target") {
    World w = scene("tryouts", 0);
    const auto put = [&] {
        w.mission()->targets.clear();
        w.mission()->targets.emplace_back().pos = {300.0f, 300.0f};
    };
    put();
    shoot(w, {300.0f, 300.0f}, 10.0f, static_cast<int>(Wing::Bear));
    enemy_shot(w, {300.0f, 300.0f});
    tick(w);
    CHECK(w.mission()->targets_hit == 0);
    run(w, 0.5f);
    CHECK(w.mission()->targets_hit == 0);
    shoot(w, {300.0f, 300.0f}, 0.1f);  // however weak
    tick(w);
    CHECK(w.mission()->targets_hit == 1);
    put();
    PlayerInput bomb;
    bomb.bomb = true;
    w.tick(bomb);
    run(w, 1.5f);
    CHECK(w.mission()->targets_hit == 2);
    put();
    w.mission()->targets[0].wait = 1.0f;  // not here yet
    shoot(w, {300.0f, 300.0f});
    tick(w);
    CHECK(w.mission()->targets_hit == 2);
    // The Rail Lance, straight up at one and with another beside it.
    put();
    w.mission()->targets[0].pos = {180.0f, 300.0f};  // away from the shot that is still there
    w.mission()->targets.emplace_back().pos = {420.0f, 300.0f};
    w.player().teleport({180.0f, 800.0f}, World::play_bounds());
    w.loadout().special_charge = 1.0f;
    PlayerInput lance;
    lance.special = true;
    for (int i = 0; i < static_cast<int>(w.lance_charge_seconds() * 120.0f) + 5; ++i) {
        w.tick(lance);
    }
    tick(w);
    REQUIRE(w.specials().beam_timer > 0.0f);
    CHECK(w.mission()->targets_hit == 3);
    REQUIRE(w.mission()->targets.size() == 1);
    CHECK(w.mission()->targets[0].pos.x == 420.0f);
}

TEST_CASE("the targets last for both waves of their act, and only the second one waits for them") {
    World w = scene("tryouts", 0);
    until_clearing(w);
    REQUIRE(w.wave().number == 1);
    REQUIRE(w.mission()->targets_wanted());
    w.enemies().clear();
    run(w, 1.0f);
    CHECK(w.wave().number == 2);
    CHECK(w.mission()->act == 0);
    CHECK(w.mission()->targets_wanted());
    until_clearing(w);
    w.enemies().clear();
    run(w, 20.0f);
    CHECK(w.wave().number == 2);
    CHECK_FALSE(w.mission()->targets.empty());
}

TEST_CASE("the banner of Tryouts asks for the targets, and the map for the ten waves") {
    CHECK(opening_objective(spec_of("tryouts")) == spec_of("tryouts").acts[0].objective);
    CHECK(mission_objective(spec_of("tryouts")) == "SURVIVE 10 WAVES");
    for (const std::string_view id : {"home_field", "special_delivery", "fill_her_up", "late_for_dinner", "victory_lap"}) {
        CHECK(opening_objective(spec_of(id)) == mission_objective(spec_of(id)));
    }
}

TEST_CASE("an answer on the radio is heard out as the next wave begins, and what that opens with follows") {
    World w = scene("tryouts", 1);
    w.mission()->squad.clear();
    w.mission()->radio = cue_call("tryouts", Cue::ShieldDown);
    w.mission()->radio_age = 0.0f;
    w.mission()->radio_cue = true;
    w.start_wave(5);
    CHECK(w.mission()->radio == cue_call("tryouts", Cue::ShieldDown));
    run(w, MissionState::kRadioSeconds + 0.1f);
    CHECK(w.mission()->radio == radio_call("tryouts", 5));
    w.start_wave(4);  // and what isn't an answer isn't
    CHECK(w.mission()->radio == nullptr);
    run(w, 7.0f);
    CHECK(w.mission()->radio == nullptr);

    World lap = scene("victory_lap", 1);
    lap.start_wave(5);
    lap.start_wave(6);
    run(lap, ShowLight::kArriveSeconds + 0.1f);
    for (int i = 0; i < 6; ++i) {
        shoot(lap, lap.mission()->lights[0].pos);
        tick(lap);
    }
    lap.start_wave(7);  // even as Kane comes
    CHECK(lap.mission()->radio == cue_call("victory_lap", Cue::LightsOut));
}

TEST_CASE("a line that waits its turn on the radio isn't said once the mission is lost") {
    World w = with_bear();
    w.mission()->radio = cue_call("tryouts", Cue::ShieldDown);
    w.mission()->radio_age = MissionState::kRadioSeconds - 1.0f;
    w.mission()->radio_cue = true;
    w.start_wave(5);
    REQUIRE(w.mission()->radio_next != nullptr);
    wing(w, Wing::Bear).shield_down = true;
    wing(w, Wing::Bear).hull = 1;
    enemy_shot(w, wing(w, Wing::Bear).pos);
    tick(w);
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    for (int i = 0; i < 120 * 4; ++i) {
        CHECK(w.mission()->radio == nullptr);
        tick(w);
    }
}

TEST_CASE("nothing gets at the ship at the edge of Bear's shield, even if it moves fast") {
    World w = with_bear();
    const Wingman& bear = wing(w, Wing::Bear);
    run(w, 0.1f, false);  // nothing else protects the ship
    // Right at the edge, and a shot that would be past it in one tick.
    w.player().teleport(bear.pos + Vec2{0.0f, -Wingman::kShieldRadius + 1.0f}, World::play_bounds());
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = w.player().position() + Vec2{0.0f, -12.0f};
    b.vel = {0.0f, 1200.0f};
    w.add_bullet(b);
    tick(w);
    CHECK(w.mission()->hull_hits == 0);
    CHECK(w.lives() == 3);
    CHECK(bear.shield < Wingman::kShield);
}

// ---------------------------------------------------------------- Bear's shield

TEST_CASE("Bear's shield stops what would hit the ship inside it, and charges only in company") {
    World w = with_bear();
    Wingman& bear = wing(w, Wing::Bear);
    enemy_shot(w, bear.pos + Vec2{0.0f, -Wingman::kShieldRadius + 3.0f});
    tick(w);
    CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.dead && !b.from_player(); }));
    CHECK(bear.shield == Wingman::kShield - 1.0f);
    CHECK(bear.hull == Wingman::kHull);
    run(w, 3.0f);
    CHECK(bear.shield == Wingman::kShield - 1.0f);  // nobody is near
    beside_bear(w);
    run(w, 1.0f);
    CHECK(bear.shield == Wingman::kShield);
    shoot(w, bear.pos);  // and the ship's own go through
    tick(w);
    CHECK(bear.shield == Wingman::kShield);
}

TEST_CASE("without its shield Bear's ship is hit, until the shield is back") {
    World w = with_bear();
    Wingman& bear = wing(w, Wing::Bear);
    bear.shield = 0.5f;
    enemy_shot(w, bear.pos + Vec2{0.0f, -60.0f});
    tick(w);
    REQUIRE(bear.shield_down);
    CHECK(w.mission()->radio == cue_call("tryouts", Cue::ShieldDown));
    CHECK(bear.hull == Wingman::kHull);
    enemy_shot(w, bear.pos + Vec2{60.0f, 0.0f});  // passes him by now
    run(w, 0.6f);
    CHECK(bear.hull == Wingman::kHull);
    enemy_shot(w, bear.pos);
    tick(w);
    CHECK(bear.hull == Wingman::kHull - 1);
    for (int i = 0; i < 1200 && bear.shield_down; ++i) {
        beside_bear(w);
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    CHECK_FALSE(bear.shield_down);
    CHECK(bear.shield >= Wingman::kShield * Wingman::kShieldBack);
}

TEST_CASE("light ones break up on Bear's shield, and heavy ones wear it down a little at a time") {
    World w = with_bear();
    Wingman& bear = wing(w, Wing::Bear);
    w.spawn_enemy(EnemyKind::Drone, bear.pos + Vec2{0.0f, -40.0f});
    tick(w);
    CHECK((w.enemies().empty() || w.enemies()[0].dead));
    CHECK(bear.shield == Wingman::kShield - 2.0f);
    w.enemies().clear();
    w.spawn_enemy(EnemyKind::Tank, bear.pos + Vec2{0.0f, -40.0f});
    for (int i = 0; i < 60; ++i) {
        w.enemies()[0].pos = bear.pos + Vec2{0.0f, -40.0f};
        w.enemies()[0].fire_timer = 5.0f;
        tick(w);
    }
    CHECK(bear.shield < Wingman::kShield - 2.0f);
    CHECK(bear.shield >= Wingman::kShield - 5.0f);  // half a second of contact, not sixty hits
}

TEST_CASE("losing Bear loses the mission, once, and only in his act") {
    World w = with_bear();
    wing(w, Wing::Bear).shield_down = true;
    wing(w, Wing::Bear).hull = 1;
    enemy_shot(w, wing(w, Wing::Bear).pos);
    enemy_shot(w, wing(w, Wing::Bear).pos);
    tick(w);
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == MissionState::Loss::BearDown);
    CHECK(w.mission()->squad.empty());
    run(w, 6.0f);
    CHECK(w.run_finished());

    World later = scene("tryouts", 3);
    run(later, 4.0f);
    const Vec2 at = wing(later, Wing::Bear).pos;
    for (int i = 0; i < 60; ++i) {
        enemy_shot(later, at);
    }
    run(later, 0.2f);
    CHECK(later.mission()->outcome == Outcome::Flying);
    CHECK(wing(later, Wing::Bear).hull == Wingman::kHull);
}

TEST_CASE("Bear draws the fire of those who are closer to him") {
    const auto aims_left = [](Vec2 ship_from_bear) {
        World w = with_bear();
        const Wingman& bear = wing(w, Wing::Bear);
        w.player().teleport(bear.pos + ship_from_bear, World::play_bounds());
        w.spawn_enemy(EnemyKind::Fighter, {bear.pos.x, 300.0f});
        w.enemies()[0].fire_timer = 0.0f;
        w.enemies()[0].vel = {};
        for (int i = 0; i < 240; ++i) {
            tick(w);
            for (const Bullet& b : w.bullets()) {
                if (!b.from_player() && !b.dead) {
                    return b.vel.x < -30.0f;
                }
            }
        }
        FAIL("it never fired");
        return false;
    };
    CHECK_FALSE(aims_left({-280.0f, 300.0f}));  // the ship is far off to the left, and he is right under it
    CHECK(aims_left({-120.0f, -180.0f}));
}

// ---------------------------------------------------------------- the count

TEST_CASE("the bonus is for shooting down more than Tanaka does") {
    for (const auto& [own, hers, won] : {std::tuple{11, 10, true}, std::tuple{10, 10, false}, std::tuple{9, 10, false}}) {
        INFO(own << " to " << hers);
        World w = scene("tryouts", 2);
        run(w, 1.0f);
        w.mission()->own_kills = own;
        wing(w, Wing::Tanaka).kills = hers;
        w.start_wave(7);
        CHECK(w.mission()->bonus_missed != won);
        CHECK(w.mission()->radio == cue_call("tryouts", won ? Cue::CountWon : Cue::CountLost));
        // Nothing counts afterwards.
        w.spawn_enemy(EnemyKind::Drone, {300.0f, 300.0f});
        shoot(w, {300.0f, 300.0f});
        tick(w);
        CHECK(w.mission()->own_kills == own);
    }
}

// ---------------------------------------------------------------- the captain

TEST_CASE("the last wave of Tryouts waits for the captain, who never leaves") {
    World w = scene("tryouts", 3);
    w.start_wave(10);
    until_clearing(w);
    w.enemies().clear();
    captain(w);
    for (int i = 0; i < 120 * 60; ++i) {
        w.player().teleport({300.0f, 860.0f}, World::play_bounds());
        w.player().make_invulnerable(0.05f);
        w.mission()->squad.clear();  // who would shoot him down
        tick(w);
        REQUIRE(w.enemies().size() == 1);
        CHECK(w.enemies()[0].pos.x > 0.0f);
        CHECK(w.enemies()[0].pos.x < World::kWidth);
        CHECK(w.enemies()[0].pos.y <= World::kCaptainBottom + 5.0f);
    }
    CHECK(w.mission()->outcome == Outcome::Flying);
    shoot(w, w.enemies()[0].pos, 100000.0f);
    run(w, 3.0f);
    CHECK(w.mission_won());
}

TEST_CASE("the captain dives where the ship was a moment before, wherever that is") {
    for (const float x : {5.0f, 300.0f, 595.0f}) {
        INFO("ship at " << x);
        World w = scene("tryouts", 0);
        w.mission()->target_timer = 1000.0f;
        captain(w);
        until_dive(w, {x, 800.0f});
        run(w, World::kCaptainTrackSeconds + 0.05f);
        const float column = w.enemies()[0].anchor_x;
        CHECK(std::abs(column - x) <= 60.0f);
        CHECK(column >= 60.0f);
        CHECK(column <= World::kWidth - 60.0f);
        w.player().teleport({World::kWidth - x + (x == 300.0f ? 150.0f : 0.0f), 800.0f}, World::play_bounds());
        float lowest = 0.0f;
        for (int i = 0; i < 120 * 6 && (lowest < 700.0f || w.enemies()[0].dive != Enemy::Dive::None); ++i) {
            w.player().make_invulnerable(0.05f);
            tick(w);
            const Enemy& e = w.enemies()[0];
            if (e.dive == Enemy::Dive::Down) {
                CHECK(e.pos.x == column);  // too late to change his mind
            }
            lowest = std::max(lowest, e.pos.y);
        }
        CHECK(lowest >= World::kCaptainBottom);
        CHECK(w.enemies()[0].pos.y == World::kCaptainLine);
    }
}

TEST_CASE("sitting right in front of the captain brings his dive, not peace") {
    World w = scene("tryouts", 0);
    captain(w);
    int ticks = 0;
    for (; ticks < 120 * 4 && w.enemies()[0].dive == Enemy::Dive::None; ++ticks) {
        w.player().teleport(w.enemies()[0].pos + Vec2{0.0f, 90.0f}, World::play_bounds());
        w.player().make_invulnerable(0.05f);
        tick(w);
    }
    CHECK(ticks < 120 * 3);
}

// ---------------------------------------------------------------- Kane's show

TEST_CASE("Kane goes by as his show starts, and not again on a retry of a later act") {
    World w = scene("victory_lap", 0);
    CHECK_FALSE(w.mission()->flyby().has_value());
    float last = -1000.0f;
    int seen = 0;
    for (int i = 0; i < 120 * 10; ++i) {
        w.player().make_invulnerable(0.05f);
        tick(w);
        if (const auto at = w.mission()->flyby()) {
            CHECK(at->x > last);
            last = at->x;
            ++seen;
        }
    }
    CHECK(seen > 120 * 4);
    CHECK(last > World::kWidth);
    World again = scene("victory_lap", 1);
    for (int i = 0; i < 120 * 8; ++i) {
        CHECK_FALSE(again.mission()->flyby().has_value());
        again.player().make_invulnerable(0.05f);
        tick(again);
    }
    World elsewhere = scene("tryouts", 0);
    run(elsewhere, 2.0f);
    CHECK_FALSE(elsewhere.mission()->flyby().has_value());
}

TEST_CASE("two lights come with each wave of their act, one to a side") {
    World w = scene("victory_lap", 1);
    CHECK(w.mission()->lights.size() == 2);
    w.start_wave(5);
    CHECK(w.mission()->lights.size() == 4);
    w.start_wave(6);
    REQUIRE(w.mission()->lights.size() == 6);
    run(w, ShowLight::kArriveSeconds + 0.1f);
    for (std::size_t i = 0; i < 6; ++i) {
        const ShowLight& a = w.mission()->lights[i];
        CHECK(a.there());
        CHECK((a.pos.x < World::kWidth * 0.5f) == (i % 2 == 0));
        for (std::size_t j = 0; j < i; ++j) {
            CHECK((a.pos - w.mission()->lights[j].pos).length() > 2.0f * ShowLight::kRadius);
        }
    }
}

TEST_CASE("staying in a light brings a volley, and leaving it in time does not") {
    World w = scene("victory_lap", 1);
    run(w, ShowLight::kArriveSeconds + 0.2f);
    w.mission()->squad.clear();
    w.mission()->lights.resize(1);
    ShowLight& light = w.mission()->lights[0];
    const auto hold = [&](Vec2 ship, float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
            w.player().teleport(ship, World::play_bounds());
            tick(w);
        }
    };
    light.pool = {300.0f, 700.0f};
    hold({300.0f, 700.0f}, ShowLight::kHoldSeconds - 0.1f);
    CHECK(light.held > 1.0f);
    CHECK(w.mission()->hull_hits == 0);
    hold({30.0f, 860.0f}, 0.6f);
    CHECK(light.held < 0.5f);
    CHECK(w.mission()->hull_hits == 0);
    const int shield = w.loadout().shield_hits;
    light.pool = {300.0f, 700.0f};
    hold({300.0f, 700.0f}, ShowLight::kHoldSeconds + 0.1f);
    CHECK((w.mission()->hull_hits > 0 || w.loadout().shield_hits != shield));
    CHECK_FALSE(light.lit());  // and then it is dark for a while
    hold({300.0f, 860.0f}, ShowLight::kDarkSeconds);
    CHECK(light.lit());
}

TEST_CASE("only the ship puts the lights out, and the last one is noticed") {
    World w = scene("victory_lap", 1);
    w.start_wave(5);
    w.start_wave(6);
    run(w, ShowLight::kArriveSeconds + 0.1f);
    shoot(w, w.mission()->lights[0].pos, 1000.0f, static_cast<int>(Wing::Hale));
    tick(w);
    run(w, 0.5f);
    CHECK(w.mission()->lights_out == 0);
    const std::uint64_t score = w.score();
    for (int i = 1; i <= 6; ++i) {
        CHECK(w.mission()->radio != cue_call("victory_lap", Cue::LightsOut));
        shoot(w, w.mission()->lights[0].pos);
        tick(w);
        CHECK(w.mission()->lights_out == i);
    }
    CHECK(w.mission()->lights.empty());
    CHECK(w.score() == score + 6 * ShowLight::kScore);
    CHECK(w.mission()->radio == cue_call("victory_lap", Cue::LightsOut));
    w.start_wave(7);
    CHECK(w.mission()->lights_left == 0);
    CHECK_FALSE(w.mission()->bonus_missed);
}

TEST_CASE("the lights left on go off with Kane and join in his spotlights, on a retry too") {
    // Every two of them bring one more spotlight, and three are the most.
    std::size_t without = 0;
    for (const auto& [left, extra] : {std::pair{0, 0}, std::pair{1, 1}, std::pair{2, 1}, std::pair{3, 2}, std::pair{6, 3}}) {
        INFO(left << " left on");
        World w = scene("victory_lap", 1);
        w.mission()->lights_out = 6 - left;
        w.start_wave(5);
        w.start_wave(6);
        run(w, 2.5f);
        w.start_wave(7);
        CHECK(w.mission()->lights_left == left);
        CHECK(w.mission()->bonus_missed == (left > 0));
        CHECK((w.mission()->radio == cue_call("victory_lap", Cue::LightsLeft)) == (left > 0));
        REQUIRE(w.checkpoint().has_value());
        CHECK(w.checkpoint()->lights_left == left);
        run(w, 3.0f);
        CHECK(w.mission()->lights.empty());

        World again(Hull::Lance, 11);
        again.set_auto_restart(false);
        again.resume_mission(spec_of("victory_lap"), *w.checkpoint());
        std::size_t most = 0;
        for (int i = 0; i < 120 * 60; ++i) {
            again.player().make_invulnerable(0.05f);
            tick(again);
            if (again.boss()) {
                most = std::max(most, again.boss()->spotlights.size());
            }
        }
        if (left == 0) {
            without = most;
            CHECK(without >= 1);
            CHECK(without <= 3);
        }
        CHECK(most == without + static_cast<std::size_t>(extra));
    }
}
