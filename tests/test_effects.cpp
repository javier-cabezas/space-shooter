#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "assets/atlas_manifest.hpp"
#include "assets/model_sheets.hpp"
#include "core/utf8_path.hpp"
#include "game/effects.hpp"
#include "game/world.hpp"
#include "test_paths.hpp"

using namespace shooter;
using Catch::Matchers::WithinAbs;

namespace {

constexpr auto kTick = static_cast<float>(World::kTickSeconds);

World quiet_world(Hull hull = Hull::Lance) {
    World w(hull, 1);
    w.set_spawning(false);
    return w;
}

void run(World& w, float seconds, const PlayerInput& in = {}) {
    for (float t = 0.0f; t < seconds; t += kTick) {
        w.tick(in);
    }
}

Bullet shot(BulletKind kind, Vec2 pos, Vec2 vel) {
    Bullet b;
    b.kind = kind;
    b.pos = pos;
    b.vel = vel;
    return b;
}

/// The width and height of a PNG.
std::array<int, 2> png_size(const std::filesystem::path& path) {
    std::ifstream png(path, std::ios::binary);
    REQUIRE(png);
    std::array<char, 24> head{};
    REQUIRE(png.read(head.data(), static_cast<std::streamsize>(head.size())));
    REQUIRE(std::string_view(head.data() + 1, 3) == "PNG");
    REQUIRE(std::string_view(head.data() + 12, 4) == "IHDR");
    const auto size_at = [&](std::size_t at) {
        std::uint32_t v = 0;
        for (std::size_t i = 0; i < 4; ++i) {
            v = v << 8U | static_cast<unsigned char>(head[at + i]);
        }
        return static_cast<int>(v);
    };
    return {size_at(16), size_at(20)};
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream in(path);
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

}  // namespace

TEST_CASE("each shot of a volley lights its muzzle on the ship, for a moment") {
    World w = quiet_world();
    PlayerInput fire;
    fire.fire = true;
    w.tick(fire);
    const auto& flashes = w.effects().flashes();
    REQUIRE(flashes.size() == w.bullets().size());
    CHECK(std::ranges::all_of(flashes, &MuzzleFlash::on_ship));
    CHECK(std::ranges::all_of(flashes, [](const MuzzleFlash& f) { return f.kind == BulletKind::Laser; }));
    run(w, MuzzleFlash::kLifetime + 2.0f * kTick);
    CHECK(w.effects().flashes().empty());
}

TEST_CASE("enemy shots that leave one place together share a flash") {
    Effects fx;
    for (int i = 0; i < 5; ++i) {
        fx.enemy_fires(BulletKind::EnemyOrbBig, {100.0f, 100.0f});
    }
    CHECK(fx.flashes().size() == 1);
    fx.enemy_fires(BulletKind::EnemyOrb, {140.0f, 100.0f});
    CHECK(fx.flashes().size() == 2);
    fx.update(kTick);
    fx.enemy_fires(BulletKind::EnemyOrb, {140.0f, 100.0f});  // the next volley from there has its own
    CHECK(fx.flashes().size() == 3);
}

TEST_CASE("a shot that strikes leaves a hit where it stopped, with sparks of its colour") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 300.0f}, 0.0f);
    w.add_bullet(shot(BulletKind::Laser, {300.0f, 310.0f}, {0.0f, -100.0f}));
    w.tick({});
    REQUIRE(w.effects().hits().size() == 1);
    CHECK(w.effects().hits().front().kind == BulletKind::Laser);
    CHECK_THAT(w.effects().hits().front().pos.x, WithinAbs(300.0, 0.1));
    REQUIRE_FALSE(w.sparks().empty());
    CHECK(std::ranges::all_of(w.sparks(), [](const Spark& s) { return s.hue == SparkHue::Blue; }));
    run(w, 0.5f);
    CHECK(w.effects().hits().empty());
    CHECK(w.sparks().empty());
}

TEST_CASE("a missile trails smoke, and a homing bolt a ribbon through where it has been") {
    World w = quiet_world();
    Bullet missile = shot(BulletKind::Missile, {200.0f, 800.0f}, {0.0f, -300.0f});
    missile.homing = true;
    w.add_bullet(missile);
    Bullet bolt = shot(BulletKind::Bolt, {400.0f, 800.0f}, {0.0f, -300.0f});
    bolt.homing = true;
    w.add_bullet(bolt);
    w.add_bullet(shot(BulletKind::Laser, {300.0f, 800.0f}, {0.0f, -300.0f}));
    run(w, 0.3f);
    const auto& smoke = w.effects().smoke();
    CHECK(smoke.size() >= 13);
    CHECK(smoke.size() <= 17);
    CHECK(std::ranges::all_of(smoke, [](const Smoke& s) { return s.pos.y > 700.0f && std::abs(s.pos.x - 200.0f) < 10.0f; }));
    REQUIRE(w.bullets().size() == 3);
    CHECK(w.bullets()[0].wake_points == 0);
    const Bullet& flown = w.bullets()[1];
    REQUIRE(flown.wake_points == static_cast<int>(flown.wake.size()));
    float last = flown.pos.y;
    for (const Vec2 at : flown.wake) {
        CHECK(at.y > last);  // each further back than the one before
        CHECK(at.y - last < 12.0f);
        last = at.y;
    }
    CHECK(w.bullets()[2].wake_points == 0);
}

TEST_CASE("only wrecks and rocks throw debris, and more the bigger they are") {
    const auto after = [](float size, Blast kind) {
        Effects fx;
        fx.explode({300.0f, 300.0f}, size, kind);
        REQUIRE(fx.explosions().size() == 1);
        return fx;
    };
    const Effects small = after(45.0f, Blast::Wreck);
    const Effects large = after(220.0f, Blast::Wreck);
    CHECK_FALSE(small.debris().empty());
    CHECK(large.debris().size() > small.debris().size());
    CHECK(large.explosions().front().lifetime > small.explosions().front().lifetime);
    const Effects rock = after(45.0f, Blast::Rock);
    CHECK_FALSE(rock.debris().empty());
    CHECK(std::ranges::all_of(rock.debris(), [](const Debris& d) { return d.piece == Debris::Piece::Rock; }));
    CHECK(std::ranges::none_of(small.debris(), [](const Debris& d) { return d.piece == Debris::Piece::Rock; }));
    const Effects plate = after(26.0f, Blast::Casing);
    CHECK(plate.debris().size() == 6);
    CHECK(std::ranges::all_of(plate.debris(), [](const Debris& d) { return d.piece == Debris::Piece::Shard; }));
    for (const Blast kind : {Blast::Fire, Blast::Shield, Blast::Plasma, Blast::Shell, Blast::Refuel, Blast::Bomb}) {
        CHECK(after(100.0f, kind).debris().empty());
    }
}

TEST_CASE("every effect runs out, or goes at once when cleared") {
    Effects fx;
    for (const Blast kind : {Blast::Wreck, Blast::Fire, Blast::Rock, Blast::Casing, Blast::Shield, Blast::Plasma, Blast::Shell, Blast::Refuel, Blast::Bomb}) {
        fx.explode({300.0f, 300.0f}, 220.0f, kind);
    }
    fx.hit(BulletKind::Missile, {300.0f, 300.0f}, 0.0f);
    fx.player_fires(BulletKind::Flak, {}, 0.0f);
    fx.enemy_fires(BulletKind::EnemyOrb, {300.0f, 300.0f});
    Bullet missile = shot(BulletKind::Missile, {300.0f, 300.0f}, {0.0f, -300.0f});
    missile.age = 1.0f;
    fx.missile_smoke(missile, 1.0f);
    REQUIRE(fx.smoke().size() == 1);
    REQUIRE(fx.flashes().size() == 2);
    SECTION("in time") {
        for (float t = 0.0f; t < 2.0f; t += kTick) {
            fx.update(kTick);
        }
    }
    SECTION("cleared") {
        fx.clear();
    }
    CHECK(fx.explosions().empty());
    CHECK(fx.debris().empty());
    CHECK(fx.hits().empty());
    CHECK(fx.flashes().empty());
    CHECK(fx.sparks().empty());
    CHECK(fx.smoke().empty());
}

TEST_CASE("the same calls make the same effects") {
    const auto play = [] {
        Effects fx;
        fx.explode({300.0f, 300.0f}, 120.0f, Blast::Wreck);
        fx.hit(BulletKind::Laser, {200.0f, 300.0f}, 0.0f);
        for (int i = 0; i < 20; ++i) {
            fx.update(kTick);
        }
        return fx;
    };
    const Effects a = play();
    const Effects b = play();
    REQUIRE_FALSE(a.debris().empty());
    REQUIRE_FALSE(a.sparks().empty());
    CHECK(std::ranges::equal(a.debris(), b.debris(), {}, &Debris::pos, &Debris::pos));
    CHECK(std::ranges::equal(a.debris(), b.debris(), {}, &Debris::spin, &Debris::spin));
    CHECK(std::ranges::equal(a.sparks(), b.sparks(), {}, &Spark::pos, &Spark::pos));
}

TEST_CASE("a smart bomb sends a shock wave out from the ship") {
    World w = quiet_world();
    PlayerInput bomb;
    bomb.bomb = true;
    const Vec2 from = w.player().position();
    w.tick(bomb);
    REQUIRE(w.explosions().size() == 1);
    CHECK(w.explosions().front().kind == Blast::Bomb);
    CHECK_THAT(w.explosions().front().pos.x, WithinAbs(from.x, 1.0));
}

TEST_CASE("the baked effects have every picture the game draws, inside their sheets") {
    const auto dir = path_from_utf8(test::kSourceDir) / "assets" / "baked" / "effects";
    const auto shots = parse_atlas_manifest(read_file(dir / "shots.txt"));
    REQUIRE(shots);
    const auto [w, h] = png_size(dir / "shots.png");
    for (const std::string_view name : {"laser", "flak", "bolt", "orb", "orb_big", "shell", "glow", "streak", "flash", "star_0", "star_1",
                                        "ring", "puff_0", "puff_1", "puff_2", "beam_core", "beam_cap", "beam_wisps"}) {
        INFO(name);
        const AtlasRegion* r = shots->find(name);
        REQUIRE(r != nullptr);
        CHECK(r->x + r->w <= w);
        CHECK(r->y + r->h <= h);
    }
    const auto blasts = parse_model_sheets(read_file(dir / "blasts.txt"));
    REQUIRE(blasts);
    for (const std::string_view name : {"blast_small_0", "blast_small_1", "blast_small_2", "blast_large_0", "blast_large_1"}) {
        INFO(name);
        CHECK(std::ranges::contains(*blasts, name, &ModelSheet::name));
    }
    for (const ModelSheet& s : *blasts) {
        INFO(s.name);
        CHECK(png_size(dir / std::format("{}.png", s.name)) == std::array{s.frame_w * s.columns, s.frame_h * s.rows()});
    }
    const auto models = parse_model_sheets(read_file(dir.parent_path() / "models" / "models.txt"));
    REQUIRE(models);
    for (const std::string_view name : {"missile", "debris_plate", "debris_wing", "debris_strut", "debris_rock"}) {
        INFO(name);
        CHECK(std::ranges::contains(*models, name, &ModelSheet::name));
    }
}

TEST_CASE("without air nothing slows down what flies off an explosion") {
    for (const bool vacuum : {false, true}) {
        Effects fx;
        fx.set_vacuum(vacuum);
        fx.explode({300.0f, 400.0f}, 80.0f, Blast::Wreck);
        fx.spark({{300.0f, 400.0f}, {200.0f, 0.0f}, 0.0f, 0.5f});
        const float piece = fx.debris().front().vel.length();
        for (int i = 0; i < 30; ++i) {
            fx.update(1.0f / 120.0f);
        }
        CHECK((fx.debris().front().vel.length() == piece) == vacuum);
        CHECK((fx.sparks().front().vel.length() == 200.0f) == vacuum);
    }
}
