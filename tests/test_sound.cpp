// What the run and the menus ask to be heard, and that there is a file for each of it.

#include <algorithm>
#include <filesystem>
#include <format>
#include <optional>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/utf8_path.hpp"
#include "game/demo_pilot.hpp"
#include "game/effects.hpp"
#include "game/game.hpp"
#include "game/mission.hpp"
#include "game/sound.hpp"
#include "game/world.hpp"
#include "test_paths.hpp"

using namespace shooter;

namespace {

std::optional<SoundCue> find(const std::vector<SoundCue>& cues, Sound s) {
    const auto it = std::ranges::find(cues, s, &SoundCue::sound);
    return it != cues.end() ? std::optional(*it) : std::nullopt;
}

bool heard(const std::vector<SoundCue>& cues, Sound s) {
    const auto cue = find(cues, s);
    return cue && !cue->stop;
}

bool heard(const SoundFrame& frame, Sound s) { return heard(frame.run, s) || heard(frame.menus, s); }

/// Ticks up to `limit` times until `s` is heard, and returns after how many, or -1.
int ticks_until(World& w, Sound s, const PlayerInput& input, int limit) {
    for (int i = 0; i < limit; ++i) {
        w.tick(input);
        if (heard(w.take_sounds(), s)) {
            return i;
        }
    }
    return -1;
}

/// A world with nothing in it but the ship, once its spawn protection has worn off.
World quiet_world(Hull hull = Hull::Lance) {
    World w(hull, 5);
    w.set_spawning(false);
    for (int i = 0; i < 400; ++i) {
        w.tick({});
    }
    (void)w.take_sounds();
    return w;
}

void hit(World& w) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.pos = w.player().position();
    b.radius = 5.0f;
    w.add_bullet(b);
    w.tick({});
}

PlayerInput pressed(bool PlayerInput::* button) {
    PlayerInput in;
    in.*button = true;
    return in;
}

/// One press on a menu, and what it sounds like.
SoundFrame press(Game& game, bool PlayerInput::* button) {
    game.tick(pressed(button));
    game.tick({});
    return game.take_sounds();
}

}  // namespace

TEST_CASE("every sound has its files, and no file is left over") {
    const auto dir = path_from_utf8(test::kSourceDir) / "assets" / "baked" / "sounds";
    std::size_t files = 0;
    for (const SoundSpec& spec : kSoundSpecs) {
        CAPTURE(spec.name);
        CHECK(spec.takes >= 1);
        for (int take = 0; take < spec.takes; ++take) {
            CHECK(std::filesystem::exists(dir / std::format("{}_{}.wav", spec.name, take)));
            ++files;
        }
    }
    const auto all = std::filesystem::directory_iterator(dir);
    CHECK(static_cast<std::size_t>(std::distance(std::filesystem::begin(all), std::filesystem::end(all))) == files);
}

TEST_CASE("the queue keeps each sound once, the loudest asked for") {
    SoundQueue q;
    q.add({.sound = Sound::Hit, .gain = 0.5f});
    q.add({.sound = Sound::Hit, .gain = 0.9f});
    q.add({.sound = Sound::Hit, .gain = 0.7f});
    q.add({.sound = Sound::Laser});
    auto cues = q.take();
    REQUIRE(cues.size() == 2);
    CHECK(find(cues, Sound::Hit)->gain == 0.9f);
    CHECK(q.take().empty());

    q.add({.sound = Sound::Charge});
    q.add({.sound = Sound::Charge, .stop = true});
    cues = q.take();
    REQUIRE(cues.size() == 1);
    CHECK(cues[0].stop);  // let go before anyone heard it
    q.add({.sound = Sound::Charge, .stop = true});
    q.add({.sound = Sound::Charge, .gain = 0.1f});
    cues = q.take();
    REQUIRE(cues.size() == 2);  // the one that plays is cut before the new one starts
    CHECK(cues[0].stop);
    CHECK_FALSE(cues[1].stop);
}

TEST_CASE("a bigger explosion sounds bigger, and from where it is") {
    const auto blast = [](float x, float size, Blast kind) {
        Effects fx;
        fx.explode({x, 100.0f}, size, kind);
        const auto cues = fx.sounds().take();
        REQUIRE(cues.size() == 1);
        return cues[0];
    };
    const SoundCue small = blast(0.0f, 30.0f, Blast::Wreck);
    const SoundCue medium = blast(World::kWidth, 60.0f, Blast::Wreck);
    CHECK(small.sound == Sound::SmallBlast);
    CHECK(medium.sound == Sound::SmallBlast);
    CHECK(small.gain < medium.gain);
    CHECK(small.pitch > medium.pitch);
    CHECK(small.pan == -1.0f);
    CHECK(medium.pan == 1.0f);
    CHECK(blast(300.0f, 90.0f, Blast::Fire).sound == Sound::LargeBlast);
    CHECK(blast(300.0f, 220.0f, Blast::Wreck).sound == Sound::HugeBlast);
    CHECK(blast(300.0f, 120.0f, Blast::Refuel).sound == Sound::Refuel);
    const SoundCue bomb = blast(0.0f, 1800.0f, Blast::Bomb);
    CHECK(bomb.sound == Sound::Bomb);
    CHECK(bomb.pan == 0.0f);
}

TEST_CASE("each hull has a gun of its own") {
    CHECK(gun_sound(primary_weapon(Hull::Lance).kind) == Sound::Laser);
    CHECK(gun_sound(primary_weapon(Hull::Aegis).kind) == Sound::Flak);
    CHECK(gun_sound(primary_weapon(Hull::Wisp).kind) == Sound::Bolt);
    World w = quiet_world(Hull::Aegis);
    w.tick(pressed(&PlayerInput::fire));
    CHECK(heard(w.take_sounds(), Sound::Flak));
    w.tick({});
    CHECK_FALSE(heard(w.take_sounds(), Sound::Flak));
}

TEST_CASE("the shield, the hull and the last ship each sound different when hit") {
    World w = quiet_world();
    w.loadout().shield_hits = 1;
    hit(w);
    auto cues = w.take_sounds();
    CHECK(heard(cues, Sound::Shield));
    CHECK_FALSE(heard(cues, Sound::HullHit));
    CHECK(ticks_until(w, Sound::HullHit, {}, 5) == -1);

    for (int i = 0; i < 400; ++i) {
        w.tick({});
    }
    hit(w);
    CHECK(heard(w.take_sounds(), Sound::HullHit));

    bool lost = false;
    for (int guard = 0; guard < 60 && !w.game_over(); ++guard) {
        for (int i = 0; i < 400; ++i) {
            w.tick({});
        }
        hit(w);
        lost = heard(w.take_sounds(), Sound::Lost);
        CHECK(lost == w.game_over());
    }
    CHECK(lost);
}

TEST_CASE("the Rail Lance is heard to charge, and to be let go") {
    World w = quiet_world();
    w.loadout().special_charge = 1.0f;
    const PlayerInput hold = pressed(&PlayerInput::special);
    w.tick(hold);
    auto cues = w.take_sounds();
    CHECK(heard(cues, Sound::Charge));
    CHECK(find(cues, Sound::Charge)->pitch == Catch::Approx(1.0f));
    w.tick(hold);
    CHECK_FALSE(find(w.take_sounds(), Sound::Charge));  // once
    w.tick({});
    cues = w.take_sounds();
    REQUIRE(find(cues, Sound::Charge));
    CHECK(find(cues, Sound::Charge)->stop);
    CHECK_FALSE(heard(cues, Sound::Beam));

    CHECK(ticks_until(w, Sound::Beam, hold, 200) == -1);
    w.tick({});
    cues = w.take_sounds();
    CHECK(heard(cues, Sound::Beam));
    CHECK(find(cues, Sound::Charge)->stop);
}

TEST_CASE("specials and bombs are heard as they go off, and the meter as it fills") {
    World bulwark = quiet_world(Hull::Aegis);
    bulwark.loadout().special_charge = 1.0f;
    bulwark.tick(pressed(&PlayerInput::special_pressed));
    CHECK(heard(bulwark.take_sounds(), Sound::Dome));

    World drift = quiet_world(Hull::Wisp);
    drift.loadout().special_charge = 1.0f;
    drift.tick(pressed(&PlayerInput::special_pressed));
    CHECK(heard(drift.take_sounds(), Sound::Dash));

    World w = quiet_world();
    w.tick(pressed(&PlayerInput::bomb_pressed));
    CHECK(heard(w.take_sounds(), Sound::Bomb));
    w.loadout().bombs = 0;
    w.tick({});
    w.tick(pressed(&PlayerInput::bomb_pressed));
    CHECK_FALSE(heard(w.take_sounds(), Sound::Bomb));

    w.loadout().special_charge = 0.999f;
    w.spawn_enemy(EnemyKind::Tank, w.player().position() - Vec2{0.0f, 200.0f});
    CHECK(ticks_until(w, Sound::Ready, pressed(&PlayerInput::fire), 240) >= 0);
    CHECK(ticks_until(w, Sound::Ready, pressed(&PlayerInput::fire), 60) == -1);
}

TEST_CASE("a lancer is heard to aim, and falls silent if it is shot down first") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Lancer, {300.0f, 200.0f});
    REQUIRE(ticks_until(w, Sound::LancerAim, {}, 1000) >= 0);
    w.enemies().clear();
    w.tick({});
    const auto cue = find(w.take_sounds(), Sound::LancerAim);
    REQUIRE(cue);
    CHECK(cue->stop);

    w.spawn_enemy(EnemyKind::Lancer, {300.0f, 200.0f});
    REQUIRE(ticks_until(w, Sound::LancerAim, {}, 1000) >= 0);
    CHECK(ticks_until(w, Sound::LancerBeam, {}, 200) >= 90);
}

TEST_CASE("a boss is announced, and so is who comes in from a side") {
    World boss(Hull::Lance, 3, kBossEvery);
    boss.tick({});
    CHECK(heard(boss.take_sounds(), Sound::Warning));

    World w(Hull::Lance, 9, 14);
    int announced = 0;
    for (int i = 0; i < 7200; ++i) {
        w.tick(demo_input(w, DemoAim::Free));
        const auto cues = w.take_sounds();
        const auto e = std::ranges::find_if(w.enemies(), [](const Enemy& x) { return x.inbound && x.age <= 0.0f; });
        if (e != w.enemies().end()) {
            ++announced;
            CHECK(heard(cues, Sound::Alert));
        }
    }
    CHECK(announced > 0);
}

TEST_CASE("nobody listening changes nothing in the run") {
    World a(Hull::Lance, 11);
    World b(Hull::Lance, 11);
    for (int i = 0; i < 6000; ++i) {
        const PlayerInput in = demo_input(a, DemoAim::Free);
        a.tick(in);
        b.tick(in);
        for (const SoundCue& cue : a.take_sounds()) {
            CHECK(cue.pan >= -1.5f);
            CHECK(cue.pan <= 1.5f);
        }
    }
    CHECK(a.score() == b.score());
    CHECK(a.player().position() == b.player().position());
    CHECK(b.take_sounds().size() <= kSounds);
}

// ---------------------------------------------------------------- menus

TEST_CASE("the menus answer each press with a sound") {
    Game game({.seed = 2});
    game.tick({});
    CHECK(game.take_sounds().menus.empty());
    CHECK(heard(press(game, &PlayerInput::down_pressed), Sound::MenuMove));
    CHECK(heard(press(game, &PlayerInput::fire_pressed), Sound::MenuSelect));
    REQUIRE(game.screen() == Game::Screen::Options);
    CHECK(heard(press(game, &PlayerInput::fire_pressed), Sound::MenuSelect));  // a setting
    CHECK(heard(press(game, &PlayerInput::back_pressed), Sound::MenuBack));
    CHECK(press(game, &PlayerInput::left_pressed).menus.empty());  // nothing there
}

TEST_CASE("a press that is refused sounds like it") {
    Game::Options options{.seed = 2};
    options.roster.locked[0] = true;
    Game game(options);
    press(game, &PlayerInput::fire_pressed);
    REQUIRE(game.screen() == Game::Screen::Pilots);
    const auto cues = press(game, &PlayerInput::fire_pressed);
    CHECK(heard(cues, Sound::MenuRefused));
    CHECK_FALSE(heard(cues, Sound::MenuSelect));
}

TEST_CASE("a charge is let go after a pause, and a new one is heard at once") {
    Game game({.seed = 2, .start_hull = Hull::Lance});
    game.world().set_spawning(false);
    for (int i = 0; i < 60; ++i) {
        game.tick({});
    }
    (void)game.take_sounds();
    game.world().loadout().special_charge = 1.0f;
    PlayerInput hold = pressed(&PlayerInput::special);
    game.tick(hold);
    CHECK(heard(game.take_sounds(), Sound::Charge));
    hold.pause_pressed = true;
    game.tick(hold);
    REQUIRE(game.screen() == Game::Screen::Paused);
    CHECK(heard(game.take_sounds(), Sound::MenuSelect));
    game.tick(pressed(&PlayerInput::pause_pressed));
    REQUIRE(game.screen() == Game::Screen::Playing);
    PlayerInput again = pressed(&PlayerInput::special);
    again.special_pressed = true;
    game.tick(again);
    const auto cues = game.take_sounds().run;
    const auto first = std::ranges::find(cues, Sound::Charge, &SoundCue::sound);
    REQUIRE(first != cues.end());
    CHECK(first->stop);
    REQUIRE(first + 1 != cues.end());
    CHECK((first + 1)->sound == Sound::Charge);
    CHECK_FALSE((first + 1)->stop);
}

TEST_CASE("a charge ends with a mission that is lost while the ship still flies") {
    World w(Hull::Lance, 5);
    const auto spec = std::ranges::find(missions(), MissionKind::Race, &MissionSpec::kind);
    REQUIRE(spec != missions().end());
    w.begin_mission(*spec);
    for (int i = 0; i < 1200; ++i) {
        w.tick({});
    }
    w.loadout().special_charge = 1.0f;
    const PlayerInput hold = pressed(&PlayerInput::special);
    w.tick(hold);
    CHECK(heard(w.take_sounds(), Sound::Charge));
    w.mission()->clock = 0.001f;
    bool lost = false;
    for (int i = 0; i < 10 && !lost; ++i) {
        w.tick(hold);
        const auto cues = w.take_sounds();
        lost = heard(cues, Sound::Lost);
        if (lost) {
            REQUIRE(find(cues, Sound::Charge));
            CHECK(find(cues, Sound::Charge)->stop);
        }
    }
    CHECK(lost);
}

TEST_CASE("the game tells a run that waits from one that flies or is over") {
    Game game({.seed = 2, .start_hull = Hull::Lance});
    const auto is = [&](std::uint64_t flight, bool waits) {
        const SoundFrame frame = game.take_sounds();
        CHECK(frame.flight == flight);
        CHECK(frame.waits == waits);
    };
    game.tick({});
    is(1, false);
    REQUIRE(game.pause());
    is(1, true);
    game.tick({});
    press(game, &PlayerInput::down_pressed);
    press(game, &PlayerInput::down_pressed);
    press(game, &PlayerInput::fire_pressed);
    REQUIRE(game.screen() == Game::Screen::Options);
    is(1, true);
    press(game, &PlayerInput::back_pressed);
    press(game, &PlayerInput::up_pressed);
    press(game, &PlayerInput::fire_pressed);  // restart
    REQUIRE(game.screen() == Game::Screen::Playing);
    is(2, false);

    REQUIRE(game.pause());
    game.tick({});
    press(game, &PlayerInput::up_pressed);
    press(game, &PlayerInput::fire_pressed);  // quit to the title
    REQUIRE(game.screen() == Game::Screen::Title);
    is(0, false);
}
