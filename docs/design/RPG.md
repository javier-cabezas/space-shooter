# RPG design: pilots, ship parts and items

This file is the RPG design of record. It took over from the "Space Shooter RPG design" doc
on 2026-12-20. Each section opens with **Built**, what the game does today, followed by
**Planned**, what is designed but not built yet. A PR that changes these systems updates this
file in the same PR, so Built always matches the code. Code references point to where each
rule lives.

## Summary

The player creates pilots. Each pilot is a separate character flying a ship of one class, and
is built up through ship parts, carried artifacts and pilot skills. The design follows Diablo 2
to 4 (classes, item rarities, affixes, skill trees, a stash), rethemed as salvage, prototypes
and alien relics.

- **Pilots, not hulls.** A pilot is made from a class (the Lance, Aegis or Wisp frame) and has
  a name, a look and a save file of its own. Two pilots of the same class are different
  characters.
- **Parts drive the stats.** The ship has six part slots and two module bays. Its stats are the
  class's base plus what the fitted parts add.
- **Parts come from combat and traders.** Enemies and bosses drop part crates in flight, and
  traders stop by between waves. Unwanted parts are scrapped for salvage.
- **Pilots grow** (planned). Kills and finished missions give experience, and each level gives
  a skill point for the class's skill tree.

## Pilots

**Built** (`src/game/pilot.hpp`, `src/game/saves.hpp`)

- Up to 6 pilots, one save slot each. A pilot keeps its class, name, look (paint and engine
  trail), fitted parts, spares and salvage.
- **Creating a pilot:** pick the class, type a name and pick the paint and engine trail. A name
  is up to 12 characters from `A-Z`, `0-9`, `-` and space, picked on an on-screen keyboard with
  the pad or keys; a callsign is offered. A new pilot flies stock parts and has no salvage.
- **Deleting a pilot:** bomb button on the pilots screen, then confirm.
- **Saves:** each pilot is `pilots/slot1.cfg` to `slot6.cfg` in the per-user settings folder.
  Files are written safely (a temp file, then a rename). A file that can't be read, isn't a
  pilot, or comes from a newer version locks its slot and is never overwritten. Demo and test
  runs never read or write saves.
- **From before pilots:** the first start with no `pilots` folder turns an old `hangar.cfg`
  into one pilot per hull that was upgraded or repainted (or one Lance pilot if only unspent
  salvage was left), then renames `hangar.cfg` to `hangar.cfg.old`. Each pilot keeps its look
  and gets back what its stat levels cost; the unspent salvage goes to the first. A v1 pilot
  (stat levels, before parts) gets its levels refunded as salvage when loaded.

| Class | Frame | Role | Special | Leans on |
| --- | --- | --- | --- | --- |
| Striker | Lance | Precision damage, fragile | Rail Lance beam | Weapon core, reactor |
| Vanguard | Aegis | Tank, holds the line | Bulwark dome | Plating, shield emitter |
| Phantom | Wisp | Evasion, risk for reward | Phase Drift blink | Engine, wings |
| Smuggler (planned) | A new fourth frame | Loot and tricks: finds more, carries more | Cloak: briefly unseen, aimed shots go wide, the first shot after it hits harder | Modules, cargo hold |

**Planned**

- Pilot level and skills (see Pilot experience and skills).
- **The Smuggler:** a fourth class on a new frame in the locked art style. Its skill branches
  are Contraband (a bigger cargo hold, item find, better trader prices), Tricks (longer cloak,
  decoys, dropped mines) and Gunrunner (side-mounted scatter guns).
- **Class items:** most parts fit any class; some relics and set pieces are class-only.

## Ship parts

**Built** (`src/game/parts.hpp`, `src/game/parts.cpp`)

The ship has six part slots (core, wings, engine, plating, reactor, shield emitter) and two
module bays. Its stats are the class's base plus every fitted part, each stat capped. A part's
kind decides which stats it can carry, so a plating never adds fire rate.

| Slot | Stats it can carry | Ship cap |
| --- | --- | --- |
| Weapon core | Damage, fire rate | +100%, +60% |
| Wings | Handling, speed | +100%, +40% |
| Engine | Speed, handling | (shared with wings) |
| Plating | Hull points | +6 |
| Reactor | Special charge, bombs | +100%, +3 |
| Shield emitter | Shield layers, shield recharge | 3, +75% |
| Module (2) | Pickup range, salvage find | 120 units, +100% |

Reactor bombs add to both the bombs a run starts with (2) and the bomb bay's size (5). A shield
layer takes a hit for the hull and comes back after each life; a lost layer recharges
in 12 s, faster with the recharge stat. Pickup range draws power-ups and part crates in from
beside the ship.

Every part found or sold today is Standard, from one of eight lines, in Mk I to Mk III.

| Line | Slot | Mk I | Mk II | Mk III |
| --- | --- | --- | --- | --- |
| Plasma Core | Core | +10% damage | +20% damage, +5% fire rate | +30% damage, +10% fire rate |
| Swept Wings | Wings | +15% handling | +30% handling, +3% speed | +45% handling, +6% speed |
| Ion Engine | Engine | +6% speed | +12% speed | +18% speed, +10% handling |
| Alloy Plating | Plating | +1 hull | +2 hull | +3 hull |
| Fusion Reactor | Reactor | +15% special | +30% special | +45% special, +1 bomb |
| Shield Emitter | Shield | 1 layer | 1 layer, +25% recharge | 2 layers, +25% recharge |
| Tractor Module | Module | +40 pickup | +80 pickup | +120 pickup |
| Salvage Scanner | Module | +10% salvage | +20% salvage | +30% salvage |

- **Stock parts:** a new ship has a stock part in each slot that adds nothing, no shield
  emitter and two empty module bays.
- **Prices:** a trader asks 80, 200 or 450 salvage for Mk I, II or III. Scrapping a spare gives
  a quarter of that, rounded down (20, 50 or 112).
- **Pictures and descriptions:** every line and every stock part has a 40-unit icon in the
  locked art style (`tools/art/gen_parts.py`, see `docs/art/STYLE.md`, "Part icons") and a
  short description. Both show on the loadout and at the trader; the notice when a crate is
  collected shows the icon and name.
- **Spares:** a pilot keeps up to 20 parts that aren't fitted.

**The loadout** (`src/platform/menus.cpp`, `draw_loadout`)

- The ship is drawn with a marker on each slot. A marker shows the fitted part's icon, its mark
  and how many spares fit it. The stick or arrows move round the ship.
- The panel below describes the fitted part, shows its stats and previews the spares that fit.
- Confirm opens the slot's spares as a list. Each stat of the highlighted spare is shown beside
  the fitted part's and beside the ship's total before and after (green better, red worse).
  Confirm fits it: the replaced part goes back to the spares, unless it is stock. Bomb scraps
  it.
- Start on a gamepad launches a run from the loadout, as from the hangar (or flies on when
  docked).

**Planned**

- More stats per slot, rolled as affixes: crit chance, crit damage and pierce on cores; graze
  radius on wings; trail damage and dodge on engines; damage reduction and ram damage on
  plating; shield on pickup on emitters; item find and a helper drone on modules.
- The loadout shows where each stat comes from (class, parts, skills).
- **Visible on the ship:** each slot gets 3 visual tiers in the locked style (for example
  plain, reinforced and prototype plating), picked by the fitted part's rarity: 6 slots, 3
  tiers, 4 frames.

## Loot and economy

**Built** (`src/game/world.cpp`, `src/game/combat.hpp`, `src/game/game.cpp`)

- **Part crates.** A kill sometimes drops a crate that falls and sways like a power-up, glowing
  by mark (Mk I pale, Mk II blue, Mk III amber):

  | Enemy | Crate chance |
  | --- | --- |
  | Tank, warden, lancer | 10% |
  | Fighter, splitter, sower | 4% |
  | Drone, dart, mine | 1% |

  Every boss drops 2 crates of Mk II or better. A found part is any kind and line. Mk II grows
  likelier from wave 1 and Mk III from wave 7.
- **The hold.** Flying through a crate puts its part in the run's hold. The hold has room for
  20 minus the pilot's spares. While it is full, crates show grey and pass by, so the pilot
  chooses what to carry. A notice with the part's icon and name shows each part collected.
- **Keeping what a run finds.** When a run ends (game over, quitting, restarting or closing the
  game), its salvage is banked and the hold's parts join the spares, as far as there is room.
- **Salvage** is the currency. A kill pays one salvage per full 100 points of the enemy's
  score, and a boss pays 60 x (loop + 1): 60 for the first boss, 120 for the second, and so on.
  A salvage scanner adds its percentage. Scrapping spares also pays.
- **Traders.** A trader stops by after every boss and after 25% of other waves; the run waits
  while the trader is open. A trader brings 3 parts rolled 3 waves deeper than the current one
  (Mk II or better after a boss). They are paid for with the run's salvage first, then the
  pilot's bank. A bought part goes straight to the spares, saved at once, and takes its room in
  the hold. Traders, like crates, only come on pilot runs, and roll from their own dice so a
  run's waves play out the same with or without them.
- **Docking mid-run.** At a trader stop, HANGAR opens the loadout with the run still waiting.
  The hold's parts move to the spares and are saved. They keep their room in the hold;
  scrapping a spare, or fitting one into a slot that held a stock part, frees room. Back
  returns to the trader, and Start on a gamepad flies on. The ship takes its new parts once, as
  the stop ends: hull damage taken stays taken (never below one point), and shield layers and
  bombs change by what the stop changed in all.
- Parts are never sold in the hangar between runs.

**Planned**

- Rarities and affixes, item level by depth, and item find (see Items and artifacts).
- Bigger drop odds for better rarities; each boss drops at least one Prototype.
- The cargo grid in place of the 20-part hold (see Carried artifacts).
- **Dismantling** that pays more for higher rarities, in the hangar's cargo and stash tab
  (scrapping a spare for a quarter of its price is built).
- **Trader:** sealed crates bought blind for one slot, like Kadala in Diablo 3.
- **Stash:** a store in the hangar for parts not in use, per pilot.
- **Missions:** a mission is a run of waves ending in a boss (5 waves today). Finishing one
  gives an experience bonus and a reward crate. The story will give missions places and names.

## Items and artifacts

**Built**

- The `Rarity` type and its save key exist (`scrap`, `standard`, `tuned`, `prototype`,
  `fleet_set`, `relic`), but only Standard parts drop or are sold. A part's level is its mark,
  1 to 3; stock parts are level 0.

**Planned**

Every item will have a slot, an item level and a rarity. The item level comes from how deep in
the run it dropped and sets how high its stats can roll. Rarity sets how many affixes it
carries and how its name and crate glow look.

| Rarity | Colour | Affixes | Diablo analogue | Example name |
| --- | --- | --- | --- | --- |
| Scrap | Grey | 0, lower base stats | Inferior | Dented Plating |
| Standard | White | 0 | Normal | Plasma Core |
| Tuned | Blue | 1 to 2 | Magic | Overclocked Plasma Core of the Comet |
| Prototype | Yellow | 3 to 5, random name | Rare | Ember Lattice (Prototype plating) |
| Fleet set | Green | Fixed, plus set bonuses | Set | Graveyard Fleet Engine (2 of 4) |
| Relic | Orange | Fixed, plus one unique power | Unique and legendary | Heart of the Dreadnought |

- **Affixes:** a prefix and a suffix pool per slot, each with a tier that rises with item
  level, for example "Overclocked" (+fire rate) and "of the Comet" (+speed). Prototypes draw
  several and get a two-word random name. Parts will then need a saved line key instead of the
  line being read from the name.
- **Relics** are alien or wreck artifacts with a power no affix gives. About 20 to start, a few
  class-only. Examples by slot:

  | Slot | Relic |
  | --- | --- |
  | Weapon core | Lancer's Eye: every fifth shot is a piercing beam |
  | Wings | Swallow Vanes: hard turns leave a burst of shots |
  | Engine | Comet Tail: the engine trail burns enemies it touches |
  | Plating | Mirror Lattice: 10% of orbs that hit bounce back |
  | Reactor | Heart of the Dreadnought: the special is full after each boss phase |
  | Shield emitter | Supernova Seed: once a wave, dying sets off a bomb instead |
  | Module | Navigator's Compass: shows the next drop on the map |

- **Fleet sets** are 3 to 4 pieces from one lost fleet, with bonuses at 2 pieces and at the
  full set. For example, the Graveyard Fleet: 2 pieces give +1 hull point per wave survived
  without a hit; 4 pieces make destroyed enemies fire their last shot back at their own side.
- **Carried artifacts** go in the cargo hold, not a slot, like Diablo 2's charms: a grid of
  8 x 3 cells, each artifact 1 to 3 cells tall, giving passive bonuses (star charts for item
  find, a salvaged black box for experience). Carrying more artifacts leaves less room for
  loot.
- **Sockets** (crystals set into a part, like gems and runes) are left for later.

## Pilot experience and skills

**Built:** nothing yet.

**Planned**

Pilots earn experience from kills (a tenth of the enemy's score) and from finished missions, up
to level 30. Each level gives 1 skill point. Each class has a tree of 3 branches with 6 skills
each, ranks 1 to 5, and deeper skills unlock once enough points sit in their branch.

| Class | Branch | Example skills |
| --- | --- | --- |
| Striker | Rail mastery | Faster Rail Lance charge, the beam pierces shields, a second beam at full charge |
| Striker | Gunnery | Crit chance, a third laser at rank 5, shots that split on a kill |
| Striker | Afterburners | Top speed, a short boost on a double tap, a speed burst after a kill |
| Vanguard | Bulwark | Longer dome, reflected shots hit harder, the dome heals 1 hull point |
| Vanguard | Fortress | More hull points, damage reduction, a repair over time between waves |
| Vanguard | Broadside | Side cannons, ram damage, a bomb charge from blocked shots |
| Phantom | Phase | Longer blink, shorter cooldown, a blink that leaves a mine |
| Phantom | Graze | Wider graze ring, more charge per graze, a fire-rate boost while grazing |
| Phantom | Echoes | More afterimages, afterimages that fire, a decoy that draws fire |

A respec costs salvage and rises with level, so a build can change without making choices
meaningless.

## Screens and flow

**Built** (`src/game/game.hpp`, `Game::Screen`)

```mermaid
flowchart LR
    Title <--> Options
    Title <--> Controls
    Title -- start --> Pilots["Pilots<br/>up to 6"]
    Pilots -- back --> Title
    Pilots -- new pilot --> Create["Create pilot<br/>class, name, paint, trail"]
    Create -- back --> Pilots
    Create -- create --> Hangar
    Pilots -- select --> Hangar["Hangar<br/>loadout, paint, trail, launch"]
    Hangar -- back --> Pilots
    Hangar <--> Loadout
    Hangar -- launch --> Flight["In flight<br/>crates, salvage"]
    Loadout -- Start --> Flight
    Flight -- pause --> Paused
    Paused -- resume or restart --> Flight
    Paused -- quit to title --> Title
    Paused <--> Options
    Paused <--> Controls
    Flight -- trader stop --> Trader["Trader<br/>3 parts"]
    Trader -- leave --> Flight
    Trader -- HANGAR --> Docked["Loadout, docked"]
    Docked -- back --> Trader
    Docked -- Start --> Flight
    Flight -- game over --> GameOver["Game over<br/>salvage and parts banked"]
    GameOver -- retry --> Flight
    GameOver -- hangar --> Hangar
    GameOver -- change pilot --> Pilots
    GameOver -- title --> Title
```

"Loadout, docked" is the loadout screen during a trader stop. A run that ends in any way (game
over, a restart or quitting from the pause menu, or closing the game) banks its salvage and
parts first.

**Planned**

The hangar becomes the hub between missions, with a tab each for the loadout, cargo and stash
(with dismantling), and skills. Parts are still bought only at trader stops in flight. A
mission ends on a result screen (experience, level ups, loot, salvage banked) whether the boss
went down or the pilot did, then returns to the hangar.

## Build order

Each step is a PR that is playable on its own.

1. **Pilots and saves** (done, PR 12). Pilot select and creation, one save per pilot, the
   hangar per pilot, `hangar.cfg` migration.
2. **Parts and the loadout** (done, PR 13). The part model, six slots and two modules, stats
   added up from parts, stock parts, crates and traders, and the loadout with comparisons. It
   replaced the stat levels from the hangar of PR 11.
3. **Loadout rework** (done, PR 15). Docking at trader stops, the ship view, the spares list
   with comparisons, and an icon and description for every part.
4. **Loot.** Rarities and affixes, the cargo grid, the mission result screen and dismantling by
   rarity.
5. **Experience and skills.** Levels, the three skill trees and respec.
6. **Relics, sets, artifacts, the stash and sealed crates at the trader.**
7. **Art.** Crate sprites per rarity, 3 visual tiers per slot on each ship, and the Smuggler's
   frame.
8. **Transfers between pilots.** A hangar screen to move items and salvage from one pilot to
   another.

## Decisions

- **Death** ends the run and nothing else: no hardcore mode, and the pilot and everything
  collected are kept.
- **Parts come only from combat and traders**, never from a shop in the hangar between runs.
- **A fourth class, the Smuggler,** joins Striker, Vanguard and Phantom.
- **Difficulty tiers** follow level 30: replaying at a higher tier raises enemy strength and
  item level, like Nightmare and Hell.
- **Missions become places** on the map once turning and the map are built.
- **Spares, stash and salvage belong to each pilot.** Moving items and salvage between pilots
  comes later, as its own feature (step 8).
