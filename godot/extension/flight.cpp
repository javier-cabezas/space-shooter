#include "flight.hpp"

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include <algorithm>
#include <cmath>
#include <format>

#include "draw.hpp"
#include "game/demo_pilot.hpp"

using namespace godot;
using namespace shooter;

namespace {

constexpr Tint kDeep{0.62f, 0.8f, 1.2f};  // how the cold down there colours what is under the field
constexpr Tint kCold{0.45f, 0.75f, 1.0f};
constexpr float kRippleSeconds = 0.8f;    // that the field shows where the ship went through it

/// From 0 to 1, slow at both ends.
constexpr float smooth(float t) {
    return t * t * (3.0f - 2.0f * t);
}

constexpr Tint kHot{1.0f, 0.92f, 0.75f};
constexpr Tint kGold{1.0f, 0.78f, 0.25f};
constexpr Tint kTeal{0.35f, 0.95f, 0.95f};
constexpr std::array<std::string_view, 5> kPieces{"debris_plate", "debris_wing", "debris_strut", "debris_rock", "debris_shard"};
constexpr Tint kHologram{0.75f, 0.55f, 1.0f};  // the Wisp's decoy and afterimages

/// An engine of a ship, from its middle, and how wide its flame is.
struct Engine {
    Vec2 at;
    float wide;
};
std::span<const Engine> engines(Hull hull) {
    static constexpr std::array kLance{Engine{{-7.6f, 25.4f}, 0.27f}, Engine{{7.6f, 25.4f}, 0.27f}};
    static constexpr std::array kAegis{Engine{{-20.2f, 26.0f}, 0.30f}, Engine{{0.0f, 25.0f}, 0.34f}, Engine{{20.2f, 26.0f}, 0.30f}};
    static constexpr std::array kWisp{Engine{{-6.8f, 22.0f}, 0.24f}, Engine{{6.8f, 22.0f}, 0.24f}};
    switch (hull) {
        case Hull::Lance: return kLance;
        case Hull::Aegis: return kAegis;
        case Hull::Wisp: return kWisp;
    }
    return {};
}

Tint accent_of(Hull hull) {
    switch (hull) {
        case Hull::Lance: return {0.4f, 0.65f, 1.0f};
        case Hull::Aegis: return {1.0f, 0.72f, 0.32f};
        case Hull::Wisp: return {0.72f, 0.5f, 1.0f};
    }
    return {};
}

/// In the order of kTrails.
constexpr std::array<Tint, kTrails.size()> kTrailTints{{{1.0f, 0.60f, 0.24f}, {0.38f, 0.66f, 1.0f}, {0.38f, 1.0f, 0.52f}, {0.74f, 0.44f, 1.0f}}};

Tint mix(Tint a, Tint b, float t) { return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t)}; }
float fading(float t) { return (1.0f - t) * (1.0f - t); }

// How bright a star that blows up is, from the start to the end of it.
float nova_light(float p) {
    const float flash = p < 0.08f ? p / 0.08f : std::exp(-(p - 0.08f) * 2.0f);
    return flash * std::clamp((1.0f - p) / 0.4f, 0.0f, 1.0f);
}

Tint tint_of(SparkHue hue) {
    switch (hue) {
        case SparkHue::Fire: return {1.0f, 0.58f, 0.2f};
        case SparkHue::Blue: return {0.4f, 0.68f, 1.0f};
        case SparkHue::Amber: return {1.0f, 0.7f, 0.25f};
        case SparkHue::Violet: return {0.74f, 0.45f, 1.0f};
        case SparkHue::Cyan: return {0.35f, 0.88f, 1.0f};
        case SparkHue::Green: return {0.4f, 1.0f, 0.55f};
        case SparkHue::Pink: return {1.0f, 0.24f, 0.22f};  // the enemy's bolts
    }
    return {};
}

Tint tint_of(PowerUpKind kind) {
    const auto& c = power_up_spec(kind).color;
    return {static_cast<float>(c[0]) / 255.0f, static_cast<float>(c[1]) / 255.0f, static_cast<float>(c[2]) / 255.0f};
}

}  // namespace

// ---------------------------------------------------------------- setting up

ShooterFlight::ShooterFlight() {
    // A square lying on the field, one unit across.
    PackedVector3Array at;
    PackedVector2Array uv;
    for (const int corner : {0, 1, 2, 0, 2, 3}) {
        const float x = corner == 1 || corner == 2 ? 1.0f : 0.0f;
        const float y = corner >= 2 ? 1.0f : 0.0f;
        at.push_back({x - 0.5f, 0.0f, y - 0.5f});
        uv.push_back({x, y});
    }
    Array arrays;
    arrays.resize(Mesh::ARRAY_MAX);
    arrays[Mesh::ARRAY_VERTEX] = at;
    arrays[Mesh::ARRAY_TEX_UV] = uv;
    quad_.instantiate();
    quad_->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
}

ShooterFlight::~ShooterFlight() { clear_batches(); }

void ShooterFlight::clear_batches() {
    RenderingServer* server = RenderingServer::get_singleton();
    if (server == nullptr) {
        return;
    }
    const auto drop = [&](Batch& b) {
        for (RID& rid : std::array<std::reference_wrapper<RID>, 2>{b.instance, b.multimesh}) {
            if (rid.is_valid()) {
                server->free_rid(rid);
                rid = RID();
            }
        }
    };
    for (auto& [name, batch] : models_) {
        drop(batch);
    }
    for (auto& layer : layers_) {
        for (Batch& batch : layer) {
            drop(batch);
        }
    }
}

void ShooterFlight::make_batch(Batch& b, const Ref<Mesh>& mesh, int most, bool shadows) {
    ERR_FAIL_COND_MSG(mesh.is_null() || !is_inside_tree(), "A batch needs a mesh, and a flight that is in the scene.");
    ERR_FAIL_COND_MSG(b.multimesh.is_valid(), "This batch has been made before.");
    RenderingServer* server = RenderingServer::get_singleton();
    b.mesh = mesh;
    b.most = most;
    b.multimesh = server->multimesh_create();
    server->multimesh_allocate_data(b.multimesh, most, RenderingServer::MULTIMESH_TRANSFORM_3D, true, true);
    server->multimesh_set_mesh(b.multimesh, mesh->get_rid());
    server->multimesh_set_visible_instances(b.multimesh, 0);
    b.instance = server->instance_create2(b.multimesh, get_world_3d()->get_scenario());
    AABB box = mesh->get_aabb();
    if (const AABB own = mesh->call("get_custom_aabb"); own.has_volume()) {
        box = own;  // what its shader makes of it
    }
    b.reach = static_cast<float>(box.position.abs().max(box.get_end().abs()).length());
    server->instance_geometry_set_cast_shadows_setting(
        b.instance, shadows ? RenderingServer::SHADOW_CASTING_SETTING_ON : RenderingServer::SHADOW_CASTING_SETTING_OFF);
    b.data.resize(most * 20);
    b.data.fill(0.0f);
}

void ShooterFlight::warm() {
    for (auto& [name, batch] : models_) {
        batch.fresh = 3;
    }
    for (auto& layer : layers_) {
        for (Batch& batch : layer) {
            batch.fresh = 3;
        }
    }
}

Dictionary ShooterFlight::batches() const {
    Dictionary d;
    for (const auto& [name, batch] : models_) {
        if (batch.count > 0) {
            d[String(name.c_str())] = batch.count;
        }
    }
    for (std::size_t layer = 0; layer < layers_.size(); ++layer) {
        for (std::size_t i = 0; i < layers_[layer].size(); ++i) {
            if (layers_[layer][i].count > 0) {
                d[String(std::format("pictures {} {}", layer, i).c_str())] = layers_[layer][i].count;
            }
        }
    }
    d["lights"] = std::min({static_cast<int64_t>(glows_.size()), static_cast<int64_t>(lights_.size()), static_cast<int64_t>(most_lights_)});
    return d;
}

void ShooterFlight::leave_out(const String& batch, bool out) {
    const auto set = [&](const Batch& b) {
        if (b.multimesh.is_valid()) {
            RenderingServer::get_singleton()->multimesh_set_visible_instances(b.multimesh, out ? 0 : b.count);
        }
    };
    if (batch == "lights") {
        for (std::size_t i = 0; i < lights_.size(); ++i) {
            lights_[i]->set_visible(!out && i < glows_.size() && static_cast<int>(i) < most_lights_);
        }
        return;
    }
    if (const auto it = models_.find(std::string_view(batch.utf8().get_data())); it != models_.end()) {
        set(it->second);
        return;
    }
    for (std::size_t layer = 0; layer < layers_.size(); ++layer) {
        for (std::size_t i = 0; i < layers_[layer].size(); ++i) {
            if (batch == String(std::format("pictures {} {}", layer, i).c_str())) {
                set(layers_[layer][i]);
            }
        }
    }
}

void ShooterFlight::load_pictures(const String& manifest, const Array& sizes) {
    const PackedStringArray lines = FileAccess::get_file_as_string(manifest).split("\n", false);
    for (const String& line : lines) {
        const PackedStringArray part = line.split(" ", false);
        if (part.size() != 7) {
            continue;
        }
        const int texture = static_cast<int>(part[0].to_int());
        ERR_CONTINUE_MSG(texture < 0 || texture >= std::min<int>(static_cast<int>(sizes.size()), 3), "There is no such sheet of pictures.");
        const Vector2 size = sizes[texture];
        const auto n = [&](int i) { return static_cast<float>(part[i].to_float()); };
        const auto sx = static_cast<float>(size.x);
        const auto sy = static_cast<float>(size.y);
        pictures_[part[1].utf8().get_data()] = {texture, n(2) / sx, n(3) / sy, n(4) / sx, n(5) / sy, n(4) / n(6), n(5) / n(6)};
    }
}

void ShooterFlight::add_layer(int layer, int texture, const Ref<Material>& material) {
    ERR_FAIL_INDEX(layer, static_cast<int>(layers_.size()));
    ERR_FAIL_INDEX(texture, static_cast<int>(layers_[0].size()));
    Batch& b = layers_[static_cast<std::size_t>(layer)][static_cast<std::size_t>(texture)];
    Ref<ArrayMesh> mesh = quad_->duplicate();
    mesh->surface_set_material(0, material);
    make_batch(b, mesh, texture == 0 ? 2048 : 256, false);
}

void ShooterFlight::add_model(const String& name, const Ref<Mesh>& mesh, int most, bool shadows) {
    ERR_FAIL_COND_MSG(mesh.is_null(), "a model has no mesh: " + name);
    make_batch(models_[name.utf8().get_data()], mesh, most, shadows);
}

PackedStringArray ShooterFlight::take_wanted() {
    PackedStringArray names;
    for (const std::string& name : std::exchange(wanted_, {})) {
        names.push_back(String::utf8(name.c_str()));
    }
    return names;
}

void ShooterFlight::add_lights(int count) {
    for (int i = 0; i < count; ++i) {
        OmniLight3D* light = memnew(OmniLight3D);
        light->set_visible(false);
        light->set_shadow(false);
        light->set_param(Light3D::PARAM_SPECULAR, 1.6f);
        light->set_param(Light3D::PARAM_ATTENUATION, 1.0f);
        add_child(light);
        lights_.push_back(light);
    }
}

const Picture* ShooterFlight::picture(std::string_view name) const {
    const auto it = pictures_.find(name);
    return it == pictures_.end() ? nullptr : &it->second;
}

// ---------------------------------------------------------------- flying

void ShooterFlight::open(const Dictionary& options) {
    const auto text = [&](const char* key) { return std::string(String(options.get(key, "")).utf8().get_data()); };
    const auto number = [&](const char* key, int64_t other) { return static_cast<int64_t>(options.get(key, other)); };
    demo_ = options.get("demo", false);
    dives_ = options.get("dives", false);
    keeper_.open(options.get("keep", false));
    Game::Options o;
    o.seed = static_cast<std::uint64_t>(number("seed", 1));
    o.start_mission = find_mission(text("mission"));
    o.start_hull = parse_hull(text("hull"));
    // With both --demo and --keep the autopilot flies for a pilot, who goes through the menus first.
    const bool pilots = options.get("keep", false);
    if (!o.start_hull && !pilots && (demo_ || o.start_mission != nullptr || number("wave", 1) > 1)) {
        o.start_hull = Hull::Lance;
    }
    o.auto_restart = demo_ && !pilots;
    if (o.start_mission != nullptr) {
        o.start_act = std::clamp(static_cast<int>(number("act", 0)), 0, static_cast<int>(o.start_mission->acts.size()) - 1);
    }
    o.start_wave = pilots ? 1 : static_cast<int>(number("wave", 1));  // a pilot's own runs start at the first
    o.settings = keeper_.settings();
    o.settings.fullscreen = o.settings.fullscreen || static_cast<bool>(options.get("full", false));
    if (const auto graphics = number("graphics", -1); graphics >= 0 && graphics <= static_cast<int64_t>(Settings::Graphics::High)) {
        o.settings.graphics = static_cast<Settings::Graphics>(graphics);
    }
    o.roster = keeper_.roster();
    o.graphics = true;
    game_.emplace(o);
    sky_ = nullptr;
    keeper_.follow(*game_);
    steps_ = FixedStep(World::kTickSeconds);
    edges_ = {};
    autopilot_ = false;
    flights_ = 0;
    if (game_->has_world()) {
        new_flight();
    }
}

void ShooterFlight::close() {
    if (game_) {
        game_->bank_salvage();
        keeper_.keep(*game_, true);
    }
}

void ShooterFlight::new_flight() {
    game_->world().set_dives(dives_);
    game_->world().set_vacuum(true);
    flights_ = game_->flights();
    seen_.clear();
    roll_ = pitch_ = jolt_ = plunge_ = gauge_ = 0.0f;
    under_ = false;
    ripples_.clear();
    blazes_.clear();
    trails_.clear();  // the next flight has its sky at the same place in memory
    last_hp_ = game_->world().player().hp();
}

void ShooterFlight::pause() {
    if (game_ && game_->pause()) {
        edges_ = {};  // no press from before may go on with it at once
    }
}

void ShooterFlight::set_fullscreen(bool on) {
    if (game_) {
        game_->set_fullscreen(on);
    }
}

void ShooterFlight::advance(double delta, const PackedFloat32Array& axes, int held, int pressed) {
    frame_ = static_cast<float>(delta);
    elapsed_ += delta;
    if (!game_) {
        return;
    }
    PlayerInput input;
    if (axes.size() >= 9) {
        input.move = Vec2{axes[0], axes[1]}.clamped(1.0f);
        input.aim = {axes[2], axes[3]};
        if (axes[6] > 0.5f) {
            input.aim_at = Vec2{axes[4], axes[5]};
        }
        if (const Vec2 flick = flick_.update({axes[7], axes[8]}); flick.length() > 0.0f) {
            edges_.flick = flick;
        }
    }
    const auto has = [](int bits, Button b) { return (bits & b) != 0; };
    // A press that falls between two steps waits for the next.
    edges_.fire_pressed |= has(pressed, Fire);
    edges_.special_pressed |= has(pressed, Special);
    edges_.special_released |= has(pressed, SpecialReleased);
    edges_.bomb_pressed |= has(pressed, Bomb);
    edges_.left_pressed |= has(pressed, Left);
    edges_.right_pressed |= has(pressed, Right);
    edges_.up_pressed |= has(pressed, Up);
    edges_.down_pressed |= has(pressed, Down);
    edges_.pause_pressed |= has(pressed, Pause);
    edges_.back_pressed |= has(pressed, Back);
    edges_.start_pressed |= has(pressed, Start);
    edges_.cargo_pressed |= has(pressed, Cargo);
    steps_.advance(delta, [&](double) {
        PlayerInput now = std::exchange(edges_, {});
        now.move = input.move;
        now.aim = input.aim;
        now.aim_at = input.aim_at;
        now.fire = has(held, Fire);
        now.special = has(held, Special);
        now.bomb = has(held, Bomb);
        now.dive = has(held, Dive);
        step(now);
    });
    const World* w = world();
    if (w == nullptr || game_->screen() == Game::Screen::Playing || game_->screen() == Game::Screen::GameOver) {
        clock_ += delta;
    } else {
        frame_ = 0.0f;  // nothing leans or turns meanwhile
    }
    keeper_.keep(*game_, false);
    SoundFrame heard = game_->take_sounds();
    if (sound_.is_valid()) {
        sound_->set_volume(static_cast<float>(game_->settings().sound) / 100.0f, static_cast<float>(game_->settings().music) / 100.0f);
        sound_->play(heard);
    }
    paint();
}

void ShooterFlight::step(const PlayerInput& input) {
    const bool flew = game_->screen() == Game::Screen::Playing;
    if (demo_ && flew) {
        Player& p = game_->world().player();
        if (p.hp() < p.max_hp()) {
            p.heal(1);  // it is there to be looked at, so it doesn't die
        }
        PlayerInput in = demo_input(game_->world(), DemoAim::Free);
        if (!autopilot_) {  // back from a menu: its buttons are no presses left over from there
            in.fire_pressed = in.fire;
            in.special_pressed = in.special;
            in.bomb_pressed = in.bomb;
        }
        in.pause_pressed = input.pause_pressed;
        if (dives_) {
            // Under a shot that is about to hit it, and down to whatever passes below in front of it.
            const World& w = game_->world();
            const Vec2 at = p.position();
            const auto close = [&](const Bullet& b) { return !b.from_player() && (b.pos + b.vel * 0.15f - at).length() < 42.0f; };
            const auto ahead = [&](Vec2 pos) { return std::abs(pos.x - at.x) < 40.0f && pos.y < at.y && at.y - pos.y < 420.0f; };
            in.dive = std::ranges::any_of(w.bullets(), close) ||
                      std::ranges::any_of(w.enemies(), [&](const Enemy& e) { return e.deep() && e.on_screen() && ahead(e.pos); }) ||
                      (w.mission() && std::ranges::any_of(w.mission()->targets, [&](const Target& t) { return t.low && t.on_screen() && ahead(t.pos); }));
        }
        game_->tick(in);
    } else {
        game_->tick(input);
    }
    autopilot_ = demo_ && game_->screen() == Game::Screen::Playing;
    if (!game_->has_world()) {
        return;
    }
    if (game_->flights() != flights_) {
        new_flight();
    }
    if (flew || game_->screen() == Game::Screen::GameOver) {
        constexpr auto kTick = static_cast<float>(World::kTickSeconds);
        for (Blaze& b : blazes_) {
            b.age += kTick;
            b.pos.y += flew ? 14.0f * kTick : 0.0f;  // the ship flies on
        }
        std::erase_if(blazes_, [](const Blaze& b) { return b.age >= b.life; });
    }
    if (!flew) {
        last_hp_ = game_->world().player().hp();  // new plating is no hit
        return;
    }
    // What shakes the camera: what blows up, by its size, and every hit on the hull.
    const World& w = game_->world();
    for (const Explosion& x : w.explosions()) {
        if (x.age < static_cast<float>(World::kTickSeconds) * 1.5f) {  // most are a tick old by now
            if (std::ranges::none_of(blazes_, [&](const Blaze& b) { return b.look == x.look && b.size == x.size; })) {
                const bool fire = x.kind == Blast::Wreck || x.kind == Blast::Fire;
                const bool dust = x.kind == Blast::Rock || x.kind == Blast::Casing;
                blazes_.push_back({x.pos, x.size, x.kind, x.look, x.age, fire ? std::clamp(0.75f + x.size / 110.0f, 0.95f, 2.4f) : dust ? 1.1f : x.lifetime});
            }
            jolt_ = std::max(jolt_, x.kind == Blast::Bomb ? 1.0f : std::clamp((x.size - 50.0f) / 160.0f, 0.0f, 0.8f));
        }
    }
    if (w.player().hp() < last_hp_) {
        jolt_ = std::max(jolt_, 0.7f);
    }
    last_hp_ = w.player().hp();
}

float ShooterFlight::take_jolt() { return std::exchange(jolt_, 0.0f); }

Vector3 ShooterFlight::take_rumble() {
    const std::optional<World::Rumble> r = game_ ? game_->take_rumble() : std::nullopt;
    return r && !demo_ ? Vector3(r->low, r->high, r->seconds) : Vector3();
}

Dictionary ShooterFlight::state() const {
    static constexpr std::array<const char*, 15> kScreens{"title", "pilots", "create", "hangar", "loadout", "cargo", "skills", "missions", "scene",
                                                          "playing", "trader", "paused", "over", "options", "controls"};
    Dictionary d;
    d["graphics"] = static_cast<int>(Settings{}.graphics);
    d["flying"] = false;
    d["screen"] = "";
    if (!game_) {
        return d;
    }
    const World* seen = world();
    d["screen"] = kScreens[static_cast<std::size_t>(game_->screen())];
    d["quit"] = game_->quit_requested();
    d["fullscreen"] = game_->settings().fullscreen;
    d["graphics"] = static_cast<int>(game_->settings().graphics);
    d["flights"] = static_cast<int64_t>(game_->flights());
    const BackgroundSim& bg = seen != nullptr ? seen->background() : game_->menu_background();
    d["scroll"] = Vector3(bg.scroll(0), bg.scroll(1), bg.scroll(2));
    d["planet"] = Vector3(bg.planet_position().x, bg.planet_position().y, bg.planet_scale());
    d["planet_kind"] = bg.planet();
    d["sky"] = Vector3(bg.sky()[0], bg.sky()[1], bg.sky()[2]);
    d["clock"] = clock_;
    // The light of the brightest star that is blowing up: which side of the field it comes from, and how strong it is.
    Vector3 nova;
    for (const auto& n : bg.supernovae()) {
        if (const float flash = nova_light(n.progress()); flash > nova.z) {
            nova = Vector3(n.pos.x / World::kWidth - 0.5f, n.pos.y / World::kHeight - 0.5f, flash);
        }
    }
    d["nova"] = nova;
    if (seen == nullptr) {
        return d;
    }
    const World& w = *seen;
    const Player& p = w.player();
    d["flying"] = true;
    d["at"] = Vector2(p.position().x, p.position().y);
    d["facing"] = p.facing();
    d["alive"] = p.alive();
    d["hull"] = p.hp();
    d["won"] = w.mission_won();
    d["finished"] = w.run_finished();
    d["ending"] = w.ending();
    d["time"] = w.run_time();
    d["score"] = static_cast<int64_t>(w.score());
    d["depth"] = w.dive().depth;
    d["duel"] = dives_ && std::ranges::any_of(w.enemies(), [](const Enemy& e) { return e.kind == EnemyKind::Captain && !e.dead && e.pos.y > 0.0f; });
    d["flash"] = std::clamp(w.bomb_flash() / World::kBombFlashSeconds, 0.0f, 1.0f);
    d["wave"] = w.wave().number;
    d["boss"] = w.boss().has_value();
    d["act"] = 0;
    d["lost"] = w.game_over() && !w.mission_won();
    d["won_age"] = 0.0f;
    if (const auto& m = w.mission()) {
        d["act"] = m->act;
        d["lost"] = !w.mission_won() && (m->outcome == MissionState::Outcome::Lost || w.game_over());
        d["won_age"] = m->won_age();
    }
    return d;
}

// ---------------------------------------------------------------- what is drawn with

Vector3 ShooterFlight::place(Vec2 p, float height) {
    return {(p.x - World::kWidth * 0.5f) * kUnit, height * kUnit, (p.y - World::kHeight * 0.5f) * kUnit};
}

Transform3D ShooterFlight::pose(Vec2 p, float heading, float bank, float pitch, float scale, float height) const {
    // The models have their nose along -z. A bank to the right puts the right wing down.
    const Basis turned = Basis(Vector3(0, 1, 0), -heading) * Basis(Vector3(1, 0, 0), pitch) * Basis(Vector3(0, 0, 1), -bank);
    return {turned.scaled_local(Vector3(scale, scale, scale)), place(p, height)};
}

Vector3 ShooterFlight::sunk(Vector3 at, float depth) const {
    if (depth <= 0.0f) {
        return at;
    }
    const Vector3 away = (at - eye_) / std::max(eye_.y - at.y, 1.0f);
    return at + Vector3(0, -1, 0).lerp(away, from_above_) * (depth * (14.0f + 31.0f * from_above_));
}

void ShooterFlight::push(Batch& b, const Transform3D& at, const std::array<float, 4>& colour, const std::array<float, 4>& custom) {
    if (b.count >= b.most) {
        return;
    }
    float* to = b.data.ptrw() + static_cast<std::ptrdiff_t>(b.count) * 20;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            *to++ = static_cast<float>(at.basis.rows[row][column]);
        }
        *to++ = static_cast<float>(at.origin[row]);
    }
    to = std::ranges::copy(colour, to).out;
    std::ranges::copy(custom, to);
    const auto wide = static_cast<real_t>(b.reach) * std::max({at.basis.get_column(0).length(), at.basis.get_column(1).length(), at.basis.get_column(2).length()});
    const Vector3 around(wide, wide, wide);
    b.low = b.count == 0 ? at.origin - around : b.low.min(at.origin - around);
    b.high = b.count == 0 ? at.origin + around : b.high.max(at.origin + around);
    ++b.count;
}

void ShooterFlight::upload(Batch& b) {
    if (!b.multimesh.is_valid()) {
        return;
    }
    RenderingServer* server = RenderingServer::get_singleton();
    if (b.fresh > 0) {
        --b.fresh;
        if (b.count == 0) {
            push(b, {Basis().scaled(Vector3(1, 1, 1) * 1e-4f), eye_ + right_.cross(down_) * 30.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f, 0.0f});
        }
    }
    if (b.count > 0) {
        server->multimesh_set_buffer(b.multimesh, b.data);
        // Where they are: it is not drawn when none is in view, and in less detail the farther off the nearest is.
        server->instance_set_custom_aabb(b.instance, AABB(b.low, b.high - b.low));
    }
    server->instance_set_visible(b.instance, b.count > 0);
    server->multimesh_set_visible_instances(b.multimesh, b.count);
}

void ShooterFlight::model(std::string_view name, const Transform3D& at, float flash, Tint tint, float lamps, float share, float gone) {
    auto it = models_.find(name);
    if (it == models_.end()) {
        it = models_.emplace(std::string(name), Batch{}).first;  // without a mesh it has room for none
        wanted_.emplace_back(name);
    }
    push(it->second, at, {tint.r, tint.g, tint.b, 1.0f}, {flash, lamps, share, gone});
}

void ShooterFlight::draw(int layer, std::string_view name, Vec2 at, const Look& look) {
    const Picture* p = picture(name);
    if (p == nullptr || look.alpha <= 0.0f) {
        return;
    }
    const float w = p->w * look.scale.x * kUnit;
    const float h = p->h * look.scale.y * kUnit;
    const Vector3 right = look.facing ? right_ : Vector3(1, 0, 0);
    const Vector3 down = look.facing ? down_ : Vector3(0, 0, 1);
    const float c = std::cos(look.angle);
    const float s = std::sin(look.angle);
    const Vector3 x = (right * c + down * s) * w;
    const Vector3 z = (down * c - right * s) * h;
    push(layers_[static_cast<std::size_t>(layer)][static_cast<std::size_t>(p->texture)],
         {Basis(x, right.cross(down) * -1.0f, z), sunk(place(at, look.height), look.depth)},
         {look.tint.r, look.tint.g, look.tint.b, std::min(look.alpha, 1.0f) + (look.light ? 2.0f : 0.0f)}, {p->u, p->v, p->du, p->dv});
}

void ShooterFlight::glow(int layer, Vec2 at, float size, Tint tint, float alpha) {
    draw(layer, "glow", at, {.scale = both(size / 24.0f), .tint = tint, .alpha = alpha, .facing = true});
}

void ShooterFlight::box(int layer, Vec2 centre, Vec2 size, float angle, Tint tint, float alpha, bool light) {
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    const Vector3 x = Vector3(c, 0, s) * size.x * kUnit;
    const Vector3 z = Vector3(-s, 0, c) * size.y * kUnit;
    // No picture: a plain colour.
    push(layers_[static_cast<std::size_t>(layer)][0], {Basis(x, Vector3(0, 1, 0), z), sunk(place(centre), level_)},
         {tint.r, tint.g, tint.b, alpha + (light ? 2.0f : 0.0f)}, {0.0f, 0.0f, 0.0f, 0.0f});
}

void ShooterFlight::line(int layer, Vec2 a, Vec2 b, float width, Tint tint, float alpha) {
    box(layer, (a + b) * 0.5f, {width, (b - a).length() + width * 0.5f}, heading_of(b - a), tint, alpha);
}

void ShooterFlight::circle(int layer, Vec2 centre, float r, float width, Tint tint, float alpha, int steps, float turn) {
    for (int i = 0; i < steps; ++i) {
        const float a = turn + 2.0f * kPi * static_cast<float>(i) / static_cast<float>(steps);
        box(layer, centre + from_angle(a, r), {2.0f * r * std::tan(kPi / static_cast<float>(steps)), width}, a, tint, alpha);
    }
}

void ShooterFlight::beam(Vec2 from, float heading, float length, Tint tint, float width, float alpha, float flow) {
    const Vec2 ahead = from_angle(heading, 1.0f);
    const auto layer = [&](float across, Tint c, float a) {
        const float zoom = across / 6.0f;
        draw(1, "beam_core", from + ahead * (length * 0.5f), {.scale = {zoom, length / 8.0f}, .angle = heading, .tint = c, .alpha = a * alpha});
        draw(1, "beam_cap", from + ahead * (length + 4.0f * zoom), {.scale = both(zoom), .angle = heading + kPi, .tint = c, .alpha = a * alpha});
        draw(1, "beam_cap", from - ahead * (4.0f * zoom), {.scale = both(zoom), .angle = heading, .tint = c, .alpha = a * alpha});
    };
    layer(width * 3.2f, tint, 0.28f);
    layer(width * 1.35f, tint, 0.85f);
    const float zoom = width / 11.0f;
    const float tile = 64.0f * zoom;
    if (tile > 4.0f) {
        for (float at = wrap(flow, tile); at + tile < length + tile * 0.5f; at += tile) {
            draw(1, "beam_wisps", from + ahead * (at + tile * 0.5f), {.scale = both(zoom), .angle = heading, .tint = mix(tint, {}, 0.45f), .alpha = alpha});
        }
    }
    layer(width * 0.55f, {}, 1.0f);
}

// ---------------------------------------------------------------- a frame

void ShooterFlight::paint() {
    if (camera_ != nullptr) {
        const Basis b = camera_->get_global_transform().basis;
        eye_ = camera_->get_global_transform().origin;
        from_above_ = std::clamp((b.get_column(2).y - 0.69f) / 0.27f, 0.0f, 1.0f);
        right_ = b.get_column(0);
        down_ = -b.get_column(1);
    }
    for (auto& [name, batch] : models_) {
        batch.count = 0;
    }
    for (auto& layer : layers_) {
        for (Batch& batch : layer) {
            batch.count = 0;
        }
    }
    glows_.clear();

    if (game_) {
        const World* w = world();
        paint_sky(w != nullptr ? w->background() : game_->menu_background());
        if (w != nullptr) {
            const bool mission = w->mission().has_value();
            if (mission) {
                paint_mission_ground();
            }
            paint_dock();
            paint_blasts();
            paint_pickups();
            paint_crates();
            if (w->boss() && !w->game_over()) {
                paint_boss_marks(*w->boss());
            }
            if (mission) {
                paint_show_lights(*w->mission());
                paint_sentries();
            }
            paint_enemies();
            if (mission) {
                paint_traffic();
            }
            if (w->boss()) {
                paint_boss(*w->boss());
            }
            if (mission) {
                paint_squad();
            }
            paint_ship();
            paint_blast_light();
            paint_shots();
            paint_marks();
        }
    }

    for (auto& [name, batch] : models_) {
        upload(batch);
    }
    for (auto& layer : layers_) {
        for (Batch& batch : layer) {
            upload(batch);
        }
    }
    place_lights();
}

void ShooterFlight::place_lights() {
    // The strongest first: there are only so many.
    std::ranges::sort(glows_, std::ranges::greater{}, [](const Glow& g) { return g.energy * g.range; });
    for (std::size_t i = 0; i < lights_.size(); ++i) {
        OmniLight3D* light = lights_[i];
        const bool on = i < glows_.size() && static_cast<int>(i) < most_lights_;
        light->set_visible(on);
        if (on) {
            const Glow& g = glows_[i];
            light->set_position(place(g.at, g.height));
            light->set_color(Color(g.tint.r, g.tint.g, g.tint.b));
            light->set_param(Light3D::PARAM_ENERGY, g.energy);
            light->set_param(Light3D::PARAM_RANGE, g.range * kUnit);
        }
    }
}

void ShooterFlight::paint_comets(const BackgroundSim& bg) {
    if (sky_ != &bg) {
        sky_ = &bg;
        trails_.clear();
    }
    for (Trail& t : trails_) {
        t.gone += frame_;
    }
    for (const auto& c : bg.comets()) {
        // They have no number, but no two of them fly alike.
        auto it = std::ranges::find_if(trails_, [&](const Trail& t) { return t.comet.vel == c.vel && t.comet.scale == c.scale; });
        if (it == trails_.end()) {
            trails_.push_back({});
            it = trails_.end() - 1;
        }
        it->come += (c.pos - it->comet.pos).length();
        if (it->comet.vel != c.vel) {
            it->come = 5000.0f;  // it has been on its way for long
        }
        it->comet = c;
        it->gone = 0.0f;
    }
    std::erase_if(trails_, [](const Trail& t) { return t.gone > 11.0f; });
    for (Trail& t : trails_) {
        if (t.gone > 0.0f) {
            t.comet.pos += t.comet.vel * frame_;
            t.come += t.comet.vel.length() * frame_;
        }
        // Behind the planet, where the resting camera sees it at its place on the field. Its trail is what it let go of in
        // the last seconds, and lies along the way it came.
        constexpr float kDepth = 150.0f;
        constexpr float kSeconds = 11.0f;
        const float zoom = 1.0f + kDepth / rest_.y;
        const float length = t.comet.vel.length() * kSeconds;
        const Vector3 at = place(t.comet.pos);
        const Vector3 behind = at + (at - rest_) * (kDepth / rest_.y) + far_shift_;
        const Vector3 back = Vector3(-t.comet.vel.x, 0.0f, -t.comet.vel.y).normalized();
        const Vector3 side = Vector3(0, 1, 0).cross(back);
        const float coma = 52.0f * t.comet.scale / length;
        const float left = std::clamp(1.0f - t.gone / kSeconds, 0.0f, 1.0f);
        model("comet", {Basis(side, back.cross(side), back).scaled_local(Vector3(1, 1, 1) * (length * kUnit * zoom)), behind}, t.comet.scale * 40.0f,
              {coma, 1.0f, 1.0f}, t.come / length, 1.0f, left);
    }
}

void ShooterFlight::paint_sky(const BackgroundSim& bg) {
    for (const auto& n : bg.supernovae()) {
        const float p = n.progress();
        const float light = nova_light(p);
        const float size = (60.0f + 240.0f * std::sqrt(p)) / 240.0f * 1.7f;  // it is behind the planet, so it looks smaller
        const float at = p * 9.0f;
        const Vec2 there = n.pos + Vec2{static_cast<float>(far_shift_.x), static_cast<float>(far_shift_.z)} * (1.0f / kUnit);
        const float low = -1350.0f + static_cast<float>(far_shift_.y) / kUnit;
        const int frame = std::clamp(static_cast<int>(at), 0, 9);
        const float t = at - static_cast<float>(frame);
        draw(0, std::format("nova_{}", frame), there, {.scale = both(size), .alpha = light * (1.0f - t), .height = low});
        draw(0, std::format("nova_{}", std::min(frame + 1, 9)), there, {.scale = both(size), .alpha = light * t, .height = low});
    }
    paint_comets(bg);
    for (const auto& a : bg.asteroids()) {
        if (a.hp > 0.0f) {
            const float roll = 0.6f * std::sin(a.scale * 90.0f);
            const Basis tumble = Basis(Vector3(0, 1, 0), roll) * Basis(Vector3(0, 0, 1), -a.angle);
            model(a.variant == 0 ? "asteroid_a" : "asteroid_b", {tumble.scaled_local(Vector3(1, 1, 1) * a.scale), place(a.pos)});
        }
    }
}

void ShooterFlight::paint_blasts() {
    const Effects& fx = world()->effects();
    for (const Smoke& s : fx.smoke()) {
        // There is no smoke without air: what a missile leaves behind glows for a moment and is gone.
        const float t = std::min(s.age / 0.28f, 1.0f);
        glow(0, s.pos, 11.0f + 9.0f * t, mix({1.0f, 0.62f, 0.28f}, {0.75f, 0.14f, 0.03f}, t), 0.42f * fading(t));
    }
    for (const Blaze& x : blazes_) {
        const float t = std::clamp(x.age / x.life, 0.0f, 1.0f);
        const auto own = static_cast<float>(x.look % 997U);
        const auto burst = [&](std::string_view part, const Basis& turned, float across, Tint tint, float age, float dust, float bright) {
            model(part, {turned.scaled_local(Vector3(1, 1, 1) * (across * 0.5f * kUnit)), place(x.pos, 3.0f)}, age, tint, own, dust, bright);
        };
        if (x.kind == Blast::Wreck || x.kind == Blast::Fire || x.kind == Blast::Shell) {
            const bool big = x.size >= 60.0f;
            const float hot = fading(std::min(t * 1.5f, 1.0f));
            glow(0, x.pos, x.size * 3.4f, {1.0f, 0.40f, 0.11f}, 0.36f * hot);
            burst("burst", {}, x.size * (big ? 3.0f : 2.6f), {}, t, 0.0f, 1.0f);
            burst("spray", {}, x.size * 2.9f, {}, t, 0.0f, 1.0f);
            if (big) {
                const Vector3 lean(scatter(x.look) - 0.5f, 0.0f, scatter(x.look + 1) - 0.5f);
                const float past = std::min(x.age / (0.55f + x.size * 0.0022f), 1.0f);
                if (past < 1.0f && lean.length() > 0.01f) {
                    burst("shock", Basis(lean.normalized(), 0.45f), x.size * 5.2f, {}, past, 0.0f, 1.0f);
                }
            }
            // It lights the hulls around it: white at first, and then as the fire does. It flickers as the charges go off.
            // The light is above them, for it to fall on their decks and not only on their edges.
            const float flash = std::clamp(1.0f - x.age / 0.16f, 0.0f, 1.0f);
            const float flicker = 0.85f + 0.15f * std::sin(x.age * 70.0f + own);
            shine(x.pos, 45.0f + x.size * 0.35f, mix({1.0f, 0.50f, 0.18f}, {1.0f, 0.90f, 0.76f}, flash),
                  std::clamp(x.size * 1.1f, 40.0f, 110.0f) * (std::sqrt(hot) * flicker * 0.8f + flash), x.size * 3.2f + 190.0f);
        } else if (x.kind == Blast::Rock || x.kind == Blast::Casing) {
            burst("burst", {}, x.size * 2.2f, {0.60f, 0.46f, 0.34f}, t, 1.0f, 0.5f);
        } else if (x.kind != Blast::Bomb) {
            shine(x.pos, 16.0f, tint_of(spark_hue(x.kind)), 16.0f * fading(t), x.size * 2.6f + 140.0f);
        } else {
            shine(x.pos, 60.0f, kHot, 20.0f * fading(t), 900.0f);
        }
    }
    for (const Debris& d : fx.debris()) {
        // The game only tumbles them on the field. Here each also flies up or down, and turns about an axis of its own.
        const auto own = static_cast<std::uint32_t>(std::abs(d.spin) * 8191.0f) + static_cast<std::uint32_t>(d.size * 65521.0f);
        const Vector3 axis = Vector3(scatter(own) - 0.5f, scatter(own + 1) - 0.5f, scatter(own + 2) - 0.5f).normalized();
        const float climb = (scatter(own + 3) - 0.35f) * 110.0f * d.age;
        const float burning = std::clamp(1.0f - d.age / 0.45f, 0.0f, 1.0f);
        const float left = std::clamp((1.0f - d.age / d.lifetime) * 3.0f, 0.0f, 1.0f);  // they can't fade, so they shrink
        if (d.piece != Debris::Piece::Rock && d.piece != Debris::Piece::Shard) {
            draw(1, "glow", d.pos, {.scale = both(15.0f * d.size / 24.0f), .tint = {1.0f, 0.45f, 0.14f}, .alpha = 0.7f * burning, .facing = true, .height = climb});
            // It burns as it goes, and its fire stays behind it.
            const float hot = std::clamp(1.0f - d.age / (0.75f * d.lifetime), 0.0f, 1.0f);
            for (int i = 1; i <= 5; ++i) {
                const float ago = static_cast<float>(i) * 0.035f;
                if (ago < d.age) {
                    const float cooled = static_cast<float>(i) / 6.0f;
                    draw(1, "glow", d.pos - d.vel * ago, {.scale = both((11.0f - 6.0f * cooled) * d.size / 24.0f), .tint = mix({1.0f, 0.62f, 0.22f}, {0.8f, 0.13f, 0.03f}, cooled),
                                                          .alpha = 0.65f * hot * (1.0f - cooled), .facing = true, .height = climb * (1.0f - ago / d.age)});
                }
            }
        }
        model(kPieces[static_cast<std::size_t>(d.piece)],
              {Basis(axis, d.turns * 2.0f * kPi).scaled_local(Vector3(1, 1, 1) * d.size * left), place(d.pos, climb)});
    }
}

void ShooterFlight::paint_blast_light() {
    for (const Explosion& x : world()->explosions()) {
        const float t = std::clamp(x.progress(), 0.0f, 1.0f);
        const Tint tint = tint_of(spark_hue(x.kind));
        const float turn = static_cast<float>(x.look % 628U) * 0.01f;
        const auto ring = [&](float across, float alpha) { draw(1, "ring", x.pos, {.scale = both(across / 64.0f), .angle = turn, .tint = tint, .alpha = alpha}); };
        const float flash = std::clamp(1.0f - x.age / (0.09f + x.size * 0.0009f), 0.0f, 1.0f);
        const auto star = [&](float across) {
            glow(1, x.pos, across * 1.5f, mix(tint, kHot, 0.5f), 0.9f * flash);
            draw(1, x.look % 2U == 0U ? "star_0" : "star_1", x.pos,
                 {.scale = both(across / 40.0f * (1.3f - 0.3f * flash)), .angle = turn, .tint = kHot, .alpha = flash, .facing = true});
        };
        switch (x.kind) {
            case Blast::Wreck:
            case Blast::Fire:
                // A flash that fills the eye, and the bar of light a lens makes of it.
                glow(1, x.pos, x.size * 3.6f, {1.0f, 0.74f, 0.44f}, 0.55f * flash);
                glow(1, x.pos, x.size * 1.7f, {1.0f, 0.95f, 0.88f}, flash);
                if (x.size >= 60.0f) {
                    draw(1, "streak", x.pos, {.scale = {x.size / 34.0f, x.size / 9.0f}, .angle = kPi * 0.5f, .tint = {0.72f, 0.86f, 1.0f}, .alpha = 0.8f * flash, .facing = true});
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
                glow(1, x.pos, x.size * 1.6f, tint, 0.6f * fading(t));
                ring(x.size * (0.5f + 0.9f * std::sqrt(t)), fading(t));
                ring(x.size * (0.2f + 0.8f * std::sqrt(t)), 0.6f * fading(t));
                break;
            case Blast::Bomb:
                glow(1, x.pos, x.size * 0.35f, kHot, fading(t));
                ring(x.size * t, 0.9f * (1.0f - t));
                ring(x.size * 0.72f * t, 0.5f * (1.0f - t));
                break;
        }
    }
    for (const Spark& s : world()->sparks()) {
        const float t = s.age / s.lifetime;
        const bool ember = s.hue == SparkHue::Fire;  // of an explosion: a bit that glows, and no ray
        const float length = ember ? 0.16f : std::clamp(s.vel.length() / 260.0f, 0.12f, 1.0f);
        draw(1, "streak", s.pos, {.scale = {(ember ? 0.7f : 0.55f) - 0.2f * t, 0.65f * length}, .angle = heading_of(s.vel),
                                  .tint = mix(kHot, tint_of(s.hue), std::min(t * 2.5f, 1.0f)), .alpha = 1.0f - t * t});
    }
    for (const ShotHit& h : world()->effects().hits()) {
        const float t = h.age / ShotHit::kLifetime;
        const Tint tint = tint_of(spark_hue(h.kind));
        const float size = h.size * (h.kind == BulletKind::Missile ? 1.7f : h.kind == BulletKind::Flak ? 1.25f : 1.0f);
        glow(1, h.pos, 26.0f * size, tint, 0.8f * (1.0f - t));
        draw(1, h.look % 2U == 0U ? "star_0" : "star_1", h.pos,
             {.scale = both(size * (0.38f + 0.22f * t)), .angle = static_cast<float>(h.look % 628U) * 0.01f, .tint = mix({}, tint, t), .alpha = 1.0f - t * t, .facing = true});
        if (h.kind == BulletKind::Flak || h.kind == BulletKind::Missile) {
            draw(1, "ring", h.pos, {.scale = both(size * (0.12f + 0.32f * t)), .tint = tint, .alpha = 0.8f * (1.0f - t)});
        }
        shine(h.pos, 18.0f, tint, 6.0f * (1.0f - t), 90.0f);
    }
    const Player& p = world()->player();
    for (const MuzzleFlash& f : world()->effects().flashes()) {
        const float left = 1.0f - f.age / MuzzleFlash::kLifetime;
        const Tint tint = tint_of(spark_hue(f.kind));
        if (!f.on_ship) {
            const bool big = f.kind == BulletKind::EnemyOrbBig;
            glow(1, f.at, big ? 38.0f : 26.0f, tint, 0.8f * left);
            draw(1, "star_1", f.at, {.scale = both(big ? 0.6f : 0.42f), .tint = tint, .alpha = left, .facing = true});
            shine(f.at, 10.0f, tint, 1.6f * left, 55.0f);
            continue;
        }
        if (!p.alive()) {
            continue;
        }
        const Vec2 size = f.kind == BulletKind::Flak ? Vec2{0.75f, 0.62f} : Vec2{0.42f, 0.55f};
        const float heading = p.facing() + f.heading;
        const Vec2 at = p.mount(f.at);
        const float depth = world()->dive().depth;
        draw(1, "glow", at, {.scale = both(17.0f / 24.0f), .tint = tint, .alpha = 0.55f * left, .facing = true, .depth = depth});
        draw(1, "flash", at + from_angle(heading, 15.0f * size.y - 4.0f),
             {.scale = size * (0.7f + 0.3f * left), .angle = heading, .tint = mix(tint, {}, 0.35f), .alpha = 0.9f * left, .depth = depth});
        shine(at + from_angle(heading, 12.0f), 9.0f, tint, 1.8f * left, 60.0f);
    }
}

void ShooterFlight::paint_enemies() {
    const World& w = *world();
    const auto time = static_cast<float>(clock_);
    std::vector<Seen> now;
    now.reserve(w.enemies().size());
    for (const Enemy& e : w.enemies()) {
        // They have no number to know them by, so each is the nearest of its kind a frame ago. That gives how fast it
        // moves sideways, and so how far it leans.
        const Seen* was = nullptr;
        float best = 40.0f;
        for (const Seen& s : seen_) {
            if (const float d = (s.pos - e.pos).length(); s.kind == e.kind && d < best) {
                best = d;
                was = &s;
            }
        }
        float bank = was != nullptr ? was->bank : 0.0f;
        if (was != nullptr && frame_ > 0.0f) {
            const Vec2 moved = (e.pos - was->pos) * (1.0f / frame_);
            const Vec2 ahead = e.forward();
            const float side = moved.x * -ahead.y + moved.y * ahead.x;  // to its own right
            bank += (std::clamp(side / 190.0f, -1.0f, 1.0f) * 0.75f - bank) * std::min(frame_ * 7.0f, 1.0f);
        }
        now.push_back({e.kind, e.pos, bank});

        const float scale = e.elite ? kEliteSize : 1.0f;
        const VariantSpec* v = variant_spec(e.variant);
        const std::string_view machine = v != nullptr && v->kind == e.kind ? v->sprite : e.kind == EnemyKind::Sentry && e.phase > 0.0f ? "sentry_blue" : e.spec().sprite;
        // They climb up to the field as they come in over its top edge.
        const float height = -std::clamp(-e.pos.y, 0.0f, 120.0f) * 0.9f;
        const float deep = smooth(e.depth);
        if (e.elite) {
            level_ = deep;
            const float pulse = 0.5f + 0.5f * std::sin(time * 4.0f);
            draw(0, "glow", e.pos, {.scale = both(e.radius() * (4.0f + 0.4f * pulse) / 24.0f), .tint = kGold, .alpha = 0.45f, .facing = true, .depth = deep});
            const float r = e.radius() + 9.0f;
            for (const float start : {0.0f, kPi}) {
                for (int i = 0; i < 8; ++i) {
                    const float a = start + time * 1.5f + static_cast<float>(i) * 0.2f;
                    line(1, e.pos + from_angle(a, r), e.pos + from_angle(a + 0.2f, r), 2.5f, kGold, 0.9f);
                }
            }
            level_ = 0.0f;
        }
        // What comes up from below gathers way, lifts its nose and levels out on the field.
        const float climb = e.depth < 1.0f ? std::sin(kPi * e.depth) * 0.5f : 0.0f;
        Transform3D at = pose(e.pos, e.facing, bank, climb, scale, height);
        if (e.kind == EnemyKind::Mine) {
            at.basis = at.basis * Basis(Vector3(0.3f, 1.0f, 0.1f).normalized(), e.age * 1.3f);
        }
        at.origin = sunk(at.origin, deep);
        model(machine, at, e.hit_flash > 0.0f ? 0.6f : 0.0f, mix(Tint{}, kDeep, deep));
        if (e.depth > 0.0f) {
            // Cold blue while it is under the field, and a warning where it comes up.
            const bool rising = e.pos.y > kSurfaceY;
            circle(1, e.pos, e.radius() + (rising ? 4.0f + 26.0f * e.depth : 5.0f), 1.8f, rising ? kBad : kCold, rising ? 0.9f : 0.55f);
        }
        if (e.kind == EnemyKind::Mine) {
            if (e.variant == EnemyVariant::Seeker) {
                glow(1, e.pos, 31.0f, {1.0f, 0.86f, 0.4f}, 0.55f);
            }
            if (e.age >= World::kMineArmSeconds) {
                const float u = e.age - World::kMineArmSeconds;
                const float k = u / (World::kMineFuseSeconds - World::kMineArmSeconds);
                if (std::fmod(u * (4.0f + 5.0f * k), 1.0f) < 0.5f) {
                    glow(1, e.pos, 34.0f + 19.0f * k, {1.0f, 0.25f, 0.15f}, 0.9f);
                    shine(e.pos, 12.0f, {1.0f, 0.25f, 0.15f}, 3.0f, 80.0f);
                }
            }
        } else if (e.kind == EnemyKind::Raider || e.kind == EnemyKind::Riveter || e.kind == EnemyKind::Thief) {
            paint_trade(e);
        } else if (e.kind == EnemyKind::Warden && e.shield > 0.0f) {
            const float flash = e.shield_flash / World::kWardenShieldFlashSeconds;
            const float shimmer = 0.85f + 0.15f * std::sin(time * 6.0f + e.anchor_x);
            draw(1, "fx_shield", e.pos + e.forward() * 38.0f, {.angle = e.facing - Enemy::kDown, .alpha = std::min(0.7f * shimmer + 0.5f * flash, 1.0f)});
            shine(e.pos + e.forward() * 34.0f, 10.0f, {0.35f, 0.8f, 1.0f}, 1.2f + 3.0f * flash, 70.0f);
        } else if (e.kind == EnemyKind::Lancer && e.lance != Enemy::Lance::Tracking && w.lancer_beam_end(e) > e.pos.y + World::kLancerMuzzle) {
            const Vec2 muzzle{e.pos.x, e.pos.y + World::kLancerMuzzle};
            const float length = w.lancer_beam_end(e) - muzzle.y;
            constexpr Tint kRed{1.0f, 0.26f, 0.16f};
            if (e.lance == Enemy::Lance::Aiming) {
                const float k = 1.0f - e.fire_timer / World::kLancerAimSeconds;
                draw(1, "beam_core", muzzle + Vec2{0.0f, length * 0.5f}, {.scale = {0.32f, length / 8.0f}, .tint = {1.0f, 0.35f, 0.3f}, .alpha = 0.35f + 0.45f * k});
                glow(1, muzzle, 14.0f + 28.0f * k, kRed, 0.9f);
            } else {
                beam(muzzle, kPi, length, kRed, World::kLancerBeamHalfWidth * 2.0f, 1.0f, e.age * 700.0f);
            }
        } else if (e.kind == EnemyKind::Captain) {
            shine(e.pos + Vec2{0.0f, -30.0f}, 14.0f, {1.0f, 0.5f, 0.2f}, 2.5f, 110.0f);
            if (e.dive == Enemy::Dive::Warning) {
                const float left = std::max(e.fire_timer, 0.0f);
                const bool still = left <= World::kCaptainWarnSeconds - World::kCaptainTrackSeconds;
                const Tint c = still ? Tint{1.0f, 0.3f, 0.2f} : Tint{1.0f, 0.82f, 0.4f};
                const float half = e.radius() + 4.0f;
                const float down = World::kHeight - e.pos.y;
                box(0, {e.anchor_x, e.pos.y + down * 0.5f}, {2.0f * half, down}, 0.0f, c, still ? 0.2f : 0.1f);
                for (const float x : {e.anchor_x - half, e.anchor_x + half}) {
                    line(0, {x, e.pos.y}, {x, World::kHeight}, 2.5f, c, 0.8f);
                }
                for (float y = e.pos.y + 90.0f + wrap(time * 260.0f, 130.0f); y < World::kHeight; y += 130.0f) {
                    line(0, {e.anchor_x - 22.0f, y - 15.0f}, {e.anchor_x, y}, 5.0f, c, 0.6f);
                    line(0, {e.anchor_x + 22.0f, y - 15.0f}, {e.anchor_x, y}, 5.0f, c, 0.6f);
                }
            }
        }

        // Its life.
        if (e.kind != EnemyKind::Mine && e.kind != EnemyKind::Captain && e.on_screen()) {
            level_ = deep;
            const float wide = std::clamp(e.radius() * 1.7f, 24.0f, 72.0f);
            const float h = e.elite || e.kind == EnemyKind::Sentry ? 5.0f : 3.0f;
            const float y = std::max(e.pos.y - e.radius() - (e.elite ? 24.0f : 13.0f), e.elite ? 15.0f : 5.0f);
            const float left = e.hp_fraction();
            const auto bar = [&](float top, float high, float part, Tint c) {
                box(1, {e.pos.x, top + high * 0.5f}, {wide + 2.0f, high + 2.0f}, 0.0f, {0.03f, 0.03f, 0.05f}, 0.8f);
                box(1, {e.pos.x - wide * 0.5f * (1.0f - part), top + high * 0.5f}, {wide * part, high}, 0.0f, c, 0.95f);
            };
            bar(y, h, left, e.elite ? kGold : left > 0.6f ? Tint{0.43f, 0.86f, 0.47f} : left > 0.3f ? Tint{0.96f, 0.75f, 0.27f} : Tint{0.94f, 0.31f, 0.27f});
            if (e.elite) {
                for (const float dx : {-7.0f, 0.0f, 7.0f}) {
                    const Vec2 tip{e.pos.x + dx, y - 5.0f};
                    line(1, tip + Vec2{-3.0f, -4.0f}, tip, 1.8f, kGold, 1.0f);
                    line(1, tip + Vec2{3.0f, -4.0f}, tip, 1.8f, kGold, 1.0f);
                }
            }
            if (e.kind == EnemyKind::Warden && e.shield > 0.0f && e.max_shield > 0.0f) {
                bar(y + h + 2.0f, 2.0f, e.shield / e.max_shield, {0.43f, 0.86f, 1.0f});
            }
            level_ = 0.0f;
        }
    }
    seen_ = std::move(now);
}

void ShooterFlight::paint_trade(const Enemy& e) {
    const auto time = static_cast<float>(clock_);
    if (e.kind == EnemyKind::Raider) {
        if (e.cutting) {  // the torch, from between its claws to what it is cutting
            const float flicker = 0.75f + 0.25f * std::sin(time * 71.0f + e.phase);
            const Vec2 from = e.pos + e.forward() * 18.0f;
            line(1, from, e.grip, 7.0f * flicker, {0.25f, 0.6f, 1.0f}, 0.35f);
            line(1, from, e.grip, 2.4f, {0.85f, 0.95f, 1.0f}, 0.95f);
            glow(1, from, 22.0f, {0.5f, 0.8f, 1.0f}, 0.8f);
            glow(1, e.grip, 41.0f * flicker, {1.0f, 0.75f, 0.4f}, 0.95f);
            shine(e.grip, 12.0f, {0.6f, 0.8f, 1.0f}, 4.0f * flicker, 90.0f);
        }
    } else if (e.kind == EnemyKind::Riveter) {
        constexpr float kSeconds = 0.22f;  // its torch lights up just before a patch comes
        if (!e.fleeing && e.fire_timer > 0.0f && e.fire_timer <= kSeconds) {
            const float k = 1.0f - e.fire_timer / kSeconds;
            const Vec2 at = e.pos + rotated({18.0f, -14.0f}, e.facing);
            glow(1, at, 36.0f + 60.0f * k, {0.6f, 0.85f, 1.0f}, 0.4f + 0.6f * k);
            shine(at, 10.0f, {0.6f, 0.85f, 1.0f}, 4.0f * k, 80.0f);
        }
    } else {
        if (e.hose > 0.0f) {
            // It sags to one side, and swells where the fuel comes through.
            const Vec2 from = e.pos + e.forward() * 16.0f;
            const Vec2 to = from + (e.grip - from) * e.hose;
            const Vec2 along = to - from;
            const Vec2 sag = Vec2{-along.y, along.x} * ((e.phase < 0.0f ? -0.28f : 0.28f) * (1.0f + 0.15f * std::sin(time * 5.0f + e.phase)));
            const auto at = [&](float t) { return from + along * t + sag * (4.0f * t * (1.0f - t)); };
            constexpr int kSteps = 14;
            for (const auto& [width, tint] : {std::pair{8.0f, Tint{0.05f, 0.04f, 0.06f}}, std::pair{5.0f, Tint{0.62f, 0.34f, 0.1f}}}) {
                for (int i = 0; i < kSteps; ++i) {
                    line(1, at(static_cast<float>(i) / kSteps), at(static_cast<float>(i + 1) / kSteps), width, tint, 1.0f);
                }
            }
            if (e.cutting) {
                for (int i = 0; i < 3; ++i) {
                    const float t = 1.0f - wrap(time * 1.4f + static_cast<float>(i) / 3.0f, 1.0f);
                    disc(1, at(t), 4.6f, {1.0f, 0.72f, 0.25f}, 1.0f);
                    glow(1, at(t), 17.0f, {1.0f, 0.6f, 0.2f}, 0.7f);
                }
            }
            disc(1, to, 5.0f, {0.75f, 0.75f, 0.8f}, 1.0f);
        }
        if (e.stolen > 0.0f) {  // the more it has, the more there is to win back
            const float k = e.stolen / World::kThiefTank;
            glow(1, e.pos - e.forward() * 5.0f, 19.0f + 29.0f * k, {1.0f, 0.6f, 0.15f}, 0.6f);
            shine(e.pos, 12.0f, {1.0f, 0.6f, 0.15f}, 2.5f * k, 70.0f);
        }
    }
}

void ShooterFlight::paint_squad() {
    const auto time = static_cast<float>(clock_);
    const MissionState& m = *world()->mission();
    for (const Target& t : m.targets) {
        if (t.wait > 0.0f) {
            if (t.rising && t.wait < Target::kWarnSeconds && std::fmod(time * 5.0f, 1.0f) < 0.6f) {
                const Vec2 at{t.pos.x, World::kHeight - 74.0f};
                glow(1, at, 48.0f, kTeal, 0.5f);
                line(1, at + Vec2{-10.0f, 6.0f}, at + Vec2{0.0f, -5.0f}, 3.5f, kTeal, 1.0f);
                line(1, at + Vec2{10.0f, 6.0f}, at + Vec2{0.0f, -5.0f}, 3.5f, kTeal, 1.0f);
            }
            continue;
        }
        glow(0, t.pos, 62.0f, {1.0f, 0.55f, 0.35f}, 0.28f + 0.08f * std::sin(time * 6.0f + t.pos.x));
        // They turn about the field's axis in the game; here they wobble too.
        const Basis wobble = Basis(Vector3(1, 0, 0), 0.45f * std::sin(time * 2.1f + t.spin)) * Basis(Vector3(0, 0, 1), 0.45f * std::cos(time * 1.7f + t.spin));
        Transform3D at = pose(t.pos, t.turn * kDegToRad, 0.0f, 0.0f, 1.0f, 0.0f);
        at.basis = wobble * at.basis;
        if (t.low) {
            at.origin = sunk(at.origin, 1.0f);
            circle(1, t.pos, Target::kRadius + 6.0f, 1.8f, kCold, 0.55f);
        }
        model(t.face ? "target_face" : "target", at, 0.0f, t.low ? kDeep : Tint{});
    }
    for (const Wingman& w : m.squad) {
        static constexpr std::array kTanaka{Vec2{0.0f, 24.0f}};
        static constexpr std::array kBear{Vec2{-20.0f, 20.0f}, Vec2{-5.0f, 24.0f}, Vec2{5.0f, 24.0f}, Vec2{20.0f, 20.0f}};
        static constexpr std::array kHale{Vec2{-11.0f, 25.0f}, Vec2{11.0f, 25.0f}};
        const std::span<const Vec2> jets = w.who == Wing::Tanaka ? std::span<const Vec2>(kTanaka) : w.who == Wing::Bear ? std::span<const Vec2>(kBear) : std::span<const Vec2>(kHale);
        const float push_up = std::clamp(-w.vel.y / 300.0f, 0.0f, 1.0f);
        const float flicker = 0.85f + 0.15f * std::sin(time * 39.0f + w.pos.x);
        const Transform3D at = pose(w.pos, 0.0f, w.lean() * 0.75f, 0.0f, 1.0f, 0.0f);
        model(w.spec().sprite, at, w.flash > 0.0f ? 0.7f * w.flash / Wingman::kFlashSeconds : 0.0f);
        for (const Vec2 jet : jets) {
            const float long_ = (0.9f + 1.3f * push_up) * flicker;
            model("flame", at * Transform3D(Basis().scaled(Vector3(0.20f, 0.20f, long_)), Vector3(jet.x * kUnit, 0.06f, jet.y * kUnit)), 0.0f, {0.35f, 0.75f, 1.0f});
        }
        shine(w.pos + Vec2{0.0f, 34.0f}, 4.0f, {0.4f, 0.8f, 1.0f}, 1.2f, 55.0f);
        if (const float a = std::clamp(std::min((w.age - 0.4f) / 0.4f, (Wingman::kNamedSeconds - w.age) / 0.6f), 0.0f, 1.0f); a > 0.0f && !w.leaving) {
            write(1, w.spec().callsign, w.pos + Vec2{0.0f, 52.0f}, 1.75f, {0.59f, 0.94f, 0.94f}, a);
        }
        if (&w == m.escorted()) {
            const float full = w.shield / Wingman::kShield;
            const float flash = std::min(w.shield_flash / Wingman::kFlashSeconds, 1.0f);
            if (!w.shield_down) {
                // A real bubble, here.
                model("bubble", {Basis().scaled(Vector3(1, 0.7f, 1) * Wingman::kShieldRadius * kUnit), place(w.pos)}, flash, {0.45f, 0.95f, 1.0f}, 0.35f + 0.65f * full);
                shine(w.pos, 30.0f, {0.45f, 0.95f, 1.0f}, 0.8f + 3.0f * flash, 150.0f);
            }
            constexpr int kSteps = 48;
            const int lit = static_cast<int>(std::ceil(full * static_cast<float>(kSteps)));
            for (int i = 0; i < (w.shield_down ? kSteps : lit); ++i) {
                const float a = 2.0f * kPi * (static_cast<float>(i) + 0.35f) / kSteps;
                const Tint c = i >= lit ? Tint{0.6f, 0.5f, 0.45f} : w.shield_down ? Tint{1.0f, 0.6f, 0.3f} : Tint{0.7f, 1.0f, 1.0f};
                box(1, w.pos + from_angle(a, Wingman::kShieldRadius + 5.0f), {9.0f, i < lit ? 3.5f : 1.5f}, a, c, i < lit ? 0.85f : 0.4f);
            }
            const float left = static_cast<float>(w.hull) / static_cast<float>(Wingman::kHull);
            const Vec2 bar = w.pos + Vec2{0.0f, 40.0f};
            box(1, bar, {62.0f, 6.0f}, 0.0f, {0.03f, 0.03f, 0.05f}, 0.82f);
            box(1, bar - Vec2{30.0f * (1.0f - left), 0.0f}, {60.0f * left, 4.0f}, 0.0f,
                left > 0.5f ? Tint{0.47f, 0.86f, 0.59f} : left > 0.25f ? Tint{1.0f, 0.75f, 0.35f} : Tint{0.94f, 0.31f, 0.27f}, 1.0f);
        }
    }
}

void ShooterFlight::paint_ship() {
    const World& w = *world();
    const Player& p = w.player();
    const auto time = static_cast<float>(clock_);
    // It leans further than the 32 degrees the game has pictures for, and puts its nose down to go faster.
    const Vec2 own = rotated(p.velocity(), -p.facing()) * (1.0f / p.max_speed());
    const float ease = std::min(frame_ * 11.0f, 1.0f);
    // Won, it waggles its wings by more than it can in the game.
    roll_ += (p.bank() * 0.85f - roll_) * ease;
    pitch_ += (std::clamp(own.y, -1.0f, 1.0f) * 0.22f - pitch_) * ease;
    const float depth = w.dive().depth;
    plunge_ += (-0.17f * w.dive().speed - plunge_) * std::min(frame_ * 14.0f, 1.0f);
    ship_ = pose(p.position(), p.facing(), roll_, pitch_ + plunge_, 1.0f, 0.0f);
    seat_ = ship_;
    ship_.origin = sunk(ship_.origin, depth);
    // Blinks while nothing can hit it, but not while a run is ending. A mission can also be lost with the ship still flying.
    const bool visible = p.alive() && (!w.game_over() || w.mission()) &&
                         (!p.invulnerable() || w.ending() || std::fmod(p.invulnerable_time() * 8.0f, 1.0f) < 0.6f);
    const Tint accent = accent_of(p.hull());
    const float burn = w.mission_won() && !w.run_finished() ? w.mission()->won_age() - MissionState::kBurnAt : -1.0f;
    if (burn > 0.0f) {
        paint_star_rush(burn);
    }
    if (visible) {
        model(paint_sprite(p.hull(), w.outfit().paint), ship_, 0.0f, mix(Tint{}, kDeep, 0.6f * depth));
        const Tint trail = kTrailTints[trail_index(w.outfit().trail)];
        const float thrust = std::clamp(-own.y, 0.0f, 1.0f);
        const float flicker = 0.9f + 0.1f * std::sin(time * 40.0f) + 0.06f * std::sin(time * 97.0f);
        const float after = std::clamp(burn / 0.25f, 0.0f, 1.0f);
        for (const Engine& engine : engines(p.hull())) {
            const float size = engine.wide / 0.27f;
            jet(ship_, engine.at, engine.wide + 0.2f * after, ((1.7f + 1.8f * thrust) * size + 11.0f * after) * flicker, mix(trail, accent, after), 1.0f + 0.5f * thrust + after);
            draw(0, "glow", p.mount(engine.at + Vec2{0.0f, 4.0f}),
                 {.scale = both(((18.0f + 10.0f * thrust) * size + 50.0f * after) / 24.0f), .tint = trail, .alpha = 0.45f * (1.0f - 0.5f * depth), .facing = true, .depth = depth});
        }
        shine(p.mount({0.0f, 40.0f}), 3.0f, trail, (1.6f + 1.8f * thrust + 6.0f * after) * flicker, 75.0f + 90.0f * after);
    }
    if (w.mission()) {
        paint_patches(*w.mission(), true);
    }
    if (w.dives()) {
        paint_dive();
    }
    paint_specials();
}

/// Where the ship went through the field and where it comes up again, and its air while it is down or catching its breath.
void ShooterFlight::paint_dive() {
    const World& w = *world();
    const ShipDive& d = w.dive();
    const Vec2 at = w.player().position();
    if (d.below() != under_) {
        under_ = d.below();
        ripples_.push_back({at});
    }
    for (Ripple& r : ripples_) {
        r.age += frame_;
        r.at.y += 50.0f * frame_;  // the ship flies on, and the field stays behind
    }
    std::erase_if(ripples_, [](const Ripple& r) { return r.age >= kRippleSeconds; });
    for (const Ripple& r : ripples_) {
        // A ring that runs out, and a faint light: both come as softly as they go.
        const float u = r.age / kRippleSeconds;
        const float seen = std::min(u / 0.2f, 1.0f) * (1.0f - u) * (1.0f - u);
        circle(0, r.at, 30.0f + 56.0f * (1.0f - (1.0f - u) * (1.0f - u)), 2.6f - 1.4f * u, kCold, 0.42f * seen);
        glow(0, r.at, 78.0f + 40.0f * u, kCold, 0.13f * seen);
    }

    const bool alive = w.player().alive();
    gauge_ += ((alive && (d.air < 1.0f || d.depth > 0.0f) ? 1.0f : 0.0f) - gauge_) * std::min(frame_ * 9.0f, 1.0f);
    if (!alive || gauge_ < 0.02f) {
        return;
    }
    if (d.depth > 0.0f) {  // closes in around the ship as it goes down, and opens as it comes up. From behind it would hang in the way
        circle(1, at, 34.0f + 24.0f * (1.0f - d.depth), 1.5f, kCold, 0.5f * d.depth * from_above_);
    }
    const Tint c = d.spent || (!d.down && d.air < ShipDive::kAirToDive) ? kBad : kCold;
    const float parts = d.air * 20.0f;
    level_ = d.depth;  // it goes along with the ship
    for (int i = 0; static_cast<float>(i) < parts; ++i) {  // all of it is half a circle behind the ship
        const float a = kPi * (0.5f + static_cast<float>(i) / 20.0f);
        line(1, at + from_angle(a, 41.0f), at + from_angle(a + kPi / 26.0f, 41.0f), 3.5f, c, 0.9f * gauge_ * std::min(parts - static_cast<float>(i), 1.0f));
    }
    level_ = 0.0f;
}

void ShooterFlight::paint_specials() {
    const World& w = *world();
    const Player& p = w.player();
    const World::Specials& sp = w.specials();
    const auto time = static_cast<float>(clock_);
    const Tint accent = accent_of(p.hull());
    if (p.alive() && !w.game_over()) {
        if (w.loadout().shield_hits > 0) {
            model("bubble", {Basis().scaled(Vector3(4.1f, 3.0f, 4.1f)), sunk(place(p.position()), w.dive().depth)}, 0.0f, {0.45f, 0.85f, 1.0f},
                  0.35f + 0.2f * static_cast<float>(w.loadout().shield_hits));
        }
        if (sp.dome_timer > 0.0f) {
            // The Aegis' dome is one here. It swells as it opens and fades in its last moments.
            const float fade = std::min(sp.dome_timer / 0.4f, 1.0f);
            const float pulse = 1.0f + 0.02f * std::sin(time * 14.0f);
            const float r = sp.dome_radius * kUnit * pulse;
            model("bubble", {Basis().scaled(Vector3(r, r * 0.75f, r)), place(p.position())}, 0.12f + 0.3f * (1.0f - fade), accent, 1.5f * fade);
            glow(0, p.position(), sp.dome_radius * 2.3f, {1.0f, 0.72f, 0.3f}, 0.22f * fade);
            circle(0, p.position(), sp.dome_radius, 2.0f, accent, 0.5f * fade);
            shine(p.position(), 40.0f, accent, 3.0f * fade, sp.dome_radius * 2.0f);
        }
        if (sp.lance_hold > 0.0f) {
            const float k = std::min(sp.lance_hold / std::max(w.lance_charge_seconds(), 0.1f), 1.0f);
            const float now = w.run_time();
            const float pulse = k >= 1.0f ? 0.8f + 0.2f * std::sin(now * 30.0f) : 1.0f;
            const Vec2 nose = p.mount({0.0f, -30.0f});
            glow(1, nose, (10.0f + 38.0f * k) * pulse, accent, 0.5f + 0.5f * k);
            for (int i = 0; i < 8; ++i) {
                const float in = wrap(now * 1.8f + static_cast<float>(i) * 0.37f, 1.0f);
                const float angle = static_cast<float>(i) * 0.785f + 0.4f * in;
                draw(1, "streak", nose + from_angle(angle, 34.0f * (1.0f - in) + 4.0f), {.scale = {0.4f, 0.5f}, .angle = angle + kPi, .tint = accent, .alpha = in * (0.3f + 0.6f * k)});
            }
            draw(1, "star_0", nose, {.scale = both(0.7f * k * pulse), .angle = now * 3.0f, .alpha = k, .facing = true});
            shine(nose, 12.0f, accent, 7.0f * k * pulse, 130.0f);
        }
    }
    for (const World::PhaseMine& m : sp.phase_mines) {  // violet plasma about to burst
        const float pulse = 0.7f + 0.3f * std::sin(time * 26.0f);
        glow(1, m.pos, 43.0f * pulse, {0.82f, 0.42f, 1.0f}, 0.85f);
        glow(1, m.pos, 17.0f, {1.0f, 0.95f, 1.0f}, 0.95f);
        shine(m.pos, 12.0f, {0.82f, 0.42f, 1.0f}, 3.0f * pulse, 90.0f);
    }
    const std::string ghost = std::format("ghost_{}", p.spec().sprite);
    if (sp.decoy) {
        const float fade = std::clamp(1.0f - sp.decoy->timer / std::max(sp.decoy->duration, 0.1f), 0.15f, 1.0f);
        const float flicker = 0.65f + 0.35f * std::sin(time * 22.0f);
        glow(0, sp.decoy->pos, 67.0f, {0.72f, 0.48f, 1.0f}, 0.35f * fade * flicker);
        model(ghost, pose(sp.decoy->pos, sp.decoy->facing, 0.2f * std::sin(time * 2.0f), 0.0f, 1.0f, 0.0f), 0.0f, kHologram, 1.3f * fade * flicker);
        shine(sp.decoy->pos, 14.0f, {0.72f, 0.48f, 1.0f}, 1.8f * fade * flicker, 90.0f);
    }
    for (const World::Afterimage& a : sp.afterimages) {
        model(ghost, pose(a.pos, a.facing, 0.0f, 0.0f, 1.0f, -3.0f), 0.0f, kHologram, 0.9f * (1.0f - a.age / World::Afterimage::kLifetime));
    }
    if (sp.beam_timer > 0.0f) {
        const float wide = sp.beam_half_width / World::kBeamHalfWidth;
        paint_rail_lance(sp, 0.0f, wide, 1.0f);
        if (sp.twin_beam) {
            paint_rail_lance(sp, -World::kTwinBeamOffset, wide * 0.65f, 0.85f);
            paint_rail_lance(sp, World::kTwinBeamOffset, wide * 0.65f, 0.85f);
        }
    }
}

void ShooterFlight::paint_rail_lance(const World::Specials& sp, float side, float wide, float strength) {
    const Tint accent = accent_of(Hull::Lance);
    const float fade = sp.beam_timer / World::kBeamSeconds;
    const float age = World::kBeamSeconds - sp.beam_timer;
    const Vec2 from = sp.beam_from + rotated({side, -World::kBeamStart}, sp.beam_facing);
    const float length = distance_to_edge(from, from_angle(sp.beam_facing, 1.0f), World::field()) + 20.0f;
    beam(from, sp.beam_facing, length, accent, 19.0f * wide * std::sqrt(fade), std::min(fade * 1.6f, 1.0f) * strength, age * 900.0f);
    for (int i = 0; i < 5; ++i) {
        const float along = 40.0f + 150.0f * static_cast<float>(i) + 260.0f * age;
        if (along < length) {
            draw(1, "ring", from + from_angle(sp.beam_facing, along), {.scale = Vec2{1.0f, 0.3f} * (wide * (0.45f + 1.6f * age)), .angle = sp.beam_facing, .tint = accent, .alpha = 0.7f * fade * strength});
        }
    }
    glow(1, from, 90.0f * wide, accent, 0.9f * fade * strength);
    draw(1, "star_0", from, {.scale = both(1.4f * wide * fade), .angle = age * 4.0f, .alpha = fade * strength, .facing = true});
    if (side == 0.0f) {  // it lights everything along it
        for (float along = 20.0f; along < length; along += 110.0f) {
            shine(from + from_angle(sp.beam_facing, along), 22.0f, accent, 9.0f * fade, 190.0f);
        }
    }
}

void ShooterFlight::paint_pickups() {
    for (const PowerUp& pu : world()->power_ups()) {
        const float phase = wrap(pu.anchor_x * 0.0731f, 1.0f);
        const float u = std::clamp(pu.age / 0.3f, 0.0f, 1.0f) - 1.0f;
        const float pop = 1.0f + 2.7f * u * u * u + 1.7f * u * u;
        const Vec2 at = pu.pos + Vec2{0.0f, std::sin(pu.age * 3.2f + phase * 2.0f * kPi) * 3.0f};
        const float pulse = 0.8f + 0.2f * std::sin(pu.age * 6.0f + phase * 2.0f * kPi);
        glow(0, at, 62.0f * pulse * pop, tint_of(pu.kind), 0.3f);
        const int frame = std::clamp(static_cast<int>(wrap(pu.age / kPowerUpSpinSeconds + phase, 1.0f) * kPowerUpFrames), 0, kPowerUpFrames - 1);
        draw(0, std::format("{}_{:02}", power_up_spec(pu.kind).sprite, frame), at, {.scale = both(0.8f * pop), .light = false, .facing = true, .height = 4.0f});
        shine(at, 14.0f, tint_of(pu.kind), 1.6f * pulse, 80.0f);
    }
    for (const PickupFlash& f : world()->pickup_flashes()) {
        const float p = std::clamp(f.progress(), 0.0f, 1.0f);
        glow(1, f.pos, 24.0f * (1.5f + 4.5f * std::sqrt(p)), tint_of(f.kind), 0.7f * (1.0f - p));
        draw(1, power_up_spec(f.kind).sprite, f.pos, {.scale = both(1.0f + 0.8f * p), .alpha = fading(p), .facing = true});
        shine(f.pos, 18.0f, tint_of(f.kind), 5.0f * (1.0f - p), 130.0f);
    }
}

void ShooterFlight::bolt(const Bullet& b, float length, float width, Tint tint, float bright, float white, float boil, float depth) {
    // The shot is at its front: what strikes is there, and the rest only follows.
    const Vec2 ahead = b.vel.normalized();
    const float grown = std::min(length, b.age * b.vel.length() + 2.0f * width);  // it comes out of the muzzle
    const Vec2 middle = b.pos - ahead * (grown * 0.5f - width);
    const Basis turned = Basis(Vector3(0, 1, 0), -heading_of(b.vel)).scaled_local(Vector3(width, width, grown * 0.5f) * kUnit);
    model(b.from_player() ? "bolt" : "enemy_bolt", {turned, sunk(place(middle), depth)}, bright, tint, b.pos.x * 0.01f, white, boil);
}

void ShooterFlight::paint_shots() {
    for (const Bullet& b : world()->bullets()) {
        const float heading = heading_of(b.vel);
        const float size = b.crit ? 1.25f : 1.0f;
        const bool ours = b.wing < 0;
        const Tint mate{0.10f, 1.0f, 0.66f};
        const float alpha = ours ? 1.0f : 0.75f;
        // Fired on the way down, a shot leaves from where the ship is and is at the bottom a little ahead of it. There it stays.
        const float low = !b.low ? 0.0f : std::lerp(b.from_depth, 1.0f, std::clamp(b.age * b.vel.length() / 160.0f, 0.0f, 1.0f));
        switch (b.kind) {
            case BulletKind::Laser: bolt(b, 34.0f * size, 2.5f * size, ours ? Tint{0.16f, 0.50f, 1.0f} : mate, alpha, 0.9f, 0.0f, low); break;
            case BulletKind::Flak: bolt(b, 17.0f * size, 3.2f * size, ours ? Tint{1.0f, 0.58f, 0.10f} : mate, alpha, 0.85f, 0.6f, low); break;
            case BulletKind::Bolt: bolt(b, 26.0f * size, 3.0f * size, {0.62f, 0.24f, 1.0f}, 1.0f, 0.85f, 0.4f, low); break;
            case BulletKind::Missile: {
                const Vec2 ahead = b.vel.normalized();
                const float flicker = 0.85f + 0.15f * std::sin(b.age * 90.0f);
                model("missile", pose(b.pos, heading, b.age * 5.0f, 0.0f, 0.85f, 0.0f));
                draw(1, "streak", b.pos - ahead * 14.0f, {.scale = {1.3f, 0.75f * flicker}, .angle = heading, .tint = {1.0f, 0.62f, 0.25f}});
                glow(1, b.pos - ahead * 9.0f, 17.0f * flicker, {1.0f, 0.5f, 0.18f}, 0.8f);
                shine(b.pos - ahead * 12.0f, 6.0f, {1.0f, 0.5f, 0.18f}, 1.4f, 50.0f);
                break;
            }
            case BulletKind::EnemyOrb:
                bolt(b, 30.0f, 4.2f, {1.0f, 0.07f, 0.12f}, 1.0f, 0.95f, 0.25f, 0.0f);
                shine(b.pos, 14.0f, {1.0f, 0.16f, 0.18f}, 3.2f, 70.0f);
                break;
            case BulletKind::EnemyOrbBig: {
                const Tint c = b.fuse > 0.0f ? Tint{1.0f, 0.58f, 0.08f} : Tint{1.0f, 0.24f, 0.03f};
                bolt(b, b.fuse > 0.0f ? 30.0f : 46.0f, 7.0f, c, 1.0f, 0.95f, 0.4f, 0.0f);
                shine(b.pos, 12.0f, c, 3.4f, 90.0f);
                break;
            }
        }
    }
}

void ShooterFlight::paint_marks() {
    const World& w = *world();
    const auto time = static_cast<float>(clock_);
    if (std::fmod(time * 5.0f, 1.0f) <= 0.6f) {
        for (const Enemy& e : w.enemies()) {
            if (!e.inbound) {
                continue;
            }
            const Vec2 at = clamp_to(e.pos, {22.0f, 22.0f, World::kWidth - 44.0f, World::kHeight - 44.0f});
            const Vec2 in = e.pos.y >= World::kHeight ? Vec2{0.0f, -1.0f} : Vec2{e.pos.x < World::kWidth * 0.5f ? 1.0f : -1.0f, 0.0f};
            const Vec2 across{-in.y, in.x};
            glow(1, at, 53.0f, {1.0f, 0.3f, 0.2f}, 0.6f);
            for (const float back : {0.0f, 9.0f}) {
                const Vec2 tip = at + in * (8.0f - back);
                line(1, tip - in * 9.0f + across * 9.0f, tip, 3.5f, {1.0f, 0.55f, 0.35f}, 1.0f);
                line(1, tip - in * 9.0f - across * 9.0f, tip, 3.5f, {1.0f, 0.55f, 0.35f}, 1.0f);
            }
        }
    }
    if (w.aim_mark() && !w.ending()) {
        const Vec2 at = *w.aim_mark();
        const float reach = 10.0f + 0.8f * std::sin(time * 5.0f);
        const Tint accent = accent_of(w.hull());
        const Tint bright{0.45f + 0.55f * accent.r, 0.45f + 0.55f * accent.g, 0.45f + 0.55f * accent.b};
        for (const Vec2 way : {Vec2{0.0f, -1.0f}, Vec2{1.0f, 0.0f}, Vec2{0.0f, 1.0f}, Vec2{-1.0f, 0.0f}}) {
            line(2, at + way * (reach - 1.2f), at + way * (reach + 11.2f), 5.4f, {0.0f, 0.0f, 0.0f}, 0.55f);
            line(2, at + way * reach, at + way * (reach + 10.0f), 2.8f, bright, 0.95f);
        }
        box(2, at, {4.0f, 4.0f}, 0.0f, bright, 0.95f);
    }
}

void ShooterFlight::_bind_methods() {
    ClassDB::bind_method(D_METHOD("load_pictures", "manifest", "sizes"), &ShooterFlight::load_pictures);
    ClassDB::bind_method(D_METHOD("add_layer", "layer", "texture", "material"), &ShooterFlight::add_layer);
    ClassDB::bind_method(D_METHOD("add_model", "name", "mesh", "most", "shadows"), &ShooterFlight::add_model);
    ClassDB::bind_method(D_METHOD("take_wanted"), &ShooterFlight::take_wanted);
    ClassDB::bind_method(D_METHOD("add_lights", "count"), &ShooterFlight::add_lights);
    ClassDB::bind_method(D_METHOD("set_sound", "sound"), &ShooterFlight::set_sound);
    ClassDB::bind_method(D_METHOD("set_camera", "camera"), &ShooterFlight::set_camera);
    ClassDB::bind_method(D_METHOD("set_resting_eye", "eye"), &ShooterFlight::set_resting_eye);
    ClassDB::bind_method(D_METHOD("set_most_lights", "most"), &ShooterFlight::set_most_lights);
    ClassDB::bind_method(D_METHOD("warm"), &ShooterFlight::warm);
    ClassDB::bind_method(D_METHOD("batches"), &ShooterFlight::batches);
    ClassDB::bind_method(D_METHOD("leave_out", "batch", "out"), &ShooterFlight::leave_out);
    ClassDB::bind_method(D_METHOD("set_far_shift", "by"), &ShooterFlight::set_far_shift);
    ClassDB::bind_method(D_METHOD("advance", "delta", "axes", "held", "pressed"), &ShooterFlight::advance);
    ClassDB::bind_method(D_METHOD("open", "options"), &ShooterFlight::open);
    ClassDB::bind_method(D_METHOD("close"), &ShooterFlight::close);
    ClassDB::bind_method(D_METHOD("pause"), &ShooterFlight::pause);
    ClassDB::bind_method(D_METHOD("set_fullscreen", "on"), &ShooterFlight::set_fullscreen);
    ClassDB::bind_method(D_METHOD("take_rumble"), &ShooterFlight::take_rumble);
    ClassDB::bind_method(D_METHOD("state"), &ShooterFlight::state);
    ClassDB::bind_method(D_METHOD("ship_transform"), &ShooterFlight::ship_transform);
    ClassDB::bind_method(D_METHOD("take_jolt"), &ShooterFlight::take_jolt);
}
