# Tryouts in Godot: a trial

One mission of the game, Tryouts, with its ships in real time 3D. It is here to help decide whether the game moves to
Godot. Nothing outside this folder knows about it, and it changes nothing outside this folder.

The rules are the game's own: `extension/` compiles `src/game`, `src/audio` and `src/assets` unchanged into a Godot
extension, which ticks the same `World` 120 times a second. With the same seed and the same input, a flight here goes as it
goes in the SDL version. What Godot does is draw it, play the mixer's sound, and read the keys, the mouse and the gamepad.

| | |
|---|---|
| `extension/flight.*` | `ShooterFlight`: runs the `World`, and turns what is in it into instances of models, pictures and lights |
| `extension/hud.*` | `ShooterHud`: the HUD, as in `renderer.cpp`, in the game's own font |
| `extension/sound.*` | `ShooterSound`: the game's mixer as a stream |
| `main.gd` | the scene, the title, pause and result screens, and what the command line can ask for |
| `view.gd`, `controls.gd` | the camera, and keys, mouse and gamepad |
| `shaders/` | hulls, flames, shields, pictures of effects, and far space |
| `tools/export_models.py` | bakes the materials of the models in `tools/art/models/` into textures, and writes each as a `.glb` |
| `tools/compress_textures.py` | has Godot keep the models' textures compressed on the graphics card |
| `tools/sync_assets.py` | copies the pictures, sounds and music that it shares with the game into `baked/` |

## Building it

`models/`, `baked/` and `bin/` are made, not committed. Needs Godot 4.8 with its export templates, CMake 3.30, GCC 14, and a
Python 3.13 with `bpy` 5.3, `numpy` and `pillow`. From the root of the repository:

```sh
python godot/tools/sync_assets.py
python godot/tools/export_models.py            # all of them: about 20 minutes. Or name some.
cmake -S godot/extension -B build/godot -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++-14
cmake --build build/godot --target shooter
godot --headless --path godot --import
python godot/tools/compress_textures.py        # once, and then import again
godot --headless --path godot --import
godot --path godot
```

For Windows, built on Linux with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw):

```sh
cmake -S godot/extension -B build/godot-win -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=windows.cmake -DLLVM_MINGW=/path/to/llvm-mingw
cmake --build build/godot-win --target shooter
mkdir -p build/godot-trial && godot --headless --path godot --export-release Windows
```

`godot --headless --path godot --fixed-fps 60 --script tests/play.gd` plays it through its own input and checks the screens.

## Keys

As in the game, and `V` (or a press of the left stick) moves the camera behind the ship and back. `F11` is full screen.

After `--` on the command line: `--demo` lets the autopilot fly, `--act=N` starts at act N (from 0), `--seed=N`, `--behind`,
`--full`, `--seconds=N` quits after that long, `--bench` measures the speed with vsync off, `--report=FILE` adds the result
to a file, and `--shots=6,16 --out=FOLDER --name=NAME` saves pictures at those seconds (`--won` counts them from the win).
`--pixels=N` is how many pixels the 3D scene may have before it is drawn smaller and sharpened up to the window (2400000).
