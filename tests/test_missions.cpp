#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <string>
#include <string_view>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/demo_pilot.hpp"
#include "game/game.hpp"
#include "game/mission.hpp"
#include "game/world.hpp"

using namespace shooter;

namespace {

using Screen = Game::Screen;
using Action = Game::Action;
using Row = Game::HangarRow;
using Outcome = MissionState::Outcome;
using Loss = MissionState::Loss;

const MissionSpec& mission_of(MissionKind kind) {
    const auto it = std::ranges::find(missions(), kind, &MissionSpec::kind);
    REQUIRE(it != missions().end());
    return *it;
}

/// A mission with nothing on the field and no waves coming, for setting up exact scenes.
World quiet(MissionKind kind, bool loot = false) {
    World w(Hull::Lance, 11);
    w.set_auto_restart(false);
    w.set_loot(loot);
    w.set_cargo_room(24);
    w.begin_mission(mission_of(kind));
    w.set_spawning(false);
    w.background().asteroids().clear();
    return w;
}

void run(World& w, float seconds, const PlayerInput& in = {}) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        w.background().asteroids().clear();
        w.tick(in);
    }
}

void enemy_shot(World& w, Vec2 pos) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = pos;
    w.add_bullet(b);
}

/// Destroys whatever is on the field each tick, so the script runs through at its own pace.
void sweep_until_over(World& w) {
    for (int guard = 0; guard < 120 * 900 && w.mission()->outcome == Outcome::Flying; ++guard) {
        for (const Enemy& e : w.enemies()) {
            if (e.targetable()) {
                Bullet b;
                b.pos = e.pos;
                b.radius = 60.0f;
                b.damage = 1000.0f;
                w.add_bullet(b);
            }
        }
        if (w.boss() && w.boss()->targetable()) {
            Bullet b;
            b.pos = w.boss()->pos;
            b.radius = 60.0f;
            b.damage = 1000.0f;
            w.add_bullet(b);
        }
        w.player().make_invulnerable(1.0f);
        w.tick({});
    }
}

PlayerInput fire() {
    PlayerInput in;
    in.fire = in.fire_pressed = true;
    return in;
}

void tap(Game& game, const PlayerInput& in) {
    game.tick(in);
    game.tick({});
}

void press(Game& game, bool PlayerInput::* button) {
    PlayerInput in;
    in.*button = true;
    tap(game, in);
}

/// A game in the hangar of its one pilot.
Game in_hangar() {
    Game::Options options;
    options.seed = 4;
    options.roster.pilots[0] = new_pilot(Hull::Lance, "TEST");
    Game game(options);
    tap(game, fire());
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Hangar);
    return game;
}

/// On the mission screen, with `kind`'s mission highlighted.
Game on_missions(MissionKind kind) {
    Game game = in_hangar();
    while (game.hangar_row() != Row::Missions) {
        press(game, &PlayerInput::up_pressed);
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Missions);
    while (game.highlighted_mission().kind != kind) {
        press(game, &PlayerInput::down_pressed);
    }
    return game;
}

void choose(Game& game, Action action) {
    for (int i = 0; i < 80; ++i) {
        game.tick({});  // the result menu takes a moment to appear
    }
    for (int guard = 0; guard < 6 && game.menu()[static_cast<std::size_t>(game.cursor())] != action; ++guard) {
        press(game, &PlayerInput::down_pressed);
    }
    REQUIRE(game.menu()[static_cast<std::size_t>(game.cursor())] == action);
    tap(game, fire());
}

/// Fills both rings of a Hold mission and waits for the result screen.
void win_hold(Game& game) {
    for (HoldRing& ring : game.world().mission()->rings) {
        ring.held = 1000.0f;
    }
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
        game.tick({});
    }
    REQUIRE(game.screen() == Screen::GameOver);
}

void lose_defend(Game& game) {
    game.world().mission()->station.hp = 0;
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
        game.tick({});
    }
    REQUIRE(game.screen() == Screen::GameOver);
}

}  // namespace

// ---------------------------------------------------------------- the scripts

TEST_CASE("every mission is complete and can be found by its id") {
    constexpr std::string_view kFont = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -:.+%/<>_?!";
    const auto drawable = [&](std::string_view text) { return text.find_first_not_of(kFont) == std::string_view::npos; };
    std::set<std::string_view> ids;
    std::set<MissionKind> kinds;
    for (const MissionSpec& m : missions()) {
        INFO(m.id);
        CHECK(ids.insert(m.id).second);
        kinds.insert(m.kind);
        CHECK(find_mission(m.id) == &m);
        CHECK_FALSE(m.name.empty());
        CHECK_FALSE(m.briefing.empty());
        CHECK(drawable(m.name));
        CHECK(drawable(m.briefing));
        CHECK(drawable(m.boss_name));
        CHECK(drawable(mission_objective(m)));
        CHECK(mission_objective(m).size() <= 41);  // one line of the banner, at its text size
        CHECK_FALSE(mission_kind_name(m.kind).empty());
        CHECK(m.xp > 0);
        CHECK((m.kind == MissionKind::Defend) == (m.station_hp > 0));
        CHECK((m.kind == MissionKind::Catch) == (m.tabs_needed > 0));
        CHECK((m.kind == MissionKind::Hold) == (m.ring_seconds > 0.0f));
        CHECK((m.kind == MissionKind::Race) == (m.clock > 0.0f));
        CHECK((m.kind == MissionKind::Boss) == !m.boss_name.empty());
        if (m.kind == MissionKind::Catch) {
            // Enough is thrown that a good third can be missed.
            CHECK(m.regulars * (Regular::kThrows - Regular::kBills) * 2 >= m.tabs_needed * 3);
        }
    }
    CHECK(kinds.size() == 6);
    CHECK(find_mission("no_such_mission") == nullptr);
}

TEST_CASE("scripted formations fit on the field and boss waves only end a boss mission") {
    for (const MissionSpec& m : missions()) {
        INFO(m.id);
        REQUIRE_FALSE(m.waves.empty());
        for (std::size_t i = 0; i < m.waves.size(); ++i) {
            const MissionWave& wave = m.waves[i];
            INFO("wave " << i + 1);
            CHECK(wave.threat >= 1);
            CHECK(wave.boss == (m.kind == MissionKind::Boss && i + 1 == m.waves.size()));
            CHECK(wave.boss == wave.groups.empty());
            int breathers = 0;
            for (std::size_t g = 0; g < wave.groups.size(); ++g) {
                const WaveGroup& group = wave.groups[g];
                INFO("group " << g + 1);
                const float half = formation_half_width(group.formation);
                CHECK(group.x - half >= 0.0f);
                CHECK(group.x + half <= kFieldWidth);
                CHECK(group.delay >= 0.0f);
                breathers += group.breather ? 1 : 0;
                CHECK_FALSE((group.breather && g == 0));
                if (g > 0 && group.delay == 0.0f && !group.breather) {
                    // Two that enter together don't overlap.
                    const WaveGroup& other = wave.groups[g - 1];
                    CHECK(std::abs(group.x - other.x) >= half + formation_half_width(other.formation));
                }
            }
            CHECK(breathers <= 1);
        }
    }
}

TEST_CASE("a mission flies its script at the script's threat") {
    World w(Hull::Lance, 3);
    const MissionSpec& spec = mission_of(MissionKind::Boss);
    w.begin_mission(spec);
    CHECK(w.wave().number == 1);
    CHECK(w.wave().threat == spec.waves[0].threat);
    CHECK(w.wave().difficulty.enemy_hp == difficulty(spec.waves[0].threat).enemy_hp);
    REQUIRE(w.wave().plan.groups.size() == spec.waves[0].groups.size());
    CHECK(w.wave().plan.groups[1].formation == spec.waves[0].groups[1].formation);
    CHECK(w.wave().timer == World::kMissionIntroSeconds);  // time to read the objective

    World endless(Hull::Lance, 3);
    CHECK_FALSE(endless.mission().has_value());
    endless.start_wave(7);
    CHECK(endless.wave().threat == 7);
    CHECK(endless.wave().timer == World::kWaveIntroSeconds);
}

TEST_CASE("a repeating script starts over a little harder") {
    World w(Hull::Lance, 3);
    const MissionSpec& spec = mission_of(MissionKind::Hold);
    w.begin_mission(spec);
    w.start_wave(static_cast<int>(spec.waves.size()) + 1);
    CHECK(w.wave().plan.groups.size() == spec.waves[0].groups.size());
    CHECK(w.wave().threat == spec.waves[0].threat + 1);
}

// ---------------------------------------------------------------- winning and losing

TEST_CASE("clearing the last scripted wave wins, and the run ends soon after") {
    World w(Hull::Lance, 5);
    w.set_auto_restart(false);
    const MissionSpec& spec = mission_of(MissionKind::Waves);
    w.begin_mission(spec);
    sweep_until_over(w);
    CHECK(w.mission_won());
    CHECK(w.wave().number == static_cast<int>(spec.waves.size()));
    CHECK_FALSE(w.run_finished());
    CHECK_FALSE(w.game_over());
    CHECK_FALSE(w.dock_beacon().has_value());
    run(w, MissionState::kWonSeconds + 0.1f);
    CHECK(w.run_finished());
    CHECK(w.enemies().empty());
}

TEST_CASE("beating the boss wins a boss mission and its crates come aboard") {
    World w(Hull::Lance, 5);
    w.set_auto_restart(false);
    w.set_loot(true);
    w.set_cargo_room(24);
    w.begin_mission(mission_of(MissionKind::Boss));
    sweep_until_over(w);
    CHECK(w.mission_won());
    CHECK(w.bosses_defeated() == 1);
    CHECK(w.crates().empty());
    CHECK(w.found().size() >= 3);  // the boss's two and the mission's own
    CHECK_FALSE(w.dock_beacon().has_value());
}

TEST_CASE("winning pays the mission's reward once") {
    World w = quiet(MissionKind::Hold, true);
    const MissionSpec& spec = *w.mission()->spec;
    for (HoldRing& ring : w.mission()->rings) {
        ring.held = 1000.0f;
    }
    w.tick({});
    REQUIRE(w.mission_won());
    CHECK(w.xp() == spec.xp);
    CHECK(w.salvage() == spec.salvage);
    REQUIRE(w.found().size() == 1);
    CHECK(static_cast<int>(w.found()[0].rarity) >= static_cast<int>(Rarity::Tuned));
    run(w, 10.0f);
    CHECK(w.xp() == spec.xp);
    CHECK(w.found().size() == 1);
}

TEST_CASE("a full hold leaves the reward part behind, and a run with no pilot has none") {
    World full = quiet(MissionKind::Hold, true);
    full.set_cargo_room(0);
    World nobody = quiet(MissionKind::Hold, false);
    for (World* w : {&full, &nobody}) {
        for (HoldRing& ring : w->mission()->rings) {
            ring.held = 1000.0f;
        }
        w->tick({});
        REQUIRE(w->mission_won());
        CHECK(w->found().empty());
    }
}

TEST_CASE("nothing can hurt the ship once a mission is won") {
    World w = quiet(MissionKind::Hold);
    for (HoldRing& ring : w.mission()->rings) {
        ring.held = 1000.0f;
    }
    w.tick({});
    REQUIRE(w.mission_won());
    const int hp = w.player().hp();
    for (int i = 0; i < 240; ++i) {
        enemy_shot(w, w.player().position());
        w.tick({});
    }
    CHECK(w.player().hp() == hp);
}

TEST_CASE("losing the last ship loses the mission") {
    World w = quiet(MissionKind::Waves);
    for (int guard = 0; guard < 20000 && !w.game_over(); ++guard) {
        if (w.player().alive() && !w.player().invulnerable()) {
            enemy_shot(w, w.player().position());
        }
        w.tick({});
    }
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::ShipLost);
}

TEST_CASE("an unattended world flies the same mission again") {
    World w(Hull::Lance, 5);  // restarts by itself, as the demo does
    w.begin_mission(mission_of(MissionKind::Hold));
    for (HoldRing& ring : w.mission()->rings) {
        ring.held = 1000.0f;
    }
    run(w, MissionState::kWonSeconds + 0.5f);
    REQUIRE(w.mission().has_value());
    CHECK(w.mission()->outcome == Outcome::Flying);
    CHECK(w.mission()->rings[0].held < 1.0f);
    CHECK(w.wave().number == 1);
}

// ---------------------------------------------------------------- Defend

TEST_CASE("shots and ships that reach the station hurt it") {
    World w = quiet(MissionKind::Defend);
    const int full = w.mission()->station.max_hp;
    REQUIRE(w.mission()->station.hp == full);
    enemy_shot(w, {200.0f, kFieldHeight - 30.0f});
    w.tick({});
    CHECK(w.mission()->station.hp == full - 1);

    const auto score = w.score();
    w.spawn_enemy(EnemyKind::Tank, {400.0f, kFieldHeight - 60.0f});
    w.tick({});
    CHECK(w.mission()->station.hp == full - 6);
    CHECK(w.enemies().empty());
    CHECK(w.score() == score);  // it got through: nothing to be paid for
}

TEST_CASE("what passes beside the station, and the player's own shots, leave it alone") {
    World w = quiet(MissionKind::Defend);
    const int full = w.mission()->station.max_hp;
    enemy_shot(w, {60.0f, kFieldHeight - 30.0f});
    w.spawn_enemy(EnemyKind::Drone, {560.0f, kFieldHeight - 30.0f}, 0.0f);
    Bullet mine;
    mine.pos = {300.0f, kFieldHeight - 20.0f};
    w.add_bullet(mine);
    w.tick({});
    CHECK(w.mission()->station.hp == full);
}

TEST_CASE("losing the station loses the mission with the ship still flying") {
    World w = quiet(MissionKind::Defend);
    w.mission()->station.hp = 1;
    enemy_shot(w, {300.0f, kFieldHeight - 30.0f});
    w.tick({});
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::StationLost);
    CHECK(w.game_over());
    CHECK(w.player().alive());
    CHECK(w.lives() == World::kStartLives);
    run(w, World::kGameOverDelay + 0.1f);
    CHECK(w.run_finished());
}

// ---------------------------------------------------------------- Catch

TEST_CASE("a tab counts, a bill takes one back and neither goes below nothing") {
    World w = quiet(MissionKind::Catch);
    const auto drop = [&](bool bill) {
        Tab t;
        t.pos = w.player().position();
        t.anchor_x = t.pos.x;
        t.bill = bill;
        w.mission()->tabs.push_back(t);
        w.tick({});
    };
    drop(true);
    CHECK(w.mission()->caught == 0);
    drop(false);
    drop(false);
    CHECK(w.mission()->caught == 2);
    CHECK(w.salvage() == 2);
    drop(true);
    CHECK(w.mission()->caught == 1);
    CHECK(w.player().hp() == w.player().max_hp());  // it costs a tab, not the hull
}

TEST_CASE("each regular throws its tabs and one bill, all on the field") {
    World w = quiet(MissionKind::Catch);
    const MissionSpec& spec = *w.mission()->spec;
    const int all = spec.regulars * (Regular::kThrows - Regular::kBills);
    CHECK(w.mission()->tabs_left() == all);
    // Watch the first two fly past from a corner, where nothing lands on the ship.
    int most_bills = 0;
    std::size_t most = 0;
    for (int i = 0; i < 120 * 9; ++i) {
        w.player().teleport({16.0f, 860.0f}, World::play_bounds());
        w.tick({});
        const auto& tabs = w.mission()->tabs;
        most = std::max(most, tabs.size());
        most_bills = std::max(most_bills, static_cast<int>(std::ranges::count_if(tabs, &Tab::bill)));
        for (const Tab& t : tabs) {
            CHECK(t.pos.x > Tab::kRadius);
            CHECK(t.pos.x < kFieldWidth - Tab::kRadius);
        }
        CHECK(w.mission()->tabs_left() + w.mission()->caught <= all);
    }
    CHECK(most == static_cast<std::size_t>(Regular::kThrows));
    CHECK(most_bills == Regular::kBills);
}

TEST_CASE("the tab mission is won on the last tab and lost once too few are left") {
    World won = quiet(MissionKind::Catch);
    won.mission()->caught = won.mission()->spec->tabs_needed;
    won.tick({});
    CHECK(won.mission_won());

    World lost = quiet(MissionKind::Catch);
    lost.mission()->regulars_left = 1;
    lost.tick({});
    CHECK(lost.mission()->outcome == Outcome::Lost);
    CHECK(lost.mission()->loss == Loss::OutOfTabs);
}

// ---------------------------------------------------------------- Hold

TEST_CASE("a ring fills while the ship is inside and drains slowly when it leaves") {
    World w = quiet(MissionKind::Hold);
    REQUIRE(w.mission()->rings.size() == 2);
    for (int i = 0; i < 240; ++i) {
        w.player().teleport(w.mission()->rings[0].pos, World::play_bounds());
        w.tick({});
    }
    CHECK(w.mission()->rings[0].occupied);
    CHECK(w.mission()->rings[0].held == Catch::Approx(2.0f).margin(0.02));
    CHECK(w.mission()->rings[1].held == 0.0f);
    w.player().teleport({300.0f, 860.0f}, World::play_bounds());
    run(w, 1.0f);
    CHECK_FALSE(w.mission()->rings[0].occupied);
    CHECK(w.mission()->rings[0].held == Catch::Approx(2.0f - HoldRing::kDrainRate).margin(0.02));
}

TEST_CASE("a full ring stays full, and both full win") {
    World w = quiet(MissionKind::Hold);
    const float need = w.mission()->spec->ring_seconds;
    w.player().teleport({300.0f, 860.0f}, World::play_bounds());
    w.mission()->rings[0].held = need + 1.0f;
    run(w, 2.0f);
    CHECK(w.mission()->rings[0].full);
    CHECK(w.mission()->rings[0].held == need);
    CHECK(w.mission()->outcome == Outcome::Flying);
    w.mission()->rings[1].held = need + 1.0f;
    w.tick({});
    CHECK(w.mission_won());
}

TEST_CASE("the rings stay where the ship can reach them") {
    World w = quiet(MissionKind::Hold);
    const Rect area = World::play_bounds();
    for (int i = 0; i < 120 * 20; ++i) {
        w.tick({});
        for (const HoldRing& ring : w.mission()->rings) {
            CHECK(ring.pos.x - HoldRing::kRadius >= area.x);
            CHECK(ring.pos.x + HoldRing::kRadius <= area.x + area.w);
        }
    }
}

// ---------------------------------------------------------------- Race

TEST_CASE("the clock waits for the first formation, then running out loses the race") {
    World w(Hull::Lance, 5);
    w.set_auto_restart(false);
    const MissionSpec& spec = mission_of(MissionKind::Race);
    w.begin_mission(spec);
    run(w, World::kMissionIntroSeconds - 0.1f);
    CHECK(w.mission()->clock == spec.clock);
    run(w, 1.1f);
    CHECK(w.mission()->clock == Catch::Approx(spec.clock - 1.0f).margin(0.05));
    w.mission()->clock = 0.001f;
    w.tick({});
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::OutOfTime);
}

// ---------------------------------------------------------------- flying them for real

TEST_CASE("the autopilot can finish every mission in every hull") {
    for (const MissionSpec& spec : missions()) {
        for (const HullSpec& hull : kHulls) {
            INFO(spec.id << " in the " << hull.name);
            bool won = false;
            for (std::uint64_t seed = 1; seed <= 4 && !won; ++seed) {
                World w(hull.hull, seed);
                w.set_auto_restart(false);
                w.begin_mission(spec);
                int ticks = 0;
                while (!w.run_finished() && ticks < 120 * 900) {
                    w.tick(demo_input(w));
                    ++ticks;
                }
                REQUIRE(w.run_finished());  // it always ends, one way or the other
                won = w.mission_won();
            }
            CHECK(won);
        }
    }
}

// ---------------------------------------------------------------- the screens

TEST_CASE("the hangar opens the mission screen and Back returns to the same line") {
    Game game = on_missions(MissionKind::Race);
    CHECK_FALSE(game.has_world());
    press(game, &PlayerInput::back_pressed);
    REQUIRE(game.screen() == Screen::Hangar);
    CHECK(game.hangar_row() == Row::Missions);
}

TEST_CASE("a mission that is won is banked once and can be flown again or left for another") {
    Game game = on_missions(MissionKind::Hold);
    const MissionSpec& spec = game.highlighted_mission();
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Playing);
    REQUIRE(game.world().mission().has_value());
    CHECK(game.world().mission()->spec == &spec);
    CHECK(game.world().loot_enabled());

    win_hold(game);
    CHECK(game.last_result().mission == &spec);
    CHECK(game.last_result().mission_cleared);
    CHECK(game.last_result().xp_bonus == spec.xp);
    CHECK(game.pilot()->xp == game.last_result().xp);
    CHECK(game.pilot()->xp >= spec.xp);
    CHECK(game.pilot()->spares.size() == 1);
    CHECK(game.menu().front() == Action::OpenMissions);

    const auto xp = game.pilot()->xp;
    choose(game, Action::FlyAgain);
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().mission()->spec == &spec);
    CHECK(game.world().mission()->outcome == Outcome::Flying);
    CHECK(game.pilot()->xp == xp);

    win_hold(game);
    choose(game, Action::OpenMissions);
    REQUIRE(game.screen() == Screen::Missions);
    CHECK(&game.highlighted_mission() == &spec);
}

TEST_CASE("a mission that is lost says why and offers it again first") {
    Game game = on_missions(MissionKind::Defend);
    tap(game, fire());
    lose_defend(game);
    CHECK_FALSE(game.last_result().mission_cleared);
    CHECK(game.last_result().loss == Loss::StationLost);
    CHECK(game.last_result().xp_bonus == 0);
    CHECK(game.menu().front() == Action::Retry);
    choose(game, Action::Retry);
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().mission()->station.hp == game.world().mission()->station.max_hp);
    lose_defend(game);
    choose(game, Action::OpenHangar);
    REQUIRE(game.screen() == Screen::Hangar);
    CHECK(game.hangar_row() == Row::Missions);
}

TEST_CASE("restarting from the pause menu flies the same mission") {
    Game game = on_missions(MissionKind::Race);
    tap(game, fire());
    for (int i = 0; i < 1200; ++i) {
        game.tick({});
    }
    REQUIRE(game.pause());
    game.tick({});
    while (game.menu()[static_cast<std::size_t>(game.cursor())] != Action::Restart) {
        press(game, &PlayerInput::down_pressed);
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Playing);
    REQUIRE(game.world().mission().has_value());
    CHECK(game.world().mission()->clock == game.world().mission()->spec->clock);
}

TEST_CASE("the endless run stays its own mode, also straight after a mission") {
    Game game = on_missions(MissionKind::Defend);
    tap(game, fire());
    lose_defend(game);
    choose(game, Action::OpenHangar);
    press(game, &PlayerInput::start_pressed);  // Start in the hangar is the endless run
    REQUIRE(game.screen() == Screen::Playing);
    CHECK_FALSE(game.world().mission().has_value());
    game.bank_salvage(true);
    CHECK(game.last_result().mission == nullptr);
}

TEST_CASE("a mission can be started without a pilot") {
    const MissionSpec& spec = mission_of(MissionKind::Catch);
    Game game({.seed = 2, .start_hull = Hull::Wisp, .start_mission = &spec});
    REQUIRE(game.screen() == Screen::Playing);
    REQUIRE(game.world().mission().has_value());
    CHECK(game.world().mission()->spec == &spec);
}
