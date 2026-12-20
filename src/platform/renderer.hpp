#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

#include "assets/atlas_manifest.hpp"
#include "game/game.hpp"
#include "game/world.hpp"
#include "platform/texture.hpp"

namespace shooter {

/// Draws a World with the baked art. Coordinates are game units (480x720);
/// SDL's logical presentation letterboxes them into the window.
class Renderer {
public:
    static std::expected<Renderer, std::string> create(SDL_Renderer* sdl, const std::filesystem::path& asset_dir);

    void draw(const Game& game, float time_seconds);

    struct Tint3 {
        float r, g, b;
    };
    [[nodiscard]] static Tint3 hull_accent(Hull hull);

private:
    Renderer() = default;

    void draw_background(const BackgroundSim& bg, float time_seconds, bool show_planet = true);
    void draw_sprite(std::string_view name, Vec2 centre, float scale = 1.0f, float angle_deg = 0.0f,
                     float alpha = 1.0f, SDL_BlendMode blend = SDL_BLENDMODE_BLEND);
    void draw_region(const AtlasRegion& region, Vec2 centre, float scale, float angle_deg, float alpha,
                     SDL_BlendMode blend);
    void draw_power_ups(const World& world);
    void draw_pickup_flashes(const World& world);
    void draw_layer(SDL_Texture* tex, float scroll, float alpha = 1.0f, bool mirror = false);
    /// Additive, colour-modulated sprite (shots, explosions, sparks).
    void draw_tinted(std::string_view name, Vec2 centre, float scale, Tint3 tint, float alpha = 1.0f);
    void draw_text(std::string_view text, Vec2 top_left, float pixel, SDL_Color color);
    void draw_hud(const World& world);
    void draw_boss_bar(const World& world);
    void draw_banners(const World& world);
    void draw_world(const World& world, float time_seconds);
    void draw_select(const Game& game, float time_seconds);
    void draw_text_centered(std::string_view text, float y, float pixel, SDL_Color color);
    /// Additive, tinted atlas region stretched into `dst` (the Rail Lance beam).
    void draw_region_stretched(std::string_view name, const SDL_FRect& dst, Tint3 tint, float alpha);
    void build_font();

    SDL_Renderer* sdl_ = nullptr;
    AtlasManifest manifest_;
    /// Index into manifest_.regions of each power-up animation frame, or -1 if the atlas lacks it.
    std::array<std::array<int, kPowerUpFrames>, kPowerUps.size()> pu_frames_ = [] {
        std::array<std::array<int, kPowerUpFrames>, kPowerUps.size()> none{};
        for (auto& kind : none) {
            kind.fill(-1);
        }
        return none;
    }();
    TexturePtr atlas_;
    TexturePtr font_;
    TexturePtr backdrop_;
    TexturePtr stars_far_;
    TexturePtr stars_near_;
    TexturePtr comet_;
    TexturePtr supernova_;
    std::array<TexturePtr, BackgroundSim::kPlanetCount> planets_;
};

}  // namespace shooter
