#include "platform/renderer.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include "core/utf8_path.hpp"
#include "platform/render_util.hpp"

namespace shooter {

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

namespace {

/// Where a line on the radio goes while a boss is at its station: just below it.
constexpr float kUnderBoss = (Boss::kStationY + 88.0f) / Renderer::kUiScale;

/// The captain of the raiders, or nullptr while they have none here.
const Enemy* captain(const World& world) {
    const auto it = std::ranges::find_if(world.enemies(), [](const Enemy& e) { return e.kind == EnemyKind::Captain && !e.dead; });
    return it == world.enemies().end() ? nullptr : &*it;
}

/// Whether the mission in flight shows how its objective is going, under the counters.
bool has_objective_bar(const World& world) {
    const auto& mission = world.mission();
    if (!mission || (mission->spec->kind != MissionKind::Waves && mission->spec->kind != MissionKind::Boss)) {
        return mission.has_value();
    }
    // Those two show the count of their waves, and a bar only while an act asks for more.
    const ActTask& task = mission->task();
    return !world.boss() && (task.targets > 0 || mission->escorted() != nullptr || task.contest || task.lights > 0 || captain(world) != nullptr || mission->spec->overdrive.points > 0);
}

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
    for (auto [name, slot] : std::array<std::pair<std::string_view, TexturePtr*>, 4>{{
             {"atlas", &r.atlas_},
             {"backdrop", &r.backdrop_},
             {"stars_far", &r.stars_far_},
             {"stars_near", &r.stars_near_},
         }}) {
        if (auto ok = load(name, *slot); !ok) {
            return std::unexpected(ok.error());
        }
    }
    SDL_SetRenderDrawBlendMode(sdl, SDL_BLENDMODE_BLEND);  // HUD rects use alpha
    for (std::size_t k = 0; k < kPowerUps.size(); ++k) {
        for (int f = 0; f < kPowerUpFrames; ++f) {
            const AtlasRegion* region = r.manifest_.find(std::format("{}_{:02}", kPowerUps[k].sprite, f));
            r.pu_frames_[k][static_cast<std::size_t>(f)] =
                region == nullptr ? -1 : static_cast<int>(region - r.manifest_.regions.data());
        }
    }
    if (auto ok = r.load_models(asset_dir / "models"); !ok) {
        return std::unexpected(ok.error());
    }
    if (auto ok = r.load_effects(asset_dir / "effects"); !ok) {
        return std::unexpected(ok.error());
    }
    r.build_font();
    return r;
}

void Renderer::draw_sprite(std::string_view name, Vec2 centre, float scale, float angle_deg, float alpha,
                           SDL_BlendMode blend) {
    if (const AtlasRegion* region = manifest_.find(name); region != nullptr) {
        draw_region(*region, centre, scale, angle_deg, alpha, blend);
    }
}

namespace {

/// What the sheets of a player's ship are called: in flight, in the hangar and on the loadout screen.
constexpr std::string_view kFlightView = "player_";
constexpr std::string_view kHangarView = "show_";
constexpr std::string_view kLoadoutView = "top_";
/// And of the heights of a hull in the hangar.
constexpr std::string_view kRelief = "relief_";

/// A boss with the guns it has left: "_0" in its name stands for the one on the left shot off, "_1" for the
/// right one and "_01" for both.
std::string boss_model(BossKind kind, bool port, bool starboard) {
    const std::string_view name = kind == BossKind::Victory ? "victory" : "dreadnought";
    return std::format("boss_{}{}{}{}", name, port && starboard ? "" : "_", port ? "" : "0", starboard ? "" : "1");
}

bool is_ship(std::string_view model) {
    return model.starts_with(kFlightView) || model.starts_with(kHangarView) || model.starts_with(kLoadoutView);
}

}  // namespace

std::expected<void, std::string> Renderer::load_models(const std::filesystem::path& dir) {
    auto text = read_text(dir / "models.txt");
    if (!text) {
        return std::unexpected(text.error());
    }
    auto sheets = parse_model_sheets(*text);
    if (!sheets) {
        return std::unexpected(std::format("models.txt: {}", sheets.error()));
    }
    model_dir_ = dir;
    for (ModelSheet& sheet : *sheets) {
        Model model{.sheet = std::move(sheet), .texture = {}, .heights = {}};
        if (model.sheet.name.starts_with(kRelief)) {
            if (auto ok = load_relief(model); !ok) {
                return ok;
            }
        } else if (!is_ship(model.sheet.name)) {
            // What missions put on the field is part of the game's art like the atlas: it has to be there.
            auto texture = load_texture(sdl_, dir / std::format("{}.png", model.sheet.name));
            if (!texture) {
                return std::unexpected(texture.error());
            }
            model.texture = std::move(*texture);
        }
        models_.push_back(std::move(model));
    }
    std::vector<std::string> needed{"ring", "ring_amber", "ring_green", "ring_collar", "station_perch", "perch_gun", "perch_gun_wreck", "van", "hauler", "target", "target_face", "lap_light", "lap_stand_left", "lap_stand_right", "lane_post", "lane_barrier", "lane_poster",
                                    "lane_door_left", "lane_door_right", "lane_wreck_a", "lane_wreck_b", "lane_wreck_c", "asteroid_a", "asteroid_b", "comet",
                                    "supernova", "planet_gas", "planet_terran", "planet_ice", "planet_volcanic", "planet_moon", "missile", "sentry_blue", "depot_rack", "armour_patch", "recorder_box", "recorder_drum",
                                    "recorder_ball", "recorder_kane", "scrap_mine", "scow", "tow_bear", "chain_mine", "freighter_bear", "freighter_flour", "freighter_water", "freighter_flour_lame", "freighter_water_lame",
                                    "search_post", "search_patrol", "search_wall_left", "search_wall_right", "toll_bar_left", "toll_bar_right", "toll_gun", "toll_gun_wreck", "relay_body_fuses", "relay_body_ring", "relay_body_core", "relay_gun", "relay_gun_wreck", "relay_fuse",
                                    "relay_socket", "relay_plate", "relay_plate_inner", "relay_core", "relay_lid_left", "relay_lid_right", "relay_lock", "relay_lock_broken", "yard_hull", "yard_stand", "yard_ribs_left", "yard_ribs_right", "yard_wing_left", "yard_wing_right",
                                    "yard_wren", "yard_part_spar", "yard_part_rib", "yard_part_tank", "yard_part_flap", "yard_part_gun", "beacon", "runner", "mast", "mast_lamp_open", "mast_lamp_shut", "quarry", "sleeper", "watchlight", "seat_crate"};
    for (const std::string_view piece : kDebrisModels) {
        needed.emplace_back(piece);
    }
    for (const EnemySpec& e : kEnemySpecs) {
        needed.emplace_back(e.sprite);
    }
    for (const WingSpec& w : kWings) {
        needed.emplace_back(w.sprite);
    }
    for (const VariantSpec& v : kVariants) {
        needed.emplace_back(v.sprite);
    }
    for (const BossKind kind : {BossKind::Dreadnought, BossKind::Victory}) {
        for (const auto& [port, starboard] : {std::pair{true, true}, {false, true}, {true, false}, {false, false}}) {
            needed.push_back(boss_model(kind, port, starboard));
        }
    }
    for (const std::string& name : needed) {
        if (!has_model(name)) {
            return std::unexpected(std::format("models.txt: no '{}'", name));
        }
    }
    return {};
}

std::expected<void, std::string> Renderer::load_relief(Model& model) const {
    const ModelSheet& s = model.sheet;
    if (s.frame_w < 2 || s.frame_h < 2) {
        return std::unexpected(std::format("models.txt: '{}' is no grid of heights", s.name));
    }
    auto loaded = load_surface(model_dir_ / std::format("{}.png", s.name));
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    const SDL_Surface& grey = **loaded;
    if (grey.w / s.frame_w < s.columns || grey.h / s.frame_h < s.rows()) {
        return std::unexpected(std::format("{}.png is smaller than models.txt says", s.name));
    }
    // HEIGHT_STEP and HEIGHT_MIDDLE of tools/art/models/render.py.
    constexpr float kHeightStep = 0.25f;
    constexpr float kHeightMiddle = 128.0f;
    const auto* bytes = static_cast<const std::uint8_t*>(grey.pixels);
    model.heights.reserve(static_cast<std::size_t>(s.frames()) * static_cast<std::size_t>(s.frame_w) * static_cast<std::size_t>(s.frame_h));
    for (int frame = 0; frame < s.frames(); ++frame) {
        for (int y = 0; y < s.frame_h; ++y) {
            for (int x = 0; x < s.frame_w; ++x) {
                const int column = frame % s.columns * s.frame_w + x;
                const int row = frame / s.columns * s.frame_h + y;
                const std::uint8_t level = bytes[static_cast<std::ptrdiff_t>(row) * grey.pitch + static_cast<std::ptrdiff_t>(column) * 4];
                model.heights.push_back((static_cast<float>(level) - kHeightMiddle) * kHeightStep);
            }
        }
    }
    return {};
}

bool Renderer::has_model(std::string_view name) const {
    const auto it = std::ranges::find(models_, name, [](const Model& m) -> std::string_view { return m.sheet.name; });
    return it != models_.end() && !it->broken;
}

const Renderer::Model* Renderer::find_model(std::string_view name) {
    const auto it = std::ranges::find(models_, name, [](const Model& m) -> std::string_view { return m.sheet.name; });
    if (it == models_.end() || !it->heights.empty()) {
        return nullptr;
    }
    if (!it->texture && !it->broken) {
        if (auto texture = load_texture(sdl_, model_dir_ / std::format("{}.png", name)); texture) {
            it->texture = std::move(*texture);
        } else {
            it->broken = true;  // the flat sprite is drawn instead
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", texture.error().c_str());
        }
    }
    return it->texture ? &*it : nullptr;
}

const Renderer::Model* Renderer::find_relief(std::string_view name) const {
    const auto it = std::ranges::find(models_, name, [](const Model& m) -> std::string_view { return m.sheet.name; });
    return it != models_.end() && !it->heights.empty() ? &*it : nullptr;
}

void Renderer::manage_ships(const Game& game) {
    // The hangar's views of the ships are not needed in a world, which lasts until the player leaves its result.
    const bool in_world = game.has_world();
    if (in_world == ships_for_world_) {
        return;
    }
    ships_for_world_ = in_world;
    for (Model& m : models_) {
        if (is_ship(m.sheet.name) && m.sheet.name.starts_with(kFlightView) != in_world) {
            m.texture.reset();
        }
    }
}

void Renderer::draw_model_frame(const Model& model, int frame, Vec2 centre, float angle_deg, const ModelLook& look) {
    const ModelSheet& s = model.sheet;
    const SDL_FRect src{static_cast<float>(frame % s.columns * s.frame_w), static_cast<float>(frame / s.columns * s.frame_h),
                        static_cast<float>(s.frame_w), static_cast<float>(s.frame_h)};
    const float w = src.w / s.scale * look.scale;
    const float h = src.h / s.scale * look.scale;
    const SDL_FRect dst{centre.x - w * 0.5f, centre.y - h * 0.5f, w, h};
    SDL_Texture* texture = model.texture.get();  // no other drawing uses it, so nothing needs putting back
    SDL_SetTextureColorModFloat(texture, look.tint.r, look.tint.g, look.tint.b);
    SDL_SetTextureAlphaModFloat(texture, look.alpha);
    SDL_SetTextureBlendMode(texture, look.blend);
    SDL_RenderTextureRotated(sdl_, texture, &src, &dst, angle_deg, nullptr, SDL_FLIP_NONE);
}

void Renderer::draw_model_between(const Model& model, int first, int frames, float at, Vec2 centre, const ModelLook& look) {
    // The next frame fades in over this one, then this one fades out under it: one of them is always solid,
    // and nothing appears or goes all at once.
    const int frame = std::clamp(static_cast<int>(at), 0, frames - 1);
    // Added light has nothing to hide: there the two share the brightness.
    const float t = std::clamp(at - static_cast<float>(frame), 0.0f, 1.0f);
    const float solid = look.blend == SDL_BLENDMODE_ADD ? 1.0f : 2.0f;
    ModelLook faded = look;
    faded.alpha = look.alpha * std::min(solid * (1.0f - t), 1.0f);
    draw_model_frame(model, first + frame, centre, 0.0f, faded);
    if (t > 0.0f && frame + 1 < frames) {
        faded.alpha = look.alpha * std::min(solid * t, 1.0f);
        draw_model_frame(model, first + frame + 1, centre, 0.0f, faded);
    }
}

void Renderer::draw_model(std::string_view name, Vec2 centre, float turn_deg, const ModelLook& look) {
    if (const Model* model = find_model(name); model != nullptr) {
        const ModelSheet::Frame frame = model->sheet.frame(turn_deg, look.bank);
        draw_model_frame(*model, frame.index, centre, frame.turn_deg, look);
        return;
    }
    constexpr float kFlatBank = 8.0f;  // a flat sprite leans into its bank instead
    SDL_SetTextureColorModFloat(atlas_.get(), look.tint.r, look.tint.g, look.tint.b);
    draw_sprite(name, centre, look.scale, turn_deg + look.bank * kFlatBank, look.alpha, look.blend);
    SDL_SetTextureColorModFloat(atlas_.get(), 1.0f, 1.0f, 1.0f);
}

std::span<const Vec2> Renderer::engines(Hull hull) {
    static constexpr std::array kLance{Vec2{-7.6f, 25.5f}, Vec2{7.6f, 25.5f}};
    static constexpr std::array kAegis{Vec2{-20.2f, 26.0f}, Vec2{0.0f, 25.0f}, Vec2{20.2f, 26.0f}};
    static constexpr std::array kWisp{Vec2{-6.8f, 22.0f}, Vec2{6.8f, 22.0f}};
    switch (hull) {
        case Hull::Lance: return kLance;
        case Hull::Aegis: return kAegis;
        case Hull::Wisp: return kWisp;
    }
    return {};
}

void Renderer::draw_flames(Hull hull, const Outfit& outfit, Vec2 centre, float turn_deg, const ModelLook& look, float size,
                           std::string_view ship) {
    const std::string_view flame = trail_sprite(outfit.trail);
    constexpr float kRadians = std::numbers::pi_v<float> / 180.0f;
    const Model* model = find_model(ship.empty() ? paint_sprite(hull, outfit.paint) : ship);
    if (model == nullptr) {
        draw_sprite(flame, centre + rotated(Vec2{kFlameAxis * size, 26.0f} * look.scale, turn_deg * kRadians), size * look.scale, turn_deg, look.alpha,
                    SDL_BLENDMODE_ADD);
        return;
    }
    // On the engines of the frame that is drawn, which is only near the heading and bank asked for.
    constexpr float kMaxBank = 32.0f * kRadians;  // max_bank in render.py
    const ModelSheet::Frame frame = model->sheet.frame(turn_deg, look.bank);
    const float heading = model_heading(frame.heading_deg * kRadians, kModelTilt);
    for (const Vec2 engine : engines(hull)) {
        const Vec2 at = model_point(engine + Vec2{0.0f, 4.0f}, heading, frame.bank * kMaxBank, kModelTilt);
        const float scale = size * 0.85f * look.scale;
        draw_sprite(flame, centre + rotated(at, frame.turn_deg * kRadians) * look.scale + rotated({kFlameAxis * scale, 0.0f}, turn_deg * kRadians),
                    scale, turn_deg, look.alpha, SDL_BLENDMODE_ADD);
    }
}

void Renderer::draw_region(const AtlasRegion& region, Vec2 centre, float scale, float angle_deg, float alpha,
                           SDL_BlendMode blend) {
    const auto atlas_scale = static_cast<float>(manifest_.scale);
    const SDL_FRect src{static_cast<float>(region.x), static_cast<float>(region.y), static_cast<float>(region.w),
                        static_cast<float>(region.h)};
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
constexpr std::array<Glyph, 50> kGlyphs{{
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
    {'3', {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {':', {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
    {',', {0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08}},
    {'\'', {0x0C, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00}},
    {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
    {'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
    {'/', {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
    {'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
    {'%', {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}},
    {'?', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}},
    {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F}},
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

std::string_view special_blurb(Hull hull) {
    switch (hull) {
        case Hull::Lance: return "PIERCING BEAM. HOLD THEN RELEASE";
        case Hull::Aegis: return "A DOME THAT REFLECTS SHOTS";
        case Hull::Wisp: return "BLINK DASH. GRAZE SHOTS TO CHARGE";
    }
    return "";
}

std::string upper(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return out;
}

Uint8 to_byte(float v) { return static_cast<Uint8>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

SDL_Color to_color(Renderer::Tint3 t, Uint8 alpha) { return {to_byte(t.r), to_byte(t.g), to_byte(t.b), alpha}; }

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
            SDL_SetTextureAlphaMod(font_.get(), static_cast<Uint8>(160 * static_cast<int>(color.a) / 255));  // fades with the text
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
        const SDL_FRect r{kUiWidth - 14.0f - static_cast<float>(p.max_hp() - i) * (pip_w + 3.0f), 14.0f, pip_w,
                          8.0f};
        if (i < p.hp()) {
            SDL_SetRenderDrawColor(sdl_, 120, 220, 150, 230);
        } else {
            SDL_SetRenderDrawColor(sdl_, 60, 60, 70, 180);
        }
        SDL_RenderFillRect(sdl_, &r);
    }
    // Weapon level as small amber pips under the hull pips.
    const World::Loadout& lo = world.loadout();
    for (int i = 0; i < kMaxWeaponLevel; ++i) {
        const SDL_FRect r{kUiWidth - 14.0f - static_cast<float>(kMaxWeaponLevel - i) * 9.0f, 26.0f, 6.0f, 5.0f};
        if (i < lo.weapon_level) {
            SDL_SetRenderDrawColor(sdl_, 255, 190, 90, 230);
        } else {
            SDL_SetRenderDrawColor(sdl_, 60, 60, 70, 160);
        }
        SDL_RenderFillRect(sdl_, &r);
    }
    // Wave number, live run salvage, and pilot level/XP bar under the score.
    const auto& mission = world.mission();
    const bool counted = mission && !mission_repeats(*mission->spec);  // a script with an end in sight
    draw_text(counted   ? std::format("WAVE {}/{}", world.wave().number, mission->spec->waves.size())
              : mission ? std::format("ACT {}/{}", mission->act + 1, mission->spec->acts.size())
                        : std::format("WAVE {}", world.wave().number),
              {12.0f, 40.0f}, 2.0f, {200, 190, 175, 220});
    draw_text(std::format("SALVAGE {}", world.salvage()), {12.0f, 59.0f}, 1.6f, {255, 196, 128, 230});
    if (world.loot_enabled()) {
        const std::int64_t total_xp = world.base_xp() + world.xp();
        const int lv = pilot_level(total_xp);
        draw_text(std::format("LV {}", lv), {12.0f, 75.0f}, 1.4f, {165, 220, 255, 230});
        const float bar_x = 12.0f + (static_cast<float>(std::format("LV {}", lv).size()) * 6.0f + 1.0f) * 1.4f;
        const SDL_FRect xp_bg{bar_x, 78.0f, 64.0f, 5.0f};
        SDL_SetRenderDrawColor(sdl_, 24, 30, 44, 210);
        SDL_RenderFillRect(sdl_, &xp_bg);
        const SDL_FRect xp_fill{bar_x, 78.0f, 64.0f * level_progress(total_xp), 5.0f};
        SDL_SetRenderDrawColor(sdl_, 120, 220, 255, 235);
        SDL_RenderFillRect(sdl_, &xp_fill);
    }
    if (world.level_up_timer() > 0.0f) {
        const float fade = std::clamp(world.level_up_timer() / 0.5f, 0.0f, 1.0f);
        const Uint8 a = to_byte(fade);
        const std::string banner = std::format("LEVEL UP! LV {}", world.level_up_level());
        const float px = 2.2f;
        const float tw = (static_cast<float>(banner.size()) * 6.0f - 1.0f) * px;
        const float top_y = world.boss() || has_objective_bar(world) ? 120.0f : 96.0f;
        const SDL_FRect box{(kUiWidth - tw) * 0.5f - 14.0f, top_y, tw + 28.0f, 28.0f};
        SDL_SetRenderDrawColor(sdl_, 12, 22, 18, to_byte(0.82f * fade));
        SDL_RenderFillRect(sdl_, &box);
        SDL_SetRenderDrawColor(sdl_, 130, 245, 165, a);
        SDL_RenderRect(sdl_, &box);
        draw_text(banner, {(kUiWidth - tw) * 0.5f, top_y + 7.0f}, px, {150, 255, 180, a});
    }
    // Lives: small hull icons, in the hull's paint.
    const std::string_view ship = paint_sprite(p.hull(), world.outfit().paint);
    for (int i = 0; i < world.lives(); ++i) {
        draw_model(ship, {kUiWidth - 22.0f - static_cast<float>(i) * 24.0f, 46.0f}, 0.0f, {.scale = 0.32f});
    }

    // Special meter, bottom left, with the special's name above it.
    // In Hale's hour nothing shoots, and what counts is how warm the engine is.
    const Quiet* quiet = world.mission_won() ? nullptr : world.quiet();
    const Tint3 accent = quiet == nullptr ? hull_accent(p.hull()) : quiet->cold() ? Tint3{0.55f, 0.95f, 0.80f} : Tint3{1.0f, 0.62f, 0.28f};
    const float charge = quiet == nullptr ? lo.special_charge : quiet->heat;
    draw_text(quiet == nullptr ? upper(p.spec().special) : std::string(quiet->cold() ? "ENGINE OFF" : "ENGINE ON"), {12.0f, kUiHeight - 44.0f}, 1.5f, to_color(accent, 220));
    const SDL_FRect meter_bg{12.0f, kUiHeight - 30.0f, 140.0f, 9.0f};
    SDL_SetRenderDrawColor(sdl_, 30, 30, 40, 200);
    SDL_RenderFillRect(sdl_, &meter_bg);
    const float pulse = charge >= 1.0f ? 0.75f + 0.25f * std::sin(static_cast<float>(world.ticks()) * 0.2f) : 0.8f;
    const SDL_Color mc = to_color({accent.r * pulse, accent.g * pulse, accent.b * pulse}, 240);
    SDL_SetRenderDrawColor(sdl_, mc.r, mc.g, mc.b, mc.a);
    const SDL_FRect meter{12.0f, kUiHeight - 30.0f, 140.0f * charge, 9.0f};
    SDL_RenderFillRect(sdl_, &meter);

    // Timed power-ups: icon plus a shrinking bar, above the meter.
    float x = 12.0f;
    auto timed = [&](std::string_view icon, float left, float total) {
        if (left <= 0.0f) {
            return;
        }
        draw_sprite(icon, {x + 10.0f, kUiHeight - 68.0f}, 0.6f);
        SDL_SetRenderDrawColor(sdl_, 220, 220, 230, 200);
        const SDL_FRect bar{x, kUiHeight - 54.0f, 20.0f * left / total, 3.0f};
        SDL_RenderFillRect(sdl_, &bar);
        x += 28.0f;
    };
    timed("pu_rapid", lo.rapid_timer, World::kRapidSeconds);
    timed("pu_missile", lo.missile_timer, World::kMissileSeconds);

    // Smart bombs, bottom right.
    for (int i = 0; i < lo.bombs && quiet == nullptr; ++i) {
        draw_sprite("pu_bomb", {kUiWidth - 20.0f - static_cast<float>(i) * 22.0f, kUiHeight - 26.0f}, 0.6f);
    }
    draw_boss_bar(world);
    if (mission && !world.boss()) {
        draw_objective_bar(world);
    }
    if (mission && mission->outcome == MissionState::Outcome::Flying) {
        draw_overdrive_words(mission->overdrive);
    }
    if (!world.game_over()) {
        draw_banners(world);
    }
    // Parts just collected: the newest under the wave/boss/level-up block, each fading out.
    const auto& notices = world.found_notices();
    float top = (world.boss() || has_objective_bar(world) ? 120.0f : 94.0f) + (world.level_up_timer() > 0.0f ? 34.0f : 0.0f);
    if (mission && mission->radio != nullptr) {
        // While a boss is there it goes under him, not over him.
        const bool under = world.boss() && world.boss()->state != Boss::State::Entering;
        draw_radio(*mission, under ? kUnderBoss : top);
        top += under ? 0.0f : 56.0f;
    }
    float ny = top;
    for (auto it = notices.rbegin(); it != notices.rend() && ny < top + 76.0f; ++it) {
        const float fade_in = std::clamp(it->age / 0.15f, 0.0f, 1.0f);
        const float fade_out = std::clamp((World::FoundNotice::kSeconds - it->age) / 0.5f, 0.0f, 1.0f);
        const float a = std::min(fade_in, fade_out);
        const auto rgb = rarity_rgb(it->part.rarity);
        const std::string text = std::format("FOUND {}", it->part.name);
        constexpr float kPixel = 1.5f;
        const float w = std::min(static_cast<float>(text.size()) * 6.0f * kPixel + 34.0f, kUiWidth - 16.0f);
        const SDL_FRect box{(kUiWidth - w) * 0.5f, ny, w, 26.0f};
        SDL_SetRenderDrawColor(sdl_, 8, 10, 20, to_byte(0.8f * a));
        SDL_RenderFillRect(sdl_, &box);
        SDL_SetRenderDrawColor(sdl_, rgb[0], rgb[1], rgb[2], to_byte(0.75f * a));
        SDL_RenderRect(sdl_, &box);
        draw_sprite(part_icon(it->part), {box.x + 15.0f, box.y + 13.0f}, 22.0f / 40.0f, 0.0f, a);
        draw_text(text, {box.x + 30.0f, box.y + 8.0f}, kPixel, {rgb[0], rgb[1], rgb[2], to_byte(a)});
        ny += 30.0f;
    }
    if (mission && mission->outcome == MissionState::Outcome::Lost) {
        draw_text_centered("MISSION FAILED", kUiHeight * 0.42f, 5.0f, {255, 214, 160, 255});
        draw_text_centered(mission_loss_text(mission->loss), kUiHeight * 0.42f + 52.0f, 2.5f, {255, 170, 150, 230});
    } else if (world.game_over() && !world.mission_won()) {
        const float pixel = 6.0f;
        const std::string_view text = "GAME OVER";
        const float w = (static_cast<float>(text.size()) * 6.0f - 1.0f) * pixel;  // no gap after the last cell
        draw_text(text, {(kUiWidth - w) * 0.5f, kUiHeight * 0.42f}, pixel, {255, 214, 160, 255});
    }
}

void Renderer::draw_radio(const MissionState& m, float top) {
    const Speech& call = *m.radio;
    const float a = std::clamp(std::min(m.radio_age / 0.2f, (m.radio_seconds - m.radio_age) / 0.4f), 0.0f, 1.0f);
    constexpr float kPixel = 1.5f;
    constexpr float kFace = 38.0f;
    constexpr float kTextWidth = static_cast<float>(kRadioRow) * 6.0f * kPixel;
    const SDL_FRect box{(kUiWidth - kTextWidth - kFace - 22.0f) * 0.5f, top, kTextWidth + kFace + 22.0f, 50.0f};
    SDL_SetRenderDrawColor(sdl_, 8, 10, 20, to_byte(0.72f * a));
    SDL_RenderFillRect(sdl_, &box);
    SDL_SetRenderDrawColor(sdl_, 255, 196, 128, to_byte(0.5f * a));
    SDL_RenderRect(sdl_, &box);
    draw_sprite(speaker_face(call.who), {box.x + 4.0f + kFace * 0.5f, box.y + box.h * 0.5f}, 42.0f / 240.0f, 0.0f, a);
    const float x = box.x + kFace + 12.0f;
    draw_text(speaker_name(call.who), {x, box.y + 5.0f}, 1.3f, {255, 196, 128, to_byte(a)});
    draw_text_wrapped(call.text, {x, box.y + 18.0f}, kTextWidth + 1.0f, kPixel, {240, 228, 205, to_byte(a)}, 14.0f);
}

void Renderer::draw_objective_bar(const World& world) {
    const MissionState& m = *world.mission();
    constexpr float kBarW = 300.0f;
    constexpr float kBarX = (kUiWidth - kBarW) * 0.5f;
    constexpr float kBarY = 104.0f;
    constexpr SDL_Color kGood{120, 220, 150, 240};
    constexpr SDL_Color kWarn{255, 190, 90, 240};
    constexpr SDL_Color kBad{235, 80, 75, 240};
    const auto bar = [&](float x, float w, float fraction, SDL_Color color) {
        const SDL_FRect bg{x, kBarY, w, 8.0f};
        SDL_SetRenderDrawColor(sdl_, 24, 26, 36, 210);
        SDL_RenderFillRect(sdl_, &bg);
        const SDL_FRect fill{x, kBarY, w * std::clamp(fraction, 0.0f, 1.0f), 8.0f};
        SDL_SetRenderDrawColor(sdl_, color.r, color.g, color.b, color.a);
        SDL_RenderFillRect(sdl_, &fill);
    };
    const auto labels = [&](std::string_view left, std::string_view right, SDL_Color color) {
        draw_text(left, {kBarX, 90.0f}, 1.5f, {230, 215, 190, 230});
        const float w = (static_cast<float>(right.size()) * 6.0f - 1.0f) * 1.5f;
        draw_text(right, {kBarX + kBarW - w, 90.0f}, 1.5f, color);
    };
    switch (m.spec->kind) {
        case MissionKind::Waves:
        case MissionKind::Boss: {
            // The wave counter and the boss's own bar say the rest.
            const ActTask& task = m.task();
            if (task.targets > 0) {
                const bool done = !m.targets_wanted();
                labels("TARGETS", std::format("{}/{}", m.targets_hit, task.targets), done ? kGood : kWarn);
                bar(kBarX, kBarW, static_cast<float>(m.targets_hit) / static_cast<float>(task.targets), done ? kGood : kWarn);
            } else if (const Wingman* bear = m.escorted()) {
                const float left = static_cast<float>(bear->hull) / static_cast<float>(Wingman::kHull);
                const SDL_Color color = left > 0.5f ? kGood : (left > 0.25f ? kWarn : kBad);
                labels("BEAR", bear->shield_down ? "SHIELD DOWN. FLY CLOSE" : "SHIELD UP", bear->shield_down ? kBad : kGood);
                bar(kBarX, kBarW, left, color);
            } else if (task.contest) {
                const Wingman* tanaka = m.wingman(Wing::Tanaka);
                const int hers = tanaka != nullptr ? tanaka->kills : 0;
                const bool ahead = m.own_kills > hers;
                labels(std::format("YOU {}", m.own_kills), std::format("TANAKA {}", hers), ahead ? kGood : kWarn);
                const int all = std::max(m.own_kills + hers, 1);
                const float mine = kBarW * static_cast<float>(m.own_kills) / static_cast<float>(all);
                bar(kBarX, mine, 1.0f, ahead ? kGood : kWarn);
                bar(kBarX + mine, kBarW - mine, hers > 0 ? 1.0f : 0.0f, {190, 66, 66, 240});
                SDL_SetRenderDrawColor(sdl_, 255, 214, 100, 255);
                const SDL_FRect half{kBarX + kBarW * 0.5f - 1.0f, kBarY - 3.0f, 2.0f, 14.0f};
                SDL_RenderFillRect(sdl_, &half);
            } else if (task.lights > 0) {
                const bool done = m.lights_out >= task.lights;
                labels("SHOW LIGHTS OUT", std::format("{}/{}", m.lights_out, task.lights), done ? kGood : kWarn);
                const float w = (kBarW - 6.0f * static_cast<float>(task.lights - 1)) / static_cast<float>(task.lights);
                for (int i = 0; i < task.lights; ++i) {
                    bar(kBarX + (w + 6.0f) * static_cast<float>(i), w, i < m.lights_out ? 1.0f : 0.0f, kGood);
                }
            } else if (const OverdrivePlan& plan = m.spec->overdrive; plan.points > 0) {
                const Overdrive& a = m.overdrive;
                const bool hot = a.burn > 0.0f;
                const bool enough = a.surges >= plan.surges;
                labels(hot ? "OVERDRIVE" : a.jolted > 0.0f ? "HIT!" : "GUN CHARGE",
                       // From the middle there is no bonus to be had.
                       m.retried ? std::format("FULL {} TIMES", a.surges) : std::format("FULL {}/{}", a.surges, plan.surges),
                       enough && !m.retried ? kGood : kWarn);
                bar(kBarX, kBarW, a.level, hot ? SDL_Color{255, 224, 120, 255} : a.jolted > 0.0f ? kBad : kWarn);
            } else if (const Enemy* e = captain(world)) {
                labels("RAIDER CAPTAIN", "", kBad);
                bar(kBarX, kBarW, e->hp_fraction(), {255, 200, 64, 255});
            }
            break;
        }
        case MissionKind::Defend: {
            if (const WeldPlan* plan = m.weld_plan()) {
                const Welder& w = m.yard.wren;
                const bool waiting = !m.yard.supplied(*plan) && m.outcome == MissionState::Outcome::Flying;
                const std::string_view job = waiting ? "BRING A PART" : plan->first >= 2 * Frame::kWing ? "LAST WELD" : plan->first > 0 ? "RIGHT WING" : "LEFT WING";
                const bool counts = !m.bonus_missed && !m.retried;
                labels(job, counts ? std::format("SUIT {}/{}  STOPS {}/{}", w.suit, Welder::kSuit, w.stops, MissionBonus::kStops)
                                   : std::format("SUIT {}/{}", w.suit, Welder::kSuit),
                       w.suit > Welder::kSuit / 2 ? kGood : (w.suit > Welder::kLow ? kWarn : kBad));
                bar(kBarX, kBarW, m.outcome == MissionState::Outcome::Won ? 1.0f : m.yard.progress(*plan), waiting ? kWarn : SDL_Color{120, 215, 255, 255});
                SDL_SetRenderDrawColor(sdl_, 8, 8, 14, 255);
                for (int i = 1; i < plan->seams; ++i) {
                    const SDL_FRect gap{kBarX + kBarW * static_cast<float>(i) / static_cast<float>(plan->seams) - 1.0f, kBarY - 1.0f, 2.0f, 10.0f};
                    SDL_RenderFillRect(sdl_, &gap);
                }
                break;
            }
            const float left = static_cast<float>(m.station.hp) / static_cast<float>(std::max(m.station.max_hp, 1));
            const SDL_Color color = left > 0.5f ? kGood : (left > 0.25f ? kWarn : kBad);
            labels("THE PERCH", std::format("{}/{}", m.station.hp, m.station.max_hp), color);
            bar(kBarX, kBarW, left, color);
            if (!m.spec->bonus.text.empty() && !m.bonus_missed && !m.retried) {
                // How far it may fall with the bonus still to be had.
                SDL_SetRenderDrawColor(sdl_, 255, 214, 100, 255);
                const SDL_FRect mark{kBarX + kBarW * MissionBonus::kStationLeft - 1.0f, kBarY - 3.0f, 2.0f, 14.0f};
                SDL_RenderFillRect(sdl_, &mark);
            }
            break;
        }
        case MissionKind::Catch: {
            if (m.roll_plan() != nullptr) {
                draw_roll_call(m);
                break;
            }
            // How many can still be missed, since running short ends the mission at once.
            const int spare = std::max(m.caught + m.parcels_left() - m.spec->parcels_needed, 0);
            const bool enough = m.caught >= m.spec->parcels_needed;
            const bool order_lost = m.loss == MissionState::Loss::OrderLost;
            const SDL_Color color = order_lost ? kBad : enough ? kGood : (spare > 10 ? kWarn : kBad);
            const std::string_view then = order_lost ? "ORDER LOST" : !m.order_pending() ? "DELIVERED" : (m.hauler ? "NOW THE HAULER" : "BIG ORDER TO COME");
            labels(std::format("PARCELS {}/{}", m.caught, m.spec->parcels_needed),
                   enough ? std::string(then) : std::format("{} TO SPARE", spare), color);
            bar(kBarX, kBarW, static_cast<float>(m.caught) / static_cast<float>(std::max(m.spec->parcels_needed, 1)), color);
            break;
        }
        case MissionKind::Hold: {
            if (m.rings.empty()) {
                break;
            }
            const auto here = [](const HoldRing& ring) { return ring.leaving <= 0.0f; };
            const auto count = std::ranges::count_if(m.rings, here);
            const bool robbed = std::ranges::any_of(m.rings, &HoldRing::hosed);
            labels(robbed ? "FUEL IS BEING STOLEN" : "RINGS", std::format("{}/{}", std::ranges::count_if(m.rings, [&](const HoldRing& ring) {
                       return here(ring) && ring.full;
                   }), count), robbed ? kBad : kGood);
            const float w = (kBarW - 8.0f * static_cast<float>(count - 1)) / static_cast<float>(std::max<std::ptrdiff_t>(count, 1));
            float x = kBarX;
            for (const HoldRing& ring : m.rings) {
                if (!here(ring)) {
                    continue;
                }
                bar(x, w, ring.held / ring.need,
                    ring.hosed ? kBad : (ring.full ? kGood : (ring.occupied ? kWarn : SDL_Color{150, 140, 120, 230})));
                x += w + 8.0f;
            }
            break;
        }
        case MissionKind::Escort: {
            const Convoy& c = m.convoy;
            const bool boarded = std::ranges::any_of(world.enemies(), [](const Enemy& e) { return e.cutting; });
            std::string state = "MOVING";
            SDL_Color colour = kGood;
            if (m.outcome == MissionState::Outcome::Won) {
                state = "THROUGH";
            } else if (boarded) {
                state = "RAIDER ALONGSIDE";
                colour = kBad;
            } else if (c.held || (c.alone > 0.0f && c.at_gate(world.player().position()))) {
                state = "STOPPED: GATE SHUT";  // and whoever is up there at its guns needn't be told off
                colour = kWarn;
            } else if (c.stall > 0.0f) {
                state = std::format("ENGINE OUT: {}", static_cast<int>(std::ceil(c.stall)));
                colour = kWarn;
            } else if (c.alone > 0.0f) {
                state = "STOPPED: TOO FAR AWAY";
                colour = kBad;
            }
            labels(c.gate && c.gate->shut() ? std::format("GATE {}/{}", c.gates, m.convoy_plan()->gates) : std::string("THE WAY"), state, colour);
            bar(kBarX, kBarW, m.outcome == MissionState::Outcome::Won ? 1.0f : std::min(c.moved / m.convoy_plan()->seconds, 1.0f), {120, 215, 255, 255});
            break;
        }
        case MissionKind::Quiet: {
            const Quiet& q = m.quiet;
            const QuietPlan& plan = *m.quiet_plan();
            const float done = std::min(q.run / plan.seconds, 1.0f);
            const int clock = plan.from + static_cast<int>(done * static_cast<float>(plan.to - plan.from));
            std::string state = q.seen > 0 ? std::format("SEEN {}/{}", q.seen, Quiet::kTimes) : "NOT SEEN";
            SDL_Color colour = q.seen > 0 ? kWarn : kGood;
            if (q.stopped > 0.0f) {
                state = "";
            } else if (q.alarm > 0.0f) {
                colour = kBad;
            } else if (q.behind > 0.5f) {
                state = std::format("LOSING HIM: {}", static_cast<int>(std::ceil(Quiet::kBehindSeconds - q.behind)));
                colour = kBad;
            }
            labels(std::format("{:02}:{:02}", 20 + clock / 60, clock % 60), state, colour);
            bar(kBarX, kBarW, done, {150, 200, 255, 255});
            break;
        }
        case MissionKind::Crack: {
            const Relay& r = m.relay;
            std::string state;
            float done = 0.0f;
            switch (m.relay_plan()->stage) {
                case RelayStage::Fuses: {
                    const auto gone = std::ranges::count_if(r.guns, &RelayGun::gone);
                    state = std::format("GUNS {}/{}", gone, Relay::kGuns);
                    done = static_cast<float>(gone) / static_cast<float>(Relay::kGuns);
                    break;
                }
                case RelayStage::Ring:
                case RelayStage::Core: {
                    const bool ring = m.relay_plan()->stage == RelayStage::Ring;
                    done = r.phase >= Relay::kPhases ? 1.0f : (static_cast<float>(r.phase) + 1.0f - std::min(r.core_hp / r.core_full, 1.0f)) / static_cast<float>(Relay::kPhases);
                    state = ring             ? std::string("CORE")
                            : r.dark > 0.0f ? std::string("NO SIGNAL")
                            : r.open > 0.0f ? std::format("CORE OPEN: {}", static_cast<int>(std::ceil(r.open)))
                                            : std::format("LOCKS {}/3", std::ranges::count_if(r.locks, &RelayLock::broken));
                    break;
                }
            }
            if (m.outcome == MissionState::Outcome::Won) {
                done = 1.0f;
            }
            labels(state, std::format("LOAD {}%", static_cast<int>(r.load * 100.0f)), r.load > 0.6f ? kBad : (r.load > 0.25f ? kWarn : kGood));
            bar(kBarX, kBarW, done, {120, 215, 255, 255});
            if (m.relay_plan()->stage != RelayStage::Fuses) {
                SDL_SetRenderDrawColor(sdl_, 8, 8, 14, 255);
                for (int i = 1; i < Relay::kPhases; ++i) {
                    const SDL_FRect gap{kBarX + kBarW * static_cast<float>(i) / static_cast<float>(Relay::kPhases) - 1.0f, kBarY - 1.0f, 2.0f, 10.0f};
                    SDL_RenderFillRect(sdl_, &gap);
                }
            }
            break;
        }
        case MissionKind::Tow: {
            const Tow& t = m.tow;
            const bool counts = !m.bonus_missed && !m.retried;
            const std::string state = t.adrift ? std::format("BEAR ADRIFT: {}", static_cast<int>(std::ceil(std::max(Tow::kReach - t.away, 0.0f))))
                                      : t.cut > 0.0f ? std::string("CUTTERS ON THE LINE")
                                      : !t.hooked ? std::string("HOOK BEAR ON")
                                      : counts ? std::string("LINE NOT CUT YET") : std::string("BEAR ON THE LINE");
            const std::string shape = t.shield_down ? std::format("HULL {}/{}", t.hits, Tow::kHits)
                                                    : std::format("SHIELD {}/{}", static_cast<int>(std::ceil(t.shield)), static_cast<int>(Tow::kCharge));
            const bool danger = t.adrift || t.cut > 0.0f || t.shield_down;
            const SDL_Color color = danger ? kBad : (!t.hooked || t.shield < 0.5f * Tow::kCharge ? kWarn : kGood);
            labels(state, shape, color);
            const TowPlan* plan = m.tow_plan();
            const float way = m.outcome == MissionState::Outcome::Won || plan == nullptr ? 1.0f : std::min(t.hauled / plan->seconds, 1.0f);
            bar(kBarX, kBarW, way, t.hooked ? SDL_Color{150, 170, 200, 230} : kWarn);
            break;
        }
        case MissionKind::Race: {
            if (m.chase_plan() != nullptr) {
                draw_signal(m, kBarX, kBarX + kBarW);
                bar(kBarX, kBarW, m.lane_done(), {150, 170, 200, 230});
                break;
            }
            const int seconds = static_cast<int>(std::ceil(m.clock));
            const SDL_Color color = m.clock > 30.0f ? kGood : (m.clock > 12.0f ? kWarn : kBad);
            const bool stuck = m.lane.stuck > 0.0f && m.outcome == MissionState::Outcome::Flying;
            const std::string time = stuck ? std::string("THE DOORS STICK!") : std::format("{}:{:02}", seconds / 60, seconds % 60);
            // The time is what counts, so it is the largest thing up here.
            const float kPixel = stuck ? 2.3f : 2.8f;
            const float w = (static_cast<float>(time.size()) * 6.0f - 1.0f) * kPixel;
            // What comes down the lane passes behind all this.
            SDL_SetRenderDrawColor(sdl_, 8, 8, 16, 165);
            // The top of it is only as wide as the time, or as the scores of a heat, to keep off the experience bar at the left.
            constexpr float kTop = 74.0f;
            constexpr float kStep = 86.0f;
            constexpr float kAside = 36.0f;  // where the scores begin
            const float top = m.heat() != nullptr ? kBarW - 2.0f * kAside : w + 16.0f;
            const std::array<SDL_FRect, 2> back{SDL_FRect{(kUiWidth - top) * 0.5f, kTop, top, kStep - kTop},
                                                SDL_FRect{kBarX - 8.0f, kStep, kBarW + 16.0f, kBarY + 14.0f - kStep}};
            SDL_RenderFillRects(sdl_, back.data(), static_cast<int>(back.size()));
            if (m.heat() != nullptr) {
                draw_race_score(m, kBarX, kBarX + kBarW);
            }
            draw_text(time, {(kUiWidth - w) * 0.5f, 78.0f}, kPixel, color);
            // How far there is to go, and where Tanaka is while she can still be beaten.
            const float done = m.lane_done();
            bar(kBarX, kBarW, done, {150, 170, 200, 230});
            if (!m.retried && m.heat() == nullptr) {
                const bool ahead = m.ahead();
                if (!stuck) {
                    draw_text(ahead ? "AHEAD OF TANAKA" : "TANAKA LEADS", {kBarX, 90.0f}, 1.1f, ahead ? kGood : kWarn);
                }
                SDL_SetRenderDrawColor(sdl_, 255, 214, 100, 255);
                const SDL_FRect mark{kBarX + kBarW * m.rival_done() - 1.5f, kBarY - 3.0f, 3.0f, 14.0f};
                SDL_RenderFillRect(sdl_, &mark);
            }
            if (!stuck && m.heat() == nullptr) {
                const std::string speed = std::format("SPEED {}%", static_cast<int>(std::lround(m.lane.pace() * 100.0f)));
                draw_text(speed, {kBarX + kBarW - (static_cast<float>(speed.size()) * 6.0f - 1.0f) * 1.1f, 90.0f}, 1.1f, {200, 210, 225, 230});
            }
            SDL_SetRenderDrawColor(sdl_, 255, 255, 255, 255);
            const SDL_FRect here{kBarX + kBarW * done - 1.5f, kBarY - 1.0f, 3.0f, 10.0f};
            SDL_RenderFillRect(sdl_, &here);
            break;
        }
    }
}

void Renderer::draw_boss_bar(const World& world) {
    const auto& boss = world.boss();
    if (!boss) {
        return;
    }
    // Fills in as the boss arrives, then shows what's left, with notches at the phase changes.
    const float arrive = boss->state == Boss::State::Entering
                             ? std::clamp((boss->pos.y - Boss::kEntryY) / (Boss::kStationY - Boss::kEntryY), 0.0f, 1.0f)
                             : 1.0f;
    constexpr float kBarW = 300.0f;
    constexpr float kBarX = (kUiWidth - kBarW) * 0.5f;
    const SDL_FRect bg{kBarX, 104.0f, kBarW, 8.0f};
    SDL_SetRenderDrawColor(sdl_, 30, 20, 30, 210);
    SDL_RenderFillRect(sdl_, &bg);
    const SDL_Color bar = boss->vulnerable() ? SDL_Color{230, 70, 80, 240} : SDL_Color{150, 110, 120, 240};
    SDL_SetRenderDrawColor(sdl_, bar.r, bar.g, bar.b, bar.a);
    const SDL_FRect fill{kBarX, 104.0f, kBarW * boss->hp_fraction() * arrive, 8.0f};
    SDL_RenderFillRect(sdl_, &fill);
    SDL_SetRenderDrawColor(sdl_, 10, 8, 12, 255);
    for (const float f : {1.0f / 3.0f, 2.0f / 3.0f}) {
        const SDL_FRect notch{kBarX + kBarW * f - 1.0f, 104.0f, 2.0f, 8.0f};
        SDL_RenderFillRect(sdl_, &notch);
    }
    draw_text(boss->spec().name, {kBarX, 92.0f}, 1.5f,
              {230, 160, 150, 230});
    if (boss->guns_working() > 0 && boss->state != Boss::State::Entering) {
        // Only the guns can be hurt, so say so.
        constexpr std::string_view kHint = "SHOOT THE GUNS OFF";
        draw_text(kHint, {kBarX + kBarW - static_cast<float>(kHint.size()) * 9.0f + 1.5f, 92.0f}, 1.5f,
                  {255, 214, 160, 230});
    }
}

void Renderer::draw_ring(Vec2 c, float r, float width, SDL_FColor color) {
    constexpr int kSides = 40;
    const auto at = [&](int i) {
        return c + from_angle(2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / kSides, r);
    };
    for (int i = 0; i < kSides; ++i) {
        thick_line(at(i), at(i + 1), width, color);
    }
}

void Renderer::draw_arc(Vec2 c, float r, float width, float part, SDL_FColor color) {
    constexpr int kSides = 40;
    const float whole = std::clamp(part, 0.0f, 1.0f) * static_cast<float>(kSides);
    const auto at = [&](float i) {
        return c + from_angle(2.0f * std::numbers::pi_v<float> * i / static_cast<float>(kSides), r);  // from the top, clockwise
    };
    for (float i = 0.0f; i < whole; i += 1.0f) {
        thick_line(at(i), at(std::min(i + 1.0f, whole)), width, color);
    }
}

void Renderer::draw_boss_marks(const Boss& boss, float time_seconds) {
    constexpr SDL_FColor kGold{1.0f, 0.82f, 0.4f, 1.0f};
    constexpr SDL_FColor kRed{1.0f, 0.3f, 0.2f, 1.0f};
    const auto faded = [](SDL_FColor c, float a) { return SDL_FColor{c.r, c.g, c.b, a}; };
    const auto fill = [&](const SDL_FRect& r, SDL_FColor c) {
        SDL_SetRenderDrawColorFloat(sdl_, c.r, c.g, c.b, c.a);
        SDL_RenderFillRect(sdl_, &r);
    };
    if (boss.doing(BossMove::Lap)) {
        // The band its hull will sweep, and lamps running the way it is going to go.
        const float fade = boss.leg == 0 ? std::clamp(boss.step_time / 0.3f, 0.0f, 1.0f) : 0.5f;
        constexpr float kHalf = Boss::kHalfWidth;
        constexpr float kLeft = Boss::kLapMargin - kHalf;
        constexpr float kTop = Boss::kStationY - 72.0f;
        constexpr float kWide = World::kWidth - 2.0f * kLeft;
        constexpr float kTall = Boss::kLapBottom + 72.0f - kTop;
        const SDL_FColor band = faded(kGold, 0.09f * fade);
        fill({kLeft, kTop, kWide, 144.0f}, band);
        fill({kLeft, kTop + kTall - 144.0f, kWide, 144.0f}, band);
        fill({kLeft, kTop + 144.0f, 2.0f * kHalf, kTall - 288.0f}, band);
        fill({kLeft + kWide - 2.0f * kHalf, kTop + 144.0f, 2.0f * kHalf, kTall - 288.0f}, band);
        Vec2 from = boss.lap_point(Boss::kLapPoints);
        int lamp = 0;
        for (int leg = 1; leg <= Boss::kLapPoints; ++leg) {
            const Vec2 to = boss.lap_point(leg);
            const float length = (to - from).length();
            const Vec2 way = (to - from).normalized();
            for (float d = 0.0f; d < length; d += 36.0f, ++lamp) {
                if (leg < boss.leg) {
                    continue;  // already flown
                }
                const float run = wrap(static_cast<float>(lamp) * 0.125f - time_seconds * 1.6f, 1.0f);
                draw_tinted("fx_glow", from + way * d, 0.55f + 0.75f * run, {1.0f, 0.8f, 0.35f},
                            (0.25f + 0.75f * run) * fade);
            }
            from = to;
        }
    }
    if (boss.dive_warning()) {
        const bool still = boss.step_time >= Boss::kDiveTrackSeconds;
        const SDL_FColor c = still ? kRed : kGold;
        const float blink = still && std::fmod(boss.step_time, 0.16f) > 0.08f ? 0.6f : 1.0f;
        const float left = boss.dive_x - Boss::kHalfWidth;
        const float right = boss.dive_x + Boss::kHalfWidth;
        const float top = Boss::kStationY;
        fill({left, top, right - left, World::kHeight - top}, faded(c, (still ? 0.2f : 0.1f) * blink));
        for (const float x : {left, right}) {
            thick_line({x, top}, {x, World::kHeight}, 2.5f, faded(c, 0.8f * blink));
        }
        // Arrows running down it.
        for (float y = top + 90.0f + wrap(time_seconds * 260.0f, 130.0f); y < World::kHeight; y += 130.0f) {
            thick_line({boss.dive_x - 34.0f, y - 22.0f}, {boss.dive_x, y}, 6.0f, faded(c, 0.6f * blink));
            thick_line({boss.dive_x + 34.0f, y - 22.0f}, {boss.dive_x, y}, 6.0f, faded(c, 0.6f * blink));
        }
    }
    for (const Spotlight& s : boss.spotlights) {
        if (!s.lit()) {
            continue;
        }
        const float fade = std::clamp(s.age / 0.2f, 0.0f, 1.0f);
        const SDL_FColor c = s.locked() ? kRed : kGold;
        // The beam, from under the ship to both sides of the pool of light.
        const Vec2 lamp = boss.pos + Vec2{0.0f, 40.0f};
        const Vec2 along = (s.pos - lamp).normalized();
        const Vec2 across = Vec2{-along.y, along.x} * (Spotlight::kRadius * 0.94f);
        if ((s.pos - lamp).length() > Spotlight::kRadius) {
            const SDL_FColor at_lamp = faded(c, 0.34f * fade);
            const SDL_FColor at_pool = faded(c, 0.05f * fade);
            const std::array<SDL_Vertex, 3> cone{{{{lamp.x, lamp.y}, at_lamp, {}},
                                                  {{s.pos.x + across.x, s.pos.y + across.y}, at_pool, {}},
                                                  {{s.pos.x - across.x, s.pos.y - across.y}, at_pool, {}}}};
            SDL_RenderGeometry(sdl_, nullptr, cone.data(), static_cast<int>(cone.size()), nullptr, 0);
        }
        fill_circle(s.pos, Spotlight::kRadius, faded(c, (s.locked() ? 0.26f : 0.16f) * fade));
        draw_ring(s.pos, Spotlight::kRadius, 3.0f, faded(c, 0.9f * fade));
        if (s.locked()) {
            // A second ring closes in on the middle: the volley lands as it gets there.
            const float k = (Spotlight::kStrikeSeconds - s.age) / (Spotlight::kStrikeSeconds - Spotlight::kFollowSeconds);
            draw_ring(s.pos, Spotlight::kRadius * std::clamp(k, 0.02f, 1.0f), 2.5f, {1.0f, 0.9f, 0.8f, 0.95f});
        }
    }
}

void Renderer::draw_boss_hull(const Boss& boss, Vec2 at, const ModelLook& look) {
    // Its sheets have one heading, nose down the screen, at every bank; load_models() made sure of them.
    const Model& model = *find_model(boss_model(boss.kind, boss.gun_working(0), boss.gun_working(1)));
    const int banks = model.sheet.banks;
    // Moving to the right of the screen it leans that way, which is its own left.
    const float level = (1.0f - std::clamp(boss.lean, -1.0f, 1.0f)) * 0.5f * static_cast<float>(banks - 1);
    draw_model_between(model, 0, banks, level, at, look);
}

void Renderer::draw_boss_guns(const Boss& boss, Vec2 at, float alpha, float time_seconds) {
    for (int i = 0; i < Boss::kGuns; ++i) {
        const auto& box = Boss::kGunBoxes[static_cast<std::size_t>(i)];
        // As the hull leans, the gun on the side it leans to drops a little and the other one rises.
        constexpr float kMaxBank = 14.0f * std::numbers::pi_v<float> / 180.0f;  // max_bank in render.py
        const Vec2 gun = at + box.offset + Vec2{0.0f, box.offset.x * std::sin(boss.lean * kMaxBank) * std::sin(kModelTilt)};
        if (!boss.gun_working(i)) {
            // Shot off: a fire in what is left of it, and smoke trailing up from it.
            const Vec2 stump = gun - Vec2{0.0f, 13.0f};  // the barrel is gone
            for (int puff = 0; puff < 4; ++puff) {
                const float k = wrap(time_seconds * 0.7f + static_cast<float>(puff) * 0.25f + static_cast<float>(i) * 0.4f, 1.0f);
                const float sway = std::sin(time_seconds * 2.0f + static_cast<float>(puff) * 1.7f) * 7.0f * k;
                fill_circle(stump + Vec2{sway, -58.0f * k}, 7.0f + 13.0f * k, {0.13f, 0.12f, 0.14f, 0.5f * (1.0f - k) * alpha});
            }
            const float flicker = 0.7f + 0.3f * std::sin(time_seconds * 23.0f + static_cast<float>(i) * 2.0f);
            draw_tinted("fx_glow", stump, 1.3f * flicker, {1.0f, 0.42f, 0.12f}, 0.85f * alpha);
            continue;
        }
        if (boss.gun_flash[static_cast<std::size_t>(i)] > 0.0f) {
            draw_tinted("fx_glow", gun, 2.4f, {1.0f, 0.9f, 0.75f}, 0.8f);
        }
        if (!boss.vulnerable()) {
            continue;
        }
        // Still working: brackets round it, and what is left of it as a small bar underneath.
        const float reach = box.radius + 5.0f + 2.0f * std::sin(time_seconds * 5.0f);
        const SDL_FColor c{1.0f, 0.62f, 0.3f, 0.9f};
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float sy : {-1.0f, 1.0f}) {
                const Vec2 corner = gun + Vec2{sx * reach, sy * reach};
                thick_line(corner, corner - Vec2{sx * 10.0f, 0.0f}, 2.5f, c);
                thick_line(corner, corner - Vec2{0.0f, sy * 10.0f}, 2.5f, c);
            }
        }
        const float left = boss.gun_hp[static_cast<std::size_t>(i)] / boss.gun_max_hp();
        const SDL_FRect bg{gun.x - 22.0f, gun.y + box.radius + 13.0f, 44.0f, 5.0f};
        const SDL_FRect bar{bg.x, bg.y, bg.w * left, bg.h};
        SDL_SetRenderDrawColor(sdl_, 20, 14, 20, 220);
        SDL_RenderFillRect(sdl_, &bg);
        SDL_SetRenderDrawColor(sdl_, 255, 150, 80, 240);
        SDL_RenderFillRect(sdl_, &bar);
    }
}

void Renderer::draw_banners(const World& world) {
    const World::WaveState& w = world.wave();
    const auto& mission = world.mission();
    if (mission && mission->outcome != MissionState::Outcome::Flying) {
        if (world.mission_won()) {
            const float shown = MissionState::kWonSeconds - mission->won_timer;
            const auto a = to_byte(std::clamp(shown / 0.3f, 0.0f, 1.0f));
            draw_text_centered("MISSION COMPLETE", kUiHeight * 0.36f, 4.5f, {150, 245, 175, a});
        }
        return;  // over: no more wave banners
    }
    if (w.banner > 0.0f) {
        // Fade in quickly, hold, fade out.
        const float shown = w.intro - w.banner;
        const float a = std::clamp(std::min(shown / 0.3f, w.banner / 0.4f), 0.0f, 1.0f);
        if (mission && (w.number == 1 || w.act_start)) {
            // The name of the mission or of the act that begins, as large as fits, and what to do.
            const MissionSpec& spec = *mission->spec;
            const MissionAct* act = w.act_start ? &spec.acts[static_cast<std::size_t>(mission->act)] : nullptr;
            const std::string_view name = act != nullptr ? act->name : spec.name;
            const float pixel = std::min(5.0f, (kUiWidth - 40.0f) / (static_cast<float>(name.size()) * 6.0f));
            const float top = kUiHeight * 0.36f;
            if (act != nullptr) {
                draw_text_centered(std::format("ACT {}", mission->act + 1), top - 26.0f, 2.2f, {165, 220, 255, to_byte(a)});
            }
            draw_text_centered(name, top, pixel, {255, 214, 160, to_byte(a)});
            draw_text_centered(act != nullptr ? act->objective : opening_objective(spec), top + 7.0f * pixel + 18.0f, 1.9f,
                               {240, 228, 205, to_byte(a)});
            if (act == nullptr && !spec.bonus.text.empty()) {
                draw_text_centered(std::format("BONUS: {}", spec.bonus.text), top + 7.0f * pixel + 42.0f, 1.6f,
                                   {255, 214, 100, to_byte(a)});
            }
            return;
        }
        if (mission && mission_repeats(*mission->spec)) {
            return;  // its waves aren't what is counted
        }
        draw_text_centered(std::format("WAVE {}", w.number), kUiHeight * 0.36f, 6.0f,
                           {240, 228, 205, to_byte(a)});
        if (w.boss_defeated) {
            draw_text_centered("DREADNOUGHT DESTROYED", kUiHeight * 0.36f + 56.0f, 2.5f,
                               {255, 190, 120, to_byte(a)});
        }
    } else if (w.phase == World::WavePhase::Breather && w.calm && !world.brisk()) {
        // The second half is about to come in.
        const float a = std::clamp(std::min((World::kBreatherSeconds - w.timer) / 0.3f, w.timer / 0.4f), 0.0f, 1.0f);
        draw_text_centered("INCOMING", kUiHeight * 0.36f, 4.0f, {255, 200, 140, to_byte(a)});
    } else if (w.phase == World::WavePhase::BossWarning) {
        const float blink = std::fmod(w.timer, 0.5f) > 0.2f ? 1.0f : 0.35f;
        draw_text_centered("WARNING", kUiHeight * 0.36f, 7.0f, {255, 70, 60, to_byte(blink)});
        draw_text_centered(std::format("{} APPROACHING", boss_spec(mission ? mission->spec->boss : BossKind::Dreadnought).name),
                           kUiHeight * 0.36f + 62.0f, 2.5f, {255, 170, 150, 230});
        SDL_SetRenderDrawColor(sdl_, 255, 40, 30, to_byte(0.35f * blink));
        const SDL_FRect top{0.0f, 0.0f, kUiWidth, 6.0f};
        const SDL_FRect bottom{0.0f, kUiHeight - 6.0f, kUiWidth, 6.0f};
        SDL_RenderFillRect(sdl_, &top);
        SDL_RenderFillRect(sdl_, &bottom);
    }
}

namespace {

float degrees(float radians) { return radians * 180.0f / std::numbers::pi_v<float>; }

}  // namespace

void Renderer::draw_aim_mark(const World& world, float time_seconds) {
    if (!world.aim_mark() || world.ending()) {
        return;
    }
    // Four ticks around a dot, on a dark edge so it reads over explosions and bright planets.
    const Vec2 at = *world.aim_mark();
    const Tint3 accent = hull_accent(world.hull());
    const auto soft = [](float c) { return 0.45f + 0.55f * c; };
    const SDL_FColor bright{soft(accent.r), soft(accent.g), soft(accent.b), 0.95f};
    const SDL_FColor edge{0.0f, 0.0f, 0.0f, 0.55f};
    const float reach = 10.0f + 0.8f * std::sin(time_seconds * 5.0f);
    for (const Vec2 way : {Vec2{0.0f, -1.0f}, Vec2{1.0f, 0.0f}, Vec2{0.0f, 1.0f}, Vec2{-1.0f, 0.0f}}) {
        thick_line(at + way * (reach - 1.2f), at + way * (reach + 11.2f), 5.4f, edge);
        thick_line(at + way * reach, at + way * (reach + 10.0f), 2.8f, bright);
    }
    fill_circle(at, 3.6f, edge);
    fill_circle(at, 2.2f, bright);
}

void Renderer::draw_region_stretched(std::string_view name, const SDL_FRect& dst, Tint3 tint, float alpha,
                                     float angle_deg) {
    const AtlasRegion* region = manifest_.find(name);
    if (region == nullptr || dst.w <= 0.0f || dst.h <= 0.0f) {
        return;
    }
    const SDL_FRect src{static_cast<float>(region->x), static_cast<float>(region->y), static_cast<float>(region->w),
                        static_cast<float>(region->h)};
    SDL_SetTextureColorModFloat(atlas_.get(), tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaModFloat(atlas_.get(), alpha);
    SDL_SetTextureBlendMode(atlas_.get(), SDL_BLENDMODE_ADD);
    SDL_RenderTextureRotated(sdl_, atlas_.get(), &src, &dst, angle_deg, nullptr, SDL_FLIP_NONE);
    SDL_SetTextureBlendMode(atlas_.get(), SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorModFloat(atlas_.get(), 1.0f, 1.0f, 1.0f);
}

void Renderer::draw_star_rush(float burn) {
    // It builds up as the ship goes and is gone again by the time the result is on the screen.
    constexpr float kSeconds = MissionState::kWonSeconds - MissionState::kBurnAt;
    const float left = kSeconds - burn;
    const float strength = std::clamp(burn / 0.7f, 0.0f, 1.0f) * std::clamp(left / 0.4f, 0.0f, 1.0f);
    constexpr int kStreaks = 56;
    for (int i = 0; i < kStreaks; ++i) {
        // Scattered by the golden ratio, so they are even without being in rows.
        const float n = static_cast<float>(i);
        const float across = wrap(n * 0.618034f, 1.0f);
        const float depth = 0.35f + 0.65f * wrap(n * 0.754878f, 1.0f);  // the nearer, the faster, longer and brighter
        const float length = 260.0f * depth * strength;
        const float span = World::kHeight + 300.0f;
        const float y = wrap(n * 0.569840f * span + (300.0f * burn + 1300.0f * burn * burn) * depth, span) - 300.0f;
        draw_region_stretched("fx_laser", {across * World::kWidth - 2.0f * depth, y, 4.0f * depth, length}, {0.62f, 0.78f, 1.0f},
                              0.85f * depth * strength);
    }
}

void Renderer::draw_afterburner(const Player& p, float burn, float time_seconds) {
    const Tint3 accent = hull_accent(p.hull());
    const float flicker = 0.9f + 0.1f * std::sin(time_seconds * 47.0f);
    const float reach = 150.0f * std::clamp(burn / 0.25f, 0.0f, 1.0f) * flicker;
    for (const Vec2 engine : engines(p.hull())) {
        const Vec2 at = p.mount({engine.x, engine.y * std::cos(kModelTilt)});
        draw_region_stretched("fx_laser", {at.x - 10.0f, at.y - 4.0f, 20.0f, reach}, accent, 0.55f);
        draw_region_stretched("fx_laser", {at.x - 4.0f, at.y - 4.0f, 8.0f, reach * 0.7f}, {1.0f, 1.0f, 1.0f}, 0.9f);
        draw_tinted("fx_glow", at, 1.5f * flicker, accent);
    }
    // The kick as they light: a flash that is gone at once.
    if (const float kick = 1.0f - burn / 0.35f; kick > 0.0f) {
        draw_tinted("fx_glow", p.mount({0.0f, 30.0f}), 3.0f + 5.0f * (1.0f - kick), accent, 0.8f * kick);
    }
}

void Renderer::draw_world(const World& world, float time_seconds) {
    SDL_SetRenderDrawColor(sdl_, 2, 3, 8, 255);
    SDL_RenderClear(sdl_);
    // In the dark a comet would pass for somebody's lamp.
    draw_background(world.background(), time_seconds, true, !world.mission() || (world.mission()->chase_plan() == nullptr && world.quiet() == nullptr));
    const World::Specials& sp = world.specials();
    // Not on the result screen: a player who skips the flight leaves the ship where it was.
    const float burn = world.mission_won() && !world.run_finished() ? world.mission()->won_age() - MissionState::kBurnAt : -1.0f;
    if (burn > 0.0f) {
        draw_star_rush(burn);
    }

    if (world.mission()) {
        draw_mission_ground(*world.mission(), time_seconds);
    }
    draw_gun_lanes(world, time_seconds);
    draw_blasts(world, false);
    draw_dock_beacon(world);
    draw_power_ups(world);
    draw_crates(world);

    if (world.boss() && !world.game_over()) {
        draw_boss_marks(*world.boss(), time_seconds);
    }
    if (const Enemy* e = captain(world)) {
        draw_captain_dive(*e, time_seconds);
    }
    if (world.mission()) {
        draw_show_lights(*world.mission(), time_seconds);
        draw_sentries(world, time_seconds);
    }
    draw_enemies(world, time_seconds);
    draw_life_bars(world);

    if (world.mission()) {
        draw_sentry_names(world);
        draw_patches(*world.mission(), false);
        if (world.player().alive()) {
            draw_embers(world.mission()->overdrive, world.player().position(), world.player().facing());
        }
        if (world.mission()->weld_plan() != nullptr) {
            draw_loose_parts(world, time_seconds);
        }
        draw_quiet(world, time_seconds);
        draw_mission_traffic(*world.mission(), world.player().position(), time_seconds);  // over the enemies, so none hides a parcel or a gift
    }

    if (const auto& boss = world.boss()) {
        const Boss& b = *boss;
        const bool shaking = b.state == Boss::State::Transition || b.state == Boss::State::Dying;
        const float amp = b.state == Boss::State::Dying ? 4.0f : 2.5f;
        const Vec2 at = b.pos + (shaking ? Vec2{std::sin(time_seconds * 71.0f) * amp, std::sin(time_seconds * 53.0f) * amp}
                                         : Vec2{});
        const float alpha =
            b.state == Boss::State::Dying ? std::clamp((Boss::kDyingSeconds - b.state_time) / 0.6f, 0.0f, 1.0f) : 1.0f;
        draw_boss_hull(b, at, {.alpha = alpha});
        if (b.hit_flash > 0.0f) {
            draw_boss_hull(b, at, {.alpha = 0.35f * alpha, .blend = SDL_BLENDMODE_ADD});
        }
        draw_boss_guns(b, at, alpha, time_seconds);
        if (b.phase == 2 && b.state != Boss::State::Dying) {
            // Enraged: the eye throbs red.
            const float throb = 0.6f + 0.4f * std::sin(time_seconds * 9.0f);
            draw_tinted("fx_glow", at + Boss::kEyeOffset, 3.2f * throb, {1.0f, 0.15f, 0.1f}, 0.8f);
        }
        draw_blasts(world, true);
    }

    if (world.mission()) {
        draw_squad(*world.mission(), time_seconds);
        draw_callsigns(*world.mission());
    }
    const Player& p = world.player();
    // Blink while invulnerable (8 Hz), but not while a run is ending. A mission can also be lost
    // with the ship still flying.
    const bool visible = p.alive() && (!world.game_over() || world.mission()) &&
                         (!p.invulnerable() || world.ending() || std::fmod(p.invulnerable_time() * 8.0f, 1.0f) < 0.6f);
    if (visible) {
        // Engine flame flickers and grows when thrusting forward.
        const float thrust = std::clamp(-rotated(p.velocity(), -p.facing()).y / p.max_speed(), 0.0f, 1.0f);
        const float flicker = 0.9f + 0.1f * std::sin(time_seconds * 40.0f);
        const float heat = world.quiet() != nullptr && !world.mission_won() ? world.quiet()->heat : 1.0f;  // a cold ship has none
        if (heat > 0.0f) {
            draw_flames(p.hull(), world.outfit(), p.position(), degrees(p.facing()), {.bank = p.bank(), .alpha = 0.9f * heat},
                        (0.7f + 0.5f * thrust) * flicker * (0.4f + 0.6f * heat));
        }
        if (burn > 0.0f) {
            draw_afterburner(p, burn, time_seconds);
        }
        const float shade = 0.62f + 0.38f * heat;
        draw_model(paint_sprite(p.hull(), world.outfit().paint), p.position(), degrees(p.facing()), {.bank = p.bank(), .tint = {shade, shade, std::min(shade * 1.08f, 1.0f)}});
    }
    draw_noticed(world);
    if (world.mission()) {
        draw_patches(*world.mission(), true);
    }
    if (p.alive() && !world.game_over()) {
        const Tint3 accent = hull_accent(p.hull());
        if (world.mission() && world.mission()->overdrive.burn > 0.0f) {
            draw_tinted("fx_glow", p.position(), 3.6f + 0.4f * std::sin(time_seconds * 18.0f), {1.0f, 0.78f, 0.3f}, 0.4f * std::min(world.mission()->overdrive.burn / 0.5f, 1.0f) * world.mission()->overdrive.sweep);
        }
        if (world.loadout().shield_hits > 0) {
            const float strength = 0.15f + 0.08f * static_cast<float>(world.loadout().shield_hits);
            draw_tinted("fx_glow", p.position(), 3.4f, {0.45f, 0.85f, 1.0f}, strength);
        }
        if (sp.dome_timer > 0.0f) {
            const float fade = std::min(sp.dome_timer / 0.4f, 1.0f);  // fade out over the last 0.4 s
            const float pulse = 0.85f + 0.15f * std::sin(time_seconds * 14.0f);
            // fx_glow is 24 units across; the dome scales with Wide Dome.
            draw_tinted("fx_glow", p.position(), sp.dome_radius * 2.0f / 24.0f * pulse,
                        {1.0f, 0.72f, 0.3f}, 0.45f * fade);
        }
        if (sp.lance_hold > 0.0f) {
            const float need = std::max(world.lance_charge_seconds(), 0.1f);
            const float k = std::min(sp.lance_hold / need, 1.0f);
            const float now = world.run_time();  // stands still while paused, like the shots
            const float pulse = k >= 1.0f ? 0.8f + 0.2f * std::sin(now * 30.0f) : 1.0f;
            const Vec2 nose = p.mount({0.0f, -30.0f});
            draw_tinted("fx_glow", nose, (0.4f + 1.6f * k) * pulse, accent, 0.5f + 0.5f * k);
            // Light drawn in from all round, and a star that turns as it grows.
            for (int i = 0; i < 8; ++i) {
                const float in = wrap(now * 1.8f + static_cast<float>(i) * 0.37f, 1.0f);
                const float angle = static_cast<float>(i) * 0.785f + 0.4f * in;
                draw_fx("streak", nose + from_angle(angle, 34.0f * (1.0f - in) + 4.0f),
                        {.scale = {0.4f, 0.5f}, .angle = angle + std::numbers::pi_v<float>, .tint = accent, .alpha = in * (0.3f + 0.6f * k)});
            }
            draw_fx("star_0", nose, {.scale = Vec2{1.0f, 1.0f} * (0.7f * k * pulse), .angle = now * 3.0f, .alpha = k});
        }
    }
    constexpr Tint3 kHologram{0.75f, 0.55f, 1.0f};  // the Wisp's decoy and afterimages
    // Phantom Phase Mines: pulsing violet plasma charges waiting to detonate.
    for (const auto& m : sp.phase_mines) {
        const float pulse = 0.7f + 0.3f * std::sin(time_seconds * 26.0f);
        draw_tinted("fx_glow", m.pos, 1.8f * pulse, {0.82f, 0.42f, 1.0f}, 0.85f);
        draw_tinted("fx_glow", m.pos, 0.7f, {1.0f, 0.95f, 1.0f}, 0.95f);
    }
    // Phantom Holo Decoy: flickering holographic hull drawing enemy fire.
    if (sp.decoy) {
        const float fade = std::clamp(1.0f - sp.decoy->timer / std::max(sp.decoy->duration, 0.1f), 0.15f, 1.0f);
        const float flicker = 0.65f + 0.35f * std::sin(time_seconds * 22.0f);
        draw_tinted("fx_glow", sp.decoy->pos, 2.8f, {0.72f, 0.48f, 1.0f}, 0.35f * fade * flicker);
        draw_model(paint_sprite(p.hull(), world.outfit().paint), sp.decoy->pos, degrees(sp.decoy->facing),
                   {.alpha = 0.75f * fade * flicker, .tint = kHologram, .blend = SDL_BLENDMODE_ADD});
    }
    for (const auto& a : sp.afterimages) {
        const float fade = 1.0f - a.age / World::Afterimage::kLifetime;
        draw_model(paint_sprite(p.hull(), world.outfit().paint), a.pos, degrees(a.facing),
                   {.alpha = 0.6f * fade, .tint = kHologram, .blend = SDL_BLENDMODE_ADD});
    }

    draw_dark(world, time_seconds);
    draw_blast_light(world);
    draw_pickup_flashes(world);  // over the ship, which sits where the pickup was collected
    draw_rail_lance(world);
    draw_player_shots(world);
    draw_lancer_beams(world);
    draw_inbound_warnings(world, time_seconds);
    draw_aim_mark(world, time_seconds);
    if (world.bomb_flash() > 0.0f) {
        const float a = std::clamp(world.bomb_flash() / World::kBombFlashSeconds, 0.0f, 1.0f);
        SDL_SetRenderDrawColor(sdl_, 255, 240, 220, to_byte(0.7f * a * a));
        const SDL_FRect full{0.0f, 0.0f, World::kWidth, World::kHeight};
        SDL_RenderFillRect(sdl_, &full);
    }
    draw_enemy_shots(world);

    const UiScale ui(sdl_);
    draw_hud(world);
}

namespace {

Renderer::Tint3 power_up_tint(PowerUpKind kind) {
    const auto& c = power_up_spec(kind).color;
    return {static_cast<float>(c[0]) / 255.0f, static_cast<float>(c[1]) / 255.0f, static_cast<float>(c[2]) / 255.0f};
}

}  // namespace

void Renderer::draw_power_ups(const World& world) {
    constexpr float kScale = 0.8f;       // the 56-unit frame: about 44 units across with the rings
    constexpr float kPopSeconds = 0.3f;  // grow in when dropped
    constexpr float kTau = 2.0f * std::numbers::pi_v<float>;
    for (const auto& pu : world.power_ups()) {
        // Each pickup gets its own phase (in turns) so a group does not spin and bob in step.
        const float phase = wrap(pu.anchor_x * 0.0731f, 1.0f);
        const float t = std::clamp(pu.age / kPopSeconds, 0.0f, 1.0f);
        const float u = t - 1.0f;
        const float pop = 1.0f + 2.7f * u * u * u + 1.7f * u * u;  // ease out with a small overshoot
        const Vec2 at = pu.pos + Vec2{0.0f, std::sin(pu.age * 3.2f + phase * kTau) * 3.0f};
        const float pulse = 0.8f + 0.2f * std::sin(pu.age * 6.0f + phase * kTau);
        draw_tinted("fx_glow", at, 2.6f * pulse * pop, power_up_tint(pu.kind), 0.3f);
        const auto k = static_cast<std::size_t>(pu.kind);
        const float turn = wrap(pu.age / kPowerUpSpinSeconds + phase, 1.0f);
        const int frame =
            std::clamp(static_cast<int>(turn * static_cast<float>(kPowerUpFrames)), 0, kPowerUpFrames - 1);
        if (const int idx = pu_frames_[k][static_cast<std::size_t>(frame)]; idx >= 0) {
            draw_region(manifest_.regions[static_cast<std::size_t>(idx)], at, kScale * pop, 0.0f, 1.0f,
                        SDL_BLENDMODE_BLEND);
        } else {
            draw_sprite(power_up_spec(pu.kind).sprite, at, kScale * pop);
        }
    }
}

void Renderer::draw_mission_ground(const MissionState& m, float time_seconds) {
    if (m.spec->show) {
        draw_show_ground(m, time_seconds);
    }
    if (m.spec->overdrive.points > 0) {
        draw_depot_ground(m);
    }
    if (m.relay_plan() != nullptr) {
        draw_relay(m, time_seconds);
    }
    if (m.roll_plan() != nullptr) {
        draw_wreck_ground(m);
        if (m.roll.scow) {
            draw_scow(*m.roll.scow, time_seconds);
        }
    }
    draw_targets(m, time_seconds);
    if (m.weld_plan() != nullptr) {
        draw_yard_ground(m, time_seconds);
        draw_welder(m, time_seconds);
    } else if (m.spec->kind == MissionKind::Defend) {
        const Vec2 at{World::kWidth * 0.5f, World::kHeight - 36.0f};  // the station itself is 72 tall
        if (m.station.hp > 0) {
            draw_model("station_perch", at);
            if (m.station.flash > 0.0f) {
                draw_model("station_perch", at, 0.0f,
                           {.alpha = 0.55f * m.station.flash / Station::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
            }
        } else {
            draw_model("station_perch", at, 0.0f, {.tint = {0.32f, 0.3f, 0.32f}});  // lights out
        }
        draw_station_guns(m, time_seconds);
    }
    if (m.spec->kind == MissionKind::Race) {
        draw_lane(m, time_seconds);
    }
    for (const HoldRing& ring : m.rings) {
        if (ring.towed && m.hauler) {
            const Vec2 hook = m.hauler->hook();
            const Vec2 way = (ring.pos - hook).normalized();
            thick_line(hook, ring.pos - way * 70.0f, 5.0f, {0.05f, 0.05f, 0.07f, 1.0f});
            thick_line(hook, ring.pos - way * 70.0f, 2.4f, {0.55f, 0.56f, 0.6f, 1.0f});
        }
        draw_fuel_ring(ring, ring.full ? 1.0f : ring.held / ring.need, time_seconds);
    }
    if (m.hauler) {
        draw_hauler(*m.hauler, m.spec->kind == MissionKind::Catch, time_seconds);
    }
}

void Renderer::draw_station_guns(const MissionState& m, float time_seconds) {
    const bool dark = m.station.hp <= 0;
    const Station::Gun* const next = m.act > 0 && !dark ? m.station.mending() : nullptr;
    for (const Station::Gun& gun : m.station.guns) {
        if (dark || (!gun.on() && gun.mended < 0.5f)) {
            draw_model("perch_gun_wreck", gun.pos, 0.0f, {.tint = dark ? Tint3{0.35f, 0.33f, 0.35f} : Tint3{1.0f, 1.0f, 1.0f}});
        } else {
            // Whole again well before it has power.
            const float lit = gun.on() ? 1.0f : 0.45f;
            draw_model("perch_gun", gun.pos, gun.facing * 180.0f / std::numbers::pi_v<float>, {.tint = {lit, lit, lit}});
        }
        if (gun.on() && !dark) {
            const Vec2 ahead{std::sin(gun.facing), -std::cos(gun.facing)};
            draw_tinted("fx_glow", gun.pos, 0.7f, {0.3f, 1.0f, 0.55f}, 0.35f);
            if (gun.flash > 0.0f) {
                draw_tinted("fx_glow", gun.pos + ahead * 24.0f, 1.6f, {1.0f, 0.8f, 0.4f}, std::min(gun.flash / 0.1f, 1.0f));
            }
        }
        if (&gun != next) {
            continue;
        }
        // Wren at work: the flicker of the welding, and how far along it is.
        if (!gun.held) {
            const float flicker = std::sin(time_seconds * 61.0f) * std::sin(time_seconds * 23.0f);
            draw_tinted("fx_glow", gun.pos + Vec2{7.0f, -4.0f}, 0.8f + 0.5f * std::max(flicker, 0.0f), {0.5f, 0.8f, 1.0f},
                        0.35f + 0.65f * std::max(flicker, 0.0f));
        }
        const SDL_FRect back{gun.pos.x - 22.0f, gun.pos.y + 17.0f, 44.0f, 6.0f};
        SDL_SetRenderDrawColor(sdl_, 8, 8, 12, 210);
        SDL_RenderFillRect(sdl_, &back);
        const SDL_FRect fill{back.x + 1.0f, back.y + 1.0f, 42.0f * gun.mended, 4.0f};
        if (gun.held) {
            SDL_SetRenderDrawColor(sdl_, 240, 80, 70, 255);
        } else {
            SDL_SetRenderDrawColor(sdl_, 120, 215, 255, 255);
        }
        SDL_RenderFillRect(sdl_, &fill);
    }
}

void Renderer::draw_gun_lanes(const World& world, float time_seconds) {
    const auto breaker = [](const Enemy& e) { return e.kind == EnemyKind::Breaker && !e.dead; };
    if (!world.mission() || world.mission()->station.hp <= 0 || std::ranges::none_of(world.enemies(), breaker)) {
        return;
    }
    // Where to lead it: chevrons running up from each gun that works, bright while it has one in its sights.
    for (const Station::Gun& gun : world.mission()->station.guns) {
        if (!gun.on() || gun.held) {
            continue;
        }
        const bool caught = std::ranges::any_of(world.enemies(), [&](const Enemy& e) {
            return breaker(e) && e.targetable() && std::abs(e.pos.x - gun.pos.x) <= Station::Gun::kBreakerLane;
        });
        const float bottom = gun.pos.y - 40.0f;
        const float top = World::kBreakerLine + 60.0f;
        for (float up = wrap(time_seconds * 90.0f, 56.0f); up < bottom - top; up += 56.0f) {
            const float ends = std::min({up / 60.0f, (bottom - top - up) / 60.0f, 1.0f});
            const Vec2 tip{gun.pos.x, bottom - up};
            const SDL_FColor c{0.4f, 1.0f, 0.6f, ends * (caught ? 0.55f : 0.2f)};
            thick_line(tip + Vec2{-12.0f, 9.0f}, tip, 3.0f, c);
            thick_line(tip + Vec2{12.0f, 9.0f}, tip, 3.0f, c);
        }
    }
}

void Renderer::draw_fuel_ring(const HoldRing& ring, float filled, float time_seconds) {
    const Tint3 light = ring.full ? Tint3{0.4f, 0.95f, 0.55f} : Tint3{1.0f, 0.66f, 0.3f};
    const float pulse = 0.5f + 0.5f * std::sin(time_seconds * 3.0f);
    draw_tinted("fx_glow", ring.pos, 5.4f, light, ring.full ? 0.2f : (ring.occupied ? 0.28f : 0.08f + 0.06f * pulse));
    // load_models() made sure of these.
    const Model& collar = *find_model("ring_collar");
    const ModelSheet::Frame frame = collar.sheet.frame(ring.turned);  // it looks the same every quarter turn
    draw_model_frame(collar, frame.index, ring.pos, frame.turn_deg, {});
    draw_model_frame(*find_model(ring.full ? "ring_green" : "ring"), 0, ring.pos, 0.0f, {});
    if (!ring.full && filled > 0.0f) {
        // The gauge: the hoop with its lamps lit, cut to a wedge that opens clockwise from the top.
        draw_wedge(*find_model("ring_amber"), ring.pos, std::min(filled, 1.0f));
    }
}

void Renderer::draw_wedge(const Model& model, Vec2 centre, float share) {
    const ModelSheet& s = model.sheet;
    const Vec2 half{static_cast<float>(s.frame_w) / s.scale * 0.5f, static_cast<float>(s.frame_h) / s.scale * 0.5f};
    constexpr int kSteps = 72;
    std::array<SDL_Vertex, kSteps + 2> v{};
    std::array<int, static_cast<std::size_t>(kSteps) * 3> index{};
    const auto vertex = [&](Vec2 out) {
        // `out` is in half frames from the middle.
        const Vec2 at = centre + Vec2{out.x * half.x, out.y * half.y};
        return SDL_Vertex{.position = {at.x, at.y},
                          .color = {1.0f, 1.0f, 1.0f, 1.0f},
                          .tex_coord = {(out.x + 1.0f) * 0.5f, (out.y + 1.0f) * 0.5f}};
    };
    v[0] = vertex({});
    const float full_turn = 2.0f * std::numbers::pi_v<float>;
    for (std::size_t i = 0; i <= static_cast<std::size_t>(kSteps); ++i) {
        const float a = full_turn * share * static_cast<float>(i) / static_cast<float>(kSteps);
        v[i + 1] = vertex({std::sin(a), -std::cos(a)});  // the hoop fits in the circle in the frame
        if (i > 0) {
            index[(i - 1) * 3] = 0;
            index[(i - 1) * 3 + 1] = static_cast<int>(i);
            index[(i - 1) * 3 + 2] = static_cast<int>(i) + 1;
        }
    }
    SDL_RenderGeometry(sdl_, model.texture.get(), v.data(), static_cast<int>(v.size()), index.data(), static_cast<int>(index.size()));
}

void Renderer::draw_ship_bar(Vec2 at, float width, float left) {
    const SDL_FRect back{at.x - width * 0.5f - 1.0f, at.y - 1.0f, width + 2.0f, 6.0f};
    SDL_SetRenderDrawColor(sdl_, 8, 8, 12, 210);
    SDL_RenderFillRect(sdl_, &back);
    const SDL_FRect fill{at.x - width * 0.5f, at.y, width * std::clamp(left, 0.0f, 1.0f), 4.0f};
    const SDL_Color c = left > 0.5f ? SDL_Color{120, 220, 150, 255} : (left > 0.25f ? SDL_Color{255, 190, 90, 255} : SDL_Color{240, 80, 70, 255});
    SDL_SetRenderDrawColor(sdl_, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(sdl_, &fill);
}

void Renderer::draw_hauler(const Hauler& h, bool guarded, float time_seconds) {
    const float a = h.heading * std::numbers::pi_v<float> / 180.0f;
    const float flicker = 0.85f + 0.15f * std::sin(time_seconds * 37.0f);
    for (const float x : {-23.0f, -7.0f, 7.0f, 23.0f}) {
        draw_tinted("fx_glow", h.pos + model_point({x, 76.0f}, model_heading(a, kModelTilt), 0.0f, kModelTilt), 1.1f * flicker, {0.4f, 0.75f, 1.0f}, 0.8f);
    }
    draw_model("hauler", h.pos, h.heading);
    if (h.flash > 0.0f) {
        draw_model("hauler", h.pos, h.heading, {.alpha = 0.55f * h.flash / Hauler::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
    }
    if (guarded) {
        draw_ship_bar(h.pos + Vec2{0.0f, 46.0f}, 110.0f, static_cast<float>(h.hp) / static_cast<float>(Hauler::kHp));
    }
}

void Renderer::draw_mission_traffic(const MissionState& m, Vec2 ship, float time_seconds) {
    draw_lane_notes(m.lane);
    for (const Courier& r : m.couriers) {
        const float angle = r.direction > 0.0f ? 0.0f : 180.0f;  // its sheet starts with the nose to the right
        const float flicker = 0.85f + 0.15f * std::sin(time_seconds * 37.0f + r.pos.y);
        for (const float side : {-5.0f, 5.0f}) {
            draw_tinted("fx_glow", r.pos + Vec2{-r.direction * 27.0f, side}, 0.9f * flicker, {0.4f, 0.75f, 1.0f}, 0.85f);
        }
        draw_model("van", r.pos, angle);
        if (r.flash > 0.0f) {
            draw_model("van", r.pos, angle, {.alpha = 0.6f * r.flash / Courier::kFlashSeconds, .blend = SDL_BLENDMODE_ADD});
        }
        if (r.hp < Courier::kHp) {
            draw_ship_bar(r.pos + Vec2{0.0f, 26.0f}, 44.0f, static_cast<float>(r.hp) / static_cast<float>(Courier::kHp));
        }
    }
    if (m.roll_plan() != nullptr) {
        draw_recorders(m, time_seconds);
        draw_scrap_mines(m, time_seconds);
        return;
    }
    if (m.tow_plan() != nullptr) {
        draw_towed(m, time_seconds);
        return;
    }
    if (m.convoy_plan() != nullptr) {
        draw_convoy(m, ship, time_seconds);
        return;
    }
    if (m.relay_plan() != nullptr) {
        draw_surges(m.relay, time_seconds);
        return;
    }
    for (const Parcel& t : m.parcels) {
        // Parcels spin like tossed coins; gifts only rock, so their shape stays readable.
        if (t.gift) {
            draw_sprite("gift", t.pos, 1.15f, std::sin(t.age * 3.0f) * 14.0f);
        } else {
            draw_sprite("parcel", t.pos, 1.15f, t.age * 140.0f);
            if (t.fuse > 0.0f) {
                // On fire, and more so as it burns down.
                const float left = t.fuse / Parcel::kBurnSeconds;
                const float lick = 0.8f + 0.2f * std::sin(time_seconds * 31.0f + t.anchor_x);
                draw_tinted("fx_glow", t.pos + Vec2{0.0f, -6.0f}, (2.2f - 0.8f * left) * lick, {1.0f, 0.45f, 0.1f}, 0.95f - 0.35f * left);
                draw_tinted("fx_glow", t.pos + Vec2{0.0f, -16.0f}, 1.1f * lick, {1.0f, 0.75f, 0.3f}, 0.7f);
            }
        }
    }
}

void Renderer::draw_crates(const World& world) {
    // A crate: a dark box with a bright rim and item level, in a glow coloured by its rarity,
    // with a turning beacon frame around it. Greyed while the cargo hold is full.
    const bool full = world.cargo_full();
    for (const auto& c : world.crates()) {
        const Vec2 at = c.pos + Vec2{0.0f, std::sin(c.age * 2.4f) * 2.0f};
        const float pulse = 0.85f + 0.15f * std::sin(c.age * 5.0f);
        const auto rgb = rarity_rgb(c.part.rarity);
        const SDL_Color colour = full ? SDL_Color{130, 130, 130, 255} : SDL_Color{rgb[0], rgb[1], rgb[2], 255};
        const Tint3 tint{static_cast<float>(colour.r) / 255.0f, static_cast<float>(colour.g) / 255.0f,
                         static_cast<float>(colour.b) / 255.0f};
        if (!full) {
            const float glow_scale = c.part.rarity == Rarity::Prototype ? 3.8f : 3.2f;
            draw_tinted("fx_glow", at, glow_scale * pulse, tint, 0.48f);
        }
        // The beacon: a diamond frame that turns and breathes around the box.
        const float spin = c.age * 1.6f;
        const float reach = 22.0f + 2.0f * pulse;
        std::array<SDL_FPoint, 5> frame{};
        for (std::size_t i = 0; i < frame.size(); ++i) {
            const float angle = spin + static_cast<float>(i) * 1.5707963f;
            frame[i] = {at.x + std::cos(angle) * reach, at.y + std::sin(angle) * reach};
        }
        SDL_SetRenderDrawColor(sdl_, colour.r, colour.g, colour.b, static_cast<Uint8>(full ? 90 : 170));
        SDL_RenderLines(sdl_, frame.data(), static_cast<int>(frame.size()));

        const float r = 15.0f;
        const SDL_FRect box{at.x - r, at.y - r, 2.0f * r, 2.0f * r};
        SDL_SetRenderDrawColor(sdl_, 30, 32, 44, 240);
        SDL_RenderFillRect(sdl_, &box);
        SDL_SetRenderDrawColor(sdl_, colour.r, colour.g, colour.b, 255);
        SDL_RenderRect(sdl_, &box);
        const SDL_FRect inner{box.x + 2.0f, box.y + 2.0f, box.w - 4.0f, box.h - 4.0f};
        SDL_RenderRect(sdl_, &inner);
        const std::string text = std::format("L{}", std::clamp(c.part.level, 1, kMaxItemLevel));
        const float px = text.size() > 2 ? 1.5f : 1.8f;
        const float w = (static_cast<float>(text.size()) * 6.0f - 1.0f) * px;
        draw_text(text, {at.x - w * 0.5f, at.y - 3.5f * px}, px, colour);
    }
}

void Renderer::draw_dock_beacon(const World& world) {
    const auto& opt = world.dock_beacon();
    if (!opt) {
        return;
    }
    const World::DockBeacon& b = *opt;
    const Vec2 at = b.pos + Vec2{0.0f, std::sin(b.age * 2.2f) * 2.0f};
    const float pulse = 0.88f + 0.12f * std::sin(b.age * 4.2f);
    const SDL_Color accent = b.after_boss ? SDL_Color{116, 242, 166, 255} : SDL_Color{84, 224, 212, 255};
    const Tint3 tint{static_cast<float>(accent.r) / 255.0f, static_cast<float>(accent.g) / 255.0f,
                     static_cast<float>(accent.b) / 255.0f};

    // Soft ambient docking bay aura and the painted hard-surface buoy sprite.
    draw_tinted("fx_glow", at, 4.8f * pulse, tint, 0.28f);
    draw_sprite(b.after_boss ? "dock_beacon_boss" : "dock_beacon", at, 1.0f);

    // Subtle animated centre pad pulse and sequential cardinal pylon strobes.
    draw_tinted("fx_glow", at, 1.45f * pulse, tint, 0.34f);
    constexpr std::array<Vec2, 4> kPylons{{{0.0f, -36.2f}, {36.2f, 0.0f}, {0.0f, 36.2f}, {-36.2f, 0.0f}}};
    const float phase = b.age * 3.0f;
    for (std::size_t i = 0; i < kPylons.size(); ++i) {
        const float wave = 0.5f + 0.5f * std::sin(phase - static_cast<float>(i) * 1.5707963f);
        const float flare = wave * wave;
        draw_tinted("fx_glow", at + kPylons[i], 0.7f + 0.7f * flare, {1.0f, 0.80f, 0.36f}, 0.25f + 0.45f * flare);
    }

    // Framed holographic sign plate above the buoy and a compact sub-tag below.
    const auto draw_sign_plate = [&](std::string_view label, float cy, float px, SDL_Color text_col,
                                     SDL_Color border_col, bool ticks) {
        const float tw = (static_cast<float>(label.size()) * 6.0f - 1.0f) * px;
        const float th = 7.0f * px;
        const float pad_x = 8.0f;
        const float pad_y = 4.0f;
        const SDL_FRect box{at.x - tw * 0.5f - pad_x, cy - th * 0.5f - pad_y, tw + pad_x * 2.0f, th + pad_y * 2.0f};
        SDL_SetRenderDrawColor(sdl_, 8, 14, 22, 215);
        SDL_RenderFillRect(sdl_, &box);
        SDL_SetRenderDrawColor(sdl_, border_col.r, border_col.g, border_col.b, 150);
        SDL_RenderRect(sdl_, &box);
        if (ticks) {
            const float t = 4.0f;
            SDL_SetRenderDrawColor(sdl_, border_col.r, border_col.g, border_col.b, 255);
            const float x0 = box.x, y0 = box.y, x1 = box.x + box.w, y1 = box.y + box.h;
            SDL_RenderLine(sdl_, x0, y0, x0 + t, y0);
            SDL_RenderLine(sdl_, x0, y0, x0, y0 + t);
            SDL_RenderLine(sdl_, x1, y0, x1 - t, y0);
            SDL_RenderLine(sdl_, x1, y0, x1, y0 + t);
            SDL_RenderLine(sdl_, x0, y1, x0 + t, y1);
            SDL_RenderLine(sdl_, x0, y1, x0, y1 - t);
            SDL_RenderLine(sdl_, x1, y1, x1 - t, y1);
            SDL_RenderLine(sdl_, x1, y1, x1, y1 - t);
        }
        draw_text(label, {at.x - tw * 0.5f, cy - th * 0.5f}, px, text_col);
        return box;
    };

    const SDL_FRect top = draw_sign_plate("TRADER DOCK", at.y - 54.0f, 1.4f, {255, 222, 145, 255}, accent, true);
    SDL_SetRenderDrawColor(sdl_, accent.r, accent.g, accent.b, 175);
    SDL_RenderLine(sdl_, at.x, top.y + top.h, at.x, at.y - 41.0f);

    draw_sign_plate(b.after_boss ? "EXTRACT" : "FLY IN", at.y + 51.0f, 1.15f, accent,
                    {accent.r, accent.g, accent.b, 200}, false);
}

void Renderer::draw_pickup_flashes(const World& world) {
    // Collected: a coloured glow that spreads out and the symbol swelling as it fades.
    for (const auto& f : world.pickup_flashes()) {
        const float p = std::clamp(f.progress(), 0.0f, 1.0f);
        const float fade = 1.0f - p;
        draw_tinted("fx_glow", f.pos, 1.5f + 4.5f * std::sqrt(p), power_up_tint(f.kind), 0.7f * fade);
        draw_sprite(power_up_spec(f.kind).sprite, f.pos, 1.0f + 0.8f * p, 0.0f, fade * fade, SDL_BLENDMODE_ADD);
    }
}

Renderer::Tint3 Renderer::hull_accent(Hull hull) {
    switch (hull) {
        case Hull::Lance: return {0.4f, 0.65f, 1.0f};   // cobalt
        case Hull::Aegis: return {1.0f, 0.72f, 0.32f};  // amber
        case Hull::Wisp: return {0.72f, 0.5f, 1.0f};    // violet
    }
    return {1.0f, 1.0f, 1.0f};
}


void Renderer::draw_text_centered(std::string_view text, float y, float pixel, SDL_Color color) {
    const float w = (static_cast<float>(text.size()) * 6.0f - 1.0f) * pixel;
    draw_text(text, {(kUiWidth - w) * 0.5f, y}, pixel, color);
}

void Renderer::draw_stat_bar(Hull hull, Stat stat, Vec2 at) {
    // A segment per rating point in the hull's accent, out of the highest rating any frame has.
    const int base = base_rating(hull, stat);
    const SDL_Color accent = to_color(hull_accent(hull), 230);
    for (int seg = 0; seg < kStatSegments; ++seg) {
        const SDL_FRect r{at.x + static_cast<float>(seg) * 24.0f, at.y, 20.0f, 16.0f};
        if (seg < base) {
            SDL_SetRenderDrawColor(sdl_, accent.r, accent.g, accent.b, accent.a);
            SDL_RenderFillRect(sdl_, &r);
        } else {
            SDL_SetRenderDrawColor(sdl_, 24, 24, 32, 110);
            SDL_RenderFillRect(sdl_, &r);
        }
    }
}

void Renderer::draw_tinted(std::string_view name, Vec2 centre, float scale, Tint3 tint, float alpha) {
    SDL_SetTextureColorModFloat(atlas_.get(), tint.r, tint.g, tint.b);
    draw_sprite(name, centre, scale, 0.0f, alpha, SDL_BLENDMODE_ADD);
    SDL_SetTextureColorModFloat(atlas_.get(), 1.0f, 1.0f, 1.0f);
}

}  // namespace shooter
