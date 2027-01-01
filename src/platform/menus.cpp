// Menu screens: title, pause, game over, options and controls, plus the button prompts.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>

#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr SDL_Color kText{235, 225, 205, 255};
constexpr SDL_Color kDimText{165, 160, 150, 255};
constexpr SDL_Color kHighlight{255, 196, 128, 255};
constexpr SDL_Color kTitle{255, 214, 160, 255};
constexpr SDL_Color kBetter{120, 220, 120, 255};
constexpr float kMenuPixel = 3.0f;
constexpr float kPromptPixel = 2.0f;

constexpr SDL_FColor fcolor(int r, int g, int b, float a = 1.0f) {
    return {static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f, static_cast<float>(b) / 255.0f, a};
}

/// Seconds as minutes and seconds: 2:05.
std::string clock_text(int seconds) { return std::format("{}:{:02}", seconds / 60, seconds % 60); }

/// The glyph on a mission's marker.
std::string_view kind_icon(MissionKind kind) {
    switch (kind) {
        case MissionKind::Waves: return "kind_waves";
        case MissionKind::Defend: return "kind_defend";
        case MissionKind::Catch: return "kind_catch";
        case MissionKind::Hold: return "kind_hold";
        case MissionKind::Race: return "kind_race";
        case MissionKind::Boss: return "kind_boss";
    }
    return "kind_waves";
}

float text_width(std::string_view text, float pixel) {
    return text.empty() ? 0.0f : (static_cast<float>(text.size()) * 6.0f - 1.0f) * pixel;
}

/// `pixel`, or as much smaller as `text` needs to fit in `width`.
float fit_pixel(std::string_view text, float pixel, float width) {
    return std::min(pixel, width / std::max(text_width(text, 1.0f), 1.0f));
}

using Family = Prompts::Family;
using PB = Renderer::PromptButton;

/// Keyboard key shown for each prompt (the first of its keys).
std::string_view key_name(PB b) {
    switch (b) {
        case PB::Confirm: return "ENTER";
        case PB::Back: return "ESC";
        case PB::Fire: return "SPACE";
        case PB::Special: return "SHIFT";
        case PB::Bomb: return "CTRL";
        case PB::Cargo: return "I";
        case PB::Pause: return "ESC";
        case PB::Move: return "WASD";
        case PB::Aim: return "MOUSE";
    }
    return "";
}

std::string_view pause_name(Family f) {
    switch (f) {
        case Family::Xbox: return "MENU";
        case Family::PlayStation: return "OPTIONS";
        case Family::Nintendo: return "+";
        case Family::Generic: return "START";
    }
    return "START";
}

std::string_view trigger_name(PB b, Family f) {
    const bool ps = f == Family::PlayStation;
    const bool nin = f == Family::Nintendo;
    switch (b) {
        case PB::Fire: return ps ? "R2" : (nin ? "ZR" : "RT");
        case PB::Special: return ps ? "L2" : (nin ? "ZL" : "LT");
        case PB::Bomb: return ps ? "R1" : (nin ? "R" : "RB");
        case PB::Cargo: return ps ? "L1" : (nin ? "L" : "LB");
        default: return "";
    }
}

/// The face button behind a prompt, as printed on the pad in use.
SDL_GamepadButtonLabel face_label(PB b, const Prompts& p) {
    switch (b) {
        case PB::Confirm:
        case PB::Fire: return p.south;
        case PB::Back:
        case PB::Special: return p.east;
        case PB::Bomb: return p.north;
        default: return SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
    }
}

SDL_FColor face_color(SDL_GamepadButtonLabel l, Family f) {
    if (f == Family::Nintendo || f == Family::Generic) {
        return fcolor(225, 225, 230);  // these pads print the letters without colours
    }
    switch (l) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return fcolor(110, 205, 95);
        case SDL_GAMEPAD_BUTTON_LABEL_B: return fcolor(235, 90, 80);
        case SDL_GAMEPAD_BUTTON_LABEL_X: return fcolor(80, 150, 245);
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return fcolor(240, 200, 70);
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return fcolor(125, 165, 255);
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return fcolor(255, 110, 110);
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return fcolor(235, 145, 215);
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return fcolor(85, 215, 175);
        default: return fcolor(225, 225, 230);
    }
}

std::string_view face_letter(SDL_GamepadButtonLabel l) {
    switch (l) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
        case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
        case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
        default: return "";
    }
}

SDL_Color to_sdl(SDL_FColor c) { return {to_byte(c.r), to_byte(c.g), to_byte(c.b), to_byte(c.a)}; }

constexpr float kFaceRadius = 11.0f;
constexpr float kCapHeight = 20.0f;

}  // namespace

// ---------------------------------------------------------------- primitives

void Renderer::fill_circle(Vec2 c, float r, SDL_FColor color) {
    constexpr int kSegments = 24;
    std::array<SDL_Vertex, kSegments + 1> v{};
    v[0] = {{c.x, c.y}, color, {0.0f, 0.0f}};
    for (int i = 0; i < kSegments; ++i) {
        const float a = 2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / kSegments;
        v[static_cast<std::size_t>(i) + 1] = {{c.x + std::cos(a) * r, c.y + std::sin(a) * r}, color, {0.0f, 0.0f}};
    }
    std::array<int, kSegments * 3> idx{};
    for (int i = 0; i < kSegments; ++i) {
        idx[static_cast<std::size_t>(i) * 3] = 0;
        idx[static_cast<std::size_t>(i) * 3 + 1] = i + 1;
        idx[static_cast<std::size_t>(i) * 3 + 2] = (i + 1) % kSegments + 1;
    }
    SDL_RenderGeometry(sdl_, nullptr, v.data(), static_cast<int>(v.size()), idx.data(), static_cast<int>(idx.size()));
}

void Renderer::thick_line(Vec2 a, Vec2 b, float width, SDL_FColor color) {
    const Vec2 d = b - a;
    const float len = d.length();
    if (len <= 0.0f) {
        return;
    }
    const Vec2 n = Vec2{-d.y, d.x} * (width * 0.5f / len);
    const std::array<SDL_Vertex, 4> v{{
        {{a.x + n.x, a.y + n.y}, color, {0.0f, 0.0f}},
        {{b.x + n.x, b.y + n.y}, color, {0.0f, 0.0f}},
        {{b.x - n.x, b.y - n.y}, color, {0.0f, 0.0f}},
        {{a.x - n.x, a.y - n.y}, color, {0.0f, 0.0f}},
    }};
    constexpr std::array<int, 6> idx{0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(sdl_, nullptr, v.data(), 4, idx.data(), 6);
}

void Renderer::dim(float alpha) {
    // Covers the whole field in game units or UI units, whichever is being drawn in.
    float sx = 1.0f;
    float sy = 1.0f;
    if (!SDL_GetRenderScale(sdl_, &sx, &sy) || sx <= 0.0f || sy <= 0.0f) {
        sx = sy = 1.0f;
    }
    SDL_SetRenderDrawColor(sdl_, 0, 0, 0, to_byte(alpha));
    const SDL_FRect full{0.0f, 0.0f, World::kWidth / sx, World::kHeight / sy};
    SDL_RenderFillRect(sdl_, &full);
}

void Renderer::draw_panel(const SDL_FRect& r) {
    SDL_SetRenderDrawColor(sdl_, 8, 10, 20, 215);
    SDL_RenderFillRect(sdl_, &r);
    SDL_SetRenderDrawColor(sdl_, 255, 196, 128, 90);
    SDL_RenderRect(sdl_, &r);
    // Brighter corner ticks, like the HUD frame of a cockpit display.
    SDL_SetRenderDrawColor(sdl_, 255, 196, 128, 220);
    const float t = 12.0f;
    const std::array<SDL_FRect, 8> ticks{{
        {r.x, r.y, t, 2.0f}, {r.x, r.y, 2.0f, t},
        {r.x + r.w - t, r.y, t, 2.0f}, {r.x + r.w - 2.0f, r.y, 2.0f, t},
        {r.x, r.y + r.h - 2.0f, t, 2.0f}, {r.x, r.y + r.h - t, 2.0f, t},
        {r.x + r.w - t, r.y + r.h - 2.0f, t, 2.0f}, {r.x + r.w - 2.0f, r.y + r.h - t, 2.0f, t},
    }};
    SDL_RenderFillRects(sdl_, ticks.data(), static_cast<int>(ticks.size()));
}

void Renderer::draw_keycap(std::string_view text, float left, float y) {
    const float w = text_width(text, kPromptPixel) + 12.0f;
    const SDL_FRect body{left, y - kCapHeight * 0.5f, w, kCapHeight};
    SDL_SetRenderDrawColor(sdl_, 30, 32, 44, 235);
    SDL_RenderFillRect(sdl_, &body);
    SDL_SetRenderDrawColor(sdl_, 200, 195, 185, 230);
    SDL_RenderRect(sdl_, &body);
    const SDL_FRect lip{left + 1.0f, y + kCapHeight * 0.5f - 3.0f, w - 2.0f, 2.0f};  // the key's front edge
    SDL_SetRenderDrawColor(sdl_, 90, 90, 100, 255);
    SDL_RenderFillRect(sdl_, &lip);
    draw_text(text, {left + 6.0f, y - 8.0f}, kPromptPixel, kText);
}

void Renderer::draw_pill(std::string_view text, float left, float y) {
    const float r = kCapHeight * 0.5f;
    const float w = std::max(text_width(text, kPromptPixel) + 16.0f, 2.0f * r);
    // One convex fan (two half circles joined), so no part is blended twice.
    constexpr int kHalf = 12;
    const SDL_FColor body = fcolor(30, 32, 44, 0.92f);
    const Vec2 c{left + w * 0.5f, y};
    std::array<SDL_Vertex, 2 * (kHalf + 1) + 1> v{};
    v[0] = {{c.x, c.y}, body, {0.0f, 0.0f}};
    for (int i = 0; i <= kHalf; ++i) {
        const float a = std::numbers::pi_v<float> * (0.5f + static_cast<float>(i) / kHalf);  // left side, top to bottom
        v[static_cast<std::size_t>(i) + 1] = {{left + r + std::cos(a) * r, y - std::sin(a) * r}, body, {0.0f, 0.0f}};
        const float b = std::numbers::pi_v<float> * (-0.5f + static_cast<float>(i) / kHalf);  // right side, bottom to top
        v[static_cast<std::size_t>(i) + kHalf + 2] = {{left + w - r + std::cos(b) * r, y - std::sin(b) * r}, body,
                                                      {0.0f, 0.0f}};
    }
    constexpr int kRim = 2 * (kHalf + 1);
    std::array<int, kRim * 3> idx{};
    for (int i = 0; i < kRim; ++i) {
        idx[static_cast<std::size_t>(i) * 3] = 0;
        idx[static_cast<std::size_t>(i) * 3 + 1] = i + 1;
        idx[static_cast<std::size_t>(i) * 3 + 2] = (i + 1) % kRim + 1;
    }
    SDL_RenderGeometry(sdl_, nullptr, v.data(), static_cast<int>(v.size()), idx.data(), static_cast<int>(idx.size()));
    draw_text(text, {c.x - text_width(text, kPromptPixel) * 0.5f, y - 7.0f}, kPromptPixel, kText);
}

// ---------------------------------------------------------------- prompts

float Renderer::button_width(PromptButton button, const Prompts& prompts, bool trigger) const {
    if (prompts.device == Prompts::Device::Keyboard) {
        return text_width(key_name(button), kPromptPixel) + 12.0f;
    }
    const auto pill = [](std::string_view text) { return std::max(text_width(text, kPromptPixel) + 16.0f, kCapHeight); };
    if (button == PB::Pause) {
        return pill(pause_name(prompts.family));
    }
    if (button == PB::Move) {
        return pill("L STICK");
    }
    if (button == PB::Aim) {
        return pill("R STICK");
    }
    if (button == PB::Cargo) {
        return pill(trigger_name(PB::Cargo, prompts.family));
    }
    if (trigger) {
        return pill(trigger_name(button, prompts.family));
    }
    return 2.0f * kFaceRadius;
}

float Renderer::draw_button(PromptButton button, float left, float y, const Prompts& prompts, bool trigger) {
    const float w = button_width(button, prompts, trigger);
    if (prompts.device == Prompts::Device::Keyboard) {
        draw_keycap(key_name(button), left, y);
        return w;
    }
    if (button == PB::Pause) {
        draw_pill(pause_name(prompts.family), left, y);
        return w;
    }
    if (button == PB::Move) {
        draw_pill("L STICK", left, y);
        return w;
    }
    if (button == PB::Aim) {
        draw_pill("R STICK", left, y);
        return w;
    }
    if (button == PB::Cargo) {
        draw_pill(trigger_name(PB::Cargo, prompts.family), left, y);
        return w;
    }
    if (trigger) {
        draw_pill(trigger_name(button, prompts.family), left, y);
        return w;
    }
    const SDL_GamepadButtonLabel label = face_label(button, prompts);
    const SDL_FColor col = face_color(label, prompts.family);
    const Vec2 c{left + kFaceRadius, y};
    fill_circle(c, kFaceRadius, fcolor(200, 200, 210, 0.9f));  // rim
    fill_circle(c, kFaceRadius - 1.5f, fcolor(24, 26, 36, 0.97f));
    const float s = 4.5f;  // symbol half-size
    switch (label) {
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS:
            thick_line(c + Vec2{-s, -s}, c + Vec2{s, s}, 2.2f, col);
            thick_line(c + Vec2{-s, s}, c + Vec2{s, -s}, 2.2f, col);
            break;
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE:
            fill_circle(c, s + 0.8f, col);
            fill_circle(c, s - 1.4f, fcolor(24, 26, 36));
            break;
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: {
            const Vec2 a = c + Vec2{-s, -s}, b = c + Vec2{s, -s}, d = c + Vec2{s, s}, e = c + Vec2{-s, s};
            thick_line(a + Vec2{-1.0f, 0.0f}, b + Vec2{1.0f, 0.0f}, 2.0f, col);
            thick_line(b, d, 2.0f, col);
            thick_line(d + Vec2{1.0f, 0.0f}, e + Vec2{-1.0f, 0.0f}, 2.0f, col);
            thick_line(e, a, 2.0f, col);
            break;
        }
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: {
            const Vec2 top = c + Vec2{0.0f, -s - 0.5f}, l = c + Vec2{-s - 0.5f, s - 0.5f}, r = c + Vec2{s + 0.5f, s - 0.5f};
            thick_line(top, l, 2.0f, col);
            thick_line(l, r, 2.0f, col);
            thick_line(r, top, 2.0f, col);
            break;
        }
        default:
            draw_text(face_letter(label), {c.x - 4.5f, c.y - 7.0f}, kPromptPixel, to_sdl(col));
            break;
    }
    return w;
}

void Renderer::draw_prompt_row(std::initializer_list<Prompt> items, float y, const Prompts& prompts) {
    if (items.size() == 0) {
        return;
    }
    float gap = 8.0f;     // between a button and its label
    float space = 26.0f;  // between prompts
    const auto measure = [&](float g, float s) {
        float w = 0.0f;
        for (const auto& [button, label] : items) {
            w += button_width(button, prompts) + g + text_width(label, kPromptPixel) + s;
        }
        return w - s;
    };
    float total = measure(gap, space);
    if (const float limit = kUiWidth - 24.0f; total > limit && items.size() > 1) {
        const float excess = total - limit;
        const float per_space = excess / static_cast<float>(items.size() - 1);
        space = std::max(10.0f, space - per_space);
        total = measure(gap, space);
        if (total > limit) {
            gap = std::max(5.0f, gap - (total - limit) / static_cast<float>(items.size()));
            total = measure(gap, space);
        }
    }
    float x = (kUiWidth - total) * 0.5f;
    for (const auto& [button, label] : items) {
        x += draw_button(button, x, y, prompts) + gap;
        draw_text(label, {x, y - 7.0f}, kPromptPixel, kDimText);
        x += text_width(label, kPromptPixel) + space;
    }
}

// ---------------------------------------------------------------- screens

void Renderer::draw_menu_backdrop(const Game& game, float time_seconds, bool show_planet) {
    SDL_SetRenderDrawColor(sdl_, 2, 3, 8, 255);
    SDL_RenderClear(sdl_);
    draw_background(game.menu_background(), time_seconds, show_planet);
    dim(0.43f);  // so text and cards read clearly
}

void Renderer::draw_highlight(float y0, float y1, float pulse) {
    // Brightest in the middle, fading out to both sides.
    const float half = 175.0f;
    const float cx = kUiWidth * 0.5f;
    const SDL_FColor edge = fcolor(255, 170, 90, 0.0f);
    const SDL_FColor mid = fcolor(255, 170, 90, 0.2f + 0.06f * pulse);
    const std::array<SDL_Vertex, 6> v{{
        {{cx - half, y0}, edge, {0.0f, 0.0f}}, {{cx, y0}, mid, {0.0f, 0.0f}}, {{cx + half, y0}, edge, {0.0f, 0.0f}},
        {{cx - half, y1}, edge, {0.0f, 0.0f}}, {{cx, y1}, mid, {0.0f, 0.0f}}, {{cx + half, y1}, edge, {0.0f, 0.0f}},
    }};
    constexpr std::array<int, 12> idx{0, 1, 4, 0, 4, 3, 1, 2, 5, 1, 5, 4};
    SDL_RenderGeometry(sdl_, nullptr, v.data(), 6, idx.data(), 12);
}

void Renderer::draw_menu_list(const Game& game, float top, float spacing) {
    const auto items = game.menu();
    for (std::size_t i = 0; i < items.size(); ++i) {
        const std::string label = action_label(items[i], game.settings());
        const float y = top + static_cast<float>(i) * spacing;
        const bool on = static_cast<int>(i) == game.cursor();
        if (on) {
            // A soft bar behind the line and chevrons that breathe.
            const float pulse = 0.5f + 0.5f * std::sin(game.screen_time() * 5.0f);
            draw_highlight(y - 6.0f, y + 7.0f * kMenuPixel + 6.0f, pulse);
            const float w = text_width(label, kMenuPixel);
            const float off = 14.0f + 3.0f * pulse;
            draw_text(">", {kUiWidth * 0.5f - w * 0.5f - off - 5.0f * kMenuPixel, y}, kMenuPixel, kHighlight);
            draw_text("<", {kUiWidth * 0.5f + w * 0.5f + off, y}, kMenuPixel, kHighlight);
        }
        draw_text_centered(label, y, kMenuPixel, on ? kHighlight : kDimText);
    }
}

void Renderer::draw_title(const Game& game, float time_seconds, const Prompts& prompts) {
    // The name, with a warm glow behind it.
    draw_tinted("fx_glow", {kUiWidth * 0.5f, 168.0f}, 16.0f, {1.0f, 0.55f, 0.25f}, 0.22f);
    draw_text_centered("SPACE", 110.0f, 9.0f, kTitle);
    draw_text_centered("SHOOTER", 186.0f, 9.0f, kTitle);

    // The three hulls flying in formation, engines lit.
    const std::array<std::pair<Hull, Vec2>, 3> formation{{
        {Hull::Aegis, {kUiWidth * 0.5f - 90.0f, 352.0f}},
        {Hull::Lance, {kUiWidth * 0.5f, 326.0f}},
        {Hull::Wisp, {kUiWidth * 0.5f + 90.0f, 352.0f}},
    }};
    for (const auto& [hull, base] : formation) {
        if (turntable_) {
            break;  // whoever draws that ship has these three too
        }
        const float bob = std::sin(time_seconds * 1.6f + base.x * 0.05f) * 3.0f;
        const Vec2 at = base + Vec2{0.0f, bob};
        const float flicker = 0.85f + 0.15f * std::sin(time_seconds * 37.0f + base.x);
        const Outfit outfit = stock_outfit(hull);
        draw_flames(hull, outfit, at, 0.0f, {.scale = 0.8f, .alpha = 0.9f}, 1.1f * flicker);
        draw_model(paint_sprite(hull, outfit.paint), at, 0.0f, {.scale = 0.8f});
    }

    draw_menu_list(game, 440.0f, 44.0f);
    draw_prompt_row({{PB::Confirm, "SELECT"}, {PB::Move, "MOVE"}}, 670.0f, prompts);
}

void Renderer::draw_pause(const Game& game, const Prompts& prompts) {
    dim(0.55f);
    draw_panel({kUiLeft + 60.0f, 196.0f, 360.0f, 372.0f});
    draw_text_centered("PAUSED", 228.0f, 6.0f, kTitle);
    draw_menu_list(game, 314.0f, 40.0f);
    draw_prompt_row({{PB::Confirm, "SELECT"}, {PB::Pause, "RESUME"}}, 536.0f, prompts);
}

namespace {

SDL_Color rarity_color(Rarity r, Uint8 alpha = 255) {
    const auto rgb = rarity_rgb(r);
    return {rgb[0], rgb[1], rgb[2], alpha};
}

}  // namespace

void Renderer::draw_game_over(const Game& game, const Prompts& prompts) {
    const World& w = game.world();
    const float a = std::clamp(game.screen_time() / Game::kGameOverMenuDelay, 0.0f, 1.0f);
    if (game.pilot() == nullptr) {
        // Quick --hull run: simple game-over overlay.
        dim(0.5f * a);
        const float banner = kUiHeight * 0.42f;
        const auto& mission = w.mission();
        const std::string_view heading = !mission ? "GAME OVER" : (w.mission_won() ? "MISSION COMPLETE" : "MISSION FAILED");
        draw_text_centered(heading, banner, mission ? 4.5f : 6.0f, kTitle);
        const auto alpha = to_byte(a);
        draw_text_centered(std::format("SCORE {:07}", w.score()), banner + 70.0f, 3.0f,
                           {kText.r, kText.g, kText.b, alpha});
        std::string detail = std::format("REACHED WAVE {}", w.wave().number);
        if (mission) {
            const std::string_view why = mission_loss_text(mission->loss);
            detail = why.empty() ? std::format("{}   {}", mission->spec->name, clock_text(game.last_result().seconds))
                                 : std::format("{} - {}", mission->spec->name, why);
        }
        draw_text_centered(detail, banner + 104.0f, fit_pixel(detail, 2.0f, kUiWidth - 40.0f),
                           {kDimText.r, kDimText.g, kDimText.b, alpha});
        if (game.screen_time() >= Game::kGameOverMenuDelay) {
            draw_menu_list(game, banner + 170.0f, 40.0f);
            draw_prompt_row({{PB::Confirm, "SELECT"}}, banner + 348.0f, prompts);
        }
        return;
    }

    // Pilot run: full mission result screen (salvage, XP/level-ups, bosses beaten, loot haul).
    const Game::RunResult& res = game.last_result();
    const Pilot* p = game.pilot();
    dim(0.75f * a);
    const SDL_FRect panel{kUiLeft + 20.0f, 36.0f, 440.0f, 642.0f};
    draw_panel(panel);
    const auto alpha = to_byte(a);
    const SDL_Color heading_col = res.mission_cleared ? SDL_Color{120, 230, 145, alpha} : SDL_Color{kTitle.r, kTitle.g, kTitle.b, alpha};
    draw_text_centered(res.mission_cleared ? "MISSION COMPLETE" : "MISSION FAILED", 54.0f, 3.5f, heading_col);
    // A mission says which one it was, and why it was lost; the endless run how far it got.
    std::string summary = std::format("SCORE {:07}   WAVE {}   BOSSES {}", res.score, res.wave, res.bosses);
    if (res.mission != nullptr) {
        const std::string_view why = mission_loss_text(res.loss);
        summary = why.empty() ? std::format("{}   {:07}   {}", res.mission->name, res.score, clock_text(res.seconds))
                              : std::format("{} - {}", res.mission->name, why);
    }
    draw_text_centered(summary, 90.0f, fit_pixel(summary, 1.7f, panel.w - 36.0f), {kText.r, kText.g, kText.b, alpha});
    draw_text_centered(std::format("SALVAGE +{}   XP +{}", res.salvage, res.xp), 112.0f, 2.0f,
                       {kHighlight.r, kHighlight.g, kHighlight.b, alpha});
    const int lv_gained = std::max(0, res.level_after - res.level_before);
    if (lv_gained > 0) {
        draw_text_centered(std::format("LEVEL UP! LV {} > LV {}  +{} {}", res.level_before, res.level_after, lv_gained,
                                       lv_gained == 1 ? "PT" : "PTS"),
                           134.0f, 1.7f, {120, 230, 145, alpha});
    } else if (res.xp_bonus > 0) {
        draw_text_centered(std::format("LV {}   INCLUDES +{} MISSION XP", res.level_after, res.xp_bonus), 134.0f, 1.5f,
                           {165, 220, 255, alpha});
    } else {
        draw_text_centered(std::format("PILOT LEVEL {}", res.level_after), 134.0f, 1.5f, {165, 220, 255, alpha});
    }
    // XP progress bar for the pilot's current level.
    if (p != nullptr) {
        const SDL_FRect xp_bg{kUiLeft + 110.0f, 152.0f, 260.0f, 6.0f};
        SDL_SetRenderDrawColor(sdl_, 24, 30, 44, to_byte(0.9f * a));
        SDL_RenderFillRect(sdl_, &xp_bg);
        const SDL_FRect xp_fill{xp_bg.x, xp_bg.y, xp_bg.w * level_progress(p->xp), xp_bg.h};
        SDL_SetRenderDrawColor(sdl_, lv_gained > 0 ? 120 : 110, lv_gained > 0 ? 235 : 210, lv_gained > 0 ? 150 : 255, alpha);
        SDL_RenderFillRect(sdl_, &xp_fill);
    }

    const float px = panel.x + 18.0f;
    const float right = panel.x + panel.w - 18.0f;
    SDL_SetRenderDrawColor(sdl_, 255, 196, 128, to_byte(0.3f * a));
    SDL_RenderLine(sdl_, panel.x + 12.0f, 166.0f, panel.x + panel.w - 12.0f, 166.0f);

    std::string loot_hdr = std::format("LOOT KEPT {}", res.loot.size());
    if (res.lost > 0) {
        loot_hdr += std::format("   {} FULL", res.lost);
    }
    draw_text(loot_hdr, {px, 174.0f}, 1.8f, {kText.r, kText.g, kText.b, alpha});

    // Count loot by rarity for a compact summary strip.
    std::array<int, 4> counts{};
    for (const Part& part : res.loot) {
        const auto r = static_cast<std::size_t>(std::clamp(static_cast<int>(part.rarity), 0, 3));
        ++counts[r];
    }
    constexpr std::array<std::pair<Rarity, std::string_view>, 4> kTally{{
        {Rarity::Prototype, "PROTO"},
        {Rarity::Tuned, "TUNED"},
        {Rarity::Standard, "STD"},
        {Rarity::Scrap, "SCRAP"},
    }};
    float tx = px;
    for (const auto& [r, tag] : kTally) {
        const int n = counts[static_cast<std::size_t>(r)];
        const std::string item = std::format("{} {}", tag, n);
        draw_text(item, {tx, 196.0f}, 1.5f, n > 0 ? rarity_color(r, alpha) : SDL_Color{kDimText.r, kDimText.g, kDimText.b, alpha});
        tx += text_width(item, 1.5f) + 18.0f;
    }

    // Show the best parts brought home (sorted by rarity then item level).
    std::vector<const Part*> sorted;
    sorted.reserve(res.loot.size());
    for (const Part& part : res.loot) {
        sorted.push_back(&part);
    }
    std::ranges::stable_sort(sorted, [](const Part* lhs, const Part* rhs) {
        if (lhs->rarity != rhs->rarity) {
            return static_cast<int>(lhs->rarity) > static_cast<int>(rhs->rarity);
        }
        return lhs->level > rhs->level;
    });

    // What a win changed on the map and on the Board.
    std::string news;
    if (!res.win.opened.empty()) {
        news = std::format("NEW ON THE MAP: {}", res.win.opened.front()->name);
        if (res.win.opened.size() > 1) {
            news += std::format(" +{} MORE", res.win.opened.size() - 1);
        }
        if (res.rank_after != res.rank_before) {
            news += std::format("   RANKED {}", ordinal(res.rank_after));
        }
    } else if (res.rank_after != res.rank_before) {
        news = std::format("THE BOARD NOW RANKS YOU {}", ordinal(res.rank_after));
    } else if (res.win.best_score || res.win.best_time) {
        news = res.win.best_score && res.win.best_time ? "NEW BEST SCORE AND TIME"
                                                       : (res.win.best_score ? "NEW BEST SCORE" : "NEW BEST TIME");
    } else if (res.mission_cleared && res.retried) {
        news = "FLOWN FROM A LATER ACT: NO RECORD SET";
    }
    const std::string bonus = res.bonus ? std::format("BONUS DONE: {}", res.mission->bonus.text) : std::string();

    float ly = 220.0f;
    if (sorted.empty()) {
        draw_text("NO PARTS COLLECTED THIS RUN", {px, ly + 8.0f}, 1.6f, {kDimText.r, kDimText.g, kDimText.b, alpha});
    } else {
        // The bonus and the news take the last rows.
        const std::size_t shown = 6U - (news.empty() ? 0U : 1U) - (bonus.empty() ? 0U : 1U);
        for (std::size_t i = 0; i < sorted.size() && i < shown; ++i) {
            const Part& part = *sorted[i];
            draw_part_icon(part, {px + 11.0f, ly + 9.0f}, 20.0f, a);
            draw_text(part.name, {px + 26.0f, ly + 4.0f}, 1.4f, rarity_color(part.rarity, alpha));
            const std::string meta = std::format("LV {}", part.level);
            draw_text(meta, {right - text_width(meta, 1.4f), ly + 4.0f}, 1.4f, {kDimText.r, kDimText.g, kDimText.b, alpha});
            ly += 24.0f;
        }
        if (sorted.size() > shown) {
            draw_text(std::format("AND {} MORE IN CARGO", sorted.size() - shown), {px + 26.0f, ly + 2.0f}, 1.4f,
                      {kDimText.r, kDimText.g, kDimText.b, alpha});
        }
    }

    if (!bonus.empty()) {
        const float y = news.empty() ? 374.0f : 352.0f;
        const float pixel = fit_pixel(bonus, 1.6f, panel.w - 80.0f);
        draw_text_centered(bonus, y, pixel, {255, 208, 84, alpha});
        const float half = text_width(bonus, pixel) * 0.5f + 14.0f;
        for (const float side : {-1.0f, 1.0f}) {
            draw_star({kUiWidth * 0.5f + side * half, y + 5.0f}, 7.0f, fcolor(255, 208, 84, a));
        }
    }
    if (!news.empty()) {
        draw_text_centered(news, 374.0f, fit_pixel(news, 1.6f, panel.w - 36.0f), {kBetter.r, kBetter.g, kBetter.b, alpha});
    }

    SDL_SetRenderDrawColor(sdl_, 255, 196, 128, to_byte(0.3f * a));
    SDL_RenderLine(sdl_, panel.x + 12.0f, 392.0f, panel.x + panel.w - 12.0f, 392.0f);
    // The notice from the Board, and what the bounty comes to with it.
    if (!res.charge.text.empty() && p != nullptr) {
        const SDL_Color red{240, 120, 105, alpha};
        SDL_RenderLine(sdl_, panel.x + 12.0f, 578.0f, panel.x + panel.w - 12.0f, 578.0f);
        draw_text("WANTED FOR", {px, 588.0f}, 1.4f, red);
        const std::string bounty = std::format("BOUNTY {}", amount_text(p->bounty));
        draw_text(bounty, {right - text_width(bounty, 1.4f), 588.0f}, 1.4f, {kDimText.r, kDimText.g, kDimText.b, alpha});
        const std::string amount = "+" + amount_text(res.charge.amount);
        const float room = right - px - text_width(amount, 1.5f) - 12.0f;
        draw_text(res.charge.text, {px, 604.0f}, fit_pixel(res.charge.text, 1.5f, room), {kText.r, kText.g, kText.b, alpha});
        draw_text(amount, {right - text_width(amount, 1.5f), 604.0f}, 1.5f, red);
    }
    if (game.screen_time() >= Game::kGameOverMenuDelay) {
        draw_menu_list(game, 412.0f, game.menu().size() > 4 ? 33.0f : 40.0f);  // clear of the notice below
        draw_prompt_row({{PB::Confirm, "SELECT"}}, 646.0f, prompts);
    }
}

void Renderer::draw_options(const Game& game, const Prompts& prompts) {
    if (game.over_run()) {
        dim(0.55f);
    }
    draw_panel({kUiLeft + 60.0f, 176.0f, 360.0f, 404.0f});
    draw_text_centered("OPTIONS", 208.0f, 6.0f, kTitle);
    draw_menu_list(game, 294.0f, game.menu().size() > 5 ? 41.0f : 46.0f);
    draw_prompt_row({{PB::Confirm, "CHANGE"}, {PB::Back, "BACK"}}, 548.0f, prompts);
}

void Renderer::draw_controls(const Game& game, const Prompts& prompts) {
    if (game.over_run()) {
        dim(0.55f);
    }
    draw_panel({kUiLeft + 24.0f, 110.0f, 432.0f, 488.0f});
    draw_text_centered("CONTROLS", 138.0f, 6.0f, kTitle);

    // Both columns always show, so either device can be read up; the one in use is brighter.
    const bool pad = prompts.device == Prompts::Device::Gamepad;
    Prompts keys = prompts;
    keys.device = Prompts::Device::Keyboard;
    Prompts pads = prompts;
    pads.device = Prompts::Device::Gamepad;
    constexpr float kActionX = kUiLeft + 44.0f;
    constexpr float kKeyX = kUiLeft + 190.0f;
    constexpr float kPadX = kUiLeft + 318.0f;
    draw_text("KEYBOARD", {kKeyX, 206.0f}, 2.0f, pad ? kDimText : kHighlight);
    draw_text("GAMEPAD", {kPadX, 206.0f}, 2.0f, pad ? kHighlight : kDimText);

    struct Row {
        std::string_view action;
        PB button;
        bool has_trigger;
    };
    constexpr std::array<Row, 7> rows{{
        {"MOVE", PB::Move, false},
        {"AIM", PB::Aim, false},
        {"FIRE", PB::Fire, true},
        {"SPECIAL", PB::Special, true},
        {"BOMB", PB::Bomb, true},
        {"CARGO", PB::Cargo, false},
        {"PAUSE", PB::Pause, false},
    }};
    const float apart = turntable_ ? 27.0f : 31.0f;  // in 3D there is a camera to move, too
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const float y = 248.0f + static_cast<float>(i) * apart;
        draw_text(rows[i].action, {kActionX, y - 7.0f}, 2.0f, kText);
        draw_button(rows[i].button, kKeyX, y, keys);
        float x = kPadX + draw_button(rows[i].button, kPadX, y, pads) + 6.0f;
        if (rows[i].has_trigger) {
            draw_text("/", {x, y - 7.0f}, 2.0f, kDimText);
            x += 16.0f;
            draw_button(rows[i].button, x, y, pads, true);
        }
    }
    if (turntable_) {
        const float y = 248.0f + static_cast<float>(rows.size()) * apart;
        draw_text("CAMERA", {kActionX, y - 7.0f}, 2.0f, kText);
        draw_keycap("V", kKeyX, y);
        draw_pill("L PRESS", kPadX, y);
    }
    draw_text_centered("LEFT CLICK FIRES - RIGHT CLICK SPECIAL", 458.0f, 1.5f, kDimText);
    draw_text_centered("ALSO TAB CARGO - J K L - ARROWS - F11", 476.0f, 1.5f, kDimText);
    draw_menu_list(game, 500.0f, 40.0f);
    draw_prompt_row({{PB::Back, "BACK"}}, 568.0f, prompts);
}

namespace {

/// The camera of the `show_` sheets of tools/art/models/render.py.
TurntableCamera turntable_camera(const ModelSheet& sheet) {
    constexpr float kTilt = 58.0f * kDegToRad;
    constexpr float kLens = 138.0f / 36.0f;  // its focal length over its width
    return {.tilt = kTilt, .distance = kLens * static_cast<float>(std::max(sheet.frame_w, sheet.frame_h)) / sheet.scale};
}

}  // namespace

void Renderer::draw_turntable(const Model& model, const Model& relief, float heading, Vec2 centre, float scale) {
    const ModelSheet& s = model.sheet;
    const ModelSheet& grid = relief.sheet;
    const TurntableCamera camera = turntable_camera(s);
    const float step = s.sweep * kDegToRad / static_cast<float>(s.headings);
    const float at = wrap(heading / step, static_cast<float>(s.headings));
    const int first = static_cast<int>(at) % s.headings;
    const float t = at - std::floor(at);

    // Both pictures next to the heading are turned to it: each point of them moves to where that point of the
    // ship goes, as high as it stands. So they lie on each other, and as one gives way to the other only the
    // light changes. Without the heights, whatever stands up lags behind and jumps forward every five degrees.
    const auto draw = [&](int frame, float turn, float alpha) {
        const float from = static_cast<float>(frame) * step;
        const Vec2 middle = Vec2{static_cast<float>(s.frame_w), static_cast<float>(s.frame_h)} * 0.5f;
        const auto heights = std::span(relief.heights).subspan(
            static_cast<std::size_t>(frame) * static_cast<std::size_t>(grid.frame_w) * static_cast<std::size_t>(grid.frame_h));
        draw_warped(model, frame, grid.frame_w - 1, grid.frame_h - 1, alpha, [&](Vec2 pixel, std::size_t n) {
            const Vec2 on_ship = camera.find((pixel - middle) * (1.0f / s.scale), heights[n], from);
            return centre + camera.show(on_ship, heights[n], from + turn) * scale;
        });
    };
    // The nearer one is solid, and the other lies over it as faint as it is far: nothing ever shows through,
    // and halfway, where they change places, each has half.
    const int next = (first + 1) % s.headings;
    if (t < 0.5f) {
        draw(first, t * step, 1.0f);
        draw(next, (t - 1.0f) * step, t);
    } else {
        draw(next, (t - 1.0f) * step, 1.0f);
        draw(first, t * step, 1.0f - t);
    }
}

void Renderer::draw_showcase(Hull hull, const Outfit& outfit, Vec2 at, float scale, float time_seconds, View view) {
    const std::string_view name = paint_sprite(hull, outfit.paint);
    const std::string_view look = name.substr(std::string_view("player_").size());
    const float flicker = 0.88f + 0.12f * std::sin(time_seconds * 37.0f);
    if (view == View::Above) {
        draw_tinted("fx_glow", at + Vec2{0.0f, 6.0f}, 7.0f * scale / 1.9f, hull_accent(hull), 0.28f);
        const std::string close_up = std::format("top_{}", look);
        const std::string_view picture = find_model(close_up) != nullptr ? std::string_view(close_up) : name;
        draw_flames(hull, outfit, at, 0.0f, {.scale = scale, .alpha = 0.95f}, flicker, picture);
        draw_model(picture, at, 0.0f, {.scale = scale});
        return;
    }
    const Vec2 ship = at + Vec2{0.0f, std::sin(time_seconds * 1.6f) * 3.0f};
    draw_tinted("fx_glow", ship + Vec2{0.0f, 6.0f}, 7.0f * scale / 1.9f, hull_accent(hull), 0.28f);
    if (turntable_) {
        turntable_(hull, outfit, ship, scale);
        return;
    }
    const Model* model = find_model(std::format("show_{}", look));
    const Model* relief = find_relief(std::format("relief_{}", std::string_view(hull_spec(hull).sprite).substr(std::string_view("player_").size())));
    if (model == nullptr || relief == nullptr || relief->sheet.headings != model->sheet.headings) {
        draw_flames(hull, outfit, ship, 0.0f, {.scale = scale, .alpha = 0.95f}, flicker);
        draw_model(name, ship, 0.0f, {.scale = scale});
        return;
    }
    constexpr float kTurnSeconds = 14.0f;
    constexpr float kFullTurn = 2.0f * std::numbers::pi_v<float>;
    const float heading = kFullTurn * wrap(time_seconds / kTurnSeconds, 1.0f);
    const TurntableCamera camera = turntable_camera(model->sheet);
    const float burn = 0.97f + 0.03f * std::sin(time_seconds * 23.0f);  // steadier than in flight: nothing here should twitch
    const float size = scale * 1.6f;  // foreshortened, it has room to be bigger than the ship from above
    // The flames are behind the ship while its nose is this way, and in front of it once its tail is.
    const float in_front = std::clamp(0.5f + 1.5f * std::cos(heading), 0.0f, 1.0f);
    const auto flames = [&](float alpha) {
        if (alpha <= 0.0f) {
            return;
        }
        for (const Vec2 engine : engines(hull)) {
            const Vec2 from = ship + camera.show(engine + Vec2{0.0f, -6.0f}, 0.0f, heading) * size;
            const Vec2 to = ship + camera.show(engine + Vec2{0.0f, 15.0f * burn}, 0.0f, heading) * size;
            const float width = 10.0f * size * burn;
            const float length = (to - from).length();
            const float angle = std::atan2(from.x - to.x, to.y - from.y);
            const Vec2 mid = (from + to) * 0.5f + rotated({kFlameAxis / 12.0f * width, 0.0f}, angle);  // the sprite is 12 wide
            draw_region_stretched(trail_sprite(outfit.trail), {mid.x - width * 0.5f, mid.y - length * 0.5f, width, length},
                                  {1.0f, 1.0f, 1.0f}, alpha, angle / kDegToRad);
        }
    };
    flames(0.95f * (1.0f - in_front));
    draw_turntable(*model, *relief, heading, ship, size);
    flames(0.95f * in_front);
}

namespace {

/// The red of a refused press, blinking for a moment after it.
bool flashing(float since) { return since < 0.4f && std::fmod(since * 10.0f, 1.0f) < 0.6f; }
constexpr SDL_Color kRefused{255, 90, 70, 255};

}  // namespace

namespace {

/// A part stat's value as a bonus: "+20%", "+2".
std::string bonus_text(PartStat stat, int value) {
    return stat_spec(stat).percent ? std::format("+{}%", value) : std::format("+{}", value);
}

constexpr SDL_Color kWorse{235, 100, 90, 255};

}  // namespace

void Renderer::draw_ship_stats(Hull hull, const ShipStats& stats, float top) {
    // Two columns: what each stat comes to, the class's own value plus what the parts add.
    const HullSpec& spec = hull_spec(hull);
    struct Line {
        std::string_view label;
        std::string value;
        bool raised;
    };
    using enum PartStat;
    const auto pct = [&](PartStat s) { return Line{stat_spec(s).label, bonus_text(s, stats.get(s)), stats.get(s) > 0}; };
    const int hull_points = 2 + spec.armour + stats.get(HullPoints);
    const auto speed = static_cast<int>(std::lround((140.0f + 40.0f * static_cast<float>(spec.speed)) * stats.scale(Speed)));
    const std::array<Line, 12> lines{{
        {"HULL", std::format("{}", hull_points), stats.get(HullPoints) > 0},
        pct(DamageReduction),
        {"SPEED", std::format("{}", speed), stats.get(Speed) > 0},
        pct(Handling),
        pct(Damage),
        pct(FireRate),
        pct(CritChance),
        pct(SpecialCharge),
        {"BOMBS", std::format("{}", World::kStartBombs + stats.get(Bombs)), stats.get(Bombs) > 0},
        {"SHIELD", std::format("{}", stats.get(Shield)), stats.get(Shield) > 0},
        pct(SalvageFind),
        pct(ItemFind),
    }};
    constexpr float kColumnWidth = 192.0f;
    constexpr float kGap = 24.0f;
    constexpr float kRowHeight = 20.0f;
    constexpr float kPixel = 1.8f;
    const float left = kUiLeft + (kUiWidth - 2.0f * kColumnWidth - kGap) * 0.5f;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const float x = left + (i < 6 ? 0.0f : kColumnWidth + kGap);
        const float y = top + static_cast<float>(i % 6) * kRowHeight;
        draw_text(lines[i].label, {x, y}, kPixel, kDimText);
        const float w = (static_cast<float>(lines[i].value.size()) * 6.0f - 1.0f) * kPixel;
        draw_text(lines[i].value, {x + kColumnWidth - w, y}, kPixel, lines[i].raised ? kHighlight : kText);
    }
}

void Renderer::draw_hangar(const Game& game, float time_seconds, const Prompts& prompts) {
    using Row = Game::HangarRow;
    const Pilot* pilot = game.pilot();
    if (pilot == nullptr) {
        return;  // the game leaves the hangar on its next tick
    }
    const Hull hull = pilot->hull;
    const Outfit& outfit = pilot->outfit;
    const Tint3 accent = hull_accent(hull);
    const int lv = pilot->level();
    const int avail_pts = pilot->unspent_skill_points();
    draw_text_centered("HANGAR", 22.0f, 4.0f, kTitle);
    draw_text_centered(pilot->name, 58.0f, 2.8f, to_color(accent));
    draw_text_centered(std::format("{} - {}  LV {}", class_name(hull), upper(hull_spec(hull).name), lv), 84.0f, 1.8f,
                       kDimText);

    // Compact XP bar right under the class/level line.
    const SDL_FRect xp_bg{kUiLeft + 140.0f, 102.0f, 200.0f, 5.0f};
    SDL_SetRenderDrawColor(sdl_, 24, 30, 44, 210);
    SDL_RenderFillRect(sdl_, &xp_bg);
    const SDL_FRect xp_fill{xp_bg.x, xp_bg.y, xp_bg.w * level_progress(pilot->xp), xp_bg.h};
    SDL_SetRenderDrawColor(sdl_, 110, 210, 255, 235);
    SDL_RenderFillRect(sdl_, &xp_fill);

    // The ship as it will fly: its paint, its engine colour.
    draw_showcase(hull, outfit, {kUiWidth * 0.5f, 168.0f}, 1.55f, time_seconds);
    draw_text_centered(std::format("SALVAGE {}", pilot->salvage), 230.0f, 2.2f, kHighlight);

    constexpr float kTop = 260.0f;
    constexpr float kSpacing = 27.0f;
    constexpr float kLabelX = kUiLeft + 36.0f;
    constexpr float kValueX = kUiLeft + 186.0f;
    const float pulse = 0.5f + 0.5f * std::sin(game.screen_time() * 5.0f);
    for (int i = 0; i < Game::kHangarRows; ++i) {
        const auto row = static_cast<Row>(i);
        const bool on = row == game.hangar_row();
        const bool flies = row == Row::Missions || row == Row::Launch;
        const float y = kTop + static_cast<float>(i) * kSpacing + (flies ? 6.0f : 0.0f);
        if (on) {
            draw_highlight(y - 5.0f, y + 20.0f, pulse);
        }
        const SDL_Color label_color = on ? kHighlight : kText;
        switch (row) {
            case Row::Loadout:
                draw_text("LOADOUT", {kLabelX, y}, 2.2f, label_color);
                draw_text("8 SLOTS", {kValueX, y}, 2.2f, on ? kHighlight : kDimText);
                break;
            case Row::Cargo:
                draw_text("CARGO", {kLabelX, y}, 2.2f, label_color);
                draw_text(std::format("{}/{} CELLS", pilot->spares.size(), kMaxSpares), {kValueX, y}, 2.2f,
                          on ? kHighlight : kText);
                break;
            case Row::Skills:
                draw_text("SKILLS", {kLabelX, y}, 2.2f, label_color);
                if (avail_pts > 0) {
                    draw_text(std::format("+{} {}", avail_pts, avail_pts == 1 ? "PT READY" : "PTS READY"),
                              {kValueX, y}, 2.2f, kBetter);
                } else {
                    draw_text(std::format("{}/{} PTS", spent_skill_points(pilot->skills), total_skill_points(lv)),
                              {kValueX, y}, 2.2f, on ? kHighlight : kDimText);
                }
                break;
            case Row::Paint:
            case Row::Engine: {
                const bool paint = row == Row::Paint;
                draw_text(paint ? "PAINT" : "ENGINE", {kLabelX, y}, 2.2f, label_color);
                const std::string_view value = paint ? paint_name(outfit.paint) : trail_name(outfit.trail);
                draw_text(std::format("< {} >", value), {kValueX, y}, 2.2f, on ? kHighlight : kText);
                break;
            }
            case Row::Challenge:
                draw_text("DIFFICULTY", {kLabelX, y}, 2.2f, label_color);
                draw_text(std::format("< {} >", challenge_name(pilot->challenge)), {kValueX, y}, 2.2f,
                          on ? kHighlight : kText);
                break;
            case Row::Missions:
                draw_text_centered("MISSIONS", y - 2.0f, 2.8f, on ? kHighlight : kText);
                break;
            case Row::Launch:
                draw_text_centered("ENDLESS RUN", y - 2.0f, 2.8f, on ? kHighlight : kText);
                break;
        }
    }

    draw_ship_stats(hull, combined_stats(hull, outfit.parts, pilot->skills), 494.0f);

    std::string_view hint;
    switch (game.hangar_row()) {
        case Row::Loadout: hint = "FIT PARTS ONTO THE SHIP"; break;
        case Row::Cargo: hint = "INSPECT 8X3 CARGO AND DISMANTLE BY RARITY"; break;
        case Row::Skills: hint = "SPEND SKILL POINTS OR RESPEC FOR SALVAGE"; break;
        case Row::Paint: hint = "PAINT SCHEME"; break;
        case Row::Engine: hint = "ENGINE TRAIL COLOUR"; break;
        case Row::Challenge:
            hint = pilot->challenge == Challenge::SuperEasy ? "POWER-UPS DROP ALL THE TIME" : "FEWER POWER-UPS, SO EACH ONE COUNTS";
            break;
        case Row::Missions: hint = "PICK A MISSION ON THE STAR CHART"; break;
        case Row::Launch: hint = "FLY UNTIL YOU DROP OR END IT AFTER A BOSS"; break;
    }
    draw_text_centered(hint, 632.0f, 1.8f, kDimText);
    if (game.hangar_row() == Row::Launch) {
        draw_prompt_row({{PB::Confirm, "LAUNCH"}, {PB::Back, "BACK"}}, 672.0f, prompts);
    } else if (game.hangar_row() == Row::Loadout || game.hangar_row() == Row::Cargo ||
               game.hangar_row() == Row::Skills || game.hangar_row() == Row::Missions) {
        draw_prompt_row({{PB::Confirm, "OPEN"}, {PB::Back, "BACK"}}, 672.0f, prompts);
    } else {
        draw_prompt_row({{PB::Confirm, "NEXT"}, {PB::Move, "CHANGE"}, {PB::Back, "BACK"}}, 672.0f, prompts);
    }
}

std::string Renderer::part_summary(const Part& part, std::string_view gap) {
    std::string out;
    for (const PartStat stat : kind_stats(part.kind)) {
        if (part.stat(stat) > 0) {
            out += std::format("{}{} {}", out.empty() ? "" : gap, bonus_text(stat, part.stat(stat)), stat_spec(stat).label);
        }
    }
    return out.empty() ? std::string("NOTHING ADDED") : out;
}

namespace {

/// Where each slot's marker sits round the ship on the loadout (its top-left corner), and the
/// point on each ship it points at (Lance, Aegis and Wisp, from the ship's centre, in the ship's own
/// units). The layout matches loadout_neighbour() in game.cpp.
struct SlotMarker {
    Vec2 at;
    std::array<Vec2, kHulls.size()> on_ship;
};
constexpr float kMarkerW = 136.0f;
constexpr float kMarkerH = 42.0f;
constexpr float kLeftX = 10.0f;
constexpr float kRightX = 480.0f - 10.0f - kMarkerW;
constexpr float kMidX = (480.0f - kMarkerW) * 0.5f;
constexpr std::array<SlotMarker, kPartSlots> kSlotMarkers{{
    {{kMidX, 96.0f}, {{{0.0f, -24.0f}, {0.0f, -18.0f}, {0.0f, -22.0f}}}},     // core
    {{kLeftX, 150.0f}, {{{-21.0f, 11.0f}, {-20.0f, -12.0f}, {-20.0f, 9.0f}}}},  // wings
    {{kMidX, 318.0f}, {{{0.0f, 18.0f}, {0.0f, 20.0f}, {0.0f, 17.0f}}}},      // engine
    {{kRightX, 150.0f}, {{{8.0f, -4.0f}, {20.0f, -7.0f}, {9.0f, -5.0f}}}},   // plating
    {{kRightX, 206.0f}, {{{3.0f, 5.0f}, {5.0f, 0.0f}, {3.0f, 3.0f}}}},       // reactor
    {{kLeftX, 206.0f}, {{{-5.0f, -5.0f}, {-9.0f, -1.0f}, {-5.0f, -5.0f}}}},  // shield
    {{kLeftX, 262.0f}, {{{-7.0f, 12.0f}, {-20.0f, 10.0f}, {-7.0f, 11.0f}}}},  // module 1
    {{kRightX, 262.0f}, {{{7.0f, 12.0f}, {20.0f, 10.0f}, {7.0f, 11.0f}}}},   // module 2
}};
constexpr Vec2 kShipCentre{240.0f, 222.0f};
constexpr float kShipScale = 2.2f;

/// Small type: the loadout's lists and descriptions.
constexpr float kSmall = 1.6f;
constexpr float kSmallLine = 15.0f;
constexpr float kTiny = 1.4f;

std::string level_tag(const Part& part) {
    if (part.level <= 0) {
        return "STOCK";
    }
    return std::format("LV {}", part.level);
}

}  // namespace

float Renderer::draw_text_wrapped(std::string_view text, Vec2 top_left, float width, float pixel, SDL_Color color,
                                  float line_height) {
    // Breaks at spaces so no line runs past `width`; returns the y under the last line.
    const auto per_line = static_cast<std::size_t>(std::max(width / (6.0f * pixel), 1.0f));
    float y = top_left.y;
    while (!text.empty()) {
        std::size_t take = text.size();
        if (take > per_line) {
            take = text.rfind(' ', per_line);
            if (take == std::string_view::npos || take == 0) {
                take = per_line;
            }
        }
        draw_text(text.substr(0, take), {top_left.x, y}, pixel, color);
        text.remove_prefix(take);
        while (!text.empty() && text.front() == ' ') {
            text.remove_prefix(1);
        }
        y += line_height;
    }
    return y;
}

void Renderer::draw_part_icon(const Part& part, Vec2 centre, float size, float alpha) {
    // Icons are drawn 40 units across.
    draw_sprite(part_icon(part), centre, size / 40.0f, 0.0f, alpha);
}

void Renderer::draw_spare_row(const Part& part, Vec2 at, float right, SDL_Color name_color) {
    draw_part_icon(part, {at.x - 15.0f, at.y + 4.0f}, 18.0f);
    draw_text(part.name, at, kTiny, name_color);
    const std::string tag = std::format("LV {}", part.level);
    draw_text(tag, {right - text_width(tag, kTiny), at.y}, kTiny, kDimText);
}

void Renderer::draw_part_comparison(Hull hull, const Parts& fitted_parts, const SkillRanks& skills, int slot,
                                    const Part& candidate, float x, float y, bool show_ship_totals) {
    const Part& fitted = fitted_parts.at(slot);
    const std::string eq_prefix = (slot == 6 || slot == 7) ? std::format("MOD {}: ", slot - 5) : std::string("EQUIPPED: ");
    const bool fitted_stock = fitted.level == 0;
    const std::string eq_name = fitted_stock ? fitted.name : std::format("{}  LV {}", fitted.name, fitted.level);
    const float prefix_w = text_width(eq_prefix, kTiny);
    const float name_px = prefix_w + text_width(eq_name, kTiny) > 400.0f ? 1.25f : kTiny;
    draw_text(eq_prefix, {x, y}, kTiny, kDimText);
    draw_text(eq_name, {x + prefix_w, y + (kTiny - name_px) * 3.5f}, name_px,
              fitted_stock ? kDimText : rarity_color(fitted.rarity));
    y += 16.0f;

    const auto tone = [](int from, int to) { return to > from ? kBetter : (to < from ? kWorse : kText); };
    const auto delta_text = [](PartStat stat, int delta) {
        if (delta == 0) {
            return std::string("--");
        }
        const char sign = delta > 0 ? '+' : '-';
        const int mag = std::abs(delta);
        return stat_spec(stat).percent ? std::format("{}{}%", sign, mag) : std::format("{}{}", sign, mag);
    };

    if (show_ship_totals) {
        Parts with = fitted_parts;
        with.at(slot) = candidate;
        const ShipStats before = combined_stats(hull, fitted_parts, skills);
        const ShipStats after = combined_stats(hull, with, skills);
        constexpr float kFitted = 140.0f;
        constexpr float kThis = 216.0f;
        constexpr float kShip = 292.0f;
        draw_text("FITTED", {x + kFitted, y}, kTiny, kDimText);
        draw_text("THIS", {x + kThis, y}, kTiny, kDimText);
        draw_text("SHIP", {x + kShip, y}, kTiny, kDimText);
        y += 14.0f;
        for (const PartStat stat : kind_stats(slot_kind(slot))) {
            const int had = fitted.stat(stat);
            const int has = candidate.stat(stat);
            if (had == 0 && has == 0) {
                continue;
            }
            const int a = before.get(stat);
            const int b = after.get(stat);
            draw_text(stat_spec(stat).label, {x, y}, kTiny, kDimText);
            draw_text(bonus_text(stat, had), {x + kFitted, y}, kTiny, kText);
            draw_text(bonus_text(stat, has), {x + kThis, y}, kTiny, tone(had, has));
            draw_text(std::format("{} > {}", bonus_text(stat, a), bonus_text(stat, b)), {x + kShip, y}, kTiny,
                      tone(a, b));
            y += 14.0f;
        }
        return;
    }

    constexpr float kFitted = 148.0f;
    constexpr float kOffer = 232.0f;
    constexpr float kDiff = 316.0f;
    draw_text("EQUIPPED", {x + kFitted, y}, kTiny, kDimText);
    draw_text("OFFER", {x + kOffer, y}, kTiny, kDimText);
    draw_text("DIFF", {x + kDiff, y}, kTiny, kDimText);
    y += 14.0f;
    for (const PartStat stat : kind_stats(slot_kind(slot))) {
        const int had = fitted.stat(stat);
        const int has = candidate.stat(stat);
        if (had == 0 && has == 0) {
            continue;
        }
        const int diff = has - had;
        draw_text(stat_spec(stat).label, {x, y}, kTiny, kDimText);
        draw_text(bonus_text(stat, had), {x + kFitted, y}, kTiny, kText);
        draw_text(bonus_text(stat, has), {x + kOffer, y}, kTiny, tone(had, has));
        draw_text(delta_text(stat, diff), {x + kDiff, y}, kTiny, diff == 0 ? kDimText : tone(had, has));
        y += 14.0f;
    }
}

void Renderer::draw_loadout(const Game& game, const Prompts& prompts) {
    const Pilot* pilot = game.pilot();
    if (pilot == nullptr) {
        return;  // the game leaves on its next tick
    }
    const Parts& parts = pilot->outfit.parts;
    const float x0 = kUiLeft;
    draw_text_centered("LOADOUT", 18.0f, 3.5f, kTitle);
    draw_text_centered(std::format("{} - {}", pilot->name, class_name(pilot->hull)), 50.0f, kSmall,
                       to_color(hull_accent(pilot->hull)));
    draw_text_centered(game.docked() ? std::format("DOCKED MID-RUN   SALVAGE {}   CARGO {}/{}", pilot->salvage,
                                                   pilot->spares.size(), kMaxSpares)
                                     : std::format("SALVAGE {}   CARGO {}/{}", pilot->salvage, pilot->spares.size(),
                                                   kMaxSpares),
                       68.0f, kSmall, kHighlight);

    // The ship, with each slot marked round it and a line to where the part sits.
    const float t = game.screen_time();
    const Vec2 ship{x0 + kShipCentre.x, kShipCentre.y};
    const float pulse = 0.5f + 0.5f * std::sin(t * 5.0f);
    const int chosen = game.loadout_slot();
    const bool flash = flashing(game.refused());
    const auto box_of = [&](int i) {
        const SlotMarker& m = kSlotMarkers[static_cast<std::size_t>(i)];
        return SDL_FRect{x0 + m.at.x, m.at.y, kMarkerW, kMarkerH};
    };
    const auto target_of = [&](int i) {
        return ship + kSlotMarkers[static_cast<std::size_t>(i)].on_ship[static_cast<std::size_t>(pilot->hull)] * kShipScale;
    };
    // Leader lines run under the ship, from each marker's nearer edge to where its part sits.
    for (int i = 0; i < kPartSlots; ++i) {
        const SDL_FRect box = box_of(i);
        const Vec2 target = target_of(i);
        const Vec2 from{box.x + (target.x < box.x ? 0.0f : (target.x > box.x + box.w ? box.w : box.w * 0.5f)),
                        box.y + (target.y < box.y ? 0.0f : (target.y > box.y + box.h ? box.h : box.h * 0.5f))};
        SDL_SetRenderDrawColor(sdl_, 255, 196, 128, static_cast<Uint8>(i == chosen ? 210 : 60));
        SDL_RenderLine(sdl_, from.x, from.y, target.x, target.y);
    }
    draw_showcase(pilot->hull, pilot->outfit, ship, kShipScale, t, View::Above);  // the lines point at its parts
    for (int i = 0; i < kPartSlots; ++i) {
        const Part& part = parts.at(i);
        const bool on = i == chosen;
        const SDL_FRect box = box_of(i);
        const Vec2 target = target_of(i);
        SDL_SetRenderDrawColor(sdl_, 255, 196, 128, static_cast<Uint8>(on ? 230 : 110));
        const SDL_FRect dot{target.x - 2.0f, target.y - 2.0f, 4.0f, 4.0f};
        SDL_RenderFillRect(sdl_, &dot);

        SDL_SetRenderDrawColor(sdl_, 8, 10, 20, 225);
        SDL_RenderFillRect(sdl_, &box);
        if (on) {
            SDL_SetRenderDrawColor(sdl_, 255, 170, 90, static_cast<Uint8>(50 + 30 * pulse));
            SDL_RenderFillRect(sdl_, &box);
        }
        const SDL_Color rc = part.level > 0 ? rarity_color(part.rarity) : SDL_Color{255, 196, 128, 90};
        const SDL_Color edge = on ? (flash ? kRefused : kHighlight) : SDL_Color{rc.r, rc.g, rc.b, 140};
        SDL_SetRenderDrawColor(sdl_, edge.r, edge.g, edge.b, edge.a);
        SDL_RenderRect(sdl_, &box);
        draw_part_icon(part, {box.x + 22.0f, box.y + kMarkerH * 0.5f}, 36.0f);
        const std::size_t fits = game.spares_for(i).size();
        draw_text(slot_label(i), {box.x + 42.0f, box.y + 7.0f}, kSmall, on ? kHighlight : kDimText);
        draw_text(level_tag(part), {box.x + 42.0f, box.y + 24.0f}, kSmall, part.level > 0 ? rc : kDimText);
        if (fits > 0) {
            // How many spares could go here, against the marker's right edge.
            const std::string n = std::format("+{}", fits);
            draw_text(n, {box.x + box.w - 5.0f - text_width(n, kSmall), box.y + 24.0f}, kSmall, kBetter);
        }
    }

    // The panel: the fitted part, or the spares that fit with the highlighted one against it.
    const SDL_FRect panel{x0 + 10.0f, 370.0f, 460.0f, 288.0f};
    draw_panel(panel);
    const float px = panel.x + 14.0f;
    const float width = panel.w - 28.0f;
    const Part& fitted = parts.at(chosen);
    const std::vector<std::size_t> fits = game.spares_for(chosen);
    const Part* offer = game.offer();
    if (offer == nullptr) {
        const SDL_Color name_col = fitted.level > 0 ? rarity_color(fitted.rarity) : kText;
        draw_part_icon(fitted, {px + 24.0f, panel.y + 34.0f}, 48.0f);
        draw_text(fitted.name, {px + 58.0f, panel.y + 14.0f}, fitted.name.size() > 26 ? 1.6f : 2.0f, name_col);
        const std::string sub = fitted.level > 0
                                    ? std::format("{} {}  LV {} - FITTED", rarity_label(fitted.rarity),
                                                  slot_label(chosen), fitted.level)
                                    : std::format("{} - FITTED", slot_label(chosen));
        draw_text(sub, {px + 58.0f, panel.y + 38.0f}, kTiny, kDimText);
        float y = draw_text_wrapped(part_description(fitted), {px, panel.y + 64.0f}, width, kTiny, kText, 13.0f);
        y += 4.0f;
        bool any_stat = false;
        for (const PartStat stat : kind_stats(slot_kind(chosen))) {
            if (fitted.stat(stat) > 0) {
                draw_text(stat_spec(stat).label, {px, y}, kTiny, kDimText);
                draw_text(bonus_text(stat, fitted.stat(stat)), {px + 116.0f, y}, kTiny, kText);
                y += 13.0f;
                any_stat = true;
            }
        }
        if (!any_stat) {
            draw_text("NO STAT BONUSES", {px, y}, kTiny, kDimText);
            y += 13.0f;
        }
        y += 6.0f;
        if (fits.empty()) {
            const SDL_Color note = flash ? kRefused : kDimText;
            draw_text_wrapped("NO SPARE FITS THIS SLOT. PARTS DROP IN FLIGHT AND TRADERS STOP BETWEEN WAVES.",
                              {px, y}, width, kTiny, note, 13.0f);
        } else {
            draw_text(std::format("{} {} FIT:", fits.size(), fits.size() == 1 ? "SPARE" : "SPARES"), {px, y}, kTiny,
                      kBetter);
            y += 15.0f;
            for (std::size_t i = 0; i < fits.size() && i < 3 && y < panel.y + panel.h - 24.0f; ++i) {
                const Part& s = pilot->spares[fits[i]];
                draw_spare_row(s, {px + 24.0f, y + 1.0f}, px + width, rarity_color(s.rarity));
                y += 16.0f;
            }
            if (fits.size() > 3 && y < panel.y + panel.h - 14.0f) {
                draw_text(std::format("AND {} MORE", fits.size() - 3), {px + 24.0f, y}, kTiny, kDimText);
            }
        }
        const bool pad = prompts.device == Prompts::Device::Gamepad;
        if (game.docked()) {
            pad ? draw_prompt_row({{PB::Confirm, "SPARES"}, {PB::Pause, "FLY ON"}, {PB::Back, "TRADER"}}, 672.0f, prompts)
                : draw_prompt_row({{PB::Confirm, "SPARES"}, {PB::Back, "TRADER"}}, 672.0f, prompts);
        } else {
            pad ? draw_prompt_row({{PB::Confirm, "SPARES"}, {PB::Pause, "LAUNCH"}, {PB::Back, "HANGAR"}}, 672.0f, prompts)
                : draw_prompt_row({{PB::Confirm, "SPARES"}, {PB::Back, "HANGAR"}}, 672.0f, prompts);
        }
        return;
    }

    // The spares that fit, 4 at a time round the highlighted one.
    const int line = game.spare_line();
    const int n = static_cast<int>(fits.size());
    draw_text(std::format("SPARES FOR {}   {}/{}", slot_label(chosen), line + 1, n), {px, panel.y + 10.0f}, kSmall,
              kHighlight);
    constexpr int kVisible = 4;
    constexpr float kRow = 19.0f;
    const int first = std::clamp(line - kVisible / 2, 0, std::max(n - kVisible, 0));
    for (int i = first; i < std::min(first + kVisible, n); ++i) {
        const Part& s = pilot->spares[fits[static_cast<std::size_t>(i)]];
        const float y = panel.y + 28.0f + static_cast<float>(i - first) * kRow;
        if (i == line) {
            SDL_SetRenderDrawColor(sdl_, 255, 170, 90, static_cast<Uint8>(45 + 25 * pulse));
            const SDL_FRect row{panel.x + 4.0f, y - 3.0f, panel.w - 8.0f, kRow};
            SDL_RenderFillRect(sdl_, &row);
        }
        draw_spare_row(s, {px + 24.0f, y + 1.0f}, px + width, rarity_color(s.rarity));
    }

    // The highlighted spare: header and side-by-side comparison against the fitted part.
    const float y = panel.y + 32.0f + kVisible * kRow;
    SDL_SetRenderDrawColor(sdl_, 255, 196, 128, 60);
    SDL_RenderLine(sdl_, panel.x + 8.0f, y - 5.0f, panel.x + panel.w - 8.0f, y - 5.0f);
    draw_part_icon(*offer, {px + 18.0f, y + 16.0f}, 34.0f);
    draw_text(offer->name, {px + 42.0f, y + 2.0f}, offer->name.size() > 26 ? 1.5f : 1.8f, rarity_color(offer->rarity));
    draw_text(std::format("{}  LV {}   DISMANTLE +{}", rarity_label(offer->rarity), offer->level, scrap_value(*offer)),
              {px + 42.0f, y + 20.0f}, kTiny, kDimText);
    draw_part_comparison(pilot->hull, parts, pilot->skills, chosen, *offer, px, y + 38.0f);
    draw_prompt_row({{PB::Confirm, "FIT"}, {PB::Bomb, "DISMANTLE"}, {PB::Back, "SLOTS"}}, 672.0f, prompts);
}

void Renderer::draw_cargo(const Game& game, const Prompts& prompts) {
    const Pilot* pilot = game.pilot();
    if (pilot == nullptr) {
        return;
    }
    if (game.over_run()) {
        dim(0.78f);
    }
    const char* back_label = "HANGAR";
    switch (game.cargo_return()) {
        case Game::Screen::Playing: back_label = "RESUME"; break;
        case Game::Screen::Paused: back_label = "PAUSE"; break;
        case Game::Screen::Trader: back_label = "TRADER"; break;
        case Game::Screen::Loadout: back_label = "LOADOUT"; break;
        default: break;
    }
    const float x0 = kUiLeft;
    const float pulse = 0.5f + 0.5f * std::sin(game.screen_time() * 5.0f);
    const bool flash = flashing(game.refused());
    draw_text_centered("CARGO HOLD", 18.0f, 3.5f, kTitle);
    draw_text_centered(std::format("{} - {}", pilot->name, class_name(pilot->hull)), 50.0f, kSmall,
                       to_color(hull_accent(pilot->hull)));
    draw_text_centered(std::format("SALVAGE {}   HOLD {}/{}", pilot->salvage, pilot->spares.size(), kMaxSpares), 68.0f,
                       kSmall, kHighlight);

    // 8 x 3 cargo grid.
    constexpr float kCell = 52.0f;
    constexpr float kGap = 2.0f;
    constexpr float kGridW = kCargoCols * kCell + (kCargoCols - 1) * kGap;
    const float gx0 = x0 + (480.0f - kGridW) * 0.5f;
    constexpr float gy0 = 90.0f;
    for (int i = 0; i < kMaxSpares; ++i) {
        const int row = i / kCargoCols;
        const int col = i % kCargoCols;
        const SDL_FRect cell{gx0 + static_cast<float>(col) * (kCell + kGap),
                             gy0 + static_cast<float>(row) * (kCell + kGap), kCell, kCell};
        const bool on = !game.on_cargo_dismantle() && game.cursor() == i;
        const auto idx = static_cast<std::size_t>(i);
        const bool filled = idx < pilot->spares.size();
        SDL_SetRenderDrawColor(sdl_, 10, 13, 24, 230);
        SDL_RenderFillRect(sdl_, &cell);
        if (filled) {
            const SDL_Color rc = rarity_color(pilot->spares[idx].rarity);
            SDL_SetRenderDrawColor(sdl_, rc.r, rc.g, rc.b, 28);
            SDL_RenderFillRect(sdl_, &cell);
            draw_part_icon(pilot->spares[idx], {cell.x + kCell * 0.5f, cell.y + kCell * 0.5f - 2.0f}, 34.0f);
            const std::string lv = std::format("L{}", pilot->spares[idx].level);
            draw_text(lv, {cell.x + kCell - 3.0f - text_width(lv, 1.1f), cell.y + kCell - 11.0f}, 1.1f, rc);
        }
        if (on) {
            SDL_SetRenderDrawColor(sdl_, 255, 170, 90, static_cast<Uint8>(45 + 30 * pulse));
            SDL_RenderFillRect(sdl_, &cell);
        }
        SDL_Color edge = filled ? rarity_color(pilot->spares[idx].rarity, 190) : SDL_Color{90, 96, 118, 120};
        if (on) {
            edge = flash ? kRefused : kHighlight;
        }
        SDL_SetRenderDrawColor(sdl_, edge.r, edge.g, edge.b, edge.a);
        SDL_RenderRect(sdl_, &cell);
    }

    // Bulk dismantle bar by rarity (Scrap, Standard, Tuned).
    constexpr std::array<std::pair<Rarity, std::string_view>, Game::kDismantleButtons> kButtons{{
        {Rarity::Scrap, "SCRAP"},
        {Rarity::Standard, "STD"},
        {Rarity::Tuned, "TUNED"},
    }};
    constexpr float kBarY = gy0 + kCargoRows * (kCell + kGap) + 8.0f;
    constexpr float kBtnGap = 6.0f;
    const float btn_w = (kGridW - kBtnGap * 2.0f) / 3.0f;
    for (int i = 0; i < Game::kDismantleButtons; ++i) {
        const auto [rarity, tag] = kButtons[static_cast<std::size_t>(i)];
        const auto [count, payout] = preview_dismantle_by_rarity(pilot->spares, rarity);
        const bool on = game.on_cargo_dismantle() && game.cursor() == kMaxSpares + i;
        const SDL_FRect box{gx0 + static_cast<float>(i) * (btn_w + kBtnGap), kBarY, btn_w, 34.0f};
        SDL_SetRenderDrawColor(sdl_, 10, 13, 24, 230);
        SDL_RenderFillRect(sdl_, &box);
        if (on) {
            SDL_SetRenderDrawColor(sdl_, 255, 170, 90, static_cast<Uint8>(45 + 25 * pulse));
            SDL_RenderFillRect(sdl_, &box);
        }
        const SDL_Color rc = rarity_color(rarity);
        const SDL_Color edge = on ? (flash ? kRefused : kHighlight) : SDL_Color{rc.r, rc.g, rc.b, 140};
        SDL_SetRenderDrawColor(sdl_, edge.r, edge.g, edge.b, edge.a);
        SDL_RenderRect(sdl_, &box);
        const std::string top = std::format("ALL {} {}", tag, count);
        draw_text(top, {box.x + (box.w - text_width(top, 1.3f)) * 0.5f, box.y + 5.0f}, 1.3f,
                  count > 0 ? rc : kDimText);
        const std::string bot = count > 0 ? std::format("+{} SALVAGE", payout) : std::string("NONE");
        draw_text(bot, {box.x + (box.w - text_width(bot, 1.2f)) * 0.5f, box.y + 19.0f}, 1.2f,
                  count > 0 ? kHighlight : kDimText);
    }

    // Detail and comparison panel.
    const SDL_FRect panel{x0 + 10.0f, kBarY + 42.0f, 460.0f, 354.0f};
    draw_panel(panel);
    const float px = panel.x + 14.0f;
    const float width = panel.w - 28.0f;
    if (const Part* selected = game.cargo_part()) {
        const int target_slot = game.cargo_install_slot(*selected);
        draw_part_icon(*selected, {px + 24.0f, panel.y + 32.0f}, 46.0f);
        draw_text(selected->name, {px + 56.0f, panel.y + 12.0f}, selected->name.size() > 26 ? 1.6f : 2.0f,
                  rarity_color(selected->rarity));
        draw_text(std::format("{} {}  LV {}   DISMANTLE +{}", rarity_label(selected->rarity), slot_label(target_slot),
                              selected->level, scrap_value(*selected)),
                  {px + 56.0f, panel.y + 36.0f}, kTiny, kDimText);
        float y = draw_text_wrapped(part_description(*selected), {px, panel.y + 62.0f}, width, kTiny, kText, 13.0f);
        y += 8.0f;
        draw_part_comparison(pilot->hull, pilot->outfit.parts, pilot->skills, target_slot, *selected, px, y);
        draw_prompt_row({{PB::Confirm, "FIT"}, {PB::Bomb, "DISMANTLE"}, {PB::Back, back_label}}, 672.0f, prompts);
    } else if (game.on_cargo_dismantle()) {
        const Rarity r = game.cargo_dismantle_rarity();
        const auto [count, payout] = preview_dismantle_by_rarity(pilot->spares, r);
        draw_text(std::format("DISMANTLE ALL {} PARTS", rarity_label(r)), {px, panel.y + 20.0f}, 2.0f, rarity_color(r));
        const std::string info = count > 0
                                     ? std::format("REMOVES {} {} FROM CARGO AND BANKS {} SALVAGE. PROTOTYPES ARE NEVER BULK DISMANTLED.",
                                                   count, count == 1 ? "PART" : "PARTS", payout)
                                     : std::string("NO PARTS OF THIS RARITY ARE IN CARGO RIGHT NOW.");
        draw_text_wrapped(info, {px, panel.y + 52.0f}, width, kSmall, count > 0 ? kText : (flash ? kRefused : kDimText),
                          kSmallLine);
        draw_prompt_row({{PB::Confirm, "DISMANTLE ALL"}, {PB::Back, back_label}}, 672.0f, prompts);
    } else {
        draw_text("EMPTY CARGO CELL", {px, panel.y + 20.0f}, 2.0f, kDimText);
        draw_text_wrapped("PARTS FOUND IN FLIGHT AND BOUGHT AT TRADERS FILL THIS 8X3 GRID. PICK A PART TO FIT OR DISMANTLE IT OR USE THE ROW ABOVE TO DISMANTLE BY RARITY.",
                          {px, panel.y + 52.0f}, width, kSmall, kText, kSmallLine);
        float y = panel.y + 132.0f;
        for (const Rarity r : {Rarity::Prototype, Rarity::Tuned, Rarity::Standard, Rarity::Scrap}) {
            const auto [count, payout] = preview_dismantle_by_rarity(pilot->spares, r);
            draw_text(std::format("{}: {}  +{} SALVAGE", rarity_label(r), count, payout), {px, y}, kSmall,
                      count > 0 ? rarity_color(r) : kDimText);
            y += 18.0f;
        }
        draw_prompt_row({{PB::Back, back_label}}, 672.0f, prompts);
    }
}

void Renderer::draw_skills(const Game& game, const Prompts& prompts) {
    const Pilot* pilot = game.pilot();
    if (pilot == nullptr) {
        return;
    }
    const Hull hull = pilot->hull;
    const int lv = pilot->level();
    const int avail = pilot->unspent_skill_points();
    const int spent = spent_skill_points(pilot->skills);
    const std::int64_t rcost = respec_cost(lv);
    const Tint3 accent_t = hull_accent(hull);
    const SDL_Color accent = to_color(accent_t);
    const float x0 = kUiLeft;
    const float pulse = 0.5f + 0.5f * std::sin(game.screen_time() * 5.0f);
    const bool flash = flashing(game.refused());

    draw_text_centered("SKILLS", 16.0f, 3.5f, kTitle);
    draw_text_centered(std::format("{} - {}  LV {}", pilot->name, class_name(hull), lv), 48.0f, 1.7f, accent);
    draw_text_centered(std::format("POINTS {}   SALVAGE {}", avail, pilot->salvage), 66.0f, 1.6f,
                       avail > 0 ? kBetter : kHighlight);

    const auto branches = branch_names(hull);
    const auto list = class_skills(hull);
    constexpr float kColW = 148.0f;
    constexpr float kColGap = 8.0f;
    constexpr float kGridX = 10.0f;
    constexpr float kHdrY = 86.0f;
    constexpr float kGridY = 112.0f;
    constexpr float kCellH = 44.0f;
    constexpr float kCellGap = 5.0f;

    for (int b = 0; b < kSkillBranches; ++b) {
        const float cx = x0 + kGridX + static_cast<float>(b) * (kColW + kColGap);
        const int bpts = branch_points(pilot->skills, b);
        const SDL_FRect hdr{cx, kHdrY, kColW, 20.0f};
        SDL_SetRenderDrawColor(sdl_, 16, 22, 36, 230);
        SDL_RenderFillRect(sdl_, &hdr);
        SDL_SetRenderDrawColor(sdl_, accent.r, accent.g, accent.b, 140);
        SDL_RenderRect(sdl_, &hdr);
        const std::string btitle = std::format("{} {}", branches[static_cast<std::size_t>(b)], bpts);
        const float bpx = text_width(btitle, 1.3f) > kColW - 8.0f ? 1.15f : 1.3f;
        draw_text(btitle, {cx + (kColW - text_width(btitle, bpx)) * 0.5f, kHdrY + 6.0f}, bpx, accent);

        for (int t = 0; t < kSkillsPerBranch; ++t) {
            const int idx = skill_index(b, t);
            const SkillSpec& spec = list[static_cast<std::size_t>(idx)];
            const int rank = pilot->skills[static_cast<std::size_t>(idx)];
            const bool unlocked = skill_unlocked(pilot->skills, idx);
            const bool on = !game.on_skill_respec() && game.cursor() == idx;
            const float cy = kGridY + static_cast<float>(t) * (kCellH + kCellGap);
            const SDL_FRect cell{cx, cy, kColW, kCellH};
            SDL_SetRenderDrawColor(sdl_, unlocked ? 12 : 8, unlocked ? 16 : 10, unlocked ? 28 : 18, 230);
            SDL_RenderFillRect(sdl_, &cell);
            if (rank > 0) {
                SDL_SetRenderDrawColor(sdl_, accent.r, accent.g, accent.b, static_cast<Uint8>(rank == kMaxSkillRank ? 44 : 24));
                SDL_RenderFillRect(sdl_, &cell);
            }
            if (on) {
                SDL_SetRenderDrawColor(sdl_, 255, 170, 90, static_cast<Uint8>(45 + 25 * pulse));
                SDL_RenderFillRect(sdl_, &cell);
            }
            SDL_Color edge = !unlocked ? SDL_Color{62, 66, 82, 130}
                                       : (rank == kMaxSkillRank ? kBetter
                                                                : (rank > 0 ? accent : SDL_Color{120, 128, 152, 160}));
            if (on) {
                edge = flash ? kRefused : kHighlight;
            }
            SDL_SetRenderDrawColor(sdl_, edge.r, edge.g, edge.b, edge.a);
            SDL_RenderRect(sdl_, &cell);

            const float npx = text_width(spec.name, 1.3f) > kColW - 10.0f ? 1.15f : 1.3f;
            const SDL_Color name_col = !unlocked ? kDimText : (rank == kMaxSkillRank ? kBetter : (on ? kHighlight : kText));
            draw_text(spec.name, {cx + 6.0f, cy + 7.0f}, npx, name_col);

            // Five rank pips on the bottom-left and rank/lock tag on the bottom-right.
            for (int p = 0; p < kMaxSkillRank; ++p) {
                const SDL_FRect pip{cx + 6.0f + static_cast<float>(p) * 11.0f, cy + 28.0f, 8.0f, 5.0f};
                if (p < rank) {
                    const SDL_Color pc = rank == kMaxSkillRank ? kBetter : kHighlight;
                    SDL_SetRenderDrawColor(sdl_, pc.r, pc.g, pc.b, 245);
                } else {
                    SDL_SetRenderDrawColor(sdl_, 46, 52, 68, 180);
                }
                SDL_RenderFillRect(sdl_, &pip);
            }
            const std::string tag = unlocked ? std::format("{}/{}", rank, kMaxSkillRank)
                                             : std::format("REQ {}", kSkillTierReq[static_cast<std::size_t>(t)]);
            draw_text(tag, {cx + kColW - 6.0f - text_width(tag, 1.2f), cy + 26.0f}, 1.2f,
                      unlocked ? (rank > 0 ? kHighlight : kDimText) : SDL_Color{130, 115, 110, 200});
        }
    }

    // Respec All button below the 3x6 tree.
    constexpr float kRespecY = kGridY + kSkillsPerBranch * (kCellH + kCellGap) + 4.0f;
    const bool on_respec = game.on_skill_respec();
    const bool can_respec = can_respec_skills(lv, pilot->skills, pilot->salvage);
    const SDL_FRect rbox{x0 + kGridX, kRespecY, 460.0f, 28.0f};
    SDL_SetRenderDrawColor(sdl_, 12, 16, 28, 230);
    SDL_RenderFillRect(sdl_, &rbox);
    if (on_respec) {
        SDL_SetRenderDrawColor(sdl_, 255, 170, 90, static_cast<Uint8>(45 + 25 * pulse));
        SDL_RenderFillRect(sdl_, &rbox);
    }
    const SDL_Color redge = on_respec ? (flash ? kRefused : kHighlight)
                                      : (can_respec ? SDL_Color{255, 196, 128, 150} : SDL_Color{80, 86, 108, 120});
    SDL_SetRenderDrawColor(sdl_, redge.r, redge.g, redge.b, redge.a);
    SDL_RenderRect(sdl_, &rbox);
    const std::string rlabel = spent > 0 ? std::format("RESPEC ALL SKILLS - {} SALVAGE", rcost)
                                         : std::string("RESPEC ALL SKILLS - NONE SPENT");
    draw_text(rlabel, {rbox.x + (rbox.w - text_width(rlabel, 1.5f)) * 0.5f, rbox.y + 9.0f}, 1.5f,
              can_respec ? (on_respec ? kHighlight : kText) : (on_respec && flash ? kRefused : kDimText));

    // Bottom detail panel.
    const SDL_FRect panel{x0 + 10.0f, kRespecY + 34.0f, 460.0f, 206.0f};
    draw_panel(panel);
    const float px = panel.x + 14.0f;
    const float width = panel.w - 28.0f;
    if (on_respec) {
        draw_text("RESPEC ALL SKILLS", {px, panel.y + 16.0f}, 2.2f, kHighlight);
        const std::string info =
            spent > 0 ? std::format("REFUNDS ALL {} SPENT SKILL POINTS FOR {} SALVAGE. COST RISES WITH PILOT LEVEL.",
                                    spent, rcost)
                      : std::string("INVEST SKILL POINTS IN ANY OF THE THREE BRANCHES ABOVE. YOU CAN RESPEC HERE LATER.");
        draw_text_wrapped(info, {px, panel.y + 48.0f}, width, kSmall, can_respec ? kText : kDimText, kSmallLine);
        if (spent > 0 && pilot->salvage < rcost) {
            draw_text(std::format("NEED {} MORE SALVAGE", rcost - pilot->salvage), {px, panel.y + 116.0f}, kSmall,
                      kWorse);
        }
        if (game.respeccing()) {
            dim(0.6f);
            draw_panel({kUiLeft + 40.0f, 250.0f, 400.0f, 200.0f});
            draw_text_centered("RESPEC SKILLS?", 282.0f, 4.0f, kTitle);
            draw_text_centered(std::format("COSTS {} SALVAGE", rcost), 338.0f, 2.6f, kHighlight);
            draw_text_centered(std::format("REFUNDS {} SKILL {}", spent, spent == 1 ? "POINT" : "POINTS"), 380.0f, 2.0f,
                               kDimText);
            draw_prompt_row({{PB::Confirm, "RESPEC"}, {PB::Back, "KEEP"}}, 422.0f, prompts);
            return;
        }
        draw_prompt_row({{PB::Confirm, "RESPEC"}, {PB::Back, "HANGAR"}}, 672.0f, prompts);
        return;
    }

    const int idx = std::clamp(game.cursor(), 0, kClassSkillCount - 1);
    const SkillSpec& spec = list[static_cast<std::size_t>(idx)];
    const int rank = pilot->skills[static_cast<std::size_t>(idx)];
    const bool unlocked = skill_unlocked(pilot->skills, idx);
    draw_text(spec.name, {px, panel.y + 14.0f}, 2.2f, rank == kMaxSkillRank ? kBetter : kHighlight);
    draw_text(std::format("{}  TIER {}  RANK {}/{}", branches[static_cast<std::size_t>(spec.branch)], spec.tier + 1,
                          rank, kMaxSkillRank),
              {px, panel.y + 36.0f}, kTiny, accent);
    float y = draw_text_wrapped(spec.description, {px, panel.y + 56.0f}, width, kTiny, kText, 13.0f);
    y += 10.0f;
    if (!unlocked) {
        const int need = kSkillTierReq[static_cast<std::size_t>(spec.tier)];
        const int have = branch_points(pilot->skills, spec.branch);
        draw_text(std::format("LOCKED - SPEND {} MORE {} IN {}", need - have, need - have == 1 ? "PT" : "PTS",
                              branches[static_cast<std::size_t>(spec.branch)]),
                  {px, y}, kTiny, flash ? kRefused : kWorse);
        y += 16.0f;
    }
    if (rank > 0) {
        draw_text(std::format("CURRENT: {}", skill_rank_summary(hull, idx, rank)), {px, y}, kTiny, kBetter);
        y += 16.0f;
    }
    if (rank < kMaxSkillRank) {
        draw_text(std::format("NEXT: {}", skill_rank_summary(hull, idx, rank + 1)), {px, y}, kTiny,
                  unlocked && avail > 0 ? kHighlight : kDimText);
    } else {
        draw_text("MAX RANK REACHED", {px, y}, kTiny, kBetter);
    }
    draw_prompt_row({{PB::Confirm, "RANK UP"}, {PB::Back, "HANGAR"}}, 672.0f, prompts);
}

void Renderer::draw_chart(const Game& game, const MissionLog& log, Vec2 origin) {
    const float time = game.screen_time();
    const auto list = missions();
    const MissionSpec& chosen = game.highlighted_mission();
    const auto at = [&](const MissionSpec& m) { return origin + m.chart; };

    // The region's sky, seen through the chart's glass.
    const SDL_Rect clip{static_cast<int>(origin.x), static_cast<int>(origin.y), static_cast<int>(kChartWidth),
                        static_cast<int>(kChartHeight)};
    const SDL_FRect frame{origin.x, origin.y, kChartWidth, kChartHeight};
    draw_panel(frame);
    SDL_SetRenderClipRect(sdl_, &clip);
    constexpr int kMoon = BackgroundSim::kPlanetCount - 1;
    draw_planet(kMoon, origin + Vec2{233.0f, 199.0f}, time, 0.64f, 0.35f);
    SDL_SetRenderDrawColor(sdl_, 140, 170, 220, 18);
    for (float x = 36.0f; x < kChartWidth; x += 36.0f) {
        SDL_RenderLine(sdl_, origin.x + x, origin.y, origin.x + x, origin.y + kChartHeight);
    }
    for (float y = 36.0f; y < kChartHeight; y += 36.0f) {
        SDL_RenderLine(sdl_, origin.x, origin.y + y, origin.x + kChartWidth, origin.y + y);
    }

    const auto marker_scale = [](const MissionSpec& m) { return m.kind == MissionKind::Boss ? 1.25f : 1.0f; };

    // Routes: grey until the mission they come from is beaten, and bright, with dashes that run
    // towards what they lead to, once that is open too.
    const auto route = [&](const MissionSpec& from, const MissionSpec& to) {
        const bool beaten = mission_beaten(from, log);
        const bool open = beaten && mission_open(to, log);
        const Vec2 a = at(from);
        const Vec2 d = at(to) - a;
        const float length = d.length();
        const Vec2 dir = d * (1.0f / std::max(length, 1.0f));
        constexpr float kDash = 7.0f;
        constexpr float kStep = 14.0f;
        const float shift = open && !mission_beaten(to, log) ? std::fmod(time * 18.0f, kStep) : 0.0f;
        const SDL_FColor color = open ? fcolor(255, 196, 120, 0.85f)
                                      : (beaten ? fcolor(215, 165, 105, 0.45f) : fcolor(130, 145, 175, 0.4f));
        const float start = 27.0f * marker_scale(from);
        const float end = length - 27.0f * marker_scale(to);
        for (float s = start + shift - kStep; s < end; s += kStep) {
            const float s0 = std::max(s, start);
            const float s1 = std::min(s + kDash, end);
            if (s0 < s1) {
                thick_line(a + dir * s0, a + dir * s1, open ? 2.6f : 1.8f, color);
            }
        }
    };
    for (const MissionSpec& to : list) {
        if (to.region != chosen.region) {
            continue;
        }
        for (const std::string_view id : to.after) {
            if (const MissionSpec* from = find_mission(id)) {
                route(*from, to);
            }
        }
        if (to.kind == MissionKind::Boss) {
            // It opens on how much of the region is beaten, so every way that ends points to it.
            for (const MissionSpec& from : list) {
                const bool goes_on = std::ranges::any_of(list, [&](const MissionSpec& m) {
                    return std::ranges::find(m.after, from.id) != m.after.end();
                });
                if (from.region == to.region && &from != &to && !goes_on) {
                    route(from, to);
                }
            }
        }
    }

    for (const MissionSpec& m : list) {
        if (m.region != chosen.region) {
            continue;
        }
        const Vec2 c = at(m);
        const bool beaten = mission_beaten(m, log);
        const bool open = mission_open(m, log);
        const bool on = &m == &chosen;
        const float size = marker_scale(m);
        if (on) {
            const float pulse = 0.5f + 0.5f * std::sin(time * 5.0f);
            draw_tinted("fx_glow", c, 2.7f * size, {1.0f, 0.8f, 0.5f}, 0.3f + 0.15f * pulse);
            // Four corners closing on the marker.
            const float r = (25.0f + 2.0f * pulse) * size;
            const SDL_FColor col = fcolor(255, 236, 200, 0.95f);
            for (const Vec2 s : {Vec2{-1.0f, -1.0f}, Vec2{1.0f, -1.0f}, Vec2{-1.0f, 1.0f}, Vec2{1.0f, 1.0f}}) {
                const Vec2 corner = c + s * r;
                thick_line(corner, corner - Vec2{s.x * 9.0f, 0.0f}, 2.0f, col);
                thick_line(corner, corner - Vec2{0.0f, s.y * 9.0f}, 2.0f, col);
            }
        } else if (open && !beaten) {
            const float pulse = 0.5f + 0.5f * std::sin(time * 3.0f + c.x);
            draw_tinted("fx_glow", c, 2.3f * size, {1.0f, 0.72f, 0.36f}, 0.12f + 0.16f * pulse);
        }
        draw_sprite(beaten ? "map_beaten" : (open ? "map_open" : "map_locked"), c, size);
        draw_sprite(kind_icon(m.kind), c, size * 0.86f, 0.0f, open ? 1.0f : 0.4f);
        if (const MissionRecord* r = find_record(log, m.id); r != nullptr && r->bonus) {
            const Vec2 pin = c + Vec2{17.0f, -17.0f} * size;
            draw_star(pin, 10.0f, fcolor(40, 26, 8, 1.0f));
            draw_star(pin, 7.5f, fcolor(255, 208, 84, 1.0f));
        }
        const SDL_Color label = on ? kHighlight : (open ? kText : kDimText);
        const float px = 1.3f;
        const float w = text_width(m.name, px);
        const float left = origin.x + 8.0f;
        const float x = std::clamp(c.x - w * 0.5f, left, std::max(left, origin.x + kChartWidth - 8.0f - w));
        const float y = c.y + 29.0f * size + 3.0f;  // clear of the corners around a highlighted marker
        const SDL_FRect back{x - 4.0f, y - 3.0f, w + 8.0f, 15.0f};  // a route may run behind it
        SDL_SetRenderDrawColor(sdl_, 8, 11, 20, 190);
        SDL_RenderFillRect(sdl_, &back);
        draw_text(m.name, {x, y}, px, label);
    }
    SDL_SetRenderClipRect(sdl_, nullptr);
}

void Renderer::draw_star(Vec2 centre, float r, SDL_FColor color) {
    std::array<SDL_Vertex, 11> v{};
    std::array<int, 30> index{};
    v[0] = {.position = {centre.x, centre.y}, .color = color, .tex_coord = {}};
    for (int i = 0; i < 10; ++i) {
        const float a = static_cast<float>(i) * std::numbers::pi_v<float> / 5.0f;
        const float reach = i % 2 == 0 ? r : r * 0.45f;
        const auto k = static_cast<std::size_t>(i);
        v[k + 1] = {.position = {centre.x + std::sin(a) * reach, centre.y - std::cos(a) * reach}, .color = color, .tex_coord = {}};
        index[k * 3 + 1] = i + 1;
        index[k * 3 + 2] = (i + 1) % 10 + 1;
    }
    SDL_RenderGeometry(sdl_, nullptr, v.data(), static_cast<int>(v.size()), index.data(), static_cast<int>(index.size()));
}

void Renderer::draw_missions(const Game& game, const Prompts& prompts) {
    const Pilot* pilot = game.pilot();
    if (pilot == nullptr) {
        return;
    }
    const MissionLog& log = pilot->missions;
    const MissionSpec& m = game.highlighted_mission();
    const auto in_region = [&](const MissionSpec& s) { return s.region == m.region; };
    const auto total = std::ranges::count_if(missions(), in_region);
    const auto beaten = std::ranges::count_if(
        missions(), [&](const MissionSpec& s) { return in_region(s) && mission_beaten(s, log); });
    draw_text_centered(region_name(m.region), 26.0f, 4.0f, kTitle);
    const std::string progress =
        std::format("{} OF {} BEATEN   RANKED {}   BOUNTY {}", beaten, total, ordinal(board_rank(log)),
                                             amount_text(pilot->bounty));
    draw_text_centered(progress, 64.0f, fit_pixel(progress, 1.8f, kChartWidth), kDimText);
    constexpr float kX = kUiLeft + 24.0f;
    draw_chart(game, log, {kX, 88.0f});

    const bool open = mission_open(m, log);
    const SDL_FRect panel{kX, 456.0f, kChartWidth, 196.0f};
    draw_panel(panel);
    const float x = panel.x + 16.0f;
    const float right = panel.x + panel.w - 16.0f;
    const float width = panel.w - 32.0f;
    const std::string kind = m.kind == MissionKind::Boss
                                 ? std::string(mission_kind_name(m.kind))
                                 : std::format("{}  {}", mission_role_name(m.role), mission_kind_name(m.kind));
    draw_text(m.name, {x, panel.y + 13.0f}, fit_pixel(m.name, 2.1f, width - text_width(kind, 1.6f) - 12.0f),
              open ? kHighlight : kDimText);
    draw_text(kind, {right - text_width(kind, 1.6f), panel.y + 16.0f}, 1.6f,
              m.kind == MissionKind::Boss ? SDL_Color{240, 120, 105, 255} : SDL_Color{165, 220, 255, 235});
    draw_text_wrapped(m.briefing, {x, panel.y + 38.0f}, width, 1.6f, open ? kText : kDimText, 16.0f);
    const MissionRecord* const record = find_record(log, m.id);
    // What to do, what more there is to do, and what it pays.
    constexpr float kLabelWidth = 90.0f;
    const auto row = [&](std::string_view label, std::string_view text, float y, SDL_Color color) {
        draw_text(label, {x, y + 1.0f}, 1.4f, kDimText);
        draw_text(text, {x + kLabelWidth, y}, fit_pixel(text, 1.7f, width - kLabelWidth), color);
    };
    row("OBJECTIVE", mission_objective(m), panel.y + 82.0f, open ? kHighlight : kDimText);
    if (!m.bonus.text.empty()) {
        const bool done = record != nullptr && record->bonus;
        row("BONUS", std::format("{}  +{} SALVAGE", m.bonus.text, m.bonus.salvage), panel.y + 106.0f,
            open ? (done ? kBetter : kText) : kDimText);
        const SDL_FColor gold = fcolor(255, 208, 84, 1.0f);
        const SDL_FColor empty = fcolor(90, 98, 118, 1.0f);
        draw_star({x + kLabelWidth - 14.0f, panel.y + 111.0f}, 7.0f, done ? gold : empty);
    }
    std::string reward = "A PART";
    if (m.salvage > 0) {
        reward += std::format("  {} SALVAGE", m.salvage);
    } else if (m.kind == MissionKind::Catch) {
        reward += "  1 SALVAGE A PARCEL";
    }
    reward += std::format("  {} XP", m.xp);
    row("REWARD", reward, panel.y + 130.0f, open ? kText : kDimText);
    SDL_SetRenderDrawColor(sdl_, 255, 196, 128, 70);
    SDL_RenderLine(sdl_, x, panel.y + 152.0f, right, panel.y + 152.0f);
    const float foot = panel.y + 166.0f;
    if (!open) {
        const std::string lock = mission_lock_text(m, log);
        draw_text(lock, {x, foot}, fit_pixel(lock, 1.7f, width), flashing(game.refused()) ? kRefused : kText);
    } else if (record != nullptr) {
        // None yet if it has only been won from a later act.
        const std::string best = record->best_seconds > 0
                                     ? std::format("BEST {:07}   FASTEST {}   WON {}", record->best_score,
                                                   clock_text(record->best_seconds), record->wins)
                                     : std::format("WON {}   NOT YET FROM THE START", record->wins);
        draw_text(best, {x, foot}, fit_pixel(best, 1.6f, width), kBetter);
    } else {
        draw_text("NOT BEATEN YET", {x, foot}, 1.6f, kDimText);
    }
    if (open) {
        draw_prompt_row({{PB::Confirm, "FLY"}, {PB::Bomb, "STORY"}, {PB::Back, "HANGAR"}},
                        676.0f, prompts);
    } else {
        draw_prompt_row({{PB::Move, "CHOOSE"}, {PB::Back, "HANGAR"}}, 676.0f, prompts);
    }
}

void Renderer::draw_scene(const Game& game, const Prompts& prompts) {
    const MissionSpec* mission = game.scene_mission();
    if (mission == nullptr) {
        return;
    }
    const Speech* line = game.scene_line();
    const auto replies = game.scene_replies();
    draw_text_centered(mission->name, 26.0f, fit_pixel(mission->name, 3.2f, kUiWidth - 40.0f), kTitle);

    // Who is talking, or whoever the pilot is about to answer.
    const Speech* face = line != nullptr ? line : game.scene_last_line();
    constexpr float kFaceScale = 1.38f;
    const SDL_FRect frame{(kUiWidth - 200.0f * kFaceScale) * 0.5f, 66.0f, 200.0f * kFaceScale, 240.0f * kFaceScale};
    if (face != nullptr) {
        draw_sprite(speaker_face(face->who), {frame.x + frame.w * 0.5f, frame.y + frame.h * 0.5f}, kFaceScale);
    }
    SDL_SetRenderDrawColor(sdl_, 255, 196, 128, 110);
    SDL_RenderRect(sdl_, &frame);

    constexpr float kX = kUiLeft + 24.0f;
    const SDL_FRect panel{kX, 412.0f, 432.0f, 176.0f};
    draw_panel(panel);
    const float x = panel.x + 16.0f;
    if (line != nullptr) {
        draw_text(speaker_name(line->who), {x, panel.y + 16.0f}, 2.4f, kHighlight);
        // Written out as it is said. The rows are broken for the whole line, so no word jumps.
        constexpr float kPixel = 1.8f;
        constexpr float kLeading = 28.0f;
        std::string_view rest = line->text;
        std::size_t said = game.scene_said();
        float y = panel.y + 50.0f;
        while (!rest.empty() && said > 0) {
            std::size_t take = rest.size() > kSceneRow ? rest.rfind(' ', kSceneRow) : rest.size();
            take = take == std::string_view::npos || take == 0 ? kSceneRow : take;
            draw_text(rest.substr(0, std::min(take, said)), {x, y}, kPixel, kText);
            const std::size_t used = std::min(rest.find_first_not_of(' ', take), rest.size());
            rest.remove_prefix(used);
            said -= std::min(said, used);
            y += kLeading;
        }
    } else {
        const Pilot* p = game.pilot();
        draw_text(p != nullptr ? std::string_view(p->name) : "YOU", {x, panel.y + 16.0f}, 2.4f, SDL_Color{165, 220, 255, 255});
        for (std::size_t i = 0; i < replies.size(); ++i) {
            const bool on = static_cast<int>(i) == game.cursor();
            const float y = panel.y + 58.0f + static_cast<float>(i) * 44.0f;
            if (on) {
                SDL_SetRenderDrawColor(sdl_, 255, 170, 90, 45);
                const SDL_FRect bar{panel.x + 6.0f, y - 11.0f, panel.w - 12.0f, 36.0f};
                SDL_RenderFillRect(sdl_, &bar);
                draw_text(">", {x, y}, 2.0f, kHighlight);
            }
            draw_text(replies[i].text, {x + 18.0f, y}, 2.0f, on ? kHighlight : kText);
        }
    }
    // Where we are in it.
    const auto [at, count] = game.scene_progress();
    for (std::size_t i = 0; i < count; ++i) {
        const float px = kUiWidth * 0.5f + (static_cast<float>(i) - static_cast<float>(count - 1) * 0.5f) * 14.0f;
        const SDL_FRect dot{px - 2.5f, 602.0f, 5.0f, 5.0f};
        SDL_SetRenderDrawColor(sdl_, 255, 196, 128, i == at ? 255 : 80);
        SDL_RenderFillRect(sdl_, &dot);
    }
    const std::string_view on = line == nullptr ? "ANSWER" : "NEXT";
    if (game.scene_leaves_for_map()) {
        draw_prompt_row({{PB::Confirm, on}, {PB::Bomb, "SKIP"}, {PB::Back, "MAP"}}, 640.0f, prompts);
    } else {
        draw_prompt_row({{PB::Confirm, on}, {PB::Bomb, "SKIP"}}, 640.0f, prompts);
    }
}

void Renderer::draw_trader(const Game& game, const Prompts& prompts) {
    const World& world = game.world();
    const Pilot* pilot = game.pilot();
    dim(0.85f);  // the run's banners mustn't show through the stock
    const SDL_FRect panel{kUiLeft + 24.0f, 66.0f, 432.0f, 588.0f};
    draw_panel(panel);
    draw_text_centered("TRADER", 80.0f, 4.5f, kTitle);
    const std::int64_t wallet = pilot != nullptr ? pilot->salvage : 0;
    // A refusal flashes what stood in the way: the full hold, or else the salvage.
    const bool refused = flashing(game.refused());
    draw_text_centered(std::format("SALVAGE {} + {} BANKED", world.salvage(), wallet), 122.0f, 2.0f,
                       refused && !world.cargo_full() ? kRefused : kHighlight);
    const std::size_t aboard = (pilot != nullptr ? pilot->spares.size() : 0) + world.found().size();
    draw_text_centered(world.cargo_full() ? std::string("CARGO FULL") : std::format("CARGO {}/{}", aboard, kMaxSpares),
                       144.0f, 2.0f, world.cargo_full() ? (refused ? kRefused : kWorse) : kDimText);

    const auto& offers = world.trader_offers();
    const float pulse = 0.5f + 0.5f * std::sin(game.screen_time() * 5.0f);
    constexpr float kTop = 172.0f;
    constexpr float kRow = 58.0f;
    constexpr float kX = kUiLeft + 40.0f;
    const int line = game.trader_line();
    for (std::size_t i = 0; i < offers.size(); ++i) {
        const Part& part = offers[i];
        const bool on = static_cast<int>(i) == line;
        const float y = kTop + static_cast<float>(i) * kRow;
        if (on) {
            draw_highlight(y - 5.0f, y + 48.0f, pulse);
        }
        const std::int64_t price = part_value(part);
        const bool afford = price - std::min(price, std::max<std::int64_t>(world.salvage(), 0)) <= wallet;
        draw_part_icon(part, {kX + 20.0f, y + 20.0f}, 38.0f);
        draw_text(part.name, {kX + 48.0f, y}, part.name.size() > 24 ? 1.55f : 1.8f, rarity_color(part.rarity));
        draw_text(std::format("{} {}  LV {}  COST {}", rarity_label(part.rarity), upper(std::string(kind_key(part.kind))),
                              part.level, price),
                  {kX + 48.0f, y + 18.0f}, kTiny, afford ? kDimText : kWorse);
        draw_text(part_summary(part, " "), {kX + 48.0f, y + 32.0f}, kTiny, kText);
    }
    // Then the hangar, Leave, and (after a boss) End Mission.
    const int hangar = game.trader_hangar_line();
    const bool can_extract = game.trader_can_extract();
    const float hangar_y = kTop + static_cast<float>(offers.size()) * kRow + 6.0f;
    const float leave_y = hangar_y + 28.0f;
    const float extract_y = leave_y + 28.0f;
    if (line == hangar) {
        draw_highlight(hangar_y - 5.0f, hangar_y + 21.0f, pulse);
    } else if (line == hangar + 1) {
        draw_highlight(leave_y - 5.0f, leave_y + 21.0f, pulse);
    } else if (can_extract && line == hangar + 2) {
        draw_highlight(extract_y - 5.0f, extract_y + 21.0f, pulse);
    }
    draw_text_centered("HANGAR", hangar_y, 2.4f, line == hangar ? kHighlight : kText);
    draw_text_centered(offers.empty() ? "SOLD OUT - LEAVE" : "LEAVE", leave_y, 2.4f,
                       line == hangar + 1 ? kHighlight : kText);
    if (can_extract) {
        draw_text_centered("END MISSION", extract_y, 2.4f, line == hangar + 2 ? kBetter : kText);
    }

    // What the highlighted line is: offers compare directly against the currently equipped part.
    const float note_y = (can_extract ? extract_y : leave_y) + 32.0f;
    const float note_w = 400.0f;
    SDL_SetRenderDrawColor(sdl_, 255, 196, 128, 60);
    SDL_RenderLine(sdl_, panel.x + 12.0f, note_y - 8.0f, panel.x + panel.w - 12.0f, note_y - 8.0f);
    if (line >= 0 && line < hangar) {
        const Part& offer = offers[static_cast<std::size_t>(line)];
        if (pilot != nullptr) {
            const int target_slot = game.cargo_install_slot(offer);
            draw_part_comparison(pilot->hull, pilot->outfit.parts, pilot->skills, target_slot, offer, kX, note_y, false);
        } else {
            draw_text_wrapped(part_description(offer), {kX, note_y}, note_w, kTiny, kDimText, 13.0f);
        }
    } else if (line == hangar) {
        draw_text_wrapped("DOCK AND REFIT WITH YOUR CARGO AND WHAT THIS RUN HAS FOUND OR BOUGHT. THE RUN WAITS.",
                          {kX, note_y}, note_w, kTiny, kDimText, 13.0f);
    } else if (can_extract && line == hangar + 2) {
        draw_text_wrapped("MISSION COMPLETE. BANK ALL SALVAGE AND LOOT AND OPEN THE RESULT SCREEN.",
                          {kX, note_y}, note_w, kTiny, kBetter, 13.0f);
    }
    const char* confirm = line == hangar ? "DOCK"
                                         : (line == hangar + 1 ? "LEAVE"
                                                               : (can_extract && line == hangar + 2 ? "EXTRACT" : "BUY"));
    draw_prompt_row({{PB::Confirm, confirm}, {PB::Back, "LEAVE"}}, 672.0f, prompts);
}

// ---------------------------------------------------------------- pilots

void Renderer::draw_pilots(const Game& game, float time_seconds, const Prompts& prompts) {
    draw_text_centered("PILOTS", 36.0f, 4.0f, kTitle);
    constexpr float kTop = 96.0f;
    constexpr float kRow = 82.0f;
    constexpr float kHeight = 68.0f;
    const float pulse = 0.5f + 0.5f * std::sin(game.screen_time() * 5.0f);
    const Roster& roster = game.roster();
    for (int i = 0; i < kPilotSlots; ++i) {
        const auto slot = static_cast<std::size_t>(i);
        const float y0 = kTop + static_cast<float>(i) * kRow;
        const bool on = i == game.cursor();
        if (on) {
            draw_highlight(y0, y0 + kHeight, pulse);
        }
        SDL_SetRenderDrawColor(sdl_, 255, 196, 128, static_cast<Uint8>(on ? 150 : 50));
        const SDL_FRect frame{kUiLeft + 24.0f, y0, 432.0f, kHeight};
        SDL_RenderRect(sdl_, &frame);
        const float text_x = kUiLeft + 118.0f;
        if (roster.locked[slot]) {
            const SDL_Color red = on && flashing(game.refused()) ? kRefused : SDL_Color{200, 90, 80, 255};
            draw_text("SAVE UNREADABLE", {text_x, y0 + 16.0f}, 2.5f, red);
            draw_text("THE FILE IS KEPT AS IT IS", {text_x, y0 + 42.0f}, 2.0f, kDimText);
        } else if (const auto& pilot = roster.pilots[slot]) {
            const Outfit& o = pilot->outfit;
            const Vec2 ship{kUiLeft + 66.0f, y0 + kHeight * 0.5f - 4.0f};
            const float flicker = 0.88f + 0.12f * std::sin(time_seconds * 37.0f + static_cast<float>(i));
            draw_flames(pilot->hull, o, ship, 0.0f, {.scale = 0.65f, .alpha = 0.9f}, flicker);
            draw_model(paint_sprite(pilot->hull, o.paint), ship, 0.0f, {.scale = 0.65f});
            draw_text(pilot->name, {text_x, y0 + 12.0f}, 3.0f, on ? kHighlight : kText);
            const std::string lv_tag = std::format("LV {}", pilot->level());
            const float right_edge = frame.x + frame.w - 14.0f;
            draw_text(lv_tag, {right_edge - text_width(lv_tag, 2.0f), y0 + 14.0f}, 2.0f, {165, 220, 255, 235});
            if (const int pts = pilot->unspent_skill_points(); pts > 0) {
                const std::string pt_tag = std::format("+{} {}", pts, pts == 1 ? "PT" : "PTS");
                draw_text(pt_tag, {right_edge - text_width(pt_tag, 1.5f), y0 + 44.0f}, 1.5f, kBetter);
            }
            draw_text(class_name(pilot->hull), {text_x, y0 + 42.0f}, 2.0f, to_color(hull_accent(pilot->hull)));
            draw_text(std::format("SALVAGE {}", pilot->salvage), {text_x + 122.0f, y0 + 42.0f}, 1.8f, kDimText);
        } else {
            draw_text("+ NEW PILOT", {text_x, y0 + 24.0f}, 3.0f, on ? kHighlight : kDimText);
        }
    }

    const auto here = static_cast<std::size_t>(game.cursor());
    if (game.deleting()) {
        dim(0.6f);
        draw_panel({kUiLeft + 40.0f, 250.0f, 400.0f, 200.0f});
        draw_text_centered("DELETE PILOT?", 282.0f, 4.0f, kTitle);
        const auto& pilot = game.roster().pilots[here];
        draw_text_centered(pilot ? pilot->name : std::string{}, 338.0f, 3.0f, kHighlight);
        draw_text_centered("THIS CANNOT BE UNDONE", 380.0f, 2.0f, kDimText);
        draw_prompt_row({{PB::Confirm, "DELETE"}, {PB::Back, "KEEP"}}, 422.0f, prompts);
        return;
    }
    if (game.roster().locked[here]) {
        draw_prompt_row({{PB::Back, "BACK"}}, 672.0f, prompts);
    } else if (game.roster().pilots[here]) {
        draw_prompt_row({{PB::Confirm, "HANGAR"}, {PB::Bomb, "DELETE"}, {PB::Back, "BACK"}}, 672.0f, prompts);
    } else {
        draw_prompt_row({{PB::Confirm, "CREATE"}, {PB::Back, "BACK"}}, 672.0f, prompts);
    }
}

void Renderer::draw_create(const Game& game, float time_seconds, const Prompts& prompts) {
    using Row = Game::CreateRow;
    const Pilot& draft = game.draft();
    const Hull hull = draft.hull;
    const Tint3 accent = hull_accent(hull);
    draw_text_centered("NEW PILOT", 32.0f, 4.0f, kTitle);
    draw_showcase(hull, draft.outfit, {kUiWidth * 0.5f, 150.0f}, 1.7f, time_seconds);

    constexpr float kTop = 238.0f;
    constexpr float kSpacing = 40.0f;
    constexpr float kLabelX = kUiLeft + 40.0f;
    constexpr float kValueX = kUiLeft + 176.0f;
    const float pulse = 0.5f + 0.5f * std::sin(game.screen_time() * 5.0f);
    for (int i = 0; i < Game::kCreateRows; ++i) {
        const auto row = static_cast<Row>(i);
        const bool on = row == game.create_row() && !game.naming();
        const float y = kTop + static_cast<float>(i) * kSpacing + (row == Row::Create ? 12.0f : 0.0f);
        if (on) {
            draw_highlight(y - 8.0f, y + 24.0f, pulse);
        }
        const SDL_Color label = on ? kHighlight : kText;
        const SDL_Color value = on ? kHighlight : kText;
        switch (row) {
            case Row::Class:
                draw_text("CLASS", {kLabelX, y}, 2.5f, label);
                draw_text(std::format("< {} >", class_name(hull)), {kValueX, y}, 2.5f, to_color(accent));
                break;
            case Row::Name: draw_text("NAME", {kLabelX, y}, 2.5f, label); draw_text(draft.name, {kValueX, y}, 2.5f, value); break;
            case Row::Paint:
                draw_text("PAINT", {kLabelX, y}, 2.5f, label);
                draw_text(std::format("< {} >", paint_name(draft.outfit.paint)), {kValueX, y}, 2.5f, value);
                break;
            case Row::Engine:
                draw_text("ENGINE", {kLabelX, y}, 2.5f, label);
                draw_text(std::format("< {} >", trail_name(draft.outfit.trail)), {kValueX, y}, 2.5f, value);
                break;
            case Row::Create: draw_text_centered("CREATE", y - 2.0f, kMenuPixel, on ? kHighlight : kText); break;
        }
    }

    // What the class flies: its frame, its stats and its special.
    const HullSpec& spec = hull_spec(hull);
    draw_text_centered(std::format("{} FRAME", upper(spec.name)), 456.0f, 2.0f, kDimText);
    for (int s = 0; s < kStatCount; ++s) {
        const auto stat = static_cast<Stat>(s);
        const float y = 484.0f + static_cast<float>(s) * 25.0f;
        draw_text(stat_name(stat), {kLabelX, y}, 2.0f, kDimText);
        draw_stat_bar(hull, stat, {kValueX, y - 2.0f});
    }
    draw_text_centered(upper(std::string("SPECIAL: ") + std::string(spec.special)), 592.0f, 2.0f, to_color(accent));
    draw_text_centered(special_blurb(hull), 616.0f, 2.0f, kDimText);

    if (game.naming()) {
        draw_name_keyboard(game, prompts);
        return;
    }
    switch (game.create_row()) {
        case Row::Name: draw_prompt_row({{PB::Confirm, "EDIT"}, {PB::Back, "BACK"}}, 672.0f, prompts); break;
        case Row::Create: draw_prompt_row({{PB::Confirm, "CREATE"}, {PB::Back, "BACK"}}, 672.0f, prompts); break;
        case Row::Class:
        case Row::Paint:
        case Row::Engine:
            draw_prompt_row({{PB::Confirm, "NEXT"}, {PB::Move, "CHANGE"}, {PB::Back, "BACK"}}, 672.0f, prompts);
            break;
    }
}

void Renderer::draw_name_keyboard(const Game& game, const Prompts& prompts) {
    dim(0.6f);
    constexpr float kCell = 40.0f;
    constexpr float kLeft = kUiLeft + 40.0f;
    constexpr float kTop = 330.0f;
    draw_panel({kUiLeft + 24.0f, 214.0f, 432.0f, 332.0f});
    draw_text_centered("PILOT NAME", 234.0f, 3.0f, kTitle);
    // The name so far, with a blinking cursor while there is room.
    const std::string& name = game.draft().name;
    const bool room = name.size() < kMaxNameLength;
    const bool blink = std::fmod(game.screen_time(), 0.8f) < 0.4f;
    const std::string shown = name + (room && blink ? "_" : " ");
    draw_text_centered(shown, 276.0f, 4.0f, flashing(game.refused()) ? kRefused : kHighlight);
    for (int k = 0; k < Game::kKeyCount; ++k) {
        const float x = kLeft + static_cast<float>(k % Game::kKeyColumns) * kCell;
        const float y = kTop + static_cast<float>(k / Game::kKeyColumns) * kCell;
        const bool on = k == game.key();
        if (on) {
            SDL_SetRenderDrawColor(sdl_, 255, 170, 90, 70);
            const SDL_FRect cell{x + 2.0f, y + 2.0f, kCell - 4.0f, kCell - 4.0f};
            SDL_RenderFillRect(sdl_, &cell);
            SDL_SetRenderDrawColor(sdl_, 255, 196, 128, 220);
            SDL_RenderRect(sdl_, &cell);
        }
        std::string label;
        float pixel = 3.0f;
        if (k == Game::kKeyDelete) {
            label = "DEL";
            pixel = 1.8f;
        } else if (k == Game::kKeyDone) {
            label = "OK";
            pixel = 2.5f;
        } else if (kNameChars[static_cast<std::size_t>(k)] == ' ') {
            label = "SP";
            pixel = 2.0f;
        } else {
            label = std::string(1, kNameChars[static_cast<std::size_t>(k)]);
        }
        const float w = text_width(label, pixel);
        draw_text(label, {x + (kCell - w) * 0.5f, y + (kCell - 7.0f * pixel) * 0.5f}, pixel, on ? kHighlight : kText);
    }
    draw_prompt_row({{PB::Confirm, "TYPE"}, {PB::Back, "RUB OUT"}}, 516.0f, prompts);
}

void Renderer::draw(const Game& game, float time_seconds, const Prompts& prompts) {
    using S = Game::Screen;
    manage_ships(game);
    if (game.over_run()) {
        draw_world(game.world(), time_seconds);
    } else {
        // No planet behind the pilot screens, the hangar, the loadout, cargo or skills.
        const bool pilot_screen = game.screen() == S::Pilots || game.screen() == S::Create || game.screen() == S::Hangar ||
                                  game.screen() == S::Loadout || game.screen() == S::Cargo || game.screen() == S::Skills ||
                                  game.screen() == S::Missions || game.screen() == S::Scene;
        draw_menu_backdrop(game, time_seconds, !pilot_screen);
    }
    draw_screen(game, time_seconds, prompts);
}

void Renderer::draw_over(const Game& game, float time_seconds, const Prompts& prompts) {
    manage_ships(game);
    if (game.over_run()) {
        const UiScale ui(sdl_);
        draw_hud(game.world());
    }
    draw_screen(game, time_seconds, prompts);
}

void Renderer::draw_screen(const Game& game, float time_seconds, const Prompts& prompts) {
    using S = Game::Screen;
    if (game.screen() == S::Playing) {
        return;  // there is only its HUD
    }
    const UiScale ui(sdl_);
    switch (game.screen()) {
        case S::Title: draw_title(game, time_seconds, prompts); break;
        case S::Pilots: draw_pilots(game, time_seconds, prompts); break;
        case S::Create: draw_create(game, time_seconds, prompts); break;
        case S::Hangar: draw_hangar(game, time_seconds, prompts); break;
        case S::Loadout: draw_loadout(game, prompts); break;
        case S::Cargo: draw_cargo(game, prompts); break;
        case S::Skills: draw_skills(game, prompts); break;
        case S::Missions: draw_missions(game, prompts); break;
        case S::Scene: draw_scene(game, prompts); break;
        case S::Trader: draw_trader(game, prompts); break;
        case S::Playing: break;
        case S::Paused: draw_pause(game, prompts); break;
        case S::GameOver: draw_game_over(game, prompts); break;
        case S::Options: draw_options(game, prompts); break;
        case S::Controls: draw_controls(game, prompts); break;
    }
}

}  // namespace shooter
