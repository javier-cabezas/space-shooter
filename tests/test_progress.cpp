#include <algorithm>
#include <array>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "game/game.hpp"
#include "game/mission.hpp"
#include "game/pilot.hpp"
#include "game/progress.hpp"

using namespace shooter;

namespace {

using Screen = Game::Screen;
using Row = Game::HangarRow;

const MissionSpec& mission(std::string_view id) {
    const MissionSpec* spec = find_mission(id);
    REQUIRE(spec != nullptr);
    return *spec;
}

const MissionSpec& boss_of(int region) {
    const auto it = std::ranges::find_if(
        missions(), [&](const MissionSpec& m) { return m.region == region && m.kind == MissionKind::Boss; });
    REQUIRE(it != missions().end());
    return *it;
}

int index_of(const MissionSpec& spec) { return static_cast<int>(&spec - missions().data()); }

void press(Game& game, bool PlayerInput::* button) {
    PlayerInput in;
    in.*button = true;
    game.tick(in);
    game.tick({});
}

void fire(Game& game) {
    PlayerInput in;
    in.fire = in.fire_pressed = true;
    game.tick(in);
    game.tick({});
}

Game on_map(const Pilot& pilot) {
    Game::Options options;
    options.roster.pilots[0] = pilot;
    Game game(options);
    fire(game);
    fire(game);
    REQUIRE(game.screen() == Screen::Hangar);
    while (game.hangar_row() != Row::Missions) {
        press(game, &PlayerInput::up_pressed);
    }
    fire(game);
    REQUIRE(game.screen() == Screen::Missions);
    return game;
}

/// From the map, to Two Drink Minimum.
void to_hold(Game& game) {
    for (int guard = 0; guard < 6 && game.highlighted_mission().kind != MissionKind::Hold; ++guard) {
        press(game, &PlayerInput::right_pressed);
        press(game, &PlayerInput::down_pressed);
    }
    REQUIRE(&game.highlighted_mission() == &mission("two_drink_minimum"));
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

/// Wins the Hold mission in flight after three seconds, up to the result screen.
void win_hold(Game& game) {
    REQUIRE(game.screen() == Screen::Playing);
    REQUIRE(game.world().mission().has_value());
    for (int i = 0; i < 120 * 3; ++i) {
        game.tick({});
    }
    for (HoldRing& ring : game.world().mission()->rings) {
        ring.held = 1000.0f;
    }
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
        game.tick({});
    }
    skip_scene(game);  // the debrief of a first win
    REQUIRE(game.screen() == Screen::GameOver);
}

/// From the result screen of a mission, back to the map.
void to_map(Game& game) {
    for (int i = 0; i < 80; ++i) {
        game.tick({});
    }
    while (game.menu()[static_cast<std::size_t>(game.cursor())] != Game::Action::OpenMissions) {
        press(game, &PlayerInput::down_pressed);
    }
    fire(game);
    REQUIRE(game.screen() == Screen::Missions);
}

}  // namespace

TEST_CASE("the chart is laid out so that every marker can be read") {
    for (const MissionSpec& m : missions()) {
        INFO(m.id);
        CHECK(valid_mission_id(m.id));
        CHECK_FALSE(region_name(m.region).empty());
        CHECK(m.chart.x >= 36.0f);
        CHECK(m.chart.x <= kChartWidth - 36.0f);
        CHECK(m.chart.y >= 36.0f);
        CHECK(m.chart.y <= kChartHeight - (m.kind == MissionKind::Boss ? 56.0f : 48.0f));  // room for its name below
        for (const MissionSpec& other : missions()) {
            if (&other != &m && other.region == m.region) {
                CHECK((other.chart - m.chart).length() > 70.0f);
            }
        }
    }
}

TEST_CASE("a new pilot has one way to start, and every mission can be reached from it") {
    MissionLog log;
    CHECK(std::ranges::count_if(missions(), [&](const MissionSpec& m) { return mission_open(m, log); }) == 1);
    for (std::size_t round = 0; round < missions().size(); ++round) {
        const MissionSpec& next = missions()[static_cast<std::size_t>(next_mission(log))];
        INFO("round " << round << " " << next.id);
        REQUIRE(mission_open(next, log));
        REQUIRE_FALSE(mission_beaten(next, log));
        CHECK(mission_lock_text(next, log).empty());
        record_win(log, next, 100, 60);
    }
    CHECK(log.size() == missions().size());
    CHECK(next_mission(log) == 0);  // nothing left: back to the first
}

TEST_CASE("what a mission comes after exists, in its own region") {
    for (const MissionSpec& m : missions()) {
        INFO(m.id);
        for (const std::string_view id : m.after) {
            const MissionSpec* before = find_mission(id);
            REQUIRE(before != nullptr);
            CHECK(before != &m);
            CHECK(before->region == m.region);
        }
    }
}

TEST_CASE("beating a mission opens the ones after it, and says which") {
    MissionLog log;
    const MissionSpec& will = mission("reading_of_the_will");
    const MissionSpec& hours = mission("opening_hours");
    CHECK_FALSE(mission_open(hours, log));
    CHECK(mission_lock_text(hours, log) == "BEAT THE READING OF THE WILL FIRST");
    const WinResult win = record_win(log, will, 5000, 200);
    CHECK(win.first);
    CHECK_FALSE(win.best_score);  // a first win has nothing to beat
    CHECK_FALSE(win.best_time);
    REQUIRE(win.opened.size() == 2);
    CHECK(win.opened[0] == &hours);
    CHECK(win.opened[1] == &mission("two_drink_minimum"));
    CHECK(mission_open(hours, log));
    CHECK_FALSE(mission_open(mission("the_tab"), log));
    CHECK(record_win(log, will, 5000, 200).opened.empty());  // flying it again opens nothing
}

TEST_CASE("a boss opens once enough of its region is beaten, whichever missions those are") {
    const MissionSpec& boss = boss_of(1);
    const auto others = std::ranges::count_if(missions(), [&](const MissionSpec& m) { return m.region == 1 && &m != &boss; });
    const int needs = boss_needs(1);
    CHECK(needs * 14 >= others * 10);  // 10 of 14, or the same share
    CHECK((needs - 1) * 14 < others * 10);
    for (const MissionSpec& skipped : missions()) {
        if (skipped.region != 1 || &skipped == &boss) {
            continue;
        }
        INFO("skipping " << skipped.id);
        MissionLog log;
        int beaten = 0;
        for (const MissionSpec& m : missions()) {
            if (m.region == 1 && &m != &boss && &m != &skipped) {
                CHECK(mission_open(boss, log) == (beaten >= needs));
                const WinResult win = record_win(log, m, 1, 1);
                ++beaten;
                // The win that makes it enough says so, and no other does.
                CHECK((std::ranges::find(win.opened, &boss) != win.opened.end()) == (beaten == needs));
            }
        }
        CHECK(mission_open(boss, log) == (beaten >= needs));
    }
    MissionLog one;
    record_win(one, mission("reading_of_the_will"), 1, 1);
    CHECK(mission_lock_text(boss, one) == "BEAT 3 MORE MISSIONS HERE FIRST");
    record_win(one, mission("opening_hours"), 1, 1);
    record_win(one, mission("the_tab"), 1, 1);
    CHECK(mission_lock_text(boss, one) == "BEAT 1 MORE MISSION HERE FIRST");
}

TEST_CASE("a mission can come after several, and a boss can ask for one in particular") {
    static constexpr std::array<std::string_view, 2> kBoth{"opening_hours", "two_drink_minimum"};
    MissionSpec both = mission("the_tab");
    both.id = "after_both";
    both.after = kBoth;
    MissionLog log;
    record_win(log, mission("reading_of_the_will"), 1, 1);
    CHECK(mission_lock_text(both, log) == "BEAT OPENING HOURS FIRST");
    record_win(log, mission("opening_hours"), 1, 1);
    CHECK_FALSE(mission_open(both, log));
    CHECK(mission_lock_text(both, log) == "BEAT TWO DRINK MINIMUM FIRST");
    record_win(log, mission("two_drink_minimum"), 1, 1);
    CHECK(mission_open(both, log));

    static constexpr std::array<std::string_view, 1> kMust{"last_orders"};
    MissionSpec boss = boss_of(1);
    boss.id = "picky_boss";
    boss.after = kMust;
    CHECK(mission_lock_text(boss, log) == "BEAT LAST ORDERS FIRST");
    MissionLog other = log;
    record_win(other, mission("the_tab"), 1, 1);
    CHECK_FALSE(mission_open(boss, other));  // enough beaten, but not the one it asks for
    record_win(other, mission("last_orders"), 1, 1);
    CHECK(mission_open(boss, other));
    MissionLog few;
    record_win(few, mission("last_orders"), 1, 1);
    CHECK_FALSE(mission_open(boss, few));  // the one it asks for, but not enough
    CHECK(mission_lock_text(boss, few) == "BEAT 3 MORE MISSIONS HERE FIRST");
}

TEST_CASE("a beaten mission stays open even if its way there isn't beaten") {
    MissionLog log;
    record_win(log, mission("the_tab"), 1, 1);  // a save from before the routes changed
    CHECK(mission_open(mission("the_tab"), log));
}

TEST_CASE("a record keeps the best score and the fastest win") {
    MissionLog log;
    const MissionSpec& m = missions().front();
    record_win(log, m, 5000, 200);
    WinResult win = record_win(log, m, 4000, 180);
    CHECK_FALSE(win.first);
    CHECK_FALSE(win.best_score);
    CHECK(win.best_time);
    win = record_win(log, m, 9000, 300);
    CHECK(win.best_score);
    CHECK_FALSE(win.best_time);
    const MissionRecord* r = find_record(log, m.id);
    REQUIRE(r != nullptr);
    CHECK(*r == MissionRecord{std::string(m.id), 3, 9000, 180});
    CHECK(log.size() == 1);
    win = record_win(log, m, 9000, 180);  // a tie is no new best
    CHECK_FALSE(win.best_score);
    CHECK_FALSE(win.best_time);
    win = record_win(log, m, 9001, 179);
    CHECK(win.best_score);
    CHECK(win.best_time);
}

TEST_CASE("a win is kept within what a save can hold") {
    const MissionSpec& m = missions().front();
    MissionLog log;
    record_win(log, m, kMaxBestScore + 1, kMaxBestSeconds + 1);
    CHECK(log.front() == MissionRecord{std::string(m.id), 1, kMaxBestScore, kMaxBestSeconds});
    log.front().wins = kMaxWins;
    record_win(log, m, 0, 0);
    CHECK(log.front() == MissionRecord{std::string(m.id), kMaxWins, kMaxBestScore, 1});
}

TEST_CASE("a log full of missions this build doesn't know still takes a win") {
    Pilot p = new_pilot(Hull::Lance, "NOVA");
    for (std::size_t i = 0; i < kMaxRecords; ++i) {
        p.missions.push_back({"later_" + std::to_string(i), 1, 0, 1});
    }
    const MissionSpec& m = missions().front();
    CHECK(record_win(p.missions, m, 5, 5).first);
    CHECK(p.missions.size() == kMaxRecords);
    CHECK(find_record(p.missions, "later_0") != nullptr);
    const auto back = parse_pilot(format_pilot(p));
    REQUIRE(back.has_value());
    CHECK(*back == p);
    CHECK(mission_beaten(m, back->missions));
}

TEST_CASE("every marker can be reached with the stick from any other, and a step never leaves the list") {
    const int count = static_cast<int>(missions().size());
    for (int start = 0; start < count; ++start) {
        std::set<int> seen{start};
        std::vector<int> todo{start};
        while (!todo.empty()) {
            const int at = todo.back();
            todo.pop_back();
            for (const auto& [dx, dy] : {std::pair{0, -1}, std::pair{0, 1}, std::pair{-1, 0}, std::pair{1, 0}}) {
                const int next = mission_neighbour(at, dx, dy);
                REQUIRE(next >= 0);
                REQUIRE(next < count);
                if (next != at) {
                    // It went the way that was pressed.
                    const Vec2 step = missions()[static_cast<std::size_t>(next)].chart - missions()[static_cast<std::size_t>(at)].chart;
                    CHECK(step.x * static_cast<float>(dx) + step.y * static_cast<float>(dy) > 0.0f);
                }
                if (seen.insert(next).second) {
                    todo.push_back(next);
                }
            }
        }
        CHECK(static_cast<int>(seen.size()) == count);
    }
    CHECK(mission_neighbour(0, 0, 0) == 0);
    CHECK(mission_neighbour(-1, 1, 0) == -1);
    CHECK(mission_neighbour(count, 1, 0) == count);
    // The nearest marker that way, not just any, and no step off the edge.
    const int will = index_of(mission("reading_of_the_will"));
    CHECK(mission_neighbour(will, 0, -1) == index_of(mission("opening_hours")));
    CHECK(mission_neighbour(will, 1, 0) == index_of(mission("two_drink_minimum")));
    CHECK(mission_neighbour(will, -1, 0) == will);
    CHECK(mission_neighbour(will, 0, 1) == will);
}

// ---------------------------------------------------------------- saves

TEST_CASE("a pilot's beaten missions are saved and read back") {
    Pilot p = new_pilot(Hull::Aegis, "NOVA");
    record_win(p.missions, mission("reading_of_the_will"), 61'550, 245);
    record_win(p.missions, mission("reading_of_the_will"), 50'000, 201);
    record_win(p.missions, mission("two_drink_minimum"), 0, 199);
    const std::string text = format_pilot(p);
    CHECK(text.find("mission.reading_of_the_will.wins=2\n") != std::string::npos);
    CHECK(text.find("mission.reading_of_the_will.score=61550\n") != std::string::npos);
    CHECK(text.find("mission.reading_of_the_will.seconds=201\n") != std::string::npos);
    const auto back = parse_pilot(text);
    REQUIRE(back.has_value());
    CHECK(*back == p);
}

TEST_CASE("a pilot from before the map has beaten nothing") {
    const auto p = parse_pilot("version=4\nclass=lance\nname=NOVA\nxp=5000\n");
    REQUIRE(p.has_value());
    CHECK(p->missions.empty());
    CHECK(p->xp == xp_from_old_curve(5000));
}

TEST_CASE("damaged mission lines are clamped or dropped, and unknown missions are kept") {
    const auto p = parse_pilot(
        "class=lance\nname=NOVA\n"
        "mission.the_tab.seconds=-5\nmission.the_tab.wins=99999999999\nmission.the_tab.score=-3\n"
        "mission.opening_hours.score=900\n"             // no wins: not beaten
        "mission.last_orders.wins=0\n"                  // nor this
        "mission.last_orders.wins=many\n"
        "mission.Bad Name!.wins=1\nmission..wins=1\nmission.wins=1\nmission.the_tab.colour=3\n"
        "mission.from_a_later_game.wins=2\n");
    const auto high = parse_pilot(
        "class=lance\nname=NOVA\nmission.the_tab.wins=1\nmission.the_tab.score=9999999999999\n"
        "mission.the_tab.seconds=999999\nmission.last_orders.wins=-4\nmission.opening_hours.wins=1\n"
        "mission.opening_hours.seconds=0\n"
        "mission." + std::string(40, 'a') + ".wins=1\nmission." + std::string(41, 'b') + ".wins=1\n");
    REQUIRE(high.has_value());
    REQUIRE(high->missions.size() == 3);
    CHECK(high->missions[0] == MissionRecord{"the_tab", 1, kMaxBestScore, kMaxBestSeconds});
    CHECK(high->missions[1] == MissionRecord{"opening_hours", 1, 0, 1});
    CHECK(high->missions[2].id == std::string(40, 'a'));
    REQUIRE(p.has_value());
    REQUIRE(p->missions.size() == 2);
    CHECK(p->missions[0] == MissionRecord{"the_tab", kMaxWins, 0, 1});
    CHECK(p->missions[1] == MissionRecord{"from_a_later_game", 2, 0, kMaxBestSeconds});
    CHECK(parse_pilot(format_pilot(*p)) == p);
}

TEST_CASE("a file can't hold more records than the game keeps") {
    std::string text = "class=lance\nname=NOVA\n";
    for (std::size_t i = 0; i < kMaxRecords + 50; ++i) {
        text += "mission.m" + std::to_string(i) + ".wins=1\n";
    }
    const auto p = parse_pilot(text);
    REQUIRE(p.has_value());
    CHECK(p->missions.size() == kMaxRecords);
}

TEST_CASE("junk lines can't crowd out a mission that was beaten") {
    std::string text = "class=lance\nname=NOVA\n";
    for (std::size_t i = 0; i < kMaxRecords + 50; ++i) {
        const std::string id = "mission.m" + std::to_string(i);
        text += id + ".colour=3\n" + id + (i % 2 == 0 ? ".score=9\n" : ".wins=0\n");
    }
    const auto junk = parse_pilot(text + "mission.the_tab.wins=2\nmission.from_a_later_game.wins=1\n");
    REQUIRE(junk.has_value());
    REQUIRE(junk->missions.size() == 2);
    CHECK(junk->missions[0].id == "the_tab");
    CHECK(junk->missions[1].id == "from_a_later_game");

    std::string full = "class=lance\nname=NOVA\n";
    for (std::size_t i = 0; i < kMaxRecords; ++i) {
        full += "mission.later_" + std::to_string(i) + ".wins=1\n";
    }
    const auto kept = parse_pilot(full + "mission.the_tab.wins=2\n");
    REQUIRE(kept.has_value());
    CHECK(kept->missions.size() == kMaxRecords);  // the last unknown one made room
    CHECK(find_record(kept->missions, "the_tab") != nullptr);
}

// ---------------------------------------------------------------- the map screen

TEST_CASE("a locked mission can be looked at but not flown") {
    Game game = on_map(new_pilot(Hull::Lance, "NOVA"));
    CHECK(index_of(game.highlighted_mission()) == 0);
    press(game, &PlayerInput::up_pressed);
    REQUIRE(&game.highlighted_mission() != &missions().front());
    REQUIRE_FALSE(mission_open(game.highlighted_mission(), game.pilot()->missions));
    CHECK(game.refused() > 1.0f);
    fire(game);
    CHECK(game.screen() == Screen::Missions);
    CHECK(game.refused() < 0.1f);
    for (int guard = 0; guard < 6 && game.highlighted_mission().kind != MissionKind::Boss; ++guard) {
        press(game, &PlayerInput::right_pressed);
        press(game, &PlayerInput::up_pressed);
    }
    REQUIRE(&game.highlighted_mission() == &boss_of(1));
    CHECK(game.refused() > 1.0f);  // moving on ends the flash
    fire(game);
    press(game, &PlayerInput::up_pressed);  // nothing further up: still on it, still flashing
    REQUIRE(&game.highlighted_mission() == &boss_of(1));
    CHECK(game.refused() < 0.1f);
    press(game, &PlayerInput::start_pressed);
    CHECK(game.screen() == Screen::Missions);
    CHECK_FALSE(game.has_world());
}

TEST_CASE("winning a mission is saved with the pilot and points at what it opened") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("reading_of_the_will"), 1, 1);
    Game game = on_map(pilot);
    REQUIRE(&game.highlighted_mission() == &mission("opening_hours"));  // the next one to beat
    to_hold(game);
    const auto version = game.pilot_version(0);
    fire(game);
    skip_scene(game);
    win_hold(game);
    const MissionRecord* r = find_record(game.pilot()->missions, "two_drink_minimum");
    REQUIRE(r != nullptr);
    CHECK(r->wins == 1);
    CHECK(r->best_seconds == 3);  // to the win, not to the end of the flight out
    CHECK(game.last_result().seconds == 3);
    CHECK(game.last_result().win.first);
    REQUIRE(game.last_result().win.opened.size() == 1);
    CHECK(game.pilot_version(0) != version);
    to_map(game);
    CHECK(&game.highlighted_mission() == &mission("last_orders"));
}

TEST_CASE("a beaten mission can be flown again from the map, for a better record") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("reading_of_the_will"), 1, 1);
    record_win(pilot.missions, mission("two_drink_minimum"), 0, 300);
    Game game = on_map(pilot);
    to_hold(game);
    const auto version = game.pilot_version(0);
    press(game, &PlayerInput::start_pressed);
    win_hold(game);
    CHECK_FALSE(game.last_result().win.first);
    CHECK(game.last_result().win.best_time);
    CHECK(game.last_result().win.opened.empty());
    const MissionRecord* r = find_record(game.pilot()->missions, "two_drink_minimum");
    REQUIRE(r != nullptr);
    CHECK(r->wins == 2);
    CHECK(r->best_seconds == 3);
    CHECK(game.pilot_version(0) != version);
    to_map(game);
    CHECK(&game.highlighted_mission() == &mission("two_drink_minimum"));  // it opened nothing
}

TEST_CASE("losing a mission records nothing and leads back to it") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("reading_of_the_will"), 1, 1);
    record_win(pilot.missions, mission("opening_hours"), 1, 1);
    Game game = on_map(pilot);
    REQUIRE(&game.highlighted_mission() == &mission("the_tab"));  // next, but not what is flown
    press(game, &PlayerInput::left_pressed);
    REQUIRE(&game.highlighted_mission() == &mission("opening_hours"));
    fire(game);
    skip_scene(game);
    REQUIRE(game.screen() == Screen::Playing);
    game.world().mission()->station.hp = 0;
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
        game.tick({});
    }
    REQUIRE(game.screen() == Screen::GameOver);
    CHECK(game.pilot()->missions == pilot.missions);
    CHECK_FALSE(game.last_result().win.first);
    CHECK(game.last_result().win.opened.empty());
    CHECK(game.last_result().seconds == 0);
    to_map(game);
    CHECK(&game.highlighted_mission() == &mission("opening_hours"));
}

TEST_CASE("the endless run records no mission, even when it is cleared") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("reading_of_the_will"), 1, 1);
    Game game = on_map(pilot);
    press(game, &PlayerInput::back_pressed);
    REQUIRE(game.screen() == Screen::Hangar);
    press(game, &PlayerInput::start_pressed);
    REQUIRE(game.screen() == Screen::Playing);
    REQUIRE_FALSE(game.world().mission().has_value());
    game.bank_salvage(true);
    REQUIRE(game.last_result().mission_cleared);
    CHECK(game.pilot()->missions == pilot.missions);
    CHECK_FALSE(game.last_result().win.first);
    CHECK(game.last_result().win.opened.empty());
}

TEST_CASE("a mission flown without a pilot ignores the map and records nothing") {
    Game::Options options;
    options.roster.pilots[0] = new_pilot(Hull::Lance, "NOVA");
    options.start_hull = Hull::Lance;
    options.start_mission = &mission("two_drink_minimum");
    Game game(options);
    win_hold(game);
    CHECK(game.last_result().mission_cleared);
    CHECK(game.last_result().seconds == 3);  // the result screen shows it all the same
    CHECK_FALSE(game.last_result().win.first);
    for (const auto& pilot : game.roster().pilots) {
        CHECK((!pilot || pilot->missions.empty()));
    }
}
