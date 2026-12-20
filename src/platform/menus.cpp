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
constexpr float kMenuPixel = 3.0f;
constexpr float kPromptPixel = 2.0f;

constexpr SDL_FColor fcolor(int r, int g, int b, float a = 1.0f) {
    return {static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f, static_cast<float>(b) / 255.0f, a};
}

float text_width(std::string_view text, float pixel) {
    return text.empty() ? 0.0f : (static_cast<float>(text.size()) * 6.0f - 1.0f) * pixel;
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
        case PB::Pause: return "ESC";
        case PB::Move: return "WASD";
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
        return pill("STICK");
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
        draw_pill("STICK", left, y);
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
    constexpr float kGap = 8.0f;    // between a button and its label
    constexpr float kSpace = 26.0f;  // between prompts
    if (items.size() == 0) {
        return;
    }
    float total = 0.0f;
    for (const auto& [button, label] : items) {
        total += button_width(button, prompts) + kGap + text_width(label, kPromptPixel) + kSpace;
    }
    total -= kSpace;
    float x = (kUiWidth - total) * 0.5f;
    for (const auto& [button, label] : items) {
        x += draw_button(button, x, y, prompts) + kGap;
        draw_text(label, {x, y - 7.0f}, kPromptPixel, kDimText);
        x += text_width(label, kPromptPixel) + kSpace;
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
        const std::string_view label = action_label(items[i], game.settings());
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
        const float bob = std::sin(time_seconds * 1.6f + base.x * 0.05f) * 3.0f;
        const Vec2 at = base + Vec2{0.0f, bob};
        const float flicker = 0.85f + 0.15f * std::sin(time_seconds * 37.0f + base.x);
        const Outfit outfit = stock_outfit(hull);
        draw_sprite(trail_sprite(outfit.trail), at + Vec2{0.0f, 26.0f}, 0.9f * flicker, 0.0f, 0.9f, SDL_BLENDMODE_ADD);
        draw_sprite(paint_sprite(hull, outfit.paint), at, 0.8f);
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

void Renderer::draw_game_over(const Game& game, const Prompts& prompts) {
    const World& w = game.world();
    // Fade in over the GAME OVER banner the run already shows.
    const float a = std::clamp(game.screen_time() / Game::kGameOverMenuDelay, 0.0f, 1.0f);
    dim(0.5f * a);
    const float banner = kUiHeight * 0.42f;  // where the run's own GAME OVER banner is
    draw_text_centered("GAME OVER", banner, 6.0f, kTitle);  // redrawn above the dim
    const auto alpha = to_byte(a);
    draw_text_centered(std::format("SCORE {:07}", w.score()), banner + 70.0f, 3.0f, {kText.r, kText.g, kText.b, alpha});
    draw_text_centered(std::format("REACHED WAVE {}", w.wave().number), banner + 104.0f, 2.0f,
                       {kDimText.r, kDimText.g, kDimText.b, alpha});
    if (game.pilot() != nullptr) {  // a run with no pilot (--hull) banks nothing
        draw_text_centered(std::format("SALVAGE +{}", game.last_salvage()), banner + 132.0f, 2.0f,
                           {kHighlight.r, kHighlight.g, kHighlight.b, alpha});
    }
    if (game.screen_time() >= Game::kGameOverMenuDelay) {  // the menu takes input from then on too
        draw_menu_list(game, banner + 170.0f, 40.0f);
        draw_prompt_row({{PB::Confirm, "SELECT"}}, banner + 348.0f, prompts);
    }
}

void Renderer::draw_options(const Game& game, const Prompts& prompts) {
    if (game.over_run()) {
        dim(0.55f);
    }
    draw_panel({kUiLeft + 60.0f, 196.0f, 360.0f, 312.0f});
    draw_text_centered("OPTIONS", 228.0f, 6.0f, kTitle);
    draw_menu_list(game, 314.0f, 46.0f);
    draw_prompt_row({{PB::Confirm, "CHANGE"}, {PB::Back, "BACK"}}, 476.0f, prompts);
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
    constexpr std::array<Row, 5> rows{{
        {"MOVE", PB::Move, false},
        {"FIRE", PB::Fire, true},
        {"SPECIAL", PB::Special, true},
        {"BOMB", PB::Bomb, true},
        {"PAUSE", PB::Pause, false},
    }};
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const float y = 258.0f + static_cast<float>(i) * 42.0f;
        draw_text(rows[i].action, {kActionX, y - 7.0f}, 2.0f, kText);
        draw_button(rows[i].button, kKeyX, y, keys);
        float x = kPadX + draw_button(rows[i].button, kPadX, y, pads) + 6.0f;
        if (rows[i].has_trigger) {
            draw_text("/", {x, y - 7.0f}, 2.0f, kDimText);
            x += 16.0f;
            draw_button(rows[i].button, x, y, pads, true);
        }
    }
    const float note_y = 258.0f + 5.0f * 42.0f - 6.0f;
    draw_text_centered("ALSO J K L - ARROWS - F11 FULLSCREEN", note_y, 1.5f, kDimText);
    draw_menu_list(game, 500.0f, 40.0f);
    draw_prompt_row({{PB::Back, "BACK"}}, 568.0f, prompts);
}

void Renderer::draw_showcase(Hull hull, const Outfit& outfit, Vec2 at, float scale, float time_seconds) {
    const Vec2 ship = at + Vec2{0.0f, std::sin(time_seconds * 1.6f) * 3.0f};
    draw_tinted("fx_glow", ship + Vec2{0.0f, 6.0f}, 7.0f * scale / 1.9f, hull_accent(hull), 0.28f);
    const float flicker = 0.88f + 0.12f * std::sin(time_seconds * 37.0f);
    draw_sprite(trail_sprite(outfit.trail), ship + Vec2{0.0f, 26.0f * scale}, scale * flicker, 0.0f, 0.95f,
                SDL_BLENDMODE_ADD);
    draw_sprite(paint_sprite(hull, outfit.paint), ship, scale);
}

namespace {

/// The red of a refused press, blinking for a moment after it.
bool flashing(float since) { return since < 0.4f && std::fmod(since * 10.0f, 1.0f) < 0.6f; }
constexpr SDL_Color kRefused{255, 90, 70, 255};

}  // namespace

void Renderer::draw_hangar(const Game& game, float time_seconds, const Prompts& prompts) {
    using Row = Game::HangarRow;
    const Pilot* pilot = game.pilot();
    if (pilot == nullptr) {
        return;  // the game leaves the hangar on its next tick
    }
    const Hull hull = pilot->hull;
    const Outfit& outfit = pilot->outfit;
    const Tint3 accent = hull_accent(hull);
    draw_text_centered("HANGAR", 32.0f, 4.0f, kTitle);
    draw_text_centered(pilot->name, 72.0f, 3.0f, to_color(accent));
    draw_text_centered(std::format("{} - {}", class_name(hull), upper(hull_spec(hull).name)), 102.0f, 2.0f, kDimText);

    // The ship as it will fly: its paint, its engine colour.
    draw_showcase(hull, outfit, {kUiWidth * 0.5f, 178.0f}, 1.7f, time_seconds);

    // Salvage, flashing red for a moment when a purchase is refused.
    draw_text_centered(std::format("SALVAGE {}", pilot->salvage), 262.0f, 2.5f,
                       flashing(game.refused()) ? kRefused : kHighlight);

    constexpr float kTop = 304.0f;
    constexpr float kSpacing = 42.0f;
    constexpr float kLabelX = kUiLeft + 36.0f;
    constexpr float kValueX = kUiLeft + 186.0f;
    const float pulse = 0.5f + 0.5f * std::sin(game.screen_time() * 5.0f);
    for (int i = 0; i < Game::kHangarRows; ++i) {
        const auto row = static_cast<Row>(i);
        const bool on = row == game.hangar_row();
        const float y = row == Row::Launch ? kTop + static_cast<float>(i) * kSpacing + 12.0f
                                           : kTop + static_cast<float>(i) * kSpacing;
        if (on) {
            draw_highlight(y - 8.0f, y + 24.0f, pulse);
        }
        const SDL_Color label_color = on ? kHighlight : kText;
        switch (row) {
            case Row::Speed:
            case Row::Armour:
            case Row::Firepower:
            case Row::Special: {
                const auto stat = static_cast<Stat>(i);
                const int level = outfit.upgrades.level(stat);
                draw_text(stat_name(stat), {kLabelX, y}, 2.5f, label_color);
                draw_stat_bar(hull, stat, level, {kValueX, y});
                const bool maxed = level >= max_level(hull, stat);
                const std::string cost = maxed ? "MAX" : std::format("{}", upgrade_cost(level));
                const bool afford = maxed || pilot->salvage >= upgrade_cost(level);
                draw_text(cost, {kValueX + 198.0f, y + 1.0f}, 2.0f, afford ? kDimText : SDL_Color{200, 90, 80, 255});
                break;
            }
            case Row::Paint:
            case Row::Engine: {
                const bool paint = row == Row::Paint;
                draw_text(paint ? "PAINT" : "ENGINE", {kLabelX, y}, 2.5f, label_color);
                const std::string_view value = paint ? paint_name(outfit.paint) : trail_name(outfit.trail);
                const std::string shown = std::format("< {} >", value);
                draw_text(shown, {kValueX, y}, 2.5f, on ? kHighlight : kText);
                break;
            }
            case Row::Launch:
                draw_text_centered("LAUNCH", y - 2.0f, kMenuPixel, on ? kHighlight : kText);
                break;
        }
    }

    // What the highlighted line does.
    std::string_view hint;
    switch (game.hangar_row()) {
        case Row::Speed: hint = "+6% TOP SPEED PER LEVEL"; break;
        case Row::Armour: hint = "+1 HULL POINT PER LEVEL"; break;
        case Row::Firepower: hint = "+10% WEAPON DAMAGE PER LEVEL"; break;
        case Row::Special: hint = "+15% SPECIAL CHARGE PER LEVEL"; break;
        case Row::Paint: hint = "PAINT SCHEME"; break;
        case Row::Engine: hint = "ENGINE TRAIL COLOUR"; break;
        case Row::Launch: hint = "SALVAGE COMES FROM EVERY KILL"; break;
    }
    draw_text_centered(hint, 624.0f, 2.0f, kDimText);
    const bool stat_row = static_cast<int>(game.hangar_row()) < kStatCount;
    if (game.hangar_row() == Row::Launch) {
        draw_prompt_row({{PB::Confirm, "LAUNCH"}, {PB::Back, "BACK"}}, 672.0f, prompts);
    } else if (stat_row) {
        draw_prompt_row({{PB::Confirm, "BUY"}, {PB::Move, "BUY/SELL"}, {PB::Back, "BACK"}}, 672.0f, prompts);
    } else {
        draw_prompt_row({{PB::Confirm, "NEXT"}, {PB::Move, "CHANGE"}, {PB::Back, "BACK"}}, 672.0f, prompts);
    }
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
            draw_sprite(trail_sprite(o.trail), ship + Vec2{0.0f, 18.0f}, 0.65f * flicker, 0.0f, 0.9f, SDL_BLENDMODE_ADD);
            draw_sprite(paint_sprite(pilot->hull, o.paint), ship, 0.65f);
            draw_text(pilot->name, {text_x, y0 + 12.0f}, 3.0f, on ? kHighlight : kText);
            draw_text(class_name(pilot->hull), {text_x, y0 + 42.0f}, 2.0f, to_color(hull_accent(pilot->hull)));
            draw_text(std::format("SALVAGE {}", pilot->salvage), {text_x + 132.0f, y0 + 42.0f}, 2.0f, kDimText);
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
        draw_stat_bar(hull, stat, 0, {kValueX, y - 2.0f});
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
    if (game.over_run()) {
        draw_world(game.world(), time_seconds);
    } else {
        // No planet behind the pilot screens or the hangar.
        const bool pilot_screen = game.screen() == S::Pilots || game.screen() == S::Create || game.screen() == S::Hangar;
        draw_menu_backdrop(game, time_seconds, !pilot_screen);
    }
    if (game.screen() == S::Playing) {
        return;  // the world already drew its HUD
    }
    const UiScale ui(sdl_);
    switch (game.screen()) {
        case S::Title: draw_title(game, time_seconds, prompts); break;
        case S::Pilots: draw_pilots(game, time_seconds, prompts); break;
        case S::Create: draw_create(game, time_seconds, prompts); break;
        case S::Hangar: draw_hangar(game, time_seconds, prompts); break;
        case S::Playing: break;
        case S::Paused: draw_pause(game, prompts); break;
        case S::GameOver: draw_game_over(game, prompts); break;
        case S::Options: draw_options(game, prompts); break;
        case S::Controls: draw_controls(game, prompts); break;
    }
}

}  // namespace shooter
