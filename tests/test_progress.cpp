#include <algorithm>
#include <set>
#include <string>
#include <string_view>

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

}  // namespace

TEST_CASE("the chart is laid out so that every marker can be read") {
    for (const MissionSpec& m : missions()) {
        INFO(m.id);
        CHECK(valid_mission_id(m.id));
        CHECK_FALSE(region_name(m.region).empty());
        CHECK(m.chart.x >= 36.0f);
        CHECK(m.chart.x <= kChartWidth - 36.0f);
        CHECK(m.chart.y >= 36.0f);
        CHECK(m.chart.y <= kChartHeight - 48.0f);  // room for its name below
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
                record_win(log, m, 1, 1);
                ++beaten;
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
    const auto back = parse_pilot(text);
    REQUIRE(back.has_value());
    CHECK(*back == p);
}

TEST_CASE("a pilot from before the map has beaten nothing") {
    const auto p = parse_pilot("version=4\nclass=lance\nname=NOVA\nxp=5000\n");
    REQUIRE(p.has_value());
    CHECK(p->missions.empty());
    CHECK(p->xp == 5000);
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
    CHECK(parse_pilot(text)->missions.size() == kMaxRecords);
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
    press(game, &PlayerInput::start_pressed);
    CHECK(game.screen() == Screen::Missions);
    CHECK_FALSE(game.has_world());
}

TEST_CASE("winning a mission is saved with the pilot and points at what it opened") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("reading_of_the_will"), 1, 1);
    Game game = on_map(pilot);
    REQUIRE(&game.highlighted_mission() == &mission("opening_hours"));  // the next one to beat
    for (int guard = 0; guard < 6 && game.highlighted_mission().kind != MissionKind::Hold; ++guard) {
        press(game, &PlayerInput::right_pressed);
        press(game, &PlayerInput::down_pressed);
    }
    REQUIRE(&game.highlighted_mission() == &mission("two_drink_minimum"));
    const auto version = game.pilot_version(0);
    fire(game);
    REQUIRE(game.screen() == Screen::Playing);
    for (int i = 0; i < 120 * 3; ++i) {
        game.tick({});
    }
    for (HoldRing& ring : game.world().mission()->rings) {
        ring.held = 1000.0f;
    }
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
        game.tick({});
    }
    REQUIRE(game.screen() == Screen::GameOver);
    const MissionRecord* r = find_record(game.pilot()->missions, "two_drink_minimum");
    REQUIRE(r != nullptr);
    CHECK(r->wins == 1);
    CHECK(r->best_seconds == 3);  // to the win, not to the end of the flight out
    CHECK(game.last_result().seconds == 3);
    CHECK(game.last_result().win.first);
    REQUIRE(game.last_result().win.opened.size() == 1);
    CHECK(game.pilot_version(0) != version);

    for (int i = 0; i < 80; ++i) {
        game.tick({});
    }
    fire(game);  // the first line is Missions
    REQUIRE(game.screen() == Screen::Missions);
    CHECK(&game.highlighted_mission() == &mission("last_orders"));
}

TEST_CASE("losing a mission or flying the endless run records nothing") {
    Game game = on_map(new_pilot(Hull::Lance, "NOVA"));
    fire(game);
    REQUIRE(game.screen() == Screen::Playing);
    game.bank_salvage();
    CHECK(game.pilot()->missions.empty());
    CHECK_FALSE(game.last_result().win.first);
}
