// Draws Hale's Hour: wrecks, the lights that search between them and the machines that carry them, and Hale.

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

/// How far light gets from `from` along `heading` (radians) before a wreck stops it.
float light_reach(const Quiet& q, Vec2 from, float heading, float reach) {
    const Vec2 way = from_angle(heading, 1.0f);
    float far = reach;
    for (const Hulk& h : q.hulks) {
        const Vec2 to = h.pos - from;
        const float along = to.x * way.x + to.y * way.y;
        const float r = h.radius * 0.85f;
        const float off = to.x * to.x + to.y * to.y - along * along;
        if (along > 0.0f && off < r * r) {
            far = std::min(far, std::max(along - std::sqrt(r * r - off) * 0.6f, 0.0f));  // some of it falls on the wreck
        }
    }
    return far;
}

}  // namespace

void Renderer::draw_search_light(const Quiet& q, const Searcher& s, SDL_FColor color) {
    constexpr int kRays = 36;
    std::vector<SDL_Vertex> v;
    std::vector<int> idx;
    const auto vertex = [&](Vec2 at, float k) { return SDL_Vertex{{at.x, at.y}, {color.r * k, color.g * k, color.b * k, 1.0f}, {0.0f, 0.0f}}; };
    for (int r = 0; r <= kRays; ++r) {
        const float side = static_cast<float>(r) / kRays * 2.0f - 1.0f;
        const float heading = (s.angle + side * s.half()) * kDegToRad;
        const float far = light_reach(q, s.pos, heading, s.reach());
        // An even light with a soft edge: what is in it and what isn't has to be plain to see.
        const float across = std::min((1.0f - std::abs(side)) * 7.0f, 1.0f);
        const auto fade = [&](float d) { return across * (1.0f - 0.62f * d / s.reach()); };
        const float half = far * 0.5f;
        v.push_back(vertex(s.pos, across));
        v.push_back(vertex(s.pos + from_angle(heading, half), fade(half)));
        v.push_back(vertex(s.pos + from_angle(heading, far), fade(far)));
        if (r < kRays) {
            const int at = 3 * r;
            idx.insert(idx.end(), {at, at + 1, at + 4, at + 1, at + 2, at + 4, at + 4, at + 2, at + 5});
        }
    }
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_ADD);
    SDL_RenderGeometry(sdl_, nullptr, v.data(), static_cast<int>(v.size()), idx.data(), static_cast<int>(idx.size()));
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
}

void Renderer::draw_light_wall(const Searcher& s, SDL_FColor color, float time_seconds) {
    const bool up = s.way.y < 0.0f;
    if (s.wait > 0.0f) {
        // Where it will come from.
        const float beat = 0.5f + 0.5f * std::sin(time_seconds * 12.0f);
        const float y = up ? World::kHeight : 0.0f;
        const SDL_FRect edge{0.0f, up ? y - 16.0f : y, World::kWidth, 16.0f};
        SDL_SetRenderDrawColorFloat(sdl_, color.r, color.g, color.b, 0.15f + 0.35f * beat);
        SDL_RenderFillRect(sdl_, &edge);
        return;
    }
    constexpr float kHalf = Searcher::kWallHalf;
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_ADD);
    const SDL_FColor full{color.r, color.g, color.b, 1.0f};
    const SDL_FColor dim{color.r * 0.45f, color.g * 0.45f, color.b * 0.45f, 1.0f};
    for (const float side : {-1.0f, 1.0f}) {
        const std::array<SDL_Vertex, 4> v{{{{0.0f, s.pos.y}, dim, {}}, {{World::kWidth, s.pos.y}, dim, {}}, {{World::kWidth, s.pos.y + side * kHalf}, full, {}}, {{0.0f, s.pos.y + side * kHalf}, full, {}}}};
        const std::array<int, 6> idx{0, 1, 2, 0, 2, 3};
        SDL_RenderGeometry(sdl_, nullptr, v.data(), 4, idx.data(), 6);
    }
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
    for (const float side : {-1.0f, 1.0f}) {
        thick_line({0.0f, s.pos.y + side * kHalf}, {World::kWidth, s.pos.y + side * kHalf}, 2.0f, {color.r + 0.4f, color.g + 0.4f, color.b + 0.4f, 0.75f});
    }
    draw_model("search_wall_left", {30.0f, s.pos.y});
    draw_model("search_wall_right", {World::kWidth - 30.0f, s.pos.y});
}

void Renderer::draw_quiet(const World& world, float time_seconds) {
    const Quiet* q = world.quiet();
    if (q == nullptr) {
        return;
    }
    for (const Hulk& h : q->hulks) {
        const std::string_view name = h.radius > 40.0f ? "lane_wreck_a" : (h.radius > 25.0f ? "lane_wreck_b" : "lane_wreck_c");
        const float size = h.radius / (h.radius > 40.0f ? 44.0f : h.radius > 25.0f ? 28.0f : 16.0f);
        draw_model(name, h.pos, h.angle, {.scale = size, .tint = {0.80f, 0.86f, 1.0f}});
    }
    // Pale while they search, red when they have seen something.
    const float red = q->alarm > 0.0f ? std::min(q->alarm / 0.5f, 1.0f) : 0.7f * q->notice;
    const SDL_FColor color{0.30f + 0.30f * red, 0.38f - 0.28f * red, 0.44f - 0.34f * red, 1.0f};
    for (const Searcher& s : q->searchers) {
        if (!s.wall()) {
            draw_search_light(*q, s, color);
        }
    }
    for (const Searcher& s : q->searchers) {
        if (s.wall()) {
            draw_light_wall(s, color, time_seconds);
            continue;
        }
        draw_model(s.patrol() ? "search_patrol" : "search_post", s.pos, s.angle);
        draw_tinted("fx_glow", s.pos + from_angle(s.angle * kDegToRad, s.patrol() ? 26.0f : 14.0f), 1.5f, red > 0.5f ? Tint3{1.0f, 0.3f, 0.2f} : Tint3{0.8f, 0.92f, 1.0f}, 0.9f);
    }
    // Hale, whose engine tells when to be cold.
    const bool on = q->hale_dark <= 0.0f && q->stopped <= 0.0f;
    const float flicker = 0.85f + 0.15f * std::sin(time_seconds * 39.0f);
    if (on || world.mission_won()) {
        for (const float x : {-11.0f, 11.0f}) {
            draw_tinted("fx_glow", q->hale + Vec2{x, 32.0f}, 1.7f * flicker, {0.45f, 0.8f, 1.0f}, 0.9f);
        }
    }
    const float shade = on || world.mission_won() ? 1.0f : 0.62f;
    draw_model("wing_hale", q->hale, 0.0f, {.bank = std::clamp(q->hale_vel.x / 110.0f, -1.0f, 1.0f), .tint = {shade, shade, shade * 1.08f}});
    if (q->stopped > 0.0f && world.mission()->radio != nullptr && q->calls > 0 && !world.mission_won()) {
        // His radio, going out to nobody.
        for (int i = 0; i < 3; ++i) {
            const float t = std::fmod(world.mission()->radio_age / 1.8f + static_cast<float>(i) * 0.12f, 1.0f);
            if (world.mission()->radio_age / 1.8f + static_cast<float>(i) * 0.12f < 1.36f) {
                draw_ring(q->hale, 30.0f + 240.0f * t, 2.0f, {0.55f, 0.85f, 1.0f, 0.45f * (1.0f - t)});
            }
        }
    }
}

void Renderer::draw_noticed(const World& world) {
    const Quiet* q = world.quiet();
    if (q == nullptr || !world.player().alive() || world.mission()->outcome != MissionState::Outcome::Flying || q->stopped > 0.0f) {
        return;
    }
    const Vec2 at = world.player().position();
    if (q->notice > 0.0f) {
        constexpr int kSteps = 32;
        const int lit = static_cast<int>(std::ceil(q->notice * kSteps));
        for (int i = 0; i < lit; ++i) {
            const float from = 2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / kSteps;
            thick_line(at + from_angle(from, 42.0f), at + from_angle(from + 1.6f * std::numbers::pi_v<float> / kSteps, 42.0f), 4.0f, {1.0f, 0.35f, 0.25f, 0.95f});
        }
    } else if (q->lit && q->cold()) {
        draw_ring(at, 42.0f, 1.5f, {0.6f, 1.0f, 0.85f, 0.5f});
    }
}

}  // namespace shooter
