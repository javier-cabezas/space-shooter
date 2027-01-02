// What is far behind the action: the sky, the planet, and the asteroids, comets and supernovae that pass.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <numbers>
#include <string_view>

#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

/// A direction in the picture: x to the right, y up the screen, z towards the viewer.
struct Dir {
    float x, y, z;
};
/// Where the sun is: SUN in tools/art/models/space.py, as a unit vector.
constexpr Dir kSun{-0.581f, 0.501f, 0.641f};

/// How a planet looks. Its maps are models: planet_<name>, and with _glow and _clouds if it has them.
struct PlanetLook {
    std::string_view name;
    float radius;        // game units
    float roll;          // how far its axis leans to the right, in radians
    float day_seconds;   // to turn all the way round
    std::array<float, 3> air;  // the colour its edge shines in
    bool night_glow;     // its glow is only seen at night
};
constexpr std::array<PlanetLook, BackgroundSim::kPlanetCount> kPlanets{{
    {"gas", 87.0f, -0.30f, 130.0f, {0.42f, 0.32f, 0.22f}, false},
    {"terran", 150.0f, 0.35f, 230.0f, {0.24f, 0.46f, 0.90f}, true},
    {"ice", 150.0f, 0.20f, 260.0f, {0.30f, 0.50f, 0.66f}, false},
    {"volcanic", 150.0f, -0.22f, 260.0f, {0.62f, 0.20f, 0.08f}, false},
    {"moon", 150.0f, 0.14f, 300.0f, {0.0f, 0.0f, 0.0f}, false},
}};
constexpr float kPlanetLight = 0.82f;  // the background stays darker than what flies in front of it

/// A disc as a fan of rings, for a sphere seen from far away.
constexpr int kSpokes = 72;
constexpr int kRings = 20;  // evenly spaced round the sphere, from its middle to its edge
using DiscVertices = std::array<SDL_Vertex, static_cast<std::size_t>((kRings + 2) * (kSpokes + 1))>;

/// The two triangles between each ring and the next, and each spoke and the next.
constexpr auto kDiscCorners = [] {
    std::array<int, static_cast<std::size_t>((kRings + 1) * kSpokes * 6)> corners{};
    std::size_t n = 0;
    for (int ring = 0; ring <= kRings; ++ring) {
        for (int spoke = 0; spoke < kSpokes; ++spoke) {
            const int a = ring * (kSpokes + 1) + spoke;
            const int b = a + kSpokes + 1;
            for (const int corner : {a, a + 1, b, a + 1, b + 1, b}) {
                corners[n++] = corner;
            }
        }
    }
    return corners;
}();

/// Goes over the sphere: `paint(way, vertex)` sets the colour and texture of the vertex that faces `way`. One more
/// ring outside it fades to nothing over a pixel, for a smooth edge.
template <typename Paint>
DiscVertices sphere(Vec2 centre, float radius, Paint paint) {
    DiscVertices out{};
    std::size_t n = 0;
    for (int ring = 0; ring <= kRings + 1; ++ring) {
        const float out_from_middle = static_cast<float>(std::min(ring, kRings)) / kRings * kPi * 0.5f;
        const float across = std::sin(out_from_middle);
        const float z = std::cos(out_from_middle);
        const float r = radius * across + (ring > kRings ? 0.6f : 0.0f);
        for (int spoke = 0; spoke <= kSpokes; ++spoke) {
            const float a = 2.0f * kPi * static_cast<float>(spoke) / kSpokes;
            SDL_Vertex& v = out[n++];
            v.position = {centre.x + std::cos(a) * r, centre.y - std::sin(a) * r};
            paint(Dir{std::cos(a) * across, std::sin(a) * across, z}, v);
            if (ring > kRings) {
                v.color.a = 0.0f;
            }
        }
    }
    return out;
}

float sunlight(Dir way) { return way.x * kSun.x + way.y * kSun.y + way.z * kSun.z; }

/// How much of the day there is on a point that faces `way`: none on the night side.
float daylight(Dir way) { return std::pow(std::clamp((sunlight(way) + 0.05f) / 0.80f, 0.0f, 1.0f), 0.85f); }

}  // namespace

void Renderer::draw_layer(SDL_Texture* tex, float scroll, float alpha, bool mirror) {
    // Each layer is one field-sized screen tiled vertically and scrolled down. A mirrored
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

void Renderer::draw_planet(int kind, Vec2 centre, float time_seconds, float scale, float alpha, float light) {
    light *= kPlanetLight;
    PlanetLook look = kPlanets[static_cast<std::size_t>(kind)];
    look.radius *= scale;
    const float turn = wrap(time_seconds / look.day_seconds, 1.0f);
    const float c = std::cos(look.roll);
    const float s = std::sin(look.roll);
    // The axis lies across the line of sight, so the half that shows is always half a turn of the map, side to side.
    const auto on_map = [&](Dir way, float turned) {
        const float x = c * way.x - s * way.y;
        const float y = s * way.x + c * way.y;
        const float east = std::atan2(x, std::max(way.z, 1e-4f));
        return SDL_FPoint{east / (2.0f * kPi) + 0.5f - turned, 0.5f - std::asin(std::clamp(y, -1.0f, 1.0f)) / kPi};
    };
    const auto draw = [&](std::string_view layer, SDL_BlendMode blend, float radius, Vec2 at, float turned, auto colour) {
        const Model* map = find_model(std::format("planet_{}{}", look.name, layer));
        if (map == nullptr) {
            return;
        }
        const DiscVertices disc = sphere(at, radius, [&](Dir way, SDL_Vertex& v) {
            v.tex_coord = on_map(way, turned);  // past the edge of the map it goes on at the other side
            v.color = colour(way);
        });
        SDL_SetTextureBlendMode(map->texture.get(), blend);
        SDL_RenderGeometry(sdl_, map->texture.get(), disc.data(), static_cast<int>(disc.size()), kDiscCorners.data(),
                           static_cast<int>(kDiscCorners.size()));
    };

    // Daylight reddens towards the evening.
    const auto lit = [&](Dir way) {
        const float day = daylight(way) * light;
        return SDL_FColor{day, day * (0.86f + 0.14f * day), day * (0.74f + 0.26f * day), alpha};
    };
    draw("", SDL_BLENDMODE_BLEND, look.radius, centre, turn, lit);
    draw("_glow", SDL_BLENDMODE_ADD, look.radius, centre, turn, [&](Dir way) {
        const float k = look.night_glow ? std::clamp(1.0f - daylight(way) * 4.0f, 0.0f, 1.0f) : 0.75f - 0.25f * daylight(way);
        return SDL_FColor{k, k, k, alpha};
    });
    if (has_model(std::format("planet_{}_clouds", look.name))) {
        // The clouds go round a little faster than the ground, and their shadow falls away from the sun.
        const float drift = wrap(time_seconds / look.day_seconds * 1.35f, 1.0f);
        draw("_clouds", SDL_BLENDMODE_BLEND, look.radius, centre + Vec2{-kSun.x, kSun.y} * (2.2f * scale), drift, [&](Dir way) {
            return SDL_FColor{0.0f, 0.0f, 0.0f, 0.45f * alpha * std::min(way.z * 4.0f, 1.0f)};
        });
        draw("_clouds", SDL_BLENDMODE_BLEND, look.radius + 0.5f * scale, centre, drift, [&](Dir way) {
            SDL_FColor f = lit(way);
            f.a = 0.92f * alpha;
            return f;
        });
    }

    // The air: it shines along the edge that is in the sun, and a little beyond it.
    if (std::ranges::max(look.air) > 0.0f) {
        const auto shine = [&](Dir way, float strength) {
            const float k = std::clamp((sunlight(way) + 0.25f) / 1.05f, 0.0f, 1.0f) * strength * light;
            return SDL_FColor{look.air[0] * k, look.air[1] * k, look.air[2] * k, alpha};
        };
        const DiscVertices rim = sphere(centre, look.radius, [&](Dir way, SDL_Vertex& v) {
            const float edge = 1.0f - way.z;
            v.color = shine(way, edge * edge * edge);
        });
        constexpr int kHaloRings = 6;
        std::array<SDL_Vertex, static_cast<std::size_t>((kHaloRings + 1) * (kSpokes + 1))> halo{};
        std::size_t n = 0;
        for (int ring = 0; ring <= kHaloRings; ++ring) {
            const float k = static_cast<float>(ring) / kHaloRings;
            const float r = look.radius * (1.0f + 0.14f * k);
            for (int spoke = 0; spoke <= kSpokes; ++spoke) {
                const float a = 2.0f * kPi * static_cast<float>(spoke) / kSpokes;
                halo[n].position = {centre.x + std::cos(a) * r, centre.y - std::sin(a) * r};
                halo[n++].color = shine({std::cos(a), std::sin(a), 0.0f}, 0.75f * (1.0f - k) * (1.0f - k) * (1.0f - k));
            }
        }
        SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_ADD);
        SDL_RenderGeometry(sdl_, nullptr, rim.data(), static_cast<int>(rim.size()), kDiscCorners.data(),
                           static_cast<int>(kDiscCorners.size()));
        SDL_RenderGeometry(sdl_, nullptr, halo.data(), static_cast<int>(halo.size()), kDiscCorners.data(), kHaloRings * kSpokes * 6);
        SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
    }
    if (const auto ring = std::format("planet_{}_ring", look.name); has_model(ring)) {
        draw_model(ring, centre, 0.0f, {.scale = scale, .alpha = alpha, .tint = {light, light, light}});  // what the planet hides was left out
    }
}

void Renderer::draw_tumbling(const Model& model, float angle, Vec2 centre, float scale, float roll) {
    const ModelSheet& s = model.sheet;
    const float step = 2.0f * kPi / static_cast<float>(s.headings);
    const float at = wrap(angle / step, static_cast<float>(s.headings));
    const int first = static_cast<int>(at) % s.headings;
    const float t = at - std::floor(at);
    const auto w = static_cast<float>(s.frame_w);
    const auto h = static_cast<float>(s.frame_h);
    const float ball = 0.40f * w;  // about as big as the rock

    // As in draw_turntable, both pictures next to the angle are turned to it, here as if painted on a ball.
    const auto draw = [&](int frame, float turn, float alpha) {
        constexpr int kCells = 12;
        const float c = std::cos(turn);
        const float sn = std::sin(turn);
        draw_warped(model, frame, kCells, kCells, alpha, [&](Vec2 pixel, std::size_t) {
            const Vec2 p = pixel - Vec2{w, h} * 0.5f;
            const float z = std::sqrt(std::max(ball * ball - p.x * p.x - p.y * p.y, 0.0f));
            return centre + rotated({p.x * c + z * sn, p.y}, roll) * (scale / s.scale);
        });
    };
    const float next = std::clamp((t - 0.25f) * 2.0f, 0.0f, 1.0f);
    if (next < 1.0f) {
        draw(first, t * step, std::min(2.0f * (1.0f - next), 1.0f));
    }
    if (next > 0.0f) {
        draw((first + 1) % s.headings, (t - 1.0f) * step, std::min(2.0f * next, 1.0f));
    }
}

void Renderer::draw_background(const BackgroundSim& bg, float time_seconds, bool show_planet, bool show_comets) {
    // Stars sit behind the planet; asteroids and comets give the foreground motion.
    const auto& sky = bg.sky();
    for (SDL_Texture* layer : {backdrop_.get(), stars_far_.get()}) {
        SDL_SetTextureColorModFloat(layer, sky[0], sky[1], sky[2]);
    }
    draw_layer(backdrop_.get(), bg.scroll(0), 1.0f, true);
    draw_layer(stars_far_.get(), bg.scroll(1), 0.85f + 0.15f * std::sin(time_seconds * 0.7f));
    draw_layer(stars_near_.get(), bg.scroll(2));
    if (const Model* nova = find_model("supernova"); nova != nullptr) {
        for (const auto& n : bg.supernovae()) {
            // A bright flash, then a slowly expanding, fading shell.
            const float p = n.progress();
            const float flash = p < 0.08f ? p / 0.08f : std::exp(-(p - 0.08f) * 2.0f);
            const float gone = std::clamp((1.0f - p) / 0.4f, 0.0f, 1.0f);
            const float size = 60.0f + 240.0f * std::sqrt(p);
            const float frame_size = static_cast<float>(nova->sheet.frame_w) / nova->sheet.scale;
            draw_model_between(*nova, 0, nova->sheet.headings, p * static_cast<float>(nova->sheet.headings - 1), n.pos,
                               {.scale = size / frame_size, .alpha = flash * gone, .blend = SDL_BLENDMODE_ADD});
        }
    }
    if (show_planet) {
        // One that is close fills a good part of the field: darker, so that shots and words stand out from it.
        const float light = std::clamp(1.0f / bg.planet_scale(), 0.5f, 1.0f);
        draw_planet(bg.planet(), bg.planet_position(), time_seconds, bg.planet_scale(), 1.0f, light);
    }
    if (const Model* comet = show_comets ? find_model("comet") : nullptr; comet != nullptr) {
        for (const auto& c : bg.comets()) {
            // Its head is on the right of the picture, which is turned to the way it travels.
            const float angle = std::atan2(c.vel.y, c.vel.x) * 180.0f / kPi;
            draw_model_frame(*comet, 0, c.pos, angle, {.scale = c.scale, .alpha = 0.85f, .blend = SDL_BLENDMODE_ADD});
        }
    }
    for (const auto& a : bg.asteroids()) {
        if (a.hp <= 0.0f) {
            continue;  // shot down this tick; its explosion is drawn instead
        }
        if (const Model* rock = find_model(a.variant == 0 ? "asteroid_a" : "asteroid_b"); rock != nullptr) {
            // They don't all tumble about the same axis, but near enough for the light to be right.
            const float roll = 0.6f * std::sin(a.scale * 90.0f);
            draw_tumbling(*rock, a.angle, a.pos, a.scale, roll);
        }
    }
}

}  // namespace shooter
