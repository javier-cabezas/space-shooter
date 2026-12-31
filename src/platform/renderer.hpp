#pragma once

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <expected>
#include <filesystem>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/atlas_manifest.hpp"
#include "assets/model_sheets.hpp"
#include "game/game.hpp"
#include "game/world.hpp"
#include "platform/input.hpp"
#include "platform/texture.hpp"

namespace shooter {

/// Draws a World with the baked art. The world is drawn in game units (the field, see
/// field.hpp); SDL's logical presentation letterboxes it into the window. The HUD and menus are
/// drawn on a UI card instead (see kUiScale).
class Renderer {
public:
    /// The HUD and menus were designed on a 480x720 screen. They are laid out on a card at least
    /// that size and scaled up to fill the field, so a bigger field gives the world more room
    /// while the text and menus keep the size and layout they were designed at.
    static constexpr float kUiScale = std::min(World::kWidth / 480.0f, World::kHeight / 720.0f);
    static constexpr float kUiWidth = World::kWidth / kUiScale;
    static constexpr float kUiHeight = World::kHeight / kUiScale;
    static_assert(World::kWidth >= 480.0f && World::kHeight >= 720.0f, "the field must hold the 480x720 UI design");
    // Left edge of the 480-wide design area (rounding can leave the card a hair under 480).
    static constexpr float kUiLeft = std::max((kUiWidth - 480.0f) * 0.5f, 0.0f);

    static std::expected<Renderer, std::string> create(SDL_Renderer* sdl, const std::filesystem::path& asset_dir);

    void draw(const Game& game, float time_seconds, const Prompts& prompts);

    struct Tint3 {
        float r, g, b;
    };
    [[nodiscard]] static Tint3 hull_accent(Hull hull);

    /// The buttons a prompt can show; each is drawn as the keyboard key or the pad's own button.
    enum class PromptButton { Confirm, Back, Fire, Special, Bomb, Cargo, Pause, Move, Aim };
    using Prompt = std::pair<PromptButton, std::string_view>;

private:
    Renderer() = default;

    void draw_background(const BackgroundSim& bg, float time_seconds, bool show_planet = true, bool show_comets = true);
    /// Planet `kind` of BackgroundSim, turning: its maps wrapped round a sphere, lit from the upper left, `scale` times
    /// its size.
    void draw_planet(int kind, Vec2 centre, float time_seconds, float scale = 1.0f, float alpha = 1.0f, float light = 1.0f);
    void draw_sprite(std::string_view name, Vec2 centre, float scale = 1.0f, float angle_deg = 0.0f,
                     float alpha = 1.0f, SDL_BlendMode blend = SDL_BLENDMODE_BLEND);
    void draw_region(const AtlasRegion& region, Vec2 centre, float scale, float angle_deg, float alpha,
                     SDL_BlendMode blend);
    /// How draw_model draws: `bank` from -1 (rolled to its left) to 1.
    struct ModelLook {
        float scale = 1.0f;
        float bank = 0.0f;
        float alpha = 1.0f;
        Tint3 tint{1.0f, 1.0f, 1.0f};
        SDL_BlendMode blend = SDL_BLENDMODE_BLEND;
    };
    /// A ship turned `turn_deg` clockwise from how its sprite faces: the 3D render nearest to that
    /// heading and bank, so the light stays put while the ship turns. A name without a 3D model
    /// falls back to its flat sprite, turned.
    void draw_model(std::string_view name, Vec2 centre, float turn_deg, const ModelLook& look);
    void draw_model(std::string_view name, Vec2 centre, float turn_deg = 0.0f) { draw_model(name, centre, turn_deg, {}); }
    /// Where the engines of a hull's 3D model are, from its middle, nose up.
    [[nodiscard]] static std::span<const Vec2> engines(Hull hull);
    static constexpr float kFlameAxis = 3.2f;  // the flame in the fx_flame sprites is this far left of their middle
    /// Lets go of the ships that are no longer needed as a world is entered or left.
    void manage_ships(const Game& game);
    /// The engine flames of a ship drawn by draw_model at `centre` with the same turn and look;
    /// draw them first. `size` is how big they burn, and `ship` what draw_model will draw, unless it is
    /// the ship as it flies.
    void draw_flames(Hull hull, const Outfit& outfit, Vec2 centre, float turn_deg, const ModelLook& look, float size,
                     std::string_view ship = {});
    /// A 3D model rendered from several angles (assets/baked/models). A player's ship is loaded the
    /// first time it is drawn, because only a few of the ships and paints are ever seen; the rest at start-up.
    struct Model {
        ModelSheet sheet;
        TexturePtr texture;
        std::vector<float> heights{};  // instead, of a relief_ sheet: one for each of its pixels, in game units
        bool broken = false;  // it could not be loaded
    };
    [[nodiscard]] bool has_model(std::string_view name) const;
    /// The model, ready to draw, or nullptr if there is none.
    [[nodiscard]] const Model* find_model(std::string_view name);
    /// The heights of a hull, or nullptr if there are none.
    [[nodiscard]] const Model* find_relief(std::string_view name) const;
    void draw_model_frame(const Model& model, int frame, Vec2 centre, float angle_deg, const ModelLook& look);
    /// A model between two of its frames, `at` counted along a row of `frames` that starts at `first`.
    void draw_model_between(const Model& model, int first, int frames, float at, Vec2 centre, const ModelLook& look);
    /// A sheet of heights: how high a hull stands at each corner of a grid over each picture of its turntable.
    std::expected<void, std::string> load_relief(Model& model) const;
    /// A ship on the hangar's turntable, its nose `heading` radians clockwise from away from the camera, from
    /// a sheet that goes all the way round, with the heights of `relief`. `scale` is as in ModelLook.
    void draw_turntable(const Model& model, const Model& relief, float heading, Vec2 centre, float scale);
    /// A rock from a sheet that goes all the way round, turned `angle` radians about its own axis, which leans
    /// `roll` from the top of the screen.
    void draw_tumbling(const Model& model, float angle, Vec2 centre, float scale, float roll);
    /// A frame of a sheet, pulled out of shape: it is cut into `across` x `down` cells, and `place` says where on
    /// the screen each corner of them goes, from the pixel of the frame it is at and its number.
    template <typename Place>
    void draw_warped(const Model& model, int frame, int across, int down, float alpha, Place place);
    std::expected<void, std::string> load_models(const std::filesystem::path& dir);
    /// Fill Her Up's fuel ring: `filled` of its gauge from 0 to 1.
    void draw_fuel_ring(const HoldRing& ring, float filled, float time_seconds);
    /// The first `share` of a one-frame model, as a wedge that opens clockwise from the top.
    void draw_wedge(const Model& model, Vec2 centre, float share);
    void draw_enemies(const World& world, float time_seconds);
    void draw_life_bars(const World& world);
    /// Where an enemy is about to come in from a side or from below.
    void draw_inbound_warnings(const World& world, float time_seconds);
    void draw_power_ups(const World& world);
    void draw_crates(const World& world);
    void draw_dock_beacon(const World& world);
    /// What a boss marks on the field before it strikes: its spotlights, the way round its lap and
    /// the column it dives down. Drawn under the ships.
    void draw_boss_marks(const Boss& boss, float time_seconds);
    /// The boss's hull, leaning into its moves, with the guns it has left.
    void draw_boss_hull(const Boss& boss, Vec2 at, const ModelLook& look);
    /// Its guns: the ones to shoot at, and the wrecks of those shot off.
    void draw_boss_guns(const Boss& boss, Vec2 at, float alpha, float time_seconds);
    /// What a mission puts on the field: under the ships (the station, the rings) or among them
    /// (the couriers and what they throw).
    void draw_mission_ground(const MissionState& m, float time_seconds);
    void draw_station_guns(const MissionState& m, float time_seconds);
    void draw_gun_lanes(const World& world, float time_seconds);
    void draw_ship_bar(Vec2 at, float width, float left);
    /// `guarded` shows how much of it is left.
    void draw_hauler(const Hauler& hauler, bool guarded, float time_seconds);
    void draw_hose(const Enemy& thief, float time_seconds);
    /// The lane of a Race: the dust going by, the gates, what is in the way and the doors.
    void draw_lane(const MissionState& m, float time_seconds);
    void draw_lane_streaks(const Lane& lane);
    void draw_gate(const LaneThing& gate, float time_seconds);
    void draw_lane_notes(const Lane& lane);
    // Keeping Count (beacons.cpp).
    void draw_beacon(const LaneThing& t, float time_seconds);
    void draw_mast_lamp(const LaneThing& t, float time_seconds);
    void draw_runner(const LaneThing& t, float time_seconds);
    /// The boom that the lamps are on, under them.
    void draw_mast(const MissionState& m);
    /// Tanaka's wake, and where a messenger is about to come from.
    void draw_race(const MissionState& m, float time_seconds);
    /// The count, between these two edges, in UI units.
    void draw_race_score(const MissionState& m, float left, float right);
    // The Ninth Seat (chase.cpp).
    void draw_hulks(const Lane& lane);
    void draw_quarry(const MissionState& m, float time_seconds);
    /// The dark, over everything but the ship's instruments, the shots and what shines by itself.
    void draw_dark(const World& world, float time_seconds);
    /// How well the ship ahead is still on the scope, between these two edges, in UI units.
    void draw_signal(const MissionState& m, float left, float right);
    void draw_mission_traffic(const MissionState& m, Vec2 ship, float time_seconds);
    // Who flies beside the ship, Wren's targets and Kane's show (squad.cpp).
    void draw_squad(const MissionState& m, float time_seconds);
    void draw_bear_shield(const Wingman& bear, float time_seconds);
    /// Their callsigns, for a moment after they join.
    void draw_callsigns(const MissionState& m);
    void draw_targets(const MissionState& m, float time_seconds);
    /// The grandstands, and Kane going by over them.
    void draw_show_ground(const MissionState& m, float time_seconds);
    void draw_show_lights(const MissionState& m, float time_seconds);
    // The raid on the depot (crossfire.cpp).
    /// Racks of shells, going by behind everything.
    void draw_depot_ground(const MissionState& m);
    /// Off the guns of a ship at `ship`, facing `facing` radians, while they are in overdrive.
    void draw_embers(const Overdrive& a, Vec2 ship, float facing);
    void draw_patches(const MissionState& m, bool stuck);  // those on the ship's nose, or the others
    void draw_riveter_torch(const Enemy& e);
    /// The line between the two sentries while one turns on the other, and which is which.
    void draw_sentries(const World& world, float time_seconds);
    void draw_sentry_names(const World& world);
    void draw_overdrive_words(const Overdrive& a);
    // Roll Call (roll_call.cpp).
    void draw_wreck_ground(const MissionState& m);
    void draw_scow(const Scow& s, float time_seconds);
    /// One recorder in its squadron's colour, `tumble` turns end over end. `pale` takes it that far towards white,
    /// or towards black if it is below 0.
    void draw_recorder(RecorderKind kind, int squadron, Vec2 at, float turn, float tumble, float scale, float pale = 0.0f);
    void draw_recorders(const MissionState& m, float time_seconds);
    void draw_quiet(const World& world, float time_seconds);
    void draw_search_light(const Quiet& q, const Searcher& s, SDL_FColor color);
    void draw_light_wall(const Searcher& s, SDL_FColor color, float time_seconds);
    /// How nearly the ship has been seen, round it.
    void draw_noticed(const World& world);
    void draw_convoy(const MissionState& m, Vec2 ship, float time_seconds);
    void draw_toll_gate(const TollGate& gate, float time_seconds);
    void draw_near_ring(const Convoy& c, Vec2 ship, float time_seconds);
    void draw_relay(const MissionState& m, float time_seconds);
    void draw_cable(const Relay& r, int circuit, float time_seconds);
    void draw_fuses(const Relay& r, float time_seconds);
    void draw_plates(std::string_view name, float turned, int places, unsigned plates, unsigned live, float load, float time_seconds, float alpha = 1.0f);
    void draw_ring_core(const Relay& r, float time_seconds);
    void draw_locks(const Relay& r, float time_seconds);
    void draw_surges(const Relay& r, float time_seconds);
    void draw_towed(const MissionState& m, float time_seconds);
    void draw_tow_line(const Tow& t, float time_seconds);
    void draw_tow_hazards(const Tow& t, float time_seconds);
    void draw_scrap_mines(const MissionState& m, float time_seconds);
    /// What has been found of each squadron, at the top, in UI units, and what is on its way there.
    void draw_roll_call(const MissionState& m);
    // Both Wings (wings.cpp).
    void draw_yard_ground(const MissionState& m, float time_seconds);
    /// The left wing (-1) or the right one of the fifth ship, with this much of its skin on, from 0 to 1.
    void draw_wing(int side, float skin, Vec2 at, float lean, Tint3 tint);
    void draw_welder(const MissionState& m, float time_seconds);
    void draw_part(int kind, Vec2 at, float turn, float glow);
    /// The parts adrift, and those that a thief or the ship has.
    void draw_loose_parts(const World& world, float time_seconds);
    /// The column that the captain of the raiders is about to come down.
    void draw_captain_dive(const Enemy& captain, float time_seconds);
    /// Additive, tinted atlas region stretched into `dst` (the flames in the hangar, the stars rushing by).
    /// `angle_deg` turns it about its centre.
    void draw_region_stretched(std::string_view name, const SDL_FRect& dst, Tint3 tint, float alpha,
                               float angle_deg = 0.0f);
    /// The stars rushing by as the ship leaves after a win, and what its engines do: `burn` seconds
    /// since it lit them.
    void draw_star_rush(float burn);
    void draw_afterburner(const Player& p, float burn, float time_seconds);
    /// What is being said over the radio, `top` units down the screen.
    void draw_radio(const MissionState& m, float top);
    /// The mission's objective as a labelled bar, where the boss's health bar goes.
    void draw_objective_bar(const World& world);
    void draw_pickup_flashes(const World& world);

    // ---- shots and explosions (effects.cpp), from assets/baked/effects
    std::expected<void, std::string> load_effects(const std::filesystem::path& dir);
    /// How draw_fx draws a picture of shots.png: turned clockwise, `scale` times its size, or more one way.
    struct FxLook {
        Vec2 scale{1.0f, 1.0f};
        float angle = 0.0f;  // radians
        Tint3 tint{1.0f, 1.0f, 1.0f};
        float alpha = 1.0f;
        SDL_BlendMode blend = SDL_BLENDMODE_ADD;
    };
    void draw_fx(std::string_view name, Vec2 centre, const FxLook& look);
    /// A light of `size` units across.
    void draw_fx_glow(Vec2 centre, float size, Tint3 tint, float alpha);
    /// The fire, smoke, dust and debris of explosions. Those on the boss are drawn over it, and the rest under
    /// all that flies, so that neither a ship nor a pickup is lost in them.
    void draw_blasts(const World& world, bool on_boss);
    void draw_blast_frames(const Explosion& x);
    /// What only adds light: shock waves, hits, muzzle flashes and sparks.
    void draw_blast_light(const World& world);
    void draw_player_shots(const World& world);
    /// A trail from `head` through the points of `wake`, narrowing and fading to the last.
    void draw_ribbon(Vec2 head, std::span<const Vec2> wake, float width, Tint3 tint, float alpha);
    /// Over everything else on the field, so nothing hides them.
    void draw_enemy_shots(const World& world);
    /// A beam of `length` along `heading` from `from`, its core `width` units across.
    struct BeamLook {
        Tint3 tint{1.0f, 1.0f, 1.0f};
        float width = 14.0f;
        float alpha = 1.0f;
        float flow = 0.0f;  // how far the plasma in it has run, in units
    };
    void draw_beam(Vec2 from, float heading, float length, const BeamLook& look);
    void draw_rail_lance(const World& world);
    void draw_lancer_beams(const World& world);

    void draw_layer(SDL_Texture* tex, float scroll, float alpha = 1.0f, bool mirror = false);
    /// Additive, colour-modulated sprite of the atlas (glows of pickups, shields, lamps).
    void draw_tinted(std::string_view name, Vec2 centre, float scale, Tint3 tint, float alpha = 1.0f);
    void draw_text(std::string_view text, Vec2 top_left, float pixel, SDL_Color color);
    void draw_hud(const World& world);
    /// Where the player is aiming: a small sight in the class's colour.
    void draw_aim_mark(const World& world, float time_seconds);
    void draw_boss_bar(const World& world);
    void draw_banners(const World& world);
    void draw_world(const World& world, float time_seconds);
    void draw_hangar(const Game& game, float time_seconds, const Prompts& prompts);
    void draw_loadout(const Game& game, const Prompts& prompts);
    void draw_cargo(const Game& game, const Prompts& prompts);
    void draw_skills(const Game& game, const Prompts& prompts);
    void draw_missions(const Game& game, const Prompts& prompts);
    void draw_scene(const Game& game, const Prompts& prompts);
    /// The star chart of the highlighted mission's region, its top left corner at `origin`.
    void draw_chart(const Game& game, const MissionLog& log, Vec2 origin);
    void draw_trader(const Game& game, const Prompts& prompts);
    /// Side-by-side stat table comparing `candidate` against the part fitted in `slot`.
    /// Names the currently equipped part; when `show_ship_totals` is false, compares directly
    /// against the equipped part with per-stat diffs instead of global ship totals.
    void draw_part_comparison(Hull hull, const Parts& fitted_parts, const SkillRanks& skills, int slot,
                              const Part& candidate, float x, float y, bool show_ship_totals = true);
    /// A part's stats as one line: "+20% DAMAGE  +5% FIRE RATE".
    [[nodiscard]] static std::string part_summary(const Part& part, std::string_view gap = "  ");
    /// A part's picture, `size` units across.
    void draw_part_icon(const Part& part, Vec2 centre, float size, float alpha = 1.0f);
    /// A spare on one line: its icon and name from `at`, its stats flush against `right`.
    void draw_spare_row(const Part& part, Vec2 at, float right, SDL_Color name_color);
    /// Text broken at spaces to fit `width`; returns the y under the last line.
    float draw_text_wrapped(std::string_view text, Vec2 top_left, float width, float pixel, SDL_Color color,
                            float line_height);
    /// The ship's stats with parts: what each comes to, highlighted where parts add to it.
    void draw_ship_stats(Hull hull, const ShipStats& stats, float top);
    /// A ship as it will fly, its engine lit, gently bobbing, for the hangar and new-pilot screens.
    /// Turning shows it from lower down, going round and round, if it has a 3D model; Above shows it as in flight.
    enum class View { Turning, Above };
    void draw_showcase(Hull hull, const Outfit& outfit, Vec2 at, float scale, float time_seconds, View view = View::Turning);
    /// One stat of a hull frame as rating segments, out of the most any frame has.
    void draw_stat_bar(Hull hull, Stat stat, Vec2 at);
    static constexpr int kStatSegments = 5;  // the highest rating any frame has
    /// The soft bar behind the highlighted line of a menu, from `y0` to `y1`.
    void draw_highlight(float y0, float y1, float pulse);

    // ---- menus (menus.cpp)
    void draw_menu_backdrop(const Game& game, float time_seconds, bool show_planet);
    void draw_title(const Game& game, float time_seconds, const Prompts& prompts);
    void draw_pilots(const Game& game, float time_seconds, const Prompts& prompts);
    void draw_create(const Game& game, float time_seconds, const Prompts& prompts);
    void draw_name_keyboard(const Game& game, const Prompts& prompts);
    void draw_pause(const Game& game, const Prompts& prompts);
    void draw_game_over(const Game& game, const Prompts& prompts);
    void draw_options(const Game& game, const Prompts& prompts);
    void draw_controls(const Game& game, const Prompts& prompts);
    void draw_menu_list(const Game& game, float top, float spacing);
    void dim(float alpha);
    void draw_panel(const SDL_FRect& r);
    /// A row of "button + label" prompts centred at `y`.
    void draw_prompt_row(std::initializer_list<Prompt> items, float y, const Prompts& prompts);
    /// Draws one button picture with its left edge at `left`, centred on `y`; returns its width.
    float draw_button(PromptButton button, float left, float y, const Prompts& prompts, bool trigger = false);
    [[nodiscard]] float button_width(PromptButton button, const Prompts& prompts, bool trigger = false) const;
    void fill_circle(Vec2 c, float r, SDL_FColor color);
    void draw_ring(Vec2 c, float r, float width, SDL_FColor color);
    /// So much of a ring, from 0 to 1, clockwise from its top.
    void draw_arc(Vec2 c, float r, float width, float part, SDL_FColor color);
    void thick_line(Vec2 a, Vec2 b, float width, SDL_FColor color);
    /// A five-pointed star of radius `r`: the mark of a mission's bonus.
    void draw_star(Vec2 centre, float r, SDL_FColor color);
    void draw_keycap(std::string_view text, float left, float y);
    void draw_pill(std::string_view text, float left, float y);
    void draw_text_centered(std::string_view text, float y, float pixel, SDL_Color color);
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
    std::vector<Model> models_;
    std::vector<SDL_Vertex> warp_points_;  // draw_warped's, kept from one frame to the next
    std::vector<int> warp_corners_;
    std::vector<Model> blasts_;  // their frames are the moments of an explosion
    AtlasManifest fx_manifest_;
    TexturePtr fx_;
    std::filesystem::path model_dir_;
    bool ships_for_world_ = false;
    TexturePtr atlas_;
    TexturePtr font_;
    TexturePtr dark_;  // what light falls where, made the first time that it is needed
    TexturePtr backdrop_;
    TexturePtr stars_far_;
    TexturePtr stars_near_;
};

template <typename Place>
void Renderer::draw_warped(const Model& model, int frame, int across, int down, float alpha, Place place) {
    const ModelSheet& s = model.sheet;
    SDL_Texture* texture = model.texture.get();
    float sheet_w = 1.0f;
    float sheet_h = 1.0f;
    SDL_GetTextureSize(texture, &sheet_w, &sheet_h);
    const Vec2 corner{static_cast<float>(frame % s.columns * s.frame_w), static_cast<float>(frame / s.columns * s.frame_h)};
    warp_points_.clear();
    warp_corners_.clear();
    for (int y = 0; y <= down; ++y) {
        for (int x = 0; x <= across; ++x) {
            const Vec2 pixel{static_cast<float>(x * s.frame_w) / static_cast<float>(across),
                             static_cast<float>(y * s.frame_h) / static_cast<float>(down)};
            const Vec2 to = place(pixel, warp_points_.size());
            warp_points_.push_back({.position = {to.x, to.y},
                                    .color = {1.0f, 1.0f, 1.0f, alpha},
                                    .tex_coord = {(corner.x + pixel.x) / sheet_w, (corner.y + pixel.y) / sheet_h}});
        }
    }
    for (int y = 0; y < down; ++y) {
        for (int x = 0; x < across; ++x) {
            const int a = y * (across + 1) + x;
            const int b = a + across + 1;
            for (const int c : {a, a + 1, b, a + 1, b + 1, b}) {
                warp_corners_.push_back(c);
            }
        }
    }
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(sdl_, texture, warp_points_.data(), static_cast<int>(warp_points_.size()), warp_corners_.data(),
                       static_cast<int>(warp_corners_.size()));
}

}  // namespace shooter
