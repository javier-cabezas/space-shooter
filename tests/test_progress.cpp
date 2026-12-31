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
#include "map_steps.hpp"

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

/// From the map, to Fill Her Up.
void to_hold(Game& game) { go_to(game, "fill_her_up"); }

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
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
        for (HoldRing& ring : game.world().mission()->rings) {
            ring.held = ring.need;  // those of every act as they come
        }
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
                // Its name, below it, stays clear of the other's marker and of the corners round that.
                INFO(other.id);
                const float size = m.kind == MissionKind::Boss ? 1.25f : 1.0f;
                const float reach = other.kind == MissionKind::Boss ? 35.0f : 28.0f;
                const float half = (static_cast<float>(m.name.size()) * 6.0f - 1.0f) * 1.3f * 0.5f + 4.0f;
                const float top = m.chart.y + 29.0f * size;
                const float middle = std::clamp(m.chart.x, 4.0f + half, kChartWidth - 4.0f - half);  // names stay on the chart
                CHECK((std::abs(other.chart.x - middle) >= half + reach || top >= other.chart.y + reach || top + 15.0f <= other.chart.y - reach));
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
        record_win(log, next, {100, 60});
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
    const MissionSpec& tryouts = mission("tryouts");
    const MissionSpec& home = mission("home_field");
    CHECK_FALSE(mission_open(home, log));
    CHECK(mission_lock_text(home, log) == "BEAT TRYOUTS FIRST");
    const WinResult win = record_win(log, tryouts, {5000, 200});
    CHECK(win.first);
    CHECK_FALSE(win.best_score);  // a first win has nothing to beat
    CHECK_FALSE(win.best_time);
    REQUIRE(win.opened.size() == 2);
    CHECK(win.opened[0] == &home);
    CHECK(win.opened[1] == &mission("fill_her_up"));
    CHECK(mission_open(home, log));
    CHECK_FALSE(mission_open(mission("special_delivery"), log));
    CHECK(record_win(log, tryouts, {5000, 200}).opened.empty());  // flying it again opens nothing
}

TEST_CASE("a boss opens after every story mission of its region and some of the others") {
    const MissionSpec& boss = boss_of(1);
    std::vector<const MissionSpec*> story;
    std::vector<const MissionSpec*> others;
    for (const MissionSpec& m : missions()) {
        if (m.region == 1 && &m != &boss) {
            (m.role == MissionRole::Story ? story : others).push_back(&m);
        }
    }
    REQUIRE_FALSE(story.empty());
    REQUIRE_FALSE(others.empty());
    const int needs = boss_needs(1);
    // 3 of 9, or the same share, of those that are on the map from the start.
    const auto known = static_cast<int>(std::ranges::count_if(others, [](const MissionSpec* m) { return m->role != MissionRole::Hidden; }));
    CHECK(needs * 9 >= known * 3);
    CHECK((needs - 1) * 9 < known * 3);

    // The story comes in order: each mission of it opens the next.
    MissionLog log;
    for (const MissionSpec* m : story) {
        INFO(m->id);
        CHECK(mission_open(*m, log));
        CHECK(mission_lock_text(boss, log) == "BEAT " + std::string(m->name) + " FIRST");
        for (const MissionSpec* later : story) {
            CHECK(mission_open(*later, log) == (later == m || mission_beaten(*later, log)));
        }
        record_win(log, *m, {1, 1});
    }
    // Then any of the others will do, and the win that makes it enough says so.
    for (const MissionSpec* skipped : others) {
        INFO("skipping " << skipped->id);
        MissionLog mine = log;
        int beaten = 0;
        for (const MissionSpec* m : others) {
            if (m != skipped) {
                CHECK(mission_open(boss, mine) == (beaten >= needs));
                const WinResult win = record_win(mine, *m, {1, 1});
                ++beaten;
                CHECK((std::ranges::find(win.opened, &boss) != win.opened.end()) == (beaten == needs));
            }
        }
        CHECK(mission_open(boss, mine) == (beaten >= needs));
    }
    CHECK_FALSE(mission_open(boss, log));
    CHECK(mission_lock_text(boss, log) == "BEAT " + std::to_string(needs) + " MORE MISSIONS HERE FIRST");
    for (int i = 0; i + 1 < needs; ++i) {
        record_win(log, *others[static_cast<std::size_t>(i)], {1, 1});
    }
    CHECK(mission_lock_text(boss, log) == "BEAT 1 MORE MISSION HERE FIRST");
    // All of the others don't make up for one of the story.
    MissionLog aside;
    for (const MissionSpec* m : others) {
        record_win(aside, *m, {1, 1});
    }
    CHECK_FALSE(mission_open(boss, aside));
    // With enough of them beaten first, the last story mission is the one that opens it.
    MissionLog backwards;
    for (const MissionSpec* m : others) {
        record_win(backwards, *m, {1, 1});
    }
    for (const MissionSpec* m : story) {
        INFO(m->id);
        CHECK_FALSE(mission_open(boss, backwards));
        CHECK(mission_lock_text(boss, backwards) == "BEAT " + std::string(m->name) + " FIRST");
        const WinResult win = record_win(backwards, *m, {1, 1});
        CHECK((std::ranges::find(win.opened, &boss) != win.opened.end()) == (m == story.back()));
    }
    CHECK(mission_open(boss, backwards));
}

TEST_CASE("every win in the first region moves the pilot up the Board, and beating Kane makes them ninth") {
    MissionLog log;
    CHECK(board_rank(log) == kFirstRank);
    int last = kFirstRank;
    for (const MissionSpec& m : missions()) {
        if (m.region == 1 && m.kind != MissionKind::Boss) {
            record_win(log, m, {1, 1});
            CHECK(board_rank(log) < last);
            last = board_rank(log);
            record_win(log, m, {2, 1});  // winning it again doesn't
            CHECK(board_rank(log) == last);
        }
    }
    CHECK(last > kTopRank);
    log.push_back({"from_a_later_game", 1, 0, 1});
    CHECK(board_rank(log) == last);
    record_win(log, boss_of(1), {1, 1});
    CHECK(board_rank(log) == kTopRank);

    // Whatever was left for after Kane, ninth is ninth.
    MissionLog hurried;
    record_win(hurried, boss_of(1), {1, 1});
    CHECK(board_rank(hurried) == kTopRank);
    record_win(hurried, mission("late_for_dinner"), {1, 1});
    CHECK(board_rank(hurried) == kTopRank);
}

TEST_CASE("places on the Board are written out") {
    CHECK(ordinal(912) == "912TH");
    CHECK(ordinal(471) == "471ST");
    CHECK(ordinal(2) == "2ND");
    CHECK(ordinal(243) == "243RD");
    CHECK(ordinal(10) == "10TH");
    CHECK(ordinal(11) == "11TH");
    CHECK(ordinal(12) == "12TH");
    CHECK(ordinal(113) == "113TH");
    CHECK(ordinal(20) == "20TH");
}

TEST_CASE("missions beaten under the names of the first story are still beaten") {
    const std::string head = "class=lance\nname=NOVA\n";
    const auto p = parse_pilot(head +
                               "mission.reading_of_the_will.wins=3\nmission.reading_of_the_will.score=900\n"
                               "mission.reading_of_the_will.seconds=241\nmission.the_tab.wins=1\n"
                               "mission.special_delivery.wins=2\n");
    REQUIRE(p.has_value());
    REQUIRE(p->missions.size() == 2);
    CHECK(p->missions[0] == MissionRecord{"tryouts", 3, 900, 241});
    CHECK(p->missions[1] == MissionRecord{"special_delivery", 3, 0, kMaxBestSeconds});
    CHECK(format_pilot(*p).find("reading_of_the_will") == std::string::npos);
    CHECK(board_rank(p->missions) == 471);
    using Names = std::pair<std::string_view, std::string_view>;
    for (const auto& [old, now] :
         {Names{"reading_of_the_will", "tryouts"}, Names{"opening_hours", "home_field"},
          Names{"the_tab", "special_delivery"}, Names{"two_drink_minimum", "fill_her_up"},
          Names{"last_orders", "late_for_dinner"}, Names{"first_reminder", "victory_lap"}}) {
        INFO(old);
        CHECK(find_mission(old) == nullptr);
        CHECK(find_mission(now) != nullptr);
        CHECK(current_mission_id(old) == now);
    }
    CHECK(current_mission_id("from_a_later_game") == "from_a_later_game");
}

TEST_CASE("a file with both names of a mission keeps the best of each, in any order") {
    const std::string head = "class=lance\nname=NOVA\n";
    const std::string before =
        "mission.reading_of_the_will.wins=3\nmission.reading_of_the_will.score=50000\n"
        "mission.reading_of_the_will.seconds=200\n";
    const std::string after = "mission.tryouts.wins=1\nmission.tryouts.score=20000\nmission.tryouts.seconds=120\n";
    for (const std::string& text : {before + after, after + before}) {
        const auto p = parse_pilot(head + text);
        REQUIRE(p.has_value());
        REQUIRE(p->missions.size() == 1);
        CHECK(p->missions[0] == MissionRecord{"tryouts", 4, 50'000, 120});
    }
    // A bonus under either name stays, and a time that is missing doesn't count as the best.
    const std::string later = "mission.tryouts.wins=1\nmission.tryouts.score=99999\nmission.tryouts.seconds=0\nmission.tryouts.bonus=1\n";
    for (const std::string& text : {before + later, later + before}) {
        const auto p = parse_pilot("version=8\n" + head + text);
        REQUIRE(p.has_value());
        REQUIRE(p->missions.size() == 1);
        CHECK(p->missions[0] == MissionRecord{"tryouts", 4, 50'000, 200, true});
    }
    // No best time, so no best score either: both come from wins flown from the start.
    const auto odd = parse_pilot("version=8\n" + head + "mission.tryouts.wins=1\nmission.tryouts.score=500\nmission.tryouts.seconds=0\n");
    REQUIRE(odd.has_value());
    CHECK(odd->missions[0] == MissionRecord{"tryouts", 1, 0, 0});
    // A name without a win is nothing beaten, so its score and time don't count for the other.
    const auto p = parse_pilot(head + before + "mission.tryouts.wins=0\nmission.tryouts.score=99999\nmission.tryouts.seconds=1\n");
    REQUIRE(p.has_value());
    REQUIRE(p->missions.size() == 1);
    CHECK(p->missions[0] == MissionRecord{"tryouts", 3, 50'000, 200});
    const auto full = parse_pilot(head + "mission.reading_of_the_will.wins=" + std::to_string(kMaxWins) + "\n" + after);
    REQUIRE(full.has_value());
    CHECK(full->missions[0].wins == kMaxWins);
}

TEST_CASE("a hidden mission isn't on the map until it opens, and then it counts like the others") {
    const auto it = std::ranges::find(missions(), MissionRole::Hidden, &MissionSpec::role);
    REQUIRE(it != missions().end());
    const MissionSpec& hidden = *it;
    REQUIRE_FALSE(hidden.after.empty());
    const auto reaches = [&](const MissionLog& log) {
        std::set<int> seen{0};
        std::vector<int> todo{0};
        while (!todo.empty()) {
            const int at = todo.back();
            todo.pop_back();
            for (const auto& [dx, dy] : {std::pair{0, -1}, std::pair{0, 1}, std::pair{-1, 0}, std::pair{1, 0}}) {
                if (const int next = mission_neighbour(at, dx, dy, log); seen.insert(next).second) {
                    todo.push_back(next);
                }
            }
        }
        return seen.contains(index_of(hidden));
    };
    MissionLog log;
    for (const std::string_view id : hidden.after) {
        CHECK_FALSE(mission_shown(hidden, log));
        CHECK_FALSE(reaches(log));
        const WinResult win = record_win(log, mission(id), {1, 1});
        CHECK((std::ranges::find(win.opened, &hidden) != win.opened.end()) == (id == hidden.after.back()));
    }
    CHECK(mission_shown(hidden, log));
    CHECK(reaches(log));
    // The rest are always there.
    CHECK(std::ranges::all_of(missions(), [](const MissionSpec& m) { return m.role == MissionRole::Hidden || mission_shown(m, {}); }));
    // Beaten, it is one of those that a boss asks for.
    MissionLog only;
    for (const MissionSpec& m : missions()) {
        if (m.region == 1 && m.role == MissionRole::Story && m.kind != MissionKind::Boss) {
            record_win(only, m, {1, 1});
        }
    }
    const std::string before = mission_lock_text(boss_of(1), only);
    record_win(only, hidden, {1, 1});
    CHECK(mission_lock_text(boss_of(1), only) != before);
}

TEST_CASE("a mission can come after several, and a boss can ask for one in particular") {
    static constexpr std::array<std::string_view, 2> kBoth{"home_field", "fill_her_up"};
    MissionSpec both = mission("special_delivery");
    both.id = "after_both";
    both.after = kBoth;
    MissionLog log;
    record_win(log, mission("tryouts"), {1, 1});
    CHECK(mission_lock_text(both, log) == "BEAT HOME FIELD FIRST");
    record_win(log, mission("home_field"), {1, 1});
    CHECK_FALSE(mission_open(both, log));
    CHECK(mission_lock_text(both, log) == "BEAT FILL HER UP FIRST");
    record_win(log, mission("fill_her_up"), {1, 1});
    CHECK(mission_open(both, log));

    // A boss can ask for one of the others by name, on top of the story.
    static constexpr std::array<std::string_view, 1> kMust{"late_for_dinner"};
    MissionSpec boss = boss_of(1);
    boss.id = "picky_boss";
    boss.after = kMust;
    CHECK(mission_lock_text(boss, log) == "BEAT LATE FOR DINNER FIRST");
    record_win(log, mission("special_delivery"), {1, 1});
    record_win(log, mission("bring_it_back"), {1, 1});
    record_win(log, mission("blackout"), {1, 1});
    record_win(log, mission("straight_through"), {1, 1});
    record_win(log, mission("crossfire"), {1, 1});
    record_win(log, mission("roll_call"), {1, 1});
    REQUIRE(mission_open(boss_of(1), log));
    CHECK_FALSE(mission_open(boss, log));  // enough of the others beaten, but not the one it asks for
    record_win(log, mission("late_for_dinner"), {1, 1});
    CHECK(mission_open(boss, log));
}

TEST_CASE("a beaten mission stays open even if its way there isn't beaten") {
    MissionLog log;
    record_win(log, mission("special_delivery"), {1, 1});  // a save from before the routes changed
    CHECK(mission_open(mission("special_delivery"), log));
}

TEST_CASE("a record keeps the best score and the fastest win") {
    MissionLog log;
    const MissionSpec& m = missions().front();
    record_win(log, m, {5000, 200});
    WinResult win = record_win(log, m, {4000, 180});
    CHECK_FALSE(win.first);
    CHECK_FALSE(win.best_score);
    CHECK(win.best_time);
    win = record_win(log, m, {9000, 300});
    CHECK(win.best_score);
    CHECK_FALSE(win.best_time);
    const MissionRecord* r = find_record(log, m.id);
    REQUIRE(r != nullptr);
    CHECK(*r == MissionRecord{std::string(m.id), 3, 9000, 180});
    CHECK(log.size() == 1);
    win = record_win(log, m, {9000, 180});  // a tie is no new best
    CHECK_FALSE(win.best_score);
    CHECK_FALSE(win.best_time);
    win = record_win(log, m, {9001, 179});
    CHECK(win.best_score);
    CHECK(win.best_time);
}

TEST_CASE("a win is kept within what a save can hold") {
    const MissionSpec& m = missions().front();
    MissionLog log;
    record_win(log, m, {kMaxBestScore + 1, kMaxBestSeconds + 1});
    CHECK(log.front() == MissionRecord{std::string(m.id), 1, kMaxBestScore, kMaxBestSeconds});
    log.front().wins = kMaxWins;
    record_win(log, m, {0, 0});
    CHECK(log.front() == MissionRecord{std::string(m.id), kMaxWins, kMaxBestScore, 1});
}

TEST_CASE("a log full of missions this build doesn't know still takes a win") {
    Pilot p = new_pilot(Hull::Lance, "NOVA");
    for (std::size_t i = 0; i < kMaxRecords; ++i) {
        p.missions.push_back({"later_" + std::to_string(i), 1, 0, 1});
    }
    const MissionSpec& m = missions().front();
    CHECK(record_win(p.missions, m, {5, 5}).first);
    CHECK(p.missions.size() == kMaxRecords);
    CHECK(find_record(p.missions, "later_0") != nullptr);
    const auto back = parse_pilot(format_pilot(p));
    REQUIRE(back.has_value());
    CHECK(*back == p);
    CHECK(mission_beaten(m, back->missions));
}

TEST_CASE("every marker can be reached with the stick from any other, and a step never leaves the list") {
    const int count = static_cast<int>(missions().size());
    MissionLog every;
    for (const MissionSpec& m : missions()) {
        record_win(every, m, {1, 1});
    }
    // At first, with some of them hidden, and at the end.
    for (int k = 0; k < 2 * count; ++k) {
        const int start = k % count;
        const MissionLog log = k < count ? MissionLog{} : every;
        if (!mission_shown(missions()[static_cast<std::size_t>(start)], log)) {
            continue;
        }
        std::set<int> seen{start};
        std::vector<int> todo{start};
        while (!todo.empty()) {
            const int at = todo.back();
            todo.pop_back();
            for (const auto& [dx, dy] : {std::pair{0, -1}, std::pair{0, 1}, std::pair{-1, 0}, std::pair{1, 0}}) {
                const int next = mission_neighbour(at, dx, dy, log);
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
        for (int i = 0; i < count; ++i) {
            CHECK(seen.contains(i) == mission_shown(missions()[static_cast<std::size_t>(i)], log));
        }
    }
    CHECK(mission_neighbour(0, 0, 0) == 0);
    CHECK(mission_neighbour(-1, 1, 0) == -1);
    CHECK(mission_neighbour(count, 1, 0) == count);
    // The nearest marker that way, not just any, and no step off the edge.
    const int tryouts = index_of(mission("tryouts"));
    CHECK(mission_neighbour(tryouts, 0, -1) == index_of(mission("home_field")));
    CHECK(mission_neighbour(tryouts, 1, 0) == index_of(mission("fill_her_up")));
    CHECK(mission_neighbour(tryouts, -1, 0) == tryouts);
    CHECK(mission_neighbour(tryouts, 0, 1) == tryouts);
}

// ---------------------------------------------------------------- saves

TEST_CASE("a pilot's beaten missions are saved and read back") {
    Pilot p = new_pilot(Hull::Aegis, "NOVA");
    record_win(p.missions, mission("tryouts"), {61'550, 245});
    record_win(p.missions, mission("tryouts"), {50'000, 201});
    record_win(p.missions, mission("fill_her_up"), {0, 199});
    const std::string text = format_pilot(p);
    CHECK(text.find("mission.tryouts.wins=2\n") != std::string::npos);
    CHECK(text.find("mission.tryouts.score=61550\n") != std::string::npos);
    CHECK(text.find("mission.tryouts.seconds=201\n") != std::string::npos);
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
        "mission.special_delivery.seconds=-5\nmission.special_delivery.wins=99999999999\nmission.special_delivery.score=-3\n"
        "mission.home_field.score=900\n"             // no wins: not beaten
        "mission.late_for_dinner.wins=0\n"                  // nor this
        "mission.late_for_dinner.wins=many\n"
        "mission.Bad Name!.wins=1\nmission..wins=1\nmission.wins=1\nmission.special_delivery.colour=3\n"
        "mission.from_a_later_game.wins=2\n");
    const auto high = parse_pilot(
        "class=lance\nname=NOVA\nmission.special_delivery.wins=1\nmission.special_delivery.score=9999999999999\n"
        "mission.special_delivery.seconds=999999\nmission.late_for_dinner.wins=-4\nmission.home_field.wins=1\n"
        "mission.home_field.seconds=0\n"
        "mission." + std::string(40, 'a') + ".wins=1\nmission." + std::string(41, 'b') + ".wins=1\n");
    REQUIRE(high.has_value());
    REQUIRE(high->missions.size() == 3);
    CHECK(high->missions[0] == MissionRecord{"special_delivery", 1, kMaxBestScore, kMaxBestSeconds});
    CHECK(high->missions[1] == MissionRecord{"home_field", 1, 0, 1});
    CHECK(high->missions[2].id == std::string(40, 'a'));
    REQUIRE(p.has_value());
    REQUIRE(p->missions.size() == 2);
    CHECK(p->missions[0] == MissionRecord{"special_delivery", kMaxWins, 0, 1});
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
    const auto junk = parse_pilot(text + "mission.special_delivery.wins=2\nmission.from_a_later_game.wins=1\n");
    REQUIRE(junk.has_value());
    REQUIRE(junk->missions.size() == 2);
    CHECK(junk->missions[0].id == "special_delivery");
    CHECK(junk->missions[1].id == "from_a_later_game");

    std::string full = "class=lance\nname=NOVA\n";
    for (std::size_t i = 0; i < kMaxRecords; ++i) {
        full += "mission.later_" + std::to_string(i) + ".wins=1\n";
    }
    const auto kept = parse_pilot(full + "mission.special_delivery.wins=2\n");
    REQUIRE(kept.has_value());
    CHECK(kept->missions.size() == kMaxRecords);  // the last unknown one made room
    CHECK(find_record(kept->missions, "special_delivery") != nullptr);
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
    go_to(game, boss_of(1).id);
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
    record_win(pilot.missions, mission("tryouts"), {1, 1});
    Game game = on_map(pilot);
    REQUIRE(&game.highlighted_mission() == &mission("home_field"));  // the next one to beat
    to_hold(game);
    const auto version = game.pilot_version(0);
    fire(game);
    skip_scene(game);
    win_hold(game);
    const MissionRecord* r = find_record(game.pilot()->missions, "fill_her_up");
    REQUIRE(r != nullptr);
    CHECK(r->wins == 1);
    CHECK(r->best_seconds == 3);  // to the win, not to the end of the flight out
    CHECK(game.last_result().seconds == 3);
    CHECK(game.last_result().win.first);
    REQUIRE(game.last_result().win.opened.size() == 1);
    CHECK(game.last_result().rank_before == 655);
    CHECK(game.last_result().rank_after == 471);
    CHECK(game.pilot_version(0) != version);
    to_map(game);
    CHECK(&game.highlighted_mission() == &mission("late_for_dinner"));
}

TEST_CASE("a beaten mission can be flown again from the map, for a better record") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("tryouts"), {1, 1});
    record_win(pilot.missions, mission("fill_her_up"), {0, 300});
    Game game = on_map(pilot);
    to_hold(game);
    const auto version = game.pilot_version(0);
    press(game, &PlayerInput::start_pressed);
    win_hold(game);
    CHECK_FALSE(game.last_result().win.first);
    CHECK(game.last_result().win.best_time);
    CHECK(game.last_result().win.opened.empty());
    CHECK(game.last_result().rank_before == 471);
    CHECK(game.last_result().rank_after == 471);
    const MissionRecord* r = find_record(game.pilot()->missions, "fill_her_up");
    REQUIRE(r != nullptr);
    CHECK(r->wins == 2);
    CHECK(r->best_seconds == 3);
    CHECK(game.pilot_version(0) != version);
    to_map(game);
    CHECK(&game.highlighted_mission() == &mission("fill_her_up"));  // it opened nothing
}

TEST_CASE("losing a mission records nothing and leads back to it") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("tryouts"), {1, 1});
    record_win(pilot.missions, mission("home_field"), {1, 1});
    Game game = on_map(pilot);
    REQUIRE(&game.highlighted_mission() == &mission("special_delivery"));  // next, but not what is flown
    go_to(game, "home_field");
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
    CHECK(game.last_result().rank_before == 471);
    CHECK(game.last_result().rank_after == 471);
    to_map(game);
    CHECK(&game.highlighted_mission() == &mission("home_field"));
}

TEST_CASE("the endless run records no mission, even when it is cleared") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("tryouts"), {1, 1});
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
    options.start_mission = &mission("fill_her_up");
    Game game(options);
    win_hold(game);
    CHECK(game.last_result().mission_cleared);
    CHECK(game.last_result().seconds == 3);  // the result screen shows it all the same
    CHECK_FALSE(game.last_result().win.first);
    for (const auto& pilot : game.roster().pilots) {
        CHECK((!pilot || pilot->missions.empty()));
    }
}

TEST_CASE("a win from a later act counts, but sets no best score or time") {
    const MissionSpec& m = missions()[1];
    MissionLog log;
    const WinResult first = record_win(log, m, {.score = 900, .seconds = 60, .from_start = false});
    CHECK(first.first);
    CHECK(mission_beaten(m, log));
    CHECK(log[0].best_score == 0);
    CHECK(log[0].best_seconds == 0);
    // The first one from the start sets both, however slow it is.
    const WinResult whole = record_win(log, m, {.score = 500, .seconds = 400});
    CHECK(whole.best_score);
    CHECK(whole.best_time);
    const WinResult later = record_win(log, m, {.score = 900, .seconds = 60, .from_start = false});
    CHECK_FALSE(later.best_score);
    CHECK_FALSE(later.best_time);
    CHECK(log[0].best_score == 500);
    CHECK(log[0].best_seconds == 400);
    CHECK(log[0].wins == 3);
}

TEST_CASE("a bonus is won once and stays, also in the pilot's file") {
    const MissionSpec& m = missions()[1];
    Pilot p = new_pilot(Hull::Lance, "NOVA");
    CHECK_FALSE(record_win(p.missions, m, {500, 400}).first_bonus);
    CHECK_FALSE(parse_pilot(format_pilot(p))->missions[0].bonus);
    CHECK(record_win(p.missions, m, {.score = 500, .seconds = 400, .bonus = true}).first_bonus);
    CHECK_FALSE(record_win(p.missions, m, {.score = 500, .seconds = 400, .bonus = true}).first_bonus);
    record_win(p.missions, m, {500, 400});
    CHECK(p.missions[0].bonus);
    CHECK(parse_pilot(format_pilot(p))->missions == p.missions);

    // One that has only been won from a later act has no best time, and that is read back as such.
    Pilot q = new_pilot(Hull::Lance, "NOVA");
    record_win(q.missions, m, {.score = 500, .seconds = 400, .from_start = false});
    CHECK(parse_pilot(format_pilot(q))->missions == q.missions);
}
