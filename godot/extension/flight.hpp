#pragma once

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/fixed_step.hpp"
#include "core/math.hpp"
#include "game/game.hpp"
#include "keeper.hpp"
#include "sound.hpp"

struct Tint {
    float r = 1.0f, g = 1.0f, b = 1.0f;
};

/// Where a picture is in its texture, as fractions of it, and its size in game units.
struct Picture {
    int texture = 0;
    float u = 0.0f, v = 0.0f, du = 0.0f, dv = 0.0f;
    float w = 1.0f, h = 1.0f;
};

/// The game: it runs the same Game as the SDL version, menus and all, at the same 120 steps a second. What flies is
/// turned into instances of 3D models, flat pictures and lights here; the screens are drawn by ShooterScreens. Ten game units are one of Godot's: x goes to the right,
/// down the field is +z, and y is up towards the camera.
class ShooterFlight : public godot::Node3D {
    GDCLASS(ShooterFlight, godot::Node3D)

public:
    ShooterFlight();
    ~ShooterFlight() override;

    // ---- setting up
    void load_pictures(const godot::String& manifest, const godot::Array& sizes);
    /// Every picture of texture `texture` in layer `layer` (0 under the ships, 1 over them, 2 over everything) is drawn with this.
    void add_layer(int layer, int texture, const godot::Ref<godot::Material>& material);
    /// The mesh that is drawn for a model of the game. It brings its material.
    void add_model(const godot::String& name, const godot::Ref<godot::Mesh>& mesh, int most, bool shadows);
    /// Names of models that were to be drawn, and for which there is no mesh yet. Each is named once.
    godot::PackedStringArray take_wanted();
    void add_lights(int count);
    void set_sound(const godot::Ref<ShooterSound>& sound) { sound_ = sound; }
    void set_camera(godot::Camera3D* camera) { camera_ = camera; }
    void set_resting_eye(const godot::Vector3& eye) { rest_ = eye; }
    /// For measuring: how many of each batch there are in this frame, by name, and which of them to leave out while it stands still.
    [[nodiscard]] godot::Dictionary batches() const;
    void leave_out(const godot::String& batch, bool out);
    /// The first time a thing is drawn, the graphics card gets its programs ready, and the flight stands still for that
    /// long. So each of them is drawn once, too small to see, before it is needed. Again after the settings changed.
    void warm();
    /// How many of the lights may be on at once. The strongest are.
    void set_most_lights(int most) { most_lights_ = most; }
    /// What is far off goes this far along with the camera, so that it stays where it is in the picture.
    void set_far_shift(const godot::Vector3& by) { far_shift_ = by; }

    // ---- playing
    /// Starts the game. `options` may have: seed; demo (it flies itself); keep (reads and writes the player's pilots and
    /// settings); hull and mission (fly that straight away), act and wave (from there).
    void open(const godot::Dictionary& options);
    /// The salvage of a run that is left goes to its pilot, and all that isn't saved yet is.
    void close();
    /// Moves on by `delta` seconds. `axes`: move x and y and aim x and y of keys and sticks, the point that the mouse aims
    /// at, whether it does, and the left stick as it is. `held` and `pressed` have a bit for each button (see Button).
    void advance(double delta, const godot::PackedFloat32Array& axes, int held, int pressed);
    /// A run in progress pauses. Does nothing anywhere else.
    void pause();
    void set_fullscreen(bool on);
    /// What the scenes want to know of it.
    [[nodiscard]] godot::Dictionary state() const;
    [[nodiscard]] godot::Transform3D ship_transform() const { return seat_; }
    /// How hard things have just been shaken, and forgets it.
    [[nodiscard]] float take_jolt();
    /// The rumble that is asked for: the heavy motor, the light one and for how long. All 0 if there is none.
    [[nodiscard]] godot::Vector3 take_rumble();

    enum Button {
        Fire = 1, Special = 2, Bomb = 4, Left = 8, Right = 16, Up = 32, Down = 64, SpecialReleased = 128,
        Pause = 256, Back = 512, Start = 1024, Cargo = 2048, Dive = 4096
    };

    [[nodiscard]] const shooter::Game* game() const { return game_ ? &*game_ : nullptr; }
    /// The run that is seen, flying or frozen behind a menu.
    [[nodiscard]] const shooter::World* world() const { return game_ && game_->has_world() && game_->over_run() ? &game_->world() : nullptr; }
    [[nodiscard]] const Picture* picture(std::string_view name) const;
    /// Seconds for what moves in the menus. It never stands still.
    [[nodiscard]] double elapsed() const { return elapsed_; }

protected:
    static void _bind_methods();

private:
    using Vec2 = shooter::Vec2;

    /// Instances of one mesh, filled afresh each frame.
    struct Batch {
        godot::Ref<godot::Mesh> mesh;  // kept, because the server only has its number
        godot::RID multimesh;
        godot::RID instance;
        int most = 0;
        int count = 0;
        int fresh = 3;  // for so many frames it is drawn in any case (see warm())
        godot::PackedFloat32Array data;
        float reach = 1.0f;       // how far the mesh gets from its middle
        godot::Vector3 low, high;  // around all of them in this frame
    };
    struct Look {
        Vec2 scale{1.0f, 1.0f};
        float angle = 0.0f;
        Tint tint{};
        float alpha = 1.0f;
        bool light = true;    // added, instead of covering what is behind it
        bool facing = false;  // it faces the camera instead of lying on the field
        float height = 0.0f;
        float depth = 0.0f;   // under the field, from 0 to 1 (see dive.hpp)
    };
    struct Glow {
        Vec2 at;
        float height = 0.0f;
        Tint tint;
        float energy = 1.0f;
        float range = 10.0f;
    };
    struct Seen {
        shooter::EnemyKind kind;
        Vec2 pos;
        float bank = 0.0f;
    };

    void make_batch(Batch& b, const godot::Ref<godot::Mesh>& mesh, int most, bool shadows);
    void clear_batches();
    void upload(Batch& b);
    void push(Batch& b, const godot::Transform3D& at, const std::array<float, 4>& colour, const std::array<float, 4>& custom);
    [[nodiscard]] static godot::Vector3 place(Vec2 p, float height = 0.0f);
    /// Where something under the field is drawn. Seen from above it stays at the same point of the screen and gets
    /// smaller, so that it can be aimed at; from behind the ship it just lies lower.
    [[nodiscard]] godot::Vector3 sunk(godot::Vector3 at, float depth) const;
    void paint_dive();
    [[nodiscard]] godot::Transform3D pose(Vec2 p, float heading, float bank, float pitch, float scale, float height) const;
    void model(std::string_view name, const godot::Transform3D& at, float flash = 0.0f, Tint tint = {}, float lamps = 1.0f, float share = 0.0f, float gone = 0.0f);
    void draw(int layer, std::string_view name, Vec2 at, const Look& look);
    void glow(int layer, Vec2 at, float size, Tint tint, float alpha);
    void box(int layer, Vec2 centre, Vec2 size, float angle, Tint tint, float alpha, bool light = false);
    void line(int layer, Vec2 a, Vec2 b, float width, Tint tint, float alpha);
    void circle(int layer, Vec2 centre, float r, float width, Tint tint, float alpha, int steps = 48, float turn = 0.0f);
    void beam(Vec2 from, float heading, float length, Tint tint, float width, float alpha, float flow);
    void shine(Vec2 at, float height, Tint tint, float energy, float range) { glows_.push_back({at, height, tint, energy, range}); }

    void step(const shooter::PlayerInput& input);
    void new_flight();
    void paint();
    void bolt(const shooter::Bullet& b, float length, float width, Tint tint, float bright, float white, float boil, float depth);
    void paint_comets(const shooter::BackgroundSim& bg);
    void paint_sky(const shooter::BackgroundSim& bg);
    void paint_blasts();
    void paint_blast_light();
    void paint_enemies();
    void paint_trade(const shooter::Enemy& e);
    void paint_squad();
    void paint_ship();
    void paint_specials();
    void paint_rail_lance(const shooter::World::Specials& sp, float side, float wide, float strength);
    void paint_pickups();
    void paint_shots();
    void paint_marks();
    void place_lights();

    // ---- missions.cpp
    void ship_bar(Vec2 at, float width, float left);
    void gauge(Vec2 centre, Vec2 size, float left, Tint tint);
    void streak(int layer, Vec2 centre, Vec2 size, Tint tint, float alpha, float height);
    void disc(int layer, Vec2 at, float r, Tint tint, float alpha);
    void cone(int layer, Vec2 from, Vec2 to, float half, Tint tint, float alpha);
    void chevron(int layer, Vec2 tip, Vec2 way, float half, float deep, float width, Tint tint, float alpha);
    /// Words on the field, with their middle at `centre`, in letters of 5 x 7 dots of `pixel` units.
    void write(int layer, std::string_view words, Vec2 centre, float pixel, Tint tint, float alpha);
    /// The flame of an engine at `at` of the ship that is posed like `ship`.
    void jet(const godot::Transform3D& ship, Vec2 at, float wide, float length, Tint tint, float strength = 1.0f);
    [[nodiscard]] godot::Transform3D tumbling(Vec2 at, float turns, float scale, float height, std::uint32_t own) const;
    void weld(Vec2 at, float size);
    void paint_star_rush(float burn);
    void paint_crates();
    void paint_dock();
    void paint_mission_ground();
    void paint_station_guns(const shooter::MissionState& m);
    void paint_show(const shooter::MissionState& m);
    void paint_show_lights(const shooter::MissionState& m);
    void paint_lane(const shooter::MissionState& m);
    void paint_lane_thing(const shooter::LaneThing& t);
    void paint_wrecks(const shooter::MissionState& m);
    void recorder(shooter::RecorderKind kind, int squadron, Vec2 at, float turns, float scale, float pale, std::uint32_t own);
    void paint_recorders(const shooter::MissionState& m);
    void paint_traffic();
    void paint_patches(const shooter::MissionState& m, bool stuck);
    void paint_sentries();
    void paint_yard(const shooter::MissionState& m);
    void paint_welder(const shooter::MissionState& m);
    void paint_loose_parts(const shooter::MissionState& m);
    void paint_boss_marks(const shooter::Boss& boss);
    void paint_boss(const shooter::Boss& b);

    std::optional<shooter::Game> game_;
    Keeper keeper_;
    shooter::FixedStep steps_{shooter::World::kTickSeconds};
    shooter::PlayerInput edges_;
    shooter::StickFlick flick_;
    godot::Ref<ShooterSound> sound_;
    godot::Camera3D* camera_ = nullptr;
    godot::Vector3 eye_{0.0f, 180.0f, 45.0f};
    godot::Vector3 rest_{0.0f, 180.0f, 45.0f};  // where it is when it looks down on the field and nothing moves it
    float from_above_ = 1.0f;
    bool dives_ = false;
    godot::Ref<godot::ArrayMesh> quad_;
    std::map<std::string, Picture, std::less<>> pictures_;
    std::map<std::string, Batch, std::less<>> models_;
    std::vector<std::string> wanted_;
    std::array<std::array<Batch, 3>, 3> layers_;
    std::vector<godot::OmniLight3D*> lights_;
    std::vector<Glow> glows_;
    int most_lights_ = 40;
    std::vector<Seen> seen_;
    godot::Transform3D ship_;
    godot::Transform3D seat_;  // where it would be on the field, which is what the camera follows
    godot::Vector3 right_{1, 0, 0}, down_{0, 0, 1};  // of the camera, for what faces it
    float frame_ = 0.0f;   // how long it has been since the last
    float roll_ = 0.0f, pitch_ = 0.0f;
    float plunge_ = 0.0f;  // how far a dive tips the ship: its nose down on the way down, up on the way up
    float gauge_ = 0.0f;   // how much of the air's arc shows, from 0 to 1
    bool under_ = false;
    float level_ = 0.0f;  // how deep under the field plain marks are drawn just now
    struct Ripple {
        Vec2 at;
        float age = 0.0f;
    };
    /// An explosion as it is shown here: its fire lasts longer than the one of the game, and nothing depends on it.
    struct Blaze {
        Vec2 pos;
        float size = 40.0f;
        shooter::Blast kind = shooter::Blast::Wreck;
        std::uint32_t look = 0;
        float age = 0.0f;
        float life = 1.0f;
    };
    std::vector<Blaze> blazes_;
    /// A comet with its trail, which is still there when its head has left the sky.
    struct Trail {
        shooter::BackgroundSim::Comet comet;
        float come = 0.0f;  // how far it has flown
        float gone = 0.0f;  // for how long the game has not had it any more
    };
    std::vector<Trail> trails_;
    const shooter::BackgroundSim* sky_ = nullptr;  // whose comets they are
    godot::Vector3 far_shift_;
    std::vector<Ripple> ripples_;  // where the ship went through the field
    float jolt_ = 0.0f;
    double clock_ = 0.0;    // stands still while the run waits
    double elapsed_ = 0.0;
    std::uint64_t flights_ = 0;
    int last_hp_ = 0;
    bool demo_ = false;
    bool autopilot_ = false;  // it flew the last step
};
