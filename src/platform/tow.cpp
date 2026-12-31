// Draws Bring It Back: Bear's dead ship on its line, the shield round it, and the rocks and mines in the way.

#include <algorithm>
#include <cmath>
#include <numbers>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr float kDegrees = 180.0f / std::numbers::pi_v<float>;
constexpr float kRockSheet = 27.0f;  // radius of the asteroid models at scale 1

}  // namespace

void Renderer::draw_tow_hazards(const Tow& t, float time_seconds) {
    // The chain between two mines of a row, for as long as both are there. They stand in the list in order.
    for (std::size_t i = 1; i < t.hazards.size(); ++i) {
        const TowHazard& a = t.hazards[i - 1];
        const TowHazard& b = t.hazards[i];
        if (a.mine && b.mine && !a.gone && !b.gone && a.row == b.row && b.pos.x - a.pos.x < TowHazard::kMineApart * 1.2f) {
            const Vec2 way = (b.pos - a.pos).normalized();
            thick_line(a.pos + way * 15.0f, b.pos - way * 15.0f, 4.2f, {0.05f, 0.04f, 0.05f, 1.0f});
            thick_line(a.pos + way * 15.0f, b.pos - way * 15.0f, 2.0f, {0.86f, 0.64f, 0.28f, 1.0f});
        }
    }
    for (const TowHazard& h : t.hazards) {
        if (h.gone) {
            continue;
        }
        if (h.mine) {
            const float beat = 0.5f + 0.5f * std::sin(time_seconds * 5.0f + static_cast<float>(h.row));
            draw_tinted("fx_glow", h.pos, h.fuse > 0.0f ? 3.4f : 1.9f + 0.5f * beat, {1.0f, 0.35f, 0.15f}, h.fuse > 0.0f ? 1.0f : 0.55f);
            draw_model("chain_mine", h.pos, 0.0f);
            if (h.flash > 0.0f) {
                draw_model("chain_mine", h.pos, 0.0f, {.alpha = 0.5f, .blend = SDL_BLENDMODE_ADD});
            }
            continue;
        }
        const Model* rock = find_model(h.spin > 0.0f ? "asteroid_a" : "asteroid_b");
        if (rock == nullptr) {
            continue;
        }
        const int frames = rock->sheet.frames();
        const int frame = static_cast<int>(wrap(h.turn / 360.0f, 1.0f) * static_cast<float>(frames)) % frames;
        // Lit up warmer and brighter than the ones far behind, which nobody can hit.
        const float scale = h.radius / kRockSheet;
        draw_model_frame(*rock, frame, h.pos, 0.0f, {.scale = scale, .tint = {1.0f, 0.90f, 0.78f}});
        draw_model_frame(*rock, frame, h.pos, 0.0f, {.scale = scale, .alpha = h.flash > 0.0f ? 0.8f : 0.22f, .tint = {1.0f, 0.75f, 0.5f}, .blend = SDL_BLENDMODE_ADD});
    }
}

void Renderer::draw_tow_line(const Tow& t, float time_seconds) {
    const Vec2 way = t.end - t.pos;
    const float far = way.length();
    if (far < 1.0f) {
        return;
    }
    const Vec2 nose = t.pos + Vec2{std::sin(t.heading), -std::cos(t.heading)} * 27.0f;
    const Vec2 line = t.end - nose;
    // Slack hangs in a curve, which has straightened by the time the line pulls.
    const float slack = std::clamp(1.0f - far / Tow::kLine, 0.0f, 1.0f);
    const Vec2 side = Vec2{-line.y, line.x} * (0.9f * slack);
    const float shake = t.cut > 0.0f ? 1.6f * t.cut * std::sin(time_seconds * 80.0f) : 0.0f;
    const SDL_FColor rope{1.0f, 0.82f - 0.5f * t.cut, 0.42f - 0.25f * t.cut, 1.0f};
    constexpr int kSteps = 10;
    const auto at = [&](float k) { return nose + line * k + (side + Vec2{shake, 0.0f}) * (4.0f * k * (1.0f - k)); };
    for (int i = 0; i < kSteps; ++i) {
        const Vec2 a = at(static_cast<float>(i) / kSteps);
        const Vec2 b = at(static_cast<float>(i + 1) / kSteps);
        thick_line(a, b, 5.0f, {0.05f, 0.04f, 0.05f, 0.9f});
        thick_line(a, b, 2.6f - 1.2f * t.cut, rope);
    }
    if (t.cut > 0.0f) {
        // How much of it is left, where they are at it.
        const Vec2 mid = t.middle();
        draw_ring(mid, 15.0f, 5.0f, {0.05f, 0.04f, 0.05f, 0.85f});
        draw_arc(mid, 15.0f, 3.0f, 1.0f - t.cut, {1.0f, 0.35f, 0.25f, 1.0f});
    }
}

void Renderer::draw_towed(const MissionState& m, float time_seconds) {
    const Tow& t = m.tow;
    const bool lost = m.outcome == MissionState::Outcome::Lost;
    draw_tow_hazards(t, time_seconds);
    if (m.loss == MissionState::Loss::BearDown) {
        return;
    }
    if (t.hooked) {
        draw_tow_line(t, time_seconds);
    }
    const float turn = t.heading * kDegrees;
    // What still burns in the pod that was hit: more of it, the less he can take.
    const float hurt = 1.0f - static_cast<float>(t.hits) / static_cast<float>(Tow::kHits);
    const Vec2 right{std::cos(t.heading), std::sin(t.heading)};
    const Vec2 pod = t.pos + right * 17.0f - Vec2{std::sin(t.heading), -std::cos(t.heading)} * 7.0f;
    draw_model("tow_bear", t.pos, turn);
    draw_tinted("fx_glow", pod, 0.8f + 1.2f * hurt + 0.15f * std::sin(time_seconds * 23.0f), {1.0f, 0.5f, 0.15f}, 0.55f + 0.4f * hurt);
    if (t.flash > 0.0f) {
        draw_model("tow_bear", t.pos, turn, {.alpha = 0.7f * t.flash / Tow::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
    }
    if (!t.shield_down) {
        const float full = t.shield / Tow::kCharge;
        const float swing = t.swinging() ? std::clamp(0.6f + (t.vel.length() - Tow::kSwing) / Tow::kSwing, 0.0f, 1.0f) : 0.0f;
        const float flash = std::min(t.shield_flash / Tow::kFlashSeconds, 1.0f);
        const float low = full < 0.35f ? 0.5f + 0.5f * std::sin(time_seconds * 14.0f) : 1.0f;
        // Teal as it hangs there, and gold once it goes fast enough to break things.
        const SDL_FColor c{0.35f + 0.65f * swing, 0.95f - 0.12f * swing, 0.95f - 0.60f * swing, 1.0f};
        fill_circle(t.pos, Tow::kShield, {c.r, c.g, c.b, (0.07f + 0.10f * swing + 0.3f * flash) * low});
        draw_ring(t.pos, Tow::kShield, 1.5f, {c.r, c.g, c.b, 0.25f});
        draw_arc(t.pos, Tow::kShield, 2.6f + 1.6f * swing, full, {c.r, c.g, c.b, (0.65f + 0.35f * std::max(flash, swing)) * low});
        if (swing > 0.0f) {
            const Vec2 back = t.vel.normalized();
            for (int i = 1; i <= 4; ++i) {
                const float n = static_cast<float>(i);
                draw_ring(t.pos - back * (9.0f * n), Tow::kShield * (1.0f - 0.05f * n), 2.0f, {c.r, c.g, c.b, swing * (0.36f - 0.08f * n)});
            }
        }
    } else if (!lost) {
        draw_ship_bar(t.pos + Vec2{0.0f, 42.0f}, 52.0f, static_cast<float>(t.hits) / static_cast<float>(Tow::kHits));
    }
    if (!t.hooked && !lost && m.outcome == MissionState::Outcome::Flying) {
        // Come in here: and how long there still is to do so.
        const float left = t.adrift ? std::clamp(1.0f - t.away / Tow::kReach, 0.0f, 1.0f) : 1.0f;
        const bool hurry = t.adrift && left < 0.45f;
        const float beat = 0.7f + 0.3f * std::sin(time_seconds * (hurry ? 16.0f : 6.0f));
        const SDL_FColor c = hurry ? SDL_FColor{1.0f, 0.35f, 0.25f, beat} : SDL_FColor{1.0f, 0.84f, 0.4f, beat};
        const float closing = wrap(time_seconds * 0.9f, 1.0f);
        draw_ring(t.pos, Tow::kHook + 26.0f * (1.0f - closing), 1.6f, {c.r, c.g, c.b, 0.55f * closing});
        draw_ring(t.pos, Tow::kHook, 1.4f, {c.r, c.g, c.b, 0.35f});
        draw_arc(t.pos, Tow::kHook, 3.6f, left, c);
    }
}

}  // namespace shooter
