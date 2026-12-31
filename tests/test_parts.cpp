// Ship parts: what each carries, how they add up and change the ship in play, crates found in
// flight, the hold, and traders between waves.

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <queue>
#include <sstream>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "assets/atlas_manifest.hpp"
#include "core/rng.hpp"
#include "core/utf8_path.hpp"
#include "game/game.hpp"
#include "game/parts.hpp"
#include "test_paths.hpp"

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

/// Flies the ship into the active docking beacon while holding `held`, until the trader opens.
void dock_at_beacon(Game& game, const PlayerInput& held = {}) {
    World& w = game.world();
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing && w.dock_beacon().has_value(); ++guard) {
        PlayerInput in = held;
        const Vec2 delta = w.dock_beacon()->pos - w.player().position();
        in.move.x = std::clamp(delta.x / 20.0f, -1.0f, 1.0f);
        in.move.y = std::clamp(delta.y / 20.0f, -1.0f, 1.0f);
        w.player().make_invulnerable(10.0f);
        game.tick(in);
    }
}

/// Brings in the wave-5 boss and brings it down; when `dock` is true, flies into the spawned
/// docking beacon so the trader opens.
void beat_boss(Game& game, const PlayerInput& held = {}, bool dock = true) {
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
        game.tick(held);
    }
    if (dock && w.dock_beacon().has_value()) {
        dock_at_beacon(game, held);
    }
}

/// Takes the player's lives down by one: shields off, hit until the ship is lost.
void lose_life(World& w) {
    w.loadout().shield_hits = 0;
    for (int guard = 0; guard < 20 && w.player().alive(); ++guard) {
        for (int wait = 0; wait < 1000 && w.player().invulnerable(); ++wait) {
            w.tick({});
        }
        w.loadout().shield_hits = 0;
        hit_player(w);
    }
    REQUIRE_FALSE(w.player().alive());
}

/// Ticks a run with traders on until a docking beacon appears or wave `last` begins, with the
/// ship out of harm's way. True if a trader beacon appeared.
bool trader_before(World& w, int last) {
    for (int guard = 0; guard < 200000 && w.wave().number < last; ++guard) {
        w.player().make_invulnerable(10.0f);
        w.tick({});
        if (w.dock_beacon().has_value()) {
            return true;
        }
    }
    return false;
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
                CHECK(part_mark(p.level) == mark);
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

TEST_CASE("found parts are any kind, and deeper waves find better item levels and marks") {
    Rng rng(42);
    std::set<PartKind> kinds;
    int early_mk3 = 0;
    int late_mk3 = 0;
    for (int i = 0; i < 3000; ++i) {
        const Part early = roll_part(rng, 1);
        kinds.insert(early.kind);
        early_mk3 += part_mark(early.level) == 3 ? 1 : 0;
        CHECK(early.level >= 1);
        late_mk3 += part_mark(roll_part(rng, 20).level) == 3 ? 1 : 0;
        CHECK(roll_part(rng, 1, kMarkLevels[2]).level >= kMarkLevels[2]);
    }
    CHECK(kinds.size() == static_cast<std::size_t>(kPartKinds));
    CHECK(early_mk3 == 0);
    CHECK(late_mk3 > 2500);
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

    // A hit while a layer recharges starts the recharge over.
    hit_player(w);
    REQUIRE(w.loadout().shield_hits == 1);
    for (int i = 0; i < ticks / 2; ++i) {
        w.tick({});
    }
    REQUIRE_FALSE(w.player().invulnerable());
    hit_player(w);
    REQUIRE(w.loadout().shield_hits == 0);
    for (int i = 0; i < ticks * 9 / 10; ++i) {
        w.tick({});
    }
    CHECK(w.loadout().shield_hits == 0);
    for (int i = 0; i < ticks / 5; ++i) {
        w.tick({});
    }
    CHECK(w.loadout().shield_hits == 1);

    // Each new life starts with the emitter's layers up.
    lose_life(w);
    for (int i = 0; i < 2000 && !w.player().alive(); ++i) {
        w.tick({});
    }
    REQUIRE(w.player().alive());
    CHECK(w.loadout().shield_hits == 2);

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

TEST_CASE("wings make the ship answer the stick sooner") {
    const auto speed_after = [](const Outfit& o) {
        World w = quiet(o);
        PlayerInput right;
        right.move = {1.0f, 0.0f};
        for (int i = 0; i < 6; ++i) {
            w.tick(right);
        }
        return w.player().velocity().x;
    };
    const float stock = speed_after(stock_outfit(Hull::Lance));
    REQUIRE(stock > 0.0f);
    CHECK(speed_after(with_part(standard_part(PartKind::Wings, 0, 3))) > stock * 1.2f);  // +45% handling
}

TEST_CASE("a reactor adds bombs, and a salvage scanner salvage") {
    const World stock = quiet(stock_outfit(Hull::Lance));
    const World built = quiet(with_part(standard_part(PartKind::Reactor, 0, 3)));
    CHECK(built.loadout().bombs == stock.loadout().bombs + 1);
    CHECK(built.max_bombs() == World::kMaxBombs + 1);
    World stocked = quiet(with_part(standard_part(PartKind::Reactor, 0, 3)));
    stocked.loadout().bombs = World::kMaxBombs;
    stocked.add_power_up(PowerUpKind::Bomb, stocked.player().position());
    for (int i = 0; i < 120 && !stocked.power_ups().empty(); ++i) {
        stocked.tick({});
    }
    REQUIRE(stocked.power_ups().empty());
    CHECK(stocked.loadout().bombs == World::kMaxBombs + 1);  // the reactor's extra bomb can be carried

    World plain = quiet(stock_outfit(Hull::Lance));
    World scanned = quiet(with_part(standard_part(PartKind::Module, 1, 3)));  // +30%
    for (int i = 0; i < 10; ++i) {  // fighters: 3 salvage each, 0.9 more with the scanner
        kill(plain, EnemyKind::Fighter);
        kill(scanned, EnemyKind::Fighter);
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

TEST_CASE("kills drop part crates, the tougher the enemy the likelier") {
    const auto crates_from = [](EnemyKind kind) {
        World w = quiet(stock_outfit(Hull::Lance));  // no room in the hold: crates stay to be counted
        w.set_loot(true);
        std::size_t dropped = 0;
        for (int i = 0; i < 400; ++i) {
            const auto before = w.crates().size();
            kill(w, kind);
            dropped += w.crates().size() > before ? 1 : 0;
        }
        return dropped;
    };
    const auto tanks = crates_from(EnemyKind::Tank);
    CHECK(tanks >= 2);  // 2% a kill
    CHECK(tanks > crates_from(EnemyKind::Drone));

    // A run with no pilot finds nothing.
    World w = quiet(stock_outfit(Hull::Lance));
    for (int i = 0; i < 100; ++i) {
        kill(w, EnemyKind::Tank);
    }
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
    // The boss left its crates, Mk II or better, waiting for the run to go on.
    REQUIRE(w.crates().size() >= static_cast<std::size_t>(World::kBossCrates));
    for (const auto& c : w.crates()) {
        CHECK(c.part.level >= 2);
    }
    const auto version = game.pilot_version(0);
    tap(game, fire());  // buy the first
    CHECK(w.trader_offers().size() == static_cast<std::size_t>(World::kTraderOffers) - 1);
    // Paid for and stowed together, so the save marked for writing has both.
    CHECK(w.found().empty());
    REQUIRE(game.pilot()->spares.size() == 1);
    CHECK(game.pilot()->spares.front() == first);
    CHECK(w.salvage() == 0);
    CHECK(game.pilot()->salvage == 2000 - (price - run));
    CHECK(game.pilot_version(0) != version);

    // Leave: back to the run, which carries on.
    CHECK(game.music() == Music::Hangar);
    CHECK(w.beaten_age() == 0.0f);  // the stop is the end of the fanfare, however soon it came
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Playing);
    CHECK(game.music() == Music::Flight);
    const auto ticks = game.world().ticks();
    game.tick({});
    CHECK(game.world().ticks() == ticks + 1);
    game.bank_salvage();
    CHECK(game.pilot()->spares.size() == 1);
    CHECK(game.last_parts() == 1);  // bought parts count among the run's parts
}

TEST_CASE("a part the run's salvage covers leaves the bank alone, and a sold-out trader only says goodbye") {
    Pilot pilot = new_pilot(Hull::Aegis, "RICH RUN");
    pilot.salvage = 5000;
    Game game = flying(pilot);
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    World& w = game.world();
    // Buy the cheapest offer with run salvage alone.
    std::size_t cheapest = 0;
    for (std::size_t i = 1; i < w.trader_offers().size(); ++i) {
        if (part_value(w.trader_offers()[i]) < part_value(w.trader_offers()[cheapest])) {
            cheapest = i;
        }
    }
    const std::int64_t price = part_value(w.trader_offers()[cheapest]);
    while (w.salvage() < price) {
        kill(w, EnemyKind::Tank);  // the run is frozen, but salvage can still be handed over this way
    }
    const std::int64_t run = w.salvage();
    for (std::size_t i = 0; i < cheapest; ++i) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    CHECK(w.salvage() == run - price);
    CHECK(game.pilot()->salvage == 5000);

    // Buy the rest from the top: the trader sells out and the cursor lands on the hangar.
    while (!w.trader_offers().empty()) {
        while (game.trader_line() > 0) {
            tap(game, key(&PlayerInput::up_pressed));
        }
        const auto left = w.trader_offers().size();
        tap(game, fire());
        REQUIRE(w.trader_offers().size() == left - 1);
    }
    CHECK(game.pilot()->spares.size() == static_cast<std::size_t>(World::kTraderOffers));
    game.tick({});
    CHECK(game.trader_hangar_line() == 0);  // sold out: the hangar, then Leave
    CHECK(game.trader_line() == 0);
    tap(game, key(&PlayerInput::down_pressed));
    tap(game, fire());
    CHECK(game.screen() == Screen::Playing);
}

TEST_CASE("fire held as the trader opens buys nothing until it is pressed again") {
    Pilot pilot = new_pilot(Hull::Aegis, "TRIGGER");
    pilot.salvage = 5000;
    Game game = flying(pilot);
    PlayerInput held;
    held.fire = true;
    beat_boss(game, held);
    REQUIRE(game.screen() == Screen::Trader);
    for (int i = 0; i < 30; ++i) {
        game.tick(held);
    }
    CHECK(game.world().trader_offers().size() == static_cast<std::size_t>(World::kTraderOffers));
    CHECK(game.pilot()->spares.empty());
    game.tick({});
    tap(game, fire());
    CHECK(game.pilot()->spares.size() == 1);

    // Leaving with fire still held doesn't shoot until it is pressed again.
    while (game.trader_line() < game.trader_hangar_line() + 1) {  // Leave, after the hangar
        tap(game, key(&PlayerInput::down_pressed));
    }
    game.world().player().make_invulnerable(10.0f);
    game.tick(fire());  // Leave
    REQUIRE(game.screen() == Screen::Playing);
    // Shots fired this tick (the run's older shots are still in flight).
    const auto fresh = [&] {
        return std::ranges::count_if(game.world().bullets(), [](const Bullet& b) {
            return b.from_player() && b.age < 1.5f * static_cast<float>(World::kTickSeconds);
        });
    };
    std::ptrdiff_t fired = 0;
    for (int i = 0; i < 30; ++i) {
        game.tick(held);
        fired += fresh();
    }
    CHECK(fired == 0);
    game.tick({});
    game.tick(fire());
    fired = fresh();
    for (int i = 0; i < 5; ++i) {
        game.tick(held);
        fired += fresh();
    }
    CHECK(fired > 0);
}

TEST_CASE("a trader sometimes stops by after an ordinary wave") {
    int met = 0;
    std::uint64_t met_seed = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        World w(Hull::Lance, seed, 1);
        w.set_loot(true);
        if (trader_before(w, 3)) {
            ++met;
            met_seed = seed;
        }
    }
    REQUIRE(met > 0);
    CHECK(met < 30);  // a chance, not every wave

    World off(Hull::Lance, met_seed, 1);  // the same run, with no pilot
    CHECK_FALSE(trader_before(off, 3));
}

TEST_CASE("crates and traders draw from their own dice, so a run plays out the same with or without them") {
    World with(Hull::Lance, 4, 1);  // a seed that meets both a crate and a trader in time
    World without(Hull::Lance, 4, 1);
    with.set_loot(true);
    with.set_cargo_room(kMaxSpares);
    PlayerInput hold;
    hold.fire = true;
    bool traded = false;
    bool dropped = false;
    for (int i = 0; i < 120 * 240; ++i) {
        for (World* w : {&with, &without}) {
            w->player().make_invulnerable(10.0f);
            w->tick(hold);
        }
        traded = traded || with.dock_beacon().has_value();
        dropped = dropped || !with.crates().empty();
    }
    CHECK(traded);
    CHECK(dropped);
    CHECK(without.crates().empty());
    CHECK_FALSE(without.dock_beacon().has_value());
    CHECK(with.wave().number == without.wave().number);
    CHECK(with.score() == without.score());
    CHECK(with.enemies().size() == without.enemies().size());
    CHECK(with.power_ups().size() == without.power_ups().size());
    CHECK(with.player().position().x == without.player().position().x);
}

TEST_CASE("the same seed gives the same traders, after a restart too") {
    const auto offers = [](Game& game) {
        beat_boss(game);
        REQUIRE(game.screen() == Screen::Trader);
        return game.world().trader_offers();
    };
    Game a = flying(new_pilot(Hull::Lance, "TWIN A"), 9);
    Game b = flying(new_pilot(Hull::Lance, "TWIN B"), 9);
    CHECK(offers(a) == offers(b));
    // Both start a new run the same way: the next run's traders match too.
    for (Game* g : {&a, &b}) {
        tap(*g, key(&PlayerInput::back_pressed));
        REQUIRE(g->screen() == Screen::Playing);
        tap(*g, key(&PlayerInput::pause_pressed));
        REQUIRE(g->screen() == Screen::Paused);
    }
    for (Game* g : {&a, &b}) {
        tap(*g, key(&PlayerInput::down_pressed));  // Restart
        tap(*g, fire());
        REQUIRE(g->screen() == Screen::Playing);
    }
    CHECK(offers(a) == offers(b));
}

TEST_CASE("the trader refuses what can't be paid for, and the run waits while it is open") {
    Game game = flying(new_pilot(Hull::Lance, "SKINT"));
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    const SoundFrame docked = game.take_sounds();
    CHECK(docked.waits);
    CHECK(std::ranges::contains(docked.menus, Sound::Dock, &SoundCue::sound));  // heard while the run's wait
    const auto ticks = game.world().ticks();
    for (int i = 0; i < 100; ++i) {
        game.tick({});
    }
    CHECK(game.world().ticks() == ticks);  // the run waits
    REQUIRE(part_value(game.world().trader_offers().front()) > game.world().salvage());
    tap(game, fire());
    CHECK(game.world().found().empty());
    CHECK(game.refused() < 0.1f);
    // Leave is the last line, after the hangar.
    for (int i = 0; i < World::kTraderOffers + 1; ++i) {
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

TEST_CASE("a bought part takes its place in the hold") {
    Pilot pilot = new_pilot(Hull::Aegis, "LAST BAY");
    pilot.salvage = 5000;
    pilot.spares.assign(kMaxSpares - 1, standard_part(PartKind::Plating, 0, 1));
    Game game = flying(pilot);
    REQUIRE_FALSE(game.world().cargo_full());
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    tap(game, fire());
    CHECK(game.pilot()->spares.size() == static_cast<std::size_t>(kMaxSpares));
    CHECK(game.world().cargo_full());
    const std::int64_t left = game.pilot()->salvage;
    tap(game, fire());
    CHECK(game.pilot()->spares.size() == static_cast<std::size_t>(kMaxSpares));
    CHECK(game.pilot()->salvage == left);
}

TEST_CASE("a run with no pilot meets no traders and keeps no parts") {
    Game game({.seed = 3, .start_hull = Hull::Aegis});
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().cargo_full());
    beat_boss(game);
    CHECK(game.screen() == Screen::Playing);
    CHECK(game.world().wave().number == 6);
    CHECK(game.world().crates().empty());  // no boss crates either
}

// ---------------------------------------------------------------- pictures, descriptions and the loadout

TEST_CASE("every part has a picture in the baked atlas and a description the font can draw") {
    std::ifstream in(path_from_utf8(test::kSourceDir) / "assets" / "baked" / "atlas.txt");
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    const auto atlas = parse_atlas_manifest(text.str());
    REQUIRE(atlas);
    for (const auto icon : part_icons()) {
        INFO(icon);
        CHECK(atlas->find(icon) != nullptr);
    }
    constexpr std::string_view kFont = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -:.<>/!+%?_";
    std::set<std::string_view> icons;
    const std::vector<std::string_view> all = part_icons();
    for (int k = 0; k < kPartKinds; ++k) {
        const auto kind = static_cast<PartKind>(k);
        std::vector<Part> parts{stock_part(kind)};
        for (int line = 0; line < part_lines(kind); ++line) {
            for (int mark = 1; mark <= kMaxMark; ++mark) {
                parts.push_back(standard_part(kind, line, mark));
            }
        }
        for (const Part& p : parts) {
            INFO(p.name);
            CHECK(std::ranges::find(all, part_icon(p)) != all.end());
            const std::string_view d = part_description(p);
            CHECK(d.size() > 20);
            CHECK(d.find_first_not_of(kFont) == std::string_view::npos);
            icons.insert(part_icon(p));
        }
    }
    CHECK(icons.size() == all.size());  // each line and each stock part looks its own
    // The two module lines are told apart by name.
    CHECK(part_icon(standard_part(PartKind::Module, 0, 2)) != part_icon(standard_part(PartKind::Module, 1, 2)));
    CHECK(part_description(standard_part(PartKind::Module, 1, 1)) ==
          part_description(standard_part(PartKind::Module, 1, 3)));
}

TEST_CASE("every slot can be reached round the ship, and each direction goes somewhere new") {
    for (int slot = 0; slot < kPartSlots; ++slot) {
        std::set<int> seen{slot};
        std::queue<int> next;
        next.push(slot);
        while (!next.empty()) {
            const int at = next.front();
            next.pop();
            for (const auto& [dx, dy] : {std::pair{0, -1}, std::pair{0, 1}, std::pair{-1, 0}, std::pair{1, 0}}) {
                const int to = loadout_neighbour(at, dx, dy);
                INFO("slot " << at << " dx " << dx << " dy " << dy);
                CHECK(to != at);
                CHECK(to >= 0);
                CHECK(to < kPartSlots);
                if (seen.insert(to).second) {
                    next.push(to);
                }
            }
        }
        CHECK(seen.size() == static_cast<std::size_t>(kPartSlots));
    }
    // Across the ship from the core are the wings and the plating.
    CHECK(loadout_neighbour(0, -1, 0) == 1);
    CHECK(loadout_neighbour(0, 1, 0) == 3);
}

TEST_CASE("a part collected from a crate is announced for a moment") {
    World w = quiet(stock_outfit(Hull::Lance));
    w.set_cargo_room(2);
    const Part part = standard_part(PartKind::Reactor, 0, 2);
    w.add_crate(part, w.player().position());
    w.tick({});
    REQUIRE(w.found_notices().size() == 1);
    CHECK(w.found_notices().front().part == part);
    const auto ticks = static_cast<int>(World::FoundNotice::kSeconds / static_cast<float>(World::kTickSeconds));
    for (int i = 0; i < ticks - 10; ++i) {
        w.tick({});
    }
    CHECK(w.found_notices().size() == 1);
    for (int i = 0; i < 20; ++i) {
        w.tick({});
    }
    CHECK(w.found_notices().empty());
}

TEST_CASE("refitting mid-run keeps the damage taken and changes shields and bombs by what the parts change") {
    Outfit plain = stock_outfit(Hull::Aegis);
    World w = quiet(plain, Hull::Aegis);
    const int hp = w.player().max_hp();
    hit_player(w);
    REQUIRE(w.player().hp() == hp - 1);
    const int bombs = w.loadout().bombs;

    Outfit built = plain;
    built.parts.at(3) = standard_part(PartKind::Plating, 0, 2);   // +2 hull
    built.parts.at(5) = standard_part(PartKind::Shield, 0, 3);    // 2 layers
    built.parts.at(4) = standard_part(PartKind::Reactor, 0, 3);   // +1 bomb
    w.refit(built);
    CHECK(w.outfit().parts == built.parts);
    CHECK(w.player().max_hp() == hp + 2);
    CHECK(w.player().hp() == hp + 1);  // one point still lost
    CHECK(w.loadout().shield_hits == 2);
    CHECK(w.loadout().bombs == bombs + 1);
    CHECK(w.max_bombs() == World::kMaxBombs + 1);

    // Back to stock: the plating's points go; the emitter's layers go.
    w.refit(plain);
    CHECK(w.player().hp() == hp - 1);
    CHECK(w.loadout().shield_hits == 0);
    CHECK(w.loadout().bombs == bombs);

    // With no layers or bombs left, taking the parts away leaves none, never fewer.
    w.refit(built);
    w.loadout().shield_hits = 0;
    w.loadout().bombs = 0;
    w.refit(plain);
    CHECK(w.loadout().shield_hits == 0);
    CHECK(w.loadout().bombs == 0);

    // An emitter fitted over a full shield power-up adds no more than the most either gives.
    w.loadout().shield_hits = World::kMaxShield;
    w.refit(built);
    CHECK(w.loadout().shield_hits == World::kMaxShield);
}

TEST_CASE("a refit never takes the last hull point, and a lost ship stays lost") {
    ShipStats plated;
    plated.bonus[static_cast<std::size_t>(PartStat::HullPoints)] = 3;
    Player p(Hull::Lance, {300.0f, 600.0f}, plated);
    const int full = p.max_hp();
    REQUIRE(p.take_hit(full - 1) == false);
    REQUIRE(p.hp() == 1);
    p.refit(ShipStats{});
    CHECK(p.max_hp() == full - 3);
    CHECK(p.hp() == 1);

    Player lost(Hull::Lance, {300.0f, 600.0f});
    REQUIRE(lost.take_hit(lost.max_hp()));
    lost.refit(plated);
    CHECK_FALSE(lost.alive());
}

TEST_CASE("the hangar opens at a trader stop: the hold's parts can be fitted and the run flies on refitted") {
    Pilot pilot = new_pilot(Hull::Lance, "DOCKER");
    pilot.spares = {standard_part(PartKind::Core, 0, 1)};
    Game game = flying(pilot);
    World& w = game.world();
    // Pick up a plating on the way.
    w.add_crate(standard_part(PartKind::Plating, 0, 3), w.player().position());
    game.tick({});
    REQUIRE(w.found().size() == 1);
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    w.set_cargo_room(1);  // the plating fills the hold
    REQUIRE(w.cargo_full());
    const auto ticks = w.ticks();
    const int hp = w.player().max_hp();

    while (game.trader_line() != game.trader_hangar_line()) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Loadout);
    CHECK(game.docked());
    CHECK(game.music() == Music::Hangar);
    CHECK(game.take_sounds().waits);
    // The plating left the hold for the spares; it still takes its room.
    CHECK(w.found().empty());
    CHECK(game.pilot()->spares.size() == 2);
    CHECK(w.cargo_full());

    tap(game, key(&PlayerInput::right_pressed));  // the plating slot
    REQUIRE(game.loadout_slot() == 3);
    tap(game, fire());
    REQUIRE(game.offer() != nullptr);
    tap(game, fire());
    REQUIRE(part_mark(game.pilot()->outfit.parts.at(3).level) == 3);
    CHECK(w.ticks() == ticks);  // the run waited

    // Back goes to the trader, on the hangar line; the ship takes its parts as the stop ends.
    tap(game, key(&PlayerInput::back_pressed));
    REQUIRE(game.screen() == Screen::Trader);
    CHECK(game.trader_line() == game.trader_hangar_line());
    CHECK_FALSE(game.docked());
    CHECK(w.player().max_hp() == hp);

    // Dock again and fly on with Start.
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Loadout);
    tap(game, key(&PlayerInput::start_pressed));
    CHECK(game.screen() == Screen::Playing);
    CHECK(part_mark(w.outfit().parts.at(3).level) == 3);
    CHECK(w.player().max_hp() == hp + 3);
    game.bank_salvage();
    CHECK(game.last_parts() == 1);  // the plating, stowed while docked
    CHECK(game.pilot()->spares.size() == 1);  // the core Mk I; the plating is fitted
}

TEST_CASE("spares scrapped while docked free their room in the hold for the trader") {
    Pilot pilot = new_pilot(Hull::Lance, "PACKRAT");
    for (int i = 0; i < kMaxSpares; ++i) {
        pilot.spares.push_back(standard_part(PartKind::Plating, 0, 1));
    }
    pilot.salvage = 100000;
    Game game = flying(pilot);
    World& w = game.world();
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    REQUIRE(w.cargo_full());

    while (game.trader_line() != game.trader_hangar_line()) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Loadout);
    tap(game, key(&PlayerInput::right_pressed));  // the plating slot
    tap(game, fire());
    REQUIRE(game.choosing_spare());
    tap(game, key(&PlayerInput::bomb_pressed));
    tap(game, key(&PlayerInput::bomb_pressed));
    REQUIRE(game.pilot()->spares.size() == kMaxSpares - 2);
    tap(game, key(&PlayerInput::back_pressed));  // the list
    tap(game, key(&PlayerInput::back_pressed));  // the trader
    REQUIRE(game.screen() == Screen::Trader);
    CHECK_FALSE(w.cargo_full());

    // Two bays are free: two parts can be bought, and the third is refused.
    const std::size_t offers = w.trader_offers().size();
    REQUIRE(offers == 3);
    for (int i = 0; i < 3; ++i) {
        while (game.trader_line() > 0) {
            tap(game, key(&PlayerInput::up_pressed));
        }
        tap(game, fire());
    }
    CHECK(w.trader_offers().size() == 1);
    CHECK(game.pilot()->spares.size() == kMaxSpares);
    CHECK(w.cargo_full());
}

TEST_CASE("docking twice at one stop and swapping a part back gains nothing") {
    Pilot pilot = new_pilot(Hull::Lance, "BOUNCER");
    pilot.outfit.parts.at(3) = standard_part(PartKind::Plating, 0, 3);
    pilot.outfit.parts.at(4) = standard_part(PartKind::Reactor, 0, 3);
    pilot.spares = {standard_part(PartKind::Plating, 0, 1), standard_part(PartKind::Reactor, 0, 1)};
    Game game = flying(pilot);
    World& w = game.world();
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    // Badly hurt and out of bombs as the stop opens.
    w.player().update({}, 61.0f, World::play_bounds());  // the boss kill's cover wears off
    REQUIRE_FALSE(w.player().invulnerable());
    w.player().take_hit(w.player().hp() - 1);
    const int hurt = w.player().hp();
    REQUIRE(hurt == 1);
    w.loadout().bombs = 0;
    const int max_hp = w.player().max_hp();

    const auto swap = [&](int slot) {
        while (game.trader_line() != game.trader_hangar_line()) {
            tap(game, key(&PlayerInput::down_pressed));
        }
        tap(game, fire());
        REQUIRE(game.screen() == Screen::Loadout);
        tap(game, key(&PlayerInput::right_pressed));  // the plating, across from the core
        if (slot == 4) {
            tap(game, key(&PlayerInput::down_pressed));  // the reactor, below it
        }
        REQUIRE(game.loadout_slot() == slot);
        tap(game, fire());
        REQUIRE(game.offer() != nullptr);
        tap(game, fire());
        tap(game, key(&PlayerInput::back_pressed));
        REQUIRE(game.screen() == Screen::Trader);
    };
    swap(3);  // Mk III plating out, Mk I in
    swap(4);
    swap(3);  // and back again
    swap(4);
    REQUIRE(part_mark(game.pilot()->outfit.parts.at(3).level) == 3);
    REQUIRE(part_mark(game.pilot()->outfit.parts.at(4).level) == 3);
    CHECK(w.player().max_hp() == max_hp);  // nothing is taken until the stop ends
    CHECK(w.player().hp() == hurt);
    swap(3);  // one real change: the Mk I plating goes in

    // Leave: the stop changed the plating alone, and the last hull point stays.
    while (game.trader_line() != game.trader_hangar_line() + 1) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(part_mark(w.outfit().parts.at(3).level) == 1);
    CHECK(w.player().max_hp() == max_hp - 2);
    CHECK(w.player().hp() == hurt);
    CHECK(w.loadout().bombs == 0);
}

// ---------------------------------------------------------------- Step 4: Loot

TEST_CASE("rarities scale stats, names, line keys, prices and dismantle payouts") {
    Rng rng(12345);
    const auto stat_sum = [](const Part& p) {
        int sum = 0;
        for (const auto& spec : kPartStats) {
            sum += p.stat(spec.stat);
        }
        return sum;
    };
    const auto nonzero_stats = [](const Part& p) {
        int count = 0;
        for (const auto& spec : kPartStats) {
            if (p.stat(spec.stat) > 0) {
                ++count;
            }
        }
        return count;
    };

    for (int k = 0; k < kPartKinds; ++k) {
        const auto kind = static_cast<PartKind>(k);
        for (int line = 0; line < part_lines(kind); ++line) {
            const Part scrap = roll_part_with_rarity(rng, kind, line, 10, Rarity::Scrap);
            const Part std_p = roll_part_with_rarity(rng, kind, line, 10, Rarity::Standard);
            const Part tuned = roll_part_with_rarity(rng, kind, line, 10, Rarity::Tuned);
            const Part proto = roll_part_with_rarity(rng, kind, line, 10, Rarity::Prototype);

            CHECK(scrap.line == std_p.line);
            CHECK(tuned.line == std_p.line);
            CHECK(proto.line == std_p.line);
            CHECK(part_icon(proto) == part_icon(std_p));  // icon stays bound via line key despite random name
            CHECK(clean_part_name(scrap.name) == scrap.name);
            CHECK(clean_part_name(tuned.name) == tuned.name);
            CHECK(clean_part_name(proto.name) == proto.name);

            CHECK(stat_sum(scrap) < stat_sum(std_p));
            CHECK(stat_sum(tuned) > stat_sum(std_p));
            CHECK(stat_sum(proto) > stat_sum(std_p));
            CHECK(nonzero_stats(proto) >= 3);

            CHECK(part_value(scrap) < part_value(std_p));
            CHECK(part_value(std_p) < part_value(tuned));
            CHECK(part_value(tuned) < part_value(proto));

            CHECK(scrap_value(scrap) < scrap_value(std_p));
            CHECK(scrap_value(std_p) < scrap_value(tuned));
            CHECK(scrap_value(tuned) < scrap_value(proto));
        }
    }
}

TEST_CASE("bosses guarantee at least one Prototype crate and Item Find boosts drop rate and rarity") {
    Pilot pilot = new_pilot(Hull::Lance, "HUNTER");
    Game game = flying(pilot, 77);
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    const auto& crates = game.world().crates();
    REQUIRE(crates.size() >= static_cast<std::size_t>(World::kBossCrates));
    const bool has_proto = std::ranges::any_of(crates, [](const World::Crate& c) {
        return c.part.rarity == Rarity::Prototype;
    });
    CHECK(has_proto);
    for (const auto& c : crates) {
        CHECK(static_cast<int>(c.part.rarity) >= static_cast<int>(Rarity::Tuned));
    }

    // Item Find boosts rarity rolls.
    Rng rng_base(500);
    Rng rng_mf(500);
    int base_rare = 0;
    int mf_rare = 0;
    for (int i = 0; i < 2000; ++i) {
        const Part a = roll_part(rng_base, 5, 1, Rarity::Scrap, 0);
        const Part b = roll_part(rng_mf, 5, 1, Rarity::Scrap, 100);
        if (a.rarity == Rarity::Tuned || a.rarity == Rarity::Prototype) {
            ++base_rare;
        }
        if (b.rarity == Rarity::Tuned || b.rarity == Rarity::Prototype) {
            ++mf_rare;
        }
    }
    CHECK(mf_rare > base_rare + 250);
}

TEST_CASE("combat affix stats work in play: crit, dodge, damage reduction and graze radius") {
    // CritChance (50%) + CritDamage (+100% -> 2.5x) produces crits.
    Part crit_core = standard_part(PartKind::Core, 0, 1);
    crit_core.stat(PartStat::CritChance) = 50;
    crit_core.stat(PartStat::CritDamage) = 100;
    World w_crit = quiet(with_part(crit_core, Hull::Lance), Hull::Lance);
    int crits = 0;
    int total = 0;
    for (int i = 0; i < 120; ++i) {
        w_crit.tick(fire());
        for (const Bullet& b : w_crit.bullets()) {
            if (b.from_player() && b.age < 1.5f * static_cast<float>(World::kTickSeconds)) {
                ++total;
                if (b.crit) {
                    ++crits;
                    CHECK(b.damage == Catch::Approx(primary_weapon(Hull::Lance).damage * 1.1f * 2.5f));
                }
            }
        }
    }
    REQUIRE(total > 20);
    CHECK(crits > 0);
    CHECK(crits < total);

    // DamageReduction (50% capped at 40%) deflects hull hits deterministically every 3rd hit (40, 80, 120 -> deflect).
    Part armour_plate = standard_part(PartKind::Plating, 0, 1);
    armour_plate.stat(PartStat::DamageReduction) = 40;
    World w_dr = quiet(with_part(armour_plate, Hull::Aegis), Hull::Aegis);
    const int hp0 = w_dr.player().hp();
    int lost = 0;
    for (int i = 0; i < 5; ++i) {
        for (int wait = 0; wait < 300 && w_dr.player().invulnerable(); ++wait) {
            w_dr.tick({});
        }
        const int before = w_dr.player().hp();
        hit_player(w_dr);
        lost += before - w_dr.player().hp();
    }
    CHECK(hp0 - w_dr.player().hp() == lost);
    CHECK(lost == 3);  // 5 hits at 40% DR -> 2 deflected, 3 landed

    // Dodge (30%) evades some hits over many trials.
    Part dodge_eng = standard_part(PartKind::Engine, 0, 1);
    dodge_eng.stat(PartStat::Dodge) = 30;
    World w_dodge = quiet(with_part(dodge_eng, Hull::Aegis), Hull::Aegis);
    int evaded = 0;
    for (int i = 0; i < 40; ++i) {
        w_dodge.player().heal(10);
        for (int wait = 0; wait < 300 && w_dodge.player().invulnerable(); ++wait) {
            w_dodge.tick({});
        }
        const int before = w_dodge.player().hp();
        hit_player(w_dodge);
        if (w_dodge.player().hp() == before) {
            ++evaded;
        }
    }
    CHECK(evaded > 2);
    CHECK(evaded < 40);

    // GrazeRadius enables grazing on Lance and widens the ring.
    Part graze_wings = standard_part(PartKind::Wings, 0, 1);
    graze_wings.stat(PartStat::GrazeRadius) = 20;
    World w_graze = quiet(with_part(graze_wings, Hull::Lance), Hull::Lance);
    for (int wait = 0; wait < 500 && w_graze.player().invulnerable(); ++wait) {
        w_graze.tick({});
    }
    Bullet near;
    near.kind = BulletKind::EnemyOrb;
    near.radius = 4.0f;
    near.pos = w_graze.player().position() + Vec2{30.0f, 0.0f};  // beyond default graze (16 + 4 + 4 = 24), within +20
    w_graze.add_bullet(near);
    w_graze.tick({});
    CHECK(w_graze.loadout().special_charge > 0.0f);
}

TEST_CASE("the 8x3 cargo grid installs parts, dismantles individually and bulk-dismantles by rarity") {
    Pilot pilot = new_pilot(Hull::Lance, "QUARTERMASTER");
    Rng rng(17);
    const Part scrap1 = roll_part_with_rarity(rng, PartKind::Plating, 0, 4, Rarity::Scrap);
    const Part scrap2 = roll_part_with_rarity(rng, PartKind::Engine, 0, 5, Rarity::Scrap);
    const Part std1 = roll_part_with_rarity(rng, PartKind::Module, 0, 6, Rarity::Standard);
    const Part tuned1 = roll_part_with_rarity(rng, PartKind::Module, 1, 8, Rarity::Tuned);
    const Part proto1 = roll_part_with_rarity(rng, PartKind::Core, 0, 14, Rarity::Prototype);
    pilot.spares = {scrap1, scrap2, std1, tuned1, proto1};

    Game::Options options;
    options.roster.pilots[0] = pilot;
    Game game(options);
    tap(game, fire());  // Title -> Pilots
    tap(game, fire());  // Pilots -> Hangar (on Launch)
    REQUIRE(game.screen() == Screen::Hangar);
    while (game.hangar_row() != Game::HangarRow::Cargo) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Cargo);
    CHECK(game.cursor() == 0);
    REQUIRE(game.cargo_part() != nullptr);
    CHECK(*game.cargo_part() == scrap1);

    // Move to std1 (cell 2) and tuned1 (cell 3): installing two modules fills bay 1 then bay 2.
    tap(game, key(&PlayerInput::right_pressed));
    tap(game, key(&PlayerInput::right_pressed));
    REQUIRE(game.cargo_part() != nullptr);
    CHECK(*game.cargo_part() == std1);
    tap(game, fire());  // fits into module bay 1 (slot 6)
    CHECK(game.pilot()->outfit.parts.at(6) == std1);
    // std1 left cargo, so cell 2 now holds tuned1.
    REQUIRE(game.cargo_part() != nullptr);
    CHECK(*game.cargo_part() == tuned1);
    tap(game, fire());  // fits into empty module bay 2 (slot 7)
    CHECK(game.pilot()->outfit.parts.at(7) == tuned1);
    REQUIRE(game.pilot()->spares.size() == 3);  // scrap1, scrap2, proto1

    // Step down from row 0 -> row 1 -> row 2 -> bulk dismantle row (Scrap button).
    tap(game, key(&PlayerInput::down_pressed));
    tap(game, key(&PlayerInput::down_pressed));
    tap(game, key(&PlayerInput::down_pressed));
    REQUIRE(game.on_cargo_dismantle());
    CHECK(game.cargo_dismantle_rarity() == Rarity::Scrap);
    const std::int64_t expected_salvage = scrap_value(scrap1) + scrap_value(scrap2);
    tap(game, fire());  // bulk dismantle all Scrap
    CHECK(game.pilot()->salvage == expected_salvage);
    REQUIRE(game.pilot()->spares.size() == 1);
    CHECK(game.pilot()->spares[0] == proto1);  // Prototype is untouched

    // Trying to bulk dismantle Scrap again when none remain is refused.
    tap(game, fire());
    CHECK(game.refused() < 0.1f);
}

TEST_CASE("extracting after a boss opens the mission result screen with salvage and loot") {
    Pilot pilot = new_pilot(Hull::Aegis, "EXTRACTOR");
    pilot.salvage = 500;
    Game game = flying(pilot, 23);
    World& w = game.world();
    Rng loot_rng(11);
    const Part found = roll_part_with_rarity(loot_rng, PartKind::Core, 0, 9, Rarity::Tuned);
    w.add_crate(found, w.player().position());
    game.tick({});
    REQUIRE(w.found().size() == 1);

    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    REQUIRE(game.trader_can_extract());

    // Step to END MISSION (hangar + 2) and confirm.
    while (game.trader_line() != game.trader_hangar_line() + 2) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    REQUIRE(game.screen() == Screen::GameOver);
    const Game::RunResult& res = game.last_result();
    CHECK(res.mission_cleared);
    CHECK(res.bosses == 1);
    CHECK(res.salvage > 0);
    REQUIRE(res.loot.size() == 1);
    CHECK(res.loot[0] == found);
    CHECK(game.pilot()->spares.size() == 1);
    CHECK(game.pilot()->salvage == 500 + res.salvage);

    // Confirming immediately (default cursor is Hangar on extraction) returns to Hangar.
    tap(game, fire());
    CHECK(game.screen() == Screen::Hangar);
}

TEST_CASE("the docking beacon is optional: flight continues uninterrupted and skipping lets it drift past") {
    Pilot pilot = new_pilot(Hull::Lance, "DRIFTER");
    pilot.outfit.parts.at(6) = standard_part(PartKind::Module, 0, 3);  // Tractor Module Mk III (+120 pickup)
    Game game = flying(pilot, 31);
    beat_boss(game, {}, /*dock=*/false);

    // Beating the boss spawns a docking beacon without yanking the player out of flight.
    REQUIRE(game.screen() == Screen::Playing);
    World& w = game.world();
    REQUIRE(w.dock_beacon().has_value());
    CHECK(w.dock_beacon()->after_boss);
    const float spawn_x = w.dock_beacon()->pos.x;

    // Holding position on the opposite side: Tractor Module must not pull the beacon horizontally,
    // and letting it drift off the bottom skips the trader cleanly without opening Screen::Trader.
    for (int i = 0; i < 4000 && w.dock_beacon().has_value(); ++i) {
        w.player().make_invulnerable(10.0f);
        game.tick({});
        CHECK(game.screen() == Screen::Playing);
        if (w.dock_beacon().has_value()) {
            CHECK(w.dock_beacon()->pos.x == Catch::Approx(spawn_x));
        }
    }
    CHECK(game.screen() == Screen::Playing);
    CHECK_FALSE(w.dock_beacon().has_value());
    CHECK(w.trader_offers().empty());
}

TEST_CASE("the cargo key opens and closes the cargo hold from flight, pause, loadout and trader") {
    Pilot pilot = new_pilot(Hull::Lance, "STOWER");
    Game game = flying(pilot, 41);
    World& w = game.world();
    Rng rng(13);
    const Part found_core = roll_part_with_rarity(rng, PartKind::Core, 0, 12, Rarity::Tuned);
    const Part found_scrap = roll_part_with_rarity(rng, PartKind::Plating, 0, 3, Rarity::Scrap);
    w.add_crate(found_core, w.player().position());
    game.tick({});
    w.add_crate(found_scrap, w.player().position());
    game.tick({});
    REQUIRE(w.found().size() == 2);

    // Press Cargo key mid-flight: pauses run over the battlefield and stows found loot into Cargo.
    tap(game, key(&PlayerInput::cargo_pressed));
    REQUIRE(game.screen() == Screen::Cargo);
    CHECK(game.over_run());
    CHECK(game.music() == Music::Flight);
    CHECK(game.cargo_return() == Screen::Playing);
    REQUIRE(game.pilot()->spares.size() == 2);
    CHECK(w.found().empty());

    // Fit the Tuned core (cell 0) and dismantle the Scrap plating (now cell 0 after stock core dropped).
    tap(game, fire());
    CHECK(game.pilot()->outfit.parts.at(0) == found_core);
    REQUIRE(game.pilot()->spares.size() == 1);
    tap(game, key(&PlayerInput::bomb_pressed));
    CHECK(game.pilot()->spares.empty());
    CHECK(game.pilot()->salvage == scrap_value(found_scrap));

    // Pressing Cargo key again resumes flight, refitting the ship and restoring cargo room.
    tap(game, key(&PlayerInput::cargo_pressed));
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().stats().get(PartStat::Damage) == found_core.stat(PartStat::Damage));
    CHECK_FALSE(game.world().cargo_full());

    // Works from Pause too, returning to Pause when closed.
    tap(game, key(&PlayerInput::pause_pressed));
    REQUIRE(game.screen() == Screen::Paused);
    tap(game, key(&PlayerInput::cargo_pressed));
    REQUIRE(game.screen() == Screen::Cargo);
    CHECK(game.cargo_return() == Screen::Paused);
    tap(game, key(&PlayerInput::cargo_pressed));
    CHECK(game.screen() == Screen::Paused);
    tap(game, key(&PlayerInput::back_pressed));
    REQUIRE(game.screen() == Screen::Playing);

    // Works from Trader too, returning to Trader when closed.
    beat_boss(game);
    REQUIRE(game.screen() == Screen::Trader);
    tap(game, key(&PlayerInput::cargo_pressed));
    REQUIRE(game.screen() == Screen::Cargo);
    CHECK(game.cargo_return() == Screen::Trader);
    const SoundFrame docked = game.take_sounds();
    CHECK(docked.music == Music::Hangar);
    CHECK(docked.waits);
    CHECK(docked.flight == game.flights());
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Trader);
}


