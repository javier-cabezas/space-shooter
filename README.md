# Space Shooter

An original vertical space shoot 'em up written in C++26 for Windows and Linux.
All artwork, music and sound are made for this project.

**Status: Phase 5, menus and gamepad polish done; sound, music and high scores next.** The art
is locked ([style guide](docs/art/STYLE.md)).

The game opens on a title menu (start, options, controls, quit). Start goes to your pilots:
up to six characters, each kept in a save slot of their own. A new pilot gets a class, a name
(typed on an on-screen keyboard, or the callsign offered), a paint scheme and an engine colour.
Each class flies its own hull frame, with its own primary weapon and special:
- Striker (Lance frame): Rail Lance, hold then release for a piercing beam
- Vanguard (Aegis frame): Bulwark, a dome that reflects shots
- Phantom (Wisp frame): Phase Drift, a blink dash, and grazing shots charges it

A pilot can be deleted from the pilots screen (bomb button, then confirm). Picking a pilot
opens their hangar, where you fit out the ship before launching:

- Loadout: the ship is built from six parts (weapon core, wings, engine, plating, reactor and
  shield emitter) and two module bays. A new pilot flies stock parts. Every other part comes
  from a run. The loadout draws the ship with a marker on each slot showing the part fitted
  there and how many spares fit it; move between the markers with the stick or arrows. The
  panel below describes the fitted part, and confirm opens the slot's spares as a list, with
  each stat of the highlighted spare beside the fitted part's and the ship's total before and
  after. Confirm fits it (the part it replaces goes back to the spares, unless it is stock) and
  the bomb button scraps it for a quarter of its price. A pilot keeps up to 20 spares. Every
  part has an icon and a short description, on the loadout and at the trader.
- Paint (Factory, Graphite, Sand or Ivory) and engine trail colour (amber, blue, green or
  violet).

Parts are never sold in the hangar. In flight, downed enemies sometimes drop a part crate
(heavier enemies more often, deeper waves better marks, Mk I to Mk III), and every boss drops
two. Flying through a crate puts its part in the run's hold, which holds as many parts as the
pilot has room for. A trader stops by after every boss and, now and then, after other waves:
the run waits while you look at three parts, paid for with this run's salvage first and then
the pilot's banked salvage. A bought part joins the pilot's spares at once; parts found go
there when the run ends. A notice with the part's icon shows each part as it is collected.
At a trader stop you can also dock: HANGAR opens the loadout mid-run, with the hold's parts
moved to the spares (they still take their room; scrapping a spare, or fitting one where a
stock part was, frees it), so you can refit. Back returns to the trader; Start on a gamepad
flies on at once. The ship takes its new parts as the stop ends: hull damage taken stays
taken, and the shield and bomb parts add or take away shield layers and bombs by what the
stop changed in all.

Every kill and every boss pays salvage, which is banked to the pilot when the run ends. Each
pilot is saved in `pilots/slot1.cfg` to `slot6.cfg` in the per-user settings folder, next to
`settings.cfg`. A file there that can't be read, isn't a pilot, or comes from a newer version of
the game is shown as unreadable and never overwritten. The first time the game starts with no
`pilots` folder, a `hangar.cfg` from before pilots is turned into a pilot for each hull it
upgraded or repainted. The new files are written to `pilots.tmp` and only renamed to `pilots`
once all of them are written, so an interrupted start changes nothing and is tried again
(`hangar.cfg` is then renamed `hangar.cfg.old`). Demo and test runs never read or write any of
these. A pilot saved before parts existed keeps its look and gets back in salvage what its
old Speed, Armour, Firepower and Special levels cost.

Damage you deal fills the special meter. Fight eight enemy types and collect eight
power-ups: weapon spread, thrust, repair, shield, rapid fire, homing missiles, smart bombs
and 1UP. Each one is an animated plasma core in spinning gimbal rings
([docs/art/STYLE.md](docs/art/STYLE.md#power-ups)).

Enemies come in waves built from a formation table (`src/game/waves.hpp`): each wave spends a
growing budget on the formations unlocked by then, and enemies get tougher, shoot faster and
fire quicker shots as the waves go on. A wave comes in two halves: once the first half is
cleared there is a short breather with a free pickup, then the second half opens with the
wave's signature formation. From wave 4 two formations can enter side by side.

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

Every fifth wave the Dreadnought arrives and fights in three phases, one per third of its hull,
with a breather between them. It comes back stronger each time round.

- Plan: [docs/PLAN.md](docs/PLAN.md)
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

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Move / menu | WASD or arrow keys | Left stick or D-pad |
| Fire / confirm | Space, J, Z or Enter | A or right trigger |
| Special | Left Shift, K or X | B or left trigger |
| Smart bomb | Left Ctrl, L or C | Y or right shoulder |
| Pause | Esc or P | Start (Menu, Options, +) |
| Back (menus) | Esc or Backspace | B or Back |
| Fullscreen | F11 | |

Buttons are named by position: on a Nintendo pad "A" above means the bottom face button, and on
a PlayStation pad the cross. The menus and prompts show the buttons of the pad in use, and any
connected pad takes over when you press one of its buttons. The game pauses when the window
loses focus or the pad in use is unplugged. Pads rumble on hits, deaths, bombs and boss kills;
rumble and fullscreen can be changed in Options and are saved in the per-user settings folder
(`settings.cfg`).

### Command line

```
space-shooter [--hull lance|aegis|wisp (skips the menus, flies a stock ship with no pilot)] [--wave N] [--seed N] [--fullscreen] [--frames N [--screenshot out.png]]
```

`--wave N` starts each run at wave N (`--wave 5` goes straight to the first boss). `--demo` lets an autopilot fly. `--frames` quits after N frames with a fixed frame time, and
`--screenshot` saves the last frame. CI combines all three for a headless smoke run.

### Packaging

`cpack --config build/<preset>/CPackConfig.cmake` builds a ZIP on Windows and a .tar.gz on
Linux, with the game and its assets.
