#include <algorithm>
#include <cmath>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "audio/mixer.hpp"

using namespace shooter;

namespace {

constexpr int kRate = Mixer::kRate;

std::vector<float> tone(float level, float seconds) {
    return std::vector<float>(static_cast<std::size_t>(seconds * static_cast<float>(kRate)), level);
}

std::vector<float> run(Mixer& m, float seconds) {
    std::vector<float> out(2 * static_cast<std::size_t>(seconds * static_cast<float>(kRate)));
    m.render(out);
    return out;
}

float peak(const std::vector<float>& out) {
    float top = 0.0f;
    for (const float x : out) {
        top = std::max(top, std::abs(x));
    }
    return top;
}

/// The last frame's left.
float level(const std::vector<float>& out) { return out[out.size() - 2]; }

}  // namespace

TEST_CASE("the mixer is silent until something plays, and again after it") {
    Mixer m;
    m.add_take(Sound::Bomb, tone(0.1f, 0.1f));
    CHECK(peak(run(m, 0.05f)) == 0.0f);
    m.play({.sound = Sound::Beam});  // no such file: nothing happens
    CHECK(m.playing() == 0);
    m.play({.sound = Sound::Bomb});
    CHECK(m.playing() == 1);
    CHECK(peak(run(m, 0.05f)) > 0.05f);
    run(m, 0.1f);
    CHECK(m.playing() == 0);
    CHECK(peak(run(m, 0.05f)) == 0.0f);
}

TEST_CASE("sounds come from their side of the field") {
    Mixer m;
    m.add_take(Sound::Bomb, tone(0.1f, 1.0f));
    const auto sides = [&](float pan) {
        m.stop(Sound::Bomb);
        run(m, 0.1f);
        m.play({.sound = Sound::Bomb, .pan = pan});
        const auto out = run(m, 0.1f);
        return std::pair{out[out.size() - 2], out[out.size() - 1]};
    };
    const auto [left, right] = sides(-1.0f);
    CHECK(left > 2.0f * right);
    CHECK(right > 0.0f);  // never in one ear only
    const auto [l, r] = sides(0.0f);
    CHECK(l == Catch::Approx(r));
    const auto [far_l, far_r] = sides(9.0f);
    CHECK(far_r == Catch::Approx(left));
    CHECK(far_l == Catch::Approx(right));
}

TEST_CASE("pitch makes a sound shorter or longer") {
    Mixer m;
    m.add_take(Sound::Bomb, tone(0.1f, 0.2f));
    m.play({.sound = Sound::Bomb, .pitch = 2.0f});
    run(m, 0.11f);
    CHECK(m.playing() == 0);
    m.play({.sound = Sound::Bomb, .pitch = 0.5f});
    run(m, 0.35f);
    CHECK(m.playing() == 1);
}

TEST_CASE("a sound waits its turn, unless it is louder") {
    Mixer m;
    m.add_take(Sound::Hit, tone(0.1f, 1.0f));
    m.play({.sound = Sound::Hit, .gain = 0.5f});
    m.play({.sound = Sound::Hit, .gain = 0.5f});
    CHECK(m.playing() == 1);
    m.play({.sound = Sound::Hit, .gain = 1.0f});
    CHECK(m.playing() == 2);
    run(m, sound_spec(Sound::Hit).gap + 0.01f);
    m.play({.sound = Sound::Hit, .gain = 0.2f});
    CHECK(m.playing() == 3);
}

TEST_CASE("a take is never heard twice in a row") {
    Mixer m;
    for (const float take : {0.01f, 0.02f, 0.03f}) {
        m.add_take(Sound::SmallBlast, tone(take, 0.05f));
    }
    float last = 0.0f;
    for (int i = 0; i < 50; ++i) {
        m.play({.sound = Sound::SmallBlast});
        const float now = level(run(m, 0.03f));
        CHECK(std::abs(now - last) > 0.005f);
        last = now;
        run(m, 0.05f);
    }
}

TEST_CASE("a sound that is stopped fades instead of clicking") {
    Mixer m;
    m.add_take(Sound::Charge, tone(0.2f, 1.0f));
    m.play({.sound = Sound::Charge});
    const float before = level(run(m, 0.05f));
    m.play({.sound = Sound::Charge, .stop = true});
    const auto out = run(m, 0.05f);
    float last = before;
    for (std::size_t i = 0; i < out.size(); i += 2) {
        CHECK(std::abs(out[i] - last) < 0.01f);
        last = out[i];
    }
    CHECK(m.playing() == 0);
    m.play({.sound = Sound::Charge});  // and it may start again at once
    CHECK(m.playing() == 1);
}

TEST_CASE("the guns give way to a big moment and come back after it") {
    Mixer m;
    m.add_take(Sound::Laser, tone(0.1f, 10.0f));
    m.add_take(Sound::Bomb, tone(0.0001f, 0.01f));
    m.play({.sound = Sound::Laser});
    const float full = level(run(m, 0.1f));
    m.play({.sound = Sound::Bomb});
    const float dipped = level(run(m, 0.05f));
    CHECK(dipped < 0.3f * full);
    const float later = level(run(m, 1.0f));
    CHECK(later > dipped);
    CHECK(later < full);
    CHECK(level(run(m, 1.2f)) == Catch::Approx(full).margin(0.001));
    // A smaller moment in the middle of a bigger one doesn't bring them back early.
    m.add_take(Sound::PowerUp, tone(0.0001f, 0.01f));
    m.play({.sound = Sound::Bomb});
    run(m, 0.05f);
    m.play({.sound = Sound::PowerUp});
    CHECK(level(run(m, 0.5f)) < 0.5f * full);
}

TEST_CASE("the volume goes from off to full, and nothing clips") {
    Mixer m;
    m.add_take(Sound::Bomb, tone(0.1f, 20.0f));
    m.play({.sound = Sound::Bomb});
    const auto at = [&](float volume) {
        m.set_volume(volume);
        return level(run(m, 0.1f));
    };
    CHECK(at(0.0f) == 0.0f);
    CHECK(at(0.5f) > 0.0f);
    CHECK(at(0.5f) < at(0.8f));
    CHECK(at(0.8f) < at(1.0f));

    Mixer loud;
    for (const SoundSpec& spec : kSoundSpecs) {
        loud.add_take(spec.sound, tone(0.9f, 1.0f));
        loud.play({.sound = spec.sound});
    }
    CHECK(loud.playing() == Mixer::kVoices);
    const auto out = run(loud, 0.2f);
    CHECK(peak(out) < 1.0f);
    CHECK(std::ranges::all_of(out, [](float x) { return std::isfinite(x); }));
}

TEST_CASE("with every voice taken a gun is what gives way") {
    Mixer m;
    m.add_take(Sound::Laser, tone(0.001f, 60.0f));
    m.add_take(Sound::Dock, tone(0.1f, 60.0f));
    m.add_take(Sound::Won, tone(0.1f, 60.0f));
    m.play({.sound = Sound::Laser});
    for (std::size_t i = 1; i < Mixer::kVoices; ++i) {
        m.play({.sound = Sound::Dock});
    }
    REQUIRE(m.playing() == Mixer::kVoices);
    m.play({.sound = Sound::Won});
    CHECK(m.playing() == Mixer::kVoices);
    m.play({.sound = Sound::Laser, .gain = 5.0f});  // no gun left to replace, so this one isn't heard
    CHECK(m.playing() == Mixer::kVoices);
}

TEST_CASE("what a run was playing waits with it, and goes on") {
    Mixer m;
    m.add_take(Sound::Warning, tone(0.1f, 1.0f));
    m.add_take(Sound::MenuMove, tone(0.1f, 0.05f));
    m.play({.run = {{.sound = Sound::Warning}}, .flight = 1});
    const float before = level(run(m, 0.5f));
    REQUIRE(before > 0.0f);
    m.play({.flight = 1, .waits = true});
    run(m, 0.02f);
    CHECK(peak(run(m, 3.0f)) == 0.0f);
    CHECK(m.playing() == 1);
    m.play({.menus = {{.sound = Sound::MenuMove}}, .flight = 1, .waits = true});  // the menu is heard over it
    CHECK(peak(run(m, 0.1f)) > 0.0f);
    CHECK(m.playing() == 1);
    m.play({.flight = 1});
    CHECK(level(run(m, 0.1f)) == Catch::Approx(before));
    CHECK(m.playing() == 1);
}

TEST_CASE("what is asked for as the run stops waits from the start") {
    Mixer m;
    m.add_take(Sound::Warning, tone(0.1f, 1.0f));
    m.add_take(Sound::Dock, tone(0.1f, 0.05f));
    m.play({.run = {{.sound = Sound::Warning}}, .flight = 1, .waits = true});
    CHECK(peak(run(m, 0.5f)) == 0.0f);
    m.play({.menus = {{.sound = Sound::Dock}}, .flight = 1, .waits = true});
    CHECK(peak(run(m, 0.1f)) > 0.0f);
    m.play({.flight = 1});
    CHECK(peak(run(m, 0.9f)) > 0.0f);
    CHECK(m.playing() == 1);  // not a tenth of it is missing
}

TEST_CASE("a charge that was let go while the run waited is not heard again") {
    Mixer m;
    m.add_take(Sound::Charge, tone(0.1f, 1.0f));
    m.play({.run = {{.sound = Sound::Charge}}, .flight = 1});
    run(m, 0.1f);
    m.play({.flight = 1, .waits = true});
    run(m, 0.1f);
    m.play({.run = {{.sound = Sound::Charge, .stop = true}}, .flight = 1});
    CHECK(peak(run(m, 0.1f)) == 0.0f);
    CHECK(m.playing() == 0);
}

TEST_CASE("a new run drops what is left of the last one, paused or not") {
    for (const bool paused : {false, true}) {
        CAPTURE(paused);
        Mixer m;
        m.add_take(Sound::Warning, tone(0.1f, 3.0f));
        m.add_take(Sound::MenuSelect, tone(0.0001f, 3.0f));
        m.play({.run = {{.sound = Sound::Warning}}, .flight = 1});
        run(m, 0.1f);
        m.play({.menus = {{.sound = Sound::MenuSelect}}, .flight = paused ? 1u : 0u, .waits = paused});
        run(m, 0.1f);
        CHECK(m.playing() == 2);
        // Announced at once, well within the gap that keeps one run from saying it twice.
        m.play({.run = {{.sound = Sound::Warning}}, .flight = 2});
        run(m, 0.05f);
        CHECK(m.playing() == 2);  // that, and the menu's
        CHECK(level(run(m, 0.05f)) > 0.05f);
        m.play({.run = {{.sound = Sound::Warning}}, .flight = 2});
        CHECK(m.playing() == 2);
        // The next one starts paused already.
        m.play({.run = {{.sound = Sound::Warning}}, .flight = 3, .waits = true});
        run(m, 0.05f);
        CHECK(peak(run(m, 0.05f)) < 0.001f);
        CHECK(m.playing() == 2);
    }
}

TEST_CASE("a run that ends rings out, and one that is left while it waits doesn't") {
    Mixer m;
    m.add_take(Sound::Won, tone(0.1f, 1.0f));
    m.play({.run = {{.sound = Sound::Won}}, .flight = 1});
    run(m, 0.1f);
    m.play({.flight = 0});
    CHECK(level(run(m, 0.1f)) > 0.05f);
    m.play({.run = {{.sound = Sound::Won}}, .flight = 2});
    run(m, 0.1f);
    m.play({.flight = 2, .waits = true});
    run(m, 0.1f);
    m.play({.flight = 0});
    CHECK(peak(run(m, 0.1f)) == 0.0f);
    CHECK(m.playing() == 0);
}

TEST_CASE("nothing starts while the sound is off, not even a blip") {
    Mixer m;
    m.add_take(Sound::MenuSelect, tone(0.1f, 0.5f));
    m.set_volume(0.0f);
    m.play({.sound = Sound::MenuSelect});
    CHECK(m.playing() == 0);
    run(m, 0.1f);
    m.set_volume(1.0f);  // with nothing playing it is loud from the first sample
    m.play({.sound = Sound::MenuSelect});
    const auto out = run(m, 0.1f);
    CHECK(out[0] == Catch::Approx(level(out)));
}
