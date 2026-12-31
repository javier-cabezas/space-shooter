// Draws Straight Through: the freighters, how close to stay to them, and Kane's toll gate with its curtain.

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "game/mission.hpp"
#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
constexpr std::array<std::string_view, Convoy::kShips> kFreighters{"freighter_bear", "freighter_flour", "freighter_water"};
constexpr std::array<std::string_view, Convoy::kShips> kLameFreighters{"freighter_bear", "freighter_flour_lame", "freighter_water_lame"};

}  // namespace

void Renderer::draw_toll_gate(const TollGate& gate, float time_seconds) {
    // The halves draw apart as the last gun goes.
    const float apart = std::min(gate.open / 1.2f, 1.0f);
    const float slide = 330.0f * apart * apart * (3.0f - 2.0f * apart);
    draw_model("toll_bar_left", {150.0f - slide, gate.y});
    draw_model("toll_bar_right", {450.0f + slide, gate.y});
    for (int i = 0; i < TollGate::kGuns; ++i) {
        const TollGate::Gun& gun = gate.guns[static_cast<std::size_t>(i)];
        const Vec2 at = gate.gun_pos(i) + Vec2{i < 2 ? -slide : slide, 0.0f};
        if (gun.gone()) {
            draw_model("toll_gun_wreck", at);
            draw_tinted("fx_glow", at, 1.2f + 0.2f * std::sin(time_seconds * 7.0f + at.x), {1.0f, 0.45f, 0.15f}, 0.45f);
            continue;
        }
        draw_model("toll_gun", at, gun.facing * 360.0f / kTurn);
        if (gun.flash > 0.0f) {
            draw_model("toll_gun", at, gun.facing * 360.0f / kTurn, {.alpha = 0.7f, .blend = SDL_BLENDMODE_ADD});
        }
    }
    if (!gate.shut()) {
        return;
    }
    // The curtain: faint folds that hang from the bar, and a bright hem where shots end.
    const float low = gate.curtain();
    constexpr int kFolds = 40;
    for (int i = 0; i < kFolds; ++i) {
        const float x = World::kWidth * static_cast<float>(i) / kFolds;
        const float wave = 0.5f + 0.5f * std::sin(static_cast<float>(i) * 1.3f + time_seconds * 2.1f) * std::sin(static_cast<float>(i) * 0.37f - time_seconds * 1.4f);
        SDL_SetRenderDrawColorFloat(sdl_, 1.0f, 0.62f, 0.25f, 0.03f + 0.07f * wave);
        const SDL_FRect fold{x, gate.y + 24.0f, World::kWidth / kFolds, low - gate.y - 24.0f};
        SDL_RenderFillRect(sdl_, &fold);
    }
    const auto hem = [&](float x) { return Vec2{x, low + 3.0f * std::sin(x * 0.05f + time_seconds * 4.0f)}; };
    for (float x = 0.0f; x < World::kWidth; x += 20.0f) {
        thick_line(hem(x), hem(x + 20.0f), 8.0f, {1.0f, 0.55f, 0.20f, 0.22f});
        thick_line(hem(x), hem(x + 20.0f), 2.4f, {1.0f, 0.85f, 0.55f, 0.9f});
    }
}

void Renderer::draw_near_ring(const Convoy& c, Vec2 ship, float time_seconds) {
    // Dashes that go round while they are moving. They stand still for a gate, and turn red when the ship is too far away.
    const Vec2 at = c.middle();
    const bool waiting = c.alone > 0.0f && !c.at_gate(ship);
    const float beat = 0.5f + 0.5f * std::sin(time_seconds * 7.0f);
    const SDL_FColor colour = waiting ? SDL_FColor{1.0f, 0.45f, 0.25f, 0.45f + 0.4f * beat} : c.moving ? SDL_FColor{0.45f, 1.0f, 0.75f, 0.32f} : SDL_FColor{1.0f, 0.88f, 0.45f, 0.45f};
    constexpr int kDashes = 36;
    const float turned = c.moving ? time_seconds * 0.25f : 0.0f;
    for (int i = 0; i < kDashes; ++i) {
        const float a = turned + kTurn * static_cast<float>(i) / kDashes;
        const float b = a + kTurn * 0.55f / kDashes;
        thick_line(at + Vec2{std::sin(a), -std::cos(a)} * c.near(), at + Vec2{std::sin(b), -std::cos(b)} * c.near(), waiting ? 3.0f : 2.0f, colour);
    }
}

void Renderer::draw_convoy(const MissionState& m, Vec2 ship, float time_seconds) {
    const Convoy& c = m.convoy;
    const bool flying = m.outcome == MissionState::Outcome::Flying;
    if (c.gate) {
        draw_toll_gate(*c.gate, time_seconds);
    }
    if (flying) {
        draw_near_ring(c, ship, time_seconds);
    }
    for (int i = 0; i < Convoy::kShips; ++i) {
        const Freighter& f = c.ships[static_cast<std::size_t>(i)];
        if (f.lost || f.pos.y < -80.0f || f.pos.y > World::kHeight + 80.0f) {
            continue;
        }
        const bool lame = i == c.lame;
        const bool burning = c.moving || !flying || f.vel.length() > 20.0f;
        // Their engines, low while they wait.
        for (const float side : {-21.5f, 21.5f}) {
            if ((lame && side > 0.0f) || (lame && c.stall > 0.0f)) {
                continue;
            }
            const float flicker = 0.85f + 0.15f * std::sin(time_seconds * 31.0f + side + f.pos.x);
            draw_tinted("fx_glow", f.pos + Vec2{side, burning ? 50.0f : 47.0f}, (burning ? 1.7f : 0.8f) * flicker, {0.45f, 0.75f, 1.0f}, 0.85f);
        }
        draw_model(lame ? kLameFreighters[static_cast<std::size_t>(i)] : kFreighters[static_cast<std::size_t>(i)], f.pos, 0.0f, {.bank = std::clamp(f.vel.x / 70.0f, -1.0f, 1.0f)});
        if (f.flash > 0.0f) {
            draw_model(lame ? kLameFreighters[static_cast<std::size_t>(i)] : kFreighters[static_cast<std::size_t>(i)], f.pos, 0.0f,
                       {.bank = std::clamp(f.vel.x / 70.0f, -1.0f, 1.0f), .alpha = 0.55f, .blend = SDL_BLENDMODE_ADD});
        }
        const float left = f.hull / f.whole;
        if (lame || left < 0.35f) {
            // Smoke, and flames when it is bad.
            for (int k = 0; k < 7; ++k) {
                const float t = wrap(time_seconds * 0.7f + static_cast<float>(k) / 7.0f, 1.0f);
                const Vec2 at = f.pos + Vec2{14.0f + 9.0f * std::sin(static_cast<float>(k) * 2.4f + time_seconds), 24.0f + 78.0f * t};
                draw_tinted("fx_glow", at, 0.7f + 2.2f * t, t < 0.25f ? Tint3{1.0f, 0.5f, 0.2f} : Tint3{0.42f, 0.42f, 0.46f}, 0.45f * (1.0f - t));
            }
        }
        if (flying) {
            draw_ship_bar(f.pos + Vec2{0.0f, 66.0f}, 50.0f, left);
        }
    }
}

}  // namespace shooter
