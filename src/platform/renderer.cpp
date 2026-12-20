#include "platform/renderer.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numbers>
#include <utility>

#include "core/utf8_path.hpp"

namespace shooter {

namespace {

std::expected<std::string, std::string> read_text(const std::filesystem::path& path) {
    const std::string name = path_to_utf8(path);
    std::size_t size = 0;
    void* data = SDL_LoadFile(name.c_str(), &size);
    if (data == nullptr) {
        return std::unexpected(std::format("cannot read {}: {}", name, SDL_GetError()));
    }
    std::string text(static_cast<const char*>(data), size);
    SDL_free(data);
    return text;
}

constexpr std::array<std::string_view, BackgroundSim::kPlanetCount> kPlanets{"planet_gas", "planet_terran", "planet_ice", "planet_volcanic",
                                                   "planet_moon"};

}  // namespace

std::expected<Renderer, std::string> Renderer::create(SDL_Renderer* sdl, const std::filesystem::path& asset_dir) {
    Renderer r;
    r.sdl_ = sdl;
    auto text = read_text(asset_dir / "atlas.txt");
    if (!text) {
        return std::unexpected(text.error());
    }
    auto manifest = parse_atlas_manifest(*text);
    if (!manifest) {
        return std::unexpected(std::format("atlas.txt: {}", manifest.error()));
    }
    r.manifest_ = std::move(*manifest);

    auto load = [&](std::string_view name, TexturePtr& into) -> std::expected<void, std::string> {
        auto tex = load_texture(sdl, asset_dir / std::format("{}.png", name));
        if (!tex) {
            return std::unexpected(tex.error());
        }
        into = std::move(*tex);
        return {};
    };
    for (auto [name, slot] : std::array<std::pair<std::string_view, TexturePtr*>, 6>{{
             {"atlas", &r.atlas_},
             {"backdrop", &r.backdrop_},
             {"stars_far", &r.stars_far_},
             {"stars_near", &r.stars_near_},
             {"comet", &r.comet_},
             {"supernova", &r.supernova_},
         }}) {
        if (auto ok = load(name, *slot); !ok) {
            return std::unexpected(ok.error());
        }
    }
    for (std::size_t i = 0; i < kPlanets.size(); ++i) {
        if (auto ok = load(kPlanets[i], r.planets_[i]); !ok) {
            return std::unexpected(ok.error());
        }
    }
    SDL_SetTextureBlendMode(r.supernova_.get(), SDL_BLENDMODE_ADD);
    return r;
}

void Renderer::draw_layer(SDL_Texture* tex, float scroll, float alpha, bool mirror) {
    // Each layer is one 480x720 screen tiled vertically and scrolled down. A mirrored
    // layer alternates flipped copies so art that does not tile still has no seam.
    SDL_SetTextureAlphaModFloat(tex, alpha);
    const float period = mirror ? World::kHeight * 2.0f : World::kHeight;
    const float offset = wrap(scroll, period);
    for (int i = -2; i <= 0; ++i) {
        const float y = offset + static_cast<float>(i) * World::kHeight;
        if (y >= World::kHeight || y + World::kHeight <= 0.0f) {
            continue;
        }
        const bool flipped = mirror && (i % 2 != 0);
        const SDL_FRect dst{0.0f, y, World::kWidth, World::kHeight};
        SDL_RenderTextureRotated(sdl_, tex, nullptr, &dst, 0.0, nullptr,
                                 flipped ? SDL_FLIP_VERTICAL : SDL_FLIP_NONE);
    }
}

void Renderer::draw_background(const BackgroundSim& bg, float time_seconds) {
    // Stars sit behind the planet; asteroids and comets give the foreground motion.
    draw_layer(backdrop_.get(), bg.scroll(0), 1.0f, true);
    draw_layer(stars_far_.get(), bg.scroll(1), 0.85f + 0.15f * std::sin(time_seconds * 0.7f));
    draw_layer(stars_near_.get(), bg.scroll(2));
    for (const auto& n : bg.supernovae()) {
        const float p = n.progress();
        // Bright flash, then a slowly expanding, fading shell.
        const float flash = p < 0.08f ? p / 0.08f : std::exp(-(p - 0.08f) * 4.0f);
        const float size = 60.0f + 220.0f * std::sqrt(p);
        SDL_SetTextureAlphaModFloat(supernova_.get(), std::clamp(flash, 0.0f, 1.0f));
        const SDL_FRect dst{n.pos.x - size * 0.5f, n.pos.y - size * 0.5f, size, size};
        SDL_RenderTexture(sdl_, supernova_.get(), nullptr, &dst);
    }
    {
        SDL_Texture* planet = planets_[static_cast<std::size_t>(bg.planet())].get();
        float w = 0.0f;
        float h = 0.0f;
        SDL_GetTextureSize(planet, &w, &h);
        // Planet art is baked at the atlas scale; draw it at its native game size.
        w /= static_cast<float>(manifest_.scale);
        h /= static_cast<float>(manifest_.scale);
        const Vec2 c = bg.planet_position();
        const SDL_FRect dst{c.x - w * 0.5f, c.y - h * 0.5f, w, h};
        SDL_RenderTexture(sdl_, planet, nullptr, &dst);
    }
    for (const auto& c : bg.comets()) {
        float w = 0.0f;
        float h = 0.0f;
        SDL_GetTextureSize(comet_.get(), &w, &h);
        // Comet art has its head on the right (pointing along +x); rotate to the travel direction.
        const float angle = std::atan2(c.vel.y, c.vel.x) * 180.0f / std::numbers::pi_v<float>;
        const auto atlas_scale = static_cast<float>(manifest_.scale);
        const float sw = w / atlas_scale * c.scale;
        const float sh = h / atlas_scale * c.scale;
        const SDL_FRect dst{c.pos.x - sw * 0.5f, c.pos.y - sh * 0.5f, sw, sh};
        SDL_RenderTextureRotated(sdl_, comet_.get(), nullptr, &dst, angle, nullptr, SDL_FLIP_NONE);
    }
    for (const auto& a : bg.asteroids()) {
        draw_sprite(a.variant == 0 ? "asteroid_a" : "asteroid_b", a.pos, a.scale,
                    a.angle * 180.0f / std::numbers::pi_v<float>);
    }
}

void Renderer::draw_sprite(std::string_view name, Vec2 centre, float scale, float angle_deg, float alpha,
                           SDL_BlendMode blend) {
    const AtlasRegion* region = manifest_.find(name);
    if (region == nullptr) {
        return;
    }
    const auto atlas_scale = static_cast<float>(manifest_.scale);
    const SDL_FRect src{static_cast<float>(region->x), static_cast<float>(region->y), static_cast<float>(region->w),
                        static_cast<float>(region->h)};
    const float w = src.w / atlas_scale * scale;
    const float h = src.h / atlas_scale * scale;
    const SDL_FRect dst{centre.x - w * 0.5f, centre.y - h * 0.5f, w, h};
    SDL_SetTextureAlphaModFloat(atlas_.get(), alpha);
    SDL_SetTextureBlendMode(atlas_.get(), blend);
    SDL_RenderTextureRotated(sdl_, atlas_.get(), &src, &dst, angle_deg, nullptr, SDL_FLIP_NONE);
    SDL_SetTextureBlendMode(atlas_.get(), SDL_BLENDMODE_BLEND);
}

void Renderer::draw(const World& world, float time_seconds) {
    SDL_SetRenderDrawColor(sdl_, 2, 3, 8, 255);
    SDL_RenderClear(sdl_);
    draw_background(world.background(), time_seconds);

    const Player& p = world.player();
    // Engine flame flickers and grows when thrusting forward.
    const float thrust = std::clamp(-p.velocity().y / p.max_speed(), 0.0f, 1.0f);
    const float flicker = 0.9f + 0.1f * std::sin(time_seconds * 40.0f);
    const std::string_view flame = p.hull() == Hull::Wisp ? "fx_flame_blue" : "fx_flame";
    draw_sprite(flame, p.position() + Vec2{0.0f, 26.0f}, (0.7f + 0.5f * thrust) * flicker, 0.0f, 0.9f,
                SDL_BLENDMODE_ADD);
    draw_sprite(p.spec().sprite, p.position(), 1.0f, p.bank() * 8.0f);
}

}  // namespace shooter
