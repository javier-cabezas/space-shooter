# Project plan

The living version of this plan is a shared doc in the project; this file is a snapshot.

## Overview

An original vertical space shoot 'em up in C++26 that runs natively on Windows and Linux.
One player ship against waves of enemies and a boss every fifth wave, with power-ups for
speed, weapons, healing, shields, homing missiles, smart bombs and extra lives. Every
sprite, background, effect and sound is made for this project.

## Tech stack

| Area | Choice |
| --- | --- |
| Language | C++26 (`-std=c++2c`, `/std:c++latest`), features gated by what GCC, Clang and MSVC all accept in CI |
| Compilers | GCC 15+, Clang 20+ (Linux); MSVC from Visual Studio 2026 and clang-cl (Windows) |
| Platform layer | SDL3, pinned 3.4.x release via CMake FetchContent, until the game has [moved to Godot](#moving-to-godot) |
| Rendering | SDL_Renderer, until the game has [moved to Godot](#moving-to-godot) |
| Build | CMake presets + Ninja (`cmake --preset linux-release` / `windows-release`) |
| Quality | clang-format, clang-tidy, sanitizers on Linux, Catch2 tests for gameplay logic |
| CI / releases | GitHub Actions matrix (ubuntu-24.04, windows-2025); tagged builds ship a Linux AppImage and a Windows zip |

## Phase 0: art direction (done)

Three directions are drawn with the same cast (three player hulls, drone, fighter, dart,
heavy, boss, eight power-up icons) plus an in-game scene with HUD:

- **A. Neon vector:** glowing line art on near-black space.
- **B. Painted hard-surface:** shaded metal hulls, painted nebulae and planets.
- **C. Retro pixel:** 16-bit style pixel art, limited palette, dithering.

Rounds repeat until the art lock:

- [x] Direction chosen (or a written mix)
- [x] Player hulls chosen
- [x] Palette, outline weight, light direction and sprite sizes in `docs/art/STYLE.md`
- [x] SVG sources for the locked cast under `assets/src/`

Round 2 (locked): the painted direction, pushed towards realism, with three selectable hulls
that each have a special weapon (see [design/SHIPS.md](design/SHIPS.md)), a ship-select screen,
detailed planets and an animated background (parallax stars, comets, supernovae, asteroids).

Pipeline: SVG sources in the repo, rasterised into a texture atlas at build time by a small
C++ tool using resvg (it renders the SVG filters the realistic look relies on). Planets and
nebulae are baked once to large textures; animated background elements are separate sprites.

## Phases 1 to 6

Phases 0 to 4 are merged (PR 1 covered phases 0 and 1; PRs 2 to 4 covered phases 2 to 4). Phase 5 is in
progress: menus, gamepad polish, sound effects and music are done, then high scores.

1. **Foundation:** CMake presets, SDL3, CI matrix, fixed-timestep loop, SVG-to-atlas tool, empty window on both OSes.
2. **Core gameplay:** movement, firing, four enemy types, collisions, explosions, score, parallax background with comets, supernovae and asteroids.
3. **Hulls and power-ups:** ship-select screen, three hulls with special weapons and a charge meter, thrust (3 levels), weapon spread (5 levels), repair, shield, rapid fire, homing missiles, smart bombs, 1UP.
4. **Waves and bosses:** data-driven waves, difficulty curve, boss every fifth wave with three attack phases.
5. **Audio and UI:** synthesised effects and music, menus, high scores, gamepad polish (basic gamepad support is already in).
   - [x] Menus: title, pause, game over, options (fullscreen, rumble, saved between sessions) and controls.
   - [x] Gamepad polish: Start pauses, B goes back, menu navigation, rumble, prompts for the pad in use
     (Xbox, PlayStation, Nintendo), any pad takes over on a press, pause on unplug or focus loss, round stick
     dead zone.
   - [x] Synthesised sound effects, with a volume in the options ([style](audio/STYLE.md)).
   - [x] Synthesised music that follows the hangar, the flight and the boss, with a volume of its own
     ([style](audio/STYLE.md#music)).
   - [ ] High scores.
6. **Polish and release:** balancing, performance, packaging, tagged v1.0.

Each phase ends with a downloadable Windows and Linux build and a review.

## Urgent

Asked for by Javier on 2026-12-22, after playing the first missions. The first four come before everything
else on this page except the six rewritten missions already under way in campaign step 5. The order
below is a proposal: the two pacing fixes are small, and aiming decides which angles the 3D ships have
to be drawn from. The numbers marked as targets are first guesses to play and adjust.

The measurements come from the demo pilot, kept alive in stock ships: ten waves of the endless run and
each of the six missions, per class. The old ones are from the build of PR 23.

- [x] **1. Fewer power-ups, with the old rate as "Super easy"** (PR 25). A power-up used to drop every 5 to 8
  seconds. Each pilot now has a difficulty, changed in the hangar. **Super easy** kept that rate.
  **Normal**, the default, gave one every 13 to 20 seconds in the endless run and 13 to 31 in missions. The figures since step 5
  and the new bosses are in [RPG.md](design/RPG.md).
  - [x] Normal cuts the random drops to a fifth, gives two power-ups for a boss instead of three, and
    keeps the mid-wave one, which is a weapon power-up until the guns reach level 3.
  - [x] Missions without mid-wave drops (only the Race so far) get a pickup with every other wave.
  - [x] Every mission can still be won on Normal in every class. The closest is Home Field in a stock
    Vanguard: the demo pilot, which doesn't protect the station, wins 11 of 20 flights, against 19 of
    20 on Super easy.
  - [x] Check that again once aiming changes: flown by a demo pilot that aims freely, every mission is
    still won in every class on Normal. 20 of 20 flights, except the Vanguard's Home Field at 11 of 20,
    the same as without aiming.
  - Part crates, salvage and experience are the same in both modes. These modes are separate from
    the difficulty tiers planned after level 30.
- [x] **2. Slower levels at the start** (PR 25). A new pilot used to reach level 7 in the first mission and
  level 13 or 14 after the six built so far. Those are now level 3 and level 6.
  - [x] Steps of 1,800 + 1,350 x (level - 1) XP, with level 30 at 600,300 XP. That should be about
    level 9 at the end of region 1, then three levels in each later region.
  - [x] Existing pilots keep their level and skills: version 7 of the pilot file converts their XP.
  - Step 5 makes missions longer, so it checks the curve again, and the balance pass settles it.
- [x] **3. Aim and move separately** (PR 27). The ship moved in every direction but its main guns only
  fired up the screen. Now the player steers the ship and points its guns independently.
  - [x] Gamepad: left stick moves, right stick aims; let go of it and the ship points up again.
    Keyboard and mouse: WASD moves, the mouse aims, left click fires and right click uses the special.
    Keyboard alone still works and fires straight ahead.
  - [x] An aim marker on screen, and the ship turns to face where it aims.
  - [x] Every shot follows the aim: each class's main guns, the Rail Lance beam, homing shots and
    missiles, and the flak the Bulwark dome sends back. The dome itself covers all sides already, and
    Phase Drift keeps following the movement.
  - [x] Enemies and bosses are checked against a player who can shoot in any direction. Flights take as
    long as before with a few less hits taken, and a ship that sits at the top or in a corner is
    soon lost, so no enemy needed a change yet.
  - [x] Some enemies attack from the sides and from behind, now that the player can answer (step 5 below).
  - Turning the whole flight, with a map of the area, stays a later item in the roadmap notes.
- [ ] **4. 3D-rendered ships, in flight and in the hangar.** The ships get the same 3D treatment as
  the squadron's new portraits (in progress, campaign step 5), in place of today's flat drawings. This
  takes in the earlier roadmap note about more 3D hull movement.
  - [x] Try one ship first, the Lance, in flight and in the hangar. Javier approved the look for every
    ship, boss and station.
  - [x] Method: each ship is modelled in 3D and rendered ahead of time from many angles, so it banks and
    turns with real depth while the light stays where it is. The game keeps its renderer and works on any
    PC. 32 headings and 5 angles of bank are enough: the few degrees between two headings are made up by
    turning the picture. A paint is loaded the first time it is shown: about 13 MB of texture for flying and
    26 to 32 MB for the hangar, which is freed when a flight starts.
  - [x] The hangar and the create-pilot screen show a large ship that turns all the way round, in the pilot's
    paint and engine colour. The loadout shows it still, because its slot markers point at fixed places on
    the ship.
  - [x] All three player ships in every paint scheme, The Perch, and the rings of Fill Her Up as fuel hoops
    with a gauge of lamps and arms that turn (PR 30).
  - [x] The enemies, each variant with a shape of its own, the Dreadnought and Kane's Victory, whose guns come
    off. They are loaded at start-up, about 77 MB of texture together (PR 31).
  - [ ] Decide how the planned visual tiers for parts can work: six slots with three looks each are too
    many to render in every combination.
  - The Smuggler comes after the [move to Godot](#moving-to-godot), which draws its model in real time.

- [x] **5. Tougher and more varied enemies** (PR 29). Asked for later the same day. Javier found the game
  easy, the waves monotone and small, and the ships repetitive.
  - [x] About twice as many enemies: larger formations, five new ones, shorter gaps, and more formations in
    almost every mission wave. Two formations can enter side by side from wave 3. The wave budget is
    28 + 11 per wave, capped at 180.
  - [x] Ten variants with their own behaviour, and gold elites that lead some formations
    ([STORY.md](design/STORY.md#enemies)).
  - [x] A life bar over every enemy but the mines.
  - [x] Each kill pays half the experience, salvage and drops it did, so a mission pays about the same.
  - [x] Checked with demo pilots on Normal, 20 flights a mission. The one that aims freely still wins them
    all, except about half in the Vanguard's Home Field, as before, but the Striker and the Vanguard lose
    several times as much hull. The Phantom is still nearly untouched, because its shots seek: that is for the balance
    pass. A Striker that only fires straight up wins 8 of 20 in Fill Her Up and in Late for Dinner.
    Victory Lap, flown again with Kane's new fight, is still won 20 times of 20 in every class, for 6 to 10
    hull points.
  - [x] Art of their own for the variants, with the 3D models of step 4.

## Short term

Asked for by Javier on 2026-12-22, after the 3D ships, and started the same evening.

- [x] **1. The ship spins all the way round in the hangar, more smoothly.** Built (PR 35): a full turn takes 14
  seconds. It is 72 pictures, five degrees apart, and the game turns the two nearest to the exact heading,
  each point as high as it stands on the ship, so the ship moves evenly on every frame. That is 26 to 32 MB
  of texture for the one ship on show. The new-pilot screen shows the same turning ship.
- [x] **2. New effects for guns, beams, blasters, missiles and explosions** (PR 34). Each kind of shot has a look
  of its own that goes with the 3D ships: muzzle flashes, trails, hits, and explosions with simulated fire
  and smoke and 3D debris in the size of what blew up. The player's shots are long and light, the enemies'
  round with a dark rim and drawn over everything else, so nothing hides one. See "Shots and explosions" in
  the [style guide](art/STYLE.md).
- [x] **3. The ship flies off when a mission is completed.** Built (PR 35): for 3.3 seconds the ship flies by itself.
  It waggles its wings, lights its engines and leaves by the top of the screen while the stars rush by. A
  button skips it.
- [x] **4. 3D renders for the background.** Built (PR 35): the planets, asteroids, comet and supernova have the look of
  the ships, and the asteroids and planets turn in 3D. They stay darker and calmer than what can hit the ship.

## Roadmap notes

Ideas from play-testing Phase 4. Each one gets a short design pass before it is built; the
design pass for all five, with the order they are built in, is the "Space Shooter roadmap:
design pass" doc.

- [x] **Longer waves.** The budget rose to 22 + 8 per wave (capped at 130; more since, see the
  [urgent items](#urgent)), each wave comes in two halves with a breather, a guaranteed pickup and a signature formation between them, and
  from wave 4 (now 3) two formations can enter side by side. A test flies the demo pilot through waves
  1 to 9 and keeps each wave inside its length band.
- [x] **More enemy types.** Four new enemies in the locked painted style
  (`tools/art/gen_enemies.py`), each with its own formation in the wave table: the splitter
  (breaks into two darts, from wave 4), the sower (crosses sideways laying mines, from wave 6),
  the warden (a shield arc that screens two fighters, from wave 8) and the lancer (an aiming
  line, then a beam down the column, from wave 11). The demo pilot steps out of lancer beams.
- [x] **A larger window with more playable area.** The field grew from 480 x 720 to 600 x 900
  game units (`src/game/field.hpp`), so the window shows more of the arena instead of the same
  view scaled up. The HUD and menus keep their 480 x 720 layout on a UI card scaled to fit, the
  background layers are drawn at the field size, and the window opens sized to the display.
- [ ] **RPG progression.** Pilots are characters built on a hull frame (a class), upgraded
  through ship parts, carried artifacts and pilot skills, in the spirit of Diablo's classes and
  loot. The design, what is built and what is planned, is
  [`docs/design/RPG.md`](design/RPG.md), kept in step with the code.
  - [x] Hangar: buy or refund Speed, Armour, Firepower and Special levels up to each frame's
    caps (`src/game/hangar.hpp`), and pick a paint scheme and engine colour. Salvage from kills
    and bosses is banked at the end of a run. Runs start at wave 1 until the story sets where
    they begin.
  - [x] Pilots and saves (`src/game/pilot.hpp`): up to six pilots, each with a class (Striker,
    Vanguard, Phantom), a name, a look, upgrades and salvage of their own, one save file each.
    The pilots screen creates, opens and deletes them; an old `hangar.cfg` becomes pilots.
  - [x] Ship parts and the loadout screen (`src/game/parts.hpp`): six part slots and two module
    bays replace the stat levels, whose cost is refunded as salvage. Parts come only from
    combat (crates dropped by kills and bosses, pulled in by a tractor module) and from traders
    who stop by after bosses and sometimes after other waves. Found and bought parts become the
    pilot's spares (up to 20), fitted or scrapped on the loadout screen.
  - [x] Loadout rework, from playing the parts build:
    - [x] Dock at the hangar mid-run: at the same stops as traders (after a boss, and now and
      then after a wave), the pilot can also open the hangar and refit with their spares and
      the parts found in the run's hold or bought so far, then fly on with the run, instead of
      having to quit and start over.
    - [x] A ship view to pick slots: the ship drawn with each part slot marked on it (core,
      wings, engine, plating, reactor, shield emitter, the two module bays) and the part fitted
      in each, chosen on the ship rather than from a list of slot names.
    - [x] Spares easier to browse and compare: smaller fonts across the loadout so each slot's
      spares show as a list at once, with every stat of the selected spare side by side with
      the fitted part's, and the ship's totals with each.
    - [x] A picture and a description for every part: an icon in the locked art style and a
      short description of what it does, shown on the loadout and the trader, with the icon
      and name in a notice when a crate is collected.
  - [x] Loot: rarities (`Scrap`, `Standard`, `Tuned`, `Prototype`) and prefix/suffix affixes
    (including crit chance/damage, graze radius, dodge, armour mitigation and item find),
    item levels (1–30), an 8 x 3 cargo grid (24 cells) with bulk dismantling by rarity,
    guaranteed Prototype boss drops, boss mission extraction and the mission result screen.
  - [x] Pilot experience, levels and a skill tree per class: levels 1–30 from kill XP (5% of
    enemy score) and boss/extraction bonuses, 1 skill point per level, three 3 x 6 class skill
    trees (ranks 1–5) with passive stats and active combat mechanics, salvage-funded respec,
    HUD XP bar and level-up toast, and v4 pilot saves (`src/game/skills.hpp`).
  - [ ] Relics, fleet sets, artifacts, the stash and the trader.
  - [ ] Art: crate sprites per rarity, and visual tiers per part slot on each ship.
  - [ ] A fourth class, the Smuggler: a new hull frame and a cloak special.
  - [ ] Moving items and salvage between pilots.
  - [ ] Difficulty tiers after level 30.
- **A story and a campaign map.** The story is *The Ninth*: a small squadron takes eight lanes back from
  eight famous aces, each with a grudge against its commander. It replaced *Collateral* after
  Javier played the first missions (2026-12-22). It is written up in
  [`docs/design/STORY.md`](design/STORY.md) and built in the steps under "Campaign" below.
- [ ] **Balance pass over all skills and weapons.** Comes after the story and the enemies'
  capabilities are defined, so everything is tuned against the real fights. Skill, weapon and
  part numbers stay as built until then, apart from what the [urgent items](#urgent) change. Known
  case to look at: a maxed Rail Lance build hits a boss with all three beams, for 150 damage a shot
  instead of 25. Bosses now have armour that counts it as about 44.
- [ ] **Harder final bosses.** Javier found Kane very easy (2026-12-22). A stock Lance beat him in 14 seconds.
  - [x] A boss fight built from scripted moves (PR 28), so each later boss is a new script, and Kane and the
    endless run's Dreadnought on it: guns to shoot off, spotlight volleys, a lap, a dive and armour.
    The rules are in [`docs/design/RPG.md`](design/RPG.md#bosses).
  - [ ] Javier plays it and says whether it is hard enough.
- [ ] **Missions on planets.** Asked for by Javier on 2027-01-02. A flight low over the ground of a planet, where all flights so
  far are in space. Built in Godot, after [the switch](#moving-to-godot). To settle in its design pass:
  - What the ground does in a fight, and not only how it looks: guns, hangars and convoys down there to shoot at, and hills,
    canyons or storms to get round.
  - How a target on the ground is told from a ship on the field from above. The two levels of the
    [dive](design/DEPTH.md#the-dive) are the place to start.
  - What changes with air around the ship: smoke and fire that rise, clouds, weather, sound, and daylight or night.
  - What each of the five planets is like from close up, and which missions of regions 2 to 8 go down to one.
  - What the ground costs to draw, as the 120 frames a second still hold.
- [ ] **Missions against very large ships.** Asked for by Javier on 2027-01-02. A ship so large that it is the background: its hull
  passes below for the whole mission, and its guns, turrets and other parts are shot off one by one, while the smaller
  ships attack as usual. Built in Godot, after [the switch](#moving-to-godot). To settle in its design pass:
  - The way along it: from the engines to the bridge, with the kinds of parts that change on the way, such as
    turrets, missile racks, shield generators and hangars that send out fighters until they are shot.
  - What each loss changes, so that the order matters: a generator opens the turrets around it, a hangar ends its fighters.
  - How its parts stand out from the hull, and the hull from the shots. The bosses' marks for guns are the place to start.
  - How it ends: it breaks up under the player, or the last stretch goes [inside it](design/DEPTH.md#the-ideas).
  - Which missions and whose ship it is. Each ace of regions 2 to 8 has a [flagship](design/STORY.md), which is the first
    place to look.
- **Turning, not only scrolling up.** Let the ship turn left and right so the flight is no
  longer only vertical, with a map of the area. Aiming and moving separately comes first, as an
  [urgent item](#urgent).

## Moving to Godot

Javier liked the trial of 2027-01-01, so the game moves from SDL to Godot for its 3D. The trial is one mission,
Tryouts, in Godot 4.8, with its ships in real-time 3D and a camera that can go behind the ship. It is in
[`godot/`](../godot/README.md), whose README says how it is built and run.

What it showed:

- The rules and the sound can stay as they are: `src/game`, `src/audio` and `src/assets`, about 19,000 lines, are compiled
  unchanged into a Godot extension. Pilots and saves are in there too, but the trial doesn't use them yet. What is redone is
  `src/platform`, about 7,500 lines of drawing, menus and input.
- The Blender models can be used as they are, with their materials baked into textures.
- From above it looks much like today's game. The gain is in the camera: behind the ship, close up, and in wide windows.
- It costs more. On Javier's PC (built-in graphics), in a 979 x 1469 window with vsync on, it used 80% of the graphics
  chip, against 14%, and 1.5 GB of memory, against 445 MB, though not in the same scene. In full screen (2880 x 1800 at
  120 Hz) it ran at 97 frames a second from above and 82 from behind, and at 136 and 120 with the 3D drawn at 68% of the
  size. The trial has been made lighter since, which is still to be measured.

Javier chose on 2027-01-01 to do this now and to pause the missions until it is completed, so that none is drawn twice. The
five of region 1 whose rules are finished but not in `main` (The Ninth Seat, Bring It Back, Blackout, Straight Through
and Hale's Hour) get their Godot side after it. The study in step 2 goes on beside the other steps and holds none of them
up. Until the last step the SDL game stays the one that is released, and both run the same rules.

- [x] **1. Groundwork** (#53). The trial's `godot/` in `main`, with the Windows and Linux builds and its tests in CI.
- [ ] **2. What 3D makes possible.** Asked for by Javier on 2027-01-01: investigate new game dynamics that the 3D can carry,
  before the missions of the later regions are settled. It ends in a short design pass with what to build,
  what to leave, and which missions each would suit. The best two or three are tried in Tryouts first, for Javier to play. Places to start:
  - Height: flying over and under things, enemies and shots on more than one level, and dives.
  - The camera as part of a fight: behind the ship for a chase, a trench or a tunnel, from above for a crowd.
  - Turning the whole flight, with a map of the area (see [Roadmap notes](#roadmap-notes)).
  - Large things to fly around and through: a boss with sides and an underside, a station's inside, a wreck that breaks up.
  - Moves that need depth: a roll that dodges, a loop onto the tail of whoever is behind.

  Each has to be readable from the usual camera, work with a mouse and a gamepad, and run in the same rules that both
  versions share for as long as there are two.

  The study is [`docs/design/DEPTH.md`](design/DEPTH.md). It proposes a dive under the field with enemies that come from
  there, a camera that goes behind the ship by itself, bosses with an underside, and lanes that go inside things. It leaves free
  height, rolls and loops, and puts turning the whole flight off. The first two can be played in Tryouts with `--dives` (#55).
  Left: Javier flies them and says which stay.
- [x] **3. Every flight** (#54). The three ships with their specials and paints, and every enemy, boss, station and effect, in the
  endless run and the ten missions of region 1 that are in `main`. With the same seed the autopilot flies the same flight in
  both versions, shot for shot. Still open: Javier chooses which camera is the usual one, and where the camera moves by itself.
- [x] **4. Everything around the flights** (#54). The hangar, loadout, cargo, traders, skills, map, briefings, results and options are
  drawn by the SDL version's own code on Godot's canvas, so they are the same in both, with the ship on the turntable in 3D.
  Pilots, settings and the log of attempts are the same files, and the gamepads work as they do today.
- [ ] **5. Speed.** 120 frames a second in full screen on Javier's PC from both cameras, with a setting for weaker ones.
  The setting is in the options (#55): it draws the picture smaller, and with less smoothing. Left: measuring and tuning it on
  that PC.
- [x] **6. A better sky and better explosions** (#56). Asked for by Javier on 2027-01-01. They are made
  for the Godot version only, and have to keep to the speed of step 5.
  - [x] **Stars.** They look poor now: two flat pictures of stars that slide past below the field, with the same few stars over
    and over. Make them look better, and put them where they belong in 3D: at many distances, so that the near ones move past
    the far ones, and right from both cameras, also when the view tilts, turns or swoops.
  - [x] **Comets.** Better ones in the background. Now each is one flat picture. They need a nucleus, a coma and tails with depth
    that hold up from behind the ship as well.
  - [x] **Explosions.** No smoke, which looks out of place in space. Instead a flash, hot gas that spreads and thins out evenly,
    sparks and glowing debris that fly on without slowing down. The smoke of damaged ships, lost guns and missiles is looked at in the same go.
  - [x] **After Javier played it** (2027-01-02). The planets hardly move when the ship flies from side to side. Comets leave a
    long trail that spreads behind them. Explosions are fireballs, where they looked like fireworks. Explosions, shots and a star
    in the sky light the hulls. Shots are bolts, as from a blaster, where they looked like balls.
- [ ] **7. The switch.** Once every mission has been flown in both, the Godot build is the one that is released. `src/platform`,
  SDL and the pictures that only they use go.

Real-time 3D also changes two open items on this page: parts can be fitted to a ship's model, so their looks don't have
to be rendered in every combination ([urgent item 4](#urgent)), and turning the whole flight needs no new pictures.

## Campaign

Eight regions of 15 missions on a 2D map, about 60 hours to see everything. A beaten mission can
be flown again at any time. The story, cast and mission list are in
[`docs/design/STORY.md`](design/STORY.md). Each step is one or a few pull requests, playable on
its own, and the next starts only after Javier has played it.

- [x] **1. Story lock** (PR 20, rewritten as *The Ninth* in step 5). The story, cast, regions, mission
  list and endings on paper.
- [x] **2. Missions** (PR 21). A mission has a kind, scripted waves, an objective and an end. The endless
  run stays as its own mode. Six region 1 missions, one of each kind built so far: Waves, Defend,
  Catch, Hold, Race and Boss.
- [x] **3. The map** (PR 22). A star chart of region 1 with the six missions so far, unlocking along its
  routes, replay at any time, and wins, best score and fastest time saved per pilot.
- [x] **4. Telling the story** (PR 23). Briefings and debriefs with painted portraits, reply choices, radio
  lines in flight and the Statement, for the six missions so far. The font gains a comma and an
  apostrophe.
- [ ] **5. Region 1, complete.** Paused until the [move to Godot](#moving-to-godot) is completed. All 15 missions, the
  boss's among them. How long each attempt takes, lost ones included, is recorded on the player's own PC only, to check the length. **Checkpoint:** is it fun, and is 60 hours realistic?
  - [x] Attempt times (PR 26), kept in `attempts.csv` next to the settings.
  - [x] The new story (PR 26), *The Ninth*, in the six missions so far: Tryouts, Home Field, Special
    Delivery, Fill Her Up, Late for Dinner and Victory Lap, with the pilot's rank on the Board,
    notices that answer how a win was flown, and the old names and faces gone.
  - [x] The six missions so far, rebuilt (PRs 36 to 38 and 40). Javier chose on 2026-12-27 to do this before the nine that are missing.
    Each gets acts to try again from, a bonus, something that only it has, a backdrop of its own and shorter
    pauses, and lasts 6 to 8 minutes. That makes the region about an hour and a half shorter than planned.
    - [x] Home Field (PR 36): Wren's four guns, the raiders that go for them and three breakers.
    - [x] Fill Her Up and Special Delivery (PR 37): thieves with hoses and a ring on tow, and drivers to look after, red
      parcels that can be shot and the big order on a hauler.
    - [x] Late for Dinner (PR 38): a race down a lane with gates, Kane's walls and doors that close, against Tanaka.
    - [x] Tryouts and Victory Lap (PR 40): the squadron flies beside you, and Wren, Bear and Tanaka each set a test. Then Kane's
      show, with lights to shoot out before the fight.
  - [ ] Five missions on the kinds already built, one pull request each.
    - [x] Crossfire (PR 44), in place of Fan Club, whose story Javier found silly: a depot from the war to burn down with its own ammunition,
      guns that charge, armour patches that stop shots, and two sentries without a signal, which shoot at each other.
    - [x] Roll Call (PR 46), in place of The Empty Table: flight recorders to catch in place of plates, for the same reason.
    - [x] Both Wings (PR 48): Wren welds the wings onto a fifth ship while the machines shoot at whoever is closer to them.
    - [x] Keeping Count (PR 49): three heats against Tanaka, on the screen beside you, for the beacons along Kane's lane. Javier chose on 2026-12-30 that
      she flies against you there, and not only as a number.
    - [ ] The Ninth Seat.
  - [ ] Four missions of new kinds: Bring It Back (Tow), Name in Lights (Crack), Sunday Lunch (Escort)
    and Hale's Hour (Quiet).
  - [x] The story missions of a region open in order (PR 26), and its boss after all five and any three
    others, in place of 10 in 14. Until the region is complete, the same share of what there is.
- [ ] **6. Regions 2 and 3.** New bosses, the scavenger, the jammer and the first tunings, with relics and fleet sets.
  The first mission on a planet and the first against a very large ship come here (see [Roadmap notes](#roadmap-notes)).
- [ ] **7. Regions 4 and 5.** The shepherd, the mender and the night at Lantern.
- [ ] **8. Class missions and the Smuggler.** Five missions per class with its companion.
- [ ] **9. Regions 6 to 8.** The last act and the endings.
- [ ] **10. Balance pass** over weapons, skills, parts and levels (see Roadmap notes), then a full
  playthrough to check the length.

### Where sixty hours come from

A target to test against real play, not a promise. It counts one pilot's map of 120 missions.

| Activity | Count | Minutes per flight | Flights each | Hours |
| --- | --- | --- | --- | --- |
| Story missions | 40 | 12 | 1.5 | 12.0 |
| Bosses | 8 | 15 | 3 | 6.0 |
| Character missions | 40 | 10 | 1.4 | 9.3 |
| Contracts | 24 | 10 | 1.5 | 6.0 |
| Hidden missions | 8 | 12 | 2 | 3.2 |
| Replays | 60 | 10 | 1 | 10.0 |
| Hangar, skills and traders | 252 stops | 2.5 | | 10.5 |
| Briefings and the map | 120 | 1.5 | | 3.0 |
| **Total** | | | | **60** |

If region 1 takes much less than seven hours to clear, the other seven change before they are
built. Levelling up is never required to continue the story.

Timing the demo pilot (kept alive, stock ships, 40 waves, two seeds per class) on the build of
PR 19 showed what the campaign has to fix:

- **Levels run out too soon.** At its measured rate, level 30 comes after roughly 70 minutes in a
  Phantom or Striker and under 3 hours in a Vanguard. The first [urgent items](#urgent)
  stretched the curve since, and step 10 settles it.
- **Difficulty goes flat.** The wave budget stops growing at wave 15 and enemy hit points at wave
  26, so later regions rely on new enemies and tunings.
- **Runs are short.** Ten waves with two bosses take 4 to 7 minutes, so a 12 minute mission needs
  objectives, not only more waves. The six missions of step 2 also take the demo pilot only 2 to 5
  minutes each, well under the table above. Step 5 has to lengthen them or change the table.
