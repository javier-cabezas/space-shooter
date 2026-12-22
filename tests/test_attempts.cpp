// How long mission attempts take: what is noted as one ends, and the file it goes into.

#include <algorithm>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "game/attempts.hpp"
#include "game/game.hpp"
#include "game/mission.hpp"
#include "game/pilot.hpp"
#include "game/progress.hpp"

using namespace shooter;

namespace {

using Screen = Game::Screen;
using Loss = MissionState::Loss;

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

void wait(Game& game, float seconds) {
    for (int i = 0; i < static_cast<int>(seconds / World::kTickSeconds); ++i) {
        game.tick({});
    }
}

/// In flight on Opening Hours, with a pilot who has beaten what comes before it.
Game in_flight() {
    Pilot pilot = new_pilot(Hull::Aegis, "NOVA 2");
    record_win(pilot.missions, *find_mission("reading_of_the_will"), 1, 1);
    Game::Options options;
    options.roster.pilots[0] = pilot;
    Game game(options);
    fire(game);
    fire(game);
    while (game.hangar_row() != Game::HangarRow::Missions) {
        press(game, &PlayerInput::up_pressed);
    }
    fire(game);
    REQUIRE(game.highlighted_mission().id == "opening_hours");
    fire(game);
    wait(game, 0.5f);
    press(game, &PlayerInput::start_pressed);  // past the briefing
    REQUIRE(game.screen() == Screen::Playing);
    return game;
}

void fly_out(Game& game) {
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
        game.tick({});
    }
    REQUIRE(game.screen() != Screen::Playing);
}

void choose(Game& game, Game::Action action) {
    while (game.menu()[static_cast<std::size_t>(game.cursor())] != action) {
        press(game, &PlayerInput::down_pressed);
    }
    fire(game);
}

}  // namespace

TEST_CASE("an attempt is one line, with as many columns as the header") {
    const Attempt won{.pilot = "NOVA", .hull = Hull::Wisp, .level = 4, .mission = "the_tab", .won = true, .seconds = 312, .wave = 6};
    CHECK(format_attempt(won, "2026-12-22T03:24:06Z") == "2026-12-22T03:24:06Z,NOVA,PHANTOM,4,the_tab,won,312,6\n");
    const auto commas = [](std::string_view line) { return std::ranges::count(line, ','); };
    CHECK(commas(format_attempt(won, "now")) == commas(kAttemptHeader));

    Attempt lost = won;
    lost.won = false;
    std::set<std::string> lines;
    for (const Loss loss : {Loss::None, Loss::ShipLost, Loss::StationLost, Loss::OutOfTabs, Loss::OutOfTime}) {
        lost.loss = loss;
        CHECK(lines.insert(format_attempt(lost, "now")).second);
        CHECK(lines.rbegin()->find(",,") == std::string::npos);
    }
    CHECK(lines.contains("now,NOVA,PHANTOM,4,the_tab,left,312,6\n"));
    CHECK(kNameChars.find_first_of(",\"\n") == std::string_view::npos);  // so nothing needs quotes
}

TEST_CASE("a lost mission is noted once, with the time until it was lost") {
    Game game = in_flight();
    CHECK(game.take_attempts().empty());
    wait(game, 5.0f);
    game.world().mission()->station.hp = 0;
    fly_out(game);
    const std::vector<Attempt> ended = game.take_attempts();
    REQUIRE(ended.size() == 1);
    CHECK(ended[0].pilot == "NOVA 2");
    CHECK(ended[0].hull == Hull::Aegis);
    CHECK(ended[0].level == 1);
    CHECK(ended[0].mission == "opening_hours");
    CHECK_FALSE(ended[0].won);
    CHECK(ended[0].loss == Loss::StationLost);
    CHECK(ended[0].seconds >= 4);
    CHECK(ended[0].seconds <= 5);  // not the seconds the game over takes to show
    CHECK(ended[0].wave == 1);
    CHECK(game.take_attempts().empty());
    game.bank_salvage();  // as closing the window does
    CHECK(game.take_attempts().empty());
}

TEST_CASE("a won mission is noted with the time of the win") {
    Game game = in_flight();
    const int last = static_cast<int>(find_mission("opening_hours")->waves.size());
    game.world().start_wave(last);
    for (int guard = 0; guard < 40000 && game.screen() == Screen::Playing; ++guard) {
        World& world = game.world();
        for (const Enemy& e : world.enemies()) {
            Bullet b;
            b.pos = e.pos;
            b.radius = 60.0f;
            b.damage = 1000.0f;
            world.add_bullet(b);
        }
        world.player().make_invulnerable(1.0f);
        world.mission()->station.hp = world.mission()->station.max_hp;
        game.tick({});
    }
    REQUIRE(game.last_result().mission_cleared);
    const std::vector<Attempt> ended = game.take_attempts();
    REQUIRE(ended.size() == 1);
    CHECK(ended[0].won);
    CHECK(ended[0].loss == Loss::None);
    CHECK(ended[0].seconds == game.last_result().seconds);
    CHECK(ended[0].wave == last);
}

TEST_CASE("leaving a mission early is noted, without the time spent paused") {
    Game game = in_flight();
    wait(game, 3.0f);
    REQUIRE(game.pause());
    wait(game, 10.0f);
    choose(game, Game::Action::Restart);
    REQUIRE(game.screen() == Screen::Playing);
    std::vector<Attempt> ended = game.take_attempts();
    REQUIRE(ended.size() == 1);
    CHECK_FALSE(ended[0].won);
    CHECK(ended[0].loss == Loss::None);
    CHECK(ended[0].seconds >= 2);
    CHECK(ended[0].seconds <= 3);

    wait(game, 1.5f);
    game.bank_salvage();  // the window closed mid-flight
    ended = game.take_attempts();
    REQUIRE(ended.size() == 1);
    CHECK(ended[0].seconds == 1);
}

TEST_CASE("only a pilot's missions are noted, not the endless run") {
    Game::Options options;
    options.roster.pilots[0] = new_pilot(Hull::Lance, "NOVA");
    Game endless(options);
    fire(endless);
    fire(endless);
    press(endless, &PlayerInput::start_pressed);
    REQUIRE(endless.screen() == Screen::Playing);
    REQUIRE_FALSE(endless.world().mission());
    wait(endless, 1.0f);
    endless.bank_salvage();
    CHECK(endless.take_attempts().empty());
}
