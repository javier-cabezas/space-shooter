// Draws Blackout: Kane's relay with its cables, the ring round its core, the three locks, and the surge.

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
constexpr float kDegrees = 360.0f / kTurn;
constexpr float kCoreScale = Relay::kCoreRadius / 34.0f;  // it was drawn smaller

/// The colour of each circuit.
constexpr std::array<Renderer::Tint3, Relay::kCircuits> kPaint{{{0.30f, 0.85f, 1.0f}, {1.0f, 0.72f, 0.25f}, {0.95f, 0.45f, 0.95f}}};

SDL_FColor faded(Renderer::Tint3 t, float alpha) { return {t.r, t.g, t.b, alpha}; }

}  // namespace

void Renderer::draw_cable(const Relay& r, int circuit, float time_seconds) {
    // From its fuse up to a rail of its own, and along that to both guns.
    const Tint3 paint = kPaint[static_cast<std::size_t>(circuit)];
    const bool live = r.circuits[static_cast<std::size_t>(circuit)].live() && !r.finished(circuit) && r.dark <= 0.0f;
    const Vec2 fuse = r.fuse_pos(circuit);
    const float rail = 279.0f + 13.0f * static_cast<float>(circuit);
    for (int i = 0; i < Relay::kGuns; ++i) {
        if (Relay::kGunOf[static_cast<std::size_t>(i)] != circuit || r.guns[static_cast<std::size_t>(i)].gone()) {
            continue;
        }
        const Vec2 gun = Relay::gun_pos(i) + Vec2{0.0f, 22.0f};
        const std::array<Vec2, 4> way{fuse - Vec2{0.0f, 14.0f}, Vec2{fuse.x, rail}, Vec2{gun.x, rail}, gun};
        for (std::size_t k = 1; k < way.size(); ++k) {
            thick_line(way[k - 1], way[k], 7.5f, {0.03f, 0.03f, 0.05f, 1.0f});
        }
        for (std::size_t k = 1; k < way.size(); ++k) {
            thick_line(way[k - 1], way[k], 3.4f, live ? faded(paint, 0.95f) : faded({paint.r * 0.28f, paint.g * 0.28f, paint.b * 0.28f}, 1.0f));
        }
        if (!live) {
            continue;
        }
        float whole = 0.0f;
        for (std::size_t k = 1; k < way.size(); ++k) {
            whole += (way[k] - way[k - 1]).length();
        }
        // What goes through it, always from the fuse to the gun.
        for (float at = wrap(time_seconds * 150.0f, 62.0f); at < whole; at += 62.0f) {
            float left = at;
            for (std::size_t k = 1; k < way.size(); ++k) {
                const Vec2 leg = way[k] - way[k - 1];
                if (left <= leg.length()) {
                    draw_tinted("fx_glow", way[k - 1] + leg.normalized() * left, 0.55f, {0.5f + 0.5f * paint.r, 0.5f + 0.5f * paint.g, 0.5f + 0.5f * paint.b}, 0.85f);
                    break;
                }
                left -= leg.length();
            }
        }
    }
}

void Renderer::draw_fuses(const Relay& r, float time_seconds) {
    for (int i = 0; i < Relay::kCircuits * Circuit::kSockets; ++i) {
        draw_model("relay_socket", Relay::socket_pos(i), 0.0f, {.tint = r.dark > 0.0f ? Tint3{0.4f, 0.4f, 0.45f} : Tint3{0.8f, 0.8f, 0.85f}});
    }
    for (int c = 0; c < Relay::kCircuits; ++c) {
        draw_cable(r, c, time_seconds);
    }
    for (int c = 0; c < Relay::kCircuits; ++c) {
        const Circuit& circuit = r.circuits[static_cast<std::size_t>(c)];
        if (!circuit.live() || r.finished(c)) {
            continue;
        }
        const Tint3 paint = kPaint[static_cast<std::size_t>(c)];
        const Vec2 at = r.fuse_pos(c);
        const float beat = 0.8f + 0.2f * std::sin(time_seconds * 11.0f + at.x);
        draw_tinted("fx_glow", at, 3.0f * beat, paint, 0.75f);
        draw_model("relay_fuse", at, 0.0f, {.tint = {0.35f + 0.65f * paint.r, 0.35f + 0.65f * paint.g, 0.35f + 0.65f * paint.b}});
        if (circuit.fuse_flash > 0.0f) {
            draw_model("relay_fuse", at, 0.0f, {.alpha = 0.7f, .blend = SDL_BLENDMODE_ADD});
        }
        // Shoot here.
        draw_ring(at, Circuit::kFuseRadius + 7.0f + 3.0f * beat, 2.0f, faded(paint, 0.8f));
    }
    for (int i = 0; i < Relay::kGuns; ++i) {
        const RelayGun& gun = r.guns[static_cast<std::size_t>(i)];
        const Vec2 at = Relay::gun_pos(i);
        if (gun.gone()) {
            draw_model("relay_gun_wreck", at, 0.0f);
            draw_tinted("fx_glow", at, 1.2f + 0.2f * std::sin(time_seconds * 7.0f + at.x), {1.0f, 0.45f, 0.15f}, 0.45f);
            continue;
        }
        const bool live = r.powered(i);
        const Tint3 paint = kPaint[static_cast<std::size_t>(Relay::kGunOf[static_cast<std::size_t>(i)])];
        const float shade = live ? 1.0f : 0.55f;
        if (live) {
            draw_tinted("fx_glow", at, 3.6f, paint, 0.45f);
        }
        draw_model("relay_gun", at, gun.facing * kDegrees, {.tint = {shade, shade, shade}});
        if (gun.flash > 0.0f) {
            draw_model("relay_gun", at, gun.facing * kDegrees, {.alpha = 0.7f, .blend = SDL_BLENDMODE_ADD});
        }
        if (live) {
            // Lit all round: not yet.
            draw_ring(at, RelayGun::kRadius + 5.0f, 2.2f, faded(paint, 0.55f + 0.45f * r.load));
        } else {
            const float left = r.circuits[static_cast<std::size_t>(Relay::kGunOf[static_cast<std::size_t>(i)])].dark / Circuit::kDarkSeconds;
            draw_ring(at, RelayGun::kRadius + 7.0f, 1.2f, {1.0f, 0.9f, 0.5f, 0.3f});
            draw_arc(at, RelayGun::kRadius + 7.0f, 3.4f, left, {1.0f, 0.88f, 0.45f, left < 0.3f ? 0.5f + 0.5f * std::sin(time_seconds * 20.0f) : 0.95f});
        }
    }
}

void Renderer::draw_plates(std::string_view name, float turned, int places, unsigned plates, unsigned live, float load, float time_seconds, float alpha) {
    const Model* model = find_model(name);
    if (model == nullptr) {
        return;
    }
    for (int i = 0; i < places; ++i) {
        const auto bit = static_cast<unsigned>(i);
        if (((plates >> bit) & 1U) == 0) {
            continue;
        }
        const float turn = (turned + kTurn * static_cast<float>(i) / static_cast<float>(places)) * kDegrees;
        const bool lit = ((live >> bit) & 1U) != 0;
        draw_model(name, Relay::kRing, turn, {.alpha = alpha, .tint = lit ? Tint3{1.0f, 0.75f, 0.65f} : Tint3{0.92f, 0.95f, 1.0f}});
        if (lit) {
            const float beat = 0.55f + 0.25f * std::sin(time_seconds * 12.0f) + 0.6f * load;
            draw_model(name, Relay::kRing, turn, {.alpha = std::min(beat, 1.0f), .tint = {1.0f, 0.35f, 0.2f}, .blend = SDL_BLENDMODE_ADD});
            const float middle = turned + kTurn * (static_cast<float>(i) + 0.5f) / static_cast<float>(places);
            for (const float off : {-0.2f, 0.0f, 0.2f}) {
                const float a = middle + off;
                draw_tinted("fx_glow", Relay::kRing + Vec2{std::sin(a), -std::cos(a)} * Relay::kOuter, 1.9f, {1.0f, 0.35f, 0.2f}, 0.55f);
            }
        }
    }
}

void Renderer::draw_ring_core(const Relay& r, float time_seconds) {
    const Vec2 at = Relay::kRing;
    const bool out = r.phase >= Relay::kPhases;
    const float inside = std::clamp(r.inside / Relay::kInsideSeconds, 0.0f, 1.0f);
    if (inside > 0.0f) {
        // It fills up while a ship is in there.
        const float warn = r.inside > Relay::kInsideWarn ? 0.5f + 0.5f * std::sin(time_seconds * 30.0f) : 0.0f;
        fill_circle(at, Relay::kOuter * inside, {0.35f, 0.75f, 1.0f, 0.12f + 0.18f * warn});
        draw_ring(at, Relay::kOuter * inside, 2.5f, {0.6f, 0.9f, 1.0f, 0.75f});
    }
    if (!out) {
        const float beat = 0.9f + 0.1f * std::sin(time_seconds * 9.0f);
        draw_tinted("fx_glow", at, 6.0f * beat, {0.35f, 0.75f, 1.0f}, 0.8f);
    }
    draw_model("relay_core", at, 0.0f, {.scale = kCoreScale, .tint = out ? Tint3{0.25f, 0.25f, 0.28f} : Tint3{1.0f, 1.0f, 1.0f}});
    if (r.core_flash > 0.0f && !out) {
        draw_model("relay_core", at, 0.0f, {.scale = kCoreScale, .alpha = 0.6f, .blend = SDL_BLENDMODE_ADD});
    }
    draw_plates("relay_plate_inner", r.inner, Relay::kInnerPlates, r.plates(true), 0U, 0.0f, time_seconds, 1.0f - 0.7f * r.settle / Relay::kSettleSeconds);  // it comes out of the core
    draw_plates("relay_plate", r.outer, Relay::kOuterPlates, r.plates(false), r.live_plates(), r.load, time_seconds);
}

void Renderer::draw_locks(const Relay& r, float time_seconds) {
    const bool open = r.open > 0.0f;
    const bool out = r.dark > 0.0f;
    const Vec2 at = Relay::kCore;
    if (open) {
        draw_tinted("fx_glow", at, 6.5f + 0.6f * std::sin(time_seconds * 12.0f), {0.35f, 0.75f, 1.0f}, 0.9f);
    }
    draw_model("relay_core", at, 0.0f, {.scale = kCoreScale, .tint = out ? Tint3{0.25f, 0.25f, 0.28f} : Tint3{1.0f, 1.0f, 1.0f}});
    if (r.core_flash > 0.0f && !out) {
        draw_model("relay_core", at, 0.0f, {.scale = kCoreScale, .alpha = 0.6f, .blend = SDL_BLENDMODE_ADD});
    }
    // The lids slide apart in the first moment, and are back as it shuts.
    const float apart = open ? 50.0f * std::min({(Relay::kOpenSeconds - r.open) / 0.3f, r.open / 0.4f, 1.0f}) : 0.0f;
    if (!out) {
        draw_model("relay_lid_left", at - Vec2{apart, 0.0f}, 0.0f, {.scale = kCoreScale});
        draw_model("relay_lid_right", at + Vec2{apart, 0.0f}, 0.0f, {.scale = kCoreScale});
        if (!open) {
            draw_ring(at, Relay::kCoreRadius + 3.0f, 2.5f, {1.0f, 0.4f, 0.25f, 0.5f + 0.5f * r.load});
        } else {
            draw_arc(at, Relay::kCoreRadius + 14.0f, 4.0f, r.open / Relay::kOpenSeconds, {1.0f, 0.88f, 0.45f, 1.0f});
        }
    }
    for (int i = 0; i < 3; ++i) {
        const RelayLock& lock = r.locks[static_cast<std::size_t>(i)];
        const Vec2 on = r.lock_pos(i);
        const bool gone = lock.broken() || open || out;
        // The bolt that it holds.
        thick_line(on - Vec2{0.0f, 18.0f}, at + (on - at).normalized() * 72.0f, 9.0f, {0.03f, 0.03f, 0.05f, 1.0f});
        thick_line(on - Vec2{0.0f, 18.0f}, at + (on - at).normalized() * 72.0f, 5.0f, gone ? SDL_FColor{0.20f, 0.23f, 0.28f, 1.0f} : SDL_FColor{0.45f, 0.85f, 1.0f, 1.0f});
        if (gone) {
            draw_model("relay_lock_broken", on);
            if (!open && !out) {
                const float left = lock.mend / Relay::kMendSeconds[static_cast<std::size_t>(std::min(r.phase, 2))];
                draw_arc(on, RelayLock::kRadius + 8.0f, 3.6f, left, {1.0f, 0.88f, 0.45f, left < 0.35f ? 0.5f + 0.5f * std::sin(time_seconds * 20.0f) : 0.95f});
            }
            continue;
        }
        draw_tinted("fx_glow", on, 2.6f, {0.35f, 0.8f, 1.0f}, 0.6f);
        draw_model("relay_lock", on);
        if (lock.flash > 0.0f) {
            draw_model("relay_lock", on, 0.0f, {.alpha = 0.7f, .blend = SDL_BLENDMODE_ADD});
        }
        draw_ring(on, RelayLock::kRadius + 8.0f, 2.0f, {0.45f, 0.9f, 1.0f, 0.55f + 0.3f * std::sin(time_seconds * 6.0f)});
    }
}

void Renderer::draw_relay(const MissionState& m, float time_seconds) {
    const Relay& r = m.relay;
    const float fade = r.dark > 0.0f ? std::clamp(1.0f - r.dark / 0.6f, 0.3f, 1.0f) : 0.78f;
    const bool won = m.outcome == MissionState::Outcome::Won;
    const float shade = won ? 0.25f : fade;
    const Tint3 tint{shade, shade, shade * 1.05f};
    switch (m.relay_plan()->stage) {
        case RelayStage::Fuses:
            draw_model("relay_body_fuses", {300.0f, 180.0f}, 0.0f, {.tint = tint});
            draw_fuses(r, time_seconds);
            break;
        case RelayStage::Ring:
            draw_model("relay_body_ring", {300.0f, 235.0f}, 0.0f, {.tint = tint});
            draw_ring_core(r, time_seconds);
            break;
        case RelayStage::Core:
            draw_model("relay_body_core", {300.0f, 190.0f}, 0.0f, {.tint = tint});
            draw_locks(r, time_seconds);
            break;
    }
    if (r.dark > 0.0f && !won) {
        // Sparks from what is left of it.
        for (int i = 0; i < 9; ++i) {
            const float n = static_cast<float>(i);
            const float beat = wrap(time_seconds * 1.7f + n * 0.37f, 1.0f);
            const Vec2 at{30.0f + 540.0f * wrap(n * 0.618f + std::floor(time_seconds * 1.7f + n * 0.37f) * 0.27f, 1.0f), 70.0f + 230.0f * wrap(n * 0.41f, 1.0f)};
            draw_tinted("fx_glow", at, 2.4f * (1.0f - beat), {1.0f, 0.6f, 0.25f}, 1.0f - beat);
        }
    }
}

void Renderer::draw_surges(const Relay& r, float time_seconds) {
    for (const PowerSurge& s : r.waves) {
        const float left = s.gap_x - PowerSurge::kGapHalf;
        const float right = s.gap_x + PowerSurge::kGapHalf;
        const bool coming = s.age < PowerSurge::kWarnSeconds;
        // Where to be, all the way down.
        const float beat = 0.6f + 0.4f * std::sin(time_seconds * 14.0f);
        SDL_SetRenderDrawColorFloat(sdl_, 0.4f, 1.0f, 0.7f, 0.10f + 0.05f * beat);
        const SDL_FRect safe{left, s.y, right - left, World::kHeight - s.y};
        SDL_RenderFillRect(sdl_, &safe);
        for (const float x : {left, right}) {
            thick_line({x, s.y}, {x, World::kHeight}, 2.0f, {0.5f, 1.0f, 0.75f, 0.45f + 0.3f * beat});
        }
        const float strength = coming ? 0.25f + 0.35f * s.age / PowerSurge::kWarnSeconds : 1.0f;
        for (const auto& [from, to] : {std::pair{0.0f, left}, std::pair{right, World::kWidth}}) {
            // A jagged line that is never the same twice.
            for (int strand = 0; strand < (coming ? 1 : 3); ++strand) {
                Vec2 last{from, s.y};
                const auto steps = std::max(static_cast<int>((to - from) / 16.0f), 1);
                for (int i = 1; i <= steps; ++i) {
                    const float k = static_cast<float>(i) / static_cast<float>(steps);
                    const float n = static_cast<float>(i * 13 + strand * 71) + std::floor(time_seconds * 30.0f) * 7.31f;
                    const Vec2 at{lerp(from, to, k), s.y + (i == steps ? 0.0f : (wrap(std::sin(n * 12.9898f) * 4375.85f, 1.0f) - 0.5f) * 30.0f)};
                    thick_line(last, at, 7.0f, {0.3f, 0.6f, 1.0f, 0.28f * strength});
                    thick_line(last, at, 2.4f, {0.85f, 0.95f, 1.0f, 0.95f * strength});
                    last = at;
                }
            }
            if (!coming) {
                for (const float x : {from, to}) {
                    draw_tinted("fx_glow", {x, s.y}, 3.0f, {0.4f, 0.75f, 1.0f}, 0.9f);
                }
            }
        }
    }
}

}  // namespace shooter
