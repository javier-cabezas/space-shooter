#!/usr/bin/env python3
"""New enemies for the roadmap (splitter, sower, warden, lancer) in the locked round 2 style.

Defines the four hulls and their effect sprites with the same part lists and realistic
renderer as the existing enemies (gen_round1.sprite + gen_round2.real_sprite), and writes a
review sheet: each enemy large with its effects, then all of them at game size beside the
current enemies on the real backdrop.

    python3 tools/art/gen_enemies.py [out_dir]      (default docs/design/enemies)

Importing this module registers the sprites, so export_game_art.py can pick them up later.
"""

import importlib.util
import math
import os
import random
import sys

_here = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("gen_round2", os.path.join(_here, "gen_round2.py"))
r2 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(r2)
r1 = r2.r1
hexc, mix, mul = r2.hexc, r2.mix, r2.mul

# Enemies point down the screen, towards the player, like the dart and the fighter.

# Splitter: two dart-like halves clamped round a hot seam; destroyed, it breaks into two darts.
r1.sprite("splitter", 56, 58,
          dict(hull=(92, 112, 104), hull2=(54, 68, 64), accent=(196, 150, 70), seam=(255, 176, 70),
               metal=(150, 154, 150), line=(16, 20, 18)),
          [("poly", [(27, 57), (18, 30), (2, 8), (4, 2), (16, 8), (27, 6)], "hull"),
           ("poly", [(29, 57), (38, 30), (54, 8), (52, 2), (40, 8), (29, 6)], "hull2"),
           ("poly", [(8, 6), (16, 9), (15, 13), (7, 10)], "accent"),
           ("poly", [(48, 6), (40, 9), (41, 13), (49, 10)], "accent"),
           ("line", (28, 8, 28, 54, 1.6), "seam"),
           ("line", (14, 22, 42, 22, 3.2), "metal"), ("line", (19, 36, 37, 36, 3.2), "metal"),
           ("glow", (28, 29, 4.2), "seam")],
          "Splitter: breaks into two darts")

# Sower: a wide, low minelayer that crosses sideways; mine racks under the wings.
r1.sprite("sower", 64, 36,
          dict(hull=(112, 124, 78), hull2=(66, 74, 44), accent=(176, 210, 92), lamp=(196, 255, 110),
               pod=(84, 88, 80), core=(255, 90, 60), line=(18, 22, 12)),
          [("poly", [(1, 22), (6, 10), (20, 6), (44, 6), (58, 10), (63, 22), (54, 18), (10, 18)], "hull2"),
           ("ell", (32, 14, 17, 9), "hull"),
           *[("poly", [(x - 3, 19), (x + 3, 19), (x + 2.4, 27), (x - 2.4, 27)], "pod") for x in (13, 22, 42, 51)],
           *[("glow", (x, 25, 1.3), "core") for x in (13, 22, 42, 51)],
           ("poly", [(26, 4), (38, 4), (36, 9), (28, 9)], "accent"),
           ("line", (6, 16, 58, 16, 0.8), "line"),
           ("glow", (32, 16, 3.4), "lamp"),
           ("glow", (4, 16, 1.6), "lamp"), ("glow", (60, 16, 1.6), "lamp")],
          "Sower: lays mines that burst")

# Sower's mine: a spiked sphere with a blinking core.
r1.sprite("mine", 18, 18,
          dict(hull=(96, 100, 92), metal=(150, 152, 146), core=(255, 90, 60)),
          [*[("line", (9 + math.cos(a) * 5, 9 + math.sin(a) * 5, 9 + math.cos(a) * 8.4, 9 + math.sin(a) * 8.4, 1.6),
              "metal") for a in (math.radians(d) for d in range(0, 360, 45))],
           ("circ", (9, 9, 5.6), "hull"),
           ("glow", (9, 9, 2.4), "core")],
          "Mine: blinks, then bursts into a ring")

# Warden: a heavy shield carrier with a front emitter dish that projects an arc.
r1.sprite("warden", 54, 48,
          dict(hull=(86, 108, 140), hull2=(50, 64, 86), accent=(214, 170, 70), dish=(70, 210, 255),
               metal=(140, 146, 158), line=(14, 18, 26)),
          [("poly", [(27, 1), (44, 6), (53, 20), (46, 34), (34, 40), (20, 40), (8, 34), (1, 20), (10, 6)], "hull2"),
           ("poly", [(27, 5), (40, 9), (46, 20), (40, 31), (27, 36), (14, 31), (8, 20), (14, 9)], "hull"),
           ("poly", [(26, 6), (28, 6), (29, 30), (25, 30)], "accent"),
           ("line", (4, 14, 4, 28, 2.6), "metal"), ("line", (50, 14, 50, 28, 2.6), "metal"),
           ("glow", (4, 29, 1.5), "dish"), ("glow", (50, 29, 1.5), "dish"),
           ("ell", (27, 41, 11, 5), "metal"),
           ("glow", (27, 41, 4.4), "dish")],
          "Warden: shields what's behind it")

# Lancer: a long needle that parks, aims and fires a beam straight down.
r1.sprite("lancer", 32, 60,
          dict(hull=(128, 48, 58), hull2=(70, 26, 34), accent=(220, 214, 206), muzzle=(255, 70, 70),
               metal=(150, 140, 142), line=(24, 8, 10)),
          [("poly", [(16, 2), (24, 10), (30, 26), (22, 30), (19, 44), (13, 44), (10, 30), (2, 26), (8, 10)], "hull2"),
           ("poly", [(16, 4), (21, 11), (23, 26), (16, 32), (9, 26), (11, 11)], "hull"),
           ("poly", [(4, 24), (10, 22), (10, 27), (4, 27)], "accent"),
           ("poly", [(28, 24), (22, 22), (22, 27), (28, 27)], "accent"),
           ("line", (16, 30, 16, 57, 3.4), "metal"),
           ("line", (12, 40, 20, 40, 1.4), "line"),
           ("glow", (16, 57, 2.6), "muzzle"),
           ("glow", (16, 16, 2.8), "muzzle")],
          "Lancer: aims, then fires a beam")

NEW_ENEMIES = ["splitter", "sower", "warden", "lancer"]


# ----------------------------------------------------------------- effects (drawn, not hulls)


def fx_shield_arc(svg, cx, cy, w=96, h=30):
    """The warden's shield: a bright arc in front of it (below, towards the player)."""
    gid = svg.uid("sh")
    svg.defs.append('<radialGradient id="%s" cx="0.5" cy="0" r="1" gradientUnits="objectBoundingBox">'
                    '<stop offset="0.55" stop-color="#46d2ff" stop-opacity="0"/>'
                    '<stop offset="0.86" stop-color="#46d2ff" stop-opacity="0.28"/>'
                    '<stop offset="0.97" stop-color="#d8f6ff" stop-opacity="0.9"/>'
                    '<stop offset="1" stop-color="#d8f6ff" stop-opacity="0"/></radialGradient>' % gid)
    x0, x1 = cx - w / 2, cx + w / 2
    d = "M%g %g Q%g %g %g %g L%g %g Q%g %g %g %g Z" % (
        x0, cy, cx, cy + h * 2, x1, cy, x1 - 6, cy - 2, cx, cy + h * 1.6, x0 + 6, cy - 2)
    hexes = []
    rng = random.Random(7)
    for i in range(9):
        t = (i + 0.5) / 9
        x = x0 + w * t
        y = cy + (1 - (2 * t - 1) ** 2) * h * 0.95
        hexes.append('<circle cx="%g" cy="%g" r="%g" fill="#e8fbff" fill-opacity="%.2f"/>'
                     % (x, y, 1.1 + rng.uniform(0, 0.6), rng.uniform(0.35, 0.8)))
    return ('<path d="%s" fill="url(#%s)"/><path d="M%g %g Q%g %g %g %g" fill="none" stroke="#bff0ff" '
            'stroke-opacity="0.85" stroke-width="1.2"/>%s'
            % (d, gid, x0 + 3, cy, cx, cy + h * 1.9, x1 - 3, cy, "".join(hexes)))


def fx_aim_line(svg, x, y0, y1):
    """The lancer's warning: a thin dashed red line down the beam's path."""
    return ('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#ff4a3a" stroke-opacity="0.35" stroke-width="3"/>'
            '<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#ffb0a0" stroke-width="0.8" stroke-dasharray="6 4"/>'
            % (x, y0, x, y1, x, y0, x, y1))


def fx_beam(svg, x, y0, y1, w=14):
    """The lancer's beam: a hot white core in a red sheath."""
    gid = svg.uid("bm")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#ff2a20" '
                    'stop-opacity="0"/><stop offset="0.3" stop-color="#ff4a30" stop-opacity="0.75"/>'
                    '<stop offset="0.5" stop-color="#fff2e8"/><stop offset="0.7" stop-color="#ff4a30" '
                    'stop-opacity="0.75"/><stop offset="1" stop-color="#ff2a20" stop-opacity="0"/></linearGradient>'
                    % gid)
    return ('<rect x="%g" y="%g" width="%g" height="%g" fill="url(#%s)"/>'
            '<rect x="%g" y="%g" width="2.4" height="%g" fill="#ffffff"/>'
            % (x - w / 2, y0, w, y1 - y0, gid, x - 1.2, y0, y1 - y0))


def fx_mine_burst(svg, cx, cy, r=26):
    """A mine bursting: a flash and the ring of six shots it fires."""
    out = [r2.fx_explosion(svg, random.Random(3), cx, cy, 9)]
    for i in range(6):
        a = math.radians(i * 60 + 30)
        out.append(r2.fx_orb(svg, cx + math.cos(a) * r, cy + math.sin(a) * r))
    return "".join(out)


def fx_seam_crack(svg, cx, cy):
    """The splitter breaking: the seam blows open and the two halves spin apart as darts."""
    out = [r2.fx_explosion(svg, random.Random(5), cx, cy, 12)]
    return "".join(out)


# ----------------------------------------------------------------- review sheet

FONT = 'font-family="Rajdhani, Barlow, DejaVu Sans, Segoe UI, sans-serif" font-weight="700"'


def label(x, y, text, size=15, fill="#e8dcc8", anchor="middle"):
    return '<text x="%g" y="%g" font-size="%g" fill="%s" text-anchor="%s" %s>%s</text>' % (
        x, y, size, fill, anchor, FONT, text)


def sheet():
    W, H = 1500, 1160
    svg = r2.Svg()
    fx = r2.common_defs(svg)
    # The game's own backdrop behind everything, scaled to fill.
    bg = r2.Svg()
    r2.space_backdrop(svg, W, H, random.Random(3), with_planet=False)
    svg.add('<rect width="%d" height="%d" fill="#000000" fill-opacity="0.35"/>' % (W, H))
    put = lambda n, x, y, k=1.0, rot=0: svg.add(r2.place(r2.real_sprite(svg, n, fx), n, x, y, k, rot))

    svg.add(label(W / 2, 46, "NEW ENEMIES  -  ROUND 2 STYLE, FOR A QUICK LOOK", 26))
    cols = [190, 560, 930, 1300]
    k = 3.2
    top = 90
    # Large views with their effects.
    # Splitter
    x = cols[0]
    put("splitter", x, top + 120, k)
    svg.add(label(x, top + 250, "SPLITTER", 20))
    svg.add(label(x, top + 272, "heavy and slow; breaks into two darts", 13, "#b8ae9e"))
    svg.add(fx_seam_crack(svg, x - 40, top + 360))
    put("dart", x - 70, top + 350, 1.6, -28)
    put("dart", x - 10, top + 352, 1.6, 26)
    svg.add(label(x + 70, top + 360, "destroyed:", 13, "#b8ae9e", "start"))
    svg.add(label(x + 70, top + 378, "two darts", 13, "#b8ae9e", "start"))
    # Sower
    x = cols[1]
    put("sower", x, top + 110, k)
    svg.add(label(x, top + 250, "SOWER", 20))
    svg.add(label(x, top + 272, "crosses sideways, drops mines", 13, "#b8ae9e"))
    put("mine", x - 70, top + 350, 2.4)
    svg.add(label(x - 70, top + 400, "mine", 13, "#b8ae9e"))
    svg.add(fx_mine_burst(svg, x + 60, top + 350, 34))
    svg.add(label(x + 60, top + 400, "burst: ring of six", 13, "#b8ae9e"))
    # Warden
    x = cols[2]
    put("warden", x, top + 100, k)
    svg.add('<g transform="translate(%g %g) scale(%g)">%s</g>' % (x, top + 100 + 24 * k - 6, k * 0.6,
                                                                  fx_shield_arc(svg, 0, 0)))
    svg.add(label(x, top + 250, "WARDEN", 20))
    svg.add(label(x, top + 272, "its shield blocks shots for it and what's behind", 13, "#b8ae9e"))
    # Lancer
    x = cols[3]
    put("lancer", x - 60, top + 120, k * 0.9)
    svg.add(label(x - 60, top + 250, "LANCER", 20))
    svg.add(label(x, top + 272, "aims (thin line), then fires a beam", 13, "#b8ae9e"))
    put("lancer", x + 40, top + 50, 1.6)
    svg.add(fx_aim_line(svg, x + 40, top + 98, top + 220))
    put("lancer", x + 110, top + 50, 1.6)
    svg.add(fx_beam(svg, x + 110, top + 98, top + 220, 16))

    # Game size: on the field with the existing enemies, as the player sees them (1x).
    gy = 560
    svg.add('<line x1="60" y1="%g" x2="%g" y2="%g" stroke="#5a5a66" stroke-width="1"/>' % (gy - 30, W - 60, gy - 30))
    svg.add(label(W / 2, gy, "AT GAME SIZE, WITH TODAY'S ENEMIES (2x ZOOM OF THE 600x900 FIELD)", 16))
    z = 2.0
    row = gy + 120
    xs = [120, 230, 330, 440]
    for n, xx in zip(["drone", "dart", "fighter", "tank"], xs):
        put(n, xx, row, z)
        svg.add(label(xx, row + 80, n.upper(), 13, "#8c8478"))
    xs2 = [620, 780, 940, 1080]
    for n, xx in zip(NEW_ENEMIES, xs2):
        put(n, xx, row, z)
        svg.add(label(xx, row + 80, n.upper(), 13, "#e8dcc8"))
    # A small moment from play: a warden screen, a sower run with mines, a lancer aiming.
    sy = row + 200
    svg.add('<line x1="60" y1="%g" x2="%g" y2="%g" stroke="#5a5a66" stroke-width="1"/>' % (sy - 70, W - 60, sy - 70))
    svg.add(label(W / 2, sy - 40, "IN PLAY: A WARDEN SCREEN, A SOWER RUN, LANCERS AIMING AND FIRING", 14, "#b8ae9e"))
    for dx, dy in [(-40, 0), (40, 0), (-40, 70), (40, 70)]:
        put("drone", 300 + dx, sy + dy, z * 0.85)
    put("warden", 300, sy + 150, z)
    svg.add('<g transform="translate(%g %g) scale(%g)">%s</g>' % (300, sy + 150 + 24 * z - 4, z * 0.75,
                                                                  fx_shield_arc(svg, 0, 0)))
    put("sower", 700, sy + 20, z)
    for mx, my in [(640, sy + 90), (600, sy + 130)]:
        put("mine", mx, my, z)
    svg.add(fx_mine_burst(svg, 560, sy + 170, 52))
    put("lancer", 1080, sy + 30, z)
    svg.add(fx_aim_line(svg, 1080, sy + 90, sy + 260))
    put("lancer", 1220, sy + 30, z)
    svg.add(fx_beam(svg, 1220, sy + 90, sy + 260, 26))
    return svg.doc(W, H)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(_here, "../../docs/design/enemies")
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "new_enemies.svg"), "w", encoding="utf-8") as f:
        f.write(sheet())
    for name in NEW_ENEMIES + ["mine"]:
        with open(os.path.join(out, name + ".svg"), "w", encoding="utf-8") as f:
            f.write(r2.sprite_file(name, 3))
    print("wrote new enemy art to", os.path.abspath(out))


if __name__ == "__main__":
    main()
