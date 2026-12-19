#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

#include "assets/atlas_manifest.hpp"
#include "game/world.hpp"
#include "platform/texture.hpp"

namespace shooter {

/// Draws a World with the baked art. Coordinates are game units (480x720);
/// SDL's logical presentation letterboxes them into the window.
class Renderer {
public:
    static std::expected<Renderer, std::string> create(SDL_Renderer* sdl, const std::filesystem::path& asset_dir);

    void draw(const World& world, float time_seconds);

private:
    Renderer() = default;

    void draw_background(const BackgroundSim& bg, float time_seconds);
    void draw_sprite(std::string_view name, Vec2 centre, float scale = 1.0f, float angle_deg = 0.0f,
                     float alpha = 1.0f, SDL_BlendMode blend = SDL_BLENDMODE_BLEND);
    void draw_layer(SDL_Texture* tex, float scroll, float alpha = 1.0f, bool mirror = false);

    SDL_Renderer* sdl_ = nullptr;
    AtlasManifest manifest_;
    TexturePtr atlas_;
    TexturePtr backdrop_;
    TexturePtr stars_far_;
    TexturePtr stars_near_;
    TexturePtr comet_;
    TexturePtr supernova_;
    std::array<TexturePtr, BackgroundSim::kPlanetCount> planets_;
};

}  // namespace shooter
