// Draws the raid on the depot: its racks going by, the sparks of the overdrive, the armour patches, and what the
// two sentries are up to.

#include <array>
#include <cmath>
#include <numbers>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

void Renderer::draw_depot_ground(const MissionState& m) {
    // Racks of shells by the dozen, dark enough that nobody takes them for something to shoot at.
    constexpr float kEvery = 250.0f;
    constexpr float kSpeed = 34.0f;
    constexpr float kScale = 0.86f;
    const float down = m.overdrive.age * kSpeed + 160.0f;
    const int newest = static_cast<int>(std::floor(down / kEvery));
    for (int i = newest; i > newest - 6 && i >= 0; --i) {
        const float y = down - static_cast<float>(i) * kEvery - 110.0f;
        const float x = i % 2 == 0 ? 92.0f : World::kWidth - 92.0f;
        const float turn = (i % 3 == 0 ? -5.0f : (i % 3 == 1 ? 4.0f : 1.5f)) + 1.2f * std::sin(m.overdrive.age * 0.6f + static_cast<float>(i));
        const Vec2 at{x, y};
        draw_model("depot_rack", at, turn, {.scale = kScale, .tint = {0.36f, 0.36f, 0.40f}});
    }
}

void Renderer::draw_embers(const Overdrive& a, Vec2 ship, float facing) {
    if (a.burn <= 0.0f) {
        return;
    }
    // Sparks off the hot barrels, blown back past the ship.
    const float age = a.lit;
    const float fade = std::min(a.burn / 0.8f, 1.0f) * a.sweep;
    for (int i = 0; i < 26; ++i) {
        const float n = static_cast<float>(i);
        const float life = 0.35f + 0.35f * wrap(n * 0.618034f, 1.0f);
        const float t = wrap(age / life + wrap(n * 0.754878f, 1.0f), 1.0f);
        const float side = i % 2 == 0 ? 1.0f : -1.0f;
        const Vec2 local{side * (10.0f + (14.0f + 40.0f * wrap(n * 0.569840f, 1.0f)) * t), -20.0f + 95.0f * t * t + 20.0f * t};
        const Vec2 from = ship + rotated(local, facing);
        const Vec2 to = ship + rotated(local + Vec2{side * 2.0f, 9.0f + 8.0f * t}, facing);
        thick_line(from, to, 2.2f * (1.0f - 0.6f * t), {1.0f, 0.85f - 0.45f * t, 0.45f - 0.35f * t, 0.9f * fade * (1.0f - t)});
    }
}

void Renderer::draw_patches(const MissionState& m, bool stuck) {
    for (const Patch& p : m.patches) {
        if ((p.stuck > 0.0f) != stuck) {
            continue;
        }
        const float angle = p.turn * kDegToRad;
        const float grow = std::min(0.4f + p.age * 3.0f, 1.0f);
        const auto on = [&](float x, float y) { return p.pos + rotated(Vec2{x, y} * grow, angle); };
        draw_model("armour_patch", p.pos, p.turn, {.scale = grow});
        // Holes, the more the less is left of it.
        static constexpr std::array<Vec2, 6> kHoles{Vec2{12.0f, -17.0f}, Vec2{-14.0f, 4.0f}, Vec2{4.0f, 9.0f}, Vec2{-8.0f, -18.0f}, Vec2{16.0f, 2.0f}, Vec2{-1.0f, -6.0f}};
        const int holes = static_cast<int>((1.0f - p.hp / p.max_hp) * static_cast<float>(kHoles.size() + 1));
        for (int i = 0; i < std::min(holes, static_cast<int>(kHoles.size())); ++i) {
            const Vec2 at = on(kHoles[static_cast<std::size_t>(i)].x, kHoles[static_cast<std::size_t>(i)].y);
            fill_circle(at, 5.6f * grow, {0.35f, 0.16f, 0.05f, 1.0f});
            fill_circle(at, 3.8f * grow, {0.02f, 0.02f, 0.04f, 1.0f});
        }
        if (p.flash > 0.0f) {
            draw_model("armour_patch", p.pos, p.turn, {.scale = grow, .alpha = 0.5f, .blend = SDL_BLENDMODE_ADD});
        }
    }
}

void Renderer::draw_riveter_torch(const Enemy& e) {
    // Its torch lights up just before a patch comes.
    constexpr float kSeconds = 0.22f;
    if (e.fleeing || e.fire_timer <= 0.0f || e.fire_timer > kSeconds) {
        return;
    }
    const float k = 1.0f - e.fire_timer / kSeconds;
    const Vec2 at = e.pos + rotated({18.0f, -14.0f}, e.facing);
    draw_tinted("fx_glow", at, 1.5f + 2.5f * k, {0.6f, 0.85f, 1.0f}, 0.4f + 0.6f * k);
}

void Renderer::draw_sentries(const World& world, float time_seconds) {
    for (const Enemy& e : world.enemies()) {
        if (e.kind != EnemyKind::Sentry || e.dead) {
            continue;
        }
        if (e.quarrel == Enemy::Quarrel::None) {
            continue;
        }
        for (const Enemy& other : world.enemies()) {
            if (other.kind != EnemyKind::Sentry || other.dead || other.phase == e.phase) {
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

void Renderer::draw_sentry_names(const World& world) {
    const UiScale scale(sdl_);
    for (const Enemy& e : world.enemies()) {
        const float y = (e.pos.y + 50.0f) / kUiScale;  // under it: over it are its life bar and the radio
        if (e.kind != EnemyKind::Sentry || e.dead || y < 174.0f) {
            continue;
        }
        constexpr float kPixel = 1.3f;
        const bool red = e.phase < 0.0f;
        const std::string_view name = red ? "SENTRY 1" : "SENTRY 2";
        const float wide = (static_cast<float>(name.size()) * 6.0f - 1.0f) * kPixel;
        const float x = std::clamp(e.pos.x / kUiScale - wide * 0.5f, 4.0f, kUiWidth - wide - 4.0f);
        draw_text(name, {x, y}, kPixel, red ? SDL_Color{255, 150, 140, 235} : SDL_Color{150, 190, 255, 235});
    }
}

void Renderer::draw_overdrive_words(const Overdrive& a) {
    const float age = a.lit;
    if (a.burn <= 0.0f || age > 1.3f) {
        return;
    }
    const float alpha = std::clamp(std::min(age / 0.12f, (1.3f - age) / 0.4f), 0.0f, 1.0f) * a.sweep;
    const float pixel = 4.2f + 1.6f * std::exp(-9.0f * age);
    // Under what a wave or an act begins with.
    draw_text_centered("OVERDRIVE", kUiHeight * 0.52f - 3.5f * pixel, pixel, {255, 214, 100, to_byte(alpha)});
}

}  // namespace shooter
