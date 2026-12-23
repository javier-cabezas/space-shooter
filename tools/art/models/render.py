#!/usr/bin/env python3
"""Renders the game's 3D models into sheets of frames, assets/baked/models/<name>.png, and writes
models.txt, which tells the game how each sheet is laid out.

    pip install bpy pillow imagequant          (Blender as a Python module; Python must match its version)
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


SHEETS = {
    "station_perch": Sheet("perch", (372, 92), samples=128),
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
    ("lancer", "enemies", dict(kind="lancer"), 74),
    ("lancer_sweeper", "enemies", dict(kind="lancer", fit="sweeper"), 74),
):
    SHEETS[name] = Sheet(module, (size, size), build=build, headings=32, facing=180, samples=40)
SHEETS["mine"] = Sheet("enemies", (32, 32), build=dict(kind="mine"), facing=180, samples=128)

# The player's homing missile, and what flies off a wreck or a broken asteroid, tumbling.
SHEETS["missile"] = Sheet("missile", (26, 26), headings=32, samples=64, scale=4)
for piece, lean in (("plate", 25.0), ("wing", -35.0), ("strut", 40.0), ("rock", 15.0)):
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
        # In the hangar: seen from the front, lower down, swaying to be looked at.
        SHEETS["show_" + name] = Sheet(ship, (round(76 * room), round(48 * room)), build=look, headings=25, sweep=76.0, loops=False,
                                       facing=112.0, tilt=58, lens=round(138 * room),
                                       scale=5, columns=5, exact=False, samples=48)
        # On the loadout screen: as in flight, but close up.
        SHEETS["top_" + name] = Sheet(ship, (64, tall), build=look, scale=6, samples=128)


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


def render_sheet(name, spec):
    import kit
    from PIL import Image
    kit.reset()
    kit.light_rig()
    model = importlib.import_module(spec.module).build(**spec.build)
    tilt = kit.CAMERA_TILT if spec.tilt is None else spec.tilt
    kit.camera(*spec.size, spec.scale, tilt=tilt, perspective=spec.lens)
    w, h = round(spec.size[0] * spec.scale), round(spec.size[1] * spec.scale)
    count = spec.headings * spec.banks
    columns = min(spec.columns, count)
    sheet = Image.new("RGBA", (w * columns, h * -(-count // columns)))
    with tempfile.TemporaryDirectory() as tmp:
        frame = os.path.join(tmp, "frame.png")
        for i in range(count):
            b, k = divmod(i, spec.headings)
            heading = spec.facing + spec.sweep * k / (spec.headings if spec.loops else max(spec.headings - 1, 1))
            bank = 0.0 if spec.banks == 1 else spec.max_bank * (2.0 * b / (spec.banks - 1) - 1.0)
            if spec.tumble is not None:
                kit.pose(model, spec.tumble, spec.tumble, pitch=heading)
            else:
                kit.pose(model, kit.heading_for(heading, tilt) if spec.exact else heading, bank)
            kit.render(frame, spec.samples)
            with Image.open(frame) as img:
                done = bloom(img.convert("RGBA"), spec.bloom, 1.6 * spec.scale)
            sheet.paste(done, (i % columns * w, i // columns * h))
    os.makedirs(OUT, exist_ok=True)
    pack(sheet).save(os.path.join(OUT, name + ".png"), optimize=True)


def write_manifest():
    with open(os.path.join(OUT, "models.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write("# name, frame width and height in pixels, pixels a unit, columns, headings, sweep, banks\n")
        for name, s in SHEETS.items():
            count = s.headings * s.banks
            f.write("%s %d %d %g %d %d %g %d\n" % (name, round(s.size[0] * s.scale), round(s.size[1] * s.scale), s.scale,
                                                  min(s.columns, count), s.headings, s.sweep, s.banks))


def main():
    names = sys.argv[1:] or list(SHEETS)
    for name in names:
        render_sheet(name, SHEETS[name])
        print("rendered", name, flush=True)
    write_manifest()


if __name__ == "__main__":
    main()
