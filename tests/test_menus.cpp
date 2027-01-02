#include <cmath>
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

void wait_for_game_over_menu(Game& game) {
    for (int i = 0; i < static_cast<int>(Game::kGameOverMenuDelay * 120.0f) + 1; ++i) {
        game.tick({});
    }
}

void hit_player(World& w) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = w.player().position();
    w.add_bullet(b);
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

TEST_CASE("the game opens on the title menu, and Start goes to the pilots") {
    Game game({});
    REQUIRE(game.screen() == Screen::Title);
    CHECK_FALSE(game.has_world());
    CHECK(game.menu().size() == 4);
    CHECK(game.cursor() == 0);
    tap_fire(game);
    CHECK(game.screen() == Screen::Pilots);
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

TEST_CASE("a gamepad's Start confirms on the title and the pilots, creates a pilot and launches") {
    Game game({});
    game.tick(start_button());
    REQUIRE(game.screen() == Screen::Pilots);
    game.tick({});
    game.tick(start_button());
    REQUIRE(game.screen() == Screen::Create);
    game.tick({});
    game.tick(start_button());
    REQUIRE(game.screen() == Screen::Hangar);
    game.tick({});
    game.tick(start_button());
    CHECK(game.screen() == Screen::Playing);
}

// ---------------------------------------------------------------- a new pilot

TEST_CASE("a new pilot: pick the class, create it and fly it") {
    Game game({});
    tap_fire(game);
    REQUIRE(game.screen() == Screen::Pilots);
    tap_fire(game);  // the first slot is empty: a new pilot
    REQUIRE(game.screen() == Screen::Create);
    CHECK(game.create_row() == Game::CreateRow::Class);
    CHECK(game.draft().hull == Hull::Lance);

    PlayerInput right;
    right.move = {1.0f, 0.0f};
    game.tick(right);
    CHECK(game.draft().hull == Hull::Aegis);
    game.tick({});
    game.tick(right);
    game.tick({});
    CHECK(game.draft().hull == Hull::Wisp);
    game.tick(right);  // wraps around
    game.tick({});
    CHECK(game.draft().hull == Hull::Lance);
    PlayerInput tap;
    tap.left_pressed = true;
    game.tick(tap);
    game.tick({});
    CHECK(game.draft().hull == Hull::Wisp);

    for (int guard = 0; guard < Game::kCreateRows && game.create_row() != Game::CreateRow::Create; ++guard) {
        game.tick(down());
        game.tick({});
    }
    game.tick(fire());
    REQUIRE(game.screen() == Screen::Hangar);  // the new pilot's hangar, on Launch
    CHECK(game.hangar_row() == Game::HangarRow::Launch);
    REQUIRE(game.pilot() != nullptr);
    CHECK(game.pilot()->hull == Hull::Wisp);
    game.tick({});
    game.tick(fire());
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().hull() == Hull::Wisp);
}

TEST_CASE("fire held from the title must be released before each step towards a launch") {
    Game game({});
    PlayerInput held;
    held.fire = true;
    game.tick(fire());
    REQUIRE(game.screen() == Screen::Pilots);
    for (int i = 0; i < 10; ++i) {
        game.tick(held);
    }
    CHECK(game.screen() == Screen::Pilots);
    game.tick({});
    game.tick(held);
    REQUIRE(game.screen() == Screen::Create);
    for (int i = 0; i < 10; ++i) {
        game.tick(held);  // nor does it step the class over and over
    }
    CHECK(game.draft().hull == Hull::Lance);
    PlayerInput start_held = start_button();
    start_held.fire = true;  // still held through the Start that creates the pilot
    game.tick(start_held);
    REQUIRE(game.screen() == Screen::Hangar);
    for (int i = 0; i < 10; ++i) {
        game.tick(held);
    }
    CHECK(game.screen() == Screen::Hangar);
    game.tick({});
    game.tick(held);
    CHECK(game.screen() == Screen::Playing);
}

TEST_CASE("buttons held through the launch don't shoot, bomb or use the special") {
    Game game({.seed = 5});
    tap_fire(game);
    tap_fire(game);  // a new pilot
    PlayerInput right;
    right.right_pressed = true;
    game.tick(right);  // Aegis: its special goes off on a press
    game.tick({});
    game.tick(start_button());  // created: to the hangar
    game.tick({});
    REQUIRE(game.screen() == Screen::Hangar);
    PlayerInput in;
    in.fire = true;
    in.bomb = true;
    in.special = true;  // all held through the confirm
    game.tick(in);
    REQUIRE(game.screen() == Screen::Playing);
    REQUIRE(game.world().hull() == Hull::Aegis);
    game.world().set_spawning(false);
    game.world().loadout().special_charge = 1.0f;
    const int bombs = game.world().loadout().bombs;
    for (int i = 0; i < 10; ++i) {
        game.tick(in);
    }
    CHECK(game.world().loadout().bombs == bombs);
    CHECK(game.world().specials().dome_timer == 0.0f);
    CHECK(game.world().bullets().empty());
    // Let go and press again: now they work.
    game.tick({});
    game.tick(in);
    CHECK(game.world().loadout().bombs == bombs - 1);
    CHECK(game.world().specials().dome_timer > 0.0f);
    CHECK_FALSE(game.world().bullets().empty());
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
    game.world().start_wave(3);
    PlayerInput shoot;
    shoot.fire = true;
    for (int i = 0; i < 1200 && game.world().score() == 0; ++i) {
        game.tick(shoot);
    }
    REQUIRE(game.world().wave().number == 3);
    REQUIRE(game.world().score() > 0);
    game.tick({});
    game.tick(escape());
    game.tick({});
    const auto flights = game.flights();
    choose(game, Action::Restart);  // the confirm tick starts the run, the release tick runs it once
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.flights() == flights + 1);
    CHECK(game.world().hull() == Hull::Wisp);
    CHECK(game.world().ticks() == 1);
    CHECK(game.world().score() == 0);
    CHECK(game.world().wave().number == 1);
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
    CHECK_FALSE(title.pause());
    CHECK(title.screen() == Screen::Title);

    Game game = playing();
    CHECK(game.pause());
    CHECK(game.screen() == Screen::Paused);
    CHECK_FALSE(game.pause());  // already paused: stays
    CHECK(game.screen() == Screen::Paused);
}

TEST_CASE("after pause(), fire still held must be released before it resumes") {
    Game game = playing();
    PlayerInput held;
    held.fire = true;
    game.tick({});  // fire goes down in the very frame the window loses focus
    REQUIRE(game.pause());
    for (int i = 0; i < 10; ++i) {
        game.tick(held);
    }
    CHECK(game.screen() == Screen::Paused);
    game.tick({});
    game.tick(held);
    CHECK(game.screen() == Screen::Playing);
}

TEST_CASE("no pausing during the game-over countdown") {
    Game game = playing();
    game.world().set_spawning(false);
    for (int guard = 0; guard < 20000 && !game.world().game_over(); ++guard) {
        if (game.world().player().alive() && !game.world().player().invulnerable()) {
            hit_player(game.world());
        }
        game.tick({});
    }
    REQUIRE(game.world().game_over());
    REQUIRE(game.screen() == Screen::Playing);
    CHECK_FALSE(game.pause());
    game.tick(escape());
    CHECK(game.screen() == Screen::Playing);
}

TEST_CASE("resuming with B (also the special) doesn't fire the special") {
    SECTION("Aegis with a full meter") {
        Game game = playing(Hull::Aegis);
        game.world().set_spawning(false);
        game.world().loadout().special_charge = 1.0f;
        game.tick(escape());
        game.tick({});
        PlayerInput b = back();
        b.special = true;
        b.special_pressed = true;
        game.tick(b);
        REQUIRE(game.screen() == Screen::Playing);
        PlayerInput held;
        held.special = true;
        for (int i = 0; i < 30; ++i) {
            game.tick(held);
        }
        CHECK(game.world().specials().dome_timer == 0.0f);
        CHECK(game.world().loadout().special_charge == 1.0f);
    }
    SECTION("Lance with a charged Rail Lance") {
        Game game = playing(Hull::Lance);
        game.world().set_spawning(false);
        game.world().loadout().special_charge = 1.0f;
        PlayerInput held;
        held.special = true;
        for (int i = 0; i < static_cast<int>(World::kLanceChargeSeconds * 120.0f) + 5; ++i) {
            game.tick(held);
        }
        REQUIRE(game.world().specials().lance_hold >= World::kLanceChargeSeconds);
        PlayerInput pause_held = escape();
        pause_held.special = true;
        game.tick(pause_held);
        REQUIRE(game.screen() == Screen::Paused);
        PlayerInput b = back();
        b.special = true;
        game.tick(b);
        REQUIRE(game.screen() == Screen::Playing);
        for (int i = 0; i < static_cast<int>(World::kLanceChargeSeconds * 120.0f) + 5; ++i) {
            game.tick(held);  // the held-over B charges nothing
        }
        CHECK(game.world().specials().lance_hold == 0.0f);
        PlayerInput release;
        release.special_released = true;
        game.tick(release);
        CHECK(game.world().specials().beam_timer == 0.0f);
        CHECK(game.world().loadout().special_charge == 1.0f);
        // A real press and hold after that charges and fires as usual.
        for (int i = 0; i < static_cast<int>(World::kLanceChargeSeconds * 120.0f) + 5; ++i) {
            game.tick(held);
        }
        game.tick(release);
        CHECK(game.world().specials().beam_timer > 0.0f);
    }
    SECTION("Wisp with a full meter") {
        Game game = playing(Hull::Wisp);
        game.world().set_spawning(false);
        game.world().loadout().special_charge = 1.0f;
        game.tick(escape());
        game.tick({});
        PlayerInput b = back();
        b.special = true;
        game.tick(b);
        REQUIRE(game.screen() == Screen::Playing);
        PlayerInput held;
        held.special = true;
        held.move = {1.0f, 0.0f};
        for (int i = 0; i < 30; ++i) {
            game.tick(held);
        }
        CHECK(game.world().loadout().special_charge == 1.0f);  // no Phase Drift
        game.tick({});
        game.tick(held);
        CHECK(game.world().loadout().special_charge == 0.0f);  // a fresh press dashes
    }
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

TEST_CASE("controls from the pause menu go back to the pause menu") {
    Game game = playing();
    game.tick(escape());
    game.tick({});
    choose(game, Action::OpenControls);
    REQUIRE(game.screen() == Screen::Controls);
    CHECK(game.over_run());
    game.tick(escape());
    CHECK(game.screen() == Screen::Paused);
    CHECK(game.menu()[static_cast<std::size_t>(game.cursor())] == Action::OpenControls);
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

    // Held right: one flip, no repeat.
    PlayerInput hold_right;
    hold_right.move = {1.0f, 0.0f};
    for (int i = 0; i < 120; ++i) {
        game.tick(hold_right);
    }
    CHECK(game.settings().rumble);
    CHECK(game.settings_version() == v0 + 3);
    game.tick({});
    game.tick(right);  // flip back off for the rest of the test
    REQUIRE_FALSE(game.settings().rumble);
    const auto v1 = game.settings_version();
    REQUIRE(v1 == v0 + 4);

    game.set_fullscreen(false);  // F11
    CHECK_FALSE(game.settings().fullscreen);
    CHECK(game.settings_version() == v1 + 1);
    game.set_fullscreen(false);  // no change, no report
    CHECK(game.settings_version() == v1 + 1);
}

TEST_CASE("the effects and the music are set in steps, between off and full") {
    Game game({.settings = {.sound = 80, .music = 40}});
    choose(game, Action::OpenOptions);
    game.tick(down());
    game.tick({});
    game.tick(down());
    game.tick({});
    REQUIRE(game.menu()[static_cast<std::size_t>(game.cursor())] == Action::SoundVolume);
    CHECK(action_label(Action::SoundVolume, game.settings()) == "EFFECTS: 80%");
    const auto version = game.settings_version();

    PlayerInput right;
    right.right_pressed = true;
    game.tick(right);
    CHECK(game.settings().sound == 90);
    CHECK(game.settings_version() == version + 1);
    tap_fire(game);
    CHECK(game.settings().sound == 100);
    game.tick(right);  // no louder than that
    CHECK(game.settings().sound == 100);
    CHECK(game.settings_version() == version + 2);
    tap_fire(game);  // confirm goes round
    CHECK(game.settings().sound == 0);
    CHECK(action_label(Action::SoundVolume, game.settings()) == "EFFECTS: OFF");

    // Held, it goes on.
    PlayerInput hold_right;
    hold_right.move = {1.0f, 0.0f};
    for (int i = 0; i < 120; ++i) {
        game.tick(hold_right);
    }
    CHECK(game.settings().sound >= 40);
    CHECK(game.settings().sound < 100);
    CHECK(game.settings().music == 40);

    const int sound = game.settings().sound;
    game.tick({});
    game.tick(down());
    game.tick({});
    REQUIRE(game.menu()[static_cast<std::size_t>(game.cursor())] == Action::MusicVolume);
    CHECK(action_label(Action::MusicVolume, game.settings()) == "MUSIC: 40%");
    PlayerInput left;
    left.left_pressed = true;
    game.tick(left);
    CHECK(game.settings().music == 30);
    tap_fire(game);
    CHECK(game.settings().music == 40);
    CHECK(game.settings().sound == sound);
}

TEST_CASE("a mostly sideways stick flips an option instead of moving the cursor") {
    Game game({});
    choose(game, Action::OpenOptions);
    REQUIRE(game.cursor() == 0);
    PlayerInput tilt;
    tilt.move = {0.85f, 0.52f};
    game.tick(tilt);
    CHECK(game.cursor() == 0);
    CHECK(game.settings().fullscreen);
}

TEST_CASE("a stick held near 45 degrees doesn't spin the cursor") {
    Game game({});
    choose(game, Action::OpenOptions);
    REQUIRE(game.cursor() == 0);
    PlayerInput a;
    a.move = {0.72f, 0.70f};
    PlayerInput b;
    b.move = {0.70f, 0.72f};
    for (int i = 0; i < 28; ++i) {  // under the repeat delay, jittering across the diagonal
        game.tick(i % 2 == 0 ? a : b);
    }
    CHECK(game.cursor() <= 1);  // at most the one step of a fresh push

    // Letting go of a sideways tilt doesn't move the cursor on the way back to centre.
    Game other({});
    choose(other, Action::OpenOptions);
    PlayerInput tilt;
    tilt.move = {0.85f, 0.52f};
    other.tick(tilt);
    PlayerInput easing;
    easing.move = {0.50f, 0.52f};
    other.tick(easing);
    other.tick({});
    CHECK(other.cursor() == 0);
}

TEST_CASE("a step and a confirm in the same tick confirm the line stepped to") {
    Game game({});
    PlayerInput both = fire();
    both.down_pressed = true;
    game.tick(both);
    CHECK(game.screen() == Screen::Options);
}

TEST_CASE("a diagonal stick moving down the options doesn't flip what it passes") {
    Game game({});
    choose(game, Action::OpenOptions);
    REQUIRE(game.cursor() == 0);
    const Settings before = game.settings();
    PlayerInput diagonal;
    diagonal.move = {0.6f, 0.7f};  // past the step threshold on both axes
    game.tick(diagonal);
    CHECK(game.cursor() == 1);
    CHECK(game.settings() == before);
    game.tick({});
    PlayerInput both = back();
    both.right_pressed = true;  // Back wins over a flip in the same tick
    game.tick(both);
    CHECK(game.screen() == Screen::Title);
    CHECK(game.settings() == before);
}

// ---------------------------------------------------------------- game over

TEST_CASE("after game over the run stays behind a menu: retry, change hull or title") {
    Game game = playing(Hull::Aegis);
    lose_run(game, {});
    REQUIRE(game.screen() == Screen::GameOver);
    REQUIRE(game.has_world());
    CHECK(game.over_run());
    CHECK(game.world().game_over());

    tap_fire(game);  // too soon: the menu isn't showing yet
    CHECK(game.screen() == Screen::GameOver);
    wait_for_game_over_menu(game);
    tap_fire(game);  // Retry
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().hull() == Hull::Aegis);
    CHECK_FALSE(game.world().game_over());

    lose_run(game, {});
    REQUIRE(game.screen() == Screen::GameOver);
    wait_for_game_over_menu(game);
    choose(game, Action::ChangePilot);
    CHECK(game.screen() == Screen::Pilots);
    CHECK_FALSE(game.has_world());
}

TEST_CASE("quit to title from the game-over menu") {
    Game game = playing();
    lose_run(game, {});
    wait_for_game_over_menu(game);
    choose(game, Action::QuitToTitle);
    CHECK(game.screen() == Screen::Title);
    CHECK_FALSE(game.has_world());
}

TEST_CASE("after game over with fire held, only a fresh press confirms") {
    Game game = playing();
    PlayerInput held;
    held.fire = true;
    lose_run(game, held);
    REQUIRE(game.screen() == Screen::GameOver);
    for (int i = 0; i < static_cast<int>(Game::kGameOverMenuDelay * 120.0f) + 10; ++i) {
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
    for (int i = 0; i < static_cast<int>(Game::kGameOverMenuDelay * 120.0f) + 20; ++i) {  // under the 0.25 s repeat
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
    wait_for_game_over_menu(game);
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
        hit_player(game.world());
        game.tick({});
        const auto r = game.take_rumble();
        CHECK(r.has_value() == on);
        CHECK_FALSE(game.take_rumble());  // taken once
    }
}

TEST_CASE("a rumble asked for while rumble is off is dropped, not saved for later") {
    Game game({.seed = 2, .start_hull = Hull::Lance, .settings = {.fullscreen = false, .rumble = false}});
    game.world().set_spawning(false);
    for (int i = 0; i < 400; ++i) {
        game.tick({});
    }
    hit_player(game.world());
    game.tick({});
    CHECK_FALSE(game.take_rumble());
    // Turn rumble on from the pause menu: nothing stale comes out.
    game.tick(escape());
    game.tick({});
    choose(game, Action::OpenOptions);
    game.tick(down());
    game.tick({});
    tap_fire(game);
    REQUIRE(game.settings().rumble);
    CHECK_FALSE(game.take_rumble());
}

TEST_CASE("the strongest rumble of a tick wins, and bombs rumble too") {
    World w(Hull::Lance, 4);
    w.set_spawning(false);
    for (int i = 0; i < 400; ++i) {
        w.tick({});
    }
    (void)w.take_rumble();
    w.player().take_hit(w.player().hp() - 1);  // one hull point left: the next hit kills
    for (int i = 0; i < 400; ++i) {
        w.tick({});
    }
    (void)w.take_rumble();
    hit_player(w);
    w.tick({});
    const auto death = w.take_rumble();
    REQUIRE(death);
    CHECK(death->low == 1.0f);  // the death, not the hit that caused it

    // A weaker rumble after a stronger one, before the platform takes them: the stronger stays.
    World s(Hull::Aegis, 4);
    s.set_spawning(false);
    for (int i = 0; i < 400; ++i) {
        s.tick({});
    }
    hit_player(s);  // a hull hit
    s.tick({});
    for (int i = 0; i < 400; ++i) {
        s.tick({});  // its invulnerability wears off
    }
    s.loadout().shield_hits = 1;
    hit_player(s);  // a shield hit: a lighter rumble
    s.tick({});
    const auto kept = s.take_rumble();
    REQUIRE(kept);
    CHECK(kept->low == 0.45f);

    World b(Hull::Lance, 4);
    b.set_spawning(false);
    PlayerInput bomb;
    bomb.bomb_pressed = true;
    b.tick(bomb);
    const auto r = b.take_rumble();
    REQUIRE(r);
    CHECK(r->low > 0.5f);
}

TEST_CASE("the options have a line for the graphics only where it is asked for") {
    for (const bool graphics : {false, true}) {
        Game game({.seed = 1, .graphics = graphics});
        choose(game, Action::OpenOptions);
        REQUIRE(game.screen() == Screen::Options);
        CHECK((std::ranges::find(game.menu(), Action::Graphics) != game.menu().end()) == graphics);
        if (graphics) {
            CHECK(game.settings().graphics == Settings::Graphics::High);
            choose(game, Action::Graphics);
            CHECK(game.settings().graphics == Settings::Graphics::Low);  // round again from the top
            choose(game, Action::Graphics);
            CHECK(game.settings().graphics == Settings::Graphics::Medium);
        }
    }
}

// ---------------------------------------------------------------- settings file

TEST_CASE("settings round-trip and survive junk") {
    const Settings s{.fullscreen = true, .rumble = false, .sound = 30, .music = 60, .graphics = Settings::Graphics::Medium};
    CHECK(parse_settings(format_settings(s)) == s);
    CHECK(parse_settings("") == Settings{});
    const Settings odd = parse_settings("# comment\nnonsense\nvolume=7\n fullscreen = on \r\nrumble=maybe\n");
    CHECK(odd.fullscreen);
    CHECK(odd.rumble);  // unreadable value keeps the default
    CHECK(parse_settings("sound=0").sound == 0);
    CHECK(parse_settings("sound=250").sound == 100);
    CHECK(parse_settings("sound=-5").sound == 0);
    CHECK(parse_settings("sound=loud").sound == Settings{}.sound);
    CHECK(parse_settings("music=101").music == 100);
    CHECK(parse_settings("sound=20").music == Settings{}.music);  // a file from before there was any
    CHECK(parse_settings("graphics=LOW").graphics == Settings::Graphics::Low);
    CHECK(parse_settings("graphics=low\ngraphics=best").graphics == Settings::Graphics::Low);

    CHECK_FALSE(parse_settings("rumble=false").rumble);
    CHECK_FALSE(parse_settings("rumble=OFF").rumble);
    CHECK(parse_settings("Fullscreen=TRUE").fullscreen);
    CHECK(parse_settings("fullscreen=").fullscreen == Settings{}.fullscreen);  // empty: default
    CHECK(parse_settings("fullscreen=1\nfullscreen=0\n").fullscreen == false);  // the last one wins
    CHECK(parse_settings("fullscreen=1  # set by hand\n").fullscreen);           // trailing comment
    CHECK(parse_settings("\xEF\xBB\xBF" "fullscreen=1\n").fullscreen);            // BOM from a Windows editor
}
