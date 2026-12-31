#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/demo_pilot.hpp"
#include "game/game.hpp"
#include "game/mission.hpp"
#include "game/progress.hpp"
#include "game/story.hpp"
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

/// Puts a shot that destroys it on everything that can be hit, and keeps the ship safe.
void strike_at(World& w, Vec2 pos) {
    Bullet b;
    b.pos = pos;
    b.radius = 60.0f;
    b.damage = 1000.0f;
    w.add_bullet(b);
}

void strike_everything(World& w, bool shield = true) {
    const auto strike = [&](Vec2 pos) { strike_at(w, pos); };
    for (const Enemy& e : w.enemies()) {
        if (e.targetable()) {
            strike(e.pos);
        }
    }
    if (w.boss() && w.boss()->targetable()) {
        strike(w.boss()->pos);
    }
    if (shield) {
        w.player().make_invulnerable(1.0f);
    }
}

/// Flies the last scripted wave until its last formation is all there is left to destroy.
void to_last_formation(World& w) {
    w.set_spawning(true);
    w.start_wave(static_cast<int>(w.mission()->spec->waves.size()));
    const auto ready = [&] {
        return w.wave().phase == World::WavePhase::Clearing && !w.enemies().empty() &&
               std::ranges::all_of(w.enemies(), &Enemy::targetable);
    };
    for (int guard = 0; guard < 120 * 120 && !ready(); ++guard) {
        if (w.wave().phase != World::WavePhase::Clearing) {
            strike_everything(w);
        }
        w.tick({});
    }
    REQUIRE(ready());
}

/// Destroys whatever is on the field each tick, so the script runs through at its own pace.
void sweep_until_over(World& w) {
    for (int guard = 0; guard < 120 * 900 && w.mission()->outcome == Outcome::Flying; ++guard) {
        strike_everything(w);
        for (const Target& t : w.mission()->targets) {
            if (t.on_screen()) {
                strike_at(w, t.pos);
            }
        }
        w.tick({});
    }
}

void fill_rings(World& w) {
    for (HoldRing& ring : w.mission()->rings) {
        ring.held = ring.need;
    }
}

/// Fills every ring of a Hold mission: the next tick wins it.
void fill_every_ring(World& w) {
    while (w.mission()->act + 1 < static_cast<int>(w.mission()->spec->acts.size())) {
        const int act = w.mission()->act;
        fill_rings(w);
        w.tick({});
        REQUIRE(w.mission()->act == act + 1);
    }
    fill_rings(w);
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
Game in_hangar(const Pilot& pilot = new_pilot(Hull::Lance, "TEST")) {
    Game::Options options;
    options.seed = 4;
    options.roster.pilots[0] = pilot;
    Game game(options);
    tap(game, fire());
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Hangar);
    return game;
}

/// The steps across the chart from one mission to another; fails if there is no way.
std::vector<bool PlayerInput::*> way(int from, int to, const MissionLog& log) {
    struct Step {
        int dx, dy;
        bool PlayerInput::* button;
    };
    constexpr std::array kSteps{Step{0, -1, &PlayerInput::up_pressed}, Step{0, 1, &PlayerInput::down_pressed},
                                Step{-1, 0, &PlayerInput::left_pressed}, Step{1, 0, &PlayerInput::right_pressed}};
    std::vector<std::pair<int, std::vector<bool PlayerInput::*>>> seen{{from, {}}};
    for (std::size_t i = 0; i < seen.size(); ++i) {
        const auto [at, path] = seen[i];
        if (at == to) {
            return path;
        }
        for (const Step& s : kSteps) {
            const int next = mission_neighbour(at, s.dx, s.dy, log);
            if (std::ranges::find(seen, next, [](const auto& entry) { return entry.first; }) == seen.end()) {
                auto longer = path;
                longer.push_back(s.button);
                seen.emplace_back(next, std::move(longer));
            }
        }
    }
    FAIL("no way from mission " << from << " to " << to);
    return {};
}

int index_of(const MissionSpec& spec) { return static_cast<int>(&spec - missions().data()); }

/// Steps the highlight on the mission screen to `spec`.
void step_to(Game& game, const MissionSpec& spec) {
    for (const auto button : way(index_of(game.highlighted_mission()), index_of(spec), game.pilot()->missions)) {
        press(game, button);
    }
    REQUIRE(&game.highlighted_mission() == &spec);
}

/// On the mission screen, with `kind`'s mission highlighted. The pilot has beaten all but that.
Game on_missions(MissionKind kind) {
    Pilot pilot = new_pilot(Hull::Lance, "TEST");
    for (const MissionSpec& m : missions()) {
        if (m.kind != kind) {
            record_win(pilot.missions, m, {1, kMaxBestSeconds});
        }
    }
    Game game = in_hangar(pilot);
    while (game.hangar_row() != Row::Missions) {
        press(game, &PlayerInput::up_pressed);
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Missions);
    step_to(game, mission_of(kind));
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

/// Skips what is being said, if anybody is talking.
void skip_scene(Game& game) {
    if (game.screen() == Screen::Scene) {
        for (int i = 0; i < static_cast<int>(Game::kSceneDelay / World::kTickSeconds) + 1; ++i) {
            game.tick({});
        }
        press(game, &PlayerInput::bomb_pressed);
    }
}

/// From the mission screen into flight.
void fly(Game& game) {
    tap(game, fire());
    skip_scene(game);
    REQUIRE(game.screen() == Screen::Playing);
}

/// Fills the rings of a Hold mission and waits for the result screen.
void win_hold(Game& game) {
    fill_every_ring(game.world());
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
        game.tick({});
    }
    skip_scene(game);  // the debrief of a first win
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
    constexpr std::string_view kFont = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -:.+%/<>_?!,'";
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
        // The mission screen has room for two lines of 41 under the name.
        if (m.briefing.size() > 41) {
            const auto first = m.briefing.rfind(' ', 41);
            REQUIRE(first != std::string_view::npos);
            CHECK(m.briefing.size() - first - 1 <= 41);
        }
        CHECK(drawable(boss_spec(m.boss).name));
        CHECK(drawable(mission_objective(m)));
        CHECK(drawable(m.bonus.text));
        for (const MissionAct& act : m.acts) {
            CHECK(drawable(act.name));
            CHECK(drawable(act.objective));
        }
        for (int act = 0; m.kind == MissionKind::Hold && act < static_cast<int>(m.acts.size()); ++act) {
            CHECK(std::ranges::any_of(m.rings, [&](const RingPlan& ring) { return ring.act == act; }));  // one to fill
        }
        CHECK(mission_objective(m).size() <= 41);  // one line of the banner, at its text size
        CHECK_FALSE(mission_kind_name(m.kind).empty());
        CHECK(m.xp > 0);
        CHECK((m.kind == MissionKind::Defend) == (m.station_hp > 0 || !m.welds.empty()));
        CHECK((m.station_hp == 0 || m.welds.empty()));  // one or the other
        CHECK((m.kind == MissionKind::Catch) == (m.parcels_needed > 0 || !m.rolls.empty()));
        CHECK((m.parcels_needed == 0 || m.rolls.empty()));  // one or the other
        CHECK((m.kind == MissionKind::Hold) == !m.rings.empty());
        CHECK((m.kind == MissionKind::Race) == (m.clock > 0.0f || !m.chases.empty()));
        CHECK((m.clock == 0.0f || m.chases.empty()));  // one or the other
        CHECK((m.kind == MissionKind::Tow) == !m.tows.empty());
        CHECK((m.kind == MissionKind::Crack) == !m.relays.empty());
        CHECK((m.kind == MissionKind::Escort) == !m.convoys.empty());
        CHECK((m.kind == MissionKind::Quiet) == !m.quiets.empty());
        if (m.parcels_needed > 0) {
            // Enough is thrown that a good third can be missed.
            REQUIRE(m.couriers.size() == m.acts.size());
            World w(Hull::Lance, 1);
            w.begin_mission(m);
            CHECK(w.mission()->parcels_left() * 2 >= m.parcels_needed * 3);
            CHECK(m.couriers.back().order > 0);
        }
        for (const RingPlan& ring : m.rings) {
            CHECK(ring.seconds > 0.0f);
            CHECK(ring.act >= 0);
            CHECK(ring.act <= ring.last_act);
            CHECK(ring.last_act < static_cast<int>(m.acts.size()));
        }
    }
    CHECK(kinds.size() == 10);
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
            CHECK((wave.boss || m.kind == MissionKind::Quiet) == wave.groups.empty());  // where nobody comes to fight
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

TEST_CASE("an act's script starts over a little harder until its objective is met") {
    World w(Hull::Lance, 3);
    const MissionSpec& spec = mission_of(MissionKind::Hold);
    w.begin_mission(spec);
    const int act = spec.acts[1].first_wave - 1;  // how many waves the first one has
    w.start_wave(act);
    REQUIRE(w.mission()->act == 0);
    w.start_wave(act + 1);
    CHECK(w.mission()->act == 0);  // it takes the rings to go on, not the waves
    CHECK_FALSE(w.wave().act_start);
    CHECK(w.wave().plan.groups.size() == spec.waves[0].groups.size());
    CHECK(w.wave().threat == spec.waves[0].threat + 1);
    CHECK(w.mission()->radio == nullptr);  // said once is enough
    // Putting the objective off doesn't raise the loot for ever.
    w.start_wave(act * 50 + 1);
    CHECK(w.wave().threat == spec.waves[0].threat + kMaxRepeatThreat);
    // The next act has its own waves, wherever the count has got to.
    fill_rings(w);
    w.tick({});
    CHECK(w.mission()->act == 1);
    CHECK(w.wave().act_start);
    CHECK(w.wave().number == act * 50 + 2);
    const auto same = [&](std::size_t wave) {
        return std::ranges::equal(w.wave().plan.groups, spec.waves[wave].groups, {}, &WaveGroup::formation, &WaveGroup::formation);
    };
    CHECK(same(static_cast<std::size_t>(act)));
    CHECK(w.mission()->radio == radio_call(spec.id, act + 1));
    w.start_wave(w.wave().number + 1);
    CHECK(same(static_cast<std::size_t>(act) + 1));
}

TEST_CASE("clearing a repeating script flies on instead of winning") {
    for (const MissionKind kind : {MissionKind::Hold, MissionKind::Catch, MissionKind::Race}) {
        World w(Hull::Lance, 3);
        w.set_auto_restart(false);
        w.begin_mission(mission_of(kind));
        w.mission()->courier_timer = 1000.0f;  // nobody brings anything
        const int scripted = w.mission()->spec->acts[1].first_wave - 1;
        for (int i = 0; i < 120 * 200 && w.wave().number <= scripted; ++i) {
            strike_everything(w);
            w.player().teleport({300.0f, 860.0f}, World::play_bounds());
            w.mission()->clock = std::max(w.mission()->clock, 1.0f);
            w.tick({});
        }
        CHECK(w.wave().number == scripted + 1);
        CHECK(w.mission()->outcome == Outcome::Flying);
    }
}

TEST_CASE("a script can hold its first formation back") {
    World w(Hull::Lance, 3);
    const MissionSpec& spec = mission_of(MissionKind::Catch);
    const float delay = spec.waves[0].groups[0].delay;
    REQUIRE(delay > 0.0f);
    w.begin_mission(spec);
    run(w, World::kMissionIntroSeconds + delay - 0.1f);
    CHECK(w.enemies().empty());
    run(w, 0.2f);
    CHECK_FALSE(w.enemies().empty());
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
    CHECK(w.music() == Music::None);  // its jingle first
    run(w, World::kJingleSeconds + 0.1f);
    CHECK(w.music() == Music::Victory);
    run(w, MissionState::kWonSeconds - World::kJingleSeconds);
    CHECK(w.run_finished());
    CHECK(w.music() == Music::Victory);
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
    CHECK(std::ranges::any_of(w.found(), [](const Part& p) { return p.rarity == Rarity::Prototype; }));
    CHECK_FALSE(w.dock_beacon().has_value());
}

TEST_CASE("a nearly full hold keeps the best of what a win brings") {
    World w = quiet(MissionKind::Hold, true);
    w.set_cargo_room(1);
    Part scrap;
    scrap.rarity = Rarity::Scrap;
    Part best;
    best.rarity = Rarity::Prototype;
    best.level = 30;
    w.add_crate(scrap, {60.0f, 100.0f});
    w.add_crate(best, {90.0f, 100.0f});
    fill_every_ring(w);
    w.tick({});
    REQUIRE(w.mission_won());
    REQUIRE(w.found().size() == 1);
    CHECK(w.found()[0].rarity == Rarity::Prototype);
    CHECK(w.found()[0].level == 30);
    CHECK(w.parts_left_behind() == 2);
}

TEST_CASE("nothing can take a boss win back while the boss breaks up") {
    World w = quiet(MissionKind::Boss);
    w.set_spawning(true);
    w.start_wave(static_cast<int>(w.mission()->spec->waves.size()));
    for (int guard = 0; guard < 120 * 120 && !(w.boss() && w.boss()->state == Boss::State::Dying); ++guard) {
        strike_everything(w);
        w.tick({});
    }
    REQUIRE(w.boss().has_value());
    REQUIRE(w.boss()->state == Boss::State::Dying);
    run(w, 1.1f);  // past the safety the helper gave
    const int hp = w.player().hp();
    for (int guard = 0; guard < 120 * 5 && w.mission()->outcome == Outcome::Flying; ++guard) {
        enemy_shot(w, w.player().position());
        w.tick({});
    }
    CHECK(w.mission_won());
    CHECK(w.player().hp() == hp);
}

TEST_CASE("winning pays the mission's reward once") {
    World w = quiet(MissionKind::Hold, true);
    const MissionSpec& spec = *w.mission()->spec;
    fill_every_ring(w);
    w.tick({});
    REQUIRE(w.mission_won());
    CHECK(w.xp() == spec.xp);
    CHECK(w.salvage() == spec.salvage + spec.bonus.salvage);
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
        fill_every_ring(*w);
        w->tick({});
        REQUIRE(w->mission_won());
        CHECK(w->found().empty());
    }
}

TEST_CASE("nothing can hurt the ship once a mission is won") {
    World w = quiet(MissionKind::Hold);
    fill_every_ring(w);
    w.tick({});
    REQUIRE(w.mission_won());
    const int hp = w.player().hp();
    while (!w.run_finished()) {
        enemy_shot(w, w.player().position());
        w.spawn_enemy(EnemyKind::Dart, w.player().position());
        w.tick({});
    }
    CHECK(w.player().hp() == hp);
    CHECK(w.lives() == World::kStartLives);
}

TEST_CASE("once a mission is won the ship flies off by itself") {
    World w = quiet(MissionKind::Hold);
    PlayerInput busy;  // the player goes on flying and shooting to the left
    busy.move = {-1.0f, 1.0f};
    busy.aim = {-1.0f, 0.0f};
    busy.fire = true;
    run(w, 0.5f, busy);
    fill_every_ring(w);
    w.tick(busy);
    REQUIRE(w.mission_won());
    const auto left = [&] { return MissionState::kWonSeconds - w.mission()->won_age(); };
    float most_left = 0.0f;
    float most_right = 0.0f;
    for (int guard = 0; guard < 120 * 10 && w.mission()->won_age() < MissionState::kBurnAt; ++guard) {
        w.tick(busy);
        if (w.mission()->won_age() > MissionState::kWaggleAt) {
            most_left = std::min(most_left, w.player().bank());
            most_right = std::max(most_right, w.player().bank());
        }
    }
    CHECK(most_left < -0.3f);  // it waggles its wings
    CHECK(most_right > 0.3f);
    CHECK(w.player().facing() == 0.0f);
    CHECK(w.player().position().y > kFieldHeight * 0.5f);  // it is seen going
    CHECK(w.player().position().y < kFieldHeight);
    for (int guard = 0; guard < 120 * 10 && left() > 0.4f; ++guard) {
        w.tick(busy);
    }
    CHECK(w.bullets().empty());  // its guns are quiet
    CHECK(w.player().position().y < -60.0f);  // and gone before the result
    CHECK_FALSE(w.run_finished());
    run(w, 0.5f, busy);
    CHECK(w.run_finished());
}

TEST_CASE("skipping the flight home doesn't skip the fanfare") {
    Game game({.start_hull = Hull::Lance, .start_mission = &mission_of(MissionKind::Hold)});
    game.world().set_spawning(false);
    fill_every_ring(game.world());
    game.tick({});
    REQUIRE(game.world().mission_won());
    CHECK(game.music() == Music::None);
    const auto wait = [&](float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
            game.tick({});
        }
    };
    wait(MissionState::kSkipAfter + 0.05f);
    PlayerInput press;
    press.start_pressed = true;
    game.tick(press);
    REQUIRE(game.screen() == Screen::GameOver);
    CHECK(game.music() == Music::None);  // the jingle still has its time
    wait(World::kJingleSeconds - MissionState::kSkipAfter);
    CHECK(game.music() == Music::Victory);
    wait(0.5f);
    CHECK(game.music() == Music::Hangar);
}

TEST_CASE("a press skips the ship flying off, but not one from the fight") {
    World w = quiet(MissionKind::Hold);
    fill_every_ring(w);
    w.tick({});
    REQUIRE(w.mission_won());
    PlayerInput press;
    press.fire = press.fire_pressed = true;
    w.tick(press);
    CHECK_FALSE(w.run_finished());
    PlayerInput held;
    held.fire = true;
    run(w, MissionState::kSkipAfter + 0.1f, held);
    CHECK_FALSE(w.run_finished());  // holding on is no press
    w.tick(press);
    CHECK(w.run_finished());
    CHECK(w.mission_won());

    for (const auto button : {&PlayerInput::fire_pressed, &PlayerInput::special_pressed, &PlayerInput::bomb_pressed,
                              &PlayerInput::start_pressed, &PlayerInput::back_pressed}) {
        World each = quiet(MissionKind::Hold);
        fill_every_ring(each);
        run(each, MissionState::kSkipAfter + 0.1f);
        REQUIRE_FALSE(each.run_finished());
        PlayerInput in;
        in.*button = true;
        each.tick(in);
        CHECK(each.run_finished());
    }
}

TEST_CASE("the score stands once a mission is won, whatever the ship flies into") {
    SkillRanks ranks{};
    ranks[static_cast<std::size_t>(VanguardSkill::AegisNova)] = 3;
    World w(Hull::Aegis, 11, 1, stock_outfit(Hull::Aegis), ranks);
    w.set_auto_restart(false);
    w.set_loot(true);
    w.set_cargo_room(24);
    w.begin_mission(mission_of(MissionKind::Hold));
    w.set_spawning(false);
    w.background().asteroids().clear();
    w.loadout().special_charge = 1.0f;
    PlayerInput dome;
    dome.special = dome.special_pressed = true;
    w.tick(dome);
    REQUIRE(w.specials().dome_timer > 0.0f);
    run(w, 2.0f);  // so it ends while the ship is still on the screen
    REQUIRE(w.specials().dome_timer > 0.0f);
    fill_every_ring(w);
    w.tick({});
    REQUIRE(w.mission_won());
    const auto score = w.score();
    const auto xp = w.xp();
    const auto salvage = w.salvage();
    const auto found = w.found().size();
    const int bombs = w.loadout().bombs;
    std::size_t added = w.power_ups().size();  // those the acts began with
    bool dome_ended = false;
    for (int guard = 0; guard < 120 * 10 && !w.run_finished(); ++guard) {
        if (guard % 30 == 0) {
            const Vec2 at = w.player().position();
            w.add_power_up(PowerUpKind::Bomb, at);
            w.add_crate(standard_part(PartKind::Core, 0, 1), at);
            ++added;
            BackgroundSim::Asteroid rock;
            rock.pos = {100.0f, 100.0f};
            rock.hp = 1.0f;
            w.background().asteroids().push_back(rock);
            Bullet shot;  // one still in the air
            shot.pos = rock.pos;
            shot.radius = 5.0f;
            shot.damage = 100.0f;
            w.add_bullet(shot);
            const Vec2 enemy{500.0f, 100.0f};
            shot.pos = enemy;
            shot.radius = 60.0f;
            for (int i = 0; i < 20; ++i) {  // elites, which often leave something
                w.spawn_enemy(EnemyKind::Dart, enemy);
                w.make_elite(w.enemies().back());
                w.add_bullet(shot);
            }
        }
        const bool dome_up = w.specials().dome_timer > 0.0f;
        w.tick({});
        if (dome_up && w.specials().dome_timer <= 0.0f) {
            REQUIRE(w.player().position().y > 0.0f);  // its nova would be seen
            dome_ended = true;
        }
        CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return b.kind == BulletKind::Flak; }));
        CHECK(w.power_ups().size() <= added);
        CHECK(w.crates().size() <= added);
    }
    CHECK(w.run_finished());
    CHECK(dome_ended);
    CHECK(w.score() == score);
    CHECK(w.xp() == xp);
    CHECK(w.salvage() == salvage);
    CHECK(w.loadout().bombs == bombs);
    CHECK(w.found().size() == found);
}

TEST_CASE("no more waves come once a mission is won") {
    World w = quiet(MissionKind::Hold);
    w.set_spawning(true);
    fill_every_ring(w);
    w.tick({});
    REQUIRE(w.mission_won());
    const float timer = w.wave().timer;
    run(w, MissionState::kWonSeconds + 0.1f);
    CHECK(w.run_finished());
    CHECK(w.wave().timer == timer);
    CHECK(w.enemies().empty());
}

TEST_CASE("what a Phantom leaves behind stays quiet once a mission is won") {
    SkillRanks ranks{};
    ranks[static_cast<std::size_t>(PhantomSkill::HoloDecoy)] = 1;
    ranks[static_cast<std::size_t>(PhantomSkill::EchoSwarm)] = 3;
    ranks[static_cast<std::size_t>(PhantomSkill::FiringEchoes)] = 3;
    for (const bool won : {false, true}) {
        INFO("won " << won);
        World w(Hull::Wisp, 11, 1, stock_outfit(Hull::Wisp), ranks);
        w.set_auto_restart(false);
        w.begin_mission(mission_of(MissionKind::Hold));
        w.set_spawning(false);
        w.background().asteroids().clear();
        w.loadout().special_charge = 1.0f;
        PlayerInput blink;
        blink.special = blink.special_pressed = true;
        blink.move = {1.0f, 0.0f};
        w.tick(blink);
        REQUIRE(w.specials().decoy.has_value());
        REQUIRE_FALSE(w.specials().afterimages.empty());
        if (won) {
            fill_every_ring(w);
        }
        w.tick({});
        REQUIRE(w.mission_won() == won);
        bool echoed = false;
        bool decoy_gone = false;
        bool swarmed = false;
        for (int guard = 0; guard < 120 * 10 && !w.run_finished() && !swarmed; ++guard) {
            w.background().asteroids().clear();
            const bool decoy = w.specials().decoy.has_value();
            const std::size_t before = w.bullets().size();
            w.tick({});
            const bool more = w.bullets().size() > before;
            decoy_gone = decoy_gone || !w.specials().decoy;
            swarmed = more && decoy && !w.specials().decoy;
            echoed = echoed || (more && !swarmed);
        }
        CHECK(swarmed != won);
        CHECK(echoed != won);
        CHECK(decoy_gone);
        CHECK(w.specials().afterimages.empty());
    }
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

/// Shoots the ship until its last hit point on its last life, without letting it go.
void to_last_hit(World& w) {
    for (int guard = 0; guard < 120 * 200 && !(w.lives() == 1 && w.player().alive() && w.player().hp() == 1); ++guard) {
        if (w.player().alive() && !w.player().invulnerable()) {
            enemy_shot(w, w.player().position());
        }
        w.tick({});
    }
    REQUIRE(w.lives() == 1);
    REQUIRE(w.player().hp() == 1);
}

TEST_CASE("the last ship lost as the last wave clears is still a loss") {
    World w = quiet(MissionKind::Defend);
    to_last_hit(w);
    w.player().teleport({40.0f, 860.0f}, World::play_bounds());  // out of the way of the pickup the last act begins with
    to_last_formation(w);
    REQUIRE(w.player().hp() == 1);
    REQUIRE(w.loadout().shield_hits == 0);
    while (w.player().invulnerable()) {
        w.tick({});
    }
    // Everything left is shot down on the tick the ship is.
    const auto safe = w.player().position();
    strike_everything(w, false);
    enemy_shot(w, safe);
    w.tick({});
    CHECK(w.enemies().empty());
    CHECK_FALSE(w.player().alive());
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::ShipLost);
    run(w, World::kGameOverDelay + 0.1f);
    CHECK_FALSE(w.mission_won());
}

TEST_CASE("a stray shot that finishes the boss doesn't save a lost mission") {
    World w = quiet(MissionKind::Boss);
    to_last_hit(w);
    w.set_spawning(true);
    w.start_wave(static_cast<int>(w.mission()->spec->waves.size()));
    for (int guard = 0; guard < 120 * 30 && !(w.boss() && w.boss()->targetable()); ++guard) {
        w.player().make_invulnerable(0.1f);
        w.tick({});
    }
    REQUIRE(w.boss().has_value());
    run(w, 0.2f);
    enemy_shot(w, w.player().position());
    w.tick({});
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    w.boss()->state = Boss::State::Dying;
    w.boss()->state_time = Boss::kDyingSeconds;
    w.tick({});
    CHECK_FALSE(w.boss().has_value());
    CHECK(w.bosses_defeated() == 0);
    CHECK(w.mission()->outcome == Outcome::Lost);
}

TEST_CASE("a ship lost just before the win flies out on the next one") {
    World w = quiet(MissionKind::Hold);
    for (int guard = 0; guard < 120 * 60 && w.player().alive(); ++guard) {
        if (!w.player().invulnerable()) {
            enemy_shot(w, w.player().position());
        }
        w.tick({});
    }
    REQUIRE_FALSE(w.player().alive());
    fill_every_ring(w);
    w.tick({});
    REQUIRE(w.mission_won());
    run(w, World::kRespawnDelay + 0.1f);
    CHECK(w.player().alive());
    run(w, MissionState::kWonSeconds);
    CHECK(w.run_finished());
    CHECK(w.mission_won());
}

TEST_CASE("an unattended world flies the same mission again") {
    World w(Hull::Lance, 5);  // restarts by itself, as the demo does
    w.begin_mission(mission_of(MissionKind::Hold));
    fill_every_ring(w);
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
    int expected = full - 1;
    for (const auto& [kind, damage] : {std::pair{EnemyKind::Tank, 5}, std::pair{EnemyKind::Fighter, 3},
                                       std::pair{EnemyKind::Drone, 3}, std::pair{EnemyKind::Dart, 1}}) {
        w.spawn_enemy(kind, {400.0f, kFieldHeight - 50.0f});
        w.tick({});
        expected -= damage;
        CHECK(w.mission()->station.hp == expected);
    }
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

TEST_CASE("a parcel counts, a gift takes one back and neither goes below nothing") {
    World w = quiet(MissionKind::Catch);
    const auto drop = [&](bool gift) {
        Parcel t;
        t.pos = w.player().position();
        t.anchor_x = t.pos.x;
        t.gift = gift;
        w.mission()->parcels.push_back(t);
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
    const auto score = w.score();
    drop(false);  // wins back what the gift took, and isn't paid for twice
    CHECK(w.mission()->caught == 2);
    CHECK(w.salvage() == 2);
    CHECK(w.score() == score);
    drop(false);
    CHECK(w.salvage() == 3);
    CHECK(w.player().hp() == w.player().max_hp());  // it costs a parcel, not the hull
}

TEST_CASE("a tractor module draws in parcels but not gifts") {
    Outfit outfit = stock_outfit(Hull::Lance);
    outfit.parts.at(6) = standard_part(PartKind::Module, 0, 3);
    World w(Hull::Lance, 11, 1, outfit);
    w.set_auto_restart(false);
    w.begin_mission(mission_of(MissionKind::Catch));
    w.set_spawning(false);
    for (const bool gift : {false, true}) {
        Parcel t;
        t.anchor_x = w.player().position().x + (gift ? -80.0f : 80.0f);
        t.pos = {t.anchor_x, w.player().position().y - 60.0f};
        t.gift = gift;
        w.mission()->parcels.push_back(t);
    }
    run(w, 0.2f);
    REQUIRE(w.mission()->parcels.size() == 2);
    CHECK(w.mission()->parcels[0].anchor_x < w.player().position().x + 80.0f);
    CHECK(w.mission()->parcels[1].anchor_x == w.player().position().x - 80.0f);
}

TEST_CASE("each courier throws its parcels and one gift, all on the field") {
    World w = quiet(MissionKind::Catch);
    const MissionSpec& spec = *w.mission()->spec;
    int all = 0;
    for (const CourierRun& run : spec.couriers) {
        all += run.launches * run.abreast * (Courier::kThrows - Courier::kGifts) + run.order;
    }
    CHECK(w.mission()->parcels_left() == all);
    // Watch the first few fly past from a corner, where nothing lands on the ship.
    std::set<float> lanes;  // each flies at a height of its own
    int most_gifts = 0;
    std::size_t most = 0;
    for (int i = 0; i < 120 * 30; ++i) {
        w.player().teleport({16.0f, 860.0f}, World::play_bounds());
        w.enemies().clear();  // nobody goes after them
        w.tick({});
        const auto& parcels = w.mission()->parcels;
        most = std::max(most, parcels.size());
        most_gifts = std::max(most_gifts, static_cast<int>(std::ranges::count_if(parcels, &Parcel::gift)));
        for (const Parcel& t : parcels) {
            CHECK(t.pos.x > Parcel::kRadius);
            CHECK(t.pos.x < kFieldWidth - Parcel::kRadius);
        }
        // Still to come: what the couriers carry, less what they threw, and the parcels in the air.
        int left = w.mission()->parcels_to_come() +
                   (spec.couriers[0].launches - w.mission()->launches) * (Courier::kThrows - Courier::kGifts);
        for (const Courier& r : w.mission()->couriers) {
            lanes.insert(r.pos.y);
            left += Courier::kThrows - r.thrown - (r.thrown <= r.gift_at ? 1 : 0);
        }
        left += static_cast<int>(std::ranges::count_if(parcels, [](const Parcel& t) { return !t.gift; }));
        REQUIRE(w.mission()->parcels_left() == left);
    }
    CHECK(lanes.size() == 3);
    CHECK(most >= static_cast<std::size_t>(Courier::kThrows - Courier::kGifts));
    CHECK(most_gifts >= Courier::kGifts);
    CHECK(w.mission()->caught == 0);
    CHECK(w.mission()->parcels_left() < all);
}

TEST_CASE("the parcel mission is won once the order is across with enough caught, and lost once too few are left") {
    World won = quiet(MissionKind::Catch);
    won.mission()->caught = won.mission()->spec->parcels_needed;
    won.tick({});
    CHECK_FALSE(won.mission_won());  // the big order has to get across as well
    won.mission()->act = 2;
    won.mission()->hauler = Hauler{.pos = {kFieldWidth - Hauler::kStart - 0.1f, Hauler::kHeight}};
    run(won, 0.1f);
    CHECK(won.mission_won());

    World lost = quiet(MissionKind::Catch);
    lost.mission()->act = 2;
    lost.mission()->hauler = Hauler{.pos = {300.0f, Hauler::kHeight}, .parcels = 10};
    lost.tick({});
    CHECK(lost.mission()->outcome == Outcome::Lost);
    CHECK(lost.mission()->loss == Loss::OutOfParcels);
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

TEST_CASE("a ring's fuel arms go round faster while it pumps and stop when it is full") {
    World w = quiet(MissionKind::Hold);
    HoldRing& ring = w.mission()->rings[0];
    w.player().teleport({300.0f, 860.0f}, World::play_bounds());
    const float before = ring.turned;
    run(w, 1.0f);
    const float idle = ring.turned - before;
    CHECK(idle == Catch::Approx(HoldRing::kIdleTurn).margin(0.2));
    for (int i = 0; i < 120; ++i) {
        w.player().teleport(ring.pos, World::play_bounds());
        w.tick({});
    }
    CHECK(ring.turned - before - idle == Catch::Approx(HoldRing::kPumpTurn).margin(0.6));
    ring.held = ring.need;
    w.tick({});
    REQUIRE(ring.full);
    const float stopped = ring.turned;
    run(w, 1.0f);
    CHECK(ring.turned == stopped);
}

TEST_CASE("a full ring stays full, and both full end the act") {
    World w = quiet(MissionKind::Hold);
    const float need = w.mission()->rings[0].need;
    w.player().teleport({300.0f, 860.0f}, World::play_bounds());
    w.mission()->rings[0].held = need + 1.0f;
    run(w, 2.0f);
    CHECK(w.mission()->rings[0].full);
    CHECK(w.mission()->rings[0].held == need);
    CHECK(w.mission()->outcome == Outcome::Flying);
    w.mission()->rings[1].held = need + 1.0f;
    w.tick({});
    CHECK(w.mission()->outcome == Outcome::Flying);
    CHECK(w.mission()->act == 1);
    REQUIRE(w.mission()->rings.size() == 3);  // and there is another to fill, with those two to look after
    CHECK(w.mission()->rings[0].full);
    CHECK_FALSE(w.mission()->rings[2].full);
}

TEST_CASE("a parked ship loses the ring") {
    World w = quiet(MissionKind::Hold);
    const Vec2 parked = w.mission()->rings[0].anchor;
    bool inside = false;
    bool outside = false;
    for (int i = 0; i < 120 * 20; ++i) {
        w.player().teleport(parked, World::play_bounds());
        w.tick({});
        inside = inside || w.mission()->rings[0].occupied;
        outside = outside || !w.mission()->rings[0].occupied;
    }
    CHECK(inside);
    CHECK(outside);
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

TEST_CASE("the third act of a Hold mission takes the old rings away and tows a new one") {
    World w = quiet(MissionKind::Hold);
    fill_rings(w);
    w.tick({});
    fill_rings(w);
    w.tick({});
    REQUIRE(w.mission()->act == 2);
    CHECK(std::ranges::count_if(w.mission()->rings, [](const HoldRing& r) { return r.leaving > 0.0f; }) == 3);
    REQUIRE(w.mission()->hauler);
    const Rect area = World::play_bounds();
    Vec2 lo{World::kWidth, World::kHeight};
    Vec2 hi;
    w.tick({});
    Vec2 hauler = w.mission()->hauler->pos;
    float heading = w.mission()->hauler->heading;
    for (int i = 0; i < 120 * 110; ++i) {
        w.player().make_invulnerable(1.0f);
        const Vec2 before = w.mission()->rings.back().pos;
        w.tick({});
        const Vec2 at = w.mission()->rings.back().pos;
        const bool in = i > 120 * 12;  // it comes in from above, and is on its round by then
        lo = {std::min(lo.x, at.x), in ? std::min(lo.y, at.y) : lo.y};
        hi = {std::max(hi.x, at.x), std::max(hi.y, at.y)};
        CHECK((at - before).length() * 120.0f < 110.0f);  // every ship can keep up
        // The hauler drives at one speed, nose first and without a jolt, and the ring hangs behind it.
        const Hauler& h = *w.mission()->hauler;
        const Vec2 moved = h.pos - hauler;
        const Vec2 nose = from_angle(h.heading * kDegToRad, 1.0f);
        CHECK(moved.length() * 120.0f == Catch::Approx(Hauler::kTowSpeed).margin(1.0));
        CHECK(moved.x * nose.x + moved.y * nose.y > moved.length() * 0.99f);
        CHECK(std::abs(std::remainder(h.heading - heading, 360.0f)) * 120.0f < 45.0f);
        const Vec2 rope = h.hook() - at;
        CHECK(rope.length() == Catch::Approx(HoldRing::kTowRope).margin(0.5));
        CHECK(rope.x * nose.x + rope.y * nose.y > rope.length() * 0.4f);
        hauler = h.pos;
        heading = h.heading;
    }
    CHECK(w.mission()->rings.size() == 1);
    CHECK(lo.x - HoldRing::kRadius >= area.x);
    CHECK(hi.x + HoldRing::kRadius <= area.x + area.w);
    CHECK(lo.y > 290.0f);
    CHECK(hi.y + HoldRing::kRadius <= area.y + area.h);
    CHECK(hi.x - lo.x > 300.0f);  // right across the field
}

namespace {

/// The second act of the Hold mission with a thief beside its first ring, which is full.
World robbed(float hp = 10'000.0f) {
    World w = quiet(MissionKind::Hold);
    fill_rings(w);
    w.tick({});
    REQUIRE(w.mission()->act == 1);
    w.spawn_enemy(EnemyKind::Thief, w.mission()->rings[0].pos + Vec2{80.0f, -90.0f}, 1.0f);
    w.enemies().back().hp = w.enemies().back().max_hp = hp;
    w.player().teleport({570.0f, 870.0f}, World::play_bounds());
    return w;
}

}  // namespace

TEST_CASE("a thief hooks a hose to a full ring and gets away with the fuel") {
    World w = robbed();
    const auto idle = [&] {
        w.player().make_invulnerable(1.0f);
        w.tick({});
    };
    for (int i = 0; i < 120 * 4; ++i) {
        idle();
    }
    REQUIRE(w.enemies().size() == 1);
    const HoldRing& ring = w.mission()->rings[0];
    CHECK(w.enemies()[0].hose == 1.0f);
    CHECK(ring.hosed);
    CHECK_FALSE(ring.full);
    CHECK(ring.held + w.enemies()[0].stolen == Catch::Approx(ring.need).margin(0.01));
    CHECK_FALSE(w.mission()->bonus_missed);  // it isn't away yet
    for (int i = 0; i < 120 * 20 && !w.enemies().empty(); ++i) {
        idle();
    }
    CHECK(w.enemies().empty());
    CHECK(w.mission()->bonus_missed);
    CHECK(w.mission()->rings[0].held == Catch::Approx(ring.need - World::kThiefTank).margin(0.05));
    CHECK_FALSE(w.mission()->rings[0].hosed);
    CHECK(w.mission()->radio == mishap_call(w.mission()->spec->id));
    run(w, 5.0f);
    CHECK(w.mission()->rings[0].held == Catch::Approx(ring.need - World::kThiefTank).margin(0.05));  // it doesn't leak
}

TEST_CASE("shooting a thief brings the fuel back") {
    World w = robbed();
    for (int i = 0; i < 120 * 6; ++i) {
        w.player().make_invulnerable(1.0f);
        w.tick({});
    }
    REQUIRE(w.enemies().size() == 1);
    REQUIRE(w.enemies()[0].stolen > 3.0f);
    REQUIRE_FALSE(w.mission()->rings[0].full);
    w.enemies()[0].hp = 1.0f;
    strike_everything(w);
    run(w, 0.1f);
    CHECK(w.enemies().empty());
    CHECK(w.mission()->rings[0].full);
    CHECK_FALSE(w.mission()->bonus_missed);
}

TEST_CASE("a thief leaves a dry ring for one with fuel, and with every ring dry makes do with what it has") {
    World w = robbed();
    const auto idle = [&](float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
            w.player().make_invulnerable(1.0f);
            w.tick({});
        }
    };
    idle(2.0f);
    REQUIRE(w.enemies()[0].cutting);
    REQUIRE(w.enemies()[0].stolen < World::kThiefEnough);
    w.mission()->rings[0].held = 0.0f;
    const float full = w.mission()->rings[1].held;
    idle(0.1f);
    CHECK_FALSE(w.mission()->rings[0].hosed);
    CHECK_FALSE(w.enemies()[0].cutting);
    idle(6.0f);
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.mission()->rings[1].hosed);
    CHECK(w.mission()->rings[1].held < full);
    w.mission()->rings[1].held = 0.0f;  // and now there is none anywhere
    REQUIRE(w.enemies()[0].stolen > World::kThiefEnough);
    idle(0.1f);
    CHECK(w.enemies()[0].fleeing);

    World dry = robbed();
    for (HoldRing& ring : dry.mission()->rings) {
        ring.held = 0.0f;
        ring.full = false;
    }
    for (int i = 0; i < 120 * 5; ++i) {
        dry.player().make_invulnerable(1.0f);
        dry.tick({});
        for (const HoldRing& ring : dry.mission()->rings) {
            REQUIRE_FALSE(ring.hosed);
        }
    }
    REQUIRE(dry.enemies().size() == 1);
    CHECK_FALSE(dry.enemies()[0].fleeing);  // it waits for the first of it
    for (int i = 0; i < 120 * 15; ++i) {
        dry.player().make_invulnerable(1.0f);
        dry.tick({});
    }
    CHECK(dry.enemies().empty());  // but not for ever
    CHECK_FALSE(dry.mission()->bonus_missed);
}

TEST_CASE("won back fuel fills the ring that is short of the least first, and none of it goes to the next act") {
    World w = quiet(MissionKind::Hold);
    fill_rings(w);
    w.tick({});
    REQUIRE(w.mission()->act == 1);
    w.player().teleport({570.0f, 870.0f}, World::play_bounds());
    auto& rings = w.mission()->rings;
    REQUIRE(rings.size() == 3);
    const float need = rings[0].need;
    const auto thief = [&](float stolen) {
        w.spawn_enemy(EnemyKind::Thief, {300.0f, 300.0f}, 1.0f);
        Enemy& e = w.enemies().back();
        e.stolen = stolen;
        e.fleeing = true;
        e.hp = 1.0f;
    };
    rings[0].held = need - 12.0f;
    rings[1].held = need - 4.0f;
    rings[0].full = rings[1].full = false;
    thief(6.0f);
    strike_everything(w);
    w.tick({});
    CHECK(rings[1].held == need);
    CHECK(rings[0].held == Catch::Approx(need - 10.0f).margin(0.1));
    CHECK(rings[2].held == 0.0f);

    w.enemies().clear();
    rings[0].held = need - 2.0f;
    thief(12.0f);
    strike_everything(w);
    w.tick({});
    CHECK(rings[0].held == need);
    CHECK(rings[2].held == 0.0f);  // what is over doesn't fill the new one

    w.enemies().clear();
    thief(6.0f);
    fill_rings(w);
    w.tick({});
    REQUIRE(w.mission()->act == 2);
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies()[0].stolen == 0.0f);
    strike_everything(w);
    w.tick({});
    REQUIRE(w.mission()->rings.back().towed);
    CHECK(w.mission()->rings.back().held == 0.0f);

    w.enemies().clear();
    w.mission()->rings.back().held = 20.0f;
    thief(6.0f);
    strike_everything(w);
    w.tick({});
    CHECK(w.mission()->rings.back().held == Catch::Approx(26.0f).margin(0.1));  // the only one there is
}

TEST_CASE("the bonus of the ring and parcel missions is for a flight without a mishap, from the start") {
    for (const MissionKind kind : {MissionKind::Hold, MissionKind::Catch}) {
        const MissionSpec& spec = mission_of(kind);
        INFO(spec.id);
        const auto end = [&](bool missed, bool again) {
            World w(Hull::Lance, 5);
            w.set_auto_restart(false);
            const int last = static_cast<int>(spec.acts.size()) - 1;
            w.begin_mission(spec);
            if (again) {
                w.resume_mission(spec, {.act = last});
            }
            w.set_spawning(false);
            w.mission()->bonus_missed = missed;
            for (int tries = 0; tries <= last && !w.mission_won(); ++tries) {
                if (kind == MissionKind::Hold) {
                    fill_rings(w);
                } else {
                    w.mission()->act = last;
                    w.mission()->caught = spec.parcels_needed;
                    w.mission()->hauler = Hauler{.pos = {kFieldWidth - Hauler::kStart - 0.1f, Hauler::kHeight}};
                }
                run(w, 0.1f);
            }
            REQUIRE(w.mission_won());
            return w.mission()->bonus_won;
        };
        CHECK(end(false, false));
        CHECK_FALSE(end(true, false));
        CHECK_FALSE(end(false, true));
    }
}

TEST_CASE("an act taken up again has the rings that were filled before") {
    const MissionSpec& spec = mission_of(MissionKind::Hold);
    World w(Hull::Lance, 5);
    w.resume_mission(spec, {.act = 1});
    REQUIRE(w.mission()->rings.size() == 3);
    CHECK(w.mission()->rings[0].full);
    CHECK(w.mission()->rings[1].full);
    CHECK(w.mission()->rings[2].held == 0.0f);
    CHECK(w.wave().number == spec.acts[1].first_wave);
    CHECK(w.wave().act_start);
    World last(Hull::Lance, 5);
    last.resume_mission(spec, {.act = 2});
    REQUIRE(last.mission()->rings.size() == 1);
    CHECK(last.mission()->rings[0].towed);
    CHECK(last.mission()->hauler);
}

// ---------------------------------------------------------------- Catch: the drivers and the big order

namespace {

Enemy& hunter(World& w, Vec2 pos) {
    w.spawn_enemy(EnemyKind::Raider, pos, 0.0f);
    w.enemies().back().hp = w.enemies().back().max_hp = 10'000.0f;
    return w.enemies().back();
}

}  // namespace

TEST_CASE("a raider cuts a driver down, and the rest of the load falls on fire") {
    World w = quiet(MissionKind::Catch);
    w.mission()->courier_timer = 1000.0f;
    w.mission()->couriers.push_back({.pos = {30.0f, 200.0f}, .hp = 4, .gift_at = 5});
    hunter(w, {30.0f, 280.0f});
    w.player().teleport({570.0f, 870.0f}, World::play_bounds());
    const int before = w.mission()->parcels_left();
    for (int i = 0; i < 120 * 12 && !w.mission()->couriers.empty(); ++i) {
        w.player().make_invulnerable(1.0f);
        w.tick({});
        if (!w.mission()->couriers.empty() && w.mission()->couriers[0].hp < 4) {
            CHECK(w.enemies()[0].cutting);
        }
    }
    REQUIRE(w.mission()->couriers.empty());
    CHECK(w.mission()->bonus_missed);
    CHECK(w.mission()->radio == mishap_call(w.mission()->spec->id));
    CHECK(w.mission()->parcels_left() == before);  // it can all still be caught
    const auto burning = std::ranges::count_if(w.mission()->parcels, [](const Parcel& t) { return t.fuse > 0.0f; });
    CHECK(burning > 0);
    run(w, Parcel::kBurnSeconds + 0.1f);
    CHECK(std::ranges::none_of(w.mission()->parcels, [](const Parcel& t) { return t.fuse > 0.0f; }));
    CHECK(w.mission()->parcels_left() <= before - burning);
}

TEST_CASE("raiders only cut where the ship can hit them, and leave what is across alone") {
    for (const float phase : {-1.3f, 0.0f, 1.3f}) {
        INFO(phase);
        World w = quiet(MissionKind::Catch);
        const auto cross = [&](float seconds) {
            for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
                w.player().teleport({570.0f, 870.0f}, World::play_bounds());
                w.player().make_invulnerable(1.0f);
                w.tick({});
                for (const Enemy& e : w.enemies()) {
                    if (e.cutting) {
                        REQUIRE(e.targetable());
                        REQUIRE(e.pos.x > 0.0f);
                        REQUIRE(e.pos.x < kFieldWidth);
                    }
                }
            }
        };
        const auto raider = [&](Vec2 pos) {
            w.spawn_enemy(EnemyKind::Raider, pos, phase);
            w.enemies().back().hp = w.enemies().back().max_hp = 10'000.0f;
        };
        // The hauler as it comes in, and as it leaves.
        w.resume_mission(*w.mission()->spec, {.act = 2});
        w.set_spawning(false);
        w.mission()->courier_timer = 1000.0f;
        raider({40.0f, 340.0f});
        cross(5.0f);
        CHECK(w.mission()->hauler->hp == Hauler::kHp);
        cross(15.0f);
        CHECK(w.mission()->hauler->hp < Hauler::kHp);
        w.mission()->hauler->pos.x = kFieldWidth + 1.0f;
        w.enemies().clear();
        raider({kFieldWidth + phase * 62.0f, 342.0f});  // right where it would cut
        const int left = w.mission()->hauler->hp;
        cross(3.0f);
        CHECK(w.mission()->hauler->hp == left);
        // A driver on his way out.
        w.mission()->couriers.push_back({.pos = {kFieldWidth + 1.0f, 200.0f}, .hp = 1, .thrown = Courier::kThrows});
        w.enemies().clear();
        raider({kFieldWidth + 1.0f + phase * 30.0f, 266.0f});
        w.enemies().back().fire_timer = 0.0f;  // the first cut would be at once
        cross(0.8f);
        CHECK_FALSE(w.mission()->bonus_missed);
    }
}

TEST_CASE("the drivers' raiders come from the second launch on, and more of them later") {
    World w = quiet(MissionKind::Catch);
    const MissionSpec& spec = *w.mission()->spec;
    const auto launch = [&] {  // how many raiders come with the next one
        w.enemies().clear();
        w.mission()->couriers.clear();
        w.mission()->courier_timer = 0.0f;
        w.tick({});
        return static_cast<int>(w.enemies().size());
    };
    for (int i = 1; i <= spec.couriers[0].launches; ++i) {
        CHECK(launch() == (i == 1 ? 0 : (i * 2 > spec.couriers[0].launches ? 2 : 1)));
    }
    World pairs(Hull::Lance, 5);
    pairs.resume_mission(spec, {.act = 1});
    pairs.set_spawning(false);
    pairs.mission()->courier_timer = 0.0f;
    pairs.tick({});
    REQUIRE(pairs.mission()->couriers.size() == 2);
    CHECK(pairs.mission()->couriers[0].direction == -pairs.mission()->couriers[1].direction);
    CHECK(pairs.enemies().size() == 2);

    // The hauler has two of them after it every time, and more as it goes, until it is nearly across.
    World order(Hull::Lance, 5);
    order.resume_mission(spec, {.act = 2});
    order.set_spawning(false);
    order.mission()->caught = spec.parcels_needed;  // or it is lost before it is across
    std::vector<int> waves;
    for (int i = 0; i < 120 * 90; ++i) {
        order.enemies().clear();
        order.player().teleport({16.0f, 870.0f}, World::play_bounds());
        order.player().make_invulnerable(1.0f);
        order.tick({});
        if (!order.enemies().empty()) {
            waves.push_back(static_cast<int>(order.enemies().size()));
        }
    }
    REQUIRE(waves.size() >= 8);
    CAPTURE(waves);
    CHECK(std::ranges::is_sorted(waves));
    CHECK(waves.front() == 2);
    CHECK(waves.back() == 4);
}

TEST_CASE("a mission started at a later act is as if the acts before had gone well") {
    for (const MissionSpec& spec : missions()) {
        for (int act = 1; act < static_cast<int>(spec.acts.size()); ++act) {
            INFO(spec.id << " act " << act);
            Game game({.start_hull = Hull::Lance, .start_mission = &spec, .start_act = act});
            for (int i = 0; i < 240; ++i) {
                game.tick({});
            }
            const World& w = game.world();
            REQUIRE(w.mission());
            CHECK(w.mission()->act == act);
            CHECK(w.mission()->outcome == Outcome::Flying);
            CHECK(w.mission()->station.hp == spec.station_hp);
            if (act > 1) {
                CHECK(std::ranges::all_of(w.mission()->station.guns, &Station::Gun::on));
            }
        }
    }
}

TEST_CASE("a shot sets off a gift, and that whatever is near it") {
    World w = quiet(MissionKind::Catch);
    w.mission()->courier_timer = 1000.0f;
    const auto gift = [&](Vec2 pos) { w.mission()->parcels.push_back({.pos = pos, .anchor_x = pos.x, .gift = true}); };
    gift({200.0f, 400.0f});
    gift({270.0f, 400.0f});  // the first sets this one off
    w.mission()->parcels.push_back({.pos = {200.0f, 440.0f}, .anchor_x = 200.0f});
    w.spawn_enemy(EnemyKind::Fighter, {340.0f, 400.0f}, 0.0f);
    w.spawn_enemy(EnemyKind::Fighter, {480.0f, 400.0f}, 0.0f);
    w.player().teleport({560.0f, 860.0f}, World::play_bounds());
    Bullet b;
    b.pos = {200.0f, 405.0f};
    b.vel = {0.0f, -600.0f};
    b.radius = 4.0f;
    b.damage = 1.0f;
    w.add_bullet(b);
    w.tick({});
    CHECK(w.enemies().size() == 1);  // the second blast reached only the nearer one
    CHECK(w.score() > 0);
    w.tick({});
    REQUIRE(w.mission()->parcels.size() == 1);
    CHECK_FALSE(w.mission()->parcels[0].gift);  // a parcel takes no harm
    CHECK(w.mission()->caught == 0);
}

TEST_CASE("the hauler throws the whole big order as it crosses, and losing it loses the mission") {
    World w = quiet(MissionKind::Catch);
    const MissionSpec& spec = *w.mission()->spec;
    const int order = spec.couriers.back().order;
    World at_order(Hull::Lance, 5);
    at_order.set_auto_restart(false);
    at_order.resume_mission(spec, {.act = 2, .caught = 20});
    // Enough of a start to win from.
    CHECK(at_order.mission()->caught + order * 3 / 4 >= spec.parcels_needed);
    CHECK(at_order.checkpoint()->caught == at_order.mission()->caught);
    at_order.set_spawning(false);
    at_order.mission()->caught = spec.parcels_needed;
    const auto fly = [](World& world) {
        world.enemies().clear();
        world.player().teleport({16.0f, 870.0f}, World::play_bounds());
        world.player().make_invulnerable(1.0f);
        world.tick({});
    };
    World robbed_of_it = at_order;
    int gifts = 0;
    int parcels = 0;
    for (int i = 0; i < 120 * 150 && at_order.mission()->outcome == Outcome::Flying; ++i) {
        const auto before = at_order.mission()->hauler->thrown;
        fly(at_order);
        if (at_order.mission()->hauler->thrown > before && !at_order.mission()->parcels.empty()) {
            ++(at_order.mission()->parcels.back().gift ? gifts : parcels);
        }
    }
    CHECK(at_order.mission_won());
    CHECK(parcels == order);
    CHECK(gifts == order / (Hauler::kGiftEvery - 1));

    for (int i = 0; i < 120 * 20; ++i) {
        fly(robbed_of_it);
    }
    hunter(robbed_of_it, robbed_of_it.mission()->hauler->pos + Vec2{0.0f, 92.0f});
    const int hp = robbed_of_it.mission()->hauler->hp;
    run(robbed_of_it, 2.0f);
    CHECK(robbed_of_it.mission()->hauler->hp < hp);
    robbed_of_it.mission()->hauler->hp = 0;
    robbed_of_it.tick({});
    CHECK(robbed_of_it.mission()->outcome == Outcome::Lost);
    CHECK(robbed_of_it.mission()->loss == Loss::OrderLost);
    CHECK(mission_loss_text(Loss::OrderLost) == "THE BIG ORDER IS LOST");
    CHECK(robbed_of_it.mission()->parcels_left() < order);  // what it had aboard is gone
}

TEST_CASE("the next act of a Catch mission starts once the last driver is through") {
    World w = quiet(MissionKind::Catch);
    w.mission()->launches = w.mission()->spec->couriers[0].launches;
    w.mission()->caught = 40;
    w.mission()->couriers.push_back({.pos = {500.0f, 200.0f}, .thrown = Courier::kThrows});
    w.tick({});
    CHECK(w.mission()->act == 0);
    run(w, 3.0f);
    CHECK(w.mission()->act == 1);
    CHECK(w.mission()->launches == 0);
    REQUIRE(w.checkpoint());
    CHECK(w.checkpoint()->caught == 40);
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
    CHECK(w.mission()->outcome == Outcome::Flying);  // the tick it runs out can still win
    w.tick({});
    CHECK(w.mission()->outcome == Outcome::Lost);
    CHECK(w.mission()->loss == Loss::OutOfTime);
}

TEST_CASE("the race clock and the lane stop while an act is announced, and only then") {
    World w = quiet(MissionKind::Race);
    REQUIRE(w.wave().phase == World::WavePhase::Intro);
    const float clock = w.mission()->clock;
    run(w, 1.0f);
    CHECK(w.mission()->clock == clock);
    CHECK(w.mission()->lane.run == 0.0f);
    CHECK(w.mission()->lane.time == 0.0f);
    w.start_wave(3);  // in the middle of an act
    REQUIRE(w.wave().phase == World::WavePhase::Intro);
    run(w, 0.5f);
    CHECK(w.mission()->clock == Catch::Approx(clock - 0.5f).margin(0.02f));
    CHECK(w.mission()->lane.run > 0.0f);
}

TEST_CASE("what the couriers threw keeps falling once the mission is lost") {
    World w = quiet(MissionKind::Catch);
    Parcel t;
    t.pos = {100.0f, 200.0f};
    t.anchor_x = 100.0f;
    w.mission()->parcels.push_back(t);
    w.mission()->act = 2;
    w.mission()->hauler = Hauler{.pos = {300.0f, Hauler::kHeight}};
    w.tick({});
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    REQUIRE(w.mission()->parcels.size() == 1);
    const float y = w.mission()->parcels[0].pos.y;
    run(w, 1.0f);
    CHECK(w.mission()->parcels[0].pos.y > y + 50.0f);
}

// ---------------------------------------------------------------- acts, the bonus, and Home Field's guns

namespace {

const MissionSpec& home_field() { return *find_mission("home_field"); }

/// Home Field with every gun working and nothing coming.
World armed_perch() {
    World w = quiet(MissionKind::Defend);
    for (Station::Gun& gun : w.mission()->station.guns) {
        gun.mended = 1.0f;
    }
    return w;
}

Enemy& put(World& w, EnemyKind kind, Vec2 pos) {
    w.spawn_enemy(kind, pos, 0.0f);
    Enemy& e = w.enemies().back();
    e.target_y = pos.y;
    e.hp = e.max_hp = 10'000.0f;
    e.fire_timer = 1000.0f;
    return e;
}

}  // namespace

TEST_CASE("acts begin at the first wave and go up, with something to say") {
    for (const MissionSpec& m : missions()) {
        INFO(m.id);
        int last = 0;
        for (const MissionAct& act : m.acts) {
            CHECK(act.first_wave > last);
            CHECK(act.first_wave <= static_cast<int>(m.waves.size()));
            last = act.first_wave;
            CHECK_FALSE(act.name.empty());
            CHECK_FALSE(act.objective.empty());
            CHECK(act.objective.size() <= 41);
        }
        if (!m.acts.empty()) {
            CHECK(m.acts.size() >= 2);
            CHECK(m.acts.front().first_wave == 1);
        }
        CHECK(m.bonus.text.empty() == (m.bonus.salvage == 0));
        CHECK(m.bonus.text.size() <= 41);
    }
}

TEST_CASE("a new act shows its name and marks where to try again") {
    World w = quiet(MissionKind::Defend);
    CHECK_FALSE(w.checkpoint());  // the first act is the start
    CHECK_FALSE(w.wave().act_start);
    w.set_spawning(true);
    w.start_wave(home_field().acts[1].first_wave);
    CHECK(w.wave().act_start);
    CHECK(w.wave().banner == World::kMissionIntroSeconds);
    CHECK(w.mission()->act == 1);
    REQUIRE(w.checkpoint());
    CHECK(w.checkpoint()->act == 1);
    CHECK_FALSE(w.power_ups().empty());  // something to begin it with
    w.start_wave(home_field().acts[1].first_wave + 1);
    CHECK_FALSE(w.wave().act_start);
    CHECK(w.checkpoint()->act == 1);
}

TEST_CASE("a mission is taken up again as the act began, the station no worse than half") {
    World w = quiet(MissionKind::Defend);
    w.set_spawning(true);
    w.mission()->station.hp = 20;
    w.mission()->station.guns[0].mended = 1.0f;
    const World fresh = quiet(MissionKind::Defend);
    w.loadout().weapon_level = fresh.loadout().weapon_level + 2;
    w.loadout().bombs = fresh.loadout().bombs + 1;
    w.player().add_thrust_level();
    const int thrust = w.player().thrust_level();
    REQUIRE(thrust > fresh.player().thrust_level());
    w.start_wave(home_field().acts[2].first_wave);
    const World::Checkpoint from = *w.checkpoint();

    World again(Hull::Lance, 5);
    again.set_auto_restart(false);
    again.resume_mission(home_field(), from);
    const MissionState& m = *again.mission();
    CHECK(m.retried);
    CHECK(m.first_act == 2);
    CHECK(m.act == 2);
    CHECK(again.wave().number == home_field().acts[2].first_wave);
    CHECK(m.station.hp == m.station.max_hp / 2);
    CHECK(m.station.guns[0].on());
    CHECK_FALSE(m.station.guns[1].on());
    CHECK(again.loadout().weapon_level == fresh.loadout().weapon_level + 2);
    CHECK(again.loadout().bombs == fresh.loadout().bombs + 1);
    CHECK(again.player().thrust_level() == thrust);
    World::Checkpoint laden = from;
    laden.bombs = 99;  // from a ship with more room for them
    World small(Hull::Lance, 5);
    small.resume_mission(home_field(), laden);
    CHECK(small.loadout().bombs == small.max_bombs());
    REQUIRE(again.checkpoint());  // and it can be tried once more
    CHECK(again.checkpoint()->act == 2);
}

TEST_CASE("the bonus is for a station that never fell low, flown from the start") {
    const auto finish = [](World& w) {
        w.set_spawning(true);
        w.start_wave(home_field().acts[2].first_wave);  // for its checkpoint
        w.start_wave(static_cast<int>(home_field().waves.size()));
        sweep_until_over(w);
        REQUIRE(w.mission()->outcome == Outcome::Won);
    };
    World whole = quiet(MissionKind::Defend);
    finish(whole);
    CHECK(whole.mission()->bonus_won);

    World close = quiet(MissionKind::Defend);
    close.mission()->station.hp = close.mission()->station.max_hp * 2 / 5;  // low, but above a third
    run(close, 0.1f);
    CHECK_FALSE(close.mission()->bonus_missed);

    World hurt = quiet(MissionKind::Defend);
    Station& s = hurt.mission()->station;
    s.hp = s.max_hp / 4;
    run(hurt, 0.1f);
    s.hp = s.max_hp;  // mended since, but it did fall
    finish(hurt);
    CHECK_FALSE(hurt.mission()->bonus_won);

    World again(Hull::Lance, 5);
    again.set_auto_restart(false);
    again.resume_mission(home_field(), *whole.checkpoint());
    finish(again);
    CHECK_FALSE(again.mission()->bonus_won);
}

TEST_CASE("the bonus pays what the map says on top of the mission's salvage") {
    const auto pay = [](bool missed) {
        World w = quiet(MissionKind::Defend);
        w.mission()->bonus_missed = missed;
        w.set_spawning(true);
        w.start_wave(static_cast<int>(home_field().waves.size()));
        sweep_until_over(w);
        REQUIRE(w.mission()->outcome == Outcome::Won);
        return w.salvage();
    };
    CHECK(pay(false) == pay(true) + home_field().bonus.salvage);  // the same flight otherwise
}

TEST_CASE("what only a script calls never comes as an elite") {
    std::set<Formation> called;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        World w(Hull::Lance, seed);
        const auto check = [&](int first, int last) {
            for (int wave = first; wave <= last; ++wave) {
                w.start_wave(wave);
                for (const WaveGroup& g : w.wave().plan.groups) {
                    if (scripted_only(g.formation)) {
                        called.insert(g.formation);
                        CHECK_FALSE(g.elite);
                    }
                }
            }
        };
        w.begin_mission(home_field());
        check(1, static_cast<int>(home_field().waves.size()));
        const MissionSpec& hold = mission_of(MissionKind::Hold);
        w.resume_mission(hold, {.act = 1});
        check(hold.acts[1].first_wave, hold.acts[2].first_wave - 1);
    }
    CHECK(called == std::set{Formation::RaidPair, Formation::BreakerDrop, Formation::ThiefPair});
}

TEST_CASE("a mission's next formation doesn't wait once hardly anyone is left") {
    // With everything shot down as it comes, the whole script is far shorter than its delays.
    World w = quiet(MissionKind::Defend);
    w.set_spawning(true);
    w.start_wave(2);
    float quiet_for = 0.0f;
    float longest = 0.0f;
    while (w.wave().number == 2) {
        strike_everything(w);
        w.tick({});
        quiet_for = w.enemies().empty() ? quiet_for + static_cast<float>(World::kTickSeconds) : 0.0f;
        longest = std::max(longest, quiet_for);
    }
    CHECK(longest < 1.0f);
}

TEST_CASE("two left bring the next formation, three or one still coming in don't") {
    // Whether the second formation of the wave has come a second after the first was thinned out to these.
    const auto next_comes = [](const std::vector<Vec2>& left, EnemyKind kind = EnemyKind::Tank) {
        World w = quiet(MissionKind::Defend);
        w.set_spawning(true);
        w.start_wave(2);
        while (w.wave().next_group == 0) {
            w.tick({});
        }
        w.enemies().clear();
        REQUIRE(w.wave().timer > 1.5f);
        for (const Vec2 pos : left) {
            put(w, kind, pos);
        }
        run(w, 1.0f);
        return w.wave().next_group > 1;
    };
    CHECK(next_comes({}));
    CHECK(next_comes({{200.0f, 200.0f}, {400.0f, 200.0f}}));
    CHECK_FALSE(next_comes({{150.0f, 200.0f}, {300.0f, 200.0f}, {450.0f, 200.0f}}));
    CHECK_FALSE(next_comes({{200.0f, 200.0f}, {400.0f, -500.0f}}));
    CHECK(next_comes({{300.0f, World::kBreakerLine}}, EnemyKind::Breaker));  // it has reached its place
}

TEST_CASE("only the way to a boss keeps its pauses") {
    CHECK(quiet(MissionKind::Defend).brisk());
    CHECK(quiet(MissionKind::Waves).brisk());
    CHECK(quiet(MissionKind::Race).brisk());
    CHECK(quiet(MissionKind::Hold).brisk());
    CHECK(quiet(MissionKind::Catch).brisk());
    CHECK_FALSE(quiet(MissionKind::Boss).brisk());
    CHECK_FALSE(World(Hull::Lance, 1).brisk());
    const auto wait = [](MissionKind kind) {
        World w = quiet(kind);
        w.start_wave(2);
        return w.wave().timer;
    };
    CHECK(wait(MissionKind::Defend) == World::kMissionWaveSeconds);
    CHECK(wait(MissionKind::Hold) == World::kMissionWaveSeconds);
    CHECK(wait(MissionKind::Boss) == World::kWaveIntroSeconds);
}

TEST_CASE("a breaker comes in alone") {
    World w = quiet(MissionKind::Defend);
    w.set_spawning(true);
    w.start_wave(home_field().acts[2].first_wave);
    const auto breaker = [&]() -> const Enemy* {
        const auto it = std::ranges::find(w.enemies(), EnemyKind::Breaker, &Enemy::kind);
        return it == w.enemies().end() ? nullptr : &*it;
    };
    while (breaker() == nullptr) {
        w.tick({});
    }
    const std::size_t group = w.wave().next_group;
    run(w, 2.0f);
    CHECK(w.wave().next_group == group);
    CHECK(breaker()->targetable());
}

TEST_CASE("Wren mends the guns one after another from the second act on") {
    World w = quiet(MissionKind::Defend);
    Station& s = w.mission()->station;
    REQUIRE(s.guns.size() == 4);
    run(w, 5.0f);
    CHECK(s.guns[0].mended == 0.0f);
    w.mission()->act = 1;
    s.hp = 100;
    run(w, home_field().gun_seconds * 0.5f);
    CHECK(s.guns[0].mended > 0.4f);
    CHECK(s.guns[1].mended == 0.0f);
    run(w, home_field().gun_seconds * 0.5f + 0.5f);
    CHECK(s.guns[0].on());
    CHECK(s.guns[1].mended > 0.0f);
    CHECK(s.hp == 100 + Station::Gun::kRepair);
    REQUIRE(w.mission()->radio != nullptr);
    CHECK(w.mission()->radio->who == Speaker::Wren);
}

TEST_CASE("a raider holds up the mending until it is shot") {
    World w = quiet(MissionKind::Defend);
    MissionState& m = *w.mission();
    m.act = 1;
    m.station.guns[0].mended = 0.6f;
    const int hull = m.station.hp;
    Enemy& e = put(w, EnemyKind::Raider, m.station.guns[0].pos + Vec2{24.0f, -World::kRaiderHeight});
    e.phase = 1.0f;
    e.fire_timer = World::kRaiderCutSeconds;
    w.player().make_invulnerable(60.0f);
    run(w, 4.0f);
    REQUIRE(w.enemies().size() == 1);
    CHECK(w.enemies()[0].cutting);
    CHECK(m.station.guns[0].held);  // for the renderer, which turns the bar red
    CHECK(m.station.guns[0].mended < 0.5f);
    CHECK(m.station.hp < hull);
    w.enemies().clear();
    const float left = m.station.guns[0].mended;
    run(w, 2.0f);
    CHECK_FALSE(m.station.guns[0].held);
    CHECK(m.station.guns[0].mended > left);
}

TEST_CASE("raiders come in low from the side after a warning") {
    World w = quiet(MissionKind::Defend);
    w.mission()->act = 1;
    w.spawn_formation(Formation::RaidPair, 120.0f);
    run(w, 0.1f);
    REQUIRE(w.enemies().size() == 2);
    for (const Enemy& e : w.enemies()) {
        CHECK(e.inbound);
        CHECK(e.pos.x < 0.0f);
        CHECK(e.pos.y > World::kHeight * 0.5f);
    }
    const std::vector<Enemy> before = w.enemies();
    run(w, World::kRaiderWarnSeconds - 0.2f);
    for (std::size_t i = 0; i < before.size(); ++i) {
        CHECK(w.enemies()[i].pos.x == before[i].pos.x);  // the edge blinks, and nothing comes yet
    }
    run(w, 1.0f);
    CHECK(std::ranges::all_of(w.enemies(), [](const Enemy& e) { return e.pos.x > 0.0f; }));
}

TEST_CASE("the ship hardly scratches a breaker and a gun of the Perch does not miss it") {
    const auto dent = [](bool station) {
        World w = quiet(MissionKind::Defend);
        put(w, EnemyKind::Breaker, {300.0f, World::kBreakerLine});
        Bullet b;
        b.pos = {300.0f, World::kBreakerLine};
        b.radius = 5.0f;
        b.damage = 100.0f;
        b.station = station;
        w.add_bullet(b);
        w.tick({});
        return 10'000.0f - w.enemies()[0].hp;
    };
    CHECK(dent(true) == Catch::Approx(100.0f));
    CHECK(dent(false) == Catch::Approx(100.0f * kBreakerArmour));
}

TEST_CASE("the guns fire on a breaker only once it is led in front of one") {
    World w = armed_perch();
    const float gun_x = w.mission()->station.guns[0].pos.x;
    w.player().make_invulnerable(60.0f);
    put(w, EnemyKind::Breaker, {World::kWidth - 60.0f, World::kBreakerLine});  // the last gun is 112 away
    run(w, 0.5f);
    CHECK(w.bullets().empty());
    w.enemies()[0].pos.x = gun_x;
    run(w, 0.8f);
    CHECK_FALSE(w.bullets().empty());
    CHECK(std::ranges::all_of(w.bullets(), &Bullet::station));
}

TEST_CASE("the guns shoot at what comes near, but not at raiders, nor while one cuts at them") {
    const auto fires = [](EnemyKind kind, Vec2 off, bool raider_at_work = false) {
        World w = armed_perch();
        const Station::Gun& gun = w.mission()->station.guns[1];
        w.player().make_invulnerable(60.0f);
        put(w, kind, gun.pos + off).phase = 1.0f;
        if (raider_at_work) {
            for (const Station::Gun& g : w.mission()->station.guns) {
                put(w, EnemyKind::Raider, g.pos + Vec2{24.0f, -World::kRaiderHeight}).phase = 1.0f;
            }
        }
        for (int i = 0; i < 72; ++i) {
            w.background().asteroids().clear();
            w.tick({});
            if (std::ranges::any_of(w.bullets(), &Bullet::station)) {
                return true;  // looked for every tick, since a shot at something close lands at once
            }
        }
        return false;
    };
    CHECK(fires(EnemyKind::Tank, {0.0f, -250.0f}));
    CHECK_FALSE(fires(EnemyKind::Tank, {0.0f, -600.0f}));
    CHECK(fires(EnemyKind::Tank, {-224.0f, -210.0f}));       // only within the arc of the one furthest left,
    CHECK(fires(EnemyKind::Tank, {0.0f, -410.0f}));          // and only just within reach
    CHECK_FALSE(fires(EnemyKind::Tank, {-200.0f, -60.0f}));  // near, but too far to the side of all of them
    CHECK_FALSE(fires(EnemyKind::Raider, {24.0f, -World::kRaiderHeight}));
    CHECK_FALSE(fires(EnemyKind::Tank, {0.0f, -250.0f}, true));
}

TEST_CASE("a breaker follows the ship") {
    World w = quiet(MissionKind::Defend);
    put(w, EnemyKind::Breaker, {300.0f, World::kBreakerLine});
    w.player().make_invulnerable(60.0f);
    PlayerInput in;
    in.move.x = -1.0f;
    run(w, 3.0f, in);
    CHECK(w.enemies()[0].pos.x < 200.0f);
}

TEST_CASE("the last wave isn't over while a breaker is left") {
    World w = quiet(MissionKind::Defend);
    w.set_spawning(true);
    w.start_wave(home_field().acts[2].first_wave);
    const int number = w.wave().number;
    w.player().make_invulnerable(600.0f);
    w.set_spawning(false);
    put(w, EnemyKind::Breaker, {300.0f, 200.0f});
    w.set_spawning(true);
    for (int i = 0; i < 120 * 90; ++i) {
        w.mission()->station.hp = w.mission()->station.max_hp;
        w.player().make_invulnerable(1.0f);
        w.tick({});
    }
    CHECK(w.wave().number == number);
}

TEST_CASE("a mission's place keeps its planet and its sky") {
    World w = quiet(MissionKind::Defend);
    const MissionPlace& place = home_field().place;
    REQUIRE(place.planet >= 0);
    CHECK(w.background().planet() == place.planet);
    CHECK(w.background().planet_scale() == place.planet_scale);
    CHECK(w.background().sky() == place.sky);
    const Vec2 before = w.background().planet_position();
    run(w, 60.0f);
    CHECK(w.background().planet() == place.planet);
    CHECK((w.background().planet_position() - before).length() < 200.0f);
}

TEST_CASE("a mission lost past its first act is offered again from there") {
    Pilot pilot = new_pilot(Hull::Lance, "TEST");
    record_win(pilot.missions, *find_mission("tryouts"), {1, 1});
    Game game = in_hangar(pilot);
    while (game.hangar_row() != Row::Missions) {
        press(game, &PlayerInput::up_pressed);
    }
    tap(game, fire());
    step_to(game, home_field());
    tap(game, fire());
    for (int i = 0; i < 60; ++i) {
        game.tick({});
    }
    press(game, &PlayerInput::start_pressed);
    REQUIRE(game.screen() == Screen::Playing);
    const auto lose = [&] {
        game.world().mission()->station.hp = 0;
        for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
            game.tick({});
        }
        for (int i = 0; i < 240; ++i) {
            game.tick({});
        }
        REQUIRE(game.screen() == Screen::GameOver);
    };
    SECTION("in the first act there is only the start") {
        lose();
        CHECK_FALSE(std::ranges::contains(game.menu(), Action::RetryAct));
        CHECK(game.menu().front() == Action::Retry);
    }
    SECTION("after that, the act comes first") {
        game.world().start_wave(home_field().acts[1].first_wave);
        game.tick({});
        lose();
        REQUIRE(game.menu().front() == Action::RetryAct);
        tap(game, fire());
        REQUIRE(game.screen() == Screen::Playing);
        CHECK(game.world().mission()->retried);
        CHECK(game.world().wave().number == home_field().acts[1].first_wave);

        // And from the pause menu it starts over.
        press(game, &PlayerInput::pause_pressed);
        REQUIRE(game.screen() == Screen::Paused);
        while (game.menu()[static_cast<std::size_t>(game.cursor())] != Action::Restart) {
            press(game, &PlayerInput::down_pressed);
        }
        tap(game, fire());
        CHECK_FALSE(game.world().mission()->retried);
        CHECK(game.world().wave().number == 1);
    }
}

// ---------------------------------------------------------------- flying them for real

TEST_CASE("the autopilot can finish every mission in every hull") {
    for (const MissionSpec& spec : missions()) {
        for (const HullSpec& hull : kHulls) {
            INFO(spec.id << " in the " << hull.name);
            bool won = false;
            std::optional<World::Checkpoint> from;  // like a player, it goes on from the act it got to
            for (std::uint64_t seed = 1; seed <= 12 && !won; ++seed) {
                World w(hull.hull, seed);
                w.set_auto_restart(false);
                if (from) {
                    w.resume_mission(spec, *from);
                } else {
                    w.begin_mission(spec);
                }
                int ticks = 0;
                while (!w.run_finished() && ticks < 120 * 900) {
                    w.tick(demo_input(w));
                    ++ticks;
                }
                REQUIRE(w.run_finished());  // it always ends, one way or the other
                won = w.mission_won();
                from = w.checkpoint();
            }
            CHECK(won);
        }
    }
}

TEST_CASE("a script with no breathers gets a pickup with every act, and between waves on Normal only") {
    for (const Challenge challenge : {Challenge::Normal, Challenge::SuperEasy}) {
        INFO(challenge_name(challenge));
        World w(Hull::Lance, 3);
        w.set_auto_restart(false);
        w.set_challenge(challenge);
        const MissionSpec& spec = mission_of(MissionKind::Race);
        w.begin_mission(spec);
        int wave = 1;
        int pickups = 0;
        for (int guard = 0; guard < 120 * 900 && !w.run_finished(); ++guard) {
            w.player().make_invulnerable(1.0f);
            w.tick(demo_input(w, DemoAim::Free));
            if (w.wave().number != wave) {
                wave = w.wave().number;
                const bool pickup = std::ranges::any_of(w.power_ups(), [](const PowerUp& p) {
                    return p.age == 0.0f && p.pos.y == Catch::Approx(World::kBreatherPickupY);
                });
                CHECK(pickup == (w.wave().act_start || (challenge == Challenge::Normal && wave % 2 == 0)));
                pickups += pickup ? 1 : 0;
            }
        }
        REQUIRE(w.mission_won());
        CHECK(pickups >= (challenge == Challenge::Normal ? static_cast<int>(spec.waves.size()) / 2 : 2));
    }
}

TEST_CASE("a new pilot is level 3 after the first mission and 7 to 11 after all of them") {
    for (const HullSpec& hull : kHulls) {
        INFO(hull.name);
        std::int64_t xp = 0;
        for (const MissionSpec& spec : missions()) {
            World w(hull.hull, 1);
            w.set_auto_restart(false);
            w.begin_mission(spec);
            for (int guard = 0; guard < 120 * 900 && !w.run_finished(); ++guard) {
                w.player().make_invulnerable(1.0f);
                w.tick(demo_input(w));
            }
            REQUIRE(w.run_finished());  // won or, with the station unprotected, lost
            xp += w.xp();
            if (&spec == &missions().front()) {
                CHECK(pilot_level(xp) == 3);
            }
        }
        CHECK(pilot_level(xp) >= 7);
        CHECK(pilot_level(xp) <= 11);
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
    fly(game);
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
    fly(game);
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

TEST_CASE("nothing interrupts the flight out after a win") {
    Game game = on_missions(MissionKind::Hold);
    fly(game);
    fill_every_ring(game.world());
    game.tick({});
    REQUIRE(game.world().mission_won());
    CHECK_FALSE(game.pause());
    press(game, &PlayerInput::pause_pressed);
    CHECK(game.screen() == Screen::Playing);
    press(game, &PlayerInput::cargo_pressed);
    CHECK(game.screen() == Screen::Playing);
}

TEST_CASE("a win counts once when the flight out is skipped or cut short") {
    Game skipped = on_missions(MissionKind::Hold);
    fly(skipped);
    fill_every_ring(skipped.world());
    for (int i = 0; i < 120; ++i) {
        skipped.tick({});
    }
    REQUIRE(skipped.screen() == Screen::Playing);
    PlayerInput in;
    in.fire = in.fire_pressed = true;
    skipped.tick(in);
    in.fire_pressed = false;
    for (int i = 0; i < 60; ++i) {
        skipped.tick(in);  // still held, which doesn't hurry what comes next
    }
    CHECK(skipped.screen() == Screen::Scene);
    CHECK(skipped.scene_progress().first == 0);
    CHECK(skipped.scene_said() < skipped.scene_line()->text.size());
    skip_scene(skipped);
    REQUIRE(skipped.screen() == Screen::GameOver);

    Game closed = on_missions(MissionKind::Hold);
    fly(closed);
    fill_every_ring(closed.world());
    for (int i = 0; i < 120; ++i) {
        closed.tick({});
    }
    closed.bank_salvage();  // as when the window is closed
    closed.bank_salvage();

    for (const Game* game : {&skipped, &closed}) {
        CHECK(game->last_result().mission_cleared);
        CHECK(game->pilot()->xp == game->last_result().xp);
        CHECK(game->pilot()->spares.size() == 1);
    }
}

TEST_CASE("quitting a mission keeps what it earned but not its reward") {
    Game game = on_missions(MissionKind::Race);
    step_to(game, mission_of(MissionKind::Waves));  // beaten before, so not what is next
    fly(game);
    game.world().spawn_enemy(EnemyKind::Tank, {300.0f, 300.0f});
    strike_everything(game.world());
    game.tick({});
    const auto xp = game.world().xp();
    REQUIRE(xp > 0);
    REQUIRE(game.pause());
    game.tick({});
    while (game.menu()[static_cast<std::size_t>(game.cursor())] != Action::QuitToTitle) {
        press(game, &PlayerInput::down_pressed);
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Title);
    CHECK(game.last_result().xp == xp);
    CHECK(game.last_result().xp_bonus == 0);
    CHECK_FALSE(game.last_result().mission_cleared);
    CHECK(game.last_result().charge.text.empty());  // and the Board has nothing to say
    CHECK(game.last_result().charge.amount == 0);
    CHECK(game.roster().pilots[0]->bounty == 0);

    // Choosing a pilot opens the map on what is next for them, not on what flew last.
    tap(game, fire());
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Hangar);
    while (game.hangar_row() != Row::Missions) {
        press(game, &PlayerInput::up_pressed);
    }
    tap(game, fire());
    CHECK(&game.highlighted_mission() == &mission_of(MissionKind::Race));
}

TEST_CASE("restarting from the pause menu flies the same mission") {
    Game game = on_missions(MissionKind::Race);
    fly(game);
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
    fly(game);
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

TEST_CASE("nothing gets stuck or goes unfair for a pilot who ignores the objective") {
    for (const MissionKind kind : {MissionKind::Hold, MissionKind::Catch, MissionKind::Defend, MissionKind::Race}) {
        const MissionSpec& spec = mission_of(kind);
        for (int act = 0; act < static_cast<int>(spec.acts.size()); ++act) {
            for (const bool shoots : {false, true}) {
                INFO(spec.id << " act " << act << (shoots ? " shooting" : " idle"));
                World w(Hull::Aegis, 3);
                w.set_auto_restart(false);
                if (act > 0) {
                    w.resume_mission(spec, {.act = act});
                } else {
                    w.begin_mission(spec);
                }
                PlayerInput in{};
                in.fire = shoots;
                int unfair = 0;
                int stuck = 0;
                int out_of_range = 0;
                for (int i = 0; i < 120 * 150 && w.mission()->outcome == Outcome::Flying; ++i) {
                    in.move.x = (i / 200) % 2 == 0 ? 1.0f : -1.0f;
                    w.player().make_invulnerable(1.0f);  // so that all there is to come does
                    w.tick(in);
                    for (const Enemy& e : w.enemies()) {
                        unfair += e.cutting && !e.targetable() ? 1 : 0;
                        stuck += e.kind == EnemyKind::Thief && e.age > 60.0f ? 1 : 0;
                    }
                    for (const HoldRing& ring : w.mission()->rings) {
                        out_of_range += ring.held < 0.0f || ring.held > ring.need ? 1 : 0;
                    }
                    out_of_range += w.mission()->parcels_left() < 0 ? 1 : 0;
                    out_of_range += w.mission()->clock < 0.0f || w.mission()->clock > Lane::kMostClock ? 1 : 0;
                }
                CHECK(unfair == 0);
                CHECK(stuck == 0);
                CHECK(out_of_range == 0);
            }
        }
    }
}
