// Pilots: the characters the player keeps, their save files, the pilots screen and making a pilot.

#include <cstdint>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "game/game.hpp"
#include "game/pilot.hpp"

using namespace shooter;

namespace {

using Screen = Game::Screen;
using CreateRow = Game::CreateRow;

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

void to_slot(Game& game, int slot) {
    for (int guard = 0; guard < kPilotSlots && game.cursor() != slot; ++guard) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    REQUIRE(game.cursor() == slot);
}

void to_create_row(Game& game, CreateRow row) {
    for (int guard = 0; guard < Game::kCreateRows && game.create_row() != row; ++guard) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    REQUIRE(game.create_row() == row);
}

/// Moves the name keyboard to `k`, a step at a time.
void to_key(Game& game, int k) {
    while (game.key() / Game::kKeyColumns != k / Game::kKeyColumns) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    while (game.key() != k) {
        tap(game, key(&PlayerInput::right_pressed));
    }
}

int key_of(char c) { return static_cast<int>(kNameChars.find(c)); }

/// A roster with `names` in the first slots, all Lances unless `hull` says otherwise.
Game::Options roster_of(std::initializer_list<std::string_view> names, Hull hull = Hull::Lance) {
    Game::Options options;
    std::size_t i = 0;
    for (const auto name : names) {
        options.roster.pilots[i++] = new_pilot(hull, name);
    }
    return options;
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
    for (int i = 0; i < 240; ++i) {
        game.tick({});  // past the game-over menu's delay
    }
}

void kill_tank(World& w) {
    w.spawn_enemy(EnemyKind::Tank, {300.0f, 300.0f});
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = {300.0f, 300.0f};
    b.damage = 1000.0f;
    w.add_bullet(b);
    w.tick({});
}

}  // namespace

// ---------------------------------------------------------------- the pilot and its file

TEST_CASE("each hull frame makes a class") {
    CHECK(class_name(Hull::Lance) == "STRIKER");
    CHECK(class_name(Hull::Aegis) == "VANGUARD");
    CHECK(class_name(Hull::Wisp) == "PHANTOM");
    const Pilot p = new_pilot(Hull::Wisp, "ash");
    CHECK(p.name == "ASH");
    CHECK(p.outfit == stock_outfit(Hull::Wisp));
    CHECK(p.salvage == 0);
}

TEST_CASE("names keep to the letters the keyboard has") {
    CHECK(clean_name("nova") == "NOVA");
    CHECK(clean_name("  red   five  ") == "RED FIVE");
    CHECK(clean_name("x#y=z!") == "XYZ");
    CHECK(clean_name("ABCDEFGHIJKLMNOP") == "ABCDEFGHIJKL");
    CHECK(clean_name("ABCDEFGHIJK MORE") == "ABCDEFGHIJK");  // no space left dangling at the cut
    CHECK(clean_name("") == "");
    CHECK(clean_name("###") == "");
    CHECK_FALSE(suggested_name(0).empty());
    CHECK(suggested_name(0) != suggested_name(1));
    CHECK(clean_name(suggested_name(7)) == suggested_name(7));
}

TEST_CASE("a pilot file round-trips") {
    Pilot p = new_pilot(Hull::Aegis, "IRON WALL");
    p.salvage = 1234;
    p.outfit.parts.at(3) = standard_part(PartKind::Plating, 0, 3);
    p.outfit.parts.at(7) = standard_part(PartKind::Module, 1, 2);
    p.outfit.paint = 2;
    p.outfit.trail = 3;
    p.spares = {standard_part(PartKind::Shield, 0, 2), standard_part(PartKind::Module, 0, 1),
                standard_part(PartKind::Core, 0, 3)};
    p.challenge = Challenge::SuperEasy;
    const std::string text = format_pilot(p);
    CHECK(text.find("version=8") != std::string::npos);
    CHECK(text.find("challenge=super_easy") != std::string::npos);
    CHECK(text.find("class=aegis") != std::string::npos);
    const auto back = parse_pilot(text);
    REQUIRE(back.has_value());
    CHECK(*back == p);
}

TEST_CASE("a pilot flies on Normal unless its file says Super easy") {
    const std::string head = "version=7\nclass=lance\nname=NOVA\n";
    CHECK(new_pilot(Hull::Lance, "NOVA").challenge == Challenge::Normal);
    CHECK(parse_pilot("version=6\nclass=lance\nname=NOVA\n")->challenge == Challenge::Normal);  // from before it
    CHECK(parse_pilot(head + "challenge=normal\n")->challenge == Challenge::Normal);
    CHECK(parse_pilot(head + "challenge=super_easy\n")->challenge == Challenge::SuperEasy);
    CHECK(parse_pilot(head + "challenge=Super_Easy\n")->challenge == Challenge::SuperEasy);
    CHECK(parse_pilot(head + "challenge=impossible\n")->challenge == Challenge::Normal);
}

TEST_CASE("a file that isn't a pilot is not read as one") {
    CHECK_FALSE(parse_pilot("").has_value());
    CHECK_FALSE(parse_pilot("name=NOVA\n").has_value());  // no class
    CHECK_FALSE(parse_pilot("class=lance\n").has_value());  // no name
    CHECK_FALSE(parse_pilot("class=boat\nname=NOVA\n").has_value());
    CHECK_FALSE(parse_pilot("class=lance\nname=###\n").has_value());
    // A pilot from a newer game, or with a damaged version, is never read (so never saved over).
    CHECK_FALSE(parse_pilot("version=9\nclass=lance\nname=NOVA\n").has_value());
    CHECK(parse_pilot("version=8\nclass=lance\nname=NOVA\n").has_value());
    CHECK(parse_pilot("version=7\nclass=lance\nname=NOVA\n").has_value());
    CHECK(parse_pilot("version=6\nclass=lance\nname=NOVA\n").has_value());
    CHECK(parse_pilot("version=5\nclass=lance\nname=NOVA\n").has_value());
    CHECK(parse_pilot("version=4\nclass=lance\nname=NOVA\n").has_value());
    CHECK(parse_pilot("version=3\nclass=lance\nname=NOVA\n").has_value());
    CHECK(parse_pilot("version=2\nclass=lance\nname=NOVA\n").has_value());
    CHECK_FALSE(parse_pilot("version=0\nclass=lance\nname=NOVA\n").has_value());
    CHECK_FALSE(parse_pilot("version=one\nclass=lance\nname=NOVA\n").has_value());
    CHECK(parse_pilot("version=1\nclass=lance\nname=NOVA\n").has_value());
}

TEST_CASE("a version 2 pilot upgrades old mark levels to item levels and keeps line keys") {
    const auto p = parse_pilot(
        "version=2\nname=VETERAN\nclass=lance\nsalvage=50\n"
        "core.name=PLASMA CORE MK III\ncore.rarity=standard\ncore.level=3\ncore.damage=30\ncore.fire_rate=10\n"
        "spare1.kind=module\nspare1.name=SALVAGE SCANNER MK II\nspare1.rarity=standard\nspare1.level=2\n"
        "spare1.salvage_find=20\n");
    REQUIRE(p.has_value());
    CHECK(p->outfit.parts.at(0).level == kMarkLevels[3]);
    CHECK(p->outfit.parts.at(0).line == "plasma_core");
    CHECK(part_icon(p->outfit.parts.at(0)) == "part_plasma_core");
    REQUIRE(p->spares.size() == 1);
    CHECK(p->spares[0].level == kMarkLevels[2]);
    CHECK(p->spares[0].line == "salvage_scanner");
    CHECK(part_icon(p->spares[0]) == "part_salvage_scanner");
}

TEST_CASE("a version 3 pilot round-trips Prototypes, affixes, line keys and 24 cargo cells") {
    Pilot p = new_pilot(Hull::Wisp, "LOOTER");
    Rng rng(99);
    p.outfit.parts.at(0) = roll_part_with_rarity(rng, PartKind::Core, 0, 22, Rarity::Prototype);
    p.outfit.parts.at(6) = roll_part_with_rarity(rng, PartKind::Module, 1, 15, Rarity::Tuned);
    for (int i = 0; i < kMaxSpares; ++i) {
        p.spares.push_back(roll_part(rng, 10 + (i % 15)));
    }
    REQUIRE(p.spares.size() == static_cast<std::size_t>(kMaxSpares));
    const std::string saved = format_pilot(p);
    CHECK(saved.find("core.line=plasma_core") != std::string::npos);
    CHECK(saved.find("module1.line=salvage_scanner") != std::string::npos);
    const auto back = parse_pilot(saved);
    REQUIRE(back.has_value());
    CHECK(*back == p);
}

TEST_CASE("a pilot file may name its class or its frame, and the last class line wins") {
    CHECK(parse_pilot("class=Phantom\nname=NOVA\n")->hull == Hull::Wisp);
    CHECK(parse_pilot("class=vanguard\nname=NOVA\n")->hull == Hull::Aegis);
    const auto p = parse_pilot("version=1\nclass=lance\nname=NOVA\nspeed=9\nclass=aegis\n");
    REQUIRE(p.has_value());
    CHECK(p->hull == Hull::Aegis);
    Upgrades aegis;
    aegis.level(Stat::Speed) = max_level(Hull::Aegis, Stat::Speed);  // clamped for the Aegis
    CHECK(p->salvage == invested(aegis));
    CHECK(parse_pilot("class=lance\nname=NOVA\nsalvage=-50\n")->salvage == 0);
    CHECK_FALSE(parse_pilot("class=lance\nclass=boat\nname=NOVA\n").has_value());  // never the earlier line
}

TEST_CASE("a hand-edited pilot file is clamped, whatever order its lines are in") {
    const auto p = parse_pilot(
        "\xEF\xBB\xBF"
        "speed=99\r\n"           // before the class: still read, and clamped for it
        "armour=-3\r\n"
        "paint=9\r\n"
        "salvage=99999999999999999999\r\n"
        "class=LANCE\r\n"
        "name=  nova  # hand-edited\r\n"
        "charisma=4\r\n");  // no such stat
    REQUIRE(p.has_value());
    CHECK(p->name == "NOVA");
    CHECK(p->hull == Hull::Lance);
    CHECK(p->outfit.parts == stock_parts());
    CHECK(p->outfit.paint == static_cast<int>(kPaints.size()) - 1);
    CHECK(p->salvage == kMaxSalvage);  // the refund for the old speed levels can't pass the ceiling
    // A Wisp file with no trail line keeps the Wisp's own blue.
    CHECK(parse_pilot("class=wisp\nname=W\n")->outfit.trail == stock_outfit(Hull::Wisp).trail);
}

TEST_CASE("a pilot from before parts gets what its levels cost back, and stock parts") {
    const auto p = parse_pilot(
        "# Space Shooter pilot\nversion=1\nname=OLD HAND\nclass=lance\nsalvage=40\n"
        "speed=2\narmour=1\nfirepower=0\nspecial=0\npaint=1\ntrail=2\n");
    REQUIRE(p.has_value());
    CHECK(p->salvage == 40 + 2 * kUpgradeCosts[0] + kUpgradeCosts[1]);
    CHECK(p->outfit.parts == stock_parts());
    CHECK(p->outfit.paint == 1);
    CHECK(p->outfit.trail == 2);
    // Saved again, it is a version 2 pilot with no levels to refund twice.
    const auto again = parse_pilot(format_pilot(*p));
    REQUIRE(again.has_value());
    CHECK(again->salvage == p->salvage);
}

TEST_CASE("a spare whose kind can't be read is dropped, and only a version 1 pilot is refunded levels") {
    const auto p = parse_pilot(
        "version=2\nclass=lance\nname=NOVA\nsalvage=10\n"
        "speed=3\narmour=2\n"                                    // not a version 2 field: ignored
        "spare1.level=2\nspare1.hull_points=2\n"                 // no kind line
        "spare2.kind=hull\nspare2.level=2\nspare2.hull_points=2\n"  // no such kind
        "spare3.kind=plating\nspare3.level=2\nspare3.hull_points=2\n");
    REQUIRE(p.has_value());
    CHECK(p->salvage == 10);
    REQUIRE(p->spares.size() == 1);
    CHECK(p->spares.front().kind == PartKind::Plating);
    CHECK(p->spares.front().stat(PartStat::HullPoints) == 2);
}

TEST_CASE("hand-edited parts are clamped, and a part keeps only the stats its kind carries") {
    const auto p = parse_pilot(
        "class=lance\nname=NOVA\n"
        "plating.fire_rate=50\n"     // a plating never adds fire rate
        "plating.hull_points=99\n"   // past the most a part carries
        "core.damage=-5\n"
        "core.level=99\n"
        "core.name=  shiny   core #\n"
        "module1.salvage_find=20\n"
        "spare2.level=2\nspare2.kind=engine\nspare2.speed=12\nspare2.damage=40\n"  // any order
        "spare1.kind=core\n"         // level 0: a stock part, never a spare
        "spare30.kind=core\nspare30.level=1\n"  // past the last place
        "spare3.kind=wings\nspare3.level=1\nspare3.handling=15\n");
    REQUIRE(p.has_value());
    const Parts& parts = p->outfit.parts;
    CHECK(parts.at(3).stat(PartStat::FireRate) == 0);
    CHECK(parts.at(3).stat(PartStat::HullPoints) == stat_spec(PartStat::HullPoints).max);
    CHECK(parts.at(0).stat(PartStat::Damage) == 0);
    CHECK(parts.at(0).level == kMaxItemLevel);
    CHECK(parts.at(0).name == "SHINY CORE");
    CHECK(parts.at(6).stat(PartStat::SalvageFind) == 20);
    REQUIRE(p->spares.size() == 2);
    CHECK(p->spares[0].kind == PartKind::Engine);
    CHECK(p->spares[0].stat(PartStat::Speed) == 12);
    CHECK(p->spares[0].stat(PartStat::Damage) == 0);
    CHECK_FALSE(p->spares[0].name.empty());
    CHECK(p->spares[1].kind == PartKind::Wings);
}

// ---------------------------------------------------------------- from the old hangar

TEST_CASE("a hangar from before pilots becomes a pilot for each hull that was worked on") {
    CHECK(migrate_profile(Profile{}).empty());

    Profile old;
    old.salvage = 700;
    old.upgrades(Hull::Aegis).level(Stat::Armour) = 2;
    old.upgrades(Hull::Wisp).level(Stat::Speed) = 1;
    old.outfit(Hull::Wisp).paint = 3;
    const auto pilots = migrate_profile(old);
    REQUIRE(pilots.size() == 2);
    CHECK(pilots[0].hull == Hull::Aegis);
    CHECK(pilots[0].name == "AEGIS");
    CHECK(pilots[0].outfit == old.outfit(Hull::Aegis));  // its look, and stock parts
    // What its levels cost comes back, and the unspent salvage goes to the first.
    CHECK(pilots[0].salvage == kUpgradeCosts[0] + kUpgradeCosts[1] + 700);
    CHECK(pilots[1].hull == Hull::Wisp);
    CHECK(pilots[1].outfit == old.outfit(Hull::Wisp));
    CHECK(pilots[1].salvage == kUpgradeCosts[0]);

    Profile only_salvage;
    only_salvage.salvage = 90;
    const auto one = migrate_profile(only_salvage);
    REQUIRE(one.size() == 1);
    CHECK(one[0].hull == Hull::Lance);
    CHECK(one[0].salvage == 90);

    Profile all;
    all.salvage = kMaxSalvage + 5;  // a value parse_profile would have clamped, made by hand
    for (const auto& spec : kHulls) {
        all.outfit(spec.hull).paint = 1;
    }
    all.outfit(Hull::Wisp).trail = 0;  // the Wisp burning amber instead of its own blue
    const auto three = migrate_profile(all);
    REQUIRE(three.size() == 3);
    CHECK(three[0].hull == Hull::Lance);
    CHECK(three[1].hull == Hull::Aegis);
    CHECK(three[2].hull == Hull::Wisp);
    CHECK(three[2].outfit.trail == 0);
    CHECK(three[0].salvage == kMaxSalvage);

    Profile wisp_trail;
    wisp_trail.outfit(Hull::Wisp).trail = 0;  // only the trail changed: still worked on
    const auto wisp = migrate_profile(wisp_trail);
    REQUIRE(wisp.size() == 1);
    CHECK(wisp[0].hull == Hull::Wisp);
    CHECK(wisp[0].outfit.trail == 0);
}

// ---------------------------------------------------------------- the pilots screen

TEST_CASE("the pilots screen lists the slots and opens a pilot's hangar") {
    Game game(roster_of({"NOVA", "RAVEN"}, Hull::Aegis));
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Pilots);
    CHECK(game.cursor() == 0);
    tap(game, key(&PlayerInput::up_pressed));
    CHECK(game.cursor() == kPilotSlots - 1);  // wraps round
    tap(game, key(&PlayerInput::down_pressed));
    tap(game, key(&PlayerInput::down_pressed));
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Hangar);
    REQUIRE(game.pilot() != nullptr);
    CHECK(game.pilot()->name == "RAVEN");
    CHECK(game.pilot_slot() == 1);
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Pilots);
    CHECK(game.cursor() == 1);
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Title);
}

TEST_CASE("a slot whose file couldn't be read can't be flown or replaced") {
    Game::Options options = roster_of({"NOVA"});
    options.roster.locked[0] = true;  // as if NOVA's file had failed to read
    options.roster.locked[1] = true;
    Game game(options);
    CHECK_FALSE(game.roster().pilots[0].has_value());
    tap(game, fire());
    const auto versions = game.pilot_version(1);
    to_slot(game, 1);
    tap(game, fire());
    CHECK(game.screen() == Screen::Pilots);
    CHECK(game.refused() < 0.1f);
    tap(game, key(&PlayerInput::bomb_pressed));
    CHECK_FALSE(game.deleting());
    CHECK(game.pilot_version(1) == versions);

    // Start is refused there too, and the flash stays with the locked slot.
    tap(game, key(&PlayerInput::down_pressed));
    CHECK(game.refused() > 1.0f);
    tap(game, key(&PlayerInput::up_pressed));
    tap(game, key(&PlayerInput::start_pressed));
    CHECK(game.screen() == Screen::Pilots);
    CHECK(game.refused() < 0.1f);
}

TEST_CASE("deleting a pilot asks first, and Back keeps it") {
    Game game(roster_of({"NOVA", "RAVEN"}));
    tap(game, fire());
    to_slot(game, 1);
    tap(game, key(&PlayerInput::bomb_pressed));
    REQUIRE(game.deleting());
    tap(game, key(&PlayerInput::back_pressed));
    CHECK_FALSE(game.deleting());
    CHECK(game.screen() == Screen::Pilots);  // Back closed the question, not the screen
    CHECK(game.roster().pilots[1].has_value());

    const auto version = game.pilot_version(1);
    tap(game, key(&PlayerInput::bomb_pressed));
    tap(game, fire());
    CHECK_FALSE(game.deleting());
    CHECK_FALSE(game.roster().pilots[1].has_value());
    CHECK(game.roster().pilots[0].has_value());
    CHECK(game.pilot_version(1) != version);

    // An empty slot has nothing to delete.
    tap(game, key(&PlayerInput::bomb_pressed));
    CHECK_FALSE(game.deleting());
}

TEST_CASE("Start doesn't answer the delete question: only fire does") {
    Game game(roster_of({"NOVA"}));
    tap(game, fire());
    tap(game, key(&PlayerInput::bomb_pressed));
    REQUIRE(game.deleting());
    tap(game, key(&PlayerInput::start_pressed));
    CHECK(game.deleting());
    CHECK(game.roster().pilots[0].has_value());
    CHECK(game.screen() == Screen::Pilots);
}

TEST_CASE("deleting the pilot last flown leaves no pilot picked") {
    Game game(roster_of({"NOVA", "RAVEN"}));
    tap(game, fire());
    tap(game, fire());  // NOVA's hangar
    REQUIRE(game.pilot_slot() == 0);
    tap(game, key(&PlayerInput::back_pressed));
    REQUIRE(game.screen() == Screen::Pilots);
    tap(game, key(&PlayerInput::bomb_pressed));
    tap(game, fire());
    CHECK_FALSE(game.roster().pilots[0].has_value());
    CHECK(game.pilot() == nullptr);
    CHECK_FALSE(game.pilot_slot().has_value());
    CHECK(game.roster().pilots[1].has_value());
}

TEST_CASE("fire held as the delete question opens doesn't answer it") {
    Game game(roster_of({"NOVA"}));
    tap(game, fire());
    PlayerInput in;
    in.fire = true;
    in.bomb_pressed = true;
    game.tick(in);
    REQUIRE(game.deleting());
    in.bomb_pressed = false;
    for (int i = 0; i < 10; ++i) {
        game.tick(in);
    }
    CHECK(game.deleting());
    CHECK(game.roster().pilots[0].has_value());
}

// ---------------------------------------------------------------- making a pilot

TEST_CASE("a new pilot is made in the slot picked, with its class, name and look") {
    Game game(roster_of({"NOVA"}));
    tap(game, fire());
    to_slot(game, 3);
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Create);
    CHECK_FALSE(game.draft().name.empty());  // a callsign is offered
    tap(game, key(&PlayerInput::right_pressed));
    tap(game, key(&PlayerInput::right_pressed));
    REQUIRE(game.draft().hull == Hull::Wisp);
    CHECK(game.draft().outfit.trail == stock_outfit(Hull::Wisp).trail);  // the Wisp burns blue
    to_create_row(game, CreateRow::Paint);
    tap(game, fire());
    CHECK(game.draft().outfit.paint == 1);
    const auto version = game.pilot_version(3);
    to_create_row(game, CreateRow::Create);
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Hangar);
    CHECK(game.pilot_slot() == 3);
    const auto& made = game.roster().pilots[3];
    REQUIRE(made.has_value());
    CHECK(made->hull == Hull::Wisp);
    CHECK(made->outfit.paint == 1);
    CHECK(made->salvage == 0);
    CHECK(game.pilot_version(3) != version);
    CHECK(game.roster().pilots[0]->name == "NOVA");  // the others are untouched
}

TEST_CASE("a chosen engine colour stays when the class changes") {
    Game game({});
    tap(game, fire());
    tap(game, fire());
    to_create_row(game, CreateRow::Engine);
    tap(game, fire());
    tap(game, fire());  // amber, blue, green
    REQUIRE(game.draft().outfit.trail == 2);
    to_create_row(game, CreateRow::Class);
    tap(game, key(&PlayerInput::left_pressed));  // to the Wisp
    REQUIRE(game.draft().hull == Hull::Wisp);
    CHECK(game.draft().outfit.trail == 2);
}

TEST_CASE("an engine colour picked to match another class's own stays through every class") {
    Game game({});
    tap(game, fire());
    tap(game, fire());
    to_create_row(game, CreateRow::Engine);
    const int blue = stock_outfit(Hull::Wisp).trail;
    while (game.draft().outfit.trail != blue) {
        tap(game, fire());
    }
    to_create_row(game, CreateRow::Class);
    for (int i = 0; i < 3; ++i) {  // round all three classes, back to the Lance
        tap(game, key(&PlayerInput::right_pressed));
        CHECK(game.draft().outfit.trail == blue);
    }
    CHECK(game.draft().hull == Hull::Lance);
}

TEST_CASE("passing over the engine line doesn't count as picking a colour") {
    Game game({});
    tap(game, fire());
    tap(game, fire());
    to_create_row(game, CreateRow::Engine);
    to_create_row(game, CreateRow::Class);
    tap(game, key(&PlayerInput::left_pressed));  // to the Wisp
    REQUIRE(game.draft().hull == Hull::Wisp);
    CHECK(game.draft().outfit.trail == stock_outfit(Hull::Wisp).trail);
}

TEST_CASE("a held direction waits a full repeat after the delete question or the keyboard opens") {
    PlayerInput down;
    down.move.y = 1.0f;
    {
        Game game(roster_of({"NOVA", "RAVEN"}));
        tap(game, fire());
        game.tick(down);  // a fresh push steps at once
        REQUIRE(game.cursor() == 1);
        for (int i = 0; i < 25; ++i) {
            game.tick(down);  // nearly time for the held push to repeat
        }
        PlayerInput bomb = down;
        bomb.bomb_pressed = true;
        game.tick(bomb);
        REQUIRE(game.deleting());
        PlayerInput back = down;
        back.back_pressed = true;
        game.tick(back);
        REQUIRE_FALSE(game.deleting());
        for (int i = 0; i < 10; ++i) {
            game.tick(down);
        }
        CHECK(game.cursor() == 1);
    }
    {
        Game game({});
        tap(game, fire());
        tap(game, fire());
        REQUIRE(game.create_row() == CreateRow::Class);
        game.tick(down);
        REQUIRE(game.create_row() == CreateRow::Name);
        for (int i = 0; i < 25; ++i) {
            game.tick(down);
        }
        PlayerInput open = down;
        open.fire = true;
        open.fire_pressed = true;
        game.tick(open);
        REQUIRE(game.naming());
        for (int i = 0; i < 10; ++i) {
            game.tick(down);
        }
        CHECK(game.key() == 0);
    }
}

TEST_CASE("a full name's red flash doesn't follow the keyboard closing") {
    Game game({});
    tap(game, fire());
    tap(game, fire());
    to_create_row(game, CreateRow::Name);
    tap(game, fire());
    REQUIRE(game.naming());
    while (game.draft().name.size() < kMaxNameLength) {
        tap(game, fire());
    }
    tap(game, fire());
    REQUIRE(game.refused() < 0.1f);
    tap(game, key(&PlayerInput::start_pressed));
    REQUIRE_FALSE(game.naming());
    CHECK(game.refused() > 1.0f);
}

TEST_CASE("Back leaves the new-pilot screen without making anyone") {
    Game game({});
    tap(game, fire());
    to_slot(game, 2);
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Create);
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Pilots);
    CHECK(game.cursor() == 2);
    for (const auto& p : game.roster().pilots) {
        CHECK_FALSE(p.has_value());
    }
}

TEST_CASE("the name keyboard types, rubs out, stops when full and closes on Done") {
    Game game({});
    tap(game, fire());
    tap(game, fire());
    to_create_row(game, CreateRow::Name);
    tap(game, fire());
    REQUIRE(game.naming());
    // Rub out the offered callsign with Back.
    for (int guard = 0; guard < 20 && !game.draft().name.empty(); ++guard) {
        tap(game, key(&PlayerInput::back_pressed));
    }
    REQUIRE(game.draft().name.empty());
    REQUIRE(game.naming());  // still open while there was a letter to rub out

    for (const char c : std::string("JAVI 7")) {
        to_key(game, key_of(c));
        tap(game, fire());
    }
    CHECK(game.draft().name == "JAVI 7");
    to_key(game, Game::kKeyDelete);
    tap(game, fire());
    CHECK(game.draft().name == "JAVI ");
    // Fill it up: the thirteenth letter is refused.
    to_key(game, key_of('Z'));
    while (game.draft().name.size() < kMaxNameLength) {
        tap(game, fire());
    }
    tap(game, fire());
    CHECK(game.draft().name.size() == kMaxNameLength);
    CHECK(game.refused() < 0.1f);
    to_key(game, Game::kKeyDone);
    tap(game, fire());
    CHECK_FALSE(game.naming());
    CHECK(game.draft().name == "JAVI ZZZZZZZ");
    CHECK(game.screen() == Screen::Create);
}

TEST_CASE("an empty name gets a callsign, and Start closes the keyboard") {
    Game game({});
    tap(game, fire());
    tap(game, fire());
    to_create_row(game, CreateRow::Name);
    tap(game, fire());
    for (int guard = 0; guard < 20 && !game.draft().name.empty(); ++guard) {
        tap(game, key(&PlayerInput::back_pressed));
    }
    tap(game, key(&PlayerInput::back_pressed));  // Back on an empty name closes the keyboard
    CHECK_FALSE(game.naming());
    CHECK_FALSE(game.draft().name.empty());

    tap(game, fire());  // open it again
    REQUIRE(game.naming());
    for (int guard = 0; guard < 20 && !game.draft().name.empty(); ++guard) {
        tap(game, key(&PlayerInput::back_pressed));
    }
    REQUIRE(game.draft().name.empty());
    to_key(game, key_of(' '));
    tap(game, fire());
    tap(game, fire());
    REQUIRE(game.draft().name == "  ");  // only spaces
    tap(game, key(&PlayerInput::start_pressed));
    CHECK_FALSE(game.naming());
    CHECK(game.screen() == Screen::Create);  // Start closed the keyboard, it didn't create
    CHECK_FALSE(game.draft().name.empty());  // spaces alone are no name: a callsign instead
    CHECK(game.draft().name.find(' ') == std::string::npos);
}

TEST_CASE("the name keyboard wraps round its rows and columns") {
    Game game({});
    tap(game, fire());
    tap(game, fire());
    to_create_row(game, CreateRow::Name);
    tap(game, fire());
    REQUIRE(game.key() == 0);
    tap(game, key(&PlayerInput::left_pressed));
    CHECK(game.key() == Game::kKeyColumns - 1);
    tap(game, key(&PlayerInput::up_pressed));
    CHECK(game.key() == Game::kKeyCount - 1);
    CHECK(Game::kKeyCount - 1 == Game::kKeyDone);
}

// ---------------------------------------------------------------- pilots in play

TEST_CASE("salvage goes to the pilot who flew, and no one else") {
    Game game(roster_of({"NOVA", "RAVEN"}));
    tap(game, fire());
    to_slot(game, 1);
    tap(game, fire());
    tap(game, key(&PlayerInput::start_pressed));
    REQUIRE(game.screen() == Screen::Playing);
    game.world().set_spawning(false);
    kill_tank(game.world());
    const auto earned = game.world().salvage();
    REQUIRE(earned > 0);
    const auto version = game.pilot_version(1);
    lose_run(game);
    CHECK(game.roster().pilots[1]->salvage == earned);
    CHECK(game.roster().pilots[0]->salvage == 0);
    CHECK(game.pilot_version(1) != version);
}

TEST_CASE("Change Pilot after game over returns to the pilots, on the one who flew") {
    Game game(roster_of({"NOVA", "RAVEN", "ASH"}));
    tap(game, fire());
    to_slot(game, 2);
    tap(game, fire());
    tap(game, key(&PlayerInput::start_pressed));
    lose_run(game);
    for (int guard = 0; guard < 10 && game.menu()[static_cast<std::size_t>(game.cursor())] != Game::Action::ChangePilot;
         ++guard) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    CHECK(game.screen() == Screen::Pilots);
    CHECK(game.cursor() == 2);
    CHECK_FALSE(game.has_world());
}

TEST_CASE("the sixth slot works end to end: make, fly, bank and delete") {
    Game game({.seed = 5});
    tap(game, fire());
    to_slot(game, kPilotSlots - 1);
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Create);
    tap(game, key(&PlayerInput::start_pressed));
    REQUIRE(game.screen() == Screen::Hangar);
    REQUIRE(game.pilot_slot() == kPilotSlots - 1);
    tap(game, key(&PlayerInput::start_pressed));
    REQUIRE(game.screen() == Screen::Playing);
    game.world().set_spawning(false);
    kill_tank(game.world());
    const auto earned = game.world().salvage();
    REQUIRE(earned > 0);
    lose_run(game);
    CHECK(game.roster().pilots[kPilotSlots - 1]->salvage == earned);
    for (int guard = 0; guard < 10 && game.menu()[static_cast<std::size_t>(game.cursor())] != Game::Action::ChangePilot;
         ++guard) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    REQUIRE(game.cursor() == kPilotSlots - 1);
    tap(game, key(&PlayerInput::bomb_pressed));
    tap(game, fire());
    CHECK_FALSE(game.roster().pilots[kPilotSlots - 1].has_value());
    CHECK(game.pilot() == nullptr);
}

TEST_CASE("a run started with --hull has no pilot and banks nothing") {
    Game game({.seed = 3, .start_hull = Hull::Aegis, .roster = roster_of({"NOVA"}).roster});
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.pilot() == nullptr);
    game.world().set_spawning(false);
    kill_tank(game.world());
    const auto version = game.pilot_version(0);
    lose_run(game);
    CHECK(game.roster().pilots[0]->salvage == 0);
    CHECK(game.pilot_version(0) == version);
    CHECK(game.menu()[static_cast<std::size_t>(game.cursor())] == Game::Action::Retry);
    tap(game, fire());  // Retry flies the same hull again, still with no pilot
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().player().hull() == Hull::Aegis);
    CHECK(game.pilot() == nullptr);
    lose_run(game);
    CHECK(game.roster().pilots[0]->salvage == 0);
    for (int guard = 0; guard < 10 && game.menu()[static_cast<std::size_t>(game.cursor())] != Game::Action::OpenHangar;
         ++guard) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    tap(game, fire());
    CHECK(game.screen() == Screen::Pilots);  // no pilot, no hangar
}
