# Art style guide (locked after round 2)

The game uses the **round 2** look: painted hard-surface ships, slightly realistic, on a deep
space backdrop. Concept sheets are in [docs/design/round2](../design/round2).

## Rules

- **Everything is made by code.** Ships and stations are 3D models written in Python and rendered with
  Blender (see 3D models), and so are the planets, asteroids, comets and supernovae. Shots, beams and
  explosions are painted and simulated in Python (see Shots and explosions). The sky, icons and power-ups are
  SVG written by Python in `tools/art/`. No hand-edited bitmaps and no third-party art. The one exception is the squadron's
  portraits, which start from a public-domain head (see Portraits).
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

## 3D models

`tools/art/models/` has a file for each model, built out of the parts in `kit.py` (lofted hulls, plates,
turned parts, pipes) and its materials: plated metal with seams, worn edges and dirt in the corners,
bare steel, tinted glass and lamps. `render.py` renders them into sheets of frames in
`assets/baked/models/`, and `models.txt` says how each sheet is laid out.

- **One light for all.** A warm key from the upper left and a cold rim from the lower right. A ship is
  rendered at 32 headings, so the light stays put as it turns. The player's ships also have
  five angles of bank. The bosses have those too, but only one heading. The key's shine is spread much wider than its light: otherwise a flat wing flashes white at the
  one angle that mirrors it.
- **The camera leans back 28 degrees**, so a ship seen from above still shows its sides. It squeezes the
  picture from top to bottom a little, and `heading_for` corrects the headings for that. The hangar's view
  looks from much lower, and goes all the way round in 72 headings. The game turns the two nearest pictures
  the last few degrees itself (`Renderer::draw_turntable`), so the ship turns smoothly. For that it needs to know
  how high each point of the ship stands, which is in the `relief_` sheets: render them again when a hull changes.
- **One model unit is 10 game units**, nose along +Y, up along +Z. Frames are rendered at 2 pixels a game
  unit, 3 for the armour patches, 4 for missiles and debris, 5 in the hangar and 6 on the loadout screen.
- **Lamps are saturated and dim** (a strength of about 1.5 to 2.5). Brighter ones wash out to white, which
  is right only for engines, torches and the lamps of the depot's machines, which stay on in the dark. `render.py` adds the glow around them.
- Parts must read at game size: large shapes in two or three tones first, small machinery last.
- **A planet is a map** (`space.py`): its whole surface at 2048x1024, worked out on the sphere so that nothing
  is stretched at the poles, with the light on its hills from the west. The game wraps it round a sphere, turns
  it, and adds day and night, the air along its edge and what a second map says glows (`Renderer::draw_planet`).
- **Asteroids tumble** through 32 pictures about the vertical, turned in between like the ships in the hangar.
  The comet and the supernova are clouds of glowing gas, rendered on black and added to the sky.
- **The background stays darker** than what can hit the ship: rocks are dark brown and grey, planets are drawn at
  82% and only a little of the volcanic one glows.
- The hangar's paints are in `paints.py`. Each ship brings its own factory finish.

To render after a change, with a Python that matches the version `bpy` is built for:

```
pip install bpy numpy pillow imagequant
python3 tools/art/models/render.py player_lance show_lance relief_lance top_lance   # or nothing, for all of them
```

## Sizes

- The game runs at 600x900 logical units (`src/game/field.hpp`); the background layers are
  exported at that size. The HUD and menus are laid out at 480x720 and scaled up 1.25x.
- Art is baked at 2x (`SCALE = 2` in `tools/art/bake.py`), so a 54-unit-wide hull is 108 px
  wide in the atlas.
- Player hulls are about 50 units across, small enemies 30 to 40, and the bosses 210.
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

Enemies point down the screen, towards the player, in rust red and oxide green. They are 3D models
(`tools/art/models/enemies.py`, and `fighter.py` for the fighter), named after their rows in `kEnemySpecs`
and `kVariants` and rendered at 32 headings, except the mine, which doesn't turn. The game doesn't start without them. Their effects are sprites:

- `fx_shield`: the warden's arc, as wide as the game's shield (56 units out, 70 degrees either
  side of straight down). It shimmers and flares when it stops a shot.
- Mines blink red, faster and faster, for the last second before they burst.

A variant has a colour and an outline of its own, because its colour alone is hard to see behind shots:
barrels, fins, pods or a dish where the standard machine has none. An elite (`src/platform/enemies.cpp`) is
1.3 times as large, with a gold halo and two gold arcs turning round it. Gold is kept for elites, the raider captain,
and Kane's ship and show.

Six have no variants and come only where a mission's script calls them. The raider is a tug in hazard yellow
and black with two claws and a blue torch, whose beam the game draws while it cuts. The breaker is a dark slab
behind a red ram, the largest of the ordinary machines. The thief is a small purple pump under a dented tank
twice too big for it, and the game draws its hose, with the fuel going through it. The raider captain (`captain.py`) is Kane's: twice a fighter, black and red with gold claws, and
the game marks the column of the captain's dive in gold. The depot of Crossfire (`depot.py`) is from the war, so
nothing in it is Kane's black and red: a riveter is a round orange machine with a rack of plates and a torch, and the two sentries are the same
wide grey gunship, worn and dusty, one with red lamps and one with blue. The patches are grey with an orange edge and a
blue magnet at each corner. The racks of shells in the background are a model too (`depot_rack`), and the game draws them dark.

The flight recorders of Roll Call (`recorders.py`) are pale casings, scorched, with a lamp still lit, and the game tints them in the colour of
their squadron; the Ninth's stay white. There is a box, a drum and a ball, and Kane's own is gilded, with an open hatch and nothing behind it. They tumble end over
end. Kane's scow is crimson with gold rails and an open hopper full of scrap with orange recorders in it, his mines are red with gold spikes and
a hot light on top, and wrecks from the lane drift by dark in the background.

The yard of Both Wings (`yard.py`) is the fifth ship on its stand: a heavy fighter in worn pale grey with the amber bands of the Ninth, its
deck still open to the wiring. The hull, the stand and each wing are separate models that fill frames of the same size, so that the game
can lay them over each other. A wing has two: bare ribs, and with its skin on, which the game uncovers from the root out as it is welded. Under its
paint there is a ring with two bars, the mark of the squadron it came from. Its five loose parts carry an orange lamp. Wren is
in a white suit with orange sleeves, with a lit pack on her back, on a yellow line.

The beacons of Keeping Count (`beacons.py`) are buoys with a red lamp in a cage and three fins, and a ring goes out from each as it calls. The messenger is a slim red
racer with an engine too big for it. The mast that ends the lane lies across the field, grey girders with a red dish in the middle, and its six lamps are models of their
own, with round shutters open or shut, so that the game can take each of them off. Behind Tanaka's ship pale chevrons show how far her wake reaches.

The yard of The Ninth Seat (`yard_night.py`) is dark: `Renderer::draw_dark` multiplies the field by a map of what light falls where, from the ship's lamp, Kane's watch lights and
whatever glows, and draws what shines by itself over that. The ship ahead is slim, slate blue and mended by hand, with three amber lights, and what is left of two bars on its wings. The sleepers are rusty,
with a blue eye that goes orange as they wake up. The watch lights are dark buoys with a red head, and their beam goes red as it catches the ship. The crate is wood, tied with rope, with a lamp on it.

Bear's ship in Bring It Back is his own (`squad.py`, `tow_bear`) with its lights out and one pod torn open, which still glows, at 32 headings. The line is drawn by the game: it sags when it is slack, and thins and
goes red as it is cut. Round him is a thin teal ring, as full as his shield, which turns gold and leaves a trail once he is fast enough to break things. The mines on a chain (`chain_mine`) are
dark plates with red ones on top and light in the seams. Rocks that can be hit are lit warmer than the ones that drift by behind other missions.

Kane's relay in Blackout (`relay.py`) is plated in the blue grey of the old war, with orange clamps, and has nothing of his gold on it. Each act has a picture of its own for the body, and everything that works on it is a
model that the game lays over it: guns, fuses, sockets, the plates of both rings at 16 headings, the core with its two lids, and the locks. The three circuits are cyan, amber and violet, and light runs along the cables from the fuse
to the gun. Red and glowing means under power, and a yellow arc runs down until something works again. When it goes out, the whole of it is drawn at a third of its light.

The freighters of Straight Through (`convoy.py`) are blunt working ships with their cargo in the open: Bear's is green with crates in his orange, the others carry flour sacks and water tanks, and each of those two has a second sheet with a burnt
engine. Kane's toll gate is a dark bar in two halves with his gold on it, `TOLL` on one and his name on the other, which slide apart when it opens. The curtain under it is a thin sheet of gold light with a bright hem, drawn by the game.
The dashed ring round the freighters is teal while they move, gold while the act opens or something holds them, and orange while they wait for the ship.

The searching machines of Hale's Hour (`quiet.py`) are blue grey with orange clamps and rust, like the relay, and have one lamp each: a buoy, a patrol with two short wings, and the two ends of the wall. Their light is a pale cone drawn by the game, cut where a wreck
stands in it, and it turns red with the lamp once they have seen the ship. Hale's own flame is out while he is cold, and so is the player's.

The bosses are `dreadnought.py` and `victory.py`, about 210 by 144 units, at five angles of roll up to 14
degrees. Each has four sheets, because its wing guns come off: `boss_victory` with both, `_0` without the
one on the left of the screen, `_1` without the right one and `_01` without either. `Boss::kGunBoxes` and
`Boss::kHitboxes` lie over the model, so a change of shape has to keep to them. The game adds the fire and
the smoke of a lost gun.

The flat drawings of the enemies, the boss and the asteroids from `tools/art/gen_enemies.py` and `gen_round2.py`
are still in the atlas, but nothing draws them any more.

## Shots and explosions

`tools/art/effects/render.py` makes them into `assets/baked/effects/`, and `src/platform/effects.cpp` draws
them. What there is to draw (flashes, hits, smoke, debris) is kept in `src/game/effects.hpp`: nothing in the
simulation reads it, and it has a random stream of its own, so effects never change what a seed plays out.

- **The player's shots are long, point where they fly and are added light.** The Lance fires cobalt needles,
  the Aegis blunt amber slugs that shed fire, and the Wisp violet arrowheads with a ribbon behind them that
  bends as they home. A missile is a 3D model (`missile.py`) with a flame and a trail of smoke.
- **The enemies' shots are round, with a white-hot middle and a dark rim**, so they stand out against fire and
  bright planets too: pink for the small ones, red for the big ones and gold for a boss's firework. They are drawn
  over everything else on the field.
- **Every shot flashes at the muzzle and where it strikes**, in its own colour. Sparks are streaks that start
  white, take on that colour and go out.
- **Beams** have a white core in a coloured sheath, with threads of plasma that run along it: blue for the Rail
  Lance, red for the lancer.
- **Explosions** are frames of a small fluid simulation (`blast.py`): burning gas that bursts out, rolls up, cools
  and turns into smoke lit from the upper left. There are three small ones and two large, for what is 85 units
  across or more. The game adds a flash, a shock wave from 70 units up and 3D debris (`debris.py`) that tumbles
  away, more and bigger pieces the bigger the machine. Asteroids break into dust and stones, shields into a cyan
  ring, phase mines into a violet one, and a smart bomb sends a shock wave across the field.
- **Fire and smoke lie under the ships and the pickups**, except on a boss, where they lie over its hull. Only what
  adds light and is gone in a moment is drawn over them.

`shots.png` is at 4 pixels a unit. What is white or grey in it is tinted by the game. `fx_orb`, `fx_orb_big`
and `fx_beam` are still in the atlas, but nothing draws them any more, and `fx_laser` is only drawn as the ship
flies off after a win and as the dust that goes by in a race.

To render after a change (the five explosions take about two minutes on four cores):

```
pip install numpy scipy pillow imagequant
python3 tools/art/effects/render.py shots   # or the name of an explosion, or nothing for all of them
```

## Hangar paints and trails

Each hull has its factory paint plus three schemes that change only the hull, panel and accent colours
(`tools/art/models/paints.py`; they are darker than they look, because the light is strong):

| Scheme | Hull | Panels | Accent |
| --- | --- | --- | --- |
| Graphite | (62, 66, 78) | (34, 37, 46) | (168, 34, 28) |
| Sand | (156, 128, 86) | (74, 62, 46) | (16, 112, 96) |
| Ivory | (206, 198, 178) | (88, 84, 78) | (186, 122, 14) |

They are rendered as `player_<hull>_p1` to `_p3`, with `show_` for the hangar and `top_` for the loadout.
The atlas has flat sprites with the `player_` names, which are only drawn if a sheet can't be read. Engine trails are `fx_flame` (amber),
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

`tools/art/gen_mission.py` draws what only missions show. The Perch (`tools/art/models/perch.py`)
lies along the bottom edge of the field: a diner under a neon sign, the hangar, the crew's quarters, a dome
and a dish on one long deck. Its guns (`perch_gun.py`) are turrets in the diner's teal and cream with two
barrels and a green lamp, or dark wrecks with an ember in them until Wren gets to them. A `parcel` is
a round drum in gold bands and a `gift` a square red box with a bow and two crosses, 30 units each, so
the two can be told apart by shape as well as colour. The rings of a Hold mission are
fuel hoops (`fuel_ring.py`) with four arms that turn inside them, and 36 lamps that light up clockwise as the
ship fills and turn green when it is full.

Dov's ships (`dov.py`) are bottle green and cream with green lamps and his name on the roof, so that they never
pass for a target: the `van` his drivers throw from, about 50 units long, and the `hauler`, about 150, with six
crates down its sides and four engines, which brings the big order and tows a fuel ring.

What is in the lane of a race (`lane.py`): gates are two lamps with a line of light between them, amber with
chevrons that run inwards until the ship is through, then green, or a dim red when it was missed. Kane's walls are
striped amber and black between posts, and the lengths that can be shot are his red posters, so red is what gives way. Wrecks
are grey, in three sizes, and only the smallest, 38 units, breaks. The doors are concrete with teal edges and
say MIND on one and THE GAP on the other. Dust streaks (`draw_lane_streaks`) get longer and brighter with speed.

The squadron (`squad.py`), at five angles of bank and about as large as your own ship, each in colours no enemy has: Tanaka's is white with red
wing tips, Bear's olive and square with four engines, Hale's grey-blue with straight wings and worn paint. Their
callsigns show for a moment as they join. Wren's targets are red and white rings on scrap, and one in three has
a face.

Kane's show (`show.py`): grandstands in red velvet and bulbs down both sides, with camera flashes, and lights on
brackets in gold. They stay darker than what can hit the ship. A beam is a faint yellow, and its circle fills
as it holds the ship.

A mission can have a planet of its own, larger and nearly still, and a tint over the sky (`MissionPlace`):
Home Field has the moon, 1.9 times its size, under a cold blue sky, Special Delivery the green planet low on the
right, Fill Her Up the gas giant under a warm one, Late for Dinner the volcanic planet under a dark red one, Tryouts the ice planet, Crossfire the same one under a green one, Roll Call the blue planet low on the left under a dusky one, Both Wings the moon under a cold blue one, Keeping Count the gas giant under a deep blue one, The Ninth Seat the ice planet under a cold one, Bring It Back the volcanic planet low on the left under a rusty one, Blackout the ringed one behind the relay under a cold grey one, Straight Through the blue planet on the right under a pale warm one, Hale's Hour the ice planet low on the left under a dark blue one, and Victory Lap the moon again,
larger and under a gold one. A planet that close is drawn darker, so that
shots and words stand out from it, and is kept off the counters at the top left.

The star chart's markers are 52-unit dark discs: `map_open` with an amber rim, `map_beaten` with a
green rim and a tick, `map_locked` with a grey rim and a padlock, so the state reads without the
colour. A 28-unit glyph for the kind of mission sits on top (`kind_waves`, `kind_defend`,
`kind_catch`, `kind_hold`, `kind_race`, `kind_tow`, `kind_crack`, `kind_escort`, `kind_quiet`, `kind_boss`), drawn in lines about 2 units wide. The
renderer draws the routes, the glow, the corners around the highlighted marker and the gold star of a
bonus.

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
`cmake --build --preset <preset> --target bake-art` after changing vector art. This target needs
`resvg` and Python 3 on your PATH. The 3D models and the
effects have scripts of their own (see 3D models, and Shots and explosions).
