# Art style guide (locked after round 2)

The game uses the **round 2** look: painted hard-surface ships, slightly realistic, on a deep
space backdrop. Concept sheets are in [docs/design/round2](../design/round2).

## Rules

- **Everything is generated vector art.** Sources are SVG written by Python in `tools/art/`.
  No hand-edited bitmaps and no third-party art.
- **Light comes from the upper left.** Hulls get a top-left highlight, a soft terminator and a
  dark lower-right edge. Planets use the same direction for their day and night sides.
- **Materials stay muted.** Hulls are brushed grey metal with one accent colour per faction:
  - Lance: cobalt blue
  - Aegis: amber
  - Wisp: violet
  - Enemies: rust red and oxide green
- **Light sources glow.** Engines, eye lenses, shots and power-ups use additive glow. Painted
  surfaces don't.
- **Space is dark but not black.** The darkest colour is about `#020308`. Colour comes from the
  dust band, the nebulae and star tints (warm white, blue-white, amber).
- **Detail scales with size.** Small sprites get only the panel lines that still read at
  game size. Grain and noise stay subtle.

## Sizes

- The game runs at 600x900 logical units (`src/game/field.hpp`); the background layers are
  exported at that size. The HUD and menus are laid out at 480x720 and scaled up 1.25x.
- Art is baked at 2x (`SCALE = 2` in `tools/art/bake.py`), so a 54-unit-wide hull is 108 px
  wide in the atlas.
- Player hulls are about 50 units across, small enemies 30 to 40, and the boss 210.
- Power-ups are about 44 units across with their rings (56-unit frames drawn at 0.8).

## Power-ups

Each power-up is a deep plasma core in its own colour with a white symbol on a soft dark
shadow, held in two metal gimbal rings that tumble on different axes, with two motes in orbit.
The rings turn once every 1.1 s over 16 frames (`pu_<kind>_00` to `pu_<kind>_15` in the
atlas). The HUD uses `pu_<kind>`, a still icon of the core and symbol without the rings. The
drawing code is `frame_gyro` in `tools/art/gen_powerup_options.py`, which also renders the
two styles that were not chosen as sprite sheets for comparison.

In the game a pickup pops in when it drops, bobs and sways as it falls, glows in its colour,
and leaves a coloured burst when collected.

## Pipeline

```
tools/art/export_game_art.py  ->  assets/src/{sprites,backgrounds}/*.svg
tools/art/bake.py (resvg)     ->  assets/baked/atlas.png + atlas.txt, backgrounds/*.png
```

The baked PNGs are committed, so a normal build needs neither Python nor resvg. Run
`cmake --build --preset <preset> --target bake-art` after changing art. This target needs
`resvg` and Python 3 on your PATH.
