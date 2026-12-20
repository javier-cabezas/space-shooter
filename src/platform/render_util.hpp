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

/// Draws in UI card units (Renderer::kUiScale) while it is alive, then goes back to game units.
class UiScale {
public:
    explicit UiScale(SDL_Renderer* sdl) : sdl_(sdl) { SDL_SetRenderScale(sdl_, Renderer::kUiScale, Renderer::kUiScale); }
    ~UiScale() { SDL_SetRenderScale(sdl_, 1.0f, 1.0f); }
    UiScale(const UiScale&) = delete;
    UiScale& operator=(const UiScale&) = delete;

private:
    SDL_Renderer* sdl_;
};

}  // namespace shooter
