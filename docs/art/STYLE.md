# Art style guide (locked after round 2)

The game uses the **round 2** look: painted hard-surface ships, slightly realistic, on a deep
space backdrop. Concept sheets are in [docs/design/round2](../design/round2).

## Rules

- **Everything is generated vector art.** Sources are SVG written by Python in `tools/art/`.
  No hand-edited bitmaps and no third-party art. The one exception is the squadron's portraits,
  which are 3D renders (see Portraits).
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

## Enemies

Enemies point down the screen, towards the player, in rust red and oxide green. The four
added for the roadmap (splitter, sower with its mines, warden, lancer) are drawn in
`tools/art/gen_enemies.py` with the same parts and renderer as the first four, and that script
also writes the review sheet in `docs/design/enemies`. Their effects are sprites too:

- `fx_shield`: the warden's arc, as wide as the game's shield (56 units out, 70 degrees either
  side of straight down). It shimmers and flares when it stops a shot.
- `fx_beam`: a slice of the lancer's beam, stretched down the screen. Thin and flickering
  while it aims, full width while it fires.
- Mines blink red, faster and faster, for the last second before they burst.

Variants and elites (`src/platform/enemies.cpp`) are drawn from the standard machine. What a variant
carries is bolted on in gunmetal under the hull, with a lamp in its colour at each end, and the
colour lies over the hull too. An elite is 1.3 times as large, with a gold halo and two gold arcs
turning round it. Gold is kept for elites. If the atlas has a sprite with a variant's name
(`drone_gunner`, `drone_weaver`, `dart_returner`, `fighter_burst`, `fighter_flanker`, `tank_siege`,
`splitter_cluster`, `sower_seeker`, `warden_turret`, `lancer_sweeper`), it is used in place of all that.

## Hangar paints and trails

Each hull has its factory paint plus three schemes drawn from the same parts by
`tools/art/export_game_art.py` (`PAINTS`), so only the hull, panel and accent colours change:

| Scheme | Hull | Panels | Accent |
| --- | --- | --- | --- |
| Graphite | (78, 82, 92) | (48, 50, 58) | (206, 66, 54) |
| Sand | (170, 152, 118) | (116, 102, 76) | (44, 140, 128) |
| Ivory | (226, 220, 204) | (162, 154, 136) | (196, 148, 44) |

They are baked as `player_<hull>_p1` to `_p3`. Engine trails are `fx_flame` (amber),
`fx_flame_blue`, `fx_flame_green` and `fx_flame_violet`.

## Part icons

Every ship part has a 40-unit icon drawn by `tools/art/gen_parts.py`, one per part line
(`part_plasma_core`, `part_swept_wings`, `part_ion_engine`, `part_alloy_plating`,
`part_fusion_reactor`, `part_shield_emitter`, `part_tractor_module`, `part_salvage_scanner`)
and one per stock part kind (`part_stock_<kind>`, one icon for both module bays). They follow
the hull rules: brushed metal lit from the upper left, a soft drop shadow, rivets and panel
lines, and one glowing accent per part in its own colour (blue core, cyan shield, green
tractor, amber reactor). Stock parts are plain grey with no glow; the stock shield and module
are empty dashed sockets. The mark is never drawn into the icon: the game writes it beside
it. `docs/design/parts/part_icons.png` shows them all.

## App icon

The application icon (`tools/art/gen_icon.py`) frames the Lance interceptor launching out of deep
space inside a bevelled gunmetal rounded-square badge, lit from the upper left with twin amber
engine plumes and cobalt laser bolts. `export_game_art.py` writes `assets/src/icon.svg`, and
`bake.py` rasterises it into `assets/baked/icon.png` (256 px), smaller runtime PNGs (`icon_64.png`,
`icon_32.png`, `icon_16.png`) attached to the SDL window icon, and a multi-resolution Windows
`assets/baked/icon.ico` (16 to 256 px) embedded into the Windows executable.
`docs/design/icon/app_icon.png` shows the icon at each size on dark and light backgrounds.

## Docking beacons

Optional in-flight trader and extraction stops (`tools/art/gen_dock.py`) are 84-unit octagonal
orbital docking pads in the same upper-left-lit brushed steel style: four riveted diagonal
clamps, four amber cardinal beacon pylons, industrial hazard stripes framing a recessed deck
grid, and a glowing landing reticle (`dock_beacon` in teal-cyan for mid-run stops,
`dock_beacon_boss` in emerald-gold after a boss). In play, the renderer animates sequential
pylon strobes and frames a translucent `TRADER DOCK` nameplate above the pad.

## Mission sprites

`tools/art/gen_mission.py` draws what only missions show. The Perch (`station_perch`, 360 x
72 units) lies along the bottom edge of the field in the same lit plating as the ships. A `parcel` is
a round drum in gold bands and a `gift` a square red box with a bow and two crosses, 30 units each, so
the two can be told apart by shape as well as colour. The rings of a Hold mission are drawn by the renderer.

The star chart's markers are 52-unit dark discs: `map_open` with an amber rim, `map_beaten` with a
green rim and a tick, `map_locked` with a grey rim and a padlock, so the state reads without the
colour. A 28-unit glyph for the kind of mission sits on top (`kind_waves`, `kind_defend`,
`kind_catch`, `kind_hold`, `kind_race`, `kind_boss`), drawn in lines about 2 units wide. The
renderer draws the routes, the glow and the corners around the highlighted marker.

## Portraits

Everybody who talks has a realistic 3D render: a weathered face, clothes or flight gear that have
been worn, and a dark hangar behind, lit from one warm side with a cold rim. Each has an outline of
their own, in hair, headgear or collar, so they can be told apart at the 35 x 42 units the radio shows
them at. An ace has a red light behind them. Ambrose Finch is a Lirri: no
human face at all, but a heavy muzzle, gold eyes and a grizzled beard in shaggy dark fur, with the
Board's sash across it. They live in `assets/src/portraits/` as
`face_<name>.png`, 400 x 480 pixels (200 x 240 units at the bake scale), and `bake.py` packs them
as they are. The heads are shaped from the public-domain (CC0) MakeHuman base mesh and skins; the
gear, clothes, hair, scars and light are made for this project.

## Pipeline

```
tools/art/export_game_art.py  ->  assets/src/{sprites,backgrounds}/*.svg, assets/src/icon.svg
tools/art/bake.py (resvg)     ->  assets/baked/atlas.png + atlas.txt, backgrounds/*.png,
                                  icon.png, icon_{16,32,64}.png, icon.ico
```

The baked PNGs and ICO are committed, so a normal build needs neither Python nor resvg. Run
`cmake --build --preset <preset> --target bake-art` after changing art. This target needs
`resvg` and Python 3 on your PATH.
