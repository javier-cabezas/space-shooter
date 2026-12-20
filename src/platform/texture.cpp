#include "platform/texture.hpp"

#include <format>
#include <limits>

#include "core/utf8_path.hpp"

#include "stb_image.h"

namespace shooter {

std::expected<TexturePtr, std::string> load_texture(SDL_Renderer* renderer, const std::filesystem::path& path) {
    int w = 0;
    int h = 0;
    int channels = 0;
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
    unsigned char* pixels = stbi_load_from_memory(static_cast<const unsigned char*>(file), static_cast<int>(size),
                                                  &w, &h, &channels, 4);
    SDL_free(file);
    if (pixels == nullptr) {
        return std::unexpected(std::format("cannot decode {}: {}", name, stbi_failure_reason()));
    }
    TexturePtr tex(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h));
    if (!tex) {
        stbi_image_free(pixels);
        return std::unexpected(std::format("cannot create texture for {}: {}", name, SDL_GetError()));
    }
    const bool uploaded = SDL_UpdateTexture(tex.get(), nullptr, pixels, w * 4);
    stbi_image_free(pixels);
    if (!uploaded) {
        return std::unexpected(std::format("cannot upload {}: {}", name, SDL_GetError()));
    }
    SDL_SetTextureBlendMode(tex.get(), SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex.get(), SDL_SCALEMODE_LINEAR);
    return tex;
}

}  // namespace shooter
