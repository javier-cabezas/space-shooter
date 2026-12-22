// The hangar: installed parts and paint, salvage, and the hangar and loadout screens.

#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "assets/atlas_manifest.hpp"
#include "core/utf8_path.hpp"
#include "game/demo_pilot.hpp"
#include "game/game.hpp"
#include "game/hangar.hpp"
#include "test_paths.hpp"

using namespace shooter;

namespace {

using Screen = Game::Screen;
using Row = Game::HangarRow;

PlayerInput fire() {
    PlayerInput in;
    in.fire = true;
    in.fire_pressed = true;
    return in;
}

PlayerInput key(bool PlayerInput::* edge) {
    PlayerInput in;
    in.*edge = true;
    return in;
}

/// One tap and a release, so the next tap is fresh.
void tap(Game& game, const PlayerInput& in) {
    game.tick(in);
    game.tick({});
}

/// From the title to the hangar of the first pilot of `hull`'s class, creating one in the
/// first free slot if there is none. The cursor ends on Launch.
void to_hangar(Game& game, Hull hull) {
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Pilots);
    const Roster& roster = game.roster();
    int target = -1;
    for (int i = 0; i < kPilotSlots && target < 0; ++i) {
        const auto& p = roster.pilots[static_cast<std::size_t>(i)];
        target = p && p->hull == hull ? i : -1;
    }
    for (int i = 0; i < kPilotSlots && target < 0; ++i) {
        target = roster.pilots[static_cast<std::size_t>(i)] ? -1 : i;
    }
    REQUIRE(target >= 0);
    while (game.cursor() != target) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    if (game.screen() == Screen::Create) {
        while (game.draft().hull != hull) {
            tap(game, key(&PlayerInput::right_pressed));
        }
        tap(game, key(&PlayerInput::start_pressed));
    }
    REQUIRE(game.screen() == Screen::Hangar);
    REQUIRE(game.pilot()->hull == hull);
}

void to_row(Game& game, Row row) {
    for (int guard = 0; guard < Game::kHangarRows && game.hangar_row() != row; ++guard) {
        tap(game, key(&PlayerInput::up_pressed));
    }
    REQUIRE(game.hangar_row() == row);
}

/// A game whose roster has a pilot of each class, in class order, each with `salvage`.
Game with_salvage(std::int64_t salvage) {
    Game::Options options;
    for (const auto& spec : kHulls) {
        Pilot p = new_pilot(spec.hull, spec.name);
        p.salvage = salvage;
        options.roster.pilots[static_cast<std::size_t>(spec.hull)] = p;
    }
    return Game(options);
}

/// A run flown by a pilot of `hull` (slot 1) with `outfit` and `salvage`, from its hangar.
Game flying(Hull hull, std::uint64_t seed = 3, const Outfit& outfit = {}, std::int64_t salvage = 0) {
    Game::Options options;
    options.seed = seed;
    Pilot p = new_pilot(hull, "TEST");
    if (outfit != Outfit{}) {
        p.outfit = outfit;
    }
    p.salvage = salvage;
    options.roster.pilots[0] = p;
    Game game(options);
    to_hangar(game, hull);
    tap(game, key(&PlayerInput::start_pressed));
    REQUIRE(game.screen() == Screen::Playing);
    return game;
}

void lose_run(Game& game) {
    game.world().set_spawning(false);
    for (int guard = 0; guard < 20000 && game.screen() == Screen::Playing; ++guard) {
        World& w = game.world();
        if (w.player().alive() && !w.player().invulnerable()) {
            Bullet b;
            b.kind = BulletKind::EnemyOrb;
            b.radius = 5.0f;
            b.pos = w.player().position();
            w.add_bullet(b);
        }
        game.tick({});
    }
    REQUIRE(game.screen() == Screen::GameOver);
}

/// Kills an enemy of `kind` with one heavy shot.
void kill(World& w, EnemyKind kind) {
    w.spawn_enemy(kind, {300.0f, 300.0f});
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = {300.0f, 300.0f};
    b.damage = 1000.0f;
    w.add_bullet(b);
    w.tick({});
}

/// Shoots the player until the world's run is over.
void lose_world(World& w) {
    for (int guard = 0; guard < 20000 && !w.game_over(); ++guard) {
        if (w.player().alive() && !w.player().invulnerable()) {
            Bullet b;
            b.kind = BulletKind::EnemyOrb;
            b.radius = 5.0f;
            b.pos = w.player().position();
            w.add_bullet(b);
        }
        w.tick({});
    }
    REQUIRE(w.game_over());
}

/// A world with only the boss of `wave`, in place and fighting.
World boss_world(int wave = 5) {
    World w(Hull::Lance, 7);
    w.set_spawning(false);
    w.background().asteroids().clear();
    w.start_wave(wave);
    w.spawn_boss();
    for (int guard = 0; guard < 2000 && w.boss()->state == Boss::State::Entering; ++guard) {
        w.tick({});
    }
    return w;
}

void pick(Game& game, Game::Action action) {
    for (int i = 0; i < 240; ++i) {
        game.tick({});  // past the game-over menu's delay (harmless elsewhere: no input)
    }
    for (int guard = 0; guard < 10 && game.menu()[static_cast<std::size_t>(game.cursor())] != action; ++guard) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    REQUIRE(game.menu()[static_cast<std::size_t>(game.cursor())] == action);
    tap(game, fire());
}

}  // namespace

// ---------------------------------------------------------------- the old stat levels

TEST_CASE("old stat levels are refunded for what they cost") {
    Upgrades levels;
    CHECK(invested(levels) == 0);
    levels.level(Stat::Armour) = 2;
    levels.level(Stat::Speed) = 1;
    CHECK(invested(levels) == 2 * kUpgradeCosts[0] + kUpgradeCosts[1]);
    // A level past a frame's old cap reads as the cap.
    CHECK(read_level_field(levels, Hull::Lance, "armour", 99));
    CHECK(levels.level(Stat::Armour) == max_level(Hull::Lance, Stat::Armour));
    CHECK_FALSE(read_level_field(levels, Hull::Lance, "charisma", 1));
}

// ---------------------------------------------------------------- the old hangar file

TEST_CASE("a hangar file from before pilots still reads") {
    const Profile p = parse_profile("version=1\nsalvage=4321\nlance.speed=3\nlance.paint=2\naegis.armour=1\n"
                                    "aegis.trail=3\nwisp.special=2\n");
    CHECK(p.salvage == 4321);
    CHECK(p.upgrades(Hull::Lance).level(Stat::Speed) == 3);
    CHECK(p.outfit(Hull::Lance).paint == 2);
    CHECK(p.upgrades(Hull::Aegis).level(Stat::Armour) == 1);
    CHECK(p.outfit(Hull::Aegis).trail == 3);
    CHECK(p.upgrades(Hull::Wisp).level(Stat::Special) == 2);
}

TEST_CASE("a missing, damaged or hand-edited hangar file never stops the game") {
    CHECK(parse_profile("") == Profile{});
    CHECK(parse_profile("garbage\n=\n#comment\nlance.paint=x\n") == Profile{});
    const Profile p = parse_profile(
        "\xEF\xBB\xBFSALVAGE = 50  # hand-edited\n"
        "lance.speed=99\n"      // past the cap: clamped
        "aegis.armour=-4\n"     // below zero: clamped
        "wisp.paint=7\n"        // no such paint
        "wisp.trail=2\n"
        "boat.speed=1\n"        // no such hull
        "lance.charisma=3\n");  // no such stat
    CHECK(p.salvage == 50);
    CHECK(p.upgrades(Hull::Lance).level(Stat::Speed) == max_level(Hull::Lance, Stat::Speed));
    CHECK(p.upgrades(Hull::Aegis).level(Stat::Armour) == 0);
    CHECK(p.outfit(Hull::Wisp).paint == static_cast<int>(kPaints.size()) - 1);
    CHECK(p.outfit(Hull::Wisp).trail == 2);
    CHECK(parse_profile("salvage=-10\n").salvage == 0);
}

TEST_CASE("hangar file edge cases: repeats, huge numbers, CRLF and junk after a number") {
    // The last good value of a repeated key wins; a bad one leaves the earlier value alone.
    CHECK(parse_profile("lance.speed=1\nlance.speed=2\n").upgrades(Hull::Lance).level(Stat::Speed) == 2);
    CHECK(parse_profile("lance.speed=1\nlance.speed=x\n").upgrades(Hull::Lance).level(Stat::Speed) == 1);
    // Numbers too large for any integer clamp like small ones.
    CHECK(parse_profile("salvage=99999999999999999999999\n").salvage == kMaxSalvage);
    CHECK(parse_profile("salvage=9223372036854775807\n").salvage == kMaxSalvage);
    CHECK(parse_profile("salvage=50\nsalvage=-99999999999999999999999\n").salvage == 0);
    CHECK(parse_profile("lance.speed=99999999999\n").upgrades(Hull::Lance).level(Stat::Speed) ==
          max_level(Hull::Lance, Stat::Speed));
    CHECK(parse_profile("lance.speed=2\nlance.speed=-99999999999\n").upgrades(Hull::Lance).level(Stat::Speed) ==
          0);
    // Negative values clamp to zero rather than being skipped (the Wisp's trail starts at 1).
    const Profile negative = parse_profile("aegis.paint=2\naegis.paint=-1\nwisp.trail=-3\n");
    CHECK(negative.outfit(Hull::Aegis).paint == 0);
    CHECK(negative.outfit(Hull::Wisp).trail == 0);
    const Profile crlf = parse_profile("salvage=5\r\nlance.paint=2\r\nwisp.trail=3\r\n");
    CHECK(crlf.salvage == 5);
    CHECK(crlf.outfit(Hull::Lance).paint == 2);
    CHECK(crlf.outfit(Hull::Wisp).trail == 3);
    CHECK(parse_profile("salvage=50abc\n").salvage == 0);
    CHECK(parse_profile("lance.paint=2x\n").outfit(Hull::Lance).paint == 0);
}

TEST_CASE("the wallet stays between zero and its ceiling") {
    std::int64_t wallet = kMaxSalvage;
    add_salvage(wallet, 1);
    CHECK(wallet == kMaxSalvage);
    add_salvage(wallet, std::numeric_limits<std::int64_t>::max());
    CHECK(wallet == kMaxSalvage);
    std::vector<Part> spares{standard_part(PartKind::Core, 0, 3)};
    CHECK(scrap_spare(spares, wallet, 0));
    CHECK(wallet == kMaxSalvage);
    add_salvage(wallet, std::numeric_limits<std::int64_t>::min());
    CHECK(wallet == 0);
    // Even a wallet out of range comes back into it, without overflowing.
    wallet = std::numeric_limits<std::int64_t>::max();
    add_salvage(wallet, 1);
    CHECK(wallet == kMaxSalvage);
    wallet = std::numeric_limits<std::int64_t>::min();
    add_salvage(wallet, -1);
    CHECK(wallet == 0);

    // Banking a run into a full wallet keeps it full.
    Game game = flying(Hull::Lance, 3, {}, std::numeric_limits<std::int64_t>::max());
    game.world().set_spawning(false);
    kill(game.world(), EnemyKind::Tank);
    REQUIRE(game.world().salvage() > 0);
    lose_run(game);
    CHECK(game.pilot()->salvage == kMaxSalvage);
}

TEST_CASE("paint and trail names and sprites never read past their tables") {
    CHECK(paint_name(-5) == kPaints.front());
    CHECK(paint_name(99) == kPaints.back());
    CHECK(trail_name(-1) == kTrails.front());
    CHECK(trail_name(42) == kTrails.back());
    CHECK(paint_sprite(Hull::Aegis, 0) == hull_spec(Hull::Aegis).sprite);
    CHECK(paint_sprite(Hull::Aegis, 2) == "player_aegis_p2");
    CHECK(paint_sprite(Hull::Aegis, 99) == "player_aegis_p3");
    CHECK(trail_sprite(-1) == kTrailSprites.front());
}

TEST_CASE("hulls leave the factory with stock parts, the Wisp burning blue") {
    const Profile p;
    for (const auto& spec : kHulls) {
        CHECK(p.upgrades(spec.hull) == Upgrades{});
        CHECK(p.outfit(spec.hull).parts == stock_parts());
        CHECK(p.outfit(spec.hull).paint == 0);
    }
    CHECK(trail_sprite(p.outfit(Hull::Wisp).trail) == "fx_flame_blue");
    CHECK(trail_sprite(p.outfit(Hull::Lance).trail) == "fx_flame");
    CHECK(paint_sprite(Hull::Aegis, 0) == "player_aegis");
    CHECK(paint_sprite(Hull::Aegis, 2) == "player_aegis_p2");
}

TEST_CASE("every paint and engine colour is in the baked atlas") {
    std::ifstream in(path_from_utf8(test::kSourceDir) / "assets" / "baked" / "atlas.txt");
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    const auto atlas = parse_atlas_manifest(text.str());
    REQUIRE(atlas);
    for (const auto& spec : kHulls) {
        for (int paint = 0; paint < static_cast<int>(kPaints.size()); ++paint) {
            const std::string name(paint_sprite(spec.hull, paint));
            INFO(name);
            const AtlasRegion* region = atlas->find(name);
            REQUIRE(region != nullptr);
            // Every paint is the same hull, so the same size.
            const AtlasRegion* factory = atlas->find(spec.sprite);
            REQUIRE(factory != nullptr);
            CHECK(region->w == factory->w);
            CHECK(region->h == factory->h);
        }
    }
    for (const auto sprite : kTrailSprites) {
        INFO(sprite);
        CHECK(atlas->find(sprite) != nullptr);
    }
}

// ---------------------------------------------------------------- in play

TEST_CASE("parts change the ship in play") {
    Outfit o;
    o.parts.at(3) = standard_part(PartKind::Plating, 0, 1);  // +1 hull point
    o.parts.at(2) = standard_part(PartKind::Engine, 0, 2);   // +12% speed
    o.parts.at(0) = standard_part(PartKind::Core, 0, 3);     // +30% damage, +10% fire rate
    o.parts.at(4) = standard_part(PartKind::Reactor, 0, 2);  // +30% special charge
    World stock(Hull::Aegis, 1);
    World built(Hull::Aegis, 1, 1, o);
    CHECK(built.player().max_hp() == stock.player().max_hp() + 1);
    CHECK(built.player().hp() == built.player().max_hp());
    CHECK(built.player().max_speed() == Catch::Approx(stock.player().max_speed() * 1.12f));

    // Damage: each primary shot hits harder.
    for (World* w : {&stock, &built}) {
        w->set_spawning(false);
        PlayerInput shoot;
        shoot.fire = true;
        w->tick(shoot);
        REQUIRE_FALSE(w->bullets().empty());
    }
    CHECK(built.bullets().front().damage == Catch::Approx(stock.bullets().front().damage * 1.3f));

    // Special charge: the same hit fills the meter faster.
    for (World* w : {&stock, &built}) {
        w->spawn_enemy(EnemyKind::Tank, {300.0f, 300.0f});
        Bullet b;
        b.kind = BulletKind::Laser;
        b.pos = {300.0f, 300.0f};
        b.damage = 2.0f;
        w->add_bullet(b);
        w->loadout().special_charge = 0.0f;
        w->tick({});
    }
    CHECK(built.loadout().special_charge == Catch::Approx(stock.loadout().special_charge * 1.3f));
}

TEST_CASE("kills give salvage") {
    World w(Hull::Lance, 1);
    w.set_spawning(false);
    w.background().asteroids().clear();
    kill(w, EnemyKind::Drone);
    CHECK(w.salvage() == enemy_spec(EnemyKind::Drone).score / World::kScorePerSalvage);
    kill(w, EnemyKind::Tank);
    CHECK(w.salvage() == (enemy_spec(EnemyKind::Drone).score + enemy_spec(EnemyKind::Tank).score) / World::kScorePerSalvage);
    CHECK(w.salvage() > 0);
}

TEST_CASE("salvage left over from a kill counts towards the next") {
    World w(Hull::Lance, 1);
    w.set_spawning(false);
    w.background().asteroids().clear();
    REQUIRE(enemy_spec(EnemyKind::Drone).score < World::kScorePerSalvage);
    for (int i = 0; i < 10; ++i) {
        kill(w, EnemyKind::Drone);
    }
    CHECK(w.salvage() == 10 * enemy_spec(EnemyKind::Drone).score / World::kScorePerSalvage);
}

TEST_CASE("a boss pays salvage, its escorts pay none") {
    World w = boss_world();
    w.boss()->phase = 1;
    for (int guard = 0; guard < 2000 && w.enemies().empty(); ++guard) {
        w.tick({});
    }
    REQUIRE_FALSE(w.enemies().empty());
    REQUIRE(w.enemies().front().minion);
    const auto escorts = w.enemies().size();
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = w.enemies().front().pos;
    b.damage = 100.0f;
    w.add_bullet(b);
    w.tick({});
    REQUIRE(w.enemies().size() == escorts - 1);
    CHECK(w.salvage() == 0);

    const int loop = w.boss()->loop;
    w.boss()->hp = 1.0f;
    w.boss()->phase = 2;
    b.pos = w.boss()->pos;
    b.damage = 10.0f;
    w.add_bullet(b);
    w.tick({});
    for (int guard = 0; guard < 2000 && w.boss().has_value(); ++guard) {
        w.tick({});
    }
    REQUIRE_FALSE(w.boss().has_value());
    CHECK(w.salvage() == static_cast<std::int64_t>(World::kBossSalvage) * (loop + 1));
}

TEST_CASE("each time round, the boss pays more salvage") {
    World w = boss_world(10);
    REQUIRE(w.boss()->loop == 1);
    w.boss()->hp = 1.0f;
    w.boss()->phase = 2;
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = w.boss()->pos;
    b.damage = 10.0f;
    w.add_bullet(b);
    for (int guard = 0; guard < 2000 && w.boss().has_value(); ++guard) {
        w.tick({});
    }
    REQUIRE_FALSE(w.boss().has_value());
    CHECK(w.salvage() == 2 * static_cast<std::int64_t>(World::kBossSalvage));
}

TEST_CASE("kills after game over pay no salvage") {
    World w(Hull::Lance, 1);
    w.set_spawning(false);
    w.background().asteroids().clear();
    lose_world(w);
    const auto salvage = w.salvage();
    kill(w, EnemyKind::Tank);
    CHECK(w.salvage() == salvage);
}

TEST_CASE("parts apply once: not again on respawn or on the next run") {
    Outfit o;
    o.parts.at(3) = standard_part(PartKind::Plating, 0, 2);
    o.parts.at(2) = standard_part(PartKind::Engine, 0, 1);
    World w(Hull::Aegis, 1, 1, o);
    w.set_spawning(false);
    const int hp = w.player().max_hp();
    const float speed = w.player().max_speed();
    const int lives = w.lives();
    for (int guard = 0; guard < 20000 && w.lives() == lives; ++guard) {
        if (w.player().alive() && !w.player().invulnerable()) {
            Bullet b;
            b.kind = BulletKind::EnemyOrb;
            b.radius = 5.0f;
            b.pos = w.player().position();
            w.add_bullet(b);
        }
        w.tick({});
    }
    REQUIRE(w.lives() == lives - 1);
    for (int guard = 0; guard < 2000 && !w.player().alive(); ++guard) {
        w.tick({});
    }
    REQUIRE(w.player().alive());
    CHECK(w.player().max_hp() == hp);
    CHECK(w.player().hp() == hp);
    CHECK(w.player().max_speed() == speed);

    // The next run starts from the same outfit, not from the last run's ship.
    Game game = flying(Hull::Aegis, 3, o);
    lose_run(game);
    pick(game, Game::Action::Retry);
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().player().max_hp() == hp);
    CHECK(game.world().player().max_speed() == speed);
}

TEST_CASE("runs with the same seed and outfit play out the same") {
    auto fly = [](World w) {
        for (int i = 0; i < 2400; ++i) {
            w.tick(demo_input(w));
        }
        return std::tuple{w.score(), w.salvage(), w.player().position().x, w.player().position().y, w.enemies().size()};
    };
    // Stock parts are exactly the stock ship.
    const bool stock_same = fly(World(Hull::Wisp, 9)) == fly(World(Hull::Wisp, 9, 1, stock_outfit(Hull::Wisp)));
    CHECK(stock_same);
    Outfit o;
    o.parts.at(0) = standard_part(PartKind::Core, 0, 3);
    o.parts.at(2) = standard_part(PartKind::Engine, 0, 2);
    o.paint = 2;
    const bool built_same = fly(World(Hull::Lance, 4, 1, o)) == fly(World(Hull::Lance, 4, 1, o));
    CHECK(built_same);
}

TEST_CASE("a reactor speeds up the Wisp's graze charge too") {
    Outfit o = stock_outfit(Hull::Wisp);
    o.parts.at(4) = standard_part(PartKind::Reactor, 0, 2);
    for (const bool built : {false, true}) {
        World w = built ? World(Hull::Wisp, 1, 1, o) : World(Hull::Wisp, 1);
        w.set_spawning(false);
        w.background().asteroids().clear();
        const Vec2 p = w.player().position();
        const float near = w.player().spec().hitbox_radius + 10.0f;  // inside the graze ring, outside the hitbox
        Bullet b;
        b.kind = BulletKind::EnemyOrb;
        b.radius = 5.0f;
        b.pos = {p.x + near + 5.0f, p.y};
        w.add_bullet(b);
        for (int i = 0; i < 5; ++i) {
            w.tick({});
        }
        const float rate = built ? 1.3f : 1.0f;
        CHECK(w.loadout().special_charge == Catch::Approx(World::kGrazeCharge * rate));
    }
}

// ---------------------------------------------------------------- the screen

TEST_CASE("the hangar opens on Launch after picking a pilot, and Back returns to the pilots") {
    Game game = with_salvage(0);
    to_hangar(game, Hull::Aegis);
    CHECK(game.hangar_row() == Row::Launch);
    CHECK(game.pilot()->hull == Hull::Aegis);
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Pilots);
    CHECK(game.cursor() == static_cast<int>(Hull::Aegis));  // on the pilot just left
}

TEST_CASE("the loadout fits a spare, keeps what it replaces, and is saved") {
    Game::Options options;
    Pilot p = new_pilot(Hull::Lance, "FITTER");
    p.spares = {standard_part(PartKind::Core, 0, 1), standard_part(PartKind::Plating, 0, 2),
                standard_part(PartKind::Core, 0, 3)};
    options.roster.pilots[0] = p;
    Game game(options);
    to_hangar(game, Hull::Lance);
    to_row(game, Row::Loadout);
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Loadout);
    REQUIRE(game.loadout_slot() == 0);  // the core
    CHECK_FALSE(game.choosing_spare());
    CHECK(game.offer() == nullptr);  // showing what is fitted
    CHECK(game.spares_for(0).size() == 2);

    // Confirm opens the spares that fit; up and down go through them, round and round.
    tap(game, fire());
    REQUIRE(game.choosing_spare());
    REQUIRE(game.offer() != nullptr);
    CHECK(part_mark(game.offer()->level) == 1);
    tap(game, key(&PlayerInput::down_pressed));
    REQUIRE(game.offer() != nullptr);
    CHECK(part_mark(game.offer()->level) == 3);
    tap(game, key(&PlayerInput::down_pressed));
    CHECK(part_mark(game.offer()->level) == 1);
    tap(game, key(&PlayerInput::up_pressed));
    REQUIRE(game.offer() != nullptr);
    CHECK(part_mark(game.offer()->level) == 3);
    // Back closes the list and stays on the slot.
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Loadout);
    CHECK_FALSE(game.choosing_spare());
    CHECK(game.offer() == nullptr);
    tap(game, fire());
    tap(game, key(&PlayerInput::down_pressed));
    REQUIRE(part_mark(game.offer()->level) == 3);

    const auto version = game.pilot_version(0);
    tap(game, fire());  // install the Mk III; the stock core isn't kept
    CHECK_FALSE(game.choosing_spare());
    CHECK(game.offer() == nullptr);
    CHECK(part_mark(game.pilot()->outfit.parts.at(0).level) == 3);
    CHECK(game.pilot()->spares.size() == 2);
    CHECK(game.pilot_version(0) != version);

    // Swap back to the Mk I: now the Mk III goes into the spares.
    tap(game, fire());
    REQUIRE(game.offer() != nullptr);
    REQUIRE(part_mark(game.offer()->level) == 1);
    tap(game, fire());
    CHECK(part_mark(game.pilot()->outfit.parts.at(0).level) == 1);
    CHECK(game.pilot()->spares.size() == 2);
    CHECK(game.spares_for(0).size() == 1);
    CHECK(part_mark(game.pilot()->spares[game.spares_for(0)[0]].level) == 3);

    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Hangar);
    CHECK(game.hangar_row() == Row::Loadout);
}

TEST_CASE("a slot no spare fits is refused, and Bomb scraps the spare shown") {
    Game::Options options;
    Pilot p = new_pilot(Hull::Wisp, "SCRAPPER");
    p.spares = {standard_part(PartKind::Plating, 0, 2)};
    p.salvage = 10;
    options.roster.pilots[0] = p;
    Game game(options);
    to_hangar(game, Hull::Wisp);
    to_row(game, Row::Loadout);
    tap(game, fire());
    tap(game, fire());  // the core: nothing fits
    CHECK(game.offer() == nullptr);
    CHECK(game.refused() < 0.1f);

    tap(game, key(&PlayerInput::right_pressed));
    REQUIRE(game.loadout_slot() == 3);  // plating, across from the core
    CHECK(game.refused() > 1.0f);       // the flash stays with the slot it was for
    tap(game, fire());
    REQUIRE(game.offer() != nullptr);
    tap(game, key(&PlayerInput::bomb_pressed));
    CHECK(game.pilot()->spares.empty());
    CHECK_FALSE(game.choosing_spare());  // nothing left to choose from
    CHECK(game.pilot()->salvage == 10 + scrap_value(standard_part(PartKind::Plating, 0, 2)));
    CHECK(game.pilot()->outfit.parts.at(3) == stock_part(PartKind::Plating));
}

TEST_CASE("scrapping the last spare of the list keeps the list open on the one above") {
    Game::Options options;
    Pilot p = new_pilot(Hull::Wisp, "SCRAPPER");
    p.spares = {standard_part(PartKind::Plating, 0, 2), standard_part(PartKind::Plating, 0, 3)};
    options.roster.pilots[0] = p;
    Game game(options);
    to_hangar(game, Hull::Wisp);
    to_row(game, Row::Loadout);
    tap(game, fire());
    tap(game, key(&PlayerInput::right_pressed));
    REQUIRE(game.loadout_slot() == 3);
    tap(game, fire());
    tap(game, key(&PlayerInput::down_pressed));
    REQUIRE(game.spare_line() == 1);
    tap(game, key(&PlayerInput::bomb_pressed));
    CHECK(game.pilot()->spares.size() == 1);
    CHECK(game.choosing_spare());
    CHECK(game.spare_line() == 0);
    REQUIRE(game.offer() != nullptr);
    CHECK(part_mark(game.offer()->level) == 2);
}

TEST_CASE("a spare only goes in a slot of its own kind") {
    Outfit outfit = stock_outfit(Hull::Lance);
    std::vector<Part> spares = {standard_part(PartKind::Plating, 0, 2)};
    const Outfit before = outfit;
    CHECK_FALSE(install_spare(outfit, spares, 0, 0));   // a core slot
    CHECK_FALSE(install_spare(outfit, spares, 6, 0));   // a module bay
    CHECK_FALSE(install_spare(outfit, spares, -1, 0));
    CHECK_FALSE(install_spare(outfit, spares, kPartSlots, 0));
    CHECK_FALSE(install_spare(outfit, spares, 3, 1));   // no such spare
    CHECK(outfit.parts.slots == before.parts.slots);
    REQUIRE(spares.size() == 1);
    CHECK(install_spare(outfit, spares, 3, 0));
    CHECK(spares.empty());
}

TEST_CASE("a held left or right waits a full delay after moving to another line") {
    Game game({});
    to_hangar(game, Hull::Lance);
    to_row(game, Row::Paint);
    PlayerInput hold;
    hold.move.x = 1.0f;
    game.tick(hold);  // a fresh push steps at once
    REQUIRE(game.pilot()->outfit.paint == 1);
    for (int i = 0; i < 28; ++i) {
        game.tick(hold);  // just short of the repeat
    }
    REQUIRE(game.pilot()->outfit.paint == 1);
    PlayerInput down = hold;
    down.down_pressed = true;
    game.tick(down);
    REQUIRE(game.hangar_row() == Row::Engine);
    const int trail = game.pilot()->outfit.trail;
    for (int i = 0; i < 20; ++i) {
        game.tick(hold);
    }
    CHECK(game.pilot()->outfit.trail == trail);
}

TEST_CASE("paint and engine colour step both ways and wrap") {
    Game game({});
    to_hangar(game, Hull::Lance);
    to_row(game, Row::Paint);
    tap(game, key(&PlayerInput::right_pressed));
    CHECK(game.pilot()->outfit.paint == 1);
    tap(game, key(&PlayerInput::left_pressed));
    tap(game, key(&PlayerInput::left_pressed));
    CHECK(game.pilot()->outfit.paint == static_cast<int>(kPaints.size()) - 1);
    tap(game, key(&PlayerInput::down_pressed));
    REQUIRE(game.hangar_row() == Row::Engine);
    tap(game, fire());  // fire steps forward too
    CHECK(game.pilot()->outfit.trail == 1);
}

TEST_CASE("the difficulty is changed in the hangar, kept with the pilot and used in every flight") {
    Game game({});
    to_hangar(game, Hull::Lance);
    REQUIRE(game.pilot()->challenge == Challenge::Normal);
    to_row(game, Row::Challenge);
    const auto version = game.pilot_version(*game.pilot_slot());
    tap(game, fire());
    CHECK(game.pilot()->challenge == Challenge::SuperEasy);
    CHECK(game.pilot_version(*game.pilot_slot()) != version);  // so it is saved
    tap(game, key(&PlayerInput::right_pressed));
    CHECK(game.pilot()->challenge == Challenge::Normal);
    tap(game, key(&PlayerInput::left_pressed));
    CHECK(game.pilot()->challenge == Challenge::SuperEasy);
    tap(game, key(&PlayerInput::start_pressed));
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().challenge() == Challenge::SuperEasy);
}

TEST_CASE("the run flies the ship as built in the hangar") {
    Game::Options options;
    Pilot p = new_pilot(Hull::Aegis, "BUILT");
    p.spares = {standard_part(PartKind::Plating, 0, 1)};
    options.roster.pilots[0] = p;
    Game game(options);
    to_hangar(game, Hull::Aegis);
    to_row(game, Row::Loadout);
    tap(game, fire());
    tap(game, key(&PlayerInput::right_pressed));  // the plating
    tap(game, fire());
    tap(game, fire());
    REQUIRE(game.pilot()->outfit.parts.at(3).level == 1);
    tap(game, key(&PlayerInput::back_pressed));
    to_row(game, Row::Paint);
    tap(game, fire());
    tap(game, key(&PlayerInput::start_pressed));  // Start launches from any line
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().outfit() == game.pilot()->outfit);
    CHECK(game.world().player().max_hp() == 2 + hull_spec(Hull::Aegis).armour + 1);
}

TEST_CASE("a run's salvage is banked once when it ends, and the hangar is a step away") {
    Game game = flying(Hull::Lance);
    game.world().set_spawning(false);
    kill(game.world(), EnemyKind::Tank);
    const std::int64_t earned = game.world().salvage();
    REQUIRE(earned > 0);
    lose_run(game);
    CHECK(game.pilot()->salvage == earned);
    CHECK(game.last_salvage() == earned);
    for (int i = 0; i < 200; ++i) {
        game.tick({});  // lingering on the game-over screen banks nothing more
    }
    CHECK(game.pilot()->salvage == earned);

    for (int guard = 0; guard < 10 && game.menu()[static_cast<std::size_t>(game.cursor())] != Game::Action::OpenHangar;
         ++guard) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Hangar);
    CHECK(game.pilot()->hull == Hull::Lance);
    CHECK_FALSE(game.has_world());
    CHECK(game.pilot()->salvage == earned);
}

TEST_CASE("leaving a run early keeps its salvage") {
    for (const auto leave : {Game::Action::Restart, Game::Action::QuitToTitle}) {
        Game game = flying(Hull::Lance);
        game.world().set_spawning(false);
        kill(game.world(), EnemyKind::Tank);
        const std::int64_t earned = game.world().salvage();
        tap(game, key(&PlayerInput::pause_pressed));
        REQUIRE(game.screen() == Screen::Paused);
        for (int guard = 0; guard < 10 && game.menu()[static_cast<std::size_t>(game.cursor())] != leave; ++guard) {
            tap(game, key(&PlayerInput::down_pressed));
        }
        tap(game, fire());
        CHECK(game.pilot()->salvage == earned);
        game.bank_salvage();  // as the window closing would: nothing twice
        CHECK(game.pilot()->salvage == earned);
    }
}

TEST_CASE("each run banks its own salvage, even when it earns none") {
    Game game = flying(Hull::Lance);
    game.world().set_spawning(false);
    kill(game.world(), EnemyKind::Tank);
    const std::int64_t earned = game.world().salvage();
    REQUIRE(earned > 0);
    tap(game, key(&PlayerInput::pause_pressed));
    pick(game, Game::Action::Restart);
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.pilot()->salvage == earned);
    CHECK(game.world().salvage() == 0);

    lose_run(game);  // the second run earns nothing
    CHECK(game.last_salvage() == 0);
    CHECK(game.pilot()->salvage == earned);

    pick(game, Game::Action::Retry);
    game.world().set_spawning(false);
    kill(game.world(), EnemyKind::Tank);
    lose_run(game);
    CHECK(game.last_salvage() == earned);
    CHECK(game.pilot()->salvage == 2 * earned);
}
