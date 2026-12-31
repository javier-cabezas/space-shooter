#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <numbers>
#include <span>
#include <tuple>

#include "platform/render_util.hpp"
#include "platform/renderer.hpp"

// Shots, beams and explosions, drawn with the pictures of assets/baked/effects.
//
// The player's shots are long, point where they fly and are added light. The enemies' are round, with a
// dark rim, and drawn over everything else on the field: fire, smoke or a flash never hides one.

namespace shooter {

namespace {

using Tint3 = Renderer::Tint3;

constexpr float kPi = std::numbers::pi_v<float>;
constexpr Tint3 kWhite{1.0f, 1.0f, 1.0f};
constexpr Tint3 kHot{1.0f, 0.92f, 0.75f};
constexpr Tint3 kLancerRed{1.0f, 0.26f, 0.16f};
constexpr float kLargeBlast = 85.0f;  // from this size on, an explosion has the bigger, longer pictures
constexpr std::array<std::string_view, 3> kSmallBlasts{"blast_small_0", "blast_small_1", "blast_small_2"};
constexpr std::array<std::string_view, 2> kLargeBlasts{"blast_large_0", "blast_large_1"};
constexpr std::array<std::string_view, 3> kPuffs{"puff_0", "puff_1", "puff_2"};
/// Every picture of shots.png that is drawn here or in renderer.cpp.
constexpr std::array<std::string_view, 18> kPictures{"laser",  "flak",   "bolt",   "orb",    "orb_big", "shell",
                                                     "glow",   "streak", "flash",  "star_0", "star_1",  "ring",
                                                     "puff_0", "puff_1", "puff_2", "beam_core", "beam_cap", "beam_wisps"};

Tint3 tint_of(SparkHue hue) {
    switch (hue) {
        case SparkHue::Fire: return {1.0f, 0.58f, 0.2f};
        case SparkHue::Blue: return {0.4f, 0.68f, 1.0f};
        case SparkHue::Amber: return {1.0f, 0.7f, 0.25f};
        case SparkHue::Violet: return {0.74f, 0.45f, 1.0f};
        case SparkHue::Cyan: return {0.35f, 0.88f, 1.0f};
        case SparkHue::Green: return {0.4f, 1.0f, 0.55f};
        case SparkHue::Pink: return {1.0f, 0.4f, 0.65f};
    }
    return kWhite;
}

Tint3 blend(Tint3 a, Tint3 b, float t) { return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t)}; }

Vec2 both(float k) { return {k, k}; }

/// How fast the light of something goes: from 1 at 0 to nothing at 1.
float fading(float t) { return (1.0f - t) * (1.0f - t); }

std::string_view blast_sheet(bool large, std::uint32_t look) {
    return large ? kLargeBlasts[look % kLargeBlasts.size()] : kSmallBlasts[look % kSmallBlasts.size()];
}

/// Whether something `r` units to its edge at `p` touches the boss as it is drawn: its hull or its guns.
bool on_hull(const Boss& boss, Vec2 p, float r) {
    return boss.overlaps(p, r) ||
           std::ranges::any_of(Boss::kGunBoxes, [&](const Boss::Circle& c) { return (p - (boss.pos + c.offset)).length() < r + c.radius; });
}

}  // namespace

std::expected<void, std::string> Renderer::load_effects(const std::filesystem::path& dir) {
    auto shots = read_text(dir / "shots.txt");
    if (!shots) {
        return std::unexpected(shots.error());
    }
    auto manifest = parse_atlas_manifest(*shots);
    if (!manifest) {
        return std::unexpected(std::format("shots.txt: {}", manifest.error()));
    }
    fx_manifest_ = std::move(*manifest);
    auto texture = load_texture(sdl_, dir / "shots.png");
    if (!texture) {
        return std::unexpected(texture.error());
    }
    fx_ = std::move(*texture);
    for (const std::string_view name : kPictures) {
        const AtlasRegion* r = fx_manifest_.find(name);
        if (r == nullptr || r->x > fx_->w - r->w || r->y > fx_->h - r->h) {
            return std::unexpected(std::format("shots.txt: no '{}' inside the picture", name));
        }
    }

    auto text = read_text(dir / "blasts.txt");
    if (!text) {
        return std::unexpected(text.error());
    }
    auto sheets = parse_model_sheets(*text);
    if (!sheets) {
        return std::unexpected(std::format("blasts.txt: {}", sheets.error()));
    }
    for (ModelSheet& sheet : *sheets) {
        auto picture = load_texture(sdl_, dir / std::format("{}.png", sheet.name));
        if (!picture) {
            return std::unexpected(picture.error());
        }
        if (sheet.columns > (*picture)->w / sheet.frame_w || sheet.rows() > (*picture)->h / sheet.frame_h) {
            return std::unexpected(std::format("blasts.txt: '{}' is bigger than its picture", sheet.name));
        }
        blasts_.push_back({.sheet = std::move(sheet), .texture = std::move(*picture)});
    }
    const auto missing = [&](std::string_view name) {
        return std::ranges::none_of(blasts_, [&](const Model& m) { return m.sheet.name == name; });
    };
    for (const std::span<const std::string_view> names : {std::span<const std::string_view>(kSmallBlasts), std::span<const std::string_view>(kLargeBlasts)}) {
        if (const auto gone = std::ranges::find_if(names, missing); gone != names.end()) {
            return std::unexpected(std::format("blasts.txt: no '{}'", *gone));
        }
    }
    return {};
}

void Renderer::draw_fx(std::string_view name, Vec2 centre, const FxLook& look) {
    if (look.alpha <= 0.0f) {
        return;
    }
    const AtlasRegion* region = fx_manifest_.find(name);
    if (region == nullptr) {
        return;
    }
    const SDL_FRect src{static_cast<float>(region->x), static_cast<float>(region->y), static_cast<float>(region->w),
                        static_cast<float>(region->h)};
    const auto scale = static_cast<float>(fx_manifest_.scale);
    const float w = src.w / scale * look.scale.x;
    const float h = src.h / scale * look.scale.y;
    const SDL_FRect dst{centre.x - w * 0.5f, centre.y - h * 0.5f, w, h};
    SDL_SetTextureColorModFloat(fx_.get(), look.tint.r, look.tint.g, look.tint.b);
    SDL_SetTextureAlphaModFloat(fx_.get(), std::min(look.alpha, 1.0f));
    SDL_SetTextureBlendMode(fx_.get(), look.blend);
    SDL_RenderTextureRotated(sdl_, fx_.get(), &src, &dst, look.angle * 180.0f / kPi, nullptr, SDL_FLIP_NONE);
}

void Renderer::draw_fx_glow(Vec2 centre, float size, Tint3 tint, float alpha) {
    draw_fx("glow", centre, {.scale = both(size / 24.0f), .tint = tint, .alpha = alpha});
}

// ---------------------------------------------------------------- explosions

void Renderer::draw_blast_frames(const Explosion& x) {
    const std::string_view name = blast_sheet(x.size >= kLargeBlast, x.look);
    const auto sheet = std::ranges::find(blasts_, name, [](const Model& m) -> std::string_view { return m.sheet.name; });
    if (sheet == blasts_.end()) {
        return;
    }
    constexpr float kFill = 0.70f;  // how much of its frame the fire fills
    const float across = x.size * (x.size >= kLargeBlast ? 1.15f : 1.35f) / kFill;
    ModelLook look{.scale = across / static_cast<float>(sheet->sheet.frame_w) * sheet->sheet.scale};
    // Turned a little either way, but not so far that the light on the smoke comes from elsewhere.
    const float turn = static_cast<float>(x.look / 7U % 61U) - 30.0f;
    // The next picture fades in over this one, and then this one goes, as in draw_model_between.
    const int last = sheet->sheet.frames() - 1;
    const float at = std::clamp(x.progress(), 0.0f, 1.0f) * static_cast<float>(last);
    const int frame = std::min(static_cast<int>(at), last);
    const float t = at - static_cast<float>(frame);
    look.alpha = std::min(2.0f * (1.0f - t), 1.0f);
    draw_model_frame(*sheet, frame, x.pos, turn, look);
    if (frame < last && t > 0.0f) {
        look.alpha = std::min(2.0f * t, 1.0f);
        draw_model_frame(*sheet, frame + 1, x.pos, turn, look);
    }
}

void Renderer::draw_blasts(const World& world, bool on_boss) {
    const auto& boss = world.boss();
    // `r` reaches the edge of what is drawn, so that it changes sides only once it is clear of the boss.
    const auto here = [&](Vec2 pos, float r) { return (boss && on_hull(*boss, pos, r)) == on_boss; };
    for (const Smoke& s : world.effects().smoke()) {
        if (!here(s.pos, 12.0f)) {
            continue;
        }
        const float t = s.age / s.lifetime;
        const float shade = lerp(0.72f, 0.42f, t);
        draw_fx(kPuffs[s.look % kPuffs.size()], s.pos,
                {.scale = both(0.16f + 0.34f * std::sqrt(t)), .angle = static_cast<float>(s.look % 628U) * 0.01f,
                 .tint = {shade, shade * 0.97f, shade}, .alpha = 0.55f * (1.0f - t), .blend = SDL_BLENDMODE_BLEND});
    }
    for (const Explosion& x : world.explosions()) {
        if (!here(x.pos, x.size)) {
            continue;
        }
        const float t = std::clamp(x.progress(), 0.0f, 1.0f);
        if (x.kind == Blast::Wreck || x.kind == Blast::Fire || x.kind == Blast::Shell) {
            draw_fx_glow(x.pos, x.size * 2.6f, {1.0f, 0.42f, 0.12f}, 0.55f * fading(std::min(t * 1.7f, 1.0f)));
            draw_blast_frames(x);
        } else if (x.kind == Blast::Rock || x.kind == Blast::Casing) {
            // Dust: a few puffs that spread and thin out, brown for stone and grey for a casing.
            const Tint3 dust = x.kind == Blast::Casing ? Tint3{0.74f, 0.74f, 0.78f} : Tint3{0.68f, 0.58f, 0.50f};
            for (std::uint32_t i = 0; i < 5; ++i) {
                const float angle = static_cast<float>(x.look % 628U) * 0.01f + static_cast<float>(i) * 1.2566f;
                const float out = x.size * (0.08f + 0.26f * std::sqrt(t));
                const float shade = 0.75f + 0.08f * static_cast<float>(i % 3U);
                draw_fx(kPuffs[(x.look + i) % kPuffs.size()], x.pos + from_angle(angle, out),
                        {.scale = both(x.size / 32.0f * (0.45f + 0.5f * std::sqrt(t))), .angle = angle * 2.0f,
                         .tint = {dust.r * shade, dust.g * shade, dust.b * shade}, .alpha = 0.75f * (1.0f - t),
                         .blend = SDL_BLENDMODE_BLEND});
            }
        }
    }
    for (const Debris& d : world.effects().debris()) {
        const Model* model = here(d.pos, 24.0f) ? find_model(kDebrisModels[static_cast<std::size_t>(d.piece)]) : nullptr;
        if (model == nullptr) {
            continue;
        }
        const float left = 1.0f - d.age / d.lifetime;
        const float burning = std::clamp(1.0f - d.age / 0.45f, 0.0f, 1.0f);
        if (d.piece != Debris::Piece::Rock && d.piece != Debris::Piece::Shard) {
            draw_fx_glow(d.pos, 15.0f * d.size, {1.0f, 0.45f, 0.14f}, 0.7f * burning);
        }
        const ModelLook look{.scale = d.size, .alpha = std::min(left * 3.0f, 1.0f)};
        const int frames = model->sheet.frames();
        draw_model_frame(*model, static_cast<int>(wrap(d.turns, 1.0f) * static_cast<float>(frames)) % frames, d.pos, 0.0f, look);
    }
}

void Renderer::draw_blast_light(const World& world) {
    constexpr float kRing = 64.0f;  // units across the front of the picture of a ring
    for (const Explosion& x : world.explosions()) {
        const float t = std::clamp(x.progress(), 0.0f, 1.0f);
        const Tint3 tint = tint_of(spark_hue(x.kind));
        const float turn = static_cast<float>(x.look % 628U) * 0.01f;
        const auto ring = [&](float across, float alpha) {
            draw_fx("ring", x.pos, {.scale = both(across / kRing), .angle = turn, .tint = tint, .alpha = alpha});
        };
        // The flash: over in a tenth of a second.
        const float flash = std::clamp(1.0f - x.age / 0.11f, 0.0f, 1.0f);
        const auto star = [&](float across) {
            draw_fx_glow(x.pos, across * 1.5f, blend(tint, kHot, 0.5f), 0.9f * flash);
            draw_fx(x.look % 2U == 0U ? "star_0" : "star_1", x.pos,
                    {.scale = both(across / 40.0f * (1.3f - 0.3f * flash)), .angle = turn, .tint = kHot, .alpha = flash});
        };
        switch (x.kind) {
            case Blast::Wreck:
            case Blast::Fire:
                star(x.size * 1.7f);
                if (x.size >= 70.0f) {
                    const float r = std::min(t * 2.2f, 1.0f);
                    ring(x.size * (0.5f + 1.9f * std::sqrt(r)), 0.55f * fading(r));
                }
                break;
            case Blast::Shell:
                star(x.size * 2.0f);
                ring(x.size * (0.4f + 1.6f * std::sqrt(t)), 0.8f * fading(t));
                break;
            case Blast::Rock:
            case Blast::Casing:
                star(x.size * 0.9f);
                break;
            case Blast::Shield:
            case Blast::Plasma:
            case Blast::Refuel:
                draw_fx_glow(x.pos, x.size * 1.6f, tint, 0.6f * fading(t));
                ring(x.size * (0.5f + 0.9f * std::sqrt(t)), fading(t));
                ring(x.size * (0.2f + 0.8f * std::sqrt(t)), 0.6f * fading(t));
                break;
            case Blast::Bomb:
                draw_fx_glow(x.pos, x.size * 0.35f, kHot, fading(t));
                ring(x.size * t, 0.9f * (1.0f - t));
                ring(x.size * 0.72f * t, 0.5f * (1.0f - t));
                break;
        }
    }

    for (const Spark& s : world.sparks()) {
        // White hot, then its colour, then out; the faster it flies the longer it looks.
        const float t = s.age / s.lifetime;
        const float length = std::clamp(s.vel.length() / 260.0f, 0.12f, 1.0f);
        draw_fx("streak", s.pos, {.scale = {0.55f - 0.2f * t, 0.65f * length}, .angle = heading_of(s.vel),
                                  .tint = blend(kHot, tint_of(s.hue), std::min(t * 2.5f, 1.0f)), .alpha = 1.0f - t * t});
    }
    for (const ShotHit& h : world.effects().hits()) {
        const float t = h.age / ShotHit::kLifetime;
        const Tint3 tint = tint_of(spark_hue(h.kind));
        const float size = h.size * (h.kind == BulletKind::Missile ? 1.7f : h.kind == BulletKind::Flak ? 1.25f : 1.0f);
        draw_fx_glow(h.pos, 26.0f * size, tint, 0.8f * (1.0f - t));
        draw_fx(h.look % 2U == 0U ? "star_0" : "star_1", h.pos,
                {.scale = both(size * (0.38f + 0.22f * t)), .angle = static_cast<float>(h.look % 628U) * 0.01f,
                 .tint = blend(kWhite, tint, t), .alpha = 1.0f - t * t});
        if (h.kind == BulletKind::Flak || h.kind == BulletKind::Missile) {
            draw_fx("ring", h.pos, {.scale = both(size * (0.12f + 0.32f * t)), .tint = tint, .alpha = 0.8f * (1.0f - t)});
        }
    }
    const Player& p = world.player();
    for (const MuzzleFlash& f : world.effects().flashes()) {
        const float left = 1.0f - f.age / MuzzleFlash::kLifetime;
        const Tint3 tint = tint_of(spark_hue(f.kind));
        if (!f.on_ship) {
            draw_fx_glow(f.at, f.kind == BulletKind::EnemyOrbBig ? 38.0f : 26.0f, tint, 0.8f * left);
            draw_fx("star_1", f.at, {.scale = both(f.kind == BulletKind::EnemyOrbBig ? 0.6f : 0.42f), .tint = tint, .alpha = left});
            continue;
        }
        if (!p.alive()) {
            continue;
        }
        // Wide and short for flak, narrow for the rest. The picture's muzzle is 15 below its middle.
        const Vec2 size = f.kind == BulletKind::Flak ? Vec2{0.75f, 0.62f} : Vec2{0.42f, 0.55f};
        const float heading = p.facing() + f.heading;
        const Vec2 at = p.mount(f.at);
        draw_fx_glow(at, 17.0f, tint, 0.55f * left);
        draw_fx("flash", at + from_angle(heading, 15.0f * size.y - 4.0f),
                {.scale = size * (0.7f + 0.3f * left), .angle = heading, .tint = blend(tint, kWhite, 0.35f), .alpha = 0.9f * left});
    }
}

// ---------------------------------------------------------------- shots

void Renderer::draw_ribbon(Vec2 head, std::span<const Vec2> wake, float width, Tint3 tint, float alpha) {
    const AtlasRegion* region = fx_manifest_.find("beam_core");
    constexpr std::size_t kMost = std::tuple_size_v<decltype(Bullet::wake)> + 1;
    if (region == nullptr || wake.empty() || wake.size() >= kMost) {
        return;
    }
    // Two corners at each point, across the way it flew, and two triangles from each point to the next.
    std::array<SDL_Vertex, kMost * 2> corners{};
    std::array<int, (kMost - 1) * 6> order{};
    const auto sheet_w = static_cast<float>(fx_->w);
    const float v = (static_cast<float>(region->y) + static_cast<float>(region->h) * 0.5f) / static_cast<float>(fx_->h);
    const auto points = wake.size() + 1;
    const auto point = [&](std::size_t i) { return i == 0 ? head : wake[i - 1]; };
    for (std::size_t i = 0; i < points; ++i) {
        const Vec2 way = (point(i == 0 ? 0 : i - 1) - point(std::min(i + 1, points - 1))).normalized();
        const float left = 1.0f - static_cast<float>(i) / static_cast<float>(points - 1);
        const Vec2 across = Vec2{-way.y, way.x} * (width * (0.35f + 0.65f * left));
        const SDL_FColor color{tint.r, tint.g, tint.b, alpha * left};
        const Vec2 a = point(i) - across;
        const Vec2 b = point(i) + across;
        corners[i * 2] = {{a.x, a.y}, color, {static_cast<float>(region->x) / sheet_w, v}};
        corners[i * 2 + 1] = {{b.x, b.y}, color, {static_cast<float>(region->x + region->w) / sheet_w, v}};
    }
    for (std::size_t i = 0; i + 1 < points; ++i) {
        const int c = static_cast<int>(i * 2);
        std::ranges::copy(std::array{c, c + 1, c + 2, c + 1, c + 3, c + 2}, order.begin() + static_cast<std::ptrdiff_t>(i * 6));
    }
    SDL_SetTextureColorModFloat(fx_.get(), 1.0f, 1.0f, 1.0f);
    SDL_SetTextureAlphaModFloat(fx_.get(), 1.0f);
    SDL_SetTextureBlendMode(fx_.get(), SDL_BLENDMODE_ADD);
    SDL_RenderGeometry(sdl_, fx_.get(), corners.data(), static_cast<int>(points * 2), order.data(), static_cast<int>((points - 1) * 6));
}

void Renderer::draw_player_shots(const World& world) {
    // Under the shots, the ribbon behind those that steer: from each point it was at to the next.
    for (const Bullet& b : world.bullets()) {
        if (b.kind != BulletKind::Bolt) {
            continue;
        }
        draw_ribbon(b.pos, std::span(b.wake).first(static_cast<std::size_t>(b.wake_points)), 2.4f, {0.6f, 0.26f, 1.0f}, 0.75f);
    }
    for (const Bullet& b : world.bullets()) {
        const float heading = heading_of(b.vel);
        const float size = b.crit ? 1.25f : 1.0f;
        // Those of the squadron are teal and fainter, so the ship's own stay easy to follow.
        const bool ours = b.wing < 0;
        const Tint3 tint = ours ? Tint3{1.0f, 1.0f, 1.0f} : Tint3{0.3f, 1.0f, 0.85f};
        const float alpha = ours ? 1.0f : 0.75f;
        switch (b.kind) {
            case BulletKind::Laser:
                draw_fx("laser", b.pos, {.scale = {0.8f * size, 0.72f * size}, .angle = heading, .tint = tint, .alpha = alpha});
                break;
            case BulletKind::Flak:
                draw_fx("flak", b.pos, {.scale = both(0.85f * size), .angle = heading, .tint = tint, .alpha = alpha});
                break;
            case BulletKind::Bolt:
                draw_fx("bolt", b.pos, {.scale = both(0.85f * size), .angle = heading});
                break;
            case BulletKind::Missile: {
                const Vec2 ahead = b.vel.normalized();
                const float flicker = 0.85f + 0.15f * std::sin(b.age * 90.0f);
                draw_fx("streak", b.pos - ahead * 14.0f,
                        {.scale = {1.3f, 0.75f * flicker}, .angle = heading, .tint = {1.0f, 0.62f, 0.25f}});
                draw_fx_glow(b.pos - ahead * 9.0f, 17.0f * flicker, {1.0f, 0.5f, 0.18f}, 0.8f);
                draw_model("missile", b.pos, heading * 180.0f / kPi, {.scale = 0.85f});
                break;
            }
            case BulletKind::EnemyOrb:
            case BulletKind::EnemyOrbBig:
                break;
        }
    }
}

void Renderer::draw_enemy_shots(const World& world) {
    const auto solid = [&](std::string_view name, const Bullet& b, float scale, float angle) {
        draw_fx(name, b.pos, {.scale = both(scale), .angle = angle, .blend = SDL_BLENDMODE_BLEND});
    };
    // First all the light, so that none of it lies over a shot.
    for (const Bullet& b : world.bullets()) {
        if (b.kind == BulletKind::EnemyOrb) {
            draw_fx_glow(b.pos, 26.0f, {1.0f, 0.15f, 0.5f}, 0.5f);
        } else if (b.kind == BulletKind::EnemyOrbBig) {
            const bool shell = b.fuse > 0.0f;
            const Tint3 tint = shell ? Tint3{1.0f, 0.68f, 0.2f} : Tint3{1.0f, 0.25f, 0.08f};
            const float heading = heading_of(b.vel);
            draw_fx_glow(b.pos, 40.0f, tint, 0.5f);
            draw_fx("streak", b.pos - b.vel.normalized() * 13.0f, {.scale = {2.4f, 0.9f}, .angle = heading, .tint = tint, .alpha = 0.5f});
        }
    }
    for (const Bullet& b : world.bullets()) {
        if (b.kind == BulletKind::EnemyOrb) {
            solid("orb", b, 0.95f + 0.07f * std::sin(b.age * 16.0f), 0.0f);
        } else if (b.kind == BulletKind::EnemyOrbBig && b.fuse > 0.0f) {
            // A firework: it swells and flickers faster as it is about to burst.
            const float k = 1.0f - b.fuse / World::kShellFuse;
            const float flicker = 0.5f + 0.5f * std::sin(b.age * (20.0f + 30.0f * k));
            solid("shell", b, 0.85f + 0.3f * k, b.age * 5.0f);
            draw_fx("star_1", b.pos, {.scale = both(0.35f + 0.5f * k), .angle = b.age * 7.0f, .tint = kHot, .alpha = (0.3f + 0.7f * k) * flicker});
        } else if (b.kind == BulletKind::EnemyOrbBig) {
            solid("orb_big", b, 0.95f, b.age * 6.0f);
        }
    }
}

// ---------------------------------------------------------------- beams

void Renderer::draw_beam(Vec2 from, float heading, float length, const BeamLook& look) {
    const AtlasRegion* core = fx_manifest_.find("beam_core");
    const AtlasRegion* cap = fx_manifest_.find("beam_cap");
    const AtlasRegion* wisps = fx_manifest_.find("beam_wisps");
    if (core == nullptr || cap == nullptr || wisps == nullptr || length <= 0.0f ||
        look.alpha <= 0.0f || look.width < 0.25f) {  // too thin to see, and its plasma would repeat without end
        return;
    }
    SDL_SetTextureColorModFloat(fx_.get(), 1.0f, 1.0f, 1.0f);
    SDL_SetTextureAlphaModFloat(fx_.get(), 1.0f);
    SDL_SetTextureBlendMode(fx_.get(), SDL_BLENDMODE_ADD);
    const Vec2 ahead = from_angle(heading, 1.0f);
    const Vec2 aside{-ahead.y, ahead.x};
    const auto scale = static_cast<float>(fx_manifest_.scale);
    // The stretch of the beam from `a` to `b` along it, `width` across, with a picture's rows from `va` to
    // `vb` (0 is its top, 1 its bottom). Stretches that meet share their corners, so no seam shows.
    const auto stretch = [&](const AtlasRegion& r, float a, float b, float va, float vb, float width, Tint3 tint, float alpha) {
        const SDL_FColor color{tint.r, tint.g, tint.b, std::min(alpha * look.alpha, 1.0f)};
        const auto corner = [&](float along, float side, float v) {
            const Vec2 at = from + ahead * along + aside * (side * width * 0.5f);
            return SDL_Vertex{{at.x, at.y},
                              color,
                              {(static_cast<float>(r.x) + static_cast<float>(r.w) * (0.5f + 0.5f * side)) / static_cast<float>(fx_->w),
                               (static_cast<float>(r.y) + static_cast<float>(r.h) * v) / static_cast<float>(fx_->h)}};
        };
        const std::array corners{corner(a, -1.0f, va), corner(a, 1.0f, va), corner(b, -1.0f, vb), corner(b, 1.0f, vb)};
        constexpr std::array kOrder{0, 1, 2, 1, 3, 2};
        SDL_RenderGeometry(sdl_, fx_.get(), corners.data(), static_cast<int>(corners.size()), kOrder.data(), static_cast<int>(kOrder.size()));
    };
    const auto layer = [&](float width, Tint3 tint, float alpha) {
        const float zoom = width / 6.0f;  // the light in the picture is about 6 units across
        const float across = static_cast<float>(core->w) / scale * zoom;
        const float end = static_cast<float>(cap->h) / scale * zoom;
        stretch(*cap, -end, 0.0f, 1.0f, 0.0f, across, tint, alpha);
        stretch(*core, 0.0f, length, 1.0f, 0.0f, across, tint, alpha);
        stretch(*cap, length, length + end, 0.0f, 1.0f, across, tint, alpha);
    };
    layer(look.width * 3.2f, look.tint, 0.28f);
    layer(look.width * 1.35f, look.tint, 0.85f);
    // The plasma runs along it: the picture repeats, cut to fit at both ends. Its top is its far end.
    const float zoom = look.width / 11.0f;
    const float tile = static_cast<float>(wisps->h) / scale * zoom;
    const float across = static_cast<float>(wisps->w) / scale * zoom;
    for (float start = wrap(look.flow, tile) - tile; start < length; start += tile) {
        const float a = std::max(start, 0.0f);
        const float b = std::min(start + tile, length);
        if (b > a) {
            stretch(*wisps, a, b, 1.0f - (a - start) / tile, 1.0f - (b - start) / tile, across, blend(look.tint, kWhite, 0.45f), 1.0f);
        }
    }
    layer(look.width * 0.55f, kWhite, 1.0f);
}

void Renderer::draw_rail_lance(const World& world) {
    const World::Specials& sp = world.specials();
    if (sp.beam_timer <= 0.0f) {
        return;
    }
    const float fade = sp.beam_timer / World::kBeamSeconds;
    const float age = World::kBeamSeconds - sp.beam_timer;
    const Tint3 accent = hull_accent(Hull::Lance);
    const float wide = sp.beam_half_width / World::kBeamHalfWidth;
    const auto lane = [&](float side, float scale, float alpha) {
        const Vec2 from = sp.beam_from + rotated({side, -World::kBeamStart}, sp.beam_facing);
        const float length = distance_to_edge(from, from_angle(sp.beam_facing, 1.0f), World::field()) + 20.0f;
        draw_beam(from, sp.beam_facing, length,
                  {.tint = accent, .width = 19.0f * scale * std::sqrt(fade), .alpha = std::min(fade * 1.6f, 1.0f) * alpha, .flow = age * 900.0f});
        // Rings of light thrown off along it, seen nearly edge on.
        for (int i = 0; i < 5; ++i) {
            const float along = 40.0f + 150.0f * static_cast<float>(i) + 260.0f * age;
            if (along < length) {
                draw_fx("ring", from + from_angle(sp.beam_facing, along),
                        {.scale = Vec2{1.0f, 0.3f} * (scale * (0.45f + 1.6f * age)), .angle = sp.beam_facing, .tint = accent, .alpha = 0.7f * fade * alpha});
            }
        }
        draw_fx_glow(from, 90.0f * scale, accent, 0.9f * fade * alpha);
        draw_fx("star_0", from, {.scale = both(1.4f * scale * fade), .angle = age * 4.0f, .alpha = fade * alpha});
    };
    lane(0.0f, wide, 1.0f);
    if (sp.twin_beam) {
        lane(-World::kTwinBeamOffset, wide * 0.65f, 0.85f);
        lane(World::kTwinBeamOffset, wide * 0.65f, 0.85f);
    }
}

void Renderer::draw_lancer_beams(const World& world) {
    // A thin flickering line while a lancer aims, then the beam straight down.
    for (const Enemy& e : world.enemies()) {
        if (e.kind != EnemyKind::Lancer || e.lance == Enemy::Lance::Tracking) {
            continue;
        }
        const Vec2 muzzle{e.pos.x, e.pos.y + World::kLancerMuzzle};
        const float length = world.lancer_beam_end(e) - muzzle.y;
        if (length <= 0.0f) {
            continue;  // the dome is right under the muzzle
        }
        const float now = e.age;  // stands still while paused, like the shots
        if (e.lance == Enemy::Lance::Aiming) {
            const float k = 1.0f - e.fire_timer / World::kLancerAimSeconds;  // 0 to 1 as it charges
            const float flicker = std::fmod(now * 12.0f, 1.0f) < 0.5f ? 1.0f : 0.6f;
            draw_fx("beam_core", muzzle + Vec2{0.0f, length * 0.5f},
                    {.scale = {0.32f, length / 8.0f}, .tint = {1.0f, 0.35f, 0.3f}, .alpha = (0.35f + 0.45f * k) * flicker});
            draw_fx_glow(muzzle, 14.0f + 28.0f * k, kLancerRed, 0.9f);
            draw_fx("star_1", muzzle, {.scale = both(0.55f * k), .angle = now * 5.0f, .tint = kHot, .alpha = k});
        } else {
            const float fade = std::clamp(e.fire_timer / 0.1f, 0.0f, 1.0f);  // narrows over its last 0.1 s
            const float width = World::kLancerBeamHalfWidth * 2.0f * (0.4f + 0.6f * fade);
            draw_beam(muzzle, kPi, length, {.tint = kLancerRed, .width = width, .flow = now * 700.0f});
            draw_fx_glow(muzzle, 56.0f, kLancerRed, 0.9f);
            draw_fx("star_0", muzzle, {.scale = both(0.75f), .angle = now * 9.0f, .tint = kHot});
            if (muzzle.y + length < World::kHeight) {  // splashing on the dome
                const Vec2 end = muzzle + Vec2{0.0f, length};
                draw_fx_glow(end, 60.0f, {1.0f, 0.6f, 0.3f}, 1.0f);
                draw_fx("star_1", end, {.scale = both(0.9f), .angle = now * -11.0f, .tint = kHot});
            }
        }
    }
}

}  // namespace shooter
