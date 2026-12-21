// Ship parts: what each carries, how they add up and change the ship in play, crates found in
// flight, the hold, and traders between waves.

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/rng.hpp"
#include "game/game.hpp"
#include "game/parts.hpp"

using namespace shooter;

namespace {

using Screen = Game::Screen;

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

void tap(Game& game, const PlayerInput& in) {
    game.tick(in);
    game.tick({});
}

/// An outfit with `part` installed in the first slot of its kind.
Outfit with_part(const Part& part, Hull hull = Hull::Lance) {
    Outfit o = stock_outfit(hull);
    for (int i = 0; i < kPartSlots; ++i) {
        if (slot_kind(i) == part.kind) {
            o.parts.at(i) = part;
            break;
        }
    }
    return o;
}

/// A quiet world: nothing spawns and no asteroids drift by.
World quiet(const Outfit& outfit, Hull hull = Hull::Lance) {
    World w(hull, 1, 1, outfit);
    w.set_spawning(false);
    w.background().asteroids().clear();
    return w;
}

void kill(World& w, EnemyKind kind) {
    w.spawn_enemy(kind, {300.0f, 300.0f});
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = {300.0f, 300.0f};
    b.damage = 1000.0f;
    w.add_bullet(b);
    w.tick({});
}

void hit_player(World& w) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.radius = 5.0f;
    b.pos = w.player().position();
    w.add_bullet(b);
    w.tick({});
}

/// A game flying `pilot` (slot 1) from its hangar.
Game flying(const Pilot& pilot, std::uint64_t seed = 3) {
    Game::Options options;
    options.seed = seed;
    options.roster.pilots[0] = pilot;
    Game game(options);
    tap(game, fire());
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Hangar);
    tap(game, key(&PlayerInput::start_pressed));
    REQUIRE(game.screen() == Screen::Playing);
    return game;
}

/// Brings in the wave-5 boss and brings it down, ticking the game until something other than
/// play shows (the trader) or the next wave has begun.
void beat_boss(Game& game) {
    World& w = game.world();
    w.background().asteroids().clear();
    w.start_wave(5);
    w.spawn_boss();
    for (int guard = 0; guard < 2000 && w.boss()->state == Boss::State::Entering; ++guard) {
        game.tick({});
    }
    w.boss()->hp = 1.0f;
    w.boss()->phase = 2;
    w.player().make_invulnerable(60.0f);
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = w.boss()->pos;
    b.damage = 10.0f;
    w.add_bullet(b);
    for (int guard = 0; guard < 4000 && game.screen() == Screen::Playing && w.wave().number == 5; ++guard) {
        game.tick({});
    }
}

}  // namespace

// ---------------------------------------------------------------- the parts

TEST_CASE("each part carries only its kind's stats, within each stat's most") {
    std::set<std::string> names;
    for (int k = 0; k < kPartKinds; ++k) {
        const auto kind = static_cast<PartKind>(k);
        CHECK_FALSE(kind_stats(kind).empty());
        CHECK(stock_part(kind).stats == std::array<int, kPartStatCount>{});
        for (int line = 0; line < part_lines(kind); ++line) {
            for (int mark = 1; mark <= kMaxMark; ++mark) {
                const Part p = standard_part(kind, line, mark);
                INFO(p.name);
                CHECK(p.kind == kind);
                CHECK(p.level == mark);
                CHECK(clean_part_name(p.name) == p.name);  // every letter is in the font
                CHECK(names.insert(p.name).second);
                bool adds = false;
                for (const auto& spec : kPartStats) {
                    CHECK(p.stat(spec.stat) >= 0);
                    CHECK(p.stat(spec.stat) <= spec.max);
                    if (!carries(kind, spec.stat)) {
                        CHECK(p.stat(spec.stat) == 0);
                    }
                    adds = adds || p.stat(spec.stat) > 0;
                }
                CHECK(adds);
                if (mark > 1) {
                    // A higher mark is never worse at anything, and costs more.
                    const Part lower = standard_part(kind, line, mark - 1);
                    for (const auto& spec : kPartStats) {
                        CHECK(p.stat(spec.stat) >= lower.stat(spec.stat));
                    }
                    CHECK(part_value(p) > part_value(lower));
                }
            }
        }
    }
    CHECK(part_lines(PartKind::Module) == 2);
    CHECK(part_value(stock_part(PartKind::Core)) == 0);
    CHECK(scrap_value(standard_part(PartKind::Core, 0, 2)) == kMarkPrices[2] / 4);
}

TEST_CASE("the ship's stats are its parts added up, each capped") {
    CHECK(ship_stats(stock_parts()) == ShipStats{});
    Parts parts = stock_parts();
    parts.at(1) = standard_part(PartKind::Wings, 0, 3);   // +45% handling, +6% speed
    parts.at(2) = standard_part(PartKind::Engine, 0, 3);  // +18% speed, +10% handling
    parts.at(6) = standard_part(PartKind::Module, 1, 3);  // +30% salvage
    parts.at(7) = standard_part(PartKind::Module, 1, 3);  // and again
    const ShipStats s = ship_stats(parts);
    CHECK(s.get(PartStat::Speed) == 24);
    CHECK(s.get(PartStat::Handling) == 55);
    CHECK(s.get(PartStat::SalvageFind) == 60);
    CHECK(s.scale(PartStat::Speed) == Catch::Approx(1.24f));

    // However the parts were made, no stat passes its most, and a kind's foreign stat is ignored.
    parts.at(3).stat(PartStat::HullPoints) = 999;
    parts.at(3).stat(PartStat::FireRate) = 50;
    const ShipStats capped = ship_stats(parts);
    CHECK(capped.get(PartStat::HullPoints) == stat_spec(PartStat::HullPoints).max);
    CHECK(capped.get(PartStat::FireRate) == 0);
}

TEST_CASE("found parts are any kind, and deeper waves find better marks") {
    Rng rng(42);
    std::set<PartKind> kinds;
    int early_mk3 = 0;
    int late_mk3 = 0;
    for (int i = 0; i < 3000; ++i) {
        const Part early = roll_part(rng, 1);
        kinds.insert(early.kind);
        early_mk3 += early.level == 3 ? 1 : 0;
        CHECK(early.level >= 1);
        late_mk3 += roll_part(rng, 20).level == 3 ? 1 : 0;
        CHECK(roll_part(rng, 1, 2).level >= 2);
    }
    CHECK(kinds.size() == static_cast<std::size_t>(kPartKinds));
    CHECK(early_mk3 == 0);
    CHECK(late_mk3 > 300);
}

// ---------------------------------------------------------------- in play

TEST_CASE("a shield emitter starts each life shielded and recharges a lost layer") {
    World w = quiet(with_part(standard_part(PartKind::Shield, 0, 3)));  // 2 layers, +25% recharge
    CHECK(w.loadout().shield_hits == 2);
    hit_player(w);
    REQUIRE(w.loadout().shield_hits == 1);
    CHECK(w.player().hp() == w.player().max_hp());
    const float seconds = shield_recharge_seconds(w.stats());
    CHECK(seconds == Catch::Approx(kShieldRechargeSeconds / 1.25f));
    const auto ticks = static_cast<int>(seconds / static_cast<float>(World::kTickSeconds));
    for (int i = 0; i < ticks - 5; ++i) {
        w.tick({});
    }
    CHECK(w.loadout().shield_hits == 1);
    for (int i = 0; i < 10; ++i) {
        w.tick({});
    }
    CHECK(w.loadout().shield_hits == 2);
    for (int i = 0; i < 2000; ++i) {
        w.tick({});
    }
    CHECK(w.loadout().shield_hits == 2);  // never past the emitter's layers by itself

    // A stock ship has no shield to recharge.
    World stock = quiet(stock_outfit(Hull::Lance));
    CHECK(stock.loadout().shield_hits == 0);
}

TEST_CASE("a weapon core's fire rate fires more often") {
    const auto shots = [](const Outfit& o) {
        World w = quiet(o);
        PlayerInput hold;
        hold.fire = true;
        int fired = 0;
        for (int i = 0; i < 1200; ++i) {
            const auto before = w.bullets().size();
            w.tick(hold);
            fired += w.bullets().size() > before ? 1 : 0;
        }
        return fired;
    };
    const int stock = shots(stock_outfit(Hull::Lance));
    const int fast = shots(with_part(standard_part(PartKind::Core, 0, 3)));  // +10% fire rate
    CHECK(fast > stock);
    CHECK(static_cast<float>(fast) == Catch::Approx(static_cast<float>(stock) * 1.1f).margin(2.0f));
}

TEST_CASE("a reactor adds bombs, and a salvage scanner salvage") {
    const World stock = quiet(stock_outfit(Hull::Lance));
    const World built = quiet(with_part(standard_part(PartKind::Reactor, 0, 3)));
    CHECK(built.loadout().bombs == stock.loadout().bombs + 1);
    CHECK(built.max_bombs() == World::kMaxBombs + 1);

    World plain = quiet(stock_outfit(Hull::Lance));
    World scanned = quiet(with_part(standard_part(PartKind::Module, 1, 3)));  // +30%
    for (int i = 0; i < 10; ++i) {
        kill(plain, EnemyKind::Tank);
        kill(scanned, EnemyKind::Tank);
    }
    REQUIRE(plain.salvage() > 0);
    CHECK(scanned.salvage() == plain.salvage() + plain.salvage() * 30 / 100);
}

// ---------------------------------------------------------------- crates and the hold

TEST_CASE("flying through a crate puts its part in the hold, while there is room") {
    World w = quiet(stock_outfit(Hull::Lance));
    w.set_cargo_room(1);
    const Part part = standard_part(PartKind::Engine, 0, 2);
    const Vec2 at = w.player().position();
    w.add_crate(part, at);
    w.tick({});
    REQUIRE(w.found().size() == 1);
    CHECK(w.found().front() == part);
    CHECK(w.crates().empty());
    CHECK(w.cargo_full());

    // The hold is full: the next crate passes by and falls away.
    w.add_crate(part, at);
    for (int i = 0; i < 4000 && !w.crates().empty(); ++i) {
        w.tick({});
    }
    CHECK(w.found().size() == 1);
    CHECK(w.crates().empty());
}

TEST_CASE("a tractor module draws crates in from beside the ship") {
    for (const bool tractor : {false, true}) {
        World w = quiet(tractor ? with_part(standard_part(PartKind::Module, 0, 3)) : stock_outfit(Hull::Lance));
        w.set_cargo_room(5);
        w.add_crate(standard_part(PartKind::Core, 0, 1), w.player().position() + Vec2{70.0f, -200.0f});
        for (int i = 0; i < 4000 && !w.crates().empty(); ++i) {
            w.tick({});
        }
        CHECK(w.found().size() == (tractor ? 1U : 0U));
    }
}

TEST_CASE("a run's parts go to the pilot's spares when it ends, as far as there is room") {
    Pilot pilot = new_pilot(Hull::Lance, "FINDER");
    Game game = flying(pilot);
    World& w = game.world();
    w.set_spawning(false);
    w.add_crate(standard_part(PartKind::Shield, 0, 1), w.player().position());
    game.tick({});
    REQUIRE(w.found().size() == 1);
    game.bank_salvage();
    CHECK(game.last_parts() == 1);
    REQUIRE(game.pilot()->spares.size() == 1);
    CHECK(game.pilot()->spares.front().kind == PartKind::Shield);

    // A pilot with a full hold can't pick anything up.
    pilot.spares.assign(kMaxSpares, standard_part(PartKind::Core, 0, 1));
    Game full = flying(pilot);
    CHECK(full.world().cargo_full());
    full.world().add_crate(standard_part(PartKind::Shield, 0, 1), full.world().player().position());
    full.tick({});
    CHECK(full.world().found().empty());
}

// ---------------------------------------------------------------- traders

TEST_CASE("a trader stops by after a boss, sells for this run's salvage and then the bank") {
    Pilot pilot = new_pilot(Hull::Aegis, "BUYER");
    pilot.salvage = 2000;
    Game game = flying(pilot);
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    const World& w = game.world();
    REQUIRE(w.trader_offers().size() == static_cast<std::size_t>(World::kTraderOffers));
    for (const Part& p : w.trader_offers()) {
        CHECK(p.level >= 2);  // after a boss, Mk II or better
    }
    const std::int64_t run = w.salvage();
    REQUIRE(run > 0);
    const Part first = w.trader_offers().front();
    const std::int64_t price = part_value(first);
    REQUIRE(price > run);
    const auto version = game.pilot_version(0);
    tap(game, fire());  // buy the first
    CHECK(w.trader_offers().size() == static_cast<std::size_t>(World::kTraderOffers) - 1);
    REQUIRE(w.found().size() == 1);
    CHECK(w.found().front() == first);
    CHECK(w.salvage() == 0);
    CHECK(game.pilot()->salvage == 2000 - (price - run));
    CHECK(game.pilot_version(0) != version);

    // Leave: back to the run, which carries on.
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Playing);
    const auto ticks = game.world().ticks();
    game.tick({});
    CHECK(game.world().ticks() == ticks + 1);
    game.bank_salvage();
    CHECK(game.pilot()->spares.size() == 1);
}

TEST_CASE("the trader refuses what can't be paid for, and the run waits while it is open") {
    Game game = flying(new_pilot(Hull::Lance, "SKINT"));
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    const auto ticks = game.world().ticks();
    for (int i = 0; i < 100; ++i) {
        game.tick({});
    }
    CHECK(game.world().ticks() == ticks);  // the run waits
    REQUIRE(part_value(game.world().trader_offers().front()) > game.world().salvage());
    tap(game, fire());
    CHECK(game.world().found().empty());
    CHECK(game.refused() < 0.1f);
    // Leave is the last line.
    for (int i = 0; i < World::kTraderOffers; ++i) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    CHECK(game.screen() == Screen::Playing);
}

TEST_CASE("the trader sells nothing into a full hold") {
    Pilot pilot = new_pilot(Hull::Aegis, "HOARDER");
    pilot.salvage = 5000;
    pilot.spares.assign(kMaxSpares, standard_part(PartKind::Plating, 0, 1));
    Game game = flying(pilot);
    REQUIRE(game.world().cargo_full());
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    tap(game, fire());
    CHECK(game.world().found().empty());
    CHECK(game.world().trader_offers().size() == static_cast<std::size_t>(World::kTraderOffers));
    CHECK(game.pilot()->salvage == 5000);
    CHECK(game.refused() < 0.1f);
}

TEST_CASE("a run with no pilot meets no traders and keeps no parts") {
    Game game({.seed = 3, .start_hull = Hull::Aegis});
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().cargo_full());
    beat_boss(game);
    CHECK(game.screen() == Screen::Playing);
    CHECK(game.world().wave().number == 6);
}
