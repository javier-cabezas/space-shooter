#pragma once

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/fixed_step.hpp"
#include "game/world.hpp"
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

/// One flight of the game: it runs the same World as the SDL version at the same 120 steps a second, and turns what is
/// in it into instances of 3D models, flat pictures and lights. Ten game units are one of Godot's: x goes to the right,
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
    void add_lights(int count);
    void set_sound(const godot::Ref<ShooterSound>& sound) { sound_ = sound; }
    void set_camera(godot::Camera3D* camera) { camera_ = camera; }

    // ---- flying
    void start(int64_t seed, int act);
    /// Again from the act that the last flight reached.
    void retry_act(int64_t seed);
    void stop();
    void set_demo(bool on) { demo_ = on; }
    void set_waiting(bool on) { waiting_ = on; }
    /// Moves on by `delta` seconds. `axes` is where the sticks are (move x and y, aim x and y), and the point that the mouse
    /// aims at with whether it does. `held` and `pressed` have a bit for each button (see Button).
    void advance(double delta, const godot::PackedFloat32Array& axes, int held, int pressed);
    /// What the scenes want to know of it.
    [[nodiscard]] godot::Dictionary state() const;
    [[nodiscard]] godot::Transform3D ship_transform() const { return ship_; }
    /// How hard things have just been shaken, and forgets it.
    [[nodiscard]] float take_jolt();

    enum Button { Fire = 1, Special = 2, Bomb = 4, Left = 8, Right = 16, Up = 32, Down = 64, SpecialReleased = 128 };

    [[nodiscard]] const shooter::World* world() const { return world_ ? &*world_ : nullptr; }
    [[nodiscard]] const Picture* picture(std::string_view name) const;
    [[nodiscard]] double clock() const { return clock_; }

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
        godot::PackedFloat32Array data;
    };
    struct Look {
        Vec2 scale{1.0f, 1.0f};
        float angle = 0.0f;
        Tint tint{};
        float alpha = 1.0f;
        bool light = true;    // added, instead of covering what is behind it
        bool facing = false;  // it faces the camera instead of lying on the field
        float height = 0.0f;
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
    [[nodiscard]] godot::Transform3D pose(Vec2 p, float heading, float bank, float pitch, float scale, float height) const;
    void model(std::string_view name, const godot::Transform3D& at, float flash = 0.0f, Tint tint = {}, float lamps = 1.0f);
    void draw(int layer, std::string_view name, Vec2 at, const Look& look);
    void glow(int layer, Vec2 at, float size, Tint tint, float alpha);
    void box(int layer, Vec2 centre, Vec2 size, float angle, Tint tint, float alpha, bool light = false);
    void line(int layer, Vec2 a, Vec2 b, float width, Tint tint, float alpha);
    void circle(int layer, Vec2 centre, float r, float width, Tint tint, float alpha, int steps = 48);
    void beam(Vec2 from, float heading, float length, Tint tint, float width, float alpha, float flow);
    void shine(Vec2 at, float height, Tint tint, float energy, float range) { glows_.push_back({at, height, tint, energy, range}); }

    void step(const shooter::PlayerInput& input);
    void begin(int64_t seed);
    void hold_fire();
    void paint();
    void paint_sky();
    void paint_blasts();
    void paint_blast_light();
    void paint_enemies();
    void paint_squad();
    void paint_ship();
    void paint_pickups();
    void paint_shots();
    void paint_marks();
    void place_lights();

    std::optional<shooter::World> world_;
    std::optional<shooter::World::Checkpoint> reached_;
    shooter::FixedStep steps_{shooter::World::kTickSeconds};
    shooter::PlayerInput edges_;
    godot::Ref<ShooterSound> sound_;
    godot::Camera3D* camera_ = nullptr;
    godot::Ref<godot::ArrayMesh> quad_;
    std::map<std::string, Picture, std::less<>> pictures_;
    std::map<std::string, Batch, std::less<>> models_;
    std::array<std::array<Batch, 4>, 3> layers_;
    std::vector<godot::OmniLight3D*> lights_;
    std::vector<Glow> glows_;
    std::vector<Seen> seen_;
    godot::Transform3D ship_;
    godot::Vector3 right_{1, 0, 0}, down_{0, 0, 1};  // of the camera, for what faces it
    float frame_ = 0.0f;   // how long it has been since the last
    float roll_ = 0.0f, pitch_ = 0.0f;
    float jolt_ = 0.0f;
    double clock_ = 0.0;
    std::uint64_t flights_ = 0;
    int last_hp_ = 0;
    bool demo_ = false;
    bool waiting_ = false;
};
