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

}  // namespace shooter
