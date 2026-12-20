#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/demo_pilot.hpp"
#include "game/game.hpp"
#include "game/world.hpp"

using namespace shooter;

namespace {

World quiet_world(Hull hull = Hull::Lance) {
    World w(hull, 1);
    w.set_spawning(false);
    w.background().asteroids().clear();
    return w;
}

void run(World& w, int ticks, const PlayerInput& in = {}) {
    for (int i = 0; i < ticks; ++i) {
        w.tick(in);
    }
}

void collect(World& w, PowerUpKind kind) {
    w.add_power_up(kind, w.player().position());
    w.tick({});
}

Bullet enemy_orb(Vec2 pos, Vec2 vel = {0.0f, 0.0f}) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = pos;
    b.vel = vel;
    return b;
}

// Ticks the game with `in` until the run ends and it is back on ship select.
void lose_run(Game& game, const PlayerInput& in) {
    game.world().set_spawning(false);
    for (int guard = 0; guard < 20000 && game.screen() == Game::Screen::Playing; ++guard) {
        World& w = game.world();  // fetched each tick: the world goes away when the run ends
        if (w.player().alive() && !w.player().invulnerable()) {
            w.add_bullet(enemy_orb(w.player().position()));
        }
        game.tick(in);
    }
}

PlayerInput special(bool held) {
    PlayerInput in;
    in.special = held;
    return in;
}

}  // namespace

// ---------------------------------------------------------------- volleys

TEST_CASE("weapon levels widen every hull's volley") {
    for (const auto& spec : kHulls) {
        std::size_t prev = 0;
        for (int level = 1; level <= kMaxWeaponLevel; ++level) {
            const auto volley = primary_volley(spec.hull, level);
            CHECK(volley.size() >= prev);
            prev = volley.size();
        }
        CHECK(primary_volley(spec.hull, kMaxWeaponLevel).size() > primary_volley(spec.hull, 1).size());
        // Out-of-range levels clamp.
        CHECK(primary_volley(spec.hull, 0).size() == primary_volley(spec.hull, 1).size());
        CHECK(primary_volley(spec.hull, 99).size() == primary_volley(spec.hull, kMaxWeaponLevel).size());
    }
    CHECK(primary_volley(Hull::Lance, 1).size() == 2);
    CHECK(primary_volley(Hull::Aegis, 1).size() == 3);
}

TEST_CASE("volleys are symmetric") {
    for (const auto& spec : kHulls) {
        for (int level = 1; level <= kMaxWeaponLevel; ++level) {
            float sum_x = 0.0f;
            float sum_angle = 0.0f;
            for (const auto& m : primary_volley(spec.hull, level)) {
                sum_x += m.offset_x;
                sum_angle += m.angle_deg;
            }
            CHECK(sum_x == Catch::Approx(0.0f).margin(1e-4));
            CHECK(sum_angle == Catch::Approx(0.0f).margin(1e-4));
            // Every muzzle has a mirror twin (or sits on the centre line), so the
            // pattern is truly symmetric, not just balanced on average.
            const auto volley = primary_volley(spec.hull, level);
            for (const auto& m : volley) {
                const bool mirrored = std::ranges::any_of(volley, [&](const Muzzle& o) {
                    return std::abs(o.offset_x + m.offset_x) < 1e-4f && std::abs(o.angle_deg + m.angle_deg) < 1e-4f;
                });
                CHECK(mirrored);
            }
        }
    }
}

// ---------------------------------------------------------------- power-ups

TEST_CASE("each power-up does what it says") {
    World w = quiet_world(Hull::Aegis);

    collect(w, PowerUpKind::Weapon);
    CHECK(w.loadout().weapon_level == 2);

    REQUIRE(w.player().hp() == 7);
    w.add_bullet(enemy_orb(w.player().position()));
    w.tick({});
    run(w, 200);
    w.add_bullet(enemy_orb(w.player().position()));
    w.tick({});
    REQUIRE(w.player().hp() == 5);
    collect(w, PowerUpKind::Heal);
    CHECK(w.player().hp() == 7);
    collect(w, PowerUpKind::Heal);
    CHECK(w.player().hp() == 7);  // capped

    collect(w, PowerUpKind::Speed);
    CHECK(w.player().thrust_level() == 1);

    collect(w, PowerUpKind::Rapid);
    CHECK(w.loadout().rapid_timer > World::kRapidSeconds - 0.1f);

    collect(w, PowerUpKind::Shield);
    CHECK(w.loadout().shield_hits == World::kMaxShield);

    collect(w, PowerUpKind::Missile);
    CHECK(w.loadout().missile_timer > World::kMissileSeconds - 0.1f);

    const int bombs = w.loadout().bombs;
    collect(w, PowerUpKind::Bomb);
    CHECK(w.loadout().bombs == bombs + 1);

    const int lives = w.lives();
    collect(w, PowerUpKind::Life);
    CHECK(w.lives() == lives + 1);
    CHECK(w.power_ups().empty());
}

TEST_CASE("collecting a power-up leaves a burst that fades over its lifetime") {
    World w = quiet_world();
    const Vec2 at = w.player().position();
    collect(w, PowerUpKind::Shield);
    REQUIRE(w.pickup_flashes().size() == 1);
    const PickupFlash& flash = w.pickup_flashes().front();
    CHECK(flash.kind == PowerUpKind::Shield);
    CHECK(std::abs(flash.pos.x - at.x) < 1.0f);
    CHECK(std::abs(flash.pos.y - at.y) < 1.0f);

    const int lifetime_ticks = static_cast<int>(PickupFlash::kLifetime * 120.0f);
    REQUIRE(lifetime_ticks >= 24);  // long enough to see: at least 0.2 s
    run(w, lifetime_ticks / 2);
    REQUIRE(w.pickup_flashes().size() == 1);
    CHECK(w.pickup_flashes().front().progress() > 0.3f);
    CHECK(w.pickup_flashes().front().progress() < 0.7f);
    run(w, lifetime_ticks / 2 + 2);
    CHECK(w.pickup_flashes().empty());
}

TEST_CASE("a dead ship collects nothing and leaves no burst") {
    World w = quiet_world();
    while (w.player().alive()) {
        w.add_bullet(enemy_orb(w.player().position()));
        run(w, 10);
    }
    REQUIRE(w.lives() > 0);
    w.add_power_up(PowerUpKind::Weapon, w.player().position());
    w.tick({});
    CHECK(w.power_ups().size() == 1);
    CHECK(w.pickup_flashes().empty());
    CHECK(w.loadout().weapon_level == 1);
}

TEST_CASE("the larger pickups are collected from further away than before") {
    constexpr float kOldRadius = 16.0f;
    World w = quiet_world();
    const Vec2 at = w.player().position();
    const float pad = w.player().spec().hitbox_radius + 6.0f;
    // Out of reach of the old 16-unit pickup, inside the new one.
    w.add_power_up(PowerUpKind::Weapon, at + Vec2{kOldRadius + pad + 2.0f, 0.0f});
    w.tick({});
    CHECK(w.power_ups().empty());
    CHECK(w.loadout().weapon_level == 2);
    // Still not from anywhere: just beyond the new reach stays on screen.
    w.add_power_up(PowerUpKind::Weapon, at + Vec2{PowerUp::kRadius + pad + 3.0f, 0.0f});
    w.tick({});
    CHECK(w.power_ups().size() == 1);
}

TEST_CASE("power-up counts are capped") {
    World w = quiet_world();
    for (int i = 0; i < 10; ++i) {
        collect(w, PowerUpKind::Weapon);
        collect(w, PowerUpKind::Speed);
        collect(w, PowerUpKind::Bomb);
        collect(w, PowerUpKind::Life);
    }
    CHECK(w.loadout().weapon_level == kMaxWeaponLevel);
    CHECK(w.player().thrust_level() == Player::kMaxThrust);
    CHECK(w.loadout().bombs == World::kMaxBombs);
    CHECK(w.lives() == World::kMaxLives);
}

TEST_CASE("power-ups drift down and disappear off screen") {
    World w = quiet_world();
    w.add_power_up(PowerUpKind::Weapon, {60.0f, 100.0f});
    run(w, 60);
    REQUIRE(w.power_ups().size() == 1);
    CHECK(w.power_ups().front().pos.y > 100.0f);
    run(w, 120 * 20);
    CHECK(w.power_ups().empty());
    CHECK(w.loadout().weapon_level == 1);  // never collected
}

TEST_CASE("rapid fire shortens the cooldown, then wears off") {
    auto volleys = [](World& w) {
        int count = 0;
        PlayerInput fire;
        fire.fire = true;
        const auto tick = static_cast<float>(World::kTickSeconds);
        for (int i = 0; i < 120; ++i) {
            w.tick(fire);
            const bool fresh = std::ranges::any_of(w.bullets(), [&](const Bullet& b) {
                return b.from_player() && b.kind != BulletKind::Missile && b.age <= tick * 1.5f;
            });
            count += fresh ? 1 : 0;
        }
        return count;
    };
    World base = quiet_world(Hull::Aegis);
    World rapid = quiet_world(Hull::Aegis);
    collect(rapid, PowerUpKind::Rapid);
    CHECK(volleys(rapid) > volleys(base) + 3);
    run(rapid, static_cast<int>(World::kRapidSeconds * 120.0f));
    CHECK(rapid.loadout().rapid_timer == 0.0f);
    // Once it wears off the fire rate is back to normal.
    World fresh = quiet_world(Hull::Aegis);
    CHECK(std::abs(volleys(rapid) - volleys(fresh)) <= 1);
}

TEST_CASE("missiles launch while the pod lasts") {
    World w = quiet_world();
    collect(w, PowerUpKind::Missile);
    run(w, 120);
    const auto missiles = std::ranges::count_if(w.bullets(), [](const Bullet& b) { return b.kind == BulletKind::Missile; });
    CHECK(missiles >= 2);
    run(w, static_cast<int>(World::kMissileSeconds * 120.0f) + 400);
    CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return b.kind == BulletKind::Missile; }));
}

TEST_CASE("a new missile pod fires at once, even right after the last one ran out") {
    World w = quiet_world();
    collect(w, PowerUpKind::Missile);
    run(w, static_cast<int>(World::kMissileSeconds * 120.0f) + 2);
    REQUIRE(w.loadout().missile_timer == 0.0f);
    run(w, 600);  // clear the old missiles
    REQUIRE(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return b.kind == BulletKind::Missile; }));
    collect(w, PowerUpKind::Missile);
    w.tick({});  // the pickup lands after this tick's launch check, so the next tick fires
    CHECK(std::ranges::count_if(w.bullets(), [](const Bullet& b) { return b.kind == BulletKind::Missile; }) > 0);
}

TEST_CASE("the shield absorbs hits before the hull") {
    World w = quiet_world(Hull::Lance);
    collect(w, PowerUpKind::Shield);
    const int hp = w.player().hp();
    for (int i = 0; i < World::kMaxShield; ++i) {
        w.add_bullet(enemy_orb(w.player().position()));
        w.tick({});
        run(w, 80);  // past the short grace period
    }
    CHECK(w.loadout().shield_hits == 0);
    CHECK(w.player().hp() == hp);
    w.add_bullet(enemy_orb(w.player().position()));
    w.tick({});
    CHECK(w.player().hp() == hp - 1);
}

TEST_CASE("dying costs a weapon level and thrust, and ends timed power-ups") {
    World w = quiet_world(Hull::Lance);
    collect(w, PowerUpKind::Weapon);
    collect(w, PowerUpKind::Weapon);
    collect(w, PowerUpKind::Speed);
    collect(w, PowerUpKind::Rapid);
    REQUIRE(w.loadout().weapon_level == 3);
    const int lives = w.lives();
    while (w.lives() == lives) {
        if (!w.player().invulnerable()) {
            w.add_bullet(enemy_orb(w.player().position()));
        }
        w.tick({});
    }
    CHECK(w.loadout().weapon_level == 2);
    CHECK(w.player().thrust_level() == 0);
    CHECK(w.loadout().rapid_timer == 0.0f);
}

TEST_CASE("drops are rolled from the weighted table") {
    Rng rng(5);
    std::array<int, kPowerUps.size()> counts{};
    for (int i = 0; i < 20000; ++i) {
        ++counts[static_cast<std::size_t>(roll_power_up(rng))];
    }
    for (int c : counts) {
        CHECK(c > 0);
    }
    // Weapon (weight 26) is far more common than Life (weight 4).
    CHECK(counts[static_cast<std::size_t>(PowerUpKind::Weapon)] > 4 * counts[static_cast<std::size_t>(PowerUpKind::Life)]);
}

// ---------------------------------------------------------------- bombs

TEST_CASE("a smart bomb clears shots and hits everything on screen") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Drone, {100.0f, 200.0f});
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 200.0f});
    w.add_bullet(enemy_orb({200.0f, 300.0f}, {0.0f, 50.0f}));
    const int bombs = w.loadout().bombs;
    PlayerInput bomb;
    bomb.bomb = true;
    w.tick(bomb);
    CHECK(w.loadout().bombs == bombs - 1);
    CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.from_player(); }));
    REQUIRE(w.enemies().size() == 1);  // drone destroyed, tank damaged
    CHECK(w.enemies().front().hp == Catch::Approx(enemy_spec(EnemyKind::Tank).hp - World::kBombDamage));
    CHECK(w.bomb_flash() > 0.0f);
    // Holding the button doesn't fire a second bomb.
    run(w, 10, bomb);
    CHECK(w.loadout().bombs == bombs - 1);
}

TEST_CASE("no bombs left, nothing happens") {
    World w = quiet_world();
    w.loadout().bombs = 0;
    w.spawn_enemy(EnemyKind::Drone, {100.0f, 200.0f});
    PlayerInput bomb;
    bomb.bomb = true;
    w.tick(bomb);
    CHECK(w.enemies().size() == 1);
    CHECK(w.bomb_flash() == 0.0f);
}

// ---------------------------------------------------------------- specials

TEST_CASE("damage dealt charges the special meter") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Tank, {240.0f, 300.0f});
    Bullet b;
    b.kind = BulletKind::Laser;
    b.radius = 3.0f;
    b.damage = 1.0f;
    for (int i = 0; i < 9; ++i) {
        b.pos = {240.0f, 300.0f};
        w.add_bullet(b);
        w.tick({});
    }
    CHECK(w.loadout().special_charge == Catch::Approx(9.0f * World::kChargePerDamage));
}

TEST_CASE("Rail Lance: hold a second, release, and everything in the column takes the hit") {
    World w = quiet_world(Hull::Lance);
    const Vec2 p = w.player().position();
    // Tanks only drift straight down, so they stay put relative to the beam.
    w.spawn_enemy(EnemyKind::Tank, {p.x, 100.0f});
    w.spawn_enemy(EnemyKind::Tank, {p.x + 10.0f, 300.0f});
    w.spawn_enemy(EnemyKind::Tank, {p.x + 150.0f, 300.0f});  // outside the beam
    w.loadout().special_charge = 1.0f;

    // Releasing early cancels and keeps the charge.
    run(w, 30, special(true));
    w.tick(special(false));
    CHECK(w.loadout().special_charge == 1.0f);
    CHECK(w.specials().beam_timer == 0.0f);

    run(w, static_cast<int>(World::kLanceChargeSeconds * 120.0f) + 2, special(true));
    w.tick(special(false));
    CHECK(w.specials().beam_timer > 0.0f);
    CHECK(w.loadout().special_charge == 0.0f);
    const float full = enemy_spec(EnemyKind::Tank).hp;
    REQUIRE(w.enemies().size() == 3);
    for (const auto& e : w.enemies()) {
        const bool in_column = std::abs(e.pos.x - p.x) < 50.0f;
        CHECK(e.hp == Catch::Approx(in_column ? full - World::kBeamDamage : full));
    }
}

TEST_CASE("Rail Lance leaves asteroids above the screen alone") {
    World w = quiet_world(Hull::Lance);
    const Vec2 p = w.player().position();
    w.loadout().special_charge = 1.0f;
    run(w, static_cast<int>(World::kLanceChargeSeconds * 120.0f) + 2, special(true));
    // Placed after charging, so no randomly spawned rock can join it.
    w.background().asteroids().clear();
    BackgroundSim::Asteroid rock;
    rock.pos = {p.x, -40.0f};
    w.background().asteroids().push_back(rock);
    PlayerInput release;
    release.special_released = true;
    w.tick(release);
    REQUIRE(w.specials().beam_timer > 0.0f);
    REQUIRE(w.background().asteroids().size() == 1);
    CHECK(w.background().asteroids().front().hp > 0.0f);
}

TEST_CASE("Rail Lance needs a full meter") {
    World w = quiet_world(Hull::Lance);
    w.loadout().special_charge = 0.9f;
    run(w, 200, special(true));
    w.tick(special(false));
    CHECK(w.specials().beam_timer == 0.0f);
}

TEST_CASE("Bulwark reflects enemy shots from any side as flak") {
    World w = quiet_world(Hull::Aegis);
    w.loadout().special_charge = 1.0f;
    w.tick(special(true));
    REQUIRE(w.specials().dome_timer > 0.0f);
    CHECK(w.loadout().special_charge == 0.0f);
    const Vec2 p = w.player().position();
    w.add_bullet(enemy_orb({p.x, p.y - 40.0f}, {0.0f, 150.0f}));  // from the front
    w.tick({});
    REQUIRE(w.bullets().size() == 1);
    CHECK(w.bullets().front().kind == BulletKind::Flak);
    CHECK(w.bullets().front().from_player());
    CHECK(w.bullets().front().vel.y < 0.0f);
    CHECK_FALSE(w.bullets().front().charges_special);  // reflections don't refill the meter
    CHECK(w.player().hp() == w.player().max_hp());

    run(w, 240);  // the first reflection leaves the screen
    REQUIRE(w.bullets().empty());
    Bullet old = enemy_orb({p.x, p.y + 40.0f}, {0.0f, -150.0f});  // from behind, nearly expired
    old.age = Bullet::kMaxLifetime - 0.05f;
    w.add_bullet(old);
    w.tick({});
    REQUIRE(w.bullets().size() == 1);
    CHECK(w.bullets().front().kind == BulletKind::Flak);
    CHECK(w.bullets().front().age < 0.1f);  // a reflection gets a full lifetime
    CHECK(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return !b.from_player(); }));
    CHECK(w.player().hp() == w.player().max_hp());

    run(w, static_cast<int>(World::kDomeSeconds * 120.0f));
    CHECK(w.specials().dome_timer == 0.0f);
}

TEST_CASE("Bulwark can't be retriggered while the dome is up") {
    World w = quiet_world(Hull::Aegis);
    w.loadout().special_charge = 1.0f;
    w.tick(special(true));
    w.tick(special(false));
    REQUIRE(w.specials().dome_timer > 0.0f);
    run(w, 60);
    const float left = w.specials().dome_timer;
    w.loadout().special_charge = 1.0f;
    w.tick(special(true));
    CHECK(w.loadout().special_charge == 1.0f);  // the full meter is kept
    CHECK(w.specials().dome_timer < left);      // and the dome isn't extended
}

TEST_CASE("specials don't recharge themselves") {
    // Phase Drift's seeking bolts hit a tank without adding to the meter.
    World w = quiet_world(Hull::Wisp);
    const Vec2 p = w.player().position();
    w.spawn_enemy(EnemyKind::Tank, {p.x, p.y - 140.0f});
    w.loadout().special_charge = 1.0f;
    w.tick(special(true));
    REQUIRE(w.loadout().special_charge == 0.0f);
    const float hp_before = w.enemies().front().hp;
    run(w, 60);
    REQUIRE(!w.enemies().empty());
    CHECK(w.enemies().front().hp < hp_before);
    CHECK(w.loadout().special_charge == 0.0f);
}

TEST_CASE("overkill only charges for the damage actually dealt") {
    World w = quiet_world();
    w.spawn_enemy(EnemyKind::Dart, {240.0f, 300.0f});
    Bullet b;
    b.kind = BulletKind::Laser;
    b.radius = 3.0f;
    b.damage = 50.0f;
    b.pos = {240.0f, 300.0f};
    w.add_bullet(b);
    w.tick({});
    CHECK(w.loadout().special_charge == Catch::Approx(enemy_spec(EnemyKind::Dart).hp * World::kChargePerDamage));
}

TEST_CASE("Phase Drift blinks the Wisp, leaves afterimages that fire, and makes it untouchable") {
    World w = quiet_world(Hull::Wisp);
    w.loadout().special_charge = 1.0f;
    const Vec2 start = w.player().position();
    PlayerInput in;
    in.special = true;
    in.move = {1.0f, 0.0f};
    w.tick(in);
    CHECK(w.player().position().x > start.x + World::kDashDistance * 0.8f);
    CHECK(w.specials().afterimages.size() == 3);
    CHECK(w.player().invulnerable());
    const auto bolts = std::ranges::count_if(w.bullets(), [](const Bullet& b) { return b.kind == BulletKind::Bolt; });
    CHECK(bolts >= 9);
    CHECK(w.loadout().special_charge == 0.0f);
}

TEST_CASE("the Wisp charges by grazing shots; other hulls don't") {
    for (const Hull hull : {Hull::Wisp, Hull::Lance}) {
        World w = quiet_world(hull);
        const Vec2 p = w.player().position();
        const float near = w.player().spec().hitbox_radius + 10.0f;  // inside the graze ring, outside the hitbox
        w.add_bullet(enemy_orb({p.x + near + 5.0f, p.y}, {0.0f, 0.0f}));
        run(w, 5);
        if (hull == Hull::Wisp) {
            CHECK(w.loadout().special_charge == Catch::Approx(World::kGrazeCharge));  // once per shot
        } else {
            CHECK(w.loadout().special_charge == 0.0f);
        }
        CHECK(w.player().hp() == w.player().max_hp());
    }
}

TEST_CASE("no graze charge while invulnerable") {
    World w = quiet_world(Hull::Wisp);
    w.player().make_invulnerable(1.0f);
    const Vec2 p = w.player().position();
    const float near = w.player().spec().hitbox_radius + 10.0f;
    w.add_bullet(enemy_orb({p.x + near + 5.0f, p.y}, {0.0f, 0.0f}));
    run(w, 5);
    CHECK(w.loadout().special_charge == 0.0f);
}

TEST_CASE("latched edges trigger actions even without a held state") {
    // A bomb tapped between two ticks: only the edge reaches the world.
    World w = quiet_world();
    const int bombs = w.loadout().bombs;
    PlayerInput tap;
    tap.bomb_pressed = true;
    w.tick(tap);
    CHECK(w.loadout().bombs == bombs - 1);
    w.tick({});
    CHECK(w.loadout().bombs == bombs - 1);  // edges don't repeat

    // A fire tap between ticks still fires a volley.
    REQUIRE(std::ranges::none_of(w.bullets(), [](const Bullet& b) { return b.from_player(); }));
    PlayerInput fire_tap;
    fire_tap.fire_pressed = true;
    w.tick(fire_tap);
    CHECK(std::ranges::any_of(w.bullets(), [](const Bullet& b) { return b.from_player(); }));

    // A held bomb fires once, not every tick.
    PlayerInput hold;
    hold.bomb = true;
    run(w, 30, hold);
    CHECK(w.loadout().bombs == bombs - 2);

    // The Rail Lance fires on a release edge even if the held flag still reads true.
    World l = quiet_world(Hull::Lance);
    l.loadout().special_charge = 1.0f;
    run(l, static_cast<int>(World::kLanceChargeSeconds * 120.0f) + 2, special(true));
    PlayerInput release = special(true);
    release.special_released = true;
    l.tick(release);
    CHECK(l.specials().beam_timer > 0.0f);
}

// ---------------------------------------------------------------- game flow

TEST_CASE("ship select: move to choose, fire to start, back to select after game over") {
    Game game({.seed = 3, .start_hull = std::nullopt, .auto_restart = false});
    REQUIRE(game.screen() == Game::Screen::Select);
    CHECK(game.selected() == Hull::Lance);

    PlayerInput right;
    right.move = {1.0f, 0.0f};
    game.tick(right);
    CHECK(game.selected() == Hull::Aegis);
    game.tick({});
    game.tick(right);
    game.tick({});
    CHECK(game.selected() == Hull::Wisp);
    game.tick(right);  // wraps around
    game.tick({});
    CHECK(game.selected() == Hull::Lance);
    PlayerInput left;
    left.move = {-1.0f, 0.0f};
    game.tick(left);
    game.tick({});
    CHECK(game.selected() == Hull::Wisp);

    PlayerInput fire;
    fire.fire = true;
    game.tick(fire);
    REQUIRE(game.screen() == Game::Screen::Playing);
    CHECK(game.world().hull() == Hull::Wisp);

    // Lose every life, then the game returns to select.
    game.world().set_spawning(false);
    for (int guard = 0; guard < 20000 && game.screen() == Game::Screen::Playing; ++guard) {
        if (game.has_world() && game.world().player().alive() && !game.world().player().invulnerable()) {
            Bullet b;
            b.kind = BulletKind::EnemyOrb;
            b.radius = 5.0f;
            b.pos = game.world().player().position();
            game.world().add_bullet(b);
        }
        game.tick(fire);  // fire held the whole time
    }
    CHECK(game.screen() == Game::Screen::Select);
    // The held fire button must not start a new run immediately.
    for (int i = 0; i < 10; ++i) {
        game.tick(fire);
    }
    CHECK(game.screen() == Game::Screen::Select);
    game.tick({});
    game.tick(fire);
    CHECK(game.screen() == Game::Screen::Playing);
}

TEST_CASE("holding a direction steps through hulls with a repeat delay") {
    Game game({});
    PlayerInput right;
    right.move = {1.0f, 0.0f};
    int changes = 0;
    Hull last = game.selected();
    for (int i = 0; i < 120; ++i) {  // one second held
        game.tick(right);
        if (game.selected() != last) {
            ++changes;
            last = game.selected();
        }
    }
    // One step at once, then one every 0.25 s.
    CHECK(changes >= 4);
    CHECK(changes <= 5);
    CHECK(game.screen() == Game::Screen::Select);
}

TEST_CASE("the fire press that confirms a ship doesn't also use a bomb or special") {
    Game game({.seed = 5, .start_hull = std::nullopt, .auto_restart = false});
    PlayerInput in;
    in.fire = true;
    in.bomb = true;  // held through the confirm
    game.tick({});
    game.tick(in);
    REQUIRE(game.screen() == Game::Screen::Playing);
    const int bombs = game.world().loadout().bombs;
    for (int i = 0; i < 10; ++i) {
        game.tick(in);
    }
    CHECK(game.world().loadout().bombs == bombs);
}

TEST_CASE("a tapped direction steps once on the select screen") {
    Game game({});
    PlayerInput tap;
    tap.right_pressed = true;
    game.tick(tap);
    CHECK(game.selected() == Hull::Aegis);
    game.tick({});
    CHECK(game.selected() == Hull::Aegis);
}

TEST_CASE("game over stays reported once the run has finished") {
    World w = quiet_world();
    w.set_auto_restart(false);
    for (int guard = 0; guard < 20000 && !w.run_finished(); ++guard) {
        if (w.player().alive() && !w.player().invulnerable()) {
            w.add_bullet(enemy_orb(w.player().position()));
        }
        w.tick({});
    }
    REQUIRE(w.run_finished());
    run(w, 500);
    CHECK(w.game_over());
    CHECK(w.run_finished());
}

TEST_CASE("a bomb pressed on the respawn tick goes off") {
    World w = quiet_world();
    w.add_bullet(enemy_orb(w.player().position()));
    for (int guard = 0; guard < 2000 && w.player().alive(); ++guard) {
        w.tick({});
        if (w.player().alive() && !w.player().invulnerable()) {
            w.add_bullet(enemy_orb(w.player().position()));
        }
    }
    REQUIRE_FALSE(w.player().alive());
    const int bombs = w.loadout().bombs;
    PlayerInput tap;
    tap.bomb_pressed = true;
    for (int guard = 0; guard < 2000 && !w.player().alive(); ++guard) {
        w.tick(tap);  // ignored while dead; used on the tick the ship comes back
    }
    REQUIRE(w.player().alive());
    CHECK(w.loadout().bombs == bombs - 1);
}

TEST_CASE("after game over, a released fire button confirms at once") {
    Game game({.seed = 4, .start_hull = Hull::Lance, .auto_restart = false});
    lose_run(game, {});
    REQUIRE(game.screen() == Game::Screen::Select);
    PlayerInput fire;
    fire.fire = true;
    game.tick(fire);
    CHECK(game.screen() == Game::Screen::Playing);
}

TEST_CASE("after game over with fire held, a fresh press confirms even if never released between ticks") {
    Game game({.seed = 4, .start_hull = Hull::Lance, .auto_restart = false});
    PlayerInput fire;
    fire.fire = true;
    lose_run(game, fire);
    REQUIRE(game.screen() == Game::Screen::Select);
    game.tick(fire);
    REQUIRE(game.screen() == Game::Screen::Select);  // still the held press from the run
    PlayerInput again = fire;
    again.fire_pressed = true;  // released and pressed again within one frame
    game.tick(again);
    CHECK(game.screen() == Game::Screen::Playing);
}

TEST_CASE("after game over, a direction held from the run waits before stepping") {
    Game game({.seed = 4, .start_hull = Hull::Lance, .auto_restart = false});
    PlayerInput right;
    right.move = {1.0f, 0.0f};
    lose_run(game, right);
    REQUIRE(game.screen() == Game::Screen::Select);
    const Hull before = game.selected();
    for (int i = 0; i < 20; ++i) {  // under the 0.25 s repeat delay
        game.tick(right);
    }
    CHECK(game.selected() == before);
    for (int i = 0; i < 20; ++i) {
        game.tick(right);
    }
    CHECK(game.selected() != before);
}

TEST_CASE("demo pilot: the Aegis fires Bulwark again after a refill during the dome") {
    World w = quiet_world(Hull::Aegis);
    w.loadout().special_charge = 1.0f;
    w.tick(demo_input(w));
    REQUIRE(w.specials().dome_timer > 0.0f);
    w.loadout().special_charge = 1.0f;  // refilled while the dome is still up
    bool second_dome = false;
    for (int i = 0; i < static_cast<int>(World::kDomeSeconds * 120.0f) + 20; ++i) {
        const float before = w.specials().dome_timer;
        w.tick(demo_input(w));
        second_dome = second_dome || (before <= 0.0f && w.specials().dome_timer > 0.0f);
    }
    CHECK(second_dome);
}

TEST_CASE("demo pilot bombs on its last hull point only with a threat nearby") {
    World w = quiet_world(Hull::Lance);
    run(w, 600);  // spawn protection wears off
    w.player().take_hit(w.player().hp() - 1);
    run(w, 600);  // and the hit's
    REQUIRE(w.player().hp() == 1);
    REQUIRE_FALSE(w.player().invulnerable());
    CHECK_FALSE(demo_input(w).bomb);
    w.add_bullet(enemy_orb(w.player().position() + Vec2{0.0f, -60.0f}));
    CHECK(demo_input(w).bomb);
}

TEST_CASE("a start hull skips the select screen") {
    Game game({.seed = 1, .start_hull = Hull::Aegis, .auto_restart = true});
    CHECK(game.screen() == Game::Screen::Playing);
    CHECK(game.world().hull() == Hull::Aegis);
}
