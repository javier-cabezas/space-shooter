// Draws the lane of a Race mission: the speed it goes by at, what is in the way, and the doors at the end.

#include <algorithm>
#include <cmath>
#include <format>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

void Renderer::draw_lane_streaks(const Lane& lane) {
    // Dust going by: the faster the lane, the longer and brighter.
    const float fast = std::clamp((lane.speed - Lane::kSlowest) / (Lane::kFastest - Lane::kSlowest), 0.0f, 1.0f) *
                       (1.0f - std::min(lane.drag / Lane::kCrashSeconds, 1.0f));
    constexpr int kStreaks = 34;
    for (int i = 0; i < kStreaks; ++i) {
        // Scattered by the golden ratio, so they are even without being in rows.
        const float n = static_cast<float>(i);
        const float across = wrap(n * 0.618034f, 1.0f);
        const float depth = 0.4f + 0.6f * wrap(n * 0.754878f, 1.0f);
        const float length = (30.0f + 150.0f * fast) * depth;
        const float span = World::kHeight + 200.0f;
        const float y = wrap(n * 0.569840f * span + lane.travelled * 1.5f * depth, span) - 200.0f;
        draw_region_stretched("fx_laser", {across * World::kWidth - 1.5f * depth, y, 3.0f * depth, length}, {0.72f, 0.74f, 0.9f},
                              (0.16f + 0.5f * fast) * depth);
    }
}

void Renderer::draw_gate(const LaneThing& t, float time_seconds) {
    const Tint3 light = t.passed ? Tint3{0.35f, 1.0f, 0.55f} : (t.missed ? Tint3{0.9f, 0.2f, 0.15f} : Tint3{1.0f, 0.75f, 0.25f});
    const Vec2 left = t.pos - Vec2{LaneThing::kGateHalf, 0.0f};
    const Vec2 right = t.pos + Vec2{LaneThing::kGateHalf, 0.0f};
    const float glow = t.missed ? 0.25f : 0.75f + 0.25f * std::sin(time_seconds * 6.0f);
    // The light between the posts, with chevrons that run towards the middle.
    thick_line(left, right, 9.0f, {light.r, light.g, light.b, 0.16f * glow});
    thick_line(left, right, 2.2f, {light.r, light.g, light.b, 0.7f * glow});
    if (!t.passed && !t.missed) {
        for (const float side : {-1.0f, 1.0f}) {
            for (int i = 0; i < 3; ++i) {
                const float along = wrap(time_seconds * 0.9f + static_cast<float>(i) / 3.0f, 1.0f);
                const Vec2 at = t.pos + Vec2{side * (LaneThing::kGateHalf - 18.0f - 44.0f * along), 0.0f};
                const SDL_FColor c{light.r, light.g, light.b, 0.9f * (1.0f - along)};
                thick_line(at + Vec2{side * 6.0f, -7.0f}, at, 2.6f, c);
                thick_line(at, at + Vec2{side * 6.0f, 7.0f}, 2.6f, c);
            }
        }
    }
    for (const Vec2 post : {left, right}) {
        draw_model("lane_post", post);
        draw_tinted("fx_glow", post, 1.5f, light, 0.8f * glow);
    }
}

void Renderer::draw_lane(const MissionState& m, float time_seconds) {
    const Lane& lane = m.lane;
    if (m.chase_plan() != nullptr) {
        draw_hulks(lane);
    }
    draw_lane_streaks(lane);
    draw_mast(m);
    for (const LaneThing& t : lane.things) {
        if (t.gone) {
            continue;  // it breaks up as this is drawn
        }
        std::string_view name;
        switch (t.kind) {
            case LaneThing::Kind::Gate: draw_gate(t, time_seconds); continue;
            case LaneThing::Kind::Beacon: draw_beacon(t, time_seconds); continue;
            case LaneThing::Kind::Lamp: draw_mast_lamp(t, time_seconds); continue;
            case LaneThing::Kind::Runner: continue;  // over all the rest of it
            case LaneThing::Kind::Sleeper: name = "sleeper"; break;
            case LaneThing::Kind::Watch: name = "watchlight"; break;
            case LaneThing::Kind::Barrier: name = "lane_barrier"; break;
            case LaneThing::Kind::Poster: name = "lane_poster"; break;
            case LaneThing::Kind::Wreck: name = t.radius > 40.0f ? "lane_wreck_a" : (t.radius > 25.0f ? "lane_wreck_b" : "lane_wreck_c"); break;
        }
        draw_model(name, t.pos, t.angle);
        if (t.flash > 0.0f) {
            draw_model(name, t.pos, t.angle, {.alpha = 0.6f * t.flash / LaneThing::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
        }
    }
    for (const LaneThing& t : lane.things) {
        if (t.kind == LaneThing::Kind::Runner && !t.gone) {
            draw_runner(t, time_seconds);
        }
    }
    if (m.heat() != nullptr) {
        draw_race(m, time_seconds);
    }
    if (m.chase_plan() != nullptr) {
        draw_quarry(m, time_seconds);
    }
    if (m.doors()) {
        const float y = lane.door_y(m.spec->lane.back());
        if (y > -60.0f) {
            // Shut behind the ship once it is through.
            const float after = std::clamp((m.won_age() - 0.85f) / 0.35f, 0.0f, 1.0f);
            const float half = lane.door_gap(m.clock) * 0.5f * (1.0f - after);
            const Vec2 middle{World::kWidth * 0.5f, y};
            constexpr float kDoorWidth = 160.0f;  // from the middle of a door to its edge
            draw_model("lane_door_left", middle - Vec2{half + kDoorWidth, 0.0f});
            draw_model("lane_door_right", middle + Vec2{half + kDoorWidth, 0.0f});
            const float blink = 0.5f + 0.5f * std::sin(time_seconds * 9.0f);
            for (const float side : {-1.0f, 1.0f}) {
                draw_tinted("fx_glow", middle + Vec2{side * (half + 21.0f), 0.0f}, 2.6f, {1.0f, 0.35f, 0.15f}, 0.7f * blink);
            }
        }
    }
}

void Renderer::draw_lane_notes(const Lane& lane) {
    const UiScale scale(sdl_);
    for (const Lane::Note& n : lane.notes) {
        const float a = std::clamp((Lane::Note::kSeconds - n.age) / 0.4f, 0.0f, 1.0f);
        const std::string text = std::format("{:+}", n.seconds);
        const float kPixel = n.hers ? 1.7f : 2.6f;
        const float w = (static_cast<float>(text.size()) * 6.0f - 1.0f) * kPixel;
        draw_text(text, {n.pos.x / kUiScale - w * 0.5f, n.pos.y / kUiScale - 10.0f}, kPixel,
                  n.seconds < 0 ? SDL_Color{255, 110, 90, to_byte(a)} : n.hers ? SDL_Color{255, 214, 100, to_byte(a)} : SDL_Color{150, 255, 180, to_byte(a)});
    }
}

}  // namespace shooter
