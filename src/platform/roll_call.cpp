// Draws Roll Call: Kane's scow, the flight recorders and the mines, the wrecks drifting by, and what has been
// found of nine squadrons at the top of the screen.

#include <array>
#include <cmath>
#include <format>

#include "game/world.hpp"
#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

namespace shooter {

namespace {

constexpr float kBarX = 78.0f;  // in UI units
constexpr float kBarY = 105.0f;
constexpr float kSlot = 32.0f;  // of one squadron, and the gap to the next
constexpr float kGap = 4.5f;

/// Each squadron's paint.
constexpr std::array<Renderer::Tint3, RollCall::kSquadrons> kPaint{{
    {1.0f, 0.45f, 0.40f}, {1.0f, 0.70f, 0.32f}, {1.0f, 0.93f, 0.42f}, {0.58f, 0.92f, 0.42f}, {0.36f, 0.88f, 0.74f},
    {0.42f, 0.74f, 1.0f}, {0.66f, 0.58f, 1.0f}, {1.0f, 0.58f, 0.88f}, {0.96f, 0.95f, 0.90f}}};

std::string_view sheet_of(RecorderKind kind) {
    switch (kind) {
        case RecorderKind::Box: return "recorder_box";
        case RecorderKind::Drum: return "recorder_drum";
        case RecorderKind::Ball: return "recorder_ball";
        case RecorderKind::Kane: return "recorder_kane";
    }
    return "recorder_box";
}

float slot_x(int squadron) { return kBarX + (kSlot + kGap) * static_cast<float>(squadron); }

}  // namespace

void Renderer::draw_recorder(RecorderKind kind, int squadron, Vec2 at, float turn, float tumble, float scale, float pale) {
    const Model* model = find_model(sheet_of(kind));
    if (model == nullptr) {
        return;
    }
    const int frames = model->sheet.frames();
    const Tint3 own = kind == RecorderKind::Kane ? Tint3{0.85f, 0.95f, 1.0f} : kPaint[static_cast<std::size_t>(squadron)];
    const auto towards_white = [&](float c) { return pale < 0.0f ? c * (1.0f + pale) : c + (1.0f - c) * pale; };
    const Tint3 paint{towards_white(own.r), towards_white(own.g), towards_white(own.b)};
    draw_model_frame(*model, static_cast<int>(wrap(tumble, 1.0f) * static_cast<float>(frames)) % frames, at, turn,
                     {.scale = scale, .tint = paint});
}

void Renderer::draw_wreck_ground(const MissionState& m) {
    // What the recorders came out of: one wreck after another drifts by, far behind.
    constexpr float kEvery = 190.0f;
    constexpr float kSpeed = 30.0f;
    constexpr std::array<std::string_view, 5> kWrecks{"lane_wreck_b", "lane_wreck_c", "lane_wreck_a", "lane_wreck_c", "lane_wreck_b"};
    const float down = m.roll.age * kSpeed + 620.0f;
    const int newest = static_cast<int>(std::floor(down / kEvery));
    for (int i = newest; i > newest - 7 && i >= 0; --i) {
        const float n = static_cast<float>(i);
        const float y = down - n * kEvery - 130.0f;
        const float x = 60.0f + wrap(n * 0.618034f + 0.2f, 1.0f) * (World::kWidth - 120.0f);
        const Model* wreck = find_model(kWrecks[static_cast<std::size_t>(i) % kWrecks.size()]);
        if (wreck == nullptr) {
            return;
        }
        const int frames = wreck->sheet.frames();
        const float tumble = wrap(n * 0.37f + m.roll.age * (0.018f + 0.006f * static_cast<float>(i % 3)) * (i % 2 == 0 ? 1.0f : -1.0f), 1.0f);
        const Tint3 paint = kPaint[static_cast<std::size_t>(i % RollCall::kSquadrons)];
        draw_model_frame(*wreck, static_cast<int>(tumble * static_cast<float>(frames)) % frames, {x, y}, n * 47.0f,
                         {.scale = 0.8f, .tint = {0.20f + 0.16f * paint.r, 0.20f + 0.16f * paint.g, 0.24f + 0.16f * paint.b}});
    }
}

void Renderer::draw_scow(const Scow& s, float time_seconds) {
    if (s.pos.y < -80.0f) {
        return;
    }
    const float flicker = 0.85f + 0.15f * std::sin(time_seconds * 37.0f);
    for (const float x : {-34.0f, 34.0f}) {
        draw_tinted("fx_glow", s.pos + Vec2{x, -40.0f}, 1.5f * flicker, {1.0f, 0.55f, 0.2f}, 0.8f);
    }
    const float rattle = s.flash > 0.0f ? 1.5f * std::sin(time_seconds * 90.0f) : 0.0f;
    const Vec2 at = s.pos + Vec2{rattle, 0.0f};
    draw_model("scow", at, 0.0f);
    if (s.flash > 0.0f) {
        draw_model("scow", at, 0.0f, {.alpha = 0.3f * s.flash / Scow::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
    }
}

void Renderer::draw_recorders(const MissionState& m, float time_seconds) {
    for (const Recorder& d : m.roll.recorders) {
        const Tint3 paint = kPaint[static_cast<std::size_t>(d.squadron)];
        if (d.pieces > 1) {
            // One in the middle and the others round it, twisted to and fro until the strap gives.
            const float strain = d.strain();
            const bool about_to = d.age > Recorder::kStrapSeconds * 0.62f;
            const float warn = about_to ? 0.5f + 0.5f * std::sin(time_seconds * 26.0f) : 0.0f;
            draw_tinted("fx_glow", d.pos, 3.9f, about_to ? Tint3{1.0f, 0.5f, 0.3f} : paint, 0.35f + 0.35f * warn);
            const float out = 15.0f + 2.5f * d.age / Recorder::kStrapSeconds;
            const float turn = d.age * 22.0f + strain * 1.6f;
            for (int i = 1; i <= d.pieces; ++i) {
                const bool middle = i == d.pieces && d.pieces > 2;  // two of them hang side by side
                const float at = (turn + 360.0f * static_cast<float>(i) / static_cast<float>(d.pieces > 2 ? d.pieces - 1 : 2)) * kDegToRad;
                draw_recorder(static_cast<RecorderKind>(i % 3), d.squadron, middle ? d.pos : d.pos + rotated({0.0f, -out}, at), at / kDegToRad,
                              0.12f * static_cast<float>(i), 1.05f, i % 2 == 1 ? 0.35f : 0.0f);
            }
            // The strap.
            draw_ring(d.pos, out + 8.0f, 2.2f, about_to ? SDL_FColor{1.0f, 0.75f - 0.4f * warn, 0.4f, 0.9f} : SDL_FColor{0.62f, 0.64f, 0.70f, 0.85f});
            continue;
        }
        const bool last = d.kind == RecorderKind::Kane;
        const bool ninth = d.squadron == RollCall::kSquadrons - 1;
        const float pulse = 0.8f + 0.2f * std::sin(time_seconds * 7.0f + d.anchor_x);
        draw_tinted("fx_glow", d.pos, last ? 4.2f * pulse : 2.5f, last ? Tint3{1.0f, 0.85f, 0.5f} : paint, last ? 0.6f : (ninth ? 0.5f : 0.34f));
        draw_recorder(d.kind, d.squadron, d.pos, d.spin * d.age, d.age * (last ? 0.12f : 0.55f), last ? 1.45f : 1.2f, d.cracked ? -0.35f : 0.0f);
    }
}

void Renderer::draw_scrap_mines(const MissionState& m, float time_seconds) {
    for (const Parcel& t : m.parcels) {
        const float tick = 0.5f + 0.5f * std::sin(time_seconds * 11.0f);
        draw_tinted("fx_glow", t.pos, 2.6f, {1.0f, 0.3f, 0.2f}, 0.25f + 0.4f * tick);
        draw_model("scrap_mine", t.pos, t.age * 40.0f);
    }
}

void Renderer::draw_roll_call(const MissionState& m) {
    const RollCall& t = m.roll;
    const RollPlan* plan = m.roll_plan();
    if (plan == nullptr) {
        return;
    }
    const int spare = t.spare(*plan);
    const bool only_his = plan->last && t.squadrons_found() == RollCall::kSquadrons && !t.last;
    const bool all = t.squadrons_found() == RollCall::kSquadrons && t.last;
    const std::string left = all ? "ALL ACCOUNTED FOR" : std::format("{}/9 SQUADRONS FOUND", t.squadrons_found());
    draw_text(left, {kBarX, 89.0f}, 1.5f, {230, 215, 190, 230});
    const std::string right = all ? "" : only_his ? "KANE'S RECORDER" : spare < 0 ? "TOO MANY LOST" : std::format("{} TO SPARE", spare);
    const float w = (static_cast<float>(right.size()) * 6.0f - 1.0f) * 1.5f;
    const SDL_Color color = spare < 0 ? SDL_Color{235, 80, 75, 240} : spare > 6 || only_his ? SDL_Color{120, 220, 150, 240} : SDL_Color{255, 190, 90, 240};
    draw_text(right, {slot_x(RollCall::kSquadrons - 1) + kSlot - w, 89.0f}, 1.5f, color);
    for (int s = 0; s < RollCall::kSquadrons; ++s) {
        const auto k = static_cast<std::size_t>(s);
        const Tint3 paint = kPaint[k];
        const bool now = s >= plan->first && s < plan->first + plan->squadrons;
        const float x = slot_x(s);
        SDL_SetRenderDrawColor(sdl_, 24, 26, 36, 215);
        const SDL_FRect back{x, kBarY, kSlot, 9.0f};
        SDL_RenderFillRect(sdl_, &back);
        // Nine marks, in threes.
        const float piece = (kSlot - 6.0f) / static_cast<float>(RollCall::kPieces);
        for (int i = 0; i < RollCall::kPieces; ++i) {
            const SDL_FRect at{x + 1.0f + piece * static_cast<float>(i) + 2.0f * static_cast<float>(i / 3), kBarY + 2.0f, piece - 0.6f, 5.0f};
            const float shade = i < t.found[k] ? 1.0f : (now ? 0.28f : 0.13f);
            SDL_SetRenderDrawColor(sdl_, to_byte(paint.r * shade), to_byte(paint.g * shade), to_byte(paint.b * shade), 250);
            SDL_RenderFillRect(sdl_, &at);
        }
        if (t.done(s)) {
            SDL_SetRenderDrawColor(sdl_, 255, 214, 100, 235);
            const SDL_FRect rim{x - 1.0f, kBarY - 1.0f, kSlot + 2.0f, 11.0f};
            SDL_RenderRect(sdl_, &rim);
        }
        if (t.lit[k] > 0.0f) {
            const float a = t.lit[k] / RollCall::kLitSeconds;
            draw_tinted("fx_glow", {x + kSlot * 0.5f, kBarY + 4.5f}, 3.4f, {1.0f, 0.82f, 0.4f}, 0.8f * a);
        }
    }
    for (const Filed& s : t.filed) {
        if (s.age <= 0.0f) {
            continue;
        }
        const float k = s.age / Filed::kSeconds;
        const float ease = k * k * (3.0f - 2.0f * k);
        const Vec2 from = s.from * (1.0f / kUiScale);
        const Vec2 to{slot_x(s.squadron) + kSlot * 0.5f, kBarY + 4.0f};
        const Vec2 at = from + (to - from) * ease + Vec2{26.0f * std::sin(k * std::numbers::pi_v<float>) * (to.x > from.x ? -1.0f : 1.0f), 0.0f};
        draw_recorder(s.kind, s.squadron, at, k * 360.0f, k * 2.0f, 0.95f - 0.6f * ease);
    }
}

}  // namespace shooter
