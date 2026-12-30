#include <algorithm>
#include <cmath>
#include <numbers>

#include "platform/renderer.hpp"

// The ordinary enemies in flight: their machines, what tells a variant and an elite from the rest,
// their life bars, and the warning where one is about to come in from a side or from below.

namespace shooter {

namespace {

constexpr float kDegrees = 180.0f / std::numbers::pi_v<float>;
constexpr Renderer::Tint3 kGold{1.0f, 0.78f, 0.25f};
constexpr Renderer::Tint3 kSeekerLamp{1.0f, 0.86f, 0.4f};  // the colour of the sower that drops them

SDL_FColor with_alpha(Renderer::Tint3 c, float a) { return {c.r, c.g, c.b, a}; }

}  // namespace

void Renderer::draw_enemies(const World& world, float time_seconds) {
    for (const Enemy& e : world.enemies()) {
        const float scale = e.elite ? kEliteSize : 1.0f;
        // A seeking mine is a mine with the variant of the sower that dropped it.
        const VariantSpec* v = variant_spec(e.variant);
        const std::string_view machine = v != nullptr && v->kind == e.kind ? v->sprite
                                         : e.kind == EnemyKind::President && e.phase > 0.0f ? "president_blue"
                                                                                            : e.spec().sprite;
        const float turn = (e.facing - Enemy::kDown) * kDegrees;  // the models have their nose down the screen
        if (e.elite) {
            // A slow gold halo under the machine and two arcs turning round it.
            const float pulse = 0.5f + 0.5f * std::sin(time_seconds * 4.0f);
            draw_tinted("fx_glow", e.pos, e.radius() * (4.0f + 0.4f * pulse) / 24.0f, kGold, 0.45f);
            constexpr int kSegments = 8;
            const float r = e.radius() + 9.0f;
            for (const float start : {0.0f, std::numbers::pi_v<float>}) {
                Vec2 last;
                for (int i = 0; i <= kSegments; ++i) {
                    const float a = start + time_seconds * 1.5f + static_cast<float>(i) * 0.2f;
                    const Vec2 at = e.pos + Vec2{std::sin(a), -std::cos(a)} * r;
                    if (i > 0) {
                        thick_line(last, at, 2.5f, with_alpha(kGold, 0.9f));
                    }
                    last = at;
                }
            }
        }
        draw_model(machine, e.pos, turn, {.scale = scale});
        if (e.kind == EnemyKind::Mine && e.variant == EnemyVariant::Seeker) {
            draw_tinted("fx_glow", e.pos, 1.3f, kSeekerLamp, 0.55f);  // a lamp the plain ones don't have
        }
        if (e.hit_flash > 0.0f) {
            draw_model(machine, e.pos, turn, {.scale = scale, .alpha = 0.6f, .blend = SDL_BLENDMODE_ADD});
        }
        if (e.kind == EnemyKind::Mine && e.age >= World::kMineArmSeconds) {
            // Armed: a red blink that quickens until it bursts.
            // The blink rate climbs from 4 to 14 Hz: the phase is the integral of that rate.
            const float u = e.age - World::kMineArmSeconds;
            const float k = u / (World::kMineFuseSeconds - World::kMineArmSeconds);
            if (std::fmod(u * (4.0f + 5.0f * k), 1.0f) < 0.5f) {
                draw_tinted("fx_glow", e.pos, 1.4f + 0.8f * k, {1.0f, 0.25f, 0.15f}, 0.9f);
            }
        } else if (e.kind == EnemyKind::Raider && e.cutting) {
            // The torch, from between its claws to what it is cutting.
            const float flicker = 0.75f + 0.25f * std::sin(time_seconds * 71.0f + e.phase);
            const Vec2 from = e.pos + e.forward() * 18.0f;
            const Vec2 to = e.grip;
            thick_line(from, to, 7.0f * flicker, {0.25f, 0.6f, 1.0f, 0.35f});
            thick_line(from, to, 2.4f, {0.85f, 0.95f, 1.0f, 0.95f});
            draw_tinted("fx_glow", from, 0.9f, {0.5f, 0.8f, 1.0f}, 0.8f);
            draw_tinted("fx_glow", to, 1.7f * flicker, {1.0f, 0.75f, 0.4f}, 0.95f);
        } else if (e.kind == EnemyKind::Fan) {
            draw_fan_flash(e);
        } else if (e.kind == EnemyKind::Thief) {
            if (e.hose > 0.0f) {
                draw_hose(e, time_seconds);
            }
            if (e.stolen > 0.0f) {  // the more it has, the more there is to win back
                draw_tinted("fx_glow", e.pos - e.forward() * 5.0f, 0.8f + 1.2f * e.stolen / World::kThiefTank, {1.0f, 0.6f, 0.15f}, 0.6f);
            }
        } else if (e.kind == EnemyKind::Warden && e.shield > 0.0f) {
            // fx_shield's ends sit 3 below its top edge, and it is 44 tall: line its ends up
            // with the game's arc, which ends 19 ahead of the warden.
            const float flash = e.shield_flash / World::kWardenShieldFlashSeconds;
            const float shimmer = 0.85f + 0.15f * std::sin(time_seconds * 6.0f + e.anchor_x);
            draw_sprite("fx_shield", e.pos + e.forward() * (19.0f - 3.0f + 22.0f), 1.0f, turn,
                        std::min(0.7f * shimmer + 0.5f * flash, 1.0f), SDL_BLENDMODE_ADD);
        }
    }
}

void Renderer::draw_hose(const Enemy& e, float time_seconds) {
    // It sags to one side, and swells where the fuel comes through.
    const Vec2 from = e.pos + e.forward() * 16.0f;
    const Vec2 to = from + (e.grip - from) * e.hose;
    const Vec2 along = to - from;
    const Vec2 sag = Vec2{-along.y, along.x} * ((e.phase < 0.0f ? -0.28f : 0.28f) * (1.0f + 0.15f * std::sin(time_seconds * 5.0f + e.phase)));
    const auto at = [&](float t) { return from + along * t + sag * (4.0f * t * (1.0f - t)); };
    constexpr int kSteps = 14;
    for (const auto& [width, color] : {std::pair{8.0f, SDL_FColor{0.05f, 0.04f, 0.06f, 1.0f}}, std::pair{5.0f, SDL_FColor{0.62f, 0.34f, 0.1f, 1.0f}}}) {
        for (int i = 0; i < kSteps; ++i) {
            thick_line(at(static_cast<float>(i) / kSteps), at(static_cast<float>(i + 1) / kSteps), width, color);
        }
    }
    if (e.cutting) {
        for (int i = 0; i < 3; ++i) {
            const float t = 1.0f - wrap(time_seconds * 1.4f + static_cast<float>(i) / 3.0f, 1.0f);
            fill_circle(at(t), 4.6f, {1.0f, 0.72f, 0.25f, 1.0f});
            draw_tinted("fx_glow", at(t), 0.7f, {1.0f, 0.6f, 0.2f}, 0.7f);
        }
    }
    fill_circle(to, 5.0f, {0.75f, 0.75f, 0.8f, 1.0f});
}

void Renderer::draw_life_bars(const World& world) {
    const auto bar = [&](float cx, float y, float w, float h, float fraction, SDL_Color fill) {
        const SDL_FRect back{cx - w * 0.5f - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f};
        SDL_SetRenderDrawColor(sdl_, 8, 8, 12, 200);
        SDL_RenderFillRect(sdl_, &back);
        const SDL_FRect full{cx - w * 0.5f, y, w * std::clamp(fraction, 0.0f, 1.0f), h};
        SDL_SetRenderDrawColor(sdl_, fill.r, fill.g, fill.b, fill.a);
        SDL_RenderFillRect(sdl_, &full);
    };
    for (const Enemy& e : world.enemies()) {
        // Any hit defuses a mine, and the captain has a bar at the top of the screen.
        if (e.kind == EnemyKind::Mine || e.kind == EnemyKind::Captain || !e.targetable()) {
            continue;
        }
        const float w = std::clamp(e.radius() * 1.7f, 24.0f, 72.0f);
        const float h = e.elite || e.kind == EnemyKind::President ? 5.0f : 3.0f;
        // Whole at the top of the screen too, with the chevrons over an elite's.
        const float y = std::max(e.pos.y - e.radius() - (e.elite ? 24.0f : 13.0f), e.elite ? 15.0f : 5.0f);
        const float left = e.hp_fraction();
        if (e.elite) {
            bar(e.pos.x, y, w, h, left, {255, 200, 64, 255});
            const SDL_FRect frame{e.pos.x - w * 0.5f - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f};
            SDL_SetRenderDrawColor(sdl_, 255, 226, 150, 255);
            SDL_RenderRect(sdl_, &frame);
            for (const float dx : {-7.0f, 0.0f, 7.0f}) {  // three chevrons of rank
                const Vec2 tip{e.pos.x + dx, y - 5.0f};
                thick_line(tip + Vec2{-3.0f, -4.0f}, tip, 1.8f, with_alpha(kGold, 1.0f));
                thick_line(tip + Vec2{3.0f, -4.0f}, tip, 1.8f, with_alpha(kGold, 1.0f));
            }
        } else {
            const SDL_Color fill = left > 0.6f    ? SDL_Color{110, 220, 120, 235}
                                   : left > 0.3f ? SDL_Color{245, 190, 70, 235}
                                                  : SDL_Color{240, 80, 70, 235};
            bar(e.pos.x, y, w, h, left, fill);
        }
        if (e.kind == EnemyKind::Warden && e.shield > 0.0f && e.max_shield > 0.0f) {
            bar(e.pos.x, y + h + (e.elite ? 4.0f : 2.0f), w, 2.0f, e.shield / e.max_shield, {110, 220, 255, 235});
        }
    }
}

void Renderer::draw_inbound_warnings(const World& world, float time_seconds) {
    if (std::fmod(time_seconds * 5.0f, 1.0f) > 0.6f) {
        return;
    }
    for (const Enemy& e : world.enemies()) {
        if (!e.inbound) {
            continue;
        }
        // A double arrow on the edge it is about to cross, pointing in.
        const Rect inner{22.0f, 22.0f, World::kWidth - 44.0f, World::kHeight - 44.0f};
        const Vec2 at = clamp_to(e.pos, inner);
        const Vec2 in = e.pos.y >= World::kHeight ? Vec2{0.0f, -1.0f}
                                                  : Vec2{e.pos.x < World::kWidth * 0.5f ? 1.0f : -1.0f, 0.0f};
        const Vec2 across{-in.y, in.x};
        draw_tinted("fx_glow", at, 2.2f, {1.0f, 0.3f, 0.2f}, 0.6f);
        for (const float back : {0.0f, 9.0f}) {
            const Vec2 tip = at + in * (8.0f - back);
            thick_line(tip - in * 9.0f + across * 9.0f, tip, 3.5f, {1.0f, 0.55f, 0.35f, 1.0f});
            thick_line(tip - in * 9.0f - across * 9.0f, tip, 3.5f, {1.0f, 0.55f, 0.35f, 1.0f});
        }
    }
}

}  // namespace shooter
