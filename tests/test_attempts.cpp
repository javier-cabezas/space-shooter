// How long mission attempts take: what is noted as one ends, and the file it goes into.

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>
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

/// In flight on Home Field, with a level 1 pilot who has beaten what comes before it.
Game in_flight() {
    Pilot pilot = new_pilot(Hull::Aegis, "NOVA 2");
    record_win(pilot.missions, *find_mission("tryouts"), {1, 1});
    pilot.xp = xp_for_level(2) - 10;  // so that a win brings a level
    Game::Options options;
    options.roster.pilots[0] = pilot;
    Game game(options);
    fire(game);
    fire(game);
    while (game.hangar_row() != Game::HangarRow::Missions) {
        press(game, &PlayerInput::up_pressed);
    }
    fire(game);
    REQUIRE(game.highlighted_mission().id == "home_field");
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

/// Clears the last wave of Home Field, up to the tick it is won.
void win(Game& game) {
    World& world = game.world();
    world.start_wave(static_cast<int>(world.mission()->spec->waves.size()));
    for (int guard = 0; guard < 40000 && !world.mission_won(); ++guard) {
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
    REQUIRE(world.mission_won());
}

void choose(Game& game, Game::Action action) {
    REQUIRE(std::ranges::contains(game.menu(), action));
    while (game.menu()[static_cast<std::size_t>(game.cursor())] != action) {
        press(game, &PlayerInput::down_pressed);
    }
    fire(game);
}

}  // namespace

TEST_CASE("an attempt is one line, with as many columns as the header") {
    const Attempt won{.pilot = "NOVA", .hull = Hull::Wisp, .level = 4, .mission = "special_delivery", .won = true, .seconds = 312, .wave = 6};
    CHECK(format_attempt(won, "2026-12-22T03:24:06Z") == "2026-12-22T03:24:06Z,NOVA,PHANTOM,4,special_delivery,won,312,6,1\n");
    const auto commas = [](std::string_view line) { return std::ranges::count(line, ','); };
    CHECK(commas(format_attempt(won, "now")) == commas(kAttemptHeader));

    Attempt lost = won;
    lost.won = false;
    for (const auto& [loss, result] : {std::pair{Loss::None, "left"}, std::pair{Loss::ShipLost, "ship_lost"},
                                       std::pair{Loss::StationLost, "station_lost"},
                                       std::pair{Loss::OutOfParcels, "out_of_parcels"},
                                       std::pair{Loss::OutOfTime, "out_of_time"},
                                       std::pair{Loss::AlarmRaised, "alarm_raised"}, std::pair{Loss::HaleTurnedBack, "hale_turned_back"}, std::pair{Loss::HaleLost, "hale_lost"},
                                       std::pair{Loss::ConvoyLost, "convoy_lost"}, std::pair{Loss::BearAdrift, "bear_adrift"}, std::pair{Loss::QuarryLost, "quarry_lost"},
                                       std::pair{Loss::OrderLost, "order_lost"},
                                       std::pair{Loss::BearDown, "bear_down"},
                                       std::pair{Loss::RecordersLost, "recorders_lost"}}) {
        lost.loss = loss;
        CHECK(format_attempt(lost, "now") == std::format("now,NOVA,PHANTOM,4,special_delivery,{},312,6,1\n", result));
    }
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
    CHECK(ended[0].mission == "home_field");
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
    win(game);
    fly_out(game);
    REQUIRE(game.last_result().mission_cleared);
    const std::vector<Attempt> ended = game.take_attempts();
    REQUIRE(ended.size() == 1);
    CHECK(ended[0].won);
    CHECK(ended[0].loss == Loss::None);
    CHECK(ended[0].seconds == game.last_result().seconds);
    REQUIRE(game.last_result().level_after > 1);
    CHECK(ended[0].level == 1);  // the level it was flown at, not the one it earned
    CHECK(ended[0].wave == static_cast<int>(find_mission("home_field")->waves.size()));
}

TEST_CASE("an attempt says which act it was flown from, not which it reached") {
    Game game = in_flight();
    const auto lose_in_act = [&](std::size_t act) {
        World& world = game.world();
        world.start_wave(world.mission()->spec->acts[act].first_wave);
        wait(game, 1.0f);
        world.mission()->station.hp = 0;
        fly_out(game);
        wait(game, 3.0f);
        const std::vector<Attempt> ended = game.take_attempts();
        REQUIRE(ended.size() == 1);
        return ended[0].act;
    };
    CHECK(lose_in_act(1) == 1);
    choose(game, Game::Action::RetryAct);
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(lose_in_act(2) == 2);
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

TEST_CASE("quitting to the title, and flying again after a loss, are attempts of their own") {
    Game game = in_flight();
    game.world().mission()->station.hp = 0;
    fly_out(game);
    REQUIRE(game.screen() == Screen::GameOver);
    CHECK(game.take_attempts().size() == 1);
    wait(game, 0.6f);
    choose(game, Game::Action::Retry);
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.take_attempts().empty());  // the loss was noted already
    REQUIRE(game.pause());
    game.tick({});
    choose(game, Game::Action::QuitToTitle);
    REQUIRE(game.screen() == Screen::Title);
    const std::vector<Attempt> ended = game.take_attempts();
    REQUIRE(ended.size() == 1);
    CHECK(ended[0].loss == Loss::None);
}

TEST_CASE("a mission decided just before the window closes is noted as decided") {
    Game lost = in_flight();
    lost.world().mission()->station.hp = 0;
    lost.tick({});
    REQUIRE(lost.screen() == Screen::Playing);  // the loss is still playing out
    lost.bank_salvage();
    std::vector<Attempt> ended = lost.take_attempts();
    REQUIRE(ended.size() == 1);
    CHECK(ended[0].loss == Loss::StationLost);

    Game won = in_flight();
    win(won);
    wait(won, 2.0f);  // the ship is still flying on
    REQUIRE(won.screen() == Screen::Playing);
    const int seconds = won.world().mission()->seconds;
    won.bank_salvage();
    ended = won.take_attempts();
    REQUIRE(ended.size() == 1);
    CHECK(ended[0].won);
    CHECK(ended[0].seconds == seconds);  // when it was won, not when the window closed
    CHECK(won.world().run_time() >= static_cast<float>(seconds) + 1.0f);
}

TEST_CASE("only a pilot's missions are noted, not the endless run or a flight without a pilot") {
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

    Game::Options alone;
    alone.start_hull = Hull::Lance;
    alone.start_mission = find_mission("home_field");
    Game game(alone);
    REQUIRE(game.screen() == Screen::Playing);
    REQUIRE(game.world().mission());
    wait(game, 1.0f);
    game.bank_salvage();
    CHECK(game.take_attempts().empty());
}
