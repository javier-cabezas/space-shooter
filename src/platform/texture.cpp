#include "platform/texture.hpp"

#include <cstddef>
#include <cstring>
#include <format>
#include <limits>
#include <memory>

#include "core/utf8_path.hpp"

#include "stb_image.h"

namespace shooter {

namespace {

struct StbiDeleter {
    void operator()(unsigned char* p) const { stbi_image_free(p); }
};

struct DecodedRgba {
    std::unique_ptr<unsigned char, StbiDeleter> pixels;
    int width = 0;
    int height = 0;
};

std::expected<DecodedRgba, std::string> decode_rgba_png(const std::filesystem::path& path) {
    // Read through SDL so the path is handled as UTF-8 on every platform.
    const std::string name = path_to_utf8(path);
    std::size_t size = 0;
    void* file = SDL_LoadFile(name.c_str(), &size);
    if (file == nullptr) {
        return std::unexpected(std::format("cannot read {}: {}", name, SDL_GetError()));
    }
    if (size > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        SDL_free(file);
        return std::unexpected(std::format("{} is too large", name));
    }
    int w = 0;
    int h = 0;
    int channels = 0;
    unsigned char* pixels = stbi_load_from_memory(static_cast<const unsigned char*>(file), static_cast<int>(size),
                                                  &w, &h, &channels, 4);
    SDL_free(file);
    if (pixels == nullptr) {
        return std::unexpected(std::format("cannot decode {}: {}", name, stbi_failure_reason()));
    }
    return DecodedRgba{std::unique_ptr<unsigned char, StbiDeleter>(pixels), w, h};
}

}  // namespace

std::expected<SurfacePtr, std::string> load_surface(const std::filesystem::path& path) {
    auto decoded = decode_rgba_png(path);
    if (!decoded) {
        return std::unexpected(std::move(decoded.error()));
    }
    SurfacePtr surf(SDL_CreateSurface(decoded->width, decoded->height, SDL_PIXELFORMAT_RGBA32));
    if (!surf) {
        return std::unexpected(std::format("cannot create surface for {}: {}", path_to_utf8(path), SDL_GetError()));
    }
    const bool locked = SDL_MUSTLOCK(surf.get()) && SDL_LockSurface(surf.get());
    if (SDL_MUSTLOCK(surf.get()) && !locked) {
        return std::unexpected(std::format("cannot lock surface for {}: {}", path_to_utf8(path), SDL_GetError()));
    }
    const std::size_t row_bytes = static_cast<std::size_t>(decoded->width) * 4;
    const auto* src = decoded->pixels.get();
    auto* dst = static_cast<unsigned char*>(surf->pixels);
    for (int y = 0; y < decoded->height; ++y) {
        std::memcpy(dst + static_cast<std::size_t>(y) * static_cast<std::size_t>(surf->pitch),
                    src + static_cast<std::size_t>(y) * row_bytes, row_bytes);
    }
    if (locked) {
        SDL_UnlockSurface(surf.get());
    }
    return surf;
}

std::expected<TexturePtr, std::string> load_texture(SDL_Renderer* renderer, const std::filesystem::path& path) {
    auto decoded = decode_rgba_png(path);
    if (!decoded) {
        return std::unexpected(std::move(decoded.error()));
    }
    TexturePtr tex(
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, decoded->width, decoded->height));
    if (!tex) {
        return std::unexpected(std::format("cannot create texture for {}: {}", path_to_utf8(path), SDL_GetError()));
    }
    if (!SDL_UpdateTexture(tex.get(), nullptr, decoded->pixels.get(), decoded->width * 4)) {
        return std::unexpected(std::format("cannot upload {}: {}", path_to_utf8(path), SDL_GetError()));
    }
    SDL_SetTextureBlendMode(tex.get(), SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex.get(), SDL_SCALEMODE_LINEAR);
    return tex;
}

}  // namespace shooter
