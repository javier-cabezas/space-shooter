#include <optional>

#include <catch2/catch_test_macros.hpp>

#include "game/game.hpp"
#include "game/settings.hpp"

using namespace shooter;

namespace {

using Screen = Game::Screen;
using Action = Game::Action;

PlayerInput fire() {
    PlayerInput in;
    in.fire = true;
    in.fire_pressed = true;
    return in;
}
PlayerInput down() {
    PlayerInput in;
    in.down_pressed = true;
    return in;
}
PlayerInput up() {
    PlayerInput in;
    in.up_pressed = true;
    return in;
}
PlayerInput back() {
    PlayerInput in;
    in.back_pressed = true;
    return in;
}
/// Esc on a keyboard: pause and back together.
PlayerInput escape() {
    PlayerInput in;
    in.pause_pressed = true;
    in.back_pressed = true;
    return in;
}
PlayerInput start_button() {
    PlayerInput in;
    in.pause_pressed = true;
    in.start_pressed = true;
    return in;
}

/// Taps fire, then lets go, so the next screen sees a released button.
void tap_fire(Game& game) {
    game.tick(fire());
    game.tick({});
}

void move_to(Game& game, Action action) {
    for (int guard = 0; guard < 10 && game.menu()[static_cast<std::size_t>(game.cursor())] != action; ++guard) {
        game.tick(down());
        game.tick({});
    }
    REQUIRE(game.menu()[static_cast<std::size_t>(game.cursor())] == action);
}

void choose(Game& game, Action action) {
    move_to(game, action);
    tap_fire(game);
}

Game playing(Hull hull = Hull::Lance) {
    Game game({.seed = 2, .start_hull = hull});
    REQUIRE(game.screen() == Screen::Playing);
    return game;
}

void lose_run(Game& game, const PlayerInput& in) {
    game.world().set_spawning(false);
    for (int guard = 0; guard < 20000 && game.screen() == Screen::Playing; ++guard) {
        World& w = game.world();
        if (w.player().alive() && !w.player().invulnerable()) {
            Bullet b;
            b.kind = BulletKind::EnemyOrb;
            b.radius = 5.0f;
            b.pos = w.player().position();
            w.add_bullet(b);
        }
        game.tick(in);
    }
}

}  // namespace

// ---------------------------------------------------------------- title

TEST_CASE("the game opens on the title menu, and Start goes to ship select") {
    Game game({});
    REQUIRE(game.screen() == Screen::Title);
    CHECK_FALSE(game.has_world());
    CHECK(game.menu().size() == 4);
    CHECK(game.cursor() == 0);
    tap_fire(game);
    CHECK(game.screen() == Screen::Select);
    game.tick(back());
    CHECK(game.screen() == Screen::Title);
}

TEST_CASE("menus step with taps, wrap round, and repeat when held") {
    Game game({});
    game.tick(down());
    CHECK(game.cursor() == 1);
    game.tick(up());
    game.tick(up());
    CHECK(game.cursor() == 3);  // wrapped to the last line

    PlayerInput held;
    held.move = {0.0f, 1.0f};  // stick held down for one second
    int steps = 0;
    int last = game.cursor();
    for (int i = 0; i < 120; ++i) {
        game.tick(held);
        if (game.cursor() != last) {
            ++steps;
            last = game.cursor();
        }
    }
    CHECK(steps >= 4);  // one at once, then one every 0.25 s
    CHECK(steps <= 5);
}

TEST_CASE("Back on the title moves to Quit, and Quit asks to close the game") {
    Game game({});
    game.tick(escape());
    CHECK(game.screen() == Screen::Title);
    CHECK(game.menu()[static_cast<std::size_t>(game.cursor())] == Action::Quit);
    CHECK_FALSE(game.quit_requested());
    tap_fire(game);
    CHECK(game.quit_requested());
}

TEST_CASE("a gamepad's Start confirms on the title and on ship select") {
    Game game({});
    game.tick(start_button());
    REQUIRE(game.screen() == Screen::Select);
    game.tick({});
    game.tick(start_button());
    CHECK(game.screen() == Screen::Playing);
}

// ---------------------------------------------------------------- ship select

TEST_CASE("ship select: move to choose, fire to start") {
    Game game({});
    tap_fire(game);
    REQUIRE(game.screen() == Screen::Select);
    CHECK(game.selected() == Hull::Lance);

    PlayerInput right;
    right.move = {1.0f, 0.0f};
    game.tick(right);
    CHECK(game.selected() == Hull::Aegis);
    game.tick({});
    game.tick(right);
    game.tick({});
    CHECK(game.selected() == Hull::Wisp);
    game.tick(right);  // wraps around
    game.tick({});
    CHECK(game.selected() == Hull::Lance);
    PlayerInput tap;
    tap.left_pressed = true;
    game.tick(tap);
    game.tick({});
    CHECK(game.selected() == Hull::Wisp);

    game.tick(fire());
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().hull() == Hull::Wisp);
}

TEST_CASE("fire held from the title must be released before it launches a ship") {
    Game game({});
    PlayerInput held;
    held.fire = true;
    game.tick(fire());
    REQUIRE(game.screen() == Screen::Select);
    for (int i = 0; i < 10; ++i) {
        game.tick(held);
    }
    CHECK(game.screen() == Screen::Select);
    game.tick({});
    game.tick(held);
    CHECK(game.screen() == Screen::Playing);
}

TEST_CASE("the fire press that confirms a ship doesn't also use a bomb or special") {
    Game game({.seed = 5});
    tap_fire(game);
    PlayerInput in;
    in.fire = true;
    in.bomb = true;  // held through the confirm
    game.tick(in);
    REQUIRE(game.screen() == Screen::Playing);
    const int bombs = game.world().loadout().bombs;
    for (int i = 0; i < 10; ++i) {
        game.tick(in);
    }
    CHECK(game.world().loadout().bombs == bombs);
}

TEST_CASE("a start hull skips the menus") {
    Game game({.seed = 1, .start_hull = Hull::Aegis, .auto_restart = true});
    CHECK(game.screen() == Screen::Playing);
    CHECK(game.world().hull() == Hull::Aegis);
}

// ---------------------------------------------------------------- pause

TEST_CASE("pause freezes the run; pause or back resumes it") {
    Game game = playing();
    for (int i = 0; i < 30; ++i) {
        game.tick({});
    }
    const auto ticks = game.world().ticks();
    game.tick(escape());
    REQUIRE(game.screen() == Screen::Paused);
    CHECK(game.over_run());
    for (int i = 0; i < 120; ++i) {
        game.tick({});
    }
    CHECK(game.world().ticks() == ticks);
    game.tick(escape());
    CHECK(game.screen() == Screen::Playing);

    game.tick(start_button());
    REQUIRE(game.screen() == Screen::Paused);
    game.tick(back());
    CHECK(game.screen() == Screen::Playing);
    game.tick({});
    CHECK(game.world().ticks() == ticks + 1);  // pausing and resuming ticks don't run the world
}

TEST_CASE("a bomb held while resuming isn't a fresh press") {
    Game game = playing();
    game.world().set_spawning(false);
    game.tick(escape());
    REQUIRE(game.screen() == Screen::Paused);
    game.tick({});
    PlayerInput resume = fire();  // Resume is the first line
    resume.bomb = true;
    game.tick(resume);
    REQUIRE(game.screen() == Screen::Playing);
    const int bombs = game.world().loadout().bombs;
    PlayerInput held;
    held.bomb = true;
    for (int i = 0; i < 10; ++i) {
        game.tick(held);
    }
    CHECK(game.world().loadout().bombs == bombs);
}

TEST_CASE("restart from the pause menu begins a fresh run with the same hull") {
    Game game = playing(Hull::Wisp);
    for (int i = 0; i < 300; ++i) {
        game.tick({});
    }
    game.tick(escape());
    game.tick({});
    choose(game, Action::Restart);
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().hull() == Hull::Wisp);
    CHECK(game.world().ticks() <= 2);
}

TEST_CASE("quit to title from the pause menu ends the run") {
    Game game = playing();
    game.tick(escape());
    game.tick({});
    choose(game, Action::QuitToTitle);
    CHECK(game.screen() == Screen::Title);
    CHECK_FALSE(game.has_world());
}

TEST_CASE("pause() only pauses a run in progress") {
    Game title({});
    title.pause();
    CHECK(title.screen() == Screen::Title);

    Game game = playing();
    game.pause();
    CHECK(game.screen() == Screen::Paused);
    game.pause();  // already paused: stays
    CHECK(game.screen() == Screen::Paused);
}

// ---------------------------------------------------------------- options and controls

TEST_CASE("options from the pause menu go back to the pause menu, over the run") {
    Game game = playing();
    game.tick(escape());
    game.tick({});
    choose(game, Action::OpenOptions);
    REQUIRE(game.screen() == Screen::Options);
    CHECK(game.over_run());
    game.tick(back());
    CHECK(game.screen() == Screen::Paused);
    CHECK(game.menu()[static_cast<std::size_t>(game.cursor())] == Action::OpenOptions);
}

TEST_CASE("controls from the title go back to the title") {
    Game game({});
    choose(game, Action::OpenControls);
    REQUIRE(game.screen() == Screen::Controls);
    CHECK_FALSE(game.over_run());
    tap_fire(game);  // the only line is Back
    CHECK(game.screen() == Screen::Title);
    CHECK(game.menu()[static_cast<std::size_t>(game.cursor())] == Action::OpenControls);
}

TEST_CASE("options toggle with fire or left and right, and report each change") {
    Game game({.settings = {.fullscreen = false, .rumble = true}});
    choose(game, Action::OpenOptions);
    REQUIRE(game.screen() == Screen::Options);
    const auto v0 = game.settings_version();
    tap_fire(game);  // Fullscreen is the first line
    CHECK(game.settings().fullscreen);
    CHECK(game.settings_version() == v0 + 1);
    CHECK(action_label(Action::Fullscreen, game.settings()) == "FULLSCREEN: ON");

    game.tick(down());
    game.tick({});
    PlayerInput right;
    right.right_pressed = true;
    game.tick(right);
    CHECK_FALSE(game.settings().rumble);
    CHECK(game.settings_version() == v0 + 2);

    game.set_fullscreen(false);  // F11
    CHECK_FALSE(game.settings().fullscreen);
    CHECK(game.settings_version() == v0 + 3);
    game.set_fullscreen(false);  // no change, no report
    CHECK(game.settings_version() == v0 + 3);
}

// ---------------------------------------------------------------- game over

TEST_CASE("after game over the run stays behind a menu: retry, change hull or title") {
    Game game = playing(Hull::Aegis);
    lose_run(game, {});
    REQUIRE(game.screen() == Screen::GameOver);
    REQUIRE(game.has_world());
    CHECK(game.over_run());
    CHECK(game.world().game_over());

    tap_fire(game);  // Retry
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().hull() == Hull::Aegis);
    CHECK_FALSE(game.world().game_over());

    lose_run(game, {});
    REQUIRE(game.screen() == Screen::GameOver);
    choose(game, Action::ChangeHull);
    CHECK(game.screen() == Screen::Select);
    CHECK_FALSE(game.has_world());
}

TEST_CASE("after game over with fire held, only a fresh press confirms") {
    Game game = playing();
    PlayerInput held;
    held.fire = true;
    lose_run(game, held);
    REQUIRE(game.screen() == Screen::GameOver);
    for (int i = 0; i < 10; ++i) {
        game.tick(held);
    }
    CHECK(game.screen() == Screen::GameOver);
    PlayerInput again = held;
    again.fire_pressed = true;  // released and pressed again within one frame
    game.tick(again);
    CHECK(game.screen() == Screen::Playing);
}

TEST_CASE("after game over, a direction held from the run waits before stepping") {
    Game game = playing();
    PlayerInput held;
    held.move = {0.0f, 1.0f};
    lose_run(game, held);
    REQUIRE(game.screen() == Screen::GameOver);
    for (int i = 0; i < 20; ++i) {  // under the 0.25 s repeat delay
        game.tick(held);
    }
    CHECK(game.cursor() == 0);
    for (int i = 0; i < 20; ++i) {
        game.tick(held);
    }
    CHECK(game.cursor() != 0);
}

TEST_CASE("Back on game over moves to Quit to title instead of leaving") {
    Game game = playing();
    lose_run(game, {});
    REQUIRE(game.screen() == Screen::GameOver);
    game.tick(back());
    CHECK(game.screen() == Screen::GameOver);
    CHECK(game.menu()[static_cast<std::size_t>(game.cursor())] == Action::QuitToTitle);
}

// ---------------------------------------------------------------- rumble

TEST_CASE("hits rumble the pad, unless rumble is off") {
    for (const bool on : {true, false}) {
        Game game({.seed = 2, .start_hull = Hull::Lance, .settings = {.fullscreen = false, .rumble = on}});
        game.world().set_spawning(false);
        for (int i = 0; i < 400; ++i) {
            game.tick({});  // spawn protection wears off
        }
        CHECK_FALSE(game.take_rumble());
        Bullet b;
        b.kind = BulletKind::EnemyOrb;
        b.radius = 5.0f;
        b.pos = game.world().player().position();
        game.world().add_bullet(b);
        game.tick({});
        const auto r = game.take_rumble();
        CHECK(r.has_value() == on);
        CHECK_FALSE(game.take_rumble());  // taken once
    }
}

// ---------------------------------------------------------------- settings file

TEST_CASE("settings round-trip and survive junk") {
    const Settings s{.fullscreen = true, .rumble = false};
    CHECK(parse_settings(format_settings(s)) == s);
    CHECK(parse_settings("") == Settings{});
    const Settings odd = parse_settings("# comment\nnonsense\nvolume=7\n fullscreen = on \r\nrumble=maybe\n");
    CHECK(odd.fullscreen);
    CHECK(odd.rumble);  // unreadable value keeps the default
}
