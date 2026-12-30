// Draws who flies beside the ship, Wren's painted targets and Kane's show.

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <span>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr Renderer::Tint3 kTeal{0.35f, 0.95f, 0.95f};
constexpr float kStandScale = 0.86f;
constexpr float kStandWide = 84.0f * kStandScale;   // as rendered (render.py)
constexpr float kStandLong = 150.0f * kStandScale;

/// Where the engines of their models are, from the middle.
std::span<const Vec2> wing_engines(Wing who) {
    static constexpr std::array kTanaka{Vec2{0.0f, 24.0f}};
    static constexpr std::array kBear{Vec2{-20.0f, 20.0f}, Vec2{-5.0f, 24.0f}, Vec2{5.0f, 24.0f}, Vec2{20.0f, 20.0f}};
    static constexpr std::array kHale{Vec2{-11.0f, 25.0f}, Vec2{11.0f, 25.0f}};
    switch (who) {
        case Wing::Tanaka: return kTanaka;
        case Wing::Bear: return kBear;
        case Wing::Hale: return kHale;
    }
    return {};
}

}  // namespace

void Renderer::draw_show_ground(const MissionState& m, float time_seconds) {
    // The stands go by on both sides, dimmed so that whatever flies over them stands out.
    const float scroll = wrap(m.show_time * 46.0f, kStandLong);
    for (float y = scroll - kStandLong; y < World::kHeight + kStandLong; y += kStandLong) {
        const Vec2 at{kStandWide * 0.5f - 6.0f, y + kStandLong * 0.5f};
        const Tint3 dimmed{0.46f, 0.44f, 0.5f};
        draw_model("lap_stand_left", at, 0.0f, {.scale = kStandScale, .tint = dimmed});
        draw_model("lap_stand_right", {World::kWidth - at.x, at.y}, 0.0f, {.scale = kStandScale, .tint = dimmed});
    }
    // Cameras going off in the crowd.
    for (int i = 0; i < 12; ++i) {
        const float n = static_cast<float>(i);
        const float beat = time_seconds * 0.9f + n * 0.37f;
        const float glint = 1.0f - wrap(beat, 1.0f) * 6.0f;
        if (glint <= 0.0f) {
            continue;
        }
        const float at = wrap(std::floor(beat) * 0.618034f + n * 0.3819f, 1.0f);
        const float x = 8.0f + 46.0f * wrap(std::floor(beat) * 0.7548f + n * 0.11f, 1.0f);
        draw_tinted("fx_glow", {i % 2 == 0 ? x : World::kWidth - x, at * World::kHeight}, 0.9f, {1.0f, 1.0f, 1.0f}, 0.8f * glint);
    }
    if (const auto at = m.flyby()) {
        // Kane going by, far enough behind that nothing reaches him.
        const std::string_view ship = "boss_victory";
        if (const Model* model = find_model(ship)) {
            draw_tinted("fx_glow", *at + Vec2{-8.0f, 0.0f}, 9.0f, {1.0f, 0.75f, 0.35f}, 0.25f);
            draw_model_between(*model, 0, model->sheet.banks, 0.4f + 0.25f * std::sin(m.show_time * 5.0f), *at,
                               {.scale = 0.86f, .tint = {0.82f, 0.8f, 0.86f}});
        }
    }
}

void Renderer::draw_show_lights(const MissionState& m, float time_seconds) {
    for (const ShowLight& light : m.lights) {
        if (!light.lit()) {
            continue;
        }
        const float k = std::clamp(light.held / ShowLight::kHoldSeconds, 0.0f, 1.0f);
        const SDL_FColor c{1.0f, 0.86f - 0.55f * k, 0.5f - 0.3f * k, 1.0f};
        const auto faded = [&](float a) { return SDL_FColor{c.r, c.g, c.b, a}; };
        const Vec2 way = light.pool - light.pos;
        if (way.length() > ShowLight::kPool) {
            const Vec2 along = way.normalized();
            const Vec2 across = Vec2{-along.y, along.x} * (ShowLight::kPool * 0.94f);
            const std::array<SDL_Vertex, 3> cone{{{{light.pos.x, light.pos.y}, faded(0.30f), {}},
                                                  {{light.pool.x + across.x, light.pool.y + across.y}, faded(0.04f), {}},
                                                  {{light.pool.x - across.x, light.pool.y - across.y}, faded(0.04f), {}}}};
            SDL_RenderGeometry(sdl_, nullptr, cone.data(), static_cast<int>(cone.size()), nullptr, 0);
        }
        fill_circle(light.pool, ShowLight::kPool, faded(0.10f + 0.14f * k));
        draw_ring(light.pool, ShowLight::kPool, 2.0f, faded(0.55f + 0.4f * k));
        if (k > 0.0f) {
            // It closes in on the middle for as long as the ship is in it.
            draw_ring(light.pool, ShowLight::kPool * std::clamp(1.0f - k, 0.03f, 1.0f), 2.5f, {1.0f, 0.9f, 0.8f, 0.9f});
        }
    }
    for (const ShowLight& light : m.lights) {
        const float dim = light.lit() || light.leaving || !light.there() ? 1.0f : 0.5f;
        draw_model("lap_light", light.pos, 0.0f, {.tint = {dim, dim, dim}});
        if (dim == 1.0f) {
            draw_tinted("fx_glow", light.pos + Vec2{0.0f, -4.0f}, 2.4f + 0.2f * std::sin(time_seconds * 9.0f + light.home.y), {1.0f, 0.86f, 0.55f}, 0.7f);
        }
        if (light.flash > 0.0f) {
            draw_model("lap_light", light.pos, 0.0f, {.alpha = 0.7f * light.flash / ShowLight::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
        }
        if (!light.leaving && light.age >= ShowLight::kArriveSeconds * 0.6f) {
            draw_ship_bar(light.pos + Vec2{0.0f, 30.0f}, 44.0f, light.hp / std::max(light.max_hp, 1.0f));
        }
    }
}

void Renderer::draw_targets(const MissionState& m, float time_seconds) {
    for (const Target& t : m.targets) {
        if (t.wait > 0.0f) {
            if (t.rising && t.wait < Target::kWarnSeconds && std::fmod(time_seconds * 5.0f, 1.0f) < 0.6f) {
                const Vec2 at{t.pos.x, World::kHeight - 74.0f};  // clear of the special's meter and the bombs
                draw_tinted("fx_glow", at, 2.0f, kTeal, 0.5f);
                thick_line(at + Vec2{-10.0f, 6.0f}, at + Vec2{0.0f, -5.0f}, 3.5f, {kTeal.r, kTeal.g, kTeal.b, 1.0f});
                thick_line(at + Vec2{10.0f, 6.0f}, at + Vec2{0.0f, -5.0f}, 3.5f, {kTeal.r, kTeal.g, kTeal.b, 1.0f});
            }
            continue;
        }
        draw_tinted("fx_glow", t.pos, 2.6f, {1.0f, 0.55f, 0.35f}, 0.28f + 0.08f * std::sin(time_seconds * 6.0f + t.pos.x));
        draw_model(t.face ? "target_face" : "target", t.pos, t.turn);
    }
}

void Renderer::draw_captain_dive(const Enemy& e, float time_seconds) {
    if (e.dive != Enemy::Dive::Warning) {
        return;
    }
    const float left = std::max(e.fire_timer, 0.0f);
    const bool still = left <= World::kCaptainWarnSeconds - World::kCaptainTrackSeconds;
    const SDL_FColor c = still ? SDL_FColor{1.0f, 0.3f, 0.2f, 1.0f} : SDL_FColor{1.0f, 0.82f, 0.4f, 1.0f};
    const float half = e.radius() + 4.0f;
    const SDL_FRect column{e.anchor_x - half, e.pos.y, 2.0f * half, World::kHeight - e.pos.y};
    SDL_SetRenderDrawColorFloat(sdl_, c.r, c.g, c.b, still ? 0.2f : 0.1f);
    SDL_RenderFillRect(sdl_, &column);
    for (const float x : {column.x, column.x + column.w}) {
        thick_line({x, e.pos.y}, {x, World::kHeight}, 2.5f, {c.r, c.g, c.b, 0.8f});
    }
    for (float y = e.pos.y + 90.0f + wrap(time_seconds * 260.0f, 130.0f); y < World::kHeight; y += 130.0f) {
        thick_line({e.anchor_x - 22.0f, y - 15.0f}, {e.anchor_x, y}, 5.0f, {c.r, c.g, c.b, 0.6f});
        thick_line({e.anchor_x + 22.0f, y - 15.0f}, {e.anchor_x, y}, 5.0f, {c.r, c.g, c.b, 0.6f});
    }
}

void Renderer::draw_squad(const MissionState& m, float time_seconds) {
    for (const Wingman& w : m.squad) {
        const float push = std::clamp(-w.vel.y / 300.0f, 0.0f, 1.0f);
        const float flicker = 0.85f + 0.15f * std::sin(time_seconds * 39.0f + w.pos.x);
        for (const Vec2 jet : wing_engines(w.who)) {
            draw_tinted("fx_glow", w.pos + jet + Vec2{0.0f, 5.0f + 8.0f * push}, (0.9f + 1.3f * push) * flicker, {0.4f, 0.8f, 1.0f}, 0.6f);
        }
        const std::string_view ship = w.spec().sprite;
        draw_model(ship, w.pos, 0.0f, {.bank = w.lean()});
        if (w.flash > 0.0f) {
            draw_model(ship, w.pos, 0.0f, {.bank = w.lean(), .alpha = 0.7f * w.flash / Wingman::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
        }
        if (&w == m.escorted()) {
            draw_bear_shield(w, time_seconds);
        }
    }
}

void Renderer::draw_bear_shield(const Wingman& bear, float time_seconds) {
    const float full = bear.shield / Wingman::kShield;
    const float flash = std::min(bear.shield_flash / Wingman::kFlashSeconds, 1.0f);
    const float r = Wingman::kShieldRadius;
    if (!bear.shield_down) {
        const float a = 0.35f + 0.4f * full;
        fill_circle(bear.pos, r, {0.2f, 0.75f, 0.85f, 0.07f + 0.05f * full + 0.10f * flash});
        draw_ring(bear.pos, r, 2.0f + 2.0f * flash, {0.45f, 0.95f, 1.0f, std::min(a + 0.4f * flash, 1.0f)});
    }
    // How much there is in it, round the edge from the top. While it is out only this is left, to come back to.
    constexpr int kSteps = 48;
    const int lit = static_cast<int>(std::ceil(full * static_cast<float>(kSteps)));
    const SDL_FColor c = bear.shield_down ? SDL_FColor{1.0f, 0.6f, 0.3f, 0.55f + 0.3f * std::sin(time_seconds * 8.0f)} : SDL_FColor{0.7f, 1.0f, 1.0f, 0.9f};
    for (int i = 0; i < kSteps; ++i) {
        const float from = 2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / kSteps;
        const float to = from + 1.4f * std::numbers::pi_v<float> / kSteps;
        if (i < lit) {
            thick_line(bear.pos + from_angle(from, r + 5.0f), bear.pos + from_angle(to, r + 5.0f), 3.5f, c);
        } else if (bear.shield_down) {
            thick_line(bear.pos + from_angle(from, r + 5.0f), bear.pos + from_angle(to, r + 5.0f), 1.5f, {0.6f, 0.5f, 0.45f, 0.4f});
        }
    }
    draw_ship_bar(bear.pos + Vec2{0.0f, 38.0f}, 60.0f, static_cast<float>(bear.hull) / static_cast<float>(Wingman::kHull));
}

void Renderer::draw_callsigns(const MissionState& m) {
    const UiScale scale(sdl_);
    for (const Wingman& w : m.squad) {
        const float a = std::clamp(std::min((w.age - 0.4f) / 0.4f, (Wingman::kNamedSeconds - w.age) / 0.6f), 0.0f, 1.0f);
        if (a <= 0.0f || w.leaving) {
            continue;
        }
        constexpr float kPixel = 1.4f;
        const std::string_view name = w.spec().callsign;
        const float wide = (static_cast<float>(name.size()) * 6.0f - 1.0f) * kPixel;
        draw_text(name, {w.pos.x / kUiScale - wide * 0.5f, (w.pos.y + 46.0f) / kUiScale}, kPixel, {150, 240, 240, to_byte(a)});
    }
}

}  // namespace shooter
