# The game in Godot

The game moves from SDL to Godot for its 3D, in the steps of [the plan](../docs/PLAN.md#moving-to-godot). All of it is played
here: every flight, and the screens around them. Until the last step the SDL version is the one that is released.

The rules are shared: `extension/` compiles `src/game`, `src/audio` and `src/assets` unchanged into a Godot extension, which
runs the same `Game`, menus and pilots included, 120 times a second. With the same seed and the same input, a flight here goes
as it goes in the SDL version. What Godot does is draw it, play the mixer's sound, and read the keys, the mouse and the gamepad.

The HUD and the screens are shared too. `src/platform/renderer.cpp`, `menus.cpp` and the files beside them are compiled against
the small `SDL3/SDL.h` in `extension/canvas/`, which has only what they call and draws it on Godot's canvas. So a screen that
changes there changes here. The ships of the title and of the hangar's turntable are the 3D models.

| | |
|---|---|
| `extension/flight.*` | `ShooterFlight`: runs the `Game`, and turns what is in its `World` into instances of models, pictures and lights |
| `extension/missions.cpp` | the same for what only some missions or the endless run have: stations, lanes, rings, recorders, bosses, crates, the trader |
| `extension/keeper.*` | pilots, settings and the log of attempts, in the files of the SDL version |
| `extension/screens.*`, `extension/canvas/` | `ShooterScreens`: the HUD and every screen, by the game's own drawing code |
| `extension/sound.*` | `ShooterSound`: the game's mixer as a stream |
| `main.gd` | the window and what goes between the parts, and what the command line can ask for |
| `stage.gd` | the light, far space, and the models and their materials, each read when it is first needed |
| `showcase.gd` | a ship on show, with its engines |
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
`bpy` 5.3, `numpy` and `pillow`, and takes a minute or two. The painted and lit variants of a model are made again with it. `export_models.py share` then leaves out the files that are the same as another model's and lists in
`models/models.json` which one has them. Import once after that, and commit what changed in `models/`.

CI builds the extension on Windows and Linux, plays it there, and keeps a packaged game for each as an artifact of the run.

`godot --headless --path godot --fixed-fps 60 --script tests/play.gd` plays it through its own input and checks the screens.

## Keys

As in the game, and in flight `V` (or a press of the left stick) moves the camera behind the ship and back. `F11` is full screen.

After `--` on the command line:

| | |
|---|---|
| `--hull=NAME` | skips the menus and flies `lance`, `aegis` or `wisp`, with no pilot |
| `--mission=ID`, `--act=N` | the same, in that mission, from act N (from 0) |
| `--wave=N` | the same, in the endless run from wave N |
| `--demo` | the autopilot flies, and with `--keep` only once the menus have been gone through |
| `--seed=N`, `--behind`, `--full`, `--size=WxH` | the seed, the camera behind the ship, full screen, and the size of the window |
| `--graphics=low` | that setting of the options, or `medium` or `high` |
| `--pixels=N` | how many pixels the 3D scene may have before it is drawn smaller and sharpened up to the window, instead of what the setting has |
| `--seconds=N`, `--bench`, `--report=FILE` | quits after that long; measures the speed with vsync off; adds the result to a file |
| `--costs=N` | stops the flight after that many seconds and measures what each part of the picture costs on the graphics card; `--report` works with it too |
| `--detail=N` | by how many pixels a model that is far off may differ from the full one (1 without it, 0 draws all of them in full) |
| `--shots=6,16 --out=FOLDER --name=NAME` | saves pictures at those seconds (with `--won`, counted from the win) |
| `--press=1:Enter,2.5:Down` | presses keys at those seconds |
| `--dives` | with the dive and what is under the field, which are being tried out: see [`DEPTH.md`](../docs/design/DEPTH.md) |
| `--fresh`, `--keep` | never, or always, reads and saves pilots and settings. Without them it does unless it runs without a window or with `--demo`, `--shots`, `--press` or `--bench`, or skips the menus |
