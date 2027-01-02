# The game in Godot

The game moves from SDL to Godot for its 3D, in the steps of [the plan](../docs/PLAN.md#moving-to-godot). So far this is one
mission, Tryouts, with its ships in real time 3D. Until the last step the SDL version is the one that is released.

The rules are shared: `extension/` compiles `src/game`, `src/audio` and `src/assets` unchanged into a Godot extension, which
ticks the same `World` 120 times a second. With the same seed and the same input, a flight here goes as it goes in the SDL
version. What Godot does is draw it, play the mixer's sound, and read the keys, the mouse and the gamepad.

| | |
|---|---|
| `extension/flight.*` | `ShooterFlight`: runs the `World`, and turns what is in it into instances of models, pictures and lights |
| `extension/hud.*` | `ShooterHud`: the HUD, as in `renderer.cpp`, in the game's own font |
| `extension/sound.*` | `ShooterSound`: the game's mixer as a stream |
| `main.gd` | the scene, the title, pause and result screens, and what the command line can ask for |
| `view.gd`, `controls.gd` | the camera, and keys, mouse and gamepad |
| `shaders/` | hulls, flames, shields, pictures of effects, and far space |
| `tools/export_models.py` | bakes the materials of the models in `tools/art/models/` into textures, and writes each to `models/` as a `.glb` and four `.webp` |
| `tools/sync_assets.py` | copies the pictures, sounds and music that it shares with the game into `baked/` |

## Building it

Needs Godot 4.8, CMake 3.30, Ninja, a compiler that builds the game (GCC 14, or Visual Studio 2026), and Python with `pillow`. From
the root of the repository:

```sh
python godot/tools/sync_assets.py              # again when assets/baked changes, and then the import too
cmake -S godot/extension -B build/godot -G Ninja -DCMAKE_BUILD_TYPE=Release    # with the compiler of your choice
cmake --build build/godot --target shooter
godot --headless --path godot --import
godot --path godot
```

`baked/` and `bin/` are made by this and not committed. `models/` is, like the rest of the game's baked art. A model that
changes in `tools/art/models/` is exported again with `python godot/tools/export_models.py <name>`, which needs Python 3.13 with
`bpy` 5.3, `numpy` and `pillow`, and takes about a minute. Import once after that, and commit what changed in `models/`.

CI builds the extension on Windows and Linux, plays it there, and keeps a packaged game for each as an artifact of the run.

`godot --headless --path godot --fixed-fps 60 --script tests/play.gd` plays it through its own input and checks the screens.

## Keys

As in the game, and `V` (or a press of the left stick) moves the camera behind the ship and back. `F11` is full screen.

After `--` on the command line: `--demo` lets the autopilot fly, `--act=N` starts at act N (from 0), `--seed=N`, `--behind`,
`--full`, `--seconds=N` quits after that long, `--bench` measures the speed with vsync off, `--report=FILE` adds the result
to a file, and `--shots=6,16 --out=FOLDER --name=NAME` saves pictures at those seconds (`--won` counts them from the win).
`--pixels=N` is how many pixels the 3D scene may have before it is drawn smaller and sharpened up to the window (2400000).
