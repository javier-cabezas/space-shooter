# Space Shooter

An original vertical space shoot 'em up written in C++26 for Windows and Linux.
All artwork, music and sound are made for this project.

**Status: Phase 2, core gameplay.** The art is locked ([style guide](docs/art/STYLE.md)).
Fly one of the three hulls, each with its own primary weapon, against four enemy types:
weaving drones, diving darts, strafing fighters and armoured tanks. Asteroids can be shot
down for points. You have three lives, and a score. Ship select, specials and power-ups
come in Phase 3.

- Plan: [docs/PLAN.md](docs/PLAN.md)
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
| Move | WASD or arrow keys | Left stick or D-pad |
| Fire | Space, J or Z | A or right trigger |
| Special | Left Shift, K or X | B or left trigger |
| Fullscreen | F11 | |
| Quit | Esc | |

### Command line

```
space-shooter [--hull lance|aegis|wisp] [--seed N] [--fullscreen] [--frames N [--screenshot out.png]]
```

`--demo` lets an autopilot fly. `--frames` quits after N frames with a fixed frame time, and
`--screenshot` saves the last frame. CI combines all three for a headless smoke run.

### Packaging

`cpack --config build/<preset>/CPackConfig.cmake` builds a ZIP on Windows and a .tar.gz on
Linux, with the game and its assets.
