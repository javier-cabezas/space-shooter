#include "platform/renderer.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <numbers>
#include <utility>
#include <vector>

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
    SDL_SetRenderDrawBlendMode(sdl, SDL_BLENDMODE_BLEND);  // HUD rects use alpha
    r.build_font();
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
        if (a.hp <= 0.0f) {
            continue;  // shot down this tick; its explosion is drawn instead
        }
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

namespace {

// Original 5x7 bitmap glyphs for the HUD: each row is 5 bits, MSB on the left.
struct Glyph {
    char c;
    std::array<std::uint8_t, 7> rows;
};
constexpr std::array<Glyph, 20> kGlyphs{{
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}}, {'3', {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}}, {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}}, {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}}, {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}, {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}}, {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}, {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}}, {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}}, {' ', {0, 0, 0, 0, 0, 0, 0}},
}};

const Glyph* find_glyph(char c) {
    for (const auto& g : kGlyphs) {
        if (g.c == c) {
            return &g;
        }
    }
    return nullptr;
}

}  // namespace

void Renderer::build_font() {
    // One 5x7 cell per glyph, side by side, white on transparent; scaled with
    // nearest-neighbour sampling so the pixel look stays crisp at any window size.
    constexpr int kCellW = 6;
    constexpr int kCellH = 7;
    const int width = kCellW * static_cast<int>(kGlyphs.size());
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width * kCellH), 0U);
    for (std::size_t gi = 0; gi < kGlyphs.size(); ++gi) {
        for (int row = 0; row < kCellH; ++row) {
            for (int col = 0; col < 5; ++col) {
                if ((kGlyphs[gi].rows[static_cast<std::size_t>(row)] >> (4 - col) & 1U) != 0) {
                    const auto x = static_cast<int>(gi) * kCellW + col;
                    pixels[static_cast<std::size_t>(row * width + x)] = 0xFFFFFFFFU;
                }
            }
        }
    }
    font_.reset(SDL_CreateTexture(sdl_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, width, kCellH));
    if (!font_) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "HUD font texture failed: %s", SDL_GetError());
    } else if (!SDL_UpdateTexture(font_.get(), nullptr, pixels.data(), width * 4)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "HUD font upload failed: %s", SDL_GetError());
        font_.reset();
    } else {
        SDL_SetTextureBlendMode(font_.get(), SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(font_.get(), SDL_SCALEMODE_NEAREST);
    }
}

void Renderer::draw_text(std::string_view text, Vec2 top_left, float pixel, SDL_Color color) {
    if (!font_) {
        return;
    }
    for (int pass = 0; pass < 2; ++pass) {
        // Soft shadow first so the text reads over bright planets.
        const float shift = pass == 0 ? pixel * 0.6f : 0.0f;
        if (pass == 0) {
            SDL_SetTextureColorMod(font_.get(), 0, 0, 0);
            SDL_SetTextureAlphaMod(font_.get(), 160);
        } else {
            SDL_SetTextureColorMod(font_.get(), color.r, color.g, color.b);
            SDL_SetTextureAlphaMod(font_.get(), color.a);
        }
        for (std::size_t i = 0; i < text.size(); ++i) {
            const Glyph* g = find_glyph(text[i]);
            if (g == nullptr) {
                continue;
            }
            const auto index = static_cast<float>(g - kGlyphs.data());
            const SDL_FRect src{index * 6.0f, 0.0f, 5.0f, 7.0f};
            const SDL_FRect dst{top_left.x + static_cast<float>(i) * 6.0f * pixel + shift, top_left.y + shift,
                                5.0f * pixel, 7.0f * pixel};
            SDL_RenderTexture(sdl_, font_.get(), &src, &dst);
        }
    }
}

void Renderer::draw_hud(const World& world) {
    const Player& p = world.player();
    // Score, top left.
    draw_text(std::format("{:07}", world.score()), {12.0f, 12.0f}, 3.0f, {235, 225, 205, 255});
    // Hull points as pips, top right.
    const float pip_w = 10.0f;
    for (int i = 0; i < p.max_hp(); ++i) {
        const SDL_FRect r{World::kWidth - 14.0f - static_cast<float>(p.max_hp() - i) * (pip_w + 3.0f), 14.0f, pip_w,
                          8.0f};
        if (i < p.hp()) {
            SDL_SetRenderDrawColor(sdl_, 120, 220, 150, 230);
        } else {
            SDL_SetRenderDrawColor(sdl_, 60, 60, 70, 180);
        }
        SDL_RenderFillRect(sdl_, &r);
    }
    // Lives: small hull icons under the pips.
    for (int i = 0; i < world.lives(); ++i) {
        draw_sprite(p.spec().sprite, {World::kWidth - 22.0f - static_cast<float>(i) * 24.0f, 40.0f}, 0.32f);
    }
    if (world.game_over()) {
        const float pixel = 6.0f;
        const std::string_view text = "GAME OVER";
        const float w = (static_cast<float>(text.size()) * 6.0f - 1.0f) * pixel;  // no gap after the last cell
        draw_text(text, {(World::kWidth - w) * 0.5f, World::kHeight * 0.42f}, pixel, {255, 214, 160, 255});
    }
}

void Renderer::draw(const World& world, float time_seconds) {
    SDL_SetRenderDrawColor(sdl_, 2, 3, 8, 255);
    SDL_RenderClear(sdl_);
    draw_background(world.background(), time_seconds);

    for (const auto& e : world.enemies()) {
        draw_sprite(e.spec().sprite, e.pos);
        if (e.hit_flash > 0.0f) {
            draw_sprite(e.spec().sprite, e.pos, 1.0f, 0.0f, 0.6f, SDL_BLENDMODE_ADD);
        }
    }

    const Player& p = world.player();
    // Blink while invulnerable (8 Hz).
    const bool visible = p.alive() && !world.game_over() &&
                         (!p.invulnerable() || std::fmod(p.invulnerable_time() * 8.0f, 1.0f) < 0.6f);
    if (visible) {
        // Engine flame flickers and grows when thrusting forward.
        const float thrust = std::clamp(-p.velocity().y / p.max_speed(), 0.0f, 1.0f);
        const float flicker = 0.9f + 0.1f * std::sin(time_seconds * 40.0f);
        const std::string_view flame = p.hull() == Hull::Wisp ? "fx_flame_blue" : "fx_flame";
        draw_sprite(flame, p.position() + Vec2{0.0f, 26.0f}, (0.7f + 0.5f * thrust) * flicker, 0.0f, 0.9f,
                    SDL_BLENDMODE_ADD);
        draw_sprite(p.spec().sprite, p.position(), 1.0f, p.bank() * 8.0f);
    }

    for (const auto& b : world.bullets()) {
        switch (b.kind) {
            case BulletKind::Laser: {
                const float angle = std::atan2(b.vel.x, -b.vel.y) * 180.0f / std::numbers::pi_v<float>;
                draw_sprite("fx_laser", b.pos, 0.8f, angle, 1.0f, SDL_BLENDMODE_ADD);
                break;
            }
            case BulletKind::Flak:
                draw_tinted("fx_glow", b.pos, 0.55f, {1.0f, 0.78f, 0.3f});
                break;
            case BulletKind::Bolt:
                draw_tinted("fx_glow", b.pos, 0.5f, {0.75f, 0.55f, 1.0f});
                break;
            case BulletKind::EnemyOrb:
                draw_sprite("fx_orb", b.pos, 0.5f, 0.0f, 1.0f, SDL_BLENDMODE_ADD);
                break;
            case BulletKind::EnemyOrbBig:
                draw_sprite("fx_orb_big", b.pos, 0.55f, 0.0f, 1.0f, SDL_BLENDMODE_ADD);
                break;
        }
    }

    for (const auto& x : world.explosions()) {
        const float t = x.progress();
        const float scale = x.size / 24.0f * (0.3f + 0.7f * std::sqrt(t));  // fx_glow is 24 units across
        const float fade = 1.0f - t;
        draw_tinted("fx_glow", x.pos, scale, {1.0f, 0.45f + 0.4f * fade, 0.15f * fade}, fade);
        draw_tinted("fx_glow", x.pos, scale * 0.45f, {1.0f, 0.95f, 0.8f}, fade * fade);
    }
    for (const auto& s : world.sparks()) {
        const float fade = 1.0f - s.age / s.lifetime;
        draw_tinted("fx_glow", s.pos, 0.2f, {1.0f, 0.7f, 0.3f}, fade);
    }

    draw_hud(world);
}

void Renderer::draw_tinted(std::string_view name, Vec2 centre, float scale, Tint3 tint, float alpha) {
    SDL_SetTextureColorModFloat(atlas_.get(), tint.r, tint.g, tint.b);
    draw_sprite(name, centre, scale, 0.0f, alpha, SDL_BLENDMODE_ADD);
    SDL_SetTextureColorModFloat(atlas_.get(), 1.0f, 1.0f, 1.0f);
}

}  // namespace shooter
