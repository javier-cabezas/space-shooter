// Draws Both Wings: the fifth ship on its stand, the skin that Wren welds onto its wings, the parts that drift past,
// and Wren on her line.

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numbers>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr std::array<std::string_view, LoosePart::kKinds> kParts{"yard_part_spar", "yard_part_rib", "yard_part_tank", "yard_part_flap", "yard_part_gun"};

/// How far the ship has flown, `t` seconds after it lifts off: up the screen, not quite straight.
struct Hop {
    Vec2 off;
    float lean = 0.0f;  // degrees
};
Hop hop(float t) {
    constexpr float kPull = 330.0f;
    const float up = std::max(t, 0.0f);
    const float swing = std::sin(up * 3.1f) * std::min(up, 1.0f);
    return {{26.0f * swing, -0.5f * kPull * up * up}, 5.0f * std::cos(up * 3.1f) * std::min(up, 1.0f)};
}

}  // namespace

void Renderer::draw_wing(int side, float skin, Vec2 at, float lean, Tint3 tint) {
    const bool left = side < 0;
    draw_model(left ? "yard_ribs_left" : "yard_ribs_right", at, lean, {.tint = tint});
    const Model* model = find_model(left ? "yard_wing_left" : "yard_wing_right");
    if (skin <= 0.0f || model == nullptr) {
        return;
    }
    if (skin >= 1.0f) {
        draw_model_frame(*model, 0, at, lean, {.tint = tint});
        return;
    }
    // From the root out to where the torch is. It isn't leaning while it is being worked on.
    const float out = Frame::kRoot + (Frame::kTip - Frame::kRoot) * skin;
    const float scale = model->sheet.scale;
    const float middle = static_cast<float>(model->sheet.frame_w) * 0.5f;
    const float tall = static_cast<float>(model->sheet.frame_h);
    const SDL_FRect src{left ? middle - out * scale : middle, 0.0f, out * scale, tall};
    const SDL_FRect dst{left ? at.x - out : at.x, at.y - tall * 0.5f / scale, out, tall / scale};
    SDL_Texture* texture = model->texture.get();
    SDL_SetTextureColorModFloat(texture, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaModFloat(texture, 1.0f);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_RenderTexture(sdl_, texture, &src, &dst);
    // The edge of the skin is still hot.
    const float x = left ? at.x - out : at.x + out;
    const float y = at.y + 2.0f + (out - Frame::kRoot) * 0.12f;
    thick_line({x, y - 24.0f}, {x, y + 24.0f}, 2.0f, {1.0f, 0.6f, 0.25f, 0.5f});
}

void Renderer::draw_yard_ground(const MissionState& m, float time_seconds) {
    const Yard& y = m.yard;
    const Welder& w = y.wren;
    const bool won = m.outcome == MissionState::Outcome::Won;
    const bool lost = m.outcome == MissionState::Outcome::Lost;
    const float t = won ? m.won_age() - 0.35f : 0.0f;
    const Hop up = hop(t);
    const Vec2 at = Frame::kPos + up.off;
    // It lies under everything that flies, and a little darker, so that shots stand out from it.
    const float shade = won ? 0.95f : (lost ? 0.45f : 0.74f);
    const Tint3 tint{shade, shade, shade * 1.04f};
    // The Perch, further down than the ship, with the masts of the stand on its roof.
    draw_model("station_perch", {World::kWidth * 0.5f, World::kHeight - 34.0f}, 0.0f, {.tint = {shade * 0.55f, shade * 0.55f, shade * 0.62f}});
    for (const float x : {-118.0f, 118.0f}) {
        const Vec2 foot{Frame::kPos.x + x * 0.86f, World::kHeight - 58.0f};
        const Vec2 top{Frame::kPos.x + x, Frame::kPos.y + 92.0f};
        thick_line(foot, top, 9.0f, {0.05f, 0.05f, 0.07f, 1.0f});
        thick_line(foot, top, 5.5f, {0.30f * shade, 0.31f * shade, 0.36f * shade, 1.0f});
        thick_line(foot + Vec2{-1.2f, 0.0f}, top + Vec2{-1.2f, 0.0f}, 1.4f, {0.55f * shade, 0.56f * shade, 0.62f * shade, 1.0f});
    }
    draw_model("yard_stand", Frame::kPos, 0.0f, {.tint = {shade * 0.85f, shade * 0.85f, shade * 0.9f}});
    if (won && t > 0.0f) {
        const float flicker = 0.8f + 0.2f * std::sin(time_seconds * 47.0f);
        for (const float x : {-13.5f, 13.5f}) {
            const Vec2 jet = at + Vec2{x, 82.0f};
            draw_tinted("fx_glow", jet, 3.2f * flicker, {0.45f, 0.75f, 1.0f}, std::min(t * 3.0f, 0.95f));
            draw_tinted("fx_glow", jet + Vec2{0.0f, 26.0f}, 2.2f * flicker, {1.0f, 0.6f, 0.25f}, std::min(t * 3.0f, 0.7f));
        }
    }
    const float along = (static_cast<float>(w.seam) + w.welded) / static_cast<float>(Frame::kWing);
    draw_wing(-1, std::clamp(along, 0.0f, 1.0f), at, up.lean, tint);
    draw_wing(1, std::clamp(along - 1.0f, 0.0f, 1.0f), at, up.lean, tint);
    draw_model("yard_hull", at, up.lean, {.tint = tint});
    if (won) {
        return;
    }
    // Each finished seam keeps a lamp.
    for (int i = 0; i < w.seam; ++i) {
        draw_tinted("fx_glow", Frame::seam(i), 0.45f, {0.35f, 1.0f, 0.6f}, 0.5f);
    }
    for (const Station::Gun& gun : m.station.guns) {
        if (gun.on() && gun.flash > 0.0f && !lost) {
            draw_tinted("fx_glow", gun.pos + Vec2{std::sin(gun.facing), -std::cos(gun.facing)} * 30.0f, 1.5f, {1.0f, 0.8f, 0.4f}, std::min(gun.flash / 0.1f, 1.0f));
        }
    }
}

void Renderer::draw_welder(const MissionState& m, float time_seconds) {
    const Welder& w = m.yard.wren;
    const WeldPlan* plan = m.weld_plan();
    if (plan == nullptr || m.outcome == MissionState::Outcome::Lost) {
        return;
    }
    const bool won = m.outcome == MissionState::Outcome::Won;
    // Down on the stand once it flies, waving.
    const Vec2 stands{Frame::kPos.x + 44.0f, World::kHeight - 190.0f};
    const float away = won ? std::clamp(m.won_age() / 0.8f, 0.0f, 1.0f) : 0.0f;
    const Vec2 at = w.pos + (stands - w.pos) * away + Vec2{0.0f, w.hide > 0.0f ? 9.0f : 1.5f * std::sin(time_seconds * 2.3f)};
    // Her line, which sags to the winch.
    const Vec2 winch{Frame::kPos.x, Frame::kPos.y + 74.0f};
    const Vec2 line = winch - at;
    const Vec2 sag{line.y * 0.10f, 16.0f};
    constexpr int kSteps = 10;
    const auto on_line = [&](float t) { return at + line * t + sag * (4.0f * t * (1.0f - t)); };
    const SDL_FColor rope = w.flash > 0.0f ? SDL_FColor{1.0f, 0.5f, 0.35f, 0.95f} : SDL_FColor{0.95f, 0.78f, 0.35f, 0.9f};
    for (int i = 0; i < kSteps; ++i) {
        const Vec2 a = on_line(static_cast<float>(i) / kSteps);
        const Vec2 b = on_line(static_cast<float>(i + 1) / kSteps);
        thick_line(a, b, 3.4f, {0.04f, 0.04f, 0.06f, 0.8f});
        thick_line(a, b, 1.6f, rope);
    }
    if (won) {
        draw_model("yard_wren", at, 14.0f * std::sin(time_seconds * 11.0f));
        return;
    }
    const bool hiding = w.hide > 0.0f;
    if (!hiding) {
        // So that she is easy to find under everything else.
        draw_tinted("fx_glow", at, 3.0f, {0.4f, 0.8f, 1.0f}, 0.30f);
        draw_ring(at, 25.0f, 1.6f, {0.55f, 0.9f, 1.0f, 0.42f + 0.12f * std::sin(time_seconds * 4.0f)});
    }
    const float turn = w.working ? 5.0f * std::sin(time_seconds * 1.7f) : 0.0f;
    const float lit = hiding ? 0.38f : 1.0f;
    draw_model("yard_wren", at, turn, {.tint = {lit, lit, lit}});
    if (w.flash > 0.0f) {
        draw_model("yard_wren", at, turn, {.alpha = w.flash / 0.25f, .blend = SDL_BLENDMODE_ADD});
    }
    if (w.working) {
        const float flicker = std::max(std::sin(time_seconds * 61.0f) * std::sin(time_seconds * 23.0f), 0.0f);
        const Vec2 torch = at + Vec2{8.0f, -19.0f};
        draw_tinted("fx_glow", torch, 0.9f + 0.9f * flicker, {0.55f, 0.82f, 1.0f}, 0.45f + 0.55f * flicker);
        draw_tinted("fx_glow", torch, 0.5f, {1.0f, 1.0f, 1.0f}, 0.5f + 0.5f * flicker);
    }
    const SDL_FRect back{at.x - 22.0f, at.y + 29.0f, 44.0f, 6.0f};
    SDL_SetRenderDrawColor(sdl_, 8, 8, 12, 210);
    SDL_RenderFillRect(sdl_, &back);
    const SDL_FRect fill{back.x + 1.0f, back.y + 1.0f, 42.0f * w.welded, 4.0f};
    if (m.yard.cut) {
        SDL_SetRenderDrawColor(sdl_, 240, 80, 70, 255);
    } else if (hiding) {
        SDL_SetRenderDrawColor(sdl_, 150, 150, 160, 255);
    } else {
        SDL_SetRenderDrawColor(sdl_, 120, 215, 255, 255);
    }
    SDL_RenderFillRect(sdl_, &fill);
}

void Renderer::draw_part(int kind, Vec2 at, float turn, float glow) {
    draw_tinted("fx_glow", at, 2.7f, {1.0f, 0.68f, 0.28f}, glow);
    draw_model(kParts[static_cast<std::size_t>(kind)], at, turn, {.scale = 1.15f});
}

void Renderer::draw_loose_parts(const World& world, float time_seconds) {
    const MissionState& m = *world.mission();
    const float pulse = 0.42f + 0.18f * std::sin(time_seconds * 5.0f);
    for (const LoosePart& p : m.yard.loose) {
        draw_part(p.kind, p.pos, p.spin * p.age, pulse);
        if (p.free <= 0.0f && !m.yard.carried) {
            draw_ring(p.pos, 25.0f + 2.0f * std::sin(time_seconds * 5.0f), 1.8f, {1.0f, 0.75f, 0.35f, 0.65f});
        }
    }
    for (const Enemy& e : world.enemies()) {
        if (e.loot >= 0 && !e.dead) {
            const Vec2 under = e.pos + Vec2{3.0f * std::sin(time_seconds * 3.0f), 34.0f};
            thick_line(e.pos, under, 2.0f, {0.75f, 0.75f, 0.8f, 0.9f});
            draw_part(e.loot, under, 12.0f * std::sin(time_seconds * 3.0f), 0.4f);
        }
    }
    if (m.yard.carried && world.player().alive()) {
        const LoosePart& p = *m.yard.carried;
        thick_line(world.player().position() + Vec2{0.0f, 14.0f}, p.pos, 3.4f, {0.04f, 0.04f, 0.06f, 0.9f});
        thick_line(world.player().position() + Vec2{0.0f, 14.0f}, p.pos, 1.6f, {0.8f, 0.82f, 0.88f, 1.0f});
        draw_part(p.kind, p.pos, 10.0f * std::sin(time_seconds * 2.0f), 0.3f);
        // Which way to take it.
        const Vec2 from = world.player().position();
        const Vec2 way = m.yard.wren.pos - from;
        const float far = way.length();
        for (float d = 46.0f + wrap(time_seconds * 60.0f, 26.0f); d < far - 34.0f; d += 26.0f) {
            fill_circle(from + way * (d / far), 2.6f, {0.55f, 0.9f, 1.0f, 0.75f});
        }
    }
}

}  // namespace shooter
