#pragma once

#include <SDL3/SDL.h>

#include <expected>
#include <filesystem>
#include <memory>
#include <string>

namespace shooter {

struct TextureDeleter {
    void operator()(SDL_Texture* t) const { SDL_DestroyTexture(t); }
};
using TexturePtr = std::unique_ptr<SDL_Texture, TextureDeleter>;

struct SurfaceDeleter {
    void operator()(SDL_Surface* s) const { SDL_DestroySurface(s); }
};
using SurfacePtr = std::unique_ptr<SDL_Surface, SurfaceDeleter>;

/// Loads a PNG (straight alpha) into an owning RGBA32 surface.
[[nodiscard]] std::expected<SurfacePtr, std::string> load_surface(const std::filesystem::path& path);

/// Loads a PNG (straight alpha) into a linear-filtered texture.
[[nodiscard]] std::expected<TexturePtr, std::string> load_texture(SDL_Renderer* renderer,
                                                                  const std::filesystem::path& path);

}  // namespace shooter
