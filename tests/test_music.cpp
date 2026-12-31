// Which music goes with what, how one piece gets to the next, and that there is a file for each.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "audio/mixer.hpp"
#include "audio/music.hpp"
#include "audio/vorbis.hpp"
#include "core/utf8_path.hpp"
#include "game/game.hpp"
#include "game/world.hpp"
#include "test_paths.hpp"

using namespace shooter;

namespace {

constexpr double kSecond = MusicPlayer::kRate;

std::uint64_t frames(Music m, double beats) {
    return static_cast<std::uint64_t>(std::llround(beats * 60.0 / music_spec(m).bpm * kSecond));
}

/// Says on the left which piece it is, and on the right how far into it.
class Marks : public MusicStream {
public:
    Marks(Music music, std::uint64_t length) : level_(0.1f * static_cast<float>(static_cast<int>(music) + 1)), length_(length) {}
    [[nodiscard]] std::uint64_t length() const override { return length_; }
    void seek(std::uint64_t frame) override { at_ = frame; }
    std::size_t read(std::span<float> out) override {
        std::size_t i = 0;
        for (; i < out.size() / 2 && at_ < length_; ++i, ++at_) {
            out[i * 2] = level_;
            out[i * 2 + 1] = static_cast<float>(static_cast<double>(at_) / kSecond / 1000.0);
        }
        return i;
    }

private:
    float level_;
    std::uint64_t length_;
    std::uint64_t at_ = 0;
};

/// A player with marks for every piece: four bars of lead-in for what goes round, and two seconds of echo for the rest.
MusicPlayer player() {
    MusicPlayer p;
    for (const MusicSpec& spec : kMusicSpecs) {
        const std::uint64_t more = spec.loops ? frames(spec.music, 16.0) : static_cast<std::uint64_t>(2.0 * kSecond);
        const std::uint64_t length = frames(spec.music, spec.beats) + more;
        p.add(spec.music, [m = spec.music, length] { return std::make_unique<Marks>(m, length); });
    }
    p.set_volume(0.8f);
    return p;
}

std::vector<float> run(MusicPlayer& p, double seconds) {
    std::vector<float> all(static_cast<std::size_t>(seconds * kSecond) * 2);
    for (std::size_t at = 0; at < all.size(); at += 512) {
        p.render(std::span(all).subspan(at, std::min<std::size_t>(512, all.size() - at)));
    }
    return all;
}

/// As the game asks: once a frame.
void ask(MusicPlayer& p, Music m, std::uint64_t flight, double seconds, bool behind = false) {
    for (int i = 0; i < static_cast<int>(seconds * 60.0); ++i) {
        p.play(m, flight, behind);
        run(p, 1.0 / 60.0);
    }
}

/// What is heard at the end of a stretch: the piece's level, and the seconds into it.
float heard(const std::vector<float>& out) { return out[out.size() - 2] * 2.0f * 10.0f; }
double into(const std::vector<float>& out) { return static_cast<double>(out.back()) * 2.0 * 1000.0; }
float level(Music m) { return static_cast<float>(static_cast<int>(m) + 1); }

std::shared_ptr<const std::vector<std::uint8_t>> read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::make_shared<const std::vector<std::uint8_t>>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

}  // namespace

TEST_CASE("every piece of music has its file, as long as it should be, and no file is left over") {
    const auto dir = path_from_utf8(test::kSourceDir) / "assets" / "baked" / "music";
    for (const MusicSpec& spec : kMusicSpecs) {
        CAPTURE(spec.name);
        const auto stream = open_vorbis(read(dir / std::format("{}.ogg", spec.name)));
        REQUIRE(stream);
        const std::uint64_t length = frames(spec.music, spec.beats);
        if (!spec.loops) {
            CHECK(stream->length() > length);
            continue;
        }
        // Four bars more, and they are the same four that it goes back to.
        const std::uint64_t lead_in = frames(spec.music, 16.0);
        CHECK(stream->length() == length + lead_in);
        std::vector<float> end(8192);
        std::vector<float> start(8192);
        const std::uint64_t at = lead_in - 6000;
        stream->seek(length + at);
        REQUIRE(stream->read(end) == 4096);
        stream->seek(at);
        REQUIRE(stream->read(start) == 4096);
        double same = 0.0;
        double apart = 0.0;
        for (std::size_t i = 0; i < start.size(); ++i) {
            same += static_cast<double>(start[i] * start[i]);
            apart += static_cast<double>((start[i] - end[i]) * (start[i] - end[i]));
        }
        CHECK(same > 0.0);
        CHECK(apart < 0.05 * same);
    }
    const auto all = std::filesystem::directory_iterator(dir);
    CHECK(static_cast<std::size_t>(std::distance(std::filesystem::begin(all), std::filesystem::end(all))) == kMusicPieces);
}

TEST_CASE("a file is read from the exact frame it is asked for") {
    const auto file = read(path_from_utf8(test::kSourceDir) / "assets" / "baked" / "music" / "boss_warning.ogg");
    const auto stream = open_vorbis(file);
    REQUIRE(stream);
    std::vector<float> all(static_cast<std::size_t>(stream->length()) * 2 + 100);
    REQUIRE(stream->read(all) == stream->length());
    std::vector<float> part(1000);
    for (const std::uint64_t at : {std::uint64_t{0}, std::uint64_t{1}, std::uint64_t{44100}, std::uint64_t{99999}, stream->length() - 500}) {
        CAPTURE(at);
        stream->seek(at);
        REQUIRE(stream->read(part) == 500);
        CHECK(std::equal(part.begin(), part.end(), all.begin() + static_cast<std::ptrdiff_t>(at) * 2,
                         [](float a, float b) { return std::abs(a - b) < 1e-4f; }));
    }
    CHECK_FALSE(open_vorbis(nullptr));
    CHECK_FALSE(open_vorbis(std::make_shared<const std::vector<std::uint8_t>>(1000, std::uint8_t{7})));
}

TEST_CASE("a piece goes round without a gap") {
    MusicPlayer p = player();
    p.play(Music::Hangar, 0, false);
    const double length = 96.0 * 60.0 / 124.0;
    const double lead_in = 16.0 * 60.0 / 124.0;
    run(p, length + lead_in - 0.5);
    const auto out = run(p, 1.0);
    CHECK(std::ranges::all_of(std::vector<std::size_t>{0, 20000, 44000, 44200, 60000, 88000},
                              [&](std::size_t i) { return std::abs(out[i / 2 * 2] * 20.0f - 1.0f) < 0.01f; }));
    CHECK(into(out) == Catch::Approx(lead_in + 0.5).margin(0.02));
    CHECK(p.playing() == Music::Hangar);
}

TEST_CASE("a piece goes round wherever its end falls in a stretch") {
    MusicPlayer p;
    // A lead-in that makes the file end exactly where a stretch of 256 frames does.
    const std::uint64_t length = frames(Music::Hangar, 96.0);
    const std::uint64_t file = (length / 256 + 8) * 256;
    p.add(Music::Hangar, [file] { return std::make_unique<Marks>(Music::Hangar, file); });
    p.play(Music::Hangar, 0, false);
    std::vector<float> out(512);
    for (std::uint64_t at = 0; at < file; at += 256) {
        p.render(out);
    }
    CHECK(p.position() == file);
    p.render(out);
    CHECK(p.playing() == Music::Hangar);
    CHECK(p.position() == file - length + 256);
    CHECK(out[0] > 0.0f);
}

TEST_CASE("the hangar's music gives way to the flight's on a beat") {
    MusicPlayer p = player();
    ask(p, Music::Hangar, 0, 3.1);
    const std::uint64_t left = p.position();
    p.play(Music::Flight, 1, false);
    CHECK(p.playing() == Music::Flight);
    std::uint64_t waited = 0;
    std::vector<float> out(2);
    while (p.position() == 0) {
        p.render(out);
        ++waited;
    }
    const double beats = static_cast<double>(left + waited - 1) / static_cast<double>(frames(Music::Hangar, 1.0));
    CHECK(std::abs(beats - std::round(beats)) < 0.001);
    CHECK(waited <= frames(Music::Hangar, 1.0) + 1);
    CHECK(heard(run(p, 1.0)) == Catch::Approx(level(Music::Flight)).margin(0.01));
}

TEST_CASE("a boss's music starts at once, and the flight's goes on from a phrase after it") {
    MusicPlayer p = player();
    ask(p, Music::Flight, 1, 20.0);
    p.play(Music::BossWarning, 1, false);
    CHECK(into(run(p, 1.0)) == Catch::Approx(1.0).margin(0.02));
    p.play(Music::Boss, 1, false);
    const auto boss = run(p, 1.0);
    CHECK(heard(boss) == Catch::Approx(level(Music::Boss)).margin(0.01));
    CHECK(into(boss) == Catch::Approx(1.0).margin(0.02));
    p.play(Music::None, 1, false);
    CHECK(p.playing() == Music::None);
    run(p, 0.5);
    CHECK(std::ranges::all_of(run(p, 0.5), [](float x) { return x == 0.0f; }));
    p.play(Music::Victory, 1, false);
    run(p, 3.6);
    p.play(Music::Flight, 1, false);
    run(p, 2.0);
    // Left 20 seconds in, in the third phrase of 7.7: on with the fourth, from the fanfare's eighth beat.
    const double phrase = 16.0 * 60.0 / 124.0;
    CHECK(static_cast<double>(p.position()) / kSecond == Catch::Approx(3.0 * phrase + 5.6 - 8.0 * 60.0 / 124.0).margin(0.05));

    p.play(Music::Hangar, 0, false);
    run(p, 1.0);
    p.play(Music::Flight, 2, false);  // another run starts from the top
    run(p, 1.0);
    CHECK(static_cast<double>(p.position()) / kSecond <= 1.0);
}

TEST_CASE("a run started over starts its music over") {
    MusicPlayer p = player();
    ask(p, Music::Flight, 1, 5.0);
    p.play(Music::Flight, 2, false);
    run(p, 1.0);
    CHECK(static_cast<double>(p.position()) / kSecond <= 1.0);
    CHECK(static_cast<double>(p.position()) / kSecond > 0.4);
    ask(p, Music::Flight, 2, 1.0);
    CHECK(static_cast<double>(p.position()) / kSecond > 1.4);  // but only once
}

TEST_CASE("the menus let the music of an ending play out, and a new run doesn't") {
    const double length = 16.0 * 60.0 / 124.0;
    MusicPlayer p = player();
    ask(p, Music::Defeat, 1, 2.0);
    ask(p, Music::Hangar, 0, 2.0);
    CHECK(p.playing() == Music::Hangar);
    CHECK(p.position() == 0);
    CHECK(heard(run(p, 0.1)) == Catch::Approx(level(Music::Defeat)).margin(0.01));
    run(p, length - 4.1 + 0.5);
    CHECK(static_cast<double>(p.position()) / kSecond == Catch::Approx(0.5).margin(0.05));
    run(p, 3.0);
    CHECK(heard(run(p, 0.1)) == Catch::Approx(level(Music::Hangar)).margin(0.01));  // the echo is over too

    ask(p, Music::Defeat, 2, 2.0);
    ask(p, Music::Hangar, 0, 1.0);
    p.play(Music::Flight, 3, false);
    const auto out = run(p, 1.0);
    CHECK(heard(out) == Catch::Approx(level(Music::Flight)).margin(0.01));
    CHECK(into(out) == Catch::Approx(1.0).margin(0.02));
}

TEST_CASE("a run that is left as its boss is announced takes the warning with it") {
    MusicPlayer p = player();
    ask(p, Music::Flight, 1, 1.0);
    ask(p, Music::BossWarning, 1, 1.0);
    p.play(Music::Hangar, 0, false);
    const auto out = run(p, 0.5);
    CHECK(heard(out) == Catch::Approx(level(Music::Hangar)).margin(0.01));
    CHECK(into(out) == Catch::Approx(0.5).margin(0.01));
}

TEST_CASE("what happens in the run doesn't wait for a beat that something else is waiting for") {
    MusicPlayer p = player();
    ask(p, Music::Hangar, 0, 1.05);
    p.play(Music::Flight, 1, false);
    run(p, 0.02);
    REQUIRE(p.position() == 0);
    p.play(Music::Boss, 1, false);
    const auto out = run(p, 0.5);
    CHECK(heard(out) == Catch::Approx(level(Music::Boss)).margin(0.01));
    CHECK(into(out) == Catch::Approx(0.5).margin(0.01));

    // And quiet is quiet, whatever was on its way out.
    ask(p, Music::Victory, 1, 1.0);
    p.play(Music::Flight, 1, false);
    run(p, 0.02);
    p.play(Music::None, 1, false);
    run(p, 0.4);
    CHECK(std::ranges::all_of(run(p, 0.5), [](float x) { return x == 0.0f; }));
}

TEST_CASE("after a piece that is over the next one starts at once") {
    MusicPlayer p = player();
    ask(p, Music::Victory, 1, 9.0);
    CHECK(p.playing() == Music::None);
    p.play(Music::Flight, 1, false);
    CHECK(into(run(p, 0.5)) == Catch::Approx(0.5).margin(0.01));
}

TEST_CASE("only the run's music is dulled behind a menu") {
    // At 5.5 kHz, far above where the low-pass cuts.
    class Whistle : public MusicStream {
    public:
        [[nodiscard]] std::uint64_t length() const override { return 100'000'000; }
        void seek(std::uint64_t frame) override { at_ = frame; }
        std::size_t read(std::span<float> out) override {
            for (std::size_t i = 0; i < out.size(); i += 2, ++at_) {
                out[i] = out[i + 1] = at_ % 8 < 4 ? 0.2f : -0.2f;
            }
            return out.size() / 2;
        }

    private:
        std::uint64_t at_ = 0;
    };
    const auto loudest = [](Music music, bool waits) {
        Mixer m;
        m.music().add(music, [] { return std::make_unique<Whistle>(); });
        m.play({.flight = 1, .waits = waits, .music = music});
        std::vector<float> out(44100);
        m.render(out);
        m.render(out);
        return *std::ranges::max_element(out);
    };
    const float open = loudest(Music::Flight, false);
    CHECK(loudest(Music::Flight, true) < 0.1f * open);  // a half of it would only be lower
    CHECK(loudest(Music::Hangar, true) == Catch::Approx(open));  // at a trader
}

TEST_CASE("behind a menu the music goes on, lower") {
    MusicPlayer p = player();
    ask(p, Music::Flight, 1, 3.0);
    const float before = heard(run(p, 0.1));
    ask(p, Music::Flight, 1, 1.0, true);
    CHECK(heard(run(p, 0.1)) == Catch::Approx(0.5f * before).margin(0.02));
    ask(p, Music::Flight, 1, 1.0);
    CHECK(heard(run(p, 0.1)) == Catch::Approx(before).margin(0.02));
    CHECK(static_cast<double>(p.position()) / kSecond > 5.0);
}

TEST_CASE("the music has a volume of its own, and gives way to a big moment") {
    Mixer m;
    m.add_take(Sound::Bomb, std::vector<float>(100, 0.0001f));
    m.music().add(Music::Flight, [] { return std::make_unique<Marks>(Music::Flight, 100'000'000); });
    const auto now = [&] {
        std::vector<float> out(8820);
        m.render(out);
        return out[out.size() - 2];
    };
    m.play({.flight = 1, .music = Music::Flight});
    const float full = now();
    CHECK(full > 0.1f);
    m.music().set_volume(0.5f);
    CHECK(now() == Catch::Approx(0.25f * full).margin(0.001));
    m.music().set_volume(1.0f);
    m.set_volume(0.0f);
    CHECK(now() == Catch::Approx(full).margin(0.001));
    m.set_volume(1.0f);
    now();
    m.play({.run = {{.sound = Sound::Bomb}}, .flight = 1, .music = Music::Flight});
    const float dipped = now();
    CHECK(dipped < 0.6f * full);
    CHECK(dipped > 0.3f * full);
    m.music().set_volume(0.0f);
    now();
    CHECK(now() == 0.0f);
}

TEST_CASE("without its files the game is only without its music") {
    MusicPlayer p;
    ask(p, Music::Hangar, 0, 0.1);
    ask(p, Music::Flight, 1, 0.1);
    CHECK(p.playing() == Music::None);
    CHECK(std::ranges::all_of(run(p, 0.1), [](float x) { return x == 0.0f; }));
}

TEST_CASE("a boss has its warning, its music and a fanfare, and then the flight goes on") {
    World w(Hull::Lance, 3);
    CHECK(w.music() == Music::Flight);
    w.start_wave(5);
    REQUIRE(w.wave().phase == World::WavePhase::BossWarning);
    CHECK(w.music() == Music::BossWarning);
    const auto fly = [&](float seconds) {
        for (int i = 0; i < static_cast<int>(seconds / static_cast<float>(World::kTickSeconds)); ++i) {
            w.player().make_invulnerable(1.0f);
            w.tick({});
        }
    };
    fly(World::kBossWarningSeconds + 0.1f);
    REQUIRE(w.boss());
    CHECK(w.music() == Music::Boss);
    // Beaten: its explosion has a moment to itself.
    for (int i = 0; i < 6000 && w.boss(); ++i) {
        w.player().make_invulnerable(1.0f);
        w.boss()->hp = std::min(w.boss()->hp, 1.0f);
        PlayerInput in;
        in.bomb = in.bomb_pressed = i % 60 == 0;
        w.loadout().bombs = 2;
        w.tick(in);
    }
    REQUIRE_FALSE(w.boss());
    CHECK(w.music() == Music::None);
    fly(World::kJingleSeconds + 0.1f);
    CHECK(w.music() == Music::Victory);
    fly(World::kFanfareSeconds - World::kJingleSeconds);
    CHECK(w.music() == Music::Flight);
}

TEST_CASE("the music follows the screens") {
    Game game({.start_hull = Hull::Lance});
    REQUIRE(game.screen() == Game::Screen::Playing);
    CHECK(game.music() == Music::Flight);
    CHECK(game.take_sounds().music == Music::Flight);
    PlayerInput pause;
    pause.pause_pressed = true;
    game.tick(pause);
    REQUIRE(game.screen() == Game::Screen::Paused);
    CHECK(game.music() == Music::Flight);  // lower, behind the menu
    CHECK(game.take_sounds().waits);
    for (const Game::Action action : {Game::Action::OpenOptions, Game::Action::OpenControls}) {
        while (game.menu()[static_cast<std::size_t>(game.cursor())] != action) {
            PlayerInput down;
            down.down_pressed = true;
            game.tick(down);
        }
        PlayerInput confirm;
        confirm.fire = confirm.fire_pressed = true;
        game.tick(confirm);
        REQUIRE((game.screen() == Game::Screen::Options || game.screen() == Game::Screen::Controls));
        CHECK(game.music() == Music::Flight);
        PlayerInput back;
        back.back_pressed = true;
        game.tick(back);
        REQUIRE(game.screen() == Game::Screen::Paused);
    }

    Game menus({});
    REQUIRE(menus.screen() == Game::Screen::Title);
    CHECK(menus.music() == Music::Hangar);
}

TEST_CASE("a run that is lost has its music, and the menus' after it") {
    Game game({.start_hull = Hull::Lance});
    game.world().set_spawning(false);
    for (int i = 0; i < 12000 && !game.world().game_over(); ++i) {
        Bullet b;
        b.kind = BulletKind::EnemyOrb;
        b.pos = game.world().player().position();
        b.radius = 5.0f;
        game.world().add_bullet(b);
        game.tick({});
    }
    REQUIRE(game.world().game_over());
    CHECK(game.music() == Music::None);
    for (int i = 0; i < 180; ++i) {
        game.tick({});
    }
    CHECK(game.music() == Music::Defeat);
    for (int i = 0; i < 400; ++i) {
        game.tick({});
    }
    REQUIRE(game.screen() == Game::Screen::GameOver);
    CHECK(game.music() == Music::Hangar);
}
