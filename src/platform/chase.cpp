// Draws The Ninth Seat: the ship ahead, the dark of the yard with what little light there is in it, and the signal.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr float kDarkScale = 0.5f;  // pixels of the light map in a unit: light has no edges to lose

/// A cone of light from `from` along `heading` (radians), fading out towards its sides and its far end.
void light_cone(SDL_Renderer* sdl, Vec2 from, float heading, float half, float reach, SDL_FColor color, float size) {
    constexpr int kRays = 14;
    constexpr int kSteps = 5;
    std::vector<SDL_Vertex> v;
    std::vector<int> idx;
    v.reserve((kRays + 1) * (kSteps + 1));
    for (int r = 0; r <= kRays; ++r) {
        const float side = static_cast<float>(r) / static_cast<float>(kRays) * 2.0f - 1.0f;
        const float across = 1.0f - side * side;
        for (int s = 0; s <= kSteps; ++s) {
            const float far = static_cast<float>(s) / static_cast<float>(kSteps);
            const Vec2 at = (from + from_angle(heading + side * half, reach * far)) * size;
            const float k = across * (1.0f - far * far);
            v.push_back({{at.x, at.y}, {color.r * k, color.g * k, color.b * k, color.a}, {0.0f, 0.0f}});
            if (r < kRays && s < kSteps) {
                const int here = r * (kSteps + 1) + s;
                const int next = here + kSteps + 1;
                idx.insert(idx.end(), {here, next, here + 1, here + 1, next, next + 1});
            }
        }
    }
    SDL_SetRenderDrawBlendMode(sdl, SDL_BLENDMODE_ADD);
    SDL_RenderGeometry(sdl, nullptr, v.data(), static_cast<int>(v.size()), idx.data(), static_cast<int>(idx.size()));
    SDL_SetRenderDrawBlendMode(sdl, SDL_BLENDMODE_BLEND);
}

/// A round light that fades out towards its edge.
void light_pool(SDL_Renderer* sdl, Vec2 at, float radius, SDL_FColor color, float size) {
    constexpr int kSides = 24;
    std::array<SDL_Vertex, 2 * kSides + 1> v;
    std::array<int, 9 * kSides> idx{};
    const auto vertex = [&](Vec2 p, float k) {
        return SDL_Vertex{{p.x * size, p.y * size}, {color.r * k, color.g * k, color.b * k, color.a}, {0.0f, 0.0f}};
    };
    v[0] = vertex(at, 1.0f);
    std::size_t n = 0;
    for (int i = 0; i < kSides; ++i) {
        const Vec2 way = from_angle(static_cast<float>(i) * 360.0f / kSides * kDegToRad, radius);
        v[static_cast<std::size_t>(1 + i)] = vertex(at + way * 0.5f, 0.6f);
        v[static_cast<std::size_t>(1 + kSides + i)] = vertex(at + way, 0.0f);
        const int next = (i + 1) % kSides;
        for (const int k : {0, 1 + i, 1 + next, 1 + i, 1 + kSides + i, 1 + next, 1 + next, 1 + kSides + i, 1 + kSides + next}) {
            idx[n++] = k;
        }
    }
    SDL_SetRenderDrawBlendMode(sdl, SDL_BLENDMODE_ADD);
    SDL_RenderGeometry(sdl, nullptr, v.data(), static_cast<int>(v.size()), idx.data(), static_cast<int>(idx.size()));
    SDL_SetRenderDrawBlendMode(sdl, SDL_BLENDMODE_BLEND);
}

/// How strong a watch light is: out for a while once it has raised the alarm.
float watch_strength(const LaneThing& t) { return t.age < 0.0f ? 0.0f : 1.0f; }

}  // namespace

void Renderer::draw_hulks(const Lane& lane) {
    // The big ones, further down, that the rest of the yard has grown over.
    constexpr int kHulks = 7;
    constexpr float kSpan = 2100.0f;
    for (int i = 0; i < kHulks; ++i) {
        const float n = static_cast<float>(i);
        const float y = wrap(n * kSpan / kHulks + lane.travelled * 0.55f, kSpan) - 300.0f;
        const float x = World::kWidth * (0.08f + 0.84f * wrap(n * 0.618034f + 0.2f, 1.0f));
        const float shade = 0.36f + 0.1f * wrap(n * 0.754878f, 1.0f);
        draw_model(i % 3 == 1 ? "lane_wreck_b" : "lane_wreck_a", {x, y}, n * 73.0f, {.scale = 2.3f + 0.5f * wrap(n * 0.41f, 1.0f), .tint = {shade, shade, shade * 1.12f}});
    }
}

void Renderer::draw_quarry(const MissionState& m, float time_seconds) {
    const Chase& c = m.chase;
    if (c.crate && m.outcome != MissionState::Outcome::Won) {  // aboard by then
        const Vec2 at{World::kWidth * 0.5f, Chase::kCrateY};
        const float pulse = 0.5f + 0.5f * std::sin(time_seconds * 5.0f);
        draw_ring(at, Chase::kCrateRadius + 6.0f + 3.0f * pulse, 2.0f, {1.0f, 0.78f, 0.42f, 0.8f});
        draw_model("seat_crate", at + Vec2{0.0f, 2.0f * std::sin(time_seconds * 1.7f)});
    }
    if (c.gone) {
        return;
    }
    if (const Model* model = find_model("quarry")) {
        // One frame for each bank, from the most to the left to the most to the right.
        const int banks = model->sheet.banks;
        const float level = (1.0f + std::clamp(c.vel.x / Chase::kSpeed, -1.0f, 1.0f)) * 0.5f * static_cast<float>(banks - 1);
        draw_model_between(*model, 0, banks, level, c.pos, {});
    }
}

void Renderer::draw_dark(const World& world, float time_seconds) {
    const auto& m = world.mission();
    if (!m || m->chase_plan() == nullptr) {
        return;
    }
    const Chase& c = m->chase;
    const Player& p = world.player();
    // It gets light, slowly, once it is over.
    const float day = m->outcome == MissionState::Outcome::Won ? std::clamp(m->won_age() / 1.2f, 0.0f, 1.0f) : 0.0f;
    const auto dim_light = [&](float v) { return v + (1.0f - v) * day; };

    if (dark_ == nullptr) {
        dark_.reset(SDL_CreateTexture(sdl_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, static_cast<int>(World::kWidth * kDarkScale),
                                      static_cast<int>(World::kHeight * kDarkScale)));
        if (dark_ != nullptr) {
            SDL_SetTextureBlendMode(dark_.get(), SDL_BLENDMODE_MOD);
            SDL_SetTextureScaleMode(dark_.get(), SDL_SCALEMODE_LINEAR);
        }
    }
    SDL_Texture* before = SDL_GetRenderTarget(sdl_);
    if (dark_ != nullptr && SDL_SetRenderTarget(sdl_, dark_.get())) {
        SDL_SetRenderDrawColor(sdl_, to_byte(dim_light(0.17f)), to_byte(dim_light(0.21f)), to_byte(dim_light(0.33f)), 255);
        SDL_RenderClear(sdl_);
        if (p.alive()) {
            light_cone(sdl_, p.position(), p.facing(), Chase::kLampHalfDeg * 1.35f * kDegToRad, Chase::kLampReach * 1.12f, {1.25f, 1.18f, 1.0f, 1.0f}, kDarkScale);
            light_pool(sdl_, p.position(), Chase::kHalo * 1.4f, {0.75f, 0.75f, 0.75f, 1.0f}, kDarkScale);
        }
        for (const LaneThing& t : m->lane.things) {
            if (t.kind == LaneThing::Kind::Watch) {
                const float on = watch_strength(t);
                light_pool(sdl_, t.pos, 60.0f, {0.5f * on, 0.45f * on, 0.4f * on, 1.0f}, kDarkScale);
                light_cone(sdl_, t.pos, t.angle * kDegToRad, Chase::kWatchHalfDeg * 1.3f * kDegToRad, Chase::kWatchReach * 1.1f, {on, 0.8f * on, 0.6f * on, 1.0f}, kDarkScale);
            } else if (t.kind == LaneThing::Kind::Sleeper) {
                light_pool(sdl_, t.pos, 34.0f, {0.18f, 0.28f, 0.45f, 1.0f}, kDarkScale);
            } else {
                light_pool(sdl_, t.pos, t.reach() * 1.8f, {0.16f, 0.17f, 0.2f, 1.0f}, kDarkScale);  // enough to fly round it by
            }
        }
        if (!c.gone && c.lights()) {
            light_pool(sdl_, c.pos, 78.0f, {0.8f, 0.66f, 0.5f, 1.0f}, kDarkScale);
        }
        if (c.crate) {
            light_pool(sdl_, {World::kWidth * 0.5f, Chase::kCrateY}, 110.0f, {1.0f, 0.82f, 0.55f, 1.0f}, kDarkScale);
        }
        for (const Enemy& e : world.enemies()) {
            light_pool(sdl_, e.pos, e.radius() * 2.6f + 10.0f, {0.75f, 0.55f, 0.5f, 1.0f}, kDarkScale);
        }
        for (const PowerUp& u : world.power_ups()) {
            light_pool(sdl_, u.pos, 46.0f, {0.9f, 0.9f, 0.9f, 1.0f}, kDarkScale);
        }
        for (const World::Crate& u : world.crates()) {
            light_pool(sdl_, u.pos, 46.0f, {0.9f, 0.9f, 0.9f, 1.0f}, kDarkScale);
        }
        for (const Explosion& x : world.explosions()) {
            const float k = 1.0f - std::clamp(x.progress(), 0.0f, 1.0f);
            light_pool(sdl_, x.pos, x.size * 2.6f, {k, 0.72f * k, 0.45f * k, 1.0f}, kDarkScale);
        }
        SDL_SetRenderTarget(sdl_, before);
        const SDL_FRect full{0.0f, 0.0f, World::kWidth, World::kHeight};
        SDL_RenderTexture(sdl_, dark_.get(), nullptr, &full);
    }

    // What shines by itself, over the dark.
    const float left = 1.0f - day;
    for (const Chase::Ember& e : c.trail) {
        const float k = 1.0f - e.age / Chase::Ember::kSeconds;
        const float glow = c.lights() ? 0.35f : 0.95f;
        draw_tinted("fx_glow", e.pos, 0.5f + 0.9f * k, {0.35f, 0.75f, 1.0f}, glow * k * left);
    }
    if (!c.gone && c.lights()) {
        for (const float side : {-1.0f, 1.0f}) {
            draw_tinted("fx_glow", c.pos + Vec2{side * 24.0f, 16.0f}, 1.3f, {1.0f, 0.68f, 0.3f}, 0.95f);
        }
        draw_tinted("fx_glow", c.pos + Vec2{0.0f, 26.0f}, 1.9f, {1.0f, 0.72f, 0.36f}, 0.95f);
    }
    if (p.alive() && left > 0.0f) {
        light_cone(sdl_, p.position() + p.forward() * 20.0f, p.facing(), Chase::kLampHalfDeg * kDegToRad, Chase::kLampReach * 0.95f, {0.2f * left, 0.19f * left, 0.15f * left, 1.0f}, 1.0f);
    }
    for (const LaneThing& t : m->lane.things) {
        if (t.kind == LaneThing::Kind::Watch) {
            // Red as it is about to raise the alarm.
            const float on = watch_strength(t) * left;
            const float caught = std::clamp(t.age / Chase::kWatchSeconds, 0.0f, 1.0f);
            light_cone(sdl_, t.pos, t.angle * kDegToRad, Chase::kWatchHalfDeg * kDegToRad, Chase::kWatchReach, {0.42f * on, 0.34f * on * (1.0f - 0.8f * caught), 0.2f * on * (1.0f - caught), 1.0f}, 1.0f);
            draw_tinted("fx_glow", t.pos, 2.2f, {1.0f, 0.8f, 0.5f}, 0.9f * on);
            if (t.age < 0.0f) {
                draw_tinted("fx_glow", t.pos, 1.5f, {1.0f, 0.15f, 0.1f}, 0.5f + 0.5f * std::sin(time_seconds * 12.0f));
            }
        } else if (t.kind == LaneThing::Kind::Sleeper) {
            // Breathing while it sleeps. As it wakes up its eye goes from blue to orange, and a ring closes round it.
            const float k = std::clamp(t.age, 0.0f, 1.0f);
            const float breath = 0.45f + 0.2f * std::sin(time_seconds * 1.6f + t.anchor_x);
            draw_tinted("fx_glow", t.pos, 1.0f + 1.0f * k, {0.25f + 0.75f * k, 0.5f - 0.05f * k, 1.0f - 0.9f * k}, breath + (1.0f - breath) * k);
            if (k > 0.05f) {
                draw_ring(t.pos, 44.0f - 18.0f * k, 2.2f, {1.0f, 0.6f, 0.2f, 0.25f + 0.75f * k});
            }
        }
    }
}

void Renderer::draw_signal(const MissionState& m, float left, float right) {
    const Chase& c = m.chase;
    constexpr float kTop = 74.0f;
    SDL_SetRenderDrawColor(sdl_, 8, 8, 16, 165);
    // The top of it starts a little to the right, to keep off the experience bar.
    constexpr float kStep = 86.0f;
    constexpr float kAside = 32.0f;
    const std::array<SDL_FRect, 2> back{SDL_FRect{left + kAside - 6.0f, kTop, right - left - kAside + 14.0f, kStep - kTop},
                                        SDL_FRect{left - 8.0f, kStep, right - left + 16.0f, kTop + 38.0f - kStep}};
    SDL_RenderFillRects(sdl_, back.data(), static_cast<int>(back.size()));
    const bool low = c.signal < Chase::kBonus;
    const SDL_Color color = low ? SDL_Color{255, 110, 90, 255} : c.seen ? SDL_Color{150, 255, 180, 255} : SDL_Color{255, 206, 96, 255};
    draw_text("SIGNAL", {left + kAside, 79.0f}, 1.5f, color);
    // Bars, as a receiver shows them: the higher, the further to the right.
    constexpr int kBars = 16;
    const float from = left + kAside + 62.0f;
    const float step = (right - from) / static_cast<float>(kBars);
    const int full = static_cast<int>(std::ceil(c.signal * static_cast<float>(kBars) - 0.001f));
    for (int i = 0; i < kBars; ++i) {
        const float h = 5.0f + 9.0f * static_cast<float>(i) / static_cast<float>(kBars - 1);
        const SDL_FRect r{from + step * static_cast<float>(i), 91.0f - h, step - 3.0f, h};
        const bool on = i < full;
        SDL_SetRenderDrawColor(sdl_, on ? color.r : Uint8{70}, on ? color.g : Uint8{74}, on ? color.b : Uint8{92}, on ? Uint8{255} : Uint8{200});
        SDL_RenderFillRect(sdl_, &r);
    }
}

}  // namespace shooter
