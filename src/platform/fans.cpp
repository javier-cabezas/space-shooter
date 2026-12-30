// Draws Kane's fan club: his portraits going by, the confetti, the photographs, and what the two presidents
// are up to.

#include <array>
#include <cmath>
#include <numbers>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr float kFace = 240.0f;  // the portraits are this large

/// Four corners of a card `w` by `h`, turned clockwise.
std::array<Vec2, 4> corners(Vec2 at, float w, float h, float angle) {
    std::array<Vec2, 4> out{Vec2{-w, -h}, Vec2{w, -h}, Vec2{w, h}, Vec2{-w, h}};
    for (Vec2& c : out) {
        c = at + rotated(c * 0.5f, angle);
    }
    return out;
}

}  // namespace

void Renderer::fill_card(Vec2 at, float w, float h, float angle, SDL_FColor color) {
    const auto c = corners(at, w, h, angle);
    std::array<SDL_Vertex, 4> v{};
    for (std::size_t i = 0; i < 4; ++i) {
        v[i] = {{c[i].x, c[i].y}, color, {}};
    }
    constexpr std::array<int, 6> kIndex{0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(sdl_, nullptr, v.data(), 4, kIndex.data(), 6);
}

void Renderer::draw_club_ground(const MissionState& m) {
    // Portraits by the dozen, far enough behind that nobody takes them for something to shoot at.
    constexpr float kEvery = 330.0f;
    constexpr float kSpeed = 34.0f;
    constexpr float kScale = 0.86f;
    const float down = m.applause.age * kSpeed + 160.0f;
    const int newest = static_cast<int>(std::floor(down / kEvery));
    for (int i = newest; i > newest - 5 && i >= 0; --i) {
        const float y = down - static_cast<float>(i) * kEvery - 110.0f;
        const float x = i % 2 == 0 ? 92.0f : World::kWidth - 92.0f;
        const float turn = (i % 3 == 0 ? -5.0f : (i % 3 == 1 ? 4.0f : 1.5f)) + 1.2f * std::sin(m.applause.age * 0.6f + static_cast<float>(i));
        const Vec2 at{x, y};
        draw_model("fan_frame", at, turn, {.scale = kScale, .tint = {0.62f, 0.58f, 0.62f}});
        draw_sprite("face_kane", at, 90.0f * kScale / kFace, turn, 0.85f);
        fill_card(at, 140.0f * kScale, 172.0f * kScale, turn * kDegToRad, {0.05f, 0.02f, 0.07f, 0.52f});
    }
}

void Renderer::draw_confetti(const Applause& a) {
    if (a.house <= 0.0f) {
        return;
    }
    // Thrown up from both sides as the house comes down, and fluttering after that.
    const float age = Applause::kHouseSeconds - a.house;
    const float fade = std::min(a.house / 0.8f, 1.0f);
    static constexpr std::array<SDL_FColor, 5> kPaper{SDL_FColor{1.0f, 0.82f, 0.3f, 1.0f}, SDL_FColor{0.95f, 0.3f, 0.45f, 1.0f}, SDL_FColor{0.4f, 0.75f, 1.0f, 1.0f},
                                                     SDL_FColor{0.95f, 0.92f, 0.85f, 1.0f}, SDL_FColor{0.5f, 0.9f, 0.55f, 1.0f}};
    for (int i = 0; i < 64; ++i) {
        const float n = static_cast<float>(i);
        const float late = 0.5f * wrap(n * 0.754878f, 1.0f);
        const float t = age - late;
        if (t <= 0.0f) {
            continue;
        }
        const float side = i % 2 == 0 ? 1.0f : -1.0f;
        const float out = 60.0f + 330.0f * wrap(n * 0.618034f, 1.0f);
        const float slow = 1.0f - std::exp(-2.2f * t);  // the air stops it
        const Vec2 at{(side > 0.0f ? -6.0f : World::kWidth + 6.0f) + side * out * slow + 9.0f * std::sin(t * 4.0f + n),
                      820.0f - (380.0f + 330.0f * wrap(n * 0.569840f, 1.0f)) * slow + 62.0f * t};
        const float flutter = std::abs(std::sin(t * (5.0f + 3.0f * wrap(n * 0.37f, 1.0f)) + n));
        SDL_FColor c = kPaper[static_cast<std::size_t>(i) % kPaper.size()];
        c.a = 0.75f * fade;
        fill_card(at, 7.0f, 1.0f + 10.0f * flutter, t * 2.0f + n, c);
    }
}

void Renderer::draw_photos(const MissionState& m, bool stuck) {
    for (const Photo& p : m.photos) {
        if ((p.stuck > 0.0f) != stuck) {
            continue;
        }
        const float angle = p.turn * kDegToRad;
        const float grow = std::min(0.4f + p.age * 3.0f, 1.0f);
        const float w = 50.0f * grow;
        const float h = 58.0f * grow;
        const auto on = [&](float x, float y) { return p.pos + rotated(Vec2{x, y} * grow, angle); };
        fill_card(p.pos + Vec2{3.0f, 4.0f}, w, h, angle, {0.0f, 0.0f, 0.0f, 0.4f});
        fill_card(p.pos, w, h, angle, {0.96f, 0.94f, 0.88f, 1.0f});
        fill_card(on(0.0f, -5.0f), 42.0f * grow, 40.0f * grow, angle, {0.32f, 0.06f, 0.1f, 1.0f});
        draw_sprite("face_kane", on(0.0f, -5.0f), 40.0f * grow / kFace, p.turn);
        // Signed, in ink, with a flourish.
        const std::array<Vec2, 8> ink{on(-18.0f, 20.0f), on(-13.0f, 16.0f), on(-12.0f, 25.0f), on(-6.0f, 17.0f),
                                      on(-1.0f, 23.0f), on(5.0f, 18.0f), on(9.0f, 23.0f), on(20.0f, 17.0f)};
        for (std::size_t i = 1; i < ink.size(); ++i) {
            thick_line(ink[i - 1], ink[i], 1.8f, {0.12f, 0.16f, 0.55f, 1.0f});
        }
        // Holes, the more the less is left of it.
        static constexpr std::array<Vec2, 6> kHoles{Vec2{12.0f, -17.0f}, Vec2{-14.0f, 4.0f}, Vec2{4.0f, 9.0f}, Vec2{-8.0f, -18.0f}, Vec2{16.0f, 2.0f}, Vec2{-1.0f, -6.0f}};
        const int holes = static_cast<int>((1.0f - p.hp / p.max_hp) * static_cast<float>(kHoles.size() + 1));
        for (int i = 0; i < std::min(holes, static_cast<int>(kHoles.size())); ++i) {
            const Vec2 at = on(kHoles[static_cast<std::size_t>(i)].x, kHoles[static_cast<std::size_t>(i)].y);
            fill_circle(at, 5.6f, {0.35f, 0.16f, 0.05f, 1.0f});
            fill_circle(at, 3.8f, {0.02f, 0.02f, 0.04f, 1.0f});
        }
        if (p.flash > 0.0f) {
            fill_card(p.pos, w, h, angle, {1.0f, 1.0f, 1.0f, 0.25f});
        }
    }
}

void Renderer::draw_fan_flash(const Enemy& e) {
    // The camera, on the side away from the foam hand, just before the picture comes.
    constexpr float kSeconds = 0.22f;
    if (e.fleeing || e.fire_timer <= 0.0f || e.fire_timer > kSeconds) {
        return;
    }
    const float k = e.fire_timer / kSeconds;
    const Vec2 at = e.pos + rotated({15.5f, -9.0f}, e.facing);
    draw_tinted("fx_glow", at, 1.5f + 2.5f * k, {1.0f, 1.0f, 1.0f}, 0.4f + 0.6f * k);
}

void Renderer::draw_presidents(const World& world, float time_seconds) {
    for (const Enemy& e : world.enemies()) {
        if (e.kind != EnemyKind::President || e.dead) {
            continue;
        }
        if (e.quarrel == Enemy::Quarrel::None) {
            continue;
        }
        for (const Enemy& other : world.enemies()) {
            if (other.kind != EnemyKind::President || other.dead || other.phase == e.phase) {
                continue;
            }
            // What is about to be shot along, in dashes that run towards whoever it is meant for.
            const bool firing = e.quarrel == Enemy::Quarrel::Firing;
            const Vec2 way = other.pos - e.pos;
            const float length = way.length();
            const Vec2 along = way * (1.0f / std::max(length, 1.0f));
            for (float s = 34.0f + wrap(time_seconds * 160.0f, 26.0f); s < length - 30.0f; s += 26.0f) {
                thick_line(e.pos + along * s, e.pos + along * std::min(s + 13.0f, length - 28.0f), 3.5f, {1.0f, 0.4f, 0.2f, firing ? 0.35f : 0.85f});
            }
        }
    }
}

void Renderer::draw_president_names(const World& world) {
    const UiScale scale(sdl_);
    for (const Enemy& e : world.enemies()) {
        if (e.kind != EnemyKind::President || e.dead || e.pos.y < 0.0f) {
            continue;
        }
        constexpr float kPixel = 1.3f;
        const bool red = e.phase < 0.0f;
        const std::string_view name = red ? "PRESIDENT" : "ALSO PRESIDENT";
        const float wide = (static_cast<float>(name.size()) * 6.0f - 1.0f) * kPixel;
        const float x = std::clamp(e.pos.x / kUiScale - wide * 0.5f, 4.0f, kUiWidth - wide - 4.0f);
        draw_text(name, {x, (e.pos.y - 66.0f) / kUiScale}, kPixel, red ? SDL_Color{255, 150, 140, 235} : SDL_Color{150, 190, 255, 235});
    }
}

void Renderer::draw_encore(const Applause& a) {
    const float age = Applause::kHouseSeconds - a.house;
    if (a.house <= 0.0f || age > 1.3f) {
        return;
    }
    const float alpha = std::clamp(std::min(age / 0.12f, (1.3f - age) / 0.4f), 0.0f, 1.0f);
    const float pixel = 4.2f + 1.6f * std::exp(-9.0f * age);
    draw_text_centered("ENCORE!", kUiHeight * 0.30f - 3.5f * pixel, pixel, {255, 214, 100, to_byte(alpha)});
}

}  // namespace shooter
