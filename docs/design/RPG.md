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
and relics.

- **Pilots, not hulls.** A pilot is made from a class (the Lance, Aegis or Wisp frame) and has
  a name, a look and a save file of its own. Two pilots of the same class are different
  characters.
- **Parts drive the stats.** The ship has six part slots and two module bays. Its stats are the
  class's base plus what the fitted parts add.
- **Parts come from combat and traders.** Enemies and bosses drop part crates in flight, and
  traders stop by between waves. Unwanted parts are scrapped for salvage.
- **Two ways to fly.** Missions have a script, an objective and an end. The endless run goes on
  until the ship is lost or the pilot extracts after a boss.
- **Pilots grow.** Kills and finished missions give experience up to level 30, and each level
  gives a skill point for the class's three-branch skill tree.

## Pilots

**Built** (`src/game/pilot.hpp`, `src/game/saves.hpp`, `src/game/skills.hpp`)

- Up to 6 pilots, one save slot each. A pilot keeps its class, name, look (paint and engine
  trail), experience and level, invested skills, beaten missions, fitted parts, spares and
  salvage.
- **Creating a pilot:** pick the class, type a name and pick the paint and engine trail. A name
  is up to 12 characters from `A-Z`, `0-9`, `-` and space, picked on an on-screen keyboard with
  the pad or keys; a callsign is offered. A new pilot starts at level 1, flies stock parts and
  has no salvage.
- **Deleting a pilot:** bomb button on the pilots screen, then confirm.
- **Saves:** each pilot is `pilots/slot1.cfg` to `slot6.cfg` in the per-user settings folder
  (`Pilot::kVersion = 8`). Files are written safely (a temp file, then a rename). A file that
  can't be read, isn't a pilot, or comes from a newer version locks its slot and is never
  overwritten. Demo and test runs never read or write saves.
- **Difficulty:** each pilot flies on `NORMAL` (the default, also for older saves) or `SUPER EASY`,
  changed in the hangar and used for every flight from then on. It only sets how often power-ups drop
  (see [Loot and economy](#loot-and-economy)).
- **From before pilots:** the first start with no `pilots` folder turns an old `hangar.cfg`
  into one pilot per hull that was upgraded or repainted (or one Lance pilot if only unspent
  salvage was left), then renames `hangar.cfg` to `hangar.cfg.old`. Each pilot keeps its look
  and gets back what its stat levels cost; the unspent salvage goes to the first. A v1 pilot
  (stat levels, before parts) gets its levels refunded as salvage when loaded; v2 and v3
  pilots load cleanly at level 1 with 0 XP and empty skill trees.

| Class | Frame | Role | Special | Leans on |
| --- | --- | --- | --- | --- |
| Striker | Lance | Precision damage, fragile | Rail Lance beam | Weapon core, reactor |
| Vanguard | Aegis | Tank, holds the line | Bulwark dome | Plating, shield emitter |
| Phantom | Wisp | Evasion, risk for reward | Phase Drift blink | Engine, wings |
| Smuggler (planned) | A new fourth frame | Loot and tricks: finds more, carries more | Cloak: briefly unseen, aimed shots go wide, the first shot after it hits harder | Modules, cargo hold |

**Planned**

- **The Smuggler:** a fourth class on a new frame in the locked art style. Its skill branches
  are Contraband (a bigger cargo hold, item find, better trader prices), Tricks (longer cloak,
  decoys, dropped mines) and Gunrunner (side-mounted scatter guns).
- **Class items:** most parts fit any class; some relics and set pieces are class-only.
- **Classes in the story:** each class has a job in the squadron and a companion with five missions of
  its own (see [`STORY.md`](STORY.md)).

## Ship parts

**Built** (`src/game/parts.hpp`, `src/game/parts.cpp`)

The ship has six part slots (core, wings, engine, plating, reactor, shield emitter) and two
module bays. Its stats are the class's base plus every fitted part, each stat capped. A part's
kind decides which stats it can carry, so a plating never adds fire rate.

| Slot | Stats it can carry | Ship cap |
| --- | --- | --- |
| Weapon core | Damage, fire rate, crit chance, crit damage, special charge | +100%, +60%, +50%, +150%, +100% |
| Wings | Handling, speed, graze radius, dodge, pickup range | +100%, +40%, +24 units, +30%, +120 units |
| Engine | Speed, handling, dodge, special charge, pickup range | (shared with wings/core/module) |
| Plating | Hull points, armour (damage reduction), shield recharge, handling, salvage find | +6, +40%, +75%, +100%, +100% |
| Reactor | Special charge, bombs, damage, fire rate, item find | +100%, +3, +100%, +60%, +100% |
| Shield emitter | Shield layers, shield recharge, hull points, armour, pickup range | 3, +75%, +6, +40%, +120 units |
| Module (2) | Pickup range, salvage find, item find, special charge, speed | 120 units, +100%, +100%, +100%, +40% |

Reactor bombs add to both the bombs a run starts with (2) and the bomb bay's size (5). A shield
layer takes a hit for the hull and comes back after each life; a lost layer recharges
in 12 s, faster with the recharge stat. Pickup range draws power-ups and part crates in from
beside the ship. Crit chance lets primary shots deal critical hits (`1.5x + crit damage %`),
dodge gives a chance to evade an incoming hit, armour (damage reduction) accumulates across
hits to deflect hull damage, graze radius widens the near-miss special charge ring (and
enables grazing for any class), and item find raises both crate drop chances and rarity rolls.

Parts come from eight lines with item levels `1` to `30` (`part_mark`: Mk I at lv 1–5, Mk II at
lv 6–12, Mk III at lv 13–30) and four active rarities (`Scrap`, `Standard`, `Tuned`,
`Prototype`). Base stats for Standard parts by mark:

| Line | Slot | Mk I (lv 1–5) | Mk II (lv 6–12) | Mk III (lv 13–30) |
| --- | --- | --- | --- | --- |
| Plasma Core | Core | +10% damage | +20% damage, +5% fire rate | +30% damage, +10% fire rate |
| Swept Wings | Wings | +15% handling | +30% handling, +3% speed | +45% handling, +6% speed |
| Ion Engine | Engine | +6% speed | +12% speed | +18% speed, +10% handling |
| Alloy Plating | Plating | +1 hull | +2 hull | +3 hull |
| Fusion Reactor | Reactor | +15% special | +30% special | +45% special, +1 bomb |
| Shield Emitter | Shield | 1 layer | 1 layer, +25% recharge | 2 layers, +25% recharge |
| Tractor Module | Module | +40 pickup | +80 pickup | +120 pickup |
| Salvage Scanner | Module | +10% salvage | +20% salvage | +30% salvage |

- **Stock parts:** a new ship has a stock part in each slot that adds nothing (level 0), no
  shield emitter and two empty module bays.
- **Line key & saves:** pilot saves are version 8 (`Pilot::kVersion = 8`). Every non-stock part
  saves its canonical `line` key (`plasma_core`, etc.) alongside its `rarity`, item `level`,
  `name` and stats; pilot `xp`, the pilot's bounty (`owed`), non-zero `skill.<key>=<rank>` entries and `mission.<id>.*`
  records are saved alongside them. Loading a version 2 save maps old mark levels (1, 2, 3) to item levels (1, 6, 13) and
  fills in the line key from the part name; v2 and v3 saves default to level 1 (0 XP, empty
  skills).
- **Prices and dismantling by rarity:** a part's base price rises smoothly with item level
  (80 at lv 1, 200 at lv 6, 450 at lv 13, up to 1045 at lv 30) and is multiplied by rarity
  (`Scrap` 0.5x, `Standard` 1x, `Tuned` 1.75x, `Prototype` 3x). Dismantling pays a rising share
  of value by rarity (`Scrap` 20% min 10, `Standard` 25%, `Tuned` 35%, `Prototype` 50%).
- **Pictures and descriptions:** every line and every stock part has a 40-unit icon in the
  locked art style (`tools/art/gen_parts.py`, see `docs/art/STYLE.md`, "Part icons") and a
  short description. Both show on the loadout, cargo hold and trader; the notice when a crate
  is collected shows the icon and rarity-coloured name.
- **Cargo hold (8 x 3 grid):** a pilot keeps up to 24 parts in an 8 x 3 cargo grid
  (`kCargoCols = 8`, `kCargoRows = 3`, `kMaxSpares = 24`).

**The loadout and cargo hold** (`src/platform/menus.cpp`, `draw_loadout`, `draw_cargo`)

- **Loadout:** the ship is drawn with a marker on each slot showing the fitted part's icon,
  rarity colour, item level and how many cargo parts fit it. Confirm opens matching parts as a
  list with the currently equipped part's name and side-by-side stat comparisons against both
  the fitted part and the ship's totals (including passive skill bonuses; green better, red
  worse). Confirm fits it; Bomb dismantles it. Start on a gamepad launches a run (or flies on
  when docked).
- **Cargo hold:** opened from the Hangar (`CARGO`) or at any time with `I` / `Tab` (`LB` / `L1`
  on gamepad) from Hangar, Loadout, Skills, Trader, Pause, or in flight (pausing the run,
  stowing found loot into cargo, and refitting on return). Shows the 8 x 3 visual grid with
  rarity-bordered cells and item levels, the currently equipped part's name, and side-by-side
  stat comparisons. Confirm fits the highlighted part into its slot (or the first empty module
  bay); Bomb dismantles it. The bulk-dismantle bar under the grid dismantles all `Scrap`,
  `Standard` or `Tuned` parts at once with a salvage preview (`Prototype` parts are never
  bulk-dismantled).

**Planned**

- More niche affix mechanics: pierce on cores, trail damage on engines, ram damage on plating,
  shield on pickup on emitters, and a helper drone on modules.
- The loadout shows where each stat comes from (class, parts, skills).
- **Visible on the ship:** each slot gets 3 visual tiers in the locked style (for example
  plain, reinforced and prototype plating), picked by the fitted part's rarity: 6 slots, 3
  tiers, 4 frames.

## Loot and economy

**Built** (`src/game/world.cpp`, `src/game/combat.hpp`, `src/game/game.cpp`)

- **Part crates.** A kill sometimes drops a crate that falls and sways like a power-up, glowing
  in its **rarity colour** (grey Scrap, white Standard, blue Tuned, yellow Prototype) and
  showing its item level (`L1`..`L30`):

  | Enemy | Base crate chance (scaled by Item Find) |
  | --- | --- |
  | Breaker, raider captain, sentry | 15% |
  | Any elite | 10% |
  | Riveter | 3% |
  | Tank, warden, lancer | 2% |
  | Fighter, splitter, sower, raider, thief | 0.75% |
  | Drone, dart, mine | 0.2% |

  Every boss drops 2 crates rolled 2 waves deeper (`min_level = 6`), guaranteeing **at least one
  Prototype** and a second crate of `Tuned` or better. Item level tracks wave depth (±1,
  clamped 1..30) and rarity weights shift upward with wave depth and `ItemFind`.
- **Power-ups** (`drop_chance`, `drop_scale` and `Challenge` in `combat.hpp`) last for the flight only.
  The pilot's difficulty decides how many there are. Crates, salvage, experience and the enemies are the
  same in both. Kills used to drop twice as often, before the waves had twice as many enemies.

  | Source | Super easy | Normal |
  | --- | --- | --- |
  | Kills | 2.5% (drone) to 30% (tank, warden) | A fifth of that |
  | Elites | 35% | 35% |
  | Breaker, raider captain, sentry | 100% | 20% |
  | Asteroids | 8% | 1.6% |
  | The middle of a wave | 1, of any kind | 1, a weapon until the guns are at level 3 |
  | The start of an act | 1, likewise | 1, likewise |
  | Every other mission wave with no middle | None | 1, likewise |
  | Boss | Weapon, repair and 1 of any kind | Weapon and repair |
  | Each boss phase that ends, but the last | 1 weapon or repair | 1 weapon or repair |
  | One comes about every | 6 to 11 seconds | 13 to 22 seconds |

- **The hold.** Flying through a crate puts its part in the run's hold. The hold has room for
  `24` minus the pilot's occupied cargo cells. While full, crates show grey and pass by. A
  rarity-coloured notice with the part's icon and name shows each part collected.
- **Mission result screen and keeping loot.** When a run ends (game over, extracting via
  `END MISSION` after a boss, quitting, restarting or closing the game), its salvage and
  experience (kill XP plus mission clear bonuses) are banked and the hold's parts join the
  cargo grid as far as there is room. On pilot runs, the result screen shows `MISSION COMPLETE`
  (when a boss was beaten or extracted) or `MISSION FAILED`, score, wave reached, bosses
  defeated, salvage and XP banked, any level-ups and skill points gained, an XP progress bar,
  a rarity tally and the top parts kept with icons and rarity colours, then leads to Retry,
  Hangar, Change Pilot or Title. After a mission it shows the mission's name, says
  `MISSION COMPLETE` only when the objective was met, gives the reason when it was not, shows the
  score and time of a win, says what it opened on the map and the pilot's new rank (or that it set a new best), shows what the pilot is
  `WANTED FOR` and what it adds to the bounty, and leads
  to Missions, Fly Again, Hangar or Title after a win and Retry, Missions, Hangar or Title after
  a loss. A mission lost past its first act leads to Retry This Act, Restart, Missions, Hangar or Title.
  A bonus that was done has a line of its own, in gold between two stars.
- **Salvage** is the currency, shown live under the wave counter in the gameplay HUD. Kills
  pay one salvage per 200 points of enemy score, with what is left over carried to the next kill, and a boss pays 60 x (loop + 1):
  60 for the first boss, 120 for the second, and so on. A salvage scanner adds its percentage, also to
  what missions and their parcels pay.
  Dismantling parts in Loadout or Cargo also pays, scaling up with rarity.
- **Traders (optional docking beacon),** in the endless run only. After every boss and after 10%
  of other waves (at least 2 waves apart), an optional **docking beacon** (`TRADER` / `DOCK`) drifts slowly down
  the opposite horizontal lane of the field (never pulled by a Tractor Module). Flying into the
  beacon opens the trader while the run waits; steering past lets it drift away without
  interrupting flight. A trader brings 3 parts rolled 3 waves deeper than the current one
  (`Standard` or better normally; `Tuned` or better and level 6+ after a boss). Highlighting
  an offer compares its stats directly against the currently equipped part (with per-stat
  diffs, not global ship totals). Purchases spend the run's salvage first, then the pilot's
  bank, and go straight to cargo. After defeating a boss, the trader also offers `END MISSION`
  after `LEAVE` to extract cleanly to the result screen.
- **Docking mid-run.** At a trader stop, HANGAR opens the loadout with the run still waiting.
  The hold's parts move to cargo and are saved. Dismantling a spare, or fitting one into a
  stock slot, frees room. Back returns to the trader, and Start on a gamepad flies on. The ship
  takes its new parts once, as the stop ends: hull damage taken stays taken (never below one
  point), and shield layers and bombs change by what the stop changed in all.
- Parts are never sold in the hangar between runs.

**Planned**

- **Trader:** sealed crates bought blind for one slot, like Kadala in Diablo 3.
- **Stash:** a store in the hangar for parts not in use, per pilot.
- **Known drops:** the map shows which relics and set pieces a region can drop, so replaying a
  mission is a hunt for something in particular.

## Items and artifacts

**Built** (`src/game/parts.hpp`, `src/game/parts.cpp`)

Every found or bought part has a slot, a saved `line` key, an item level (`1` to `30`) and a
rarity. Item level comes from wave depth and sets both base tier and affix tier (4 tiers:
lv 1–5, 6–12, 13–20, 21–30). Rarity sets affix count, naming, crate glow and dismantle payout:

| Rarity | Colour | Affixes | Status | Example name |
| --- | --- | --- | --- | --- |
| Scrap | Grey | 0, lower base stats | Built | DENTED ALLOY PLATING |
| Standard | White | 0 | Built | PLASMA CORE MK II |
| Tuned | Blue | 1 to 2 (prefix and/or suffix) | Built | OVERCLOCKED PLASMA CORE OF THE COMET |
| Prototype | Yellow | 3 to 5, two-word random name | Built | EMBER LATTICE |
| Fleet set | Green | Fixed, plus set bonuses | Planned (step 6) | Graveyard Engine (2 of 4) |
| Relic | Orange | Fixed, plus one unique power | Planned (step 6) | Heart of the Dreadnought |

- **Affixes:** prefix and suffix pools per slot (`kPrefixes`, `kSuffixes`), each with 4 tiers
  rising with item level. Tuned parts draw 1 to 2 affixes and combine prefix/suffix into the
  part name; Prototypes draw 3 to 5 distinct affixes and get a two-word random name.

**Planned**

- **Relics** are parts of the ships lost at Lantern (see [`STORY.md`](STORY.md)) with a power no affix gives. About 20 to start, a few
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
- **Carried artifacts** occupy 1 to 3 vertical cells in the 8 x 3 cargo grid, giving passive
  bonuses (star charts for item find, a salvaged black box for experience) at the cost of cargo
  space for loot.
- **Sockets** (crystals set into a part, like gems and runes) are left for later.

## Missions

**Built** (`src/game/mission.hpp`, `src/game/mission.cpp`, `src/game/progress.hpp`,
`src/game/progress.cpp`, `src/game/story.hpp`, `src/game/story.cpp`, `World::begin_mission`)

A mission is flown from `MISSIONS` in the Hangar. It has a kind, scripted waves, an objective and
an end. The story around them is in [`STORY.md`](STORY.md). Each is part of the
region's story, about one of the squadron, a contract on the side, or hidden, which decides what it opens.

| Mission | Part | Kind | Objective | XP | Salvage |
| --- | --- | --- | --- | --- | --- |
| Tryouts | Story | Waves | Survive 10 waves in four acts: hit 20 targets, bring Bear through, count kills with Tanaka, and beat the raiders' captain. Bonus: shoot down more than Tanaka in her act | 250 | 40, and 30 for the bonus |
| Home Field | Story | Defend | Survive 13 waves, in three acts, with the Perch (360 hull) still standing. Bonus: keep it above a third | 300 | 50, and 30 for the bonus |
| Special Delivery | Story | Catch | Catch 110 of the 206 parcels that 30 drivers and a hauler throw, in three acts, and see the hauler across. Bonus: lose no driver | 300 | 1 a parcel, and 30 for the bonus |
| Fill Her Up | Contract | Hold | Fill two rings, 54 seconds each, then a third in 62 while thieves drain them, then a towed one in 105. Bonus: no thief gets away with fuel | 300 | 50, and 30 for the bonus |
| Late for Dinner | Contract | Race | Fly the whole lane in three acts, starting with a minute on the clock, and be through the doors before they shut. Bonus: get there before Tanaka, who takes 6:10 | 350 | 60, and 30 for the bonus |
| Crossfire | Contract | Waves | Survive 13 waves in three acts, with everything firing twice as fast. Bonus: charge the guns full 12 times | 350 | 60, and 30 for the bonus |
| Roll Call | Character | Catch | Catch the flight recorders of nine squadrons that Kane throws out, 9 of each, in three acts. Bonus: lose none of the Ninth's | 350 | 60, and 30 for the bonus |
| Both Wings | Character | Defend | Cover Wren while she welds 15 seams of a fifth ship, in three acts. Bonus: she stops no more than 10 times | 350 | 60, and 30 for the bonus |
| Keeping Count | Character | Race | Fly Kane's lane in three heats against Tanaka and shoot out his beacons before the alarm gets through, then the mast at the end. Bonus: win two heats of the three | 350 | 60, and 30 for the bonus |
| The Ninth Seat | Hidden | Race | Follow a ship without a name through a dark yard in three acts without losing its signal, then pick up the crate that it leaves. Bonus: keep the signal above half | 400 | 80, and 30 for the bonus |
| Bring It Back | Story | Tow | Tow Bear home in three acts of 95, 105 and 110 seconds with him on the line. Bonus: nobody cuts it | 380 | 70, and 30 for the bonus |
| Blackout | Story | Crack | Take Kane's relay apart in three acts: six guns and their fuses, the core behind two rings, and the core behind three locks. Bonus: set off no surge | 420 | 70, and 30 for the bonus |
| Straight Through | Character | Escort | See three freighters through a closed lane in three acts of 95, 90 and 90 seconds on the move. It is lost with Bear's, or with both of the others. Bonus: all three arrive | 380 | 60, and 30 for the bonus |
| Hale's Hour | Character | Quiet | Follow Hale for three acts of 85, 95 and 87 seconds, unarmed, past lights that see a running engine. It is lost at the third time seen in one act, or after 8 seconds too far behind him. Bonus: never seen in any act flown | 400 | 60, and 30 for the bonus |
| Victory Lap | Story | Boss | Clear 6 waves in two acts, then beat Kane in the Victory. Bonus: shoot out all six show lights | 500 | 80, and 30 for the bonus |

**The map.** `MISSIONS` opens a star chart of the region, titled with its name and how many of its
missions are beaten, the pilot's rank and their bounty. Each mission is a marker with a glyph for its kind: amber when it is open,
green with a tick when it is beaten, grey with a padlock when it is locked. The stick or arrows
step to the nearest marker that way. A panel below shows the highlighted mission's briefing,
objective, bonus and reward, and then the pilot's best score, fastest win and number of wins, `NOT BEATEN
YET`, or what has to be beaten first. A route is grey until the mission it comes from is beaten, dim
amber while the one it leads to is still locked, and bright once that is open. Its dashes move until
that one is beaten too.

- **Unlocking.** A new pilot has only Tryouts. It opens Home Field and Fill Her
  Up; Home Field opens Special Delivery and Both Wings, Special Delivery opens Crossfire and Bring It Back, and that opens Blackout and Straight Through, Fill Her Up opens Late for Dinner, and that opens Roll Call and Keeping Count, Roll Call opens Hale's Hour. Roll Call, Both Wings and Keeping Count together open The Ninth Seat. A **hidden** mission isn't on the map, and isn't counted
  in what is left there, until it opens. Then it counts for the boss as the others do. The story missions of
  a region open in order. Its boss opens after all of them and any three of the other nine, or
  the same share of those built so far, rounded up: with the eight there are now, the hidden one aside, that is any three.
  A locked mission can be looked at but not flown.
- **Rank** (`board_rank`). A new pilot is 912th on the Board. Each mission beaten in the first region
  moves them up, to 655th, 471st, 338th, 243rd, 174th and so on to 10th with all 14, whichever they are.
  Beating Kane makes them ninth, and there it stays. It is worked out from the missions beaten, not
  saved.
- **Replay.** A beaten mission can be flown again at any time for the same pay, and it stays open
  even if the routes change in a later version.
- **Acts.** A rebuilt mission has acts. From the second on, each shows its name and an objective of its own,
  and brings a power-up as it begins. The first begins under the mission's own name. A mission lost past its
  first act can be tried again from the act it had reached, with at least the weapon level, bombs and thrust
  the ship had then and the station as it was, but with at least half its hull.
  That can be done as often as needed. A win counts for the map, the rank, the reward and the number of
  wins, but sets no best score or time. Leaving for the map, or starting over, gives the act up.
- **Bonus.** A rebuilt mission has one thing more to do. It pays salvage every time, only in a flight from
  the start, and puts a gold star on the mission's marker for good. For Home Field a mark on the Perch's bar
  shows how far it may fall, and goes once it has.
- **Where the marker starts.** On the first mission the last win opened, else the mission just
  flown, else the first open one not beaten yet.
- **Saves.** Each beaten mission is stored in the pilot's file as `mission.<id>.wins`, `.score` and
  `.seconds`, from version 5 on, and `.bonus` once its bonus is done, from version 8 on. The score and the
  time are each the best of any win from the start, and 0 if there is none. Older saves
  load with nothing beaten, because wins were not recorded before. Records of missions this build
  doesn't know are kept. Missions beaten under their names in the first story count under the ones
  they have now. A file with both names of one mission keeps the best of the two and all the wins. The
  boss now waits for every story mission, so a pilot who had it open without Special Delivery has to
  beat that first.
- **Attempt times** (`attempts.hpp`). Every attempt a pilot makes is one line in `attempts.csv`, next
  to `settings.cfg`: when it ended (UTC), pilot, class, level, mission, result, seconds in flight,
  the last wave and the act it was flown from (1 is the start; lines from before the acts end at the wave). The result is `won`, `ship_lost`, `station_lost`, `out_of_parcels`, `out_of_time`, `order_lost`, `bear_down`, `recorders_lost`, `wren_in`, `alarm_raised`, `quarry_lost`, `bear_adrift`, `convoy_lost`, `hale_turned_back`, `hale_lost` or
  `left`. Time spent paused doesn't count. Restarting, quitting to the title or closing
  the window before the mission is decided counts as `left`.
  The file never leaves the player's computer and the game never reads it.
- `--mission ID` flies any mission without a pilot, so it ignores the map and records nothing.
  `--act N` starts it from a later act.

**The story around a mission** (`Game::Screen::Scene`, text in `story.cpp`, portraits from
`assets/src/portraits/`)

- **Briefing.** Choosing a mission that isn't beaten yet opens three to five lines from the crew,
  each with a portrait and written out as it is said, then two replies to choose from.
  Neither reply is wrong and the choice changes nothing but the answer. The first press finishes a
  line and the next goes on. The bomb button or Start skips to the flight, and Back returns to the
  map. Beaten missions, and the one just flown, start straight away.
- **Debrief.** The first win is talked over before the result screen. The bomb button, Start or
  Back skips it.
- **Reading it again.** The bomb button on the map plays an open mission's briefing, and its debrief
  too once it is beaten.
- **Radio.** Some waves open with a line on the radio, up to two rows of 44 characters in a panel
  under the counters for six seconds. It is only said the first time through a script that repeats,
  and never over a boss. Home Field also has one for each gun, and Special Delivery, Fill Her Up, Roll Call and Both Wings one for the
  first time the bonus slips away. In Tryouts, Crossfire, Roll Call, Both Wings, Keeping Count, The Ninth Seat, Bring It Back, Blackout, Straight Through, Hale's Hour and Victory Lap some lines (`Cue`) answer what happens instead, each once
  a flight: Bear's shield going down, Tanaka's tenth, how the count or the lights came out, the first armour patch that sticks. These are heard out when the
  next wave begins, and its own line waits. What can wait (`World::aside`) is only said while nobody is speaking. The boss has lines of his own (see Bosses).
- **The Board notice.** Every mission that ends adds a line under `WANTED FOR` and an amount to the bounty: its
  own line for the first win (265 to 2,200), 240 for a lost ship, 180 for a lost station, 60 for
  running out of parcels, 130 for losing the big order, 170 for losing Bear, 70 for losing too many recorders, 75 for Wren having to come in, 45 for running out of time, 55 for letting the alarm through, 35 for losing the ship in the dark, 85 for letting Bear drift off, 90 for losing the freighters, 65 for Hale turning back and 50 for losing Hale. A win after the first is judged by how it was
  flown: 5 for the fifth, 150 with no hit to the hull, 130 on the last hull point, and otherwise
  one of four lines in turn (70 to 110). Leaving early costs nothing. The result screen shows the line, and the map shows the total. It is stored as `owed` in the pilot's file from version 6 on, and nothing in the game
  depends on it.

**In flight**

- **Threat.** Each scripted wave names the endless-run wave it is as hard as. That number sets
  enemy strength, how many machines come as variants and elites, item level and the boss's salvage, in
  place of the wave number. The variants and elites are drawn from the flight's seed, so they differ from
  one attempt to the next while the formations stay the same. [`STORY.md`](STORY.md#enemies) lists them.
- **Defend.** Shots that reach the station cost it 1 hull. Ships that reach it cost 1, 3 or 5 by
  size and are lost without paying. At zero the mission is lost, whatever ships are left. Nothing comes in
  from below here.
- **The Perch's guns** (Home Field, `Station::Gun`). Four, and none works in the first act. From the second
  on Wren mends them one after another, 24 seconds each, and patches up 30 hull as each comes on. A gun that
  works shoots by itself at what comes within 420 units and 40 degrees of straight up, twice every 0.6
  seconds for 3 hit points times the wave's scale. **Raiders** go for the gun she is mending: while one cuts, the
  mending stops and goes back, and the hull loses 1 every 0.8 seconds. The guns can't reach them there, and once
  all four work, the one a raider cuts at stops shooting.
  **Breakers** take 35% of the damage of the ship's own weapons and all of a gun's. They follow the ship, so
  the way to beat one is to lead it to within 78 units of the line above a gun, which green arrows mark.
- **The squadron** (`squad.hpp`, `world_squad.cpp`) flies beside you in Tryouts and Victory Lap, and Tanaka alone, by rules of her own, in Keeping Count. It leaves with you
  when you win. Tanaka is quick and shoots at what is closest, Bear is slow and throws flak, and Hale stays further up and hits
  hardest. Their shots are teal and fainter than yours, scale with the wave and don't charge your special. They
  leave targets and show lights to you, keep 84 units out of your way where there is room, and nothing hits
  them, except Bear in his act.
- **Tryouts.** *Act 1, Wren's targets* (waves 1 and 2): painted scrap comes down, across and up from behind the ship every 2.6
  seconds, and where it comes from below the edge blinks for a second first. Any hit counts, and wave 2 goes on until 20 are hit.
  - *Act 2, Bear's shield* (3 to 5): it is 92 units across from him to its edge, stops every shot and breaks up small machines.
    It holds 16 hits and charges 2.2 a second, but only with you inside it. Once it is down his 36 hull take
    the hits, until it is back at 35%. Machines closer to him than to you aim at him, and the mission is lost with him.
  - *Act 3, Tanaka's count* (6): she shoots faster and further to the sides, and both counts are on the bar at the top.
  - *Act 4, the real thing* (7 to 10): with Tanaka and Bear, and Hale for the last wave. It ends with the **raider captain**: 520 hit points times
    the wave's scale. He sways across the top with fans of five and rings of sixteen, and every fifth time dives: a
    column follows the ship for 0.6 seconds, stands still for half a second, and he comes straight down it. Closer than 110 units to
    him he dives at once. At two thirds and at one third of his hull he calls in darts, then fighters. He never leaves.
- **Victory Lap.** *Act 1, the opening act* (waves 1 to 3): Kane goes by over the grandstands, trailing fireworks, with Tanaka and Bear beside you.
  - *Act 2, the lights* (4 to 6): two show lights come with each wave, one to a side, 46 hit points times the wave's scale each. Their
    beams follow the ship at 86 units a second. After 1.25 seconds in one a volley lands there that costs 1 hull and throws ten shots
    outwards, and that light is dark for 2.4 seconds. Hale and Tanaka are with you.
  - *Act 3, the star* (7): Kane, alone. Of the lights left on, one or two bring one more spotlight to his, three or four bring two, and five or six bring three.
- **Crossfire** (`crossfire.hpp`, `world_crossfire.cpp`). Both sides fire ammunition from the depot, so everything fires twice as fast here
  (`MissionSpec::tempo`): the ship's guns, its missiles and every machine. Specials, and how fast shots fly, are as they are elsewhere.
  - *The gun charge.* The bar at the top fills with 45 points: 1 for a drone or a dart, 2 for most others, 4 for a tank or a warden and
    12 for a sentry, twice that for an elite and nothing for a mine. Nothing shot down for 1.7 seconds, with a ship there and something to shoot
    at, and it goes down 12% a second. A hit to the hull halves it, but not during an overdrive. When it is full the guns go into **overdrive**: for 5 seconds the ship
    fires another half as fast, and then the bar starts from nothing.
  - *Riveters* (from the second act on) are repair machines. They come up to 205 units above the ship, 50 degrees apart, and back off if it comes within 125.
    They have no guns. Every 6 seconds, times the wave's fire scale, each throws an **armour patch**, and after 15 they leave. While there is no ship, nor a decoy of one, they wait for the next one and throw nothing.
    A patch is 25 units across from its middle and drifts at the ship at 105 units a second. It stops every shot, theirs too, and has 24 hit points times the
    wave's scale. If it reaches the ship it sticks to its nose for 6 seconds and stops what the ship fires, until it is
    shot through. It does no damage. There are at most 7 at once, a bomb breaks them all up and the Aegis's dome burns them.
  - *The two sentries* (act 3) have 1000 hit points times the wave's scale each. They throw fans of five and of three and rings of twelve at the
    ship, and after every four volleys each turns on the other: a line between them for 0.9 seconds, then nine shots along it. Whatever
    one fires takes 11 times the wave's scale off the other, and off any machine that it hits, so the quick way is to stand where one is
    behind the other. The one that is left is joined by three riveters, once. It fires 25% more often, its rings are of eighteen, and there is one more where it would have turned on the other.
  - Once it is won, the depot goes up.
- **Pauses.** A wave's first formation comes in under its banner, half a second after the last wave is
  cleared. The calm in the middle of a wave lasts 0.8 seconds, and once two enemies or fewer are left the
  next formation comes 0.4 seconds later, unless one of them is still on its way in. The start of an act has 4 seconds of quiet. The way to a boss
  and the endless run keep their longer pauses.
- **Catch** (`CourierRun`, `Hauler`). Each driver throws five parcels and one red gift from Kane. A parcel pays
  1 salvage. A gift that is caught takes one parcel back and does no damage, and the parcel that replaces it
  pays nothing. A gift that is shot blows up: 22 hit points times the wave's scale to every machine within 95
  units, and it sets off other gifts there. The mission is lost once too few parcels are left to come.
  - *Act 1:* 12 drivers, one every 10 seconds. From the second on a raider goes after each, and two in the
    second half. They hang below him, always on the field where
    the ship can hit them, and cut 1 of his 8 hull every 0.8 seconds until he is across. A driver who is cut down drops what
    he had left all at once, on fire: it falls faster and is gone after 3.4 seconds.
  - *Act 2:* 9 pairs of drivers from both sides, every 13 seconds, with two raiders after them and later three.
  - *Act 3:* the hauler crosses in 108 seconds and throws 56 parcels and 8 gifts. Two raiders come for it every
    7.5 seconds, and later up to four. It has 100 hull, and the mission is lost with it. The win comes when
    it is across and enough has been caught.
  - An act tried again starts with at least enough parcels for three in four of the rest to do.
- **Roll Call** (`roll_call.hpp`, `world_roll_call.cpp`) is a Catch too, with flight recorders in place of parcels. Kane's scow flies in,
  sways across the field above the middle and throws them out. Each of nine squadrons has a colour and 9 recorders to find. The bar at
  the top shows all nine and how many can still be lost. The scow holds only so many, and the mission is lost once too few are left.
  A recorder that is caught pays 50 points, and a whole squadron 500.
  - The scow can't be shot down, but 34 damage times the wave's scale shakes the next throw loose, no sooner than 55% of the usual time after
    the last. It stops the ship's shots. Hits while an act is announced don't count.
  - A machine's shot breaks a recorder that it hits near the middle. The ship's own go by.
  - One throw in every 4 to 6 is a **mine**: caught, it blows up two recorders of the squadron that has the most without being complete. Shot, it blows up what is close to it, machines and other mines, and no recorder. Left to fall, it does nothing.
  - *Act 1:* three squadrons from 46 recorders, one every 4 seconds.
  - *Act 2:* four squadrons from 62 recorders, in bundles of five every 11 seconds. The strap holds for 3.2 seconds, shaking harder and harder.
    Caught before that, all five count; later they fly apart into a fan, and a shot breaks one and frees the rest.
  - *Act 3:* the Eighth's and the Ninth's from 46 recorders, one every 5 seconds, the Ninth's falling a third faster. They have been hit
    before: the first shot only cracks one, and the second breaks it. A machine aims at a recorder within 240 units of it, if the ship isn't closer. Kane's own comes last, and again if it is lost.
- **Both Wings** (`wings.hpp`, `world_wings.cpp`) is a Defend with Wren in place of the station. The ship she is building stands in the
  lower half of the field, and she welds along it, one seam after another. The script of an act starts over until its seams are done. The bar at
  the top shows them, with the patches left on her suit and, while the bonus can be won, how often she has had to stop.
  - A machine within 330 units of her shoots at whoever is closer, her or the ship. A shot within 18 units of her is used up. It costs one of
    her suit's 9 patches, and she stays behind the wing for 2 seconds. After that nothing hits her for 1.5 seconds. A machine that flies into her does
    the same. Each finished seam mends a patch, and each act starts with all 9. Without any left she has to come in, and the mission is lost.
  - *Act 1, the left one:* five seams of 18 seconds.
  - *Act 2, the right one:* five of 14 seconds, and each needs a part first. Parts drift down the field, no more than two at a time and 5 seconds
    apart. The ship catches one by touching it, is 26% slower with it, and hands it over within 78 units of Wren. She takes them ahead of time. A
    hit to the hull shakes it off. One that is missed comes again. Thieves hook a part in 1.1 seconds and climb away with it, and drop it when they are shot.
  - *Act 3, the last weld:* five of 18 seconds, where the wings join the hull and at the engine. Raiders put a torch on her line: she can't weld
    meanwhile, and every 4 seconds it costs a patch.
  - Each wing that is on has a gun that works like those of the Perch. When the last seam is done the ship flies off for a moment by itself.
- **Hold** (`RingPlan`). A ring fills while the ship is inside it and drains at a fifth of that speed when it
  leaves. One that has been full doesn't drain by itself any more. The rings drift further than their own
  radius, so the ship has to follow them. An act ends when all its rings are full at once.
  - *Act 1:* two rings. *Act 2:* a third, higher up, while those two have to stay full.
  - **Thieves** (22 hit points times the wave's scale) come in pairs from the second act on, for a ring that has
    been full first, and never for a dry one while there is fuel elsewhere. One runs out a hose, takes 1.5 seconds
    of fuel a second until it has 12, and leaves by the nearest side at 105 units a second. With every ring dry
    it leaves with 3 seconds or more, and with less after waiting 10 seconds. Shot down before it is away, all it took goes back to
    the rings that were full before, the one that is short of the least first, and what is over is lost. In the
    third act it goes back to the only ring there is. When an act ends, its thieves leave with nothing.
  - *Act 3:* the others are taken away, and the hauler comes in on the left and tows a last one round the whole field, at 92 units a
    second. It drives, and the ring goes where 112 units of rope pull it.
- **Race** (`Lane`, `LanePlan`). The lane rushes down the field and the ship has to get to its end. It is about
  140 lane seconds an act, and what matters is how fast they go by: at 0.8 of the normal speed with the ship at the
  bottom, up to 1.5 with it 380 units from the top. The clock starts at 60 seconds and stops only while an act is
  announced. At zero the mission is lost.
  - **Gates** add 4 seconds when flown through, an elite shot down 3, and each later act 15. The clock holds 90 at most.
  - **Walls and wrecks** cost 1 hull and give way when the ship flies into them. It drops to 35% of its speed and needs
    1.6 seconds to pick up again. The Vanguard drops to 61% and needs one. They stop the shots of both sides,
    but not the Rail Lance or a bomb. The **posters** in Kane's walls
    (9 hit points times the wave's scale) and the smallest wrecks (7) can be shot away. There is always a way through for
    the slowest ship at the highest speed, but in places only through a poster.
  - *Act 1:* wrecks. *Act 2:* walls, and some machines come from behind. *Act 3:* walls that slide from side to side,
    and then the **doors**. They stop 270 units from the top. The gap starts 330 units wide, or less with
    under 75 seconds left, and closes to 96 within 9 seconds. There the doors stick. At zero they do so for 5 seconds more,
    and then the race is lost, unless an elite shot down puts time back on the clock. A ship between them is pushed into the gap.
  - **Tanaka** is a mark on the bar that crosses it in 370 seconds. An act tried again has no Tanaka and no bonus, and
    starts with the clock as it was then, but with 45 seconds or more.
- **Keeping Count** (`beacons.hpp`, `world_beacons.cpp`) is a Race with another end. It has no gates and no doors. The clock says when the alarm
  gets through to Kane, starts at 60 seconds and holds 90. At zero the mission is lost.
  - **Beacons** (9 hit points times the wave's scale) stand all along the lane, about 50 to an act. One that the ship shoots out adds 3 seconds, and
    one that Tanaka does adds 2. One that is left lit takes 3 off. Flying into one costs hull and speed as a wall does, and it counts for nobody.
  - **Tanaka** flies in the lane beside the ship, and each beacon counts for whoever shot it last. She pulls ahead of a slow ship and drops back from a fast one,
    crashes into things now and then, and waits up to 60% less between two shots when she is behind and up to 60% longer when she is ahead. Right behind her,
    34 to 260 units, the lane goes by 0.3 faster. When the ship is down to its last hull point she comes back to it for 6 seconds, once an act. Nothing shoots at her.
  - **Messengers** (50 hit points times the wave's scale) come from behind in acts 2 and 3, three and two of them, with a warning at the edge 1.2 seconds before. They fly
    faster and faster, so only a ship high up the screen keeps up. One counts for three beacons, and one that gets away takes 8 seconds off.
  - *Act 1:* wrecks. *Act 2:* walls and posters. *Act 3:* walls that slide, and at the end the **mast** with six lamps (46 hit points each, times the wave's scale). Their shutters
    are open for 62% of the time. Shots, bombs and beams only hurt a lamp that is open. The race is won when all six are out, whoever shot them.
  - Each act is a heat, won by whoever has put out more beacons in it, and the next one starts from nothing. The beacons that are left go out as it does, but a messenger flies on into it.
- **The Ninth Seat** (`chase.hpp`, `world_chase.cpp`) is a Race without a clock, gates or doors, in the dark.
  - The **ship ahead** flies at about 1.1, a little faster and slower in turn, so that it is as far ahead as the ship's height on the screen lets it get, up to 420 units above the top.
    Closer than 185 units, or no more than 110 further up the screen, it **bolts** for 2.4 seconds: 0.65 faster, and at least 0.45 faster than the ship. So does a shot
    within 24 units of it, but only one every 7 seconds.
  - The **signal** goes from full to nothing in 8 seconds while that ship is out of sight, and back in 3 while it is in sight. At nothing the mission is lost. It stands still
    without a ship and while an act is announced, and each act starts with all of it.
  - The ship's **lamp** shines 440 units ahead of the nose, 21 degrees to each side, and 115 all round. The rest of the yard is dark, with only the outlines of the wrecks to be seen.
  - In acts 2 and 3 the ship ahead puts its **lights out**, four and three times, for 4.5 and 4 seconds, after a flicker of 0.9. Then it is only in sight in the lamp. What its engine leaves glows brighter.
  - **Sleepers** (12 hit points) wake up after 1.5 seconds in the lamp, after 1.3 seconds of shooting within 240 units of them, at once when something in the lane blows up within 260 or from a Rail Lance within 480,
    and when a shot leaves something of them. Left alone they calm down in 4 seconds. Two of three wake up as darts and the third as a fighter, with the share of hit points that is left. One shot dead in its sleep stays dead.
  - Kane's **watch lights** (30 hit points) are in act 3. They turn 46 degrees a second and reach 330 units, 12 degrees to each side. A ship that is in one for 0.45 seconds
    wakes everything on the screen and brings an ambush of darts. The light is out for 5 seconds then.
  - The patrols are few and come when they are due, however few are left of the last one.
  - At the end of the lane the ship ahead stops, leaves a **crate** and goes. Nothing more comes, and the mission is won by touching the crate.
- **Tow** (`tow.hpp`, `world_tow.cpp`). An act of Bring It Back ends after so many seconds with **Bear** on the line. Without him they stand still, and so they do while an act is announced.
  - **The line** is 112 units long and doesn't stretch. Nothing pulls him down out here: he goes on the way he was going until it stops him, so he hangs where the ship
    has just been, swings wide in a turn, and is above a ship that goes down past him. The ship is 12% slower with him, and the heavy Aegis isn't. Coming within 62 units of him hooks him on.
  - His **shield** (38 units round him) stops 12 shots, comes back after 2.2 seconds without one at 3 a second, and once it is down has to be 40% full to come back on. Without it he can take
    16 hits, which each act gives back, and then the mission is lost. Machines shoot at whoever of the two is closer.
  - **Swinging** at 165 or more the shield breaks what it meets and loses nothing: rocks, drones, darts and raiders at once, and anything larger, or an elite, takes 26 at a speed of 300, times the wave's scale, once
    every 0.35 seconds, and throws him back. Slower, a machine costs it 1 and a rock 2.
  - *Act 1:* a **rock** every 4.2 seconds, 20 to 36 units across the radius, with 0.42 hit points for each, times the wave's scale. They cost the ship a hull point.
  - *Act 2:* five pairs of **raiders** go for the middle of the line, one from each side, and fewer rocks. One is through it in 2.4 seconds, two in half of that, and it mends in 2.5 once they are gone. Then Bear
    **drifts**, the raiders leave, the bonus is gone, and he is lost after 11 seconds unless he is hooked again. When the ship is lost he waits where he is, and that is no cut.
  - *Act 3:* rows of ten **mines** on a chain, right across the field, every 15 seconds. Shots don't get through their plates. One that Bear touches costs his shield 2, or him 3 without it, but only the first of each row, and sets off two more to each side of it, which leaves a gap of
    300 units. One that the ship touches costs a hull point and sets off one to each side. A mine hurts machines within 54 units for 22, times the scale. Bombs, the Rail Lance and Phase Mines clear them too. Two pairs of raiders come in this act as well.
- **Crack** (`relay.hpp`, `world_relay.cpp`). Blackout has one machine to take apart, right across the top of the field. Hit points of its parts go by the wave's scale.
  - What is **under power** stops shots. They load it, and 34 damage, times the scale as well, makes a **surge**: a wall of lightning that starts after a second of warning and comes down
    at 330 a second, with a gap of 124 units that is never more than 190 from where the ship was. It costs a hull point, and the bonus. Bombs, the Rail Lance and Phase Mines only hurt what can be hurt and load nothing. The load wears off at 40% a second once the shots have stopped for half a second. A machine in front of the relay takes a shot itself. The flak of the Aegis hurts what is open twice as much, and loads no more than any other shot.
  - *Act 1:* three **circuits**, each with a fuse (22 hit points) and two guns (46), and the cables cross. A broken fuse leaves its guns cold for 10 seconds, when they don't shoot and can be destroyed. Then a spare takes over in the next of
    its three sockets. A gun shoots two orbs every 3.3 seconds.
  - *Act 2:* the **core** (110, 95 and 65 hit points in its three phases) sits in a ring of eight places with six plates, which stops the shots of both sides. In the second phase it turns the other way and two of its plates are under power, and in the third there is
    a second ring inside, of four plates out of six, that turns against it. The core shoots three orbs at the ship every 3 seconds and 18 all round every 5. Plates and core cost a ship that touches them a hull point, and so does staying inside for 2.4 seconds. Nothing of it hurts while the act is announced, nor do the plates in the first second of a phase.
  - *Act 3:* three **locks** (30 hit points) mend after 12 seconds, then 11, then 10. With all three broken at once the core is open for 8 seconds. It has 120 hit points for each of three rounds and keeps the harm between openings. After the
    first round the locks slide 62 units to each side. The shut core is under power, and shoots a fan of four every 3 seconds.
  - Then it is **dark** for 7.5 seconds. The last machines arrive, aim at each other instead of the ship, and hurt each other for 9 a shot. Nobody else comes, and the ship can't be hurt any more.
- **Escort** (`convoy.hpp`, `world_convoy.cpp`). Three freighters without guns fly in the lower part of the field in Straight Through: Bear's in front (78 hits), and one with flour and one with water behind him (52 each). Half of what is
  missing is mended before each act.
  - They **move only while the ship is within 200 units** of the middle of them, 150 in the last act, and only that time counts for the act. A dashed ring shows it, red while they wait for the ship and yellow while it is at the guns of a gate. Machines aim at whichever ship is closest to them, so standing in the way works.
    A shot costs a freighter 1, a drone or a dart that breaks up on it 2, which pays nothing, and a larger machine 2 every half second. The ship's own shots fly over them.
  - **Raiders** fly to the side of the closest one and cut 1 off it every 1.1 seconds until they are shot.
  - *Act 2:* four **toll gates**, the first after 5 seconds on the move and then one every 22. Each has four guns (28 hit points, times the wave's scale) which shoot an orb every 2.6 seconds at what is within 320 units. A curtain comes down with it, to hang 170
    units in front of the bar, and no shot of the ship's gets through it from either side, nor do bombs, the Rail Lance or Phase Mines hurt the guns from outside. A Phase Mine that is left inside still does. The flak of the Aegis hurts them twice as much. Ships and enemy shots do get through. The freighters stop in front of it until all four guns are gone.
  - *Act 3:* the others go on ahead, and the ship stays with the worse of the two behind. It sways further, and its engine cuts out for 5 seconds every 21, the first time after 13. Halfway Bear comes back and flies in front of it. If
    it is lost, the other one has to be brought in instead.
- **Quiet** (`quiet.hpp`, `world_quiet.cpp`). In Hale's Hour nothing is shot at: the ship has no guns, bombs or special here, and no power-ups come. Hale flies ahead of it, and the ship can't pass him.
  - **Any steering is the engine.** It shows as soon as the stick is touched, is as warm as it gets after 0.1 seconds, and is **cold** 0.55 seconds after it is let go. A cold ship drifts back at 58 units a second and keeps some of its way to the side. With the engine on it
    flies at 85% of its speed. `ENGINE ON` or `OFF` and a meter stand where the special does.
  - **Lights** see a ship that has its engine on, after half a second in them, and take a cold one for a wreck. That pays 150 points, once for each light. Wrecks stop light, and a ship that runs into one, or into a machine, takes 1.
    *Buoys* swing a light of 350 units over an arc. *Patrols* carry one of 290, turn round and come back, and hear an engine within 135 units, in the dark too: they stop and look there for as long as it runs, and 1.6 seconds more.
    A *wall* of light 96 units deep goes from one end of the field to the other after a warning of 1.6 seconds, and there is no way round it.
  - **Seen** is counted in each act, and the count starts again with the next. After each time there are 3.2 seconds in which nothing is noticed. At the third, Hale turns back. Below the bottom 85 units of the field the ship is falling behind,
    and loses him after 8 seconds. Hale's own engine goes out 0.8 seconds before a light gets to him, which is the warning.
  - *At 21:14* he stops. Nothing can be lost any more, and he calls the eight squadrons, 3.1 seconds each. A button goes on to the next call.
- **Boss.** The ship can't be hurt once the boss starts to break up.
- **Catch, Hold, Race, Tow, Crack, Escort and Quiet, and Both Wings, repeat the script of an act** until its objective is met, one threat harder each time
  and at most three. The counter at the top left shows the act there, not the wave.
- **Winning** clears the field, pays the XP and salvage, adds one part of `Tuned` or better to the
  hold and pulls in crates still falling, best rarity first. Parts that don't fit are counted as
  `FULL` on the result screen. The ship cannot be hurt after that, and its score stands: pickups drift
  past, and shots still in the air earn nothing. It flies by itself: it
  waggles its wings, lights its engines and leaves by the top of the screen while the stars rush by. The result
  screen follows 3.3 seconds after the win, or as soon as the fire, special, bomb, start or back button is
  pressed, once 0.8 seconds have passed. Losing keeps what the flight earned, without the bonus.
- **No traders** stop by during a mission.

**Planned**

- The rest of the 120 missions, the other kinds and a chart for each of the eight regions (from
  step 5 of the campaign in [`docs/PLAN.md`](../PLAN.md)).
- The mess at the Perch as the backdrop of the map and the scenes, filling up as the story goes on, and a painted
  panel for each region's turning point.

## Bosses

**Built** (`src/game/boss.hpp`, `src/game/boss.cpp`, `src/game/world_boss.cpp`)

- **A boss is a script.** Each kind has a name, a toughness, a pace and, for each of its three
  phases, a list of steps it repeats. A step is a move (drift, spotlights, lap, dive) with a pattern
  of fire (guns, spiral, fireworks, rage). A new boss is a new script plus the moves only it has.
- **Two so far.** The *Dreadnought* ends every fifth wave of the endless run. It is a machine, so it
  only shoots, launches drones and dives. *The Victory* is Kane's, in Victory Lap, with twice the hull
  points: 1,400 against 700 at wave 5. The endless run's grows by 60% each time round.
- **Phase 1, the guns.** Only its two wing guns can be hurt, and each is worth a sixth of the boss.
  Losing one makes it back away with its guns quiet for 2.7 seconds, still open to fire. The gun
  left fires faster and wider, and Kane lights one more spotlight.
- **Phases 2 and 3** open the whole hull. Each phase that ends, but the last, clears the screen of shots, gives 2.6
  seconds of calm and drops a pickup: a weapon until the guns reach level 3, a repair after that.
- **Spotlights** follow the ship for 1.2 seconds and stand still for 0.7. Then a volley lands in them
  that costs 2 hull points and throws ten shots outwards. With two or three, the others cut off a way
  out. The Bulwark dome stops the volley.
- **The lap.** A marked way round the edge of the field, 1.3 seconds before Kane flies it. He starts
  down the side further from the ship and throws fireworks, shells that burst into nine shots.
- **The dive.** The ship's column lights up, turns red and stands still for 0.6 seconds, and the boss
  comes straight down it. It throws a ring of shots at the bottom and climbs back.
- **Armour.** A boss takes 30 damage in full at once, and that room refills over the fight's pace (93
  seconds for the Victory's whole hull, 50 for the Dreadnought's). Only 12% of anything beyond it
  counts. A plain Rail Lance (25) gets through whole, and the maxed one (150) counts for about 44.
  A bomb, a beam or a mine that reaches both guns is shared between them.
- **Seen in 3D.** Each kind has its own model, which leans into its moves. A gun that is shot off is gone from
  the hull, and what is left of it burns.
- **Kane talks** over the radio as his first gun breaks and as phases 1 and 2 end, for 3.3 seconds
  while nothing is fired, in a panel under his ship.
- **How long it takes.** Against Kane, a simulated player with level 3 guns takes 75 to 115 seconds
  in a stock ship, 68 to 96 in one as region 1 leaves it, and 28 to 73 with everything maxed. The
  first two take two to five hits. Before, it was 14 to 36, 12 to 28 and 5 to 15 seconds, without
  one hit. No spot on the field is safe to sit in.

**Planned**

- The seven other bosses in [`STORY.md`](STORY.md), each with moves of its own on the same script.
- Settling hull points, pace and the armour's share in the balance pass, together with the weapons.

## Pilot experience and skills

**Built** (`src/game/skills.hpp`, `src/game/skills.cpp`, `src/game/world.cpp`, `src/platform/menus.cpp`)

- **Experience and levels (`1` to `30`):** kills award 5% of the enemy's score as XP and
  boss kills 10%, and finishing a run after defeating at least one boss adds a mission XP bonus
  (`250 x bosses`, plus `+250` on clean extraction via `END MISSION`). A mission pays its own
  fixed bonus instead, and only when it is won (see [Missions](#missions)). The level curve rises
  steadily (`xp_step(L) = 1800 + 1350*(L-1)`, so level 2 needs 1,800 XP and level 30 needs 600,300 in
  all). The demo pilot is level 3 after the first mission and between 7 and 11 after the fifteen there are, by class. Each
  level-up awards 1 skill point (up to 29 points at level 30).
- **Live feedback:** during a pilot run, the HUD shows `LV <N>` and an XP progress bar under the
  salvage counter, and flashes a `LEVEL UP! LV <N>` toast when crossing a threshold mid-flight.
  Pilot cards on the Pilots screen show `LV <N>` and any unspent `+<K> PTS` badge; the Hangar
  shows level, XP bar and `+<N> PTS READY` on the `SKILLS` row.
- **Class skill trees (`3` branches x `6` tiers, ranks `1` to `5`):** deeper tiers unlock once
  enough points sit in their branch (`kSkillTierReq`: `0`, `2`, `5`, `8`, `12`, `16`). Passive
  bonuses combine with fitted parts via `combined_stats` (capped at each ship stat's maximum);
  active mechanics trigger in combat.

| Class | Branch | Skills (tiers 1 to 6) |
| --- | --- | --- |
| Striker | Rail mastery | Capacitor, Quick Charge, Wide Beam, Shield Breaker, Overcharge, Twin Lance |
| Striker | Gunnery | Sharp Optics, Deadeye, High Velocity, Rapid Cycler, Shrapnel Kill, Triple Laser |
| Striker | Afterburners | Thrusters, Gyro Jets, Slipstream, Kill Surge, Impulse Tap, Apex Velocity |
| Vanguard | Bulwark | Dome Extender, Wide Dome, Counter Flak, Dome Charger, Repair Dome, Aegis Nova |
| Vanguard | Fortress | Reinforced Hull, Reactive Plate, Shield Cap, Extra Layer, Field Repair, Unbreakable |
| Vanguard | Broadside | Heavy Shells, Side Cannons, Ramming Prow, Ordnance Bay, Kinetic Charge, Full Salvo |
| Phantom | Phase | Long Blink, Phase Cap, Ghost Frame, Phase Shift, Phase Mine, Blink Refund |
| Phantom | Graze | Graze Field, Siphon Charge, Edge Rush, Razor Edge, Graze Salvage, Tempest Graze |
| Phantom | Echoes | Homing Optics, Extra Echoes, Firing Echoes, Phantom Haste, Holo Decoy, Echo Swarm |

- **Skills screen and respec:** opened from `SKILLS` in the Hangar, showing all three branches
  side by side with rank pips, tier lock requirements (`REQ N`), a bottom detail panel with the
  current and next rank's effects, and a `RESPEC ALL` bar. Resetting all spent points costs
  `100 + 75 * (level - 1)` salvage (100 at level 1, rising with level), and is asked about
  first: Confirm respecs, Back keeps the build.
- **Aim and movement are separate:** the right stick or the mouse aims, and the ship turns to face
  that way (`Player::facing`, right round in about 0.2 s). Every shot leaves the way the ship points: the
  main guns, Triple Laser, Side Cannons, Shrapnel Kill, missiles, the Rail Lance and Twin Lance beams,
  the flak the dome sends back, and the bolts of Phase Drift, Firing Echoes, Echo Swarm and Tempest
  Graze. Aegis Nova still bursts to all sides. While the player aims, seeking shots only go for
  targets within 60 degrees of the aim (`kAimedSeekCos`); without an aim the ship points up the
  screen and they take anything ahead of them. Phase Drift blinks the way the ship moves, or the
  way it points when it isn't moving.
- **How some active skills behave:** Impulse Tap answers a double tap on the keys or D-pad and
  a double flick of the analog stick. A Holo Decoy draws all aimed fire while it is up:
  fighters, wardens, tanks, diving darts, lancers and the boss. Echo Swarm launches on every
  blink and again for every decoy, when it runs out or when a new blink replaces it. Repair
  Dome's cooldown only starts when it repairs a hull point.
- **Saves (since version 4):** `xp` and non-zero `skill.<key>=<rank>` lines are stored in
  each pilot's save file and sanitized on load so edited files cannot exceed legal ranks, tier
  thresholds or total points. Files up to version 6 hold XP from an older, faster
  curve. Loading one converts it to the same level and the same share of the way to the next
  (`xp_from_old_curve`), so nobody loses a level or a skill.

**Planned**

- **Balance pass over all skills and weapons,** once the story and the enemies' capabilities are
  settled (see [`docs/PLAN.md`](../PLAN.md)). Until then the numbers above are provisional; Rail
  Lance with Twin Lance, Shield Breaker and Wide Beam is a known case to look at. Bosses already
  soften it with their armour (see Bosses).
- Skill tree for the Smuggler once the fourth class is added.
- Difficulty tiers after level 30.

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
    Pilots -- select --> Hangar["Hangar<br/>loadout, cargo, skills, paint, trail, difficulty"]
    Hangar -- back --> Pilots
    Hangar <--> Loadout
    Hangar <--> Cargo["Cargo<br/>8x3 grid, bulk dismantle"]
    Hangar <--> Skills["Skills<br/>3x6 tree, respec"]
    Hangar <--> Missions["Missions<br/>star chart, briefing, best results"]
    Missions -- a mission not beaten yet --> Briefing["Scene<br/>briefing and a reply"]
    Briefing -- said or skipped --> Flight
    Briefing -- back --> Missions
    Missions -- a beaten mission, or the one just flown --> Flight
    Missions -- bomb button: read the story again --> Reread["Scene<br/>briefing, then the debrief<br/>once it is beaten"]
    Reread -- said, skipped or back --> Missions
    Hangar -- endless run --> Flight["In flight<br/>crates, salvage, XP"]
    Loadout -- Start --> Flight
    Cargo -- Start --> Flight
    Skills -- Start --> Flight
    Skills <-- I / Tab / LB --> Cargo
    Flight -- pause --> Paused
    Flight <-- I / Tab / LB --> Cargo
    Paused -- resume or restart --> Flight
    Paused -- quit to title --> Title
    Paused <--> Options
    Paused <--> Controls
    Flight -- dock beacon --> Trader["Trader<br/>3 parts"]
    Trader -- leave --> Flight
    Trader -- HANGAR --> Docked["Loadout, docked"]
    Trader -- END MISSION after boss --> GameOver
    Docked -- back --> Trader
    Docked -- Start --> Flight
    Flight -- game over, mission lost or won again --> GameOver["Result screen<br/>salvage, XP, level-up and loot"]
    GameOver -- retry the act, restart or fly again --> Flight
    Flight -- first win of a mission --> Debrief["Scene<br/>debrief"]
    Debrief -- said or skipped --> GameOver
    GameOver -- missions, after a mission --> Missions
    GameOver -- hangar --> Hangar
    GameOver -- change pilot --> Pilots
    GameOver -- title --> Title
```

Start in the Hangar, Loadout, Cargo and Skills flies the endless run. Trader stops belong to the
endless run only, and "Loadout, docked" is the loadout screen during one. A run that ends in any
way (game over, a mission won or lost, extracting via END MISSION after a boss, a restart or quitting from the pause menu, or
closing the game) banks its salvage, experience and parts first.

The hangar and create-pilot screens show the ship as a large 3D render that turns all the way round, in
the pilot's paint and engine colour. The loadout shows it still, from above, because the lines from its
slots point at places on the ship.

**Planned**

The hangar adds a tab for the stash (step 6). Parts are still bought only at trader stops in
flight.

## Build order

Each step is a PR that is playable on its own.

1. **Pilots and saves** (done, PR 12). Pilot select and creation, one save per pilot, the
   hangar per pilot, `hangar.cfg` migration.
2. **Parts and the loadout** (done, PR 13). The part model, six slots and two modules, stats
   added up from parts, stock parts, crates and traders, and the loadout with comparisons. It
   replaced the stat levels from the hangar of PR 11.
3. **Loadout rework** (done, PR 15). Docking at trader stops, the ship view, the spares list
   with comparisons, and an icon and description for every part.
4. **Loot** (done, PR 18). Rarities and affixes, the cargo grid, the mission result screen and
   dismantling by rarity.
5. **Experience and skills** (done, PR 19). Levels, the three skill trees and respec.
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
- **Missions are places** on the map. The endless run stays as a mode of its own.
- **Spares, stash and salvage belong to each pilot.** Moving items and salvage between pilots
  comes later, as its own feature (step 8).
