#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

#include "platform/renderer.hpp"

namespace shooter {

// Small helpers shared by renderer.cpp and menus.cpp.

/// A whole text file, read through SDL so the path is handled as UTF-8 everywhere.
[[nodiscard]] std::expected<std::string, std::string> read_text(const std::filesystem::path& path);
[[nodiscard]] std::string upper(std::string_view text);
[[nodiscard]] Uint8 to_byte(float v);
[[nodiscard]] SDL_Color to_color(Renderer::Tint3 t, Uint8 alpha = 255);
/// The models of Debris::Piece, in its order.
inline constexpr std::array<std::string_view, 5> kDebrisModels{"debris_plate", "debris_wing", "debris_strut", "debris_rock", "debris_shard"};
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
