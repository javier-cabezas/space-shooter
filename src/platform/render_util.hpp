#pragma once

#include <SDL3/SDL.h>

#include <string>
#include <string_view>

#include "platform/renderer.hpp"

namespace shooter {

// Small helpers shared by renderer.cpp and menus.cpp.

[[nodiscard]] std::string upper(std::string_view text);
[[nodiscard]] Uint8 to_byte(float v);
[[nodiscard]] SDL_Color to_color(Renderer::Tint3 t, Uint8 alpha = 255);
/// One line on what a hull's special does.
[[nodiscard]] std::string_view special_blurb(Hull hull);

/// Draws in UI card units (Renderer::kUiScale) while it is alive, then restores the scale before it.
class UiScale {
public:
    explicit UiScale(SDL_Renderer* sdl) : sdl_(sdl) {
        SDL_GetRenderScale(sdl_, &prev_x_, &prev_y_);
        SDL_SetRenderScale(sdl_, Renderer::kUiScale, Renderer::kUiScale);
    }
    ~UiScale() { SDL_SetRenderScale(sdl_, prev_x_, prev_y_); }
    UiScale(const UiScale&) = delete;
    UiScale& operator=(const UiScale&) = delete;

private:
    SDL_Renderer* sdl_;
    float prev_x_ = 1.0f;
    float prev_y_ = 1.0f;
};

}  // namespace shooter
