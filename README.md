# Space Shooter

An original vertical space shoot 'em up written in C++26 for Windows and Linux.
All artwork, music and sound are made for this project; the 3D portraits start from the public-domain
(CC0) MakeHuman head and skins, and the 3D ships are modelled in code (`tools/art/models/`).

**Status: Phase 5, menus, gamepad polish, sound effects and music done; high scores next.** The art
is locked ([style guide](docs/art/STYLE.md)), and so is the direction of the sound and the music ([style guide](docs/audio/STYLE.md)).

The game opens on a title menu (start, options, controls, quit). Start goes to your pilots:
up to six characters, each kept in a save slot of their own. A new pilot gets a class, a name
(typed on an on-screen keyboard, or the callsign offered), a paint scheme and an engine colour.
Each class flies its own hull frame, with its own primary weapon and special:
- Striker (Lance frame): Rail Lance, hold then release for a piercing beam
- Vanguard (Aegis frame): Bulwark, a dome that reflects shots
- Phantom (Wisp frame): Phase Drift, a blink dash, and grazing shots charges it

A pilot can be deleted from the pilots screen (bomb button, then confirm). Picking a pilot
opens their hangar, where you fit out the ship and choose between a mission and the endless run:

- Loadout: the ship is built from six parts (weapon core, wings, engine, plating, reactor and
  shield emitter) and two module bays. A new pilot flies stock parts. Every other part comes
  from a run. The loadout draws the ship with a marker on each slot showing the part fitted
  there, its rarity colour, item level and how many cargo parts fit it; move between the
  markers with the stick or arrows. Confirm opens the slot's matching parts as a list with
  side-by-side stat comparisons against the fitted part and the ship's totals. Confirm fits it
  and the bomb button dismantles it.
- Cargo hold: an 8 x 3 cargo grid (24 cells) showing every spare part with its icon, rarity
  border and item level. Install or dismantle parts directly from the grid, or use the
  bulk-dismantle bar to dismantle all Scrap, Standard or Tuned parts at once.
- Skills: kills grant experience (5% of enemy score) alongside mission bonuses for defeating
  bosses and extracting, raising pilots from level 1 to 30 with 1 skill point per level-up.
  Each class has a 3-branch x 6-tier skill tree (ranks 1–5) mixing passive stat bonuses with
  active combat abilities (such as Twin Lance, Shrapnel Kill, Aegis Nova, Side Cannons, Phase
  Mine and Holo Decoy). Spent points can be reset in the hangar, after a
  confirmation, for salvage scaling with level.
- Paint (Factory, Graphite, Sand or Ivory) and engine trail colour (amber, blue, green or
  violet).

Missions have a script, an objective and an end. They are picked on a star chart: beating one opens
the next along its routes, and a beaten mission can be flown again at any time. Each pilot's wins,
best scores and fastest times are saved. You are the rookie of the Ninth Squadron, which has eight
famous aces to beat, and your squadron talks you through each mission before, during and after it.
Each new mission you beat moves you up the Board, which ranks all pilots, and every one you finish puts
a little more on your bounty. The
fifteen are from the first region of the story:

- Tryouts: pass Wren's, Bear's and Tanaka's tests with the squadron beside you, then beat the raiders and their captain
- Home Field: keep the Perch, your station, standing behind you
- Special Delivery: guard the drivers, catch the parcels they throw, shoot the red ones and see the hauler across
- Fill Her Up: fill the fuel rings by staying inside them, and stop the thieves who drain them
- Late for Dinner: race down the lane. Fly high to go faster, take the gates for more time, shoot through Kane's posters
  and be through the doors before they shut
- Crossfire: burn down a depot from the war with its own ammunition, which fires twice as fast on both sides. Keep shooting things down to
  charge your guns, and let the depot's two sentries shoot each other
- Roll Call: catch the flight recorders of nine squadrons that Kane throws out as scrap. Get to a bundle before its strap gives, and shoot
  the red mines among them
- Both Wings: draw the fire away from Wren while she welds the wings onto a fifth ship, bring her the parts that drift off, and shoot the
  raiders off her line
- Keeping Count: race Tanaka down Kane's lane for his beacons. Each one counts for whoever puts it out and holds the alarm back, fly right behind
  her to go faster, catch the messengers, and shoot the lamps of the mast while their shutters are open
- The Ninth Seat: not on the map at first. Follow a ship without a name through a dark scrapyard, not too close and not too far, and keep your lamp and
  your guns away from the machines that sleep there
- Bring It Back: tow Bear's dead ship home on a line. Swing him, and the shield round him breaks what it hits. Shoot the raiders who cut the
  line, and drop down so that he opens a gap in Kane's mines
- Blackout: take Kane's relay apart, a machine from the war as wide as the lane. Break a fuse and the guns on its cable go cold, shoot the core through
  the gaps in its rings, and open three locks before the first one mends. Shoot for long at what is still live and it sends a surge back
- Straight Through: see three freighters with food through Kane's closed lane. They only move while you are close, and they have no guns. Get the
  raiders off their sides, fly through the curtain of each toll gate to shoot its guns, and stay with the one that is damaged
- Hale's Hour: follow your commander through a field that machines from the war still search. They see an engine, and take a cold ship for a wreck, so let
  go of the stick when a light comes. Get too close to a patrol and it hears you. Three times seen, and he turns back
- Victory Lap: shoot out the lights of Viktor Kane's show and beat him, the first ace, once the five missions before him and three of the other nine are beaten

Winning pays experience and a part of Tuned rarity or better. Most missions also pay salvage;
Special Delivery pays for each parcel caught instead. The rest of this section
describes the endless run, which goes on until you are shot down or extract after a boss.

Parts are never sold in the hangar. In flight, downed enemies sometimes drop a part crate
glowing in its rarity colour (grey Scrap, white Standard, blue Tuned, yellow Prototype), and
every boss drops two crates with at least one Prototype. Item level (1 to 30) rises with wave
depth and determines base strength and affix tiers; Tuned parts roll 1–2 prefix/suffix affixes
and Prototypes roll 3–5 affixes with a random two-word name. Flying through a crate puts its
part in the run's hold (up to 24 cells minus occupied cargo). A trader stops by after every
boss and, now and then, after other waves: the run waits while you look at three parts, paid
for with this run's salvage first and then the pilot's banked salvage. After a boss, the trader
also offers `END MISSION` to extract cleanly to the mission result screen (which shows score,
waves, bosses beaten, salvage and XP banked, level-ups, rarity counts and the top parts kept),
or `LEAVE` to keep pushing deeper waves. At any trader stop you can also dock (`HANGAR`) to
refit mid-run. Dismantling pays more for higher rarities (20% Scrap, 25% Standard, 35% Tuned,
50% Prototype).

Every kill and every boss pays salvage and experience, both banked to the pilot when the run
ends. Each
pilot is saved in `pilots/slot1.cfg` to `slot6.cfg` in the per-user settings folder, next to
`settings.cfg`. A file there that can't be read, isn't a pilot, or comes from a newer version of
the game is shown as unreadable and never overwritten. The first time the game starts with no
`pilots` folder, a `hangar.cfg` from before pilots is turned into a pilot for each hull it
upgraded or repainted. The new files are written to `pilots.tmp` and only renamed to `pilots`
once all of them are written, so an interrupted start changes nothing and is tried again
(`hangar.cfg` is then renamed `hangar.cfg.old`). How long each mission attempt took, and how it
ended, is added to `attempts.csv` in the same folder. It is there to check the campaign's length,
stays on your computer and can be deleted at any time. Demo and test runs never read or write any of
these. A pilot saved before parts existed keeps its look and gets back in salvage what its
old Speed, Armour, Firepower and Special levels cost.

Damage you deal fills the special meter. Fight eight enemy types and collect eight
power-ups: weapon spread, thrust, repair, shield, rapid fire, homing missiles, smart bombs
and 1UP. Each one is an animated plasma core in spinning gimbal rings
([docs/art/STYLE.md](docs/art/STYLE.md#power-ups)). `DIFFICULTY` in the hangar sets how often they
drop for that pilot: `NORMAL`, or `SUPER EASY` with about twice as many.

Enemies come in waves built from a formation table (`src/game/waves.hpp`): each wave spends a
growing budget on the formations unlocked by then, and enemies get tougher, shoot faster and
fire quicker shots as the waves go on. A wave comes in two halves: once the first half is
cleared there is a short breather with a free pickup, then the second half opens with the
wave's signature formation. From wave 3 two formations can enter side by side.

Drones, darts, fighters and tanks are joined by four enemies that each ask for a different
answer:

- Splitter (from wave 4): slow and tough; destroyed, it breaks into two darts that dive.
- Sower (from wave 6): crosses the screen from the side, dropping mines that blink and then
  burst into a ring of shots. Shoot the mines before they go off.
- Warden (from wave 8): a shield arc in front of it stops your shots, for it and for the
  fighters tucked in behind it, until enough damage breaks it. Bombs, the Rail Lance and shots
  from behind get through.
- Lancer (from wave 11): parks, drifts over your ship, shows a thin aiming line, then fires a
  beam straight down. Step out of the line. The Bulwark dome stops the beam.

From the second wave on, some of them come as variants: drones with guns, darts that turn round and
dive again, fighters that hold level with you at the side of the screen, tanks that fire rings of
shells and more, ten in all. Elites lead some formations. They are larger, with a gold halo and a gold
frame round their life bar, and they take far more shots, have an extra gun and drop more. Every enemy
but the mines shows a life bar. Some attack from the sides and from below, and the edge of the screen blinks where
they are about to come in. [docs/design/STORY.md](docs/design/STORY.md#enemies) lists them all.

Every fifth wave the Dreadnought arrives and fights in three phases, one per third of its hull,
with a breather between them. Shoot its two wing guns off first: nothing else can be hurt until they
are gone. When a column lights up, get out of it, because the boss is about to dive down it. It comes
back stronger each time round. Kane, at the end of region 1, has spotlights and a lap of honour too.

- Plan: [docs/PLAN.md](docs/PLAN.md)
- Story and mission list for the campaign (fourteen missions built so far): [docs/design/STORY.md](docs/design/STORY.md)
- RPG design (pilots, ship parts, loot, what is built and what is planned):
  [docs/design/RPG.md](docs/design/RPG.md)
- Round 2 concept art (current): [docs/design/round2](docs/design/round2), hull specials in
  [docs/design/SHIPS.md](docs/design/SHIPS.md)
- Round 1 concept art: [docs/design/round1](docs/design/round1) (three directions: neon vector,
  painted hard-surface, retro pixel), each with three player hulls, four enemies, a boss,
  eight power-up icons and an in-game scene mock-up.

## Regenerating the concept art

The concept art is generated from shared vector geometry, so a change to a ship's
outline updates all three styles:

```sh
python3 tools/art/gen_round1.py
python3 tools/art/gen_round2.py
```

Requires only Python 3 (no packages). Output goes to `docs/design/round1/` and `docs/design/round2/`.

## Building

You need CMake 3.30 or newer, Ninja, and a C++26 compiler. SDL3, stb and Catch2 are fetched
automatically on the first configure.

### Linux (Ubuntu 24.04)

```sh
sudo apt install ninja-build g++-14 clang-20 \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev \
  libxtst-dev libwayland-dev libxkbcommon-dev wayland-protocols libegl1-mesa-dev \
  libgl1-mesa-dev libasound2-dev libpulse-dev libdbus-1-dev libudev-dev
pipx install cmake   # only if your distribution's CMake is older than 3.30

cmake --preset linux-gcc-release      # or linux-clang-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release
./build/linux-gcc-release/space-shooter
```

### Windows

Install Visual Studio 2022 or newer with the "Desktop development with C++" workload (add "C++ Clang tools" for the clang preset; use the Clang that ships with Visual Studio, since its STL rejects older Clang). It includes
CMake, Ninja and, optionally, Clang. Then open a "Developer PowerShell for VS":

```powershell
cmake --preset windows-msvc-release   # or windows-clang-release
cmake --build --preset windows-msvc-release
ctest --preset windows-msvc-release
.\build\windows-msvc-release\space-shooter.exe
```

### Controls

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Move / menu | WASD or arrow keys | Left stick or D-pad |
| Aim | Mouse | Right stick |
| Fire / confirm | Space, J, Z or Enter; left click in flight | A or right trigger |
| Special | Left Shift, K or X; right click in flight | B or left trigger |
| Smart bomb | Left Ctrl, L or C | Y or right shoulder |
| Cargo hold | I or Tab | Left shoulder (LB / L1 / L) |
| Pause | Esc or P | Start (Menu, Options, +) |
| Back (menus) | Esc or Backspace | B or Back |
| Fullscreen | F11 | |

The ship turns to face where you aim, and every shot goes that way. With no aim it points up the
screen: when you let go of the right stick, or play on the keyboard alone. The mouse starts to aim
when you clearly move it or click in a flight, so a nudge changes nothing, and the arrow keys take
over again once it has been still for three seconds. While it aims, the pointer stays on the field;
pausing frees it.

Buttons are named by position: on a Nintendo pad "A" above means the bottom face button, and on
a PlayStation pad the cross. The menus and prompts show the buttons of the pad in use, and any
connected pad takes over when you press one of its buttons. The game pauses when the window
loses focus or the pad in use is unplugged. Pads rumble on hits, deaths, bombs and boss kills;
rumble, fullscreen and how loud the effects and the music are can be changed in Options and are saved in the per-user settings folder
(`settings.cfg`).

### Command line

```
space-shooter [--hull lance|aegis|wisp (skips the menus, flies a stock ship with no pilot)] [--wave N | --mission ID [--act N]] [--seed N] [--fullscreen] [--frames N [--screenshot out.png]]
```

`--mission ID` skips the menus and flies one mission, such as `--mission special_delivery`, in a stock Lance
unless `--hull` is given; an unknown ID prints the list.
`--wave N` starts each run at wave N (`--wave 5` goes straight to the first boss). `--demo` lets an autopilot fly. `--frames` quits after N frames with a fixed frame time, and
`--screenshot` saves the last frame. CI combines all three for a headless smoke run.

### Packaging

`cpack --config build/<preset>/CPackConfig.cmake` builds a ZIP on Windows and a .tar.gz on
Linux, with the game and its assets.
