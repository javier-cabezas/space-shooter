// Draws Keeping Count: Kane's beacons and his messengers, the mast at the end of the lane, and the race with Tanaka.

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

void Renderer::draw_beacon(const LaneThing& t, float time_seconds) {
    // It calls: rings go out from it, and its lamp goes round.
    const float beat = wrap(time_seconds * 0.8f + t.anchor_x * 0.013f, 1.0f);
    draw_ring(t.pos, 18.0f + 34.0f * beat, 2.0f, {1.0f, 0.42f, 0.28f, 0.55f * (1.0f - beat)});
    draw_model("beacon", t.pos);
    const float blink = 0.55f + 0.45f * std::sin(time_seconds * 8.0f + t.anchor_x);
    draw_tinted("fx_glow", t.pos, 2.6f + 0.8f * blink, {1.0f, 0.32f, 0.2f}, 0.45f + 0.35f * blink);
    if (t.flash > 0.0f) {
        draw_model("beacon", t.pos, 0.0f, {.alpha = 0.7f * t.flash / LaneThing::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
    }
    if (t.hp < LaneThing::kBeaconHp) {
        draw_ship_bar(t.pos + Vec2{0.0f, 32.0f}, 38.0f, t.hp / LaneThing::kBeaconHp);
    }
}

void Renderer::draw_mast_lamp(const LaneThing& t, float time_seconds) {
    const bool open = t.open();
    const std::string_view name = open ? "mast_lamp_open" : "mast_lamp_shut";
    draw_model(name, t.pos);
    if (open) {
        const float pulse = 0.5f + 0.5f * std::sin(time_seconds * 7.0f + t.anchor_x);
        draw_tinted("fx_glow", t.pos, 4.2f, {1.0f, 0.72f, 0.34f}, 0.45f + 0.15f * pulse);
        draw_ring(t.pos, 30.0f + 2.0f * pulse, 2.0f, {1.0f, 0.85f, 0.5f, 0.8f});
    }
    if (t.flash > 0.0f) {
        draw_model(name, t.pos, 0.0f, {.alpha = 0.6f * t.flash / LaneThing::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
    }
    draw_ship_bar(t.pos + Vec2{0.0f, 36.0f}, 44.0f, t.hp / LaneThing::kLampHp);
}

void Renderer::draw_runner(const LaneThing& t, float time_seconds) {
    const float flicker = 0.85f + 0.15f * std::sin(time_seconds * 51.0f);
    const Vec2 jet = t.pos + Vec2{0.0f, 27.0f};
    draw_tinted("fx_glow", jet, 2.0f * flicker, {1.0f, 0.75f, 0.4f}, 0.95f);
    draw_tinted("fx_glow", jet + Vec2{0.0f, 15.0f}, 1.5f * flicker, {1.0f, 0.45f, 0.2f}, 0.7f);
    if (const Model* model = find_model("runner")) {
        // One frame for each bank, from the most to the left to the most to the right.
        const int banks = model->sheet.banks;
        const float level = (1.0f + std::clamp(t.angle / 26.0f, -1.0f, 1.0f)) * 0.5f * static_cast<float>(banks - 1);
        draw_model_between(*model, 0, banks, level, t.pos, {});
        if (t.flash > 0.0f) {
            draw_model_between(*model, 0, banks, level, t.pos,
                               {.alpha = 0.7f * t.flash / LaneThing::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
        }
    }
    const float blink = std::fmod(time_seconds * 4.0f, 1.0f) < 0.5f ? 1.0f : 0.25f;
    draw_tinted("fx_glow", t.pos + Vec2{0.0f, 13.0f}, 1.6f, {1.0f, 0.25f, 0.2f}, blink);
    draw_ship_bar(t.pos + Vec2{0.0f, -34.0f}, 42.0f, t.hp / LaneThing::kRunnerHp);
}

void Renderer::draw_mast(const MissionState& m) {
    if (!m.last_leg() || m.heat() == nullptr) {
        return;
    }
    const float y = m.lane.mast_y(m.spec->lane.back());
    if (y < -90.0f) {
        return;
    }
    // Dark, with only the wreck of it left, once it is won.
    const float lit = m.outcome == MissionState::Outcome::Won ? 0.42f : 0.8f;
    draw_model("mast", {World::kWidth * 0.5f, y}, 0.0f, {.tint = {lit, lit, lit * 1.05f}});
}

void Renderer::draw_race(const MissionState& m, float time_seconds) {
    const BeaconRace& r = m.race;
    if (m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    if (const Wingman* tanaka = m.wingman(Wing::Tanaka); tanaka != nullptr && m.lane.pace() > 0.2f) {
        // Her wake, for as far as there is something to be had from it.
        const float on = m.lane.wake;
        for (int i = 0; i < 9; ++i) {
            const float down = wrap(static_cast<float>(i) / 9.0f + time_seconds * 1.5f, 1.0f);
            const float a = (0.34f + 0.5f * on) * (1.0f - down) * std::min(down * 6.0f, 1.0f);
            const Vec2 at = tanaka->pos + Vec2{0.0f, BeaconRace::kWakeNear + (BeaconRace::kWakeFar - BeaconRace::kWakeNear) * down};
            const float half = 11.0f + (BeaconRace::kWakeHalf - 11.0f) * down;
            const SDL_FColor c{0.5f, 0.9f, 1.0f, a};
            thick_line(at + Vec2{-half, 9.0f}, at + Vec2{-half * 0.45f, 0.0f}, 2.4f, c);
            thick_line(at + Vec2{half, 9.0f}, at + Vec2{half * 0.45f, 0.0f}, 2.4f, c);
        }
    }
    if (r.warning > 0.0f && std::fmod(time_seconds * 6.0f, 1.0f) < 0.6f) {
        // A messenger is about to come by from below.
        const Vec2 at{r.runner_x, World::kHeight - 74.0f};
        const SDL_FColor c{1.0f, 0.4f, 0.25f, 1.0f};
        draw_tinted("fx_glow", at, 2.4f, {1.0f, 0.35f, 0.2f}, 0.6f);
        for (const float y : {0.0f, 11.0f}) {
            thick_line(at + Vec2{-12.0f, y + 6.0f}, at + Vec2{0.0f, y - 6.0f}, 4.0f, c);
            thick_line(at + Vec2{12.0f, y + 6.0f}, at + Vec2{0.0f, y - 6.0f}, 4.0f, c);
        }
    }
}

void Renderer::draw_race_score(const MissionState& m, float left, float right) {
    // How many each has put out in this heat, on both sides of the time, and beside them the heats that they won.
    const BeaconRace& r = m.race;
    constexpr SDL_Color kYou{150, 255, 180, 255};
    constexpr SDL_Color kHer{255, 214, 100, 255};
    constexpr SDL_Color kBehind{186, 190, 196, 235};
    constexpr float kPixel = 2.6f;
    constexpr float kName = 1.2f;
    constexpr float kTop = 78.0f;
    constexpr float kNameTop = 86.0f;  // below the experience bar at the left
    constexpr float kIn = 48.0f;  // from the edge to the number
    const auto width = [](std::string_view text, float pixel) { return (static_cast<float>(text.size()) * 6.0f - 1.0f) * pixel; };
    const auto pips = [&](float x, float way, int won, SDL_Color color) {
        for (int i = 0; i < BeaconRace::kToWin; ++i) {
            const SDL_FRect pip{x + way * static_cast<float>(i) * 10.0f, kNameTop + 10.5f, 7.0f, 5.5f};
            const SDL_Color c = i < won ? color : SDL_Color{140, 142, 158, 210};
            SDL_SetRenderDrawColor(sdl_, c.r, c.g, c.b, c.a);
            i < won ? SDL_RenderFillRect(sdl_, &pip) : SDL_RenderRect(sdl_, &pip);
        }
    };
    draw_text("YOU", {left, kNameTop}, kName, {205, 220, 214, 235});
    pips(left, 1.0f, r.won(), kYou);
    draw_text(std::format("{}", r.own), {left + kIn, kTop}, kPixel, r.own >= r.hers ? kYou : kBehind);
    draw_text("TANAKA", {right - width("TANAKA", kName), kNameTop}, kName, {220, 212, 194, 235});
    pips(right - 7.0f, -1.0f, r.lost(), kHer);
    const std::string hers = std::format("{}", r.hers);
    draw_text(hers, {right - kIn - width(hers, kPixel), kTop}, kPixel, r.hers >= r.own ? kHer : kBehind);
}

}  // namespace shooter
