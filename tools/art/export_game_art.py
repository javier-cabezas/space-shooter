#!/usr/bin/env python3
"""Export the locked art (round 2, painted realistic) as game-ready SVG sources.

Writes assets/src/sprites/*.svg (atlas sprites, drawn at 1x design size with
padding for glows) and assets/src/backgrounds/*.svg (large standalone layers).
bake.py then rasterises these with resvg and packs the atlas.

    python3 tools/art/export_game_art.py
"""

import glob
import importlib.util
import os
import random
import re

_here = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("gen_round2", os.path.join(_here, "gen_round2.py"))
r2 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(r2)
# The new enemies (splitter, sower, mine, warden, lancer) register into their own copy of round 2.
_spec = importlib.util.spec_from_file_location("gen_enemies", os.path.join(_here, "gen_enemies.py"))
ge = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(ge)
_spec = importlib.util.spec_from_file_location("gen_powerup_options", os.path.join(_here, "gen_powerup_options.py"))
pu = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(pu)
_spec = importlib.util.spec_from_file_location("gen_parts", os.path.join(_here, "gen_parts.py"))
gp = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(gp)
_spec = importlib.util.spec_from_file_location("gen_icon", os.path.join(_here, "gen_icon.py"))
gi = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(gi)
_spec = importlib.util.spec_from_file_location("gen_dock", os.path.join(_here, "gen_dock.py"))
gd = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(gd)

_spec = importlib.util.spec_from_file_location("gen_mission", os.path.join(_here, "gen_mission.py"))
gm = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(gm)
_spec = importlib.util.spec_from_file_location("gen_portraits", os.path.join(_here, "gen_portraits.py"))
gf = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(gf)

ROOT = os.path.normpath(os.path.join(_here, "..", ".."))
SRC_DIR = os.path.join(ROOT, "assets", "src")
SPRITES_DIR = os.path.join(SRC_DIR, "sprites")
BG_DIR = os.path.join(SRC_DIR, "backgrounds")



def field_size():
    """The playfield size in game units, read from src/game/field.hpp so the art matches the game."""
    with open(os.path.join(ROOT, "src", "game", "field.hpp"), encoding="utf-8") as f:
        text = f.read()
    size = [re.search(r"constexpr\s+float\s+kField%s\s*=\s*([0-9.]+)[fF]?" % axis, text) for axis in ("Width", "Height")]
    if not all(size):
        raise SystemExit("cannot find kFieldWidth and kFieldHeight in src/game/field.hpp")
    return tuple(round(float(m.group(1))) for m in size)


# Hangar paint schemes, in order after the factory finish (src/game/hangar.hpp kPaints):
# graphite, sand and ivory. Hull and panel tones plus the accent stripe; glass, metal and
# engines keep the hull's own colours, so each frame stays recognisable.
PAINTS = [
    dict(hull=(78, 82, 92), hull2=(48, 50, 58), accent=(206, 66, 54)),     # graphite
    dict(hull=(170, 152, 118), hull2=(116, 102, 76), accent=(44, 140, 128)),  # sand
    dict(hull=(226, 220, 204), hull2=(162, 154, 136), accent=(196, 148, 44)),  # ivory
]


# Padding (in design units) around each sprite so glows are not clipped.
PAD = {"boss": 10, "tank": 6}


def sprite_svg(name, mod=r2):
    """One sprite at design size. `mod` is the round 2 instance that holds it."""
    sp = mod.SPRITES[name]
    pad = PAD.get(name, 5)
    svg = mod.Svg()
    fx = mod.common_defs(svg)
    svg.add('<g transform="translate(%g %g)">%s</g>' % (pad, pad, mod.real_sprite(svg, name, fx)))
    return svg.doc(sp["w"] + 2 * pad, sp["h"] + 2 * pad)


def small_svg(w, h, draw):
    svg = r2.Svg()
    svg.add(draw(svg))
    return svg.doc(w, h)


GLOW_SVG = (
    '<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">'
    '<defs><radialGradient id="g"><stop offset="0" stop-color="#ffffff"/>'
    '<stop offset="0.25" stop-color="#ffffff" stop-opacity="0.95"/>'
    '<stop offset="0.55" stop-color="#ffffff" stop-opacity="0.35"/>'
    '<stop offset="1" stop-color="#ffffff" stop-opacity="0"/></radialGradient></defs>'
    '<circle cx="12" cy="12" r="12" fill="url(#g)"/></svg>'
)


def main():
    os.makedirs(SPRITES_DIR, exist_ok=True)
    os.makedirs(BG_DIR, exist_ok=True)

    def write(d, name, text):
        with open(os.path.join(d, name + ".svg"), "w", encoding="utf-8") as f:
            f.write(text)

    for name in r2.SPRITES:
        if not name.startswith("pu_"):  # power-ups come from the gyro style below
            write(SPRITES_DIR, name, sprite_svg(name))
    # Hangar paint schemes: each player hull repainted, same parts and details
    # (player_<hull>_p1 .. _p3; paint 0 is the factory finish above).
    # Clear the old ones first so a removed scheme leaves no stale sprite for bake.py's glob.
    for old in glob.glob(os.path.join(glob.escape(SPRITES_DIR), "player_*_p*.svg")):
        os.remove(old)
    for name in ("player_lance", "player_aegis", "player_wisp"):
        factory = dict(r2.SPRITES[name]["palette"])
        try:
            for i, scheme in enumerate(PAINTS, start=1):
                r2.SPRITES[name]["palette"] = dict(factory, **scheme)
                write(SPRITES_DIR, "%s_p%d" % (name, i), sprite_svg(name))
        finally:
            r2.SPRITES[name]["palette"] = factory
    # Power-ups (style C, gyro core): FRAMES animation frames per kind, plus a static HUD icon.
    # Clear the old ones first so a change to FRAMES leaves no stale frames for bake.py's glob.
    for old in glob.glob(os.path.join(glob.escape(SPRITES_DIR), "pu_*.svg")):
        os.remove(old)
    for kind, col in pu.KINDS:
        write(SPRITES_DIR, "pu_" + kind, pu.frame_gyro(kind, col, 0, icon=True))
        for f in range(pu.FRAMES):
            write(SPRITES_DIR, "pu_%s_%02d" % (kind, f), pu.frame_gyro(kind, col, f))
    # Ship part icons: one per part line and one stock icon per kind.
    for old in glob.glob(os.path.join(glob.escape(SPRITES_DIR), "part_*.svg")):
        os.remove(old)
    for name, text in gp.all_icons().items():
        write(SPRITES_DIR, name, text)
    # In-flight orbital docking beacons (normal trader stop and post-boss extraction stop).
    for old in glob.glob(os.path.join(glob.escape(SPRITES_DIR), "dock_beacon*.svg")):
        os.remove(old)
    for name, text in gd.all_dock_sprites().items():
        write(SPRITES_DIR, name, text)
    # What the campaign's missions put on the field: the station, the tabs and the bills.
    for name, text in gm.all_mission_sprites().items():
        write(SPRITES_DIR, name, text)
    # The people who talk before, during and after them.
    for old in glob.glob(os.path.join(glob.escape(SPRITES_DIR), "face_*.svg")):
        os.remove(old)
    for name, text in gf.all_portraits().items():
        write(SPRITES_DIR, name, text)
    for name in ge.NEW_ENEMIES + ["mine"]:
        write(SPRITES_DIR, name, sprite_svg(name, ge.r2))
    # projectiles and effects
    # The warden's shield arc, as wide as the game's arc (radius 56, 70 degrees either side of
    # straight down): its ends sit 19 below the warden and its middle 56 below.
    write(SPRITES_DIR, "fx_shield", small_svg(112, 44, lambda s: ge.fx_shield_arc(s, 56, 3, w=106, h=37)))
    # A slice of the lancer's beam, stretched down the screen by the renderer.
    write(SPRITES_DIR, "fx_beam", small_svg(20, 16, lambda s: ge.fx_beam(s, 10, 0, 16, w=20)))
    write(SPRITES_DIR, "fx_laser", small_svg(10, 28, lambda s: r2.fx_laser(s, 5, 14)))
    write(SPRITES_DIR, "fx_orb", small_svg(22, 22, lambda s: r2.fx_orb(s, 11, 11)))
    write(SPRITES_DIR, "fx_orb_big", small_svg(28, 28, lambda s: r2.fx_orb(s, 14, 14, True)))
    # Neutral white glow: the game tints it per use (player shots, explosions, sparks).
    write(SPRITES_DIR, "fx_glow", GLOW_SVG)
    write(SPRITES_DIR, "fx_flame", small_svg(12, 26, lambda s: r2.fx_flame(s, 6, 1)))
    write(SPRITES_DIR, "fx_flame_blue", small_svg(12, 26, lambda s: r2.fx_flame(s, 6, 1, col=(110, 170, 255))))
    # More engine trail colours for the hangar.
    write(SPRITES_DIR, "fx_flame_green", small_svg(12, 26, lambda s: r2.fx_flame(s, 6, 1, col=(110, 235, 130))))
    write(SPRITES_DIR, "fx_flame_violet", small_svg(12, 26, lambda s: r2.fx_flame(s, 6, 1, col=(190, 120, 255))))
    write(SPRITES_DIR, "asteroid_a", r2.asteroid_file(4, 64))
    write(SPRITES_DIR, "asteroid_b", r2.asteroid_file(9, 40))

    # standalone background layers, one field in size; star counts keep the original density
    fw, fh = field_size()
    density = fw * fh / (480 * 720)
    write(BG_DIR, "backdrop", r2.scene_backdrop_file(with_planet=False, W=fw, H=fh))
    write(BG_DIR, "stars_far", r2.star_tile(101, round(140 * density), (0.3, 0.8), (0.35, 0.8), W=fw, H=fh))
    write(BG_DIR, "stars_near", r2.star_tile(202, round(45 * density), (0.7, 1.5), (0.6, 1.0), W=fw, H=fh))
    write(BG_DIR, "comet", r2.comet_file())
    write(BG_DIR, "supernova", r2.supernova_file())
    for kind in ("gas", "terran", "ice", "volcanic", "moon"):
        write(BG_DIR, "planet_" + kind, r2.planet_file(kind))
    write(SRC_DIR, "icon", gi.icon_svg())
    print("exported game art to", os.path.relpath(SRC_DIR, os.getcwd()))


if __name__ == "__main__":
    main()
