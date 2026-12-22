#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <span>

#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

// The ordinary enemies in flight: their machines, what tells a variant and an elite from the rest,
// their life bars, and the warning where one is about to come in from a side or from below.

namespace shooter {

namespace {

constexpr float kDegrees = 180.0f / std::numbers::pi_v<float>;
constexpr Renderer::Tint3 kGold{1.0f, 0.78f, 0.25f};

Renderer::Tint3 tint_of(const VariantSpec& v) {
    return {static_cast<float>(v.color[0]) / 255.0f, static_cast<float>(v.color[1]) / 255.0f,
            static_cast<float>(v.color[2]) / 255.0f};
}

SDL_FColor with_alpha(Renderer::Tint3 c, float a) { return {c.r, c.g, c.b, a}; }

/// What a variant has bolted on, so its outline differs until it has art of its own. In the machine's
/// own frame, nose along -y, for its standard size.
struct Strut {
    Vec2 from;
    Vec2 to;
    float width;
};

/// The same strut on both sides of the machine.
constexpr std::array<Strut, 2> mirrored(Vec2 from, Vec2 to, float width) {
    return {Strut{{-from.x, from.y}, {-to.x, to.y}, width}, Strut{from, to, width}};
}

std::span<const Strut> struts(EnemyVariant v) {
    static constexpr auto kGunner = mirrored({5.0f, -8.0f}, {5.0f, -25.0f}, 4.0f);
    static constexpr auto kWeaver = mirrored({11.0f, 0.0f}, {27.0f, 11.0f}, 4.0f);
    static constexpr auto kReturner = mirrored({5.0f, -2.0f}, {17.0f, 15.0f}, 4.0f);
    static constexpr std::array kBurst{
        Strut{{-7.0f, -8.0f}, {-7.0f, -25.0f}, 3.5f},
        Strut{{0.0f, -10.0f}, {0.0f, -30.0f}, 3.5f},
        Strut{{7.0f, -8.0f}, {7.0f, -25.0f}, 3.5f},
    };
    static constexpr auto kFlanker = mirrored({8.0f, 0.0f}, {27.0f, -10.0f}, 5.0f);
    static constexpr std::array kSiege{
        Strut{{-20.0f, -8.0f}, {-33.0f, -26.0f}, 9.0f},
        Strut{{20.0f, -8.0f}, {33.0f, -26.0f}, 9.0f},
        Strut{{-24.0f, 6.0f}, {-38.0f, 6.0f}, 9.0f},
        Strut{{24.0f, 6.0f}, {38.0f, 6.0f}, 9.0f},
    };
    static constexpr std::array kCluster{
        Strut{{-14.0f, -14.0f}, {-24.0f, -24.0f}, 8.0f},
        Strut{{14.0f, -14.0f}, {24.0f, -24.0f}, 8.0f},
        Strut{{-14.0f, 14.0f}, {-24.0f, 24.0f}, 8.0f},
        Strut{{14.0f, 14.0f}, {24.0f, 24.0f}, 8.0f},
    };
    static constexpr auto kSeeker = mirrored({8.0f, 2.0f}, {14.0f, 24.0f}, 4.0f);
    static constexpr auto kTurret = mirrored({20.0f, 6.0f}, {33.0f, 20.0f}, 7.0f);
    static constexpr auto kSweeper = mirrored({6.0f, 4.0f}, {20.0f, -8.0f}, 5.0f);
    switch (v) {
        case EnemyVariant::Standard: return {};
        case EnemyVariant::Gunner: return kGunner;
        case EnemyVariant::Weaver: return kWeaver;
        case EnemyVariant::Returner: return kReturner;
        case EnemyVariant::Burst: return kBurst;
        case EnemyVariant::Flanker: return kFlanker;
        case EnemyVariant::Siege: return kSiege;
        case EnemyVariant::Cluster: return kCluster;
        case EnemyVariant::Seeker: return kSeeker;
        case EnemyVariant::Turret: return kTurret;
        case EnemyVariant::Sweeper: return kSweeper;
    }
    return {};
}

}  // namespace

void Renderer::draw_machine(std::string_view sprite, std::string_view base, Vec2 pos, float scale, float heading,
                            float alpha, SDL_BlendMode blend) {
    // The art has its nose down the screen.
    draw_sprite(manifest_.find(sprite) != nullptr ? sprite : base, pos, scale, (heading - Enemy::kDown) * kDegrees,
                alpha, blend);
}

void Renderer::draw_enemies(const World& world, float time_seconds) {
    for (const Enemy& e : world.enemies()) {
        const VariantSpec* v = variant_spec(e.variant);
        const float scale = e.elite ? kEliteSize : 1.0f;
        const std::string_view base = e.spec().sprite;
        const bool own_art = v != nullptr && v->kind == e.kind && manifest_.find(v->sprite) != nullptr;
        const std::string_view sprite = own_art ? v->sprite : base;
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
        const bool stand_in = v != nullptr && v->kind == e.kind && !own_art;
        if (stand_in) {
            // What it carries goes under the hull, so only the ends show: gunmetal, lit from one side,
            // with a lamp in the variant's colour.
            for (const Strut& s : struts(e.variant)) {
                const Vec2 from = e.pos + rotated(s.from * scale, e.facing);
                const Vec2 to = e.pos + rotated(s.to * scale, e.facing);
                const Vec2 lit{-0.18f * s.width * scale, -0.18f * s.width * scale};
                thick_line(from, to, (s.width + 2.0f) * scale, {0.05f, 0.05f, 0.07f, 1.0f});
                thick_line(from, to, s.width * scale, {0.27f, 0.28f, 0.32f, 1.0f});
                thick_line(from + lit, to + lit, 0.4f * s.width * scale, {0.55f, 0.57f, 0.62f, 1.0f});
                draw_tinted("fx_glow", to, 0.42f * scale, tint_of(*v), 1.0f);
            }
        }
        draw_machine(sprite, base, e.pos, scale, e.facing, 1.0f, SDL_BLENDMODE_BLEND);
        if (stand_in) {
            const Tint3 c = tint_of(*v);
            SDL_SetTextureColorModFloat(atlas_.get(), c.r, c.g, c.b);
            draw_machine(sprite, base, e.pos, scale, e.facing, 0.55f, SDL_BLENDMODE_ADD);  // its colour, over the hull
            SDL_SetTextureColorModFloat(atlas_.get(), 1.0f, 1.0f, 1.0f);
        } else if (e.kind == EnemyKind::Mine && e.variant == EnemyVariant::Seeker) {
            draw_tinted("fx_glow", e.pos, 1.3f, tint_of(*v), 0.55f);  // a lamp the plain ones don't have
        }
        if (e.hit_flash > 0.0f) {
            draw_machine(sprite, base, e.pos, scale, e.facing, 0.6f, SDL_BLENDMODE_ADD);
        }
        if (e.kind == EnemyKind::Mine && e.age >= World::kMineArmSeconds) {
            // Armed: a red blink that quickens until it bursts.
            // The blink rate climbs from 4 to 14 Hz: the phase is the integral of that rate.
            const float u = e.age - World::kMineArmSeconds;
            const float k = u / (World::kMineFuseSeconds - World::kMineArmSeconds);
            if (std::fmod(u * (4.0f + 5.0f * k), 1.0f) < 0.5f) {
                draw_tinted("fx_glow", e.pos, 1.4f + 0.8f * k, {1.0f, 0.25f, 0.15f}, 0.9f);
            }
        } else if (e.kind == EnemyKind::Warden && e.shield > 0.0f) {
            // fx_shield's ends sit 3 below its top edge, and it is 44 tall: line its ends up
            // with the game's arc, which ends 19 ahead of the warden.
            const float flash = e.shield_flash / World::kWardenShieldFlashSeconds;
            const float shimmer = 0.85f + 0.15f * std::sin(time_seconds * 6.0f + e.anchor_x);
            draw_sprite("fx_shield", e.pos + e.forward() * (19.0f - 3.0f + 22.0f), 1.0f,
                        (e.facing - Enemy::kDown) * kDegrees, std::min(0.7f * shimmer + 0.5f * flash, 1.0f),
                        SDL_BLENDMODE_ADD);
        }
    }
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
        if (e.kind == EnemyKind::Mine || !e.targetable()) {
            continue;  // any hit defuses a mine
        }
        const float w = std::clamp(e.radius() * 1.7f, 24.0f, 72.0f);
        const float h = e.elite ? 5.0f : 3.0f;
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
