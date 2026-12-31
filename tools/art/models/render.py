#!/usr/bin/env python3
"""Renders the game's 3D models into sheets of frames, assets/baked/models/<name>.png, and writes
models.txt, which tells the game how each sheet is laid out.

    pip install bpy numpy pillow imagequant    (Blender as a Python module; Python must match its version)
    python3 tools/art/models/render.py [name ...]

With no names it renders everything. The sheets are committed, so a normal build needs none of this.
A sheet has a row of headings for each angle of bank (from the most to the left to the most to the
right), wrapped after `columns` frames.
"""

import importlib
import os
import sys
import tempfile
from dataclasses import dataclass, field

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "..", "assets", "baked", "models"))
SCALE = 2  # pixels in a game unit, as in tools/art/bake.py


@dataclass
class Sheet:
    module: str
    size: tuple            # one frame, in game units
    build: dict = field(default_factory=dict)
    headings: int = 1      # evenly spaced, clockwise
    sweep: float = 360.0   # the angle they cover together
    loops: bool = True     # the last heading is one step short of the first, as when it goes all the way round
    facing: float = 0.0    # the heading of the first
    banks: int = 1
    max_bank: float = 0.0
    columns: int = 16
    tilt: float = None     # None is the kit's camera; 0 is straight overhead
    lens: float = None     # a perspective camera of this focal length
    scale: float = SCALE
    exact: bool = True     # correct the heading for the camera's lean
    tumble: float = None   # it turns end over end instead, leaning this far to its side
    bloom: float = 0.55
    samples: int = 48
    roll: bool = False     # turns about the top of the screen instead of about the line of sight
    ages: int = 0          # frames that show it getting older, each built anew, instead of headings
    world: bool = False    # a map of a planet, for the game to wrap round a sphere
    veil: bool = False     # white, as solid as it was rendered bright
    heights: tuple = None  # not a picture, but how high the model is on a grid of this many cells over the one that is


SHEETS = {
    "station_perch": Sheet("perch", (372, 92), samples=128),
    "perch_gun": Sheet("perch_gun", (56, 56), headings=32, samples=64),
    "perch_gun_wreck": Sheet("perch_gun", (56, 56), build=dict(wrecked=True), samples=128),
    "ring": Sheet("fuel_ring", (168, 168), tilt=0, lens=60, samples=96),
    "ring_amber": Sheet("fuel_ring", (168, 168), build=dict(lamps="amber"), tilt=0, lens=60, samples=96),
    "ring_green": Sheet("fuel_ring", (168, 168), build=dict(lamps="green"), tilt=0, lens=60, samples=96),
    "ring_collar": Sheet("fuel_ring", (168, 168), build=dict(part="collar", lamps="amber"), headings=18, sweep=90.0, tilt=0, lens=60,
                         columns=6, samples=64),
}

# The enemies, by the names of kEnemySpecs and kVariants in src/game/combat.hpp: a frame just big enough
# for each to turn round in. They fly nose down the screen.
for name, module, build, size in (
    ("drone", "enemies", dict(kind="drone"), 52),
    ("drone_gunner", "enemies", dict(kind="drone", fit="gunner"), 64),
    ("drone_weaver", "enemies", dict(kind="drone", fit="weaver"), 72),
    ("dart", "enemies", dict(kind="dart"), 62),
    ("dart_returner", "enemies", dict(kind="dart", fit="returner"), 60),
    ("fighter", "fighter", dict(), 60),
    ("fighter_burst", "fighter", dict(fit="burst"), 68),
    ("fighter_flanker", "fighter", dict(fit="flanker"), 80),
    ("tank", "enemies", dict(kind="tank"), 86),
    ("tank_siege", "enemies", dict(kind="tank", fit="siege"), 92),
    ("splitter", "enemies", dict(kind="splitter"), 86),
    ("splitter_cluster", "enemies", dict(kind="splitter", fit="cluster"), 76),
    ("sower", "enemies", dict(kind="sower"), 80),
    ("sower_seeker", "enemies", dict(kind="sower", fit="seeker"), 80),
    ("warden", "enemies", dict(kind="warden"), 72),
    ("warden_turret", "enemies", dict(kind="warden", fit="turret"), 72),
    ("raider", "enemies", dict(kind="raider"), 56),
    ("breaker", "enemies", dict(kind="breaker"), 130),
    ("thief", "enemies", dict(kind="thief"), 58),
    ("lancer", "enemies", dict(kind="lancer"), 74),
    ("lancer_sweeper", "enemies", dict(kind="lancer", fit="sweeper"), 74),
):
    SHEETS[name] = Sheet(module, (size, size), build=build, headings=32, facing=180, samples=40)
SHEETS["mine"] = Sheet("enemies", (32, 32), build=dict(kind="mine"), facing=180, samples=128)

# Dov's: a van flies across to one side or the other, and the hauler wherever it is going.
SHEETS["van"] = Sheet("dov", (64, 64), build=dict(kind="van"), headings=2, facing=90, samples=96)
SHEETS["hauler"] = Sheet("dov", (164, 164), build=dict(kind="hauler"), headings=32, columns=8, samples=48)

# What lies across the lane of a race. A wall is made of lengths of barrier and poster, 60 units each.
SHEETS["lane_post"] = Sheet("lane", (40, 40), build=dict(kind="post"), samples=128)
SHEETS["lane_barrier"] = Sheet("lane", (68, 40), build=dict(kind="barrier"), samples=128)
SHEETS["lane_poster"] = Sheet("lane", (68, 40), build=dict(kind="poster"), samples=128)
SHEETS["lane_door_left"] = Sheet("lane", (330, 90), build=dict(kind="door", side=-1), samples=96)
SHEETS["lane_door_right"] = Sheet("lane", (330, 90), build=dict(kind="door", side=1), samples=96)
for name, room, seed, size in (("a", 136, 3, (9.6, 6.6, 3.6)), ("b", 96, 8, (6.6, 4.8, 2.8)), ("c", 60, 21, (3.8, 2.9, 1.9))):
    SHEETS["lane_wreck_" + name] = Sheet("lane", (room, room), build=dict(kind="wreck", seed=seed, size=size), headings=16, columns=8, samples=48)

# The squadron beside you. They keep their noses up the screen and only lean.
for who, room in (("tanaka", 72), ("bear", 76), ("hale", 76)):
    SHEETS["wing_" + who] = Sheet("squad", (room, room), build=dict(who=who), banks=5, max_bank=32, columns=5, samples=96)
SHEETS["captain"] = Sheet("captain", (100, 100), headings=32, facing=180, columns=8, samples=48)

# The depot: a repair machine, the plate it throws, the two sentries, and the racks behind it all.
SHEETS["riveter"] = Sheet("depot", (62, 62), build=dict(kind="riveter"), headings=32, facing=180, columns=8, samples=48)
SHEETS["armour_patch"] = Sheet("depot", (62, 66), build=dict(kind="patch"), tilt=0, samples=96, scale=3)
for colour in ("red", "blue"):
    SHEETS["sentry_" + colour] = Sheet("depot", (96, 96), build=dict(kind="sentry", colour=colour), headings=32, facing=180, columns=8, samples=48)
SHEETS["depot_rack"] = Sheet("depot", (140, 172), build=dict(kind="rack"), tilt=0, samples=96)

# The flight recorders of Roll Call, pale for the game to tint and tumbling, with Kane's own, his mines and his scow.
for what, room in (("box", 36), ("drum", 36), ("ball", 36), ("kane", 42)):
    SHEETS["recorder_" + what] = Sheet("recorders", (room, room), build=dict(kind="recorder", what=what), headings=16, tumble=20.0, columns=8, samples=64, scale=3)
SHEETS["scrap_mine"] = Sheet("recorders", (44, 44), build=dict(kind="mine"), samples=128, scale=3)
SHEETS["scow"] = Sheet("recorders", (132, 80), build=dict(kind="scow"), facing=180, samples=128, scale=3)

# What is towed home in Bring It Back, and the mines on a chain across the way.
SHEETS["tow_bear"] = Sheet("squad", (68, 68), build=dict(who="bear", dead=True), headings=32, columns=8, samples=64)
SHEETS["chain_mine"] = Sheet("recorders", (40, 40), build=dict(kind="chain_mine"), samples=128, scale=3)

# The yard of Both Wings: the ship, its wings with and without their skin, and its stand all fill the same frame.
SHEETS["yard_hull"] = Sheet("yard", (344, 220), build=dict(kind="hull"), samples=128)
SHEETS["yard_stand"] = Sheet("yard", (344, 220), build=dict(kind="stand"), samples=128)
for side, s in (("left", -1), ("right", 1)):
    SHEETS["yard_ribs_" + side] = Sheet("yard", (344, 220), build=dict(kind="wing", side=s), samples=128)
    SHEETS["yard_wing_" + side] = Sheet("yard", (344, 220), build=dict(kind="wing", side=s, skin=True), samples=128)
SHEETS["yard_wren"] = Sheet("yard", (44, 44), build=dict(kind="wren"), headings=16, columns=8, samples=64, scale=3)
for what in ("spar", "rib", "tank", "flap", "gun"):
    SHEETS["yard_part_" + what] = Sheet("yard", (44, 44), build=dict(kind="part", what=what), samples=128, scale=3)

# Keeping Count: Kane's beacons, his messenger, and the mast at the end of the lane with its lamps.
SHEETS["beacon"] = Sheet("beacons", (60, 60), build=dict(kind="beacon"), samples=128, scale=3)
SHEETS["runner"] = Sheet("beacons", (62, 62), build=dict(kind="runner"), banks=5, max_bank=36, columns=5, samples=96, scale=3)
SHEETS["mast_lamp_open"] = Sheet("beacons", (62, 62), build=dict(kind="lamp"), tilt=0, samples=128, scale=3)
SHEETS["mast_lamp_shut"] = Sheet("beacons", (62, 62), build=dict(kind="lamp", lit=False), tilt=0, samples=128, scale=3)
SHEETS["mast"] = Sheet("beacons", (540, 160), build=dict(kind="mast"), tilt=0, samples=96)

# The Ninth Seat: the ship ahead, what sleeps in the yard, Kane's watch lights and the crate.
SHEETS["quarry"] = Sheet("yard_night", (72, 80), build=dict(kind="quarry"), banks=5, max_bank=36, columns=5, samples=96, scale=3)
SHEETS["sleeper"] = Sheet("yard_night", (50, 50), build=dict(kind="sleeper"), headings=16, columns=8, samples=64, scale=3)
SHEETS["watchlight"] = Sheet("yard_night", (54, 54), build=dict(kind="watchlight"), headings=32, columns=8, samples=48, scale=3)
SHEETS["seat_crate"] = Sheet("yard_night", (50, 50), build=dict(kind="crate"), samples=128, scale=3)

# Blackout: the relay's body in each act, and everything on it.
for stage, tall in (("fuses", 420), ("ring", 510), ("core", 440)):
    SHEETS["relay_body_" + stage] = Sheet("relay", (620, tall), build=dict(kind="body", stage=stage), tilt=0, samples=96)
SHEETS["relay_gun"] = Sheet("relay", (96, 96), build=dict(kind="gun"), headings=32, tilt=0, columns=8, samples=48)
SHEETS["relay_gun_wreck"] = Sheet("relay", (64, 64), build=dict(kind="wreck"), tilt=0, samples=96)
SHEETS["relay_fuse"] = Sheet("relay", (48, 48), build=dict(kind="fuse"), tilt=0, samples=128, scale=3)
SHEETS["relay_socket"] = Sheet("relay", (48, 48), build=dict(kind="fuse", live=False), tilt=0, samples=128, scale=3)
SHEETS["relay_plate"] = Sheet("relay", (336, 336), build=dict(kind="plate", radius=150, places=8), headings=16, columns=4, tilt=0, samples=32)
SHEETS["relay_plate_inner"] = Sheet("relay", (220, 220), build=dict(kind="plate", radius=92, places=6), headings=16, columns=4, tilt=0, samples=32)
SHEETS["relay_core"] = Sheet("relay", (84, 84), build=dict(kind="core"), tilt=0, samples=128)
for side, s_ in (("left", -1), ("right", 1)):
    SHEETS["relay_lid_" + side] = Sheet("relay", (84, 84), build=dict(kind="lid", side=s_), tilt=0, samples=96)
SHEETS["relay_lock"] = Sheet("relay", (62, 62), build=dict(kind="lock"), tilt=0, samples=128)
SHEETS["relay_lock_broken"] = Sheet("relay", (62, 62), build=dict(kind="lock", broken=True), tilt=0, samples=128)

# Straight Through: the freighters, and Kane's toll gate.
for cargo in ("bear", "flour", "water"):
    SHEETS["freighter_" + cargo] = Sheet("convoy", (72, 116), build=dict(kind="freighter", cargo=cargo), banks=5, max_bank=20, columns=5, samples=96)
    if cargo != "bear":
        SHEETS["freighter_%s_lame" % cargo] = Sheet("convoy", (72, 116), build=dict(kind="freighter", cargo=cargo, lame=True), banks=5, max_bank=20, columns=5, samples=96)
for side, s_ in (("left", -1), ("right", 1)):
    SHEETS["toll_bar_" + side] = Sheet("convoy", (330, 64), build=dict(kind="bar", side=s_), tilt=0, samples=96)
SHEETS["toll_gun"] = Sheet("convoy", (68, 68), build=dict(kind="gun"), headings=32, tilt=0, columns=8, samples=48)
SHEETS["toll_gun_wreck"] = Sheet("convoy", (56, 56), build=dict(kind="gun", wreck=True), tilt=0, samples=96)

# Hale's Hour: the machines that still search.
SHEETS["search_post"] = Sheet("quiet", (54, 54), build=dict(kind="post"), headings=32, columns=8, samples=48, scale=3)
SHEETS["search_patrol"] = Sheet("quiet", (84, 84), build=dict(kind="patrol"), headings=32, columns=8, samples=48)
for side, s_ in (("left", -1), ("right", 1)):
    SHEETS["search_wall_" + side] = Sheet("quiet", (56, 112), build=dict(kind="wall", side=s_), tilt=0, samples=96)

# Wren's targets, one of them with a face, and the lights and grandstands of Kane's show.
SHEETS["target"] = Sheet("show", (54, 54), build=dict(kind="target"), headings=16, columns=8, samples=64)
SHEETS["target_face"] = Sheet("show", (54, 54), build=dict(kind="target", face=True), headings=16, columns=8, samples=64)
SHEETS["lap_light"] = Sheet("show", (62, 62), build=dict(kind="light"), samples=128)
SHEETS["lap_stand_left"] = Sheet("show", (84, 150), build=dict(kind="stand", side=-1), tilt=0, samples=96)
SHEETS["lap_stand_right"] = Sheet("show", (84, 150), build=dict(kind="stand", side=1), tilt=0, samples=96)

# The player's homing missile, and what flies off a wreck or a broken asteroid, tumbling.
SHEETS["missile"] = Sheet("missile", (26, 26), headings=32, samples=64, scale=4)
for piece, lean in (("plate", 25.0), ("wing", -35.0), ("strut", 40.0), ("rock", 15.0), ("shard", -20.0)):
    SHEETS["debris_" + piece] = Sheet("debris", (18, 18), build=dict(piece=piece), headings=16, tumble=lean, columns=8, samples=48, scale=4, bloom=0.0)

# The bosses, with both wing guns and with either or both shot off: 0 is the gun on the left of the
# screen, as in Boss::kGunBoxes, which is the starboard one of a ship flying nose down.
for boss in ("dreadnought", "victory"):
    for lost in ("", "_0", "_1", "_01"):
        guns = dict(starboard="wrecked" if "0" in lost else "whole", port="wrecked" if "1" in lost else "whole")
        SHEETS["boss_%s%s" % (boss, lost)] = Sheet(boss, (240, 176), build=guns, facing=180, banks=5, max_bank=14, columns=1, samples=96)

# The player's ships, in every paint of the hangar: p1 to p3 are the ones after the factory finish.
for ship, tall, room in (("lance", 68, 1.0), ("aegis", 72, 1.1), ("wisp", 68, 1.0)):  # the Aegis has long barrels
    for paint in ("factory", "p1", "p2", "p3"):
        name = ship if paint == "factory" else "%s_%s" % (ship, paint)
        look = dict(paint=paint)
        SHEETS["player_" + name] = Sheet(ship, (72 if room == 1.0 else 78,) * 2, build=look, headings=32, banks=5, max_bank=32, samples=32)
        # In the hangar: from lower down, turning all the way round. draw_turntable in the renderer makes the
        # pictures in between, so they can be five degrees apart.
        SHEETS["show_" + name] = Sheet(ship, (round(76 * room), round(48 * room)), build=look, headings=72, tilt=58,
                                       lens=138, scale=5, columns=8, exact=False, samples=48)
        # On the loadout screen: as in flight, but close up.
        SHEETS["top_" + name] = Sheet(ship, (64, tall), build=look, scale=6, samples=128)


# How high the ships in the hangar stand, whatever their paint: draw_turntable needs it to turn them in between.
for ship, room in (("lance", 1.0), ("aegis", 1.1), ("wisp", 1.0)):
    SHEETS["relief_" + ship] = Sheet(ship, (round(76 * room), round(48 * room)), headings=72, tilt=58, lens=138, scale=5, columns=8,
                                     exact=False, bloom=0, samples=1, heights=(60, 38))

# The background (space.py). A planet has the map of its ground and perhaps one of what glows on it.
for planet in ("gas", "terran", "ice", "volcanic", "moon"):
    SHEETS["planet_" + planet] = Sheet("space", (2048, 1024), build=dict(kind=planet), scale=1, world=True, bloom=0, samples=8)
for glow in ("terran", "volcanic"):
    SHEETS["planet_%s_glow" % glow] = Sheet("space", (1024, 512), build=dict(kind=glow + "_glow"), scale=1, world=True, bloom=0, samples=16)
SHEETS["planet_terran_clouds"] = Sheet("space", (2048, 1024), build=dict(kind="terran_clouds"), scale=1, world=True, veil=True, bloom=0, samples=8)
SHEETS["planet_gas_ring"] = Sheet("space", (360, 180), build=dict(make="gas_ring"), tilt=0, bloom=0, samples=64)
SHEETS["asteroid_a"] = Sheet("space", (80, 80), build=dict(make="asteroid", kind="a"), headings=32, tilt=0, roll=True, bloom=0, columns=8, samples=32)
SHEETS["asteroid_b"] = Sheet("space", (52, 52), build=dict(make="asteroid", kind="b"), headings=32, tilt=0, roll=True, bloom=0, columns=8, samples=32)
SHEETS["comet"] = Sheet("space", (360, 120), build=dict(make="comet"), tilt=0, bloom=0, samples=64)
SHEETS["supernova"] = Sheet("space", (240, 240), build=dict(make="supernova"), ages=10, scale=1.5, columns=5, tilt=0, bloom=0, samples=48)


def pack(img):
    """256 colours of the sheet's own choosing: the eye can't tell, and the file is a third of the size."""
    import imagequant
    return imagequant.quantize_pil_image(img, dithering_level=0.5, max_colors=256)


def bloom(img, strength, radius):
    """Lets the lamps glow: spreads what is brightest over what is around it."""
    from PIL import Image, ImageChops, ImageFilter
    if strength <= 0.0:
        return img
    r, g, b, a = img.split()
    peak = ImageChops.lighter(ImageChops.lighter(r, g), b)
    low = ImageChops.darker(ImageChops.darker(r, g), b)
    # Lamps are bright and coloured; lit metal is bright and grey.
    mask = ImageChops.multiply(peak.point(lambda v: max(0, v - 205) * 5), ImageChops.subtract(peak, low).point(lambda v: min(255, v * 3)))
    mask = ImageChops.multiply(mask, a)
    black = Image.new("L", img.size, 0)
    lit = Image.merge("RGB", [Image.composite(c, black, mask) for c in (r, g, b)])
    glow = lit.filter(ImageFilter.GaussianBlur(radius)).point(lambda v: min(255, int(v * strength * 2.2)))
    back = Image.merge("RGB", [ImageChops.multiply(c, a) for c in (r, g, b)])  # premultiplied
    total = ImageChops.add(back, glow)
    gr, gg, gb = glow.split()
    alpha = ImageChops.lighter(a, ImageChops.lighter(ImageChops.lighter(gr, gg), gb))
    out = Image.new("RGBA", img.size)
    src, al, dst = total.load(), alpha.load(), out.load()
    for y in range(img.height):
        for x in range(img.width):
            k = al[x, y]
            if k:
                p = src[x, y]
                dst[x, y] = (min(255, p[0] * 255 // k), min(255, p[1] * 255 // k), min(255, p[2] * 255 // k), k)
    return out


def render_world(name, spec):
    import kit
    import space
    from PIL import Image
    kit.reset()
    space.draw_map(spec.build["kind"], *spec.size)
    with tempfile.TemporaryDirectory() as tmp:
        frame = os.path.join(tmp, "frame.png")
        kit.render(frame, spec.samples)
        with Image.open(frame) as img:
            done = img.convert("RGB")
    if spec.veil:
        solid = done.convert("L")
        done = Image.new("RGBA", done.size, (255, 255, 255, 255))
        done.putalpha(solid)
    os.makedirs(OUT, exist_ok=True)
    pack(done.convert("RGBA")).save(os.path.join(OUT, name + ".png"), optimize=True)


HEIGHT_STEP = 0.25   # game units in one level of a sheet of heights (kHeightStep in the renderer)
HEIGHT_MIDDLE = 128  # the level of the middle of the ship


def sample_heights(img, cells):
    """The height at each corner of a grid of cells, or where nothing is there, that of the nearest thing."""
    import numpy as np
    from PIL import Image
    a = np.asarray(img.convert("RGBA"))
    ys, xs = np.nonzero(a[..., 3] > 127)
    grey = a[ys, xs, 0]
    out = np.full((cells[1] + 1, cells[0] + 1), HEIGHT_MIDDLE, np.uint8)
    if not len(grey):
        return Image.fromarray(out)
    for j in range(cells[1] + 1):
        for i in range(cells[0] + 1):
            x, y = i * img.width / cells[0] - 0.5, j * img.height / cells[1] - 0.5
            out[j, i] = grey[np.argmin((xs - x) ** 2 + (ys - y) ** 2)]
    return Image.fromarray(out)


def render_sheet(name, spec):
    import kit
    from PIL import Image
    if spec.world:
        render_world(name, spec)
        return
    tilt = kit.CAMERA_TILT if spec.tilt is None else spec.tilt

    def set_up(**extra):
        kit.reset()
        kit.light_rig()
        made = importlib.import_module(spec.module).build(**spec.build, **extra)
        kit.camera(*spec.size, spec.scale, tilt=tilt, perspective=spec.lens)
        return made

    model = None if spec.ages else set_up()
    w, h = round(spec.size[0] * spec.scale), round(spec.size[1] * spec.scale)
    if spec.heights:
        kit.show_heights(HEIGHT_STEP, HEIGHT_MIDDLE)
        w, h = spec.heights[0] + 1, spec.heights[1] + 1
    count = spec.ages or spec.headings * spec.banks
    columns = min(spec.columns, count)
    sheet = Image.new("L" if spec.heights else "RGBA", (w * columns, h * -(-count // columns)))
    with tempfile.TemporaryDirectory() as tmp:
        frame = os.path.join(tmp, "frame.png")
        for i in range(count):
            b, k = divmod(i, spec.headings)
            heading = spec.facing + spec.sweep * k / (spec.headings if spec.loops else max(spec.headings - 1, 1))
            bank = 0.0 if spec.banks == 1 else spec.max_bank * (2.0 * b / (spec.banks - 1) - 1.0)
            if spec.ages:
                set_up(age=i / max(spec.ages - 1, 1))
            elif spec.tumble is not None:
                kit.pose(model, spec.tumble, spec.tumble, pitch=heading)
            elif spec.roll:
                kit.pose(model, 0.0, heading)
            elif count > 1 or heading or model.size != 1.0:
                kit.pose(model, kit.heading_for(heading, tilt) if spec.exact else heading, bank)
            kit.render(frame, spec.samples)
            with Image.open(frame) as img:
                done = sample_heights(img, spec.heights) if spec.heights else bloom(img.convert("RGBA"), spec.bloom, 1.6 * spec.scale)
            sheet.paste(done, (i % columns * w, i // columns * h))
    os.makedirs(OUT, exist_ok=True)
    (sheet if spec.heights else pack(sheet)).save(os.path.join(OUT, name + ".png"), optimize=True)


def write_manifest():
    with open(os.path.join(OUT, "models.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write("# name, frame width and height in pixels, pixels a unit, columns, headings, sweep, banks\n")
        for name, s in SHEETS.items():
            turns = s.ages or s.headings
            count = turns * s.banks
            w, h = (c + 1 for c in s.heights) if s.heights else (round(c * s.scale) for c in s.size)
            f.write("%s %d %d %g %d %d %g %d\n" % (name, w, h, s.scale,
                                                  min(s.columns, count), turns, s.sweep, s.banks))


def main():
    names = sys.argv[1:] or list(SHEETS)
    for name in names:
        render_sheet(name, SHEETS[name])
        print("rendered", name, flush=True)
    write_manifest()


if __name__ == "__main__":
    main()
