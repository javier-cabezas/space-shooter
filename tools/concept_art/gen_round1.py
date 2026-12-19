#!/usr/bin/env python3
"""Phase 0, round 1 concept art generator.

Every sprite is defined once as simple vector geometry (polygons, ellipses,
circles, lines) and then rendered in three candidate art directions:

  neon     - glowing line art on near-black space
  painted  - shaded hard-surface hulls with gradients and panel lines
  pixel    - 16-bit style pixel art rasterised from the same geometry

Output: standalone SVG files under docs/design/round1/<style>/ plus one
in-game scene mock-up per style. Pure Python 3, no dependencies.

    python3 tools/concept_art/gen_round1.py [out_dir]
"""

import colorsys
import math
import os
import random
import sys

# ----------------------------------------------------------------- colour


def hexc(c):
    return "#%02x%02x%02x" % tuple(max(0, min(255, int(round(v)))) for v in c)


def mul(c, k):
    return tuple(max(0, min(255, v * k)) for v in c)


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def neon(c):
    r, g, b = (v / 255 for v in c)
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    r, g, b = colorsys.hsv_to_rgb(h, min(1, s * 0.9 + 0.25), 1.0)
    return (r * 255, g * 255, b * 255)


# ----------------------------------------------------------------- geometry
# Part: (kind, geometry, role).  kinds: poly, ell (cx,cy,rx,ry), circ (cx,cy,r),
# line (x1,y1,x2,y2,w), glow (cx,cy,r).  Roles index the sprite's palette.
# Roles whose name starts with "hull" are shaded / outlined as body panels.


def sym(points, cx):
    """Mirror a half outline (listed top to bottom on the left) around cx."""
    right = [(2 * cx - x, y) for x, y in reversed(points)]
    return points + right


SPRITES = {}


def sprite(name, w, h, palette, parts, label):
    SPRITES[name] = dict(w=w, h=h, palette=palette, parts=parts, label=label)


# Player hull A: "Lance" interceptor
sprite("player_lance", 44, 52,
       dict(hull=(120, 140, 175), hull2=(70, 84, 112), accent=(40, 200, 255), glass=(60, 200, 255),
            metal=(205, 215, 230), engine=(255, 160, 60), line=(30, 36, 52)),
       [("poly", sym([(22, 1), (17, 14), (15, 26), (2, 37), (1, 45), (14, 43), (17, 49)], 22), "hull"),
        ("poly", [(22, 6), (25, 15), (27, 27), (22, 44)], "hull2"),
        ("poly", [(3, 40), (14, 33), (14, 37), (4, 44)], "accent"),
        ("poly", [(41, 40), (30, 33), (30, 37), (40, 44)], "accent"),
        ("line", (8, 29, 8, 39, 2), "metal"), ("line", (36, 29, 36, 39, 2), "metal"),
        ("ell", (22, 20, 4.5, 7.5), "glass"),
        ("line", (15, 31, 29, 31, 0.8), "line"),
        ("glow", (19, 49, 2.5), "engine"), ("glow", (25, 49, 2.5), "engine")],
       "A1 Lance: fast interceptor")

# Player hull B: "Aegis" heavy gunship (twin pods)
sprite("player_aegis", 52, 50,
       dict(hull=(150, 150, 165), hull2=(90, 92, 108), accent=(255, 170, 50), glass=(80, 220, 200),
            metal=(220, 220, 228), engine=(255, 150, 60), line=(34, 34, 44)),
       [("poly", [(8, 12), (14, 8), (16, 14), (16, 44), (12, 49), (6, 44), (5, 20)], "hull"),
        ("poly", [(44, 12), (38, 8), (36, 14), (36, 44), (40, 49), (46, 44), (47, 20)], "hull2"),
        ("poly", sym([(26, 3), (20, 12), (17, 24), (16, 34), (19, 44), (22, 47)], 26), "hull"),
        ("poly", [(26, 6), (31, 13), (34, 25), (34, 34), (26, 44)], "hull2"),
        ("poly", [(16, 26), (36, 26), (36, 32), (16, 32)], "accent"),
        ("line", (10, 4, 10, 14, 2.4), "metal"), ("line", (42, 4, 42, 14, 2.4), "metal"),
        ("ell", (26, 17, 4, 6), "glass"),
        ("glow", (11, 49, 2.8), "engine"), ("glow", (41, 49, 2.8), "engine"), ("glow", (26, 47, 2.4), "engine")],
       "A2 Aegis: armoured gunship")

# Player hull C: "Wisp" agile delta
sprite("player_wisp", 48, 44,
       dict(hull=(235, 235, 245), hull2=(150, 155, 180), accent=(140, 90, 255), glass=(255, 120, 200),
            metal=(250, 250, 255), engine=(140, 200, 255), line=(40, 36, 60)),
       [("poly", sym([(24, 1), (20, 12), (12, 24), (1, 38), (3, 41), (14, 37), (18, 42)], 24), "hull"),
        ("poly", [(24, 5), (28, 13), (36, 24), (46, 38), (34, 37), (30, 42), (24, 40)], "hull2"),
        ("poly", [(4, 37), (12, 30), (14, 33), (6, 39)], "accent"),
        ("poly", [(44, 37), (36, 30), (34, 33), (42, 39)], "accent"),
        ("ell", (24, 19, 3.6, 7), "glass"),
        ("line", (24, 28, 24, 38, 1), "metal"),
        ("glow", (21, 42, 2.2), "engine"), ("glow", (27, 42, 2.2), "engine")],
       "A3 Wisp: agile delta wing")

sprite("drone", 36, 36,
       dict(hull=(205, 70, 85), hull2=(130, 32, 48), eye=(255, 70, 60), metal=(255, 210, 190), line=(40, 8, 15)),
       [*[("poly", [(18 + math.cos(a) * 17, 18 + math.sin(a) * 17),
                    (18 + math.cos(a + 0.35) * 11, 18 + math.sin(a + 0.35) * 11),
                    (18 + math.cos(a - 0.35) * 11, 18 + math.sin(a - 0.35) * 11)], "hull2")
          for a in (math.radians(d) for d in range(0, 360, 60))],
        ("circ", (18, 18, 12.5), "hull"),
        ("circ", (18, 18, 6.5), "line"),
        ("glow", (18, 18, 4.5), "eye")],
       "Drone: swarms in waves")

sprite("fighter", 42, 40,
       dict(hull=(140, 85, 200), hull2=(80, 44, 125), accent=(255, 70, 200), glass=(255, 110, 225), line=(30, 15, 50)),
       [("poly", [(21, 39), (15, 24), (2, 10), (2, 2), (13, 8), (21, 4), (29, 8), (40, 2), (40, 10), (27, 24)], "hull"),
        ("poly", [(21, 4), (29, 8), (40, 2), (40, 10), (27, 24), (21, 39)], "hull2"),
        ("poly", [(4, 4), (12, 9), (12, 12), (4, 8)], "accent"),
        ("poly", [(38, 4), (30, 9), (30, 12), (38, 8)], "accent"),
        ("ell", (21, 20, 3.5, 5.5), "glass")],
       "Fighter: strafes and aims")

sprite("dart", 28, 40,
       dict(hull=(250, 200, 70), hull2=(195, 125, 25), accent=(255, 80, 30), line=(80, 45, 5)),
       [("poly", [(14, 39), (8, 15), (1, 1), (14, 8), (27, 1), (20, 15)], "hull"),
        ("poly", [(14, 8), (27, 1), (20, 15), (14, 39)], "hull2"),
        ("poly", [(11, 12), (17, 12), (14, 22)], "accent")],
       "Dart: locks on and dives")

_hex = [(33 + math.cos(math.radians(a)) * 30, 29 + math.sin(math.radians(a)) * 26) for a in range(30, 390, 60)]
_hex_in = [(33 + math.cos(math.radians(a)) * 22, 29 + math.sin(math.radians(a)) * 18.5) for a in range(30, 390, 60)]
sprite("tank", 66, 58,
       dict(hull=(125, 132, 142), hull2=(78, 84, 92), accent=(235, 125, 35), eye=(255, 150, 50), metal=(60, 64, 70),
            line=(25, 28, 32)),
       [("poly", _hex, "hull2"), ("poly", _hex_in, "hull"),
        *[("circ", (33 + math.cos(math.radians(a)) * 21, 29 + math.sin(math.radians(a)) * 18, 5.5), "accent")
          for a in (90, 210, 330)],
        *[("line", (33 + math.cos(math.radians(a)) * 21, 29 + math.sin(math.radians(a)) * 18 + 2,
                    33 + math.cos(math.radians(a)) * 21, 29 + math.sin(math.radians(a)) * 18 + 9, 3), "metal")
          for a in (90, 210, 330)],
        ("circ", (33, 27, 8.5), "line"), ("glow", (33, 27, 6), "eye")],
       "Heavy: slow, fires spreads")

_bc = 95
sprite("boss", 190, 124,
       dict(hull=(150, 64, 108), hull2=(82, 32, 60), accent=(120, 255, 255), eye=(255, 50, 70),
            metal=(110, 110, 122), engine=(255, 110, 70), line=(30, 8, 20)),
       [("poly", [(_bc - 30, 30), (6, 18), (2, 60), (14, 92), (_bc - 40, 76)], "hull2"),
        ("poly", [(_bc + 30, 30), (184, 18), (188, 60), (176, 92), (_bc + 40, 76)], "hull2"),
        ("line", (22, 70, 22, 100, 8), "metal"), ("line", (168, 70, 168, 100, 8), "metal"),
        ("glow", (22, 101, 3.5), "engine"), ("glow", (168, 101, 3.5), "engine"),
        ("ell", (_bc, 56, 56, 50), "hull"),
        ("poly", [(_bc - 34, 84), (_bc + 34, 84), (_bc + 20, 120), (_bc, 112), (_bc - 20, 120)], "hull2"),
        *[("line", (_bc + i * 13, 16, _bc + i * 15, 96, 1), "line") for i in (-3, -2, -1, 1, 2, 3)],
        ("circ", (_bc, 58, 22), "line"), ("glow", (_bc, 58, 17), "eye"),
        *[("circ", (x, 28 + abs(x - _bc) * 0.12, 2), "accent") for x in range(18, 180, 16)]],
       "Boss: the Matriarch carrier")

# Power-up icons. Each is a capsule ring in its colour + a white glyph.
POWERUPS = [
    ("weapon", "WEAPON", (255, 150, 40)), ("heal", "REPAIR", (70, 235, 110)),
    ("speed", "THRUST", (70, 160, 255)), ("rapid", "RAPID", (255, 230, 60)),
    ("shield", "SHIELD", (90, 240, 255)), ("missile", "MISSILE", (200, 110, 255)),
    ("bomb", "BOMB", (255, 70, 70)), ("life", "1UP", (255, 120, 200)),
]


def glyph(kind):
    c = 15
    if kind == "weapon":
        return [("line", (c - 4, 22, c - 6, 9, 2.2), "g"), ("line", (c, 22, c, 7, 2.2), "g"),
                ("line", (c + 4, 22, c + 6, 9, 2.2), "g")]
    if kind == "heal":
        return [("poly", [(12.5, 8), (17.5, 8), (17.5, 12.5), (22, 12.5), (22, 17.5), (17.5, 17.5), (17.5, 22),
                          (12.5, 22), (12.5, 17.5), (8, 17.5), (8, 12.5), (12.5, 12.5)], "g")]
    if kind == "speed":
        return [("poly", [(8, 15), (15, 8), (22, 15), (19, 17), (15, 13), (11, 17)], "g"),
                ("poly", [(8, 21), (15, 14), (22, 21), (19, 23), (15, 19), (11, 23)], "g")]
    if kind == "rapid":
        return [("poly", [(17, 6), (9, 16), (14, 16), (12, 24), (21, 13), (16, 13)], "g")]
    if kind == "shield":
        return [("poly", [(15, 7), (22, 10), (21, 17), (15, 24), (9, 17), (8, 10)], "g")]
    if kind == "missile":
        return [("poly", [(15, 6), (18, 11), (18, 20), (12, 20), (12, 11)], "g"),
                ("poly", [(12, 16), (9, 23), (12, 21)], "g"), ("poly", [(18, 16), (21, 23), (18, 21)], "g")]
    if kind == "bomb":
        return [("circ", (14, 17, 6.5), "g"), ("line", (18, 12, 21, 8, 2), "g"), ("circ", (22, 7, 2), "spark")]
    if kind == "life":
        return [("circ", (11.5, 12.5, 4), "g"), ("circ", (18.5, 12.5, 4), "g"),
                ("poly", [(7.4, 14), (22.6, 14), (15, 23)], "g")]
    return []


for _k, _label, _col in POWERUPS:
    sprite("pu_" + _k, 30, 30, dict(ring=_col, core=mul(_col, 0.33), g=(255, 255, 255), spark=(255, 220, 120)),
           [("circ", (15, 15, 14), "ring"), ("circ", (15, 15, 11.5), "core"), *glyph(_k)], _label)


# ----------------------------------------------------------------- SVG helpers


class Svg:
    def __init__(self):
        self.defs = []
        self.body = []
        self._id = 0

    def uid(self, prefix):
        self._id += 1
        return "%s%d" % (prefix, self._id)

    def add(self, s):
        self.body.append(s)

    def doc(self, w, h, vb=None, extra=""):
        vb = vb or "0 0 %g %g" % (w, h)
        defs = "<defs>%s</defs>" % "".join(self.defs) if self.defs else ""
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%g" height="%g" viewBox="%s" %s>%s%s</svg>\n'
                % (w, h, vb, extra, defs, "".join(self.body)))


def pts_str(pts, ox=0, oy=0, k=1):
    return " ".join("%.2f,%.2f" % (ox + x * k, oy + y * k) for x, y in pts)


def shape(kind, g, attrs):
    if kind == "poly":
        return '<polygon points="%s" %s/>' % (pts_str(g), attrs)
    if kind == "ell":
        return '<ellipse cx="%g" cy="%g" rx="%g" ry="%g" %s/>' % (*g, attrs)
    if kind in ("circ", "glow"):
        return '<circle cx="%g" cy="%g" r="%g" %s/>' % (*g, attrs)
    if kind == "line":
        x1, y1, x2, y2, w = g
        return ('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke-width="%g" stroke-linecap="round" %s/>'
                % (x1, y1, x2, y2, w, attrs))
    raise ValueError(kind)


def bbox(kind, g):
    if kind == "poly":
        xs = [p[0] for p in g]
        ys = [p[1] for p in g]
        return min(xs), min(ys), max(xs), max(ys)
    if kind == "ell":
        return g[0] - g[2], g[1] - g[3], g[0] + g[2], g[1] + g[3]
    if kind in ("circ", "glow"):
        return g[0] - g[2], g[1] - g[2], g[0] + g[2], g[1] + g[2]
    x1, y1, x2, y2, w = g
    return min(x1, x2) - w, min(y1, y2) - w, max(x1, x2) + w, max(y1, y2) + w


# ----------------------------------------------------------------- painted


def painted_sprite(svg, name):
    sp = SPRITES[name]
    pal = sp["palette"]
    out = []
    for kind, g, role in sp["parts"]:
        base = pal[role]
        if kind == "glow":
            gid = svg.uid("pg")
            svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#fffbe8"/>'
                            '<stop offset="0.35" stop-color="%s"/><stop offset="1" stop-color="%s" stop-opacity="0"/>'
                            '</radialGradient>' % (gid, hexc(base), hexc(base)))
            cx, cy, r = g
            out.append('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>' % (cx, cy, r * 1.9, gid))
            continue
        if kind == "line":
            out.append(shape(kind, g, 'stroke="%s"' % hexc(base)))
            continue
        x0, y0, x1, y1 = bbox(kind, g)
        gid = svg.uid("pl")
        if role == "glass":
            svg.defs.append('<radialGradient id="%s" cx="0.35" cy="0.3" r="0.8"><stop offset="0" stop-color="#ffffff"/>'
                            '<stop offset="0.25" stop-color="%s"/><stop offset="1" stop-color="%s"/></radialGradient>'
                            % (gid, hexc(mix(base, (255, 255, 255), 0.4)), hexc(mul(base, 0.25))))
        else:
            svg.defs.append(
                '<linearGradient id="%s" gradientUnits="userSpaceOnUse" x1="%g" y1="%g" x2="%g" y2="%g">'
                '<stop offset="0" stop-color="%s"/><stop offset="0.55" stop-color="%s"/>'
                '<stop offset="1" stop-color="%s"/></linearGradient>'
                % (gid, x0, y0, x1, y1, hexc(mix(base, (255, 255, 255), 0.35)), hexc(base), hexc(mul(base, 0.5))))
        stroke = ""
        if role.startswith("hull") or role in ("ring", "core"):
            stroke = 'stroke="%s" stroke-width="0.7" stroke-linejoin="round"' % hexc(mul(base, 0.28))
        out.append(shape(kind, g, 'fill="url(#%s)" %s' % (gid, stroke)))
    # rim light: thin highlight on the left edge of the main hull
    first = next((p for p in sp["parts"] if p[2] == "hull" and p[0] == "poly"), None)
    if first:
        out.append(shape("poly", first[1], 'fill="none" stroke="#ffffff" stroke-opacity="0.18" stroke-width="0.6" '
                                           'stroke-dasharray="0.1 0"'))
    return "".join(out)


# ----------------------------------------------------------------- neon


def neon_filter(svg, std=1.2):
    fid = svg.uid("nf")
    svg.defs.append('<filter id="%s" x="-50%%" y="-50%%" width="200%%" height="200%%">'
                    '<feGaussianBlur in="SourceGraphic" stdDeviation="%g" result="b"/>'
                    '<feMerge><feMergeNode in="b"/><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge>'
                    '</filter>' % (fid, std))
    return fid


def neon_sprite(svg, name, fid=None):
    sp = SPRITES[name]
    pal = sp["palette"]
    out = []
    for kind, g, role in sp["parts"]:
        base = pal[role]
        col = hexc(neon(base)) if role not in ("g", "metal", "spark") else "#ffffff"
        if kind == "glow":
            out.append(shape("circ", g, 'fill="%s"' % col))
            out.append(shape("circ", (g[0], g[1], g[2] * 0.45), 'fill="#ffffff"'))
        elif kind == "line":
            out.append(shape(kind, (*g[:4], max(0.8, min(g[4], 1.4))), 'stroke="%s"' % col))
        elif role in ("g",):
            out.append(shape(kind, g, 'fill="none" stroke="#ffffff" stroke-width="1.5" stroke-linejoin="round"'))
        elif role == "core":
            out.append(shape(kind, g, 'fill="%s" fill-opacity="0.15" stroke="none"' % hexc(neon(pal["ring"]))))
        else:
            w = 1.5 if role.startswith("hull") or role == "ring" else 1.0
            out.append(shape(kind, g, 'fill="%s" fill-opacity="0.10" stroke="%s" stroke-width="%g" '
                                      'stroke-linejoin="round"' % (col, col, w)))
    fid = fid or neon_filter(svg)
    return '<g filter="url(#%s)">%s</g>' % (fid, "".join(out))


# ----------------------------------------------------------------- pixel


def point_in_poly(x, y, pts):
    inside = False
    n = len(pts)
    j = n - 1
    for i in range(n):
        xi, yi = pts[i]
        xj, yj = pts[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi + 1e-12) + xi:
            inside = not inside
        j = i
    return inside


def seg_dist(px, py, x1, y1, x2, y2):
    dx, dy = x2 - x1, y2 - y1
    l2 = dx * dx + dy * dy
    t = 0 if l2 == 0 else max(0, min(1, ((px - x1) * dx + (py - y1) * dy) / l2))
    return math.hypot(px - (x1 + t * dx), py - (y1 + t * dy))


def inside(kind, g, x, y):
    if kind == "poly":
        return point_in_poly(x, y, g)
    if kind == "ell":
        return ((x - g[0]) / g[2]) ** 2 + ((y - g[1]) / g[3]) ** 2 <= 1
    if kind in ("circ", "glow"):
        return (x - g[0]) ** 2 + (y - g[1]) ** 2 <= g[2] ** 2
    if kind == "line":
        return seg_dist(x, y, *g[:4]) <= max(g[4], 1.0) / 2
    return False


def rasterize(name, scale=0.5):
    """Rasterise a sprite to a grid of hex colours (None = transparent)."""
    sp = SPRITES[name]
    pal = sp["palette"]
    W = max(1, int(math.ceil(sp["w"] * scale))) + 2
    H = max(1, int(math.ceil(sp["h"] * scale))) + 2
    grid = [[None] * W for _ in range(H)]
    for kind, g, role in sp["parts"]:
        base = pal[role]
        x0, y0, x1, y1 = bbox(kind, g)
        for py in range(H):
            for px in range(W):
                sx = (px - 1 + 0.5) / scale
                sy = (py - 1 + 0.5) / scale
                if not (x0 - 1 <= sx <= x1 + 1 and y0 - 1 <= sy <= y1 + 1):
                    continue
                if not inside(kind, g, sx, sy):
                    continue
                if kind == "glow":
                    d = math.hypot(sx - g[0], sy - g[1]) / max(g[2], 0.01)
                    c = (255, 250, 220) if d < 0.5 else base
                elif role in ("g", "spark", "metal", "line"):
                    c = base
                elif role == "glass":
                    c = (255, 255, 255) if sx < g[0] - g[2] * 0.2 and sy < g[1] - g[3] * 0.3 else (
                        mix(base, (255, 255, 255), 0.2) if sx < g[0] else mul(base, 0.6))
                else:
                    fx = (sx - x0) / max(1e-6, x1 - x0)
                    if fx < 0.35:
                        c = mix(base, (255, 255, 255), 0.28)
                    elif fx < 0.75:
                        c = base
                    else:
                        c = mul(base, 0.62)
                grid[py][px] = hexc(c)
    # dark outline around the silhouette
    outline = hexc(pal.get("line", (20, 16, 30)))
    for py in range(H):
        for px in range(W):
            if grid[py][px] is None:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    qx, qy = px + dx, py + dy
                    if 0 <= qx < W and 0 <= qy < H and grid[qy][qx] not in (None, "OUT"):
                        grid[py][px] = "OUT"
                        break
    for py in range(H):
        for px in range(W):
            if grid[py][px] == "OUT":
                grid[py][px] = outline
    return grid


def grid_rects(grid, ox, oy, px):
    """Emit merged horizontal runs of equal colour as <rect>s."""
    out = []
    for y, row in enumerate(grid):
        x = 0
        n = len(row)
        while x < n:
            c = row[x]
            if c is None:
                x += 1
                continue
            x2 = x + 1
            while x2 < n and row[x2] == c:
                x2 += 1
            out.append('<rect x="%g" y="%g" width="%g" height="%g" fill="%s"/>'
                       % (ox + x * px, oy + y * px, (x2 - x) * px, px, c))
            x = x2
    return "".join(out)


def pixel_sprite(name, px=2, scale=0.5):
    """Pixel sprite drawn in its own design-unit frame (same size as other styles)."""
    grid = rasterize(name, scale)
    # grid has a 1-pixel border; shift so the sprite lines up with design units
    return '<g shape-rendering="crispEdges">%s</g>' % grid_rects(grid, -px, -px, px)


# 3x5 bitmap font for the pixel HUD
FONT = {
    "0": "111101101101111", "1": "010110010010111", "2": "111001111100111", "3": "111001111001111",
    "4": "101101111001001", "5": "111100111001111", "6": "111100111101111", "7": "111001010010010",
    "8": "111101111101111", "9": "111101111001111", "A": "010101111101101", "B": "110101110101110",
    "C": "011100100100011", "D": "110101101101110", "E": "111100110100111", "F": "111100110100100",
    "H": "101101111101101", "I": "111010010010111", "L": "100100100100111", "M": "101111111101101",
    "N": "110101101101101", "O": "010101101101010", "P": "110101110100100", "R": "110101110101101",
    "S": "011100010001110", "T": "111010010010010", "U": "101101101101111", "V": "101101101101010",
    "W": "101101111111101", "X": "101101010101101", "Y": "101101010010010", "G": "011100101101011",
    "K": "101101110101101", " ": "000000000000000", ":": "000010000010000", "-": "000000111000000",
}


def pixel_text(text, x, y, px, color):
    out = []
    for i, ch in enumerate(text.upper()):
        bits = FONT.get(ch, FONT[" "])
        for b in range(15):
            if bits[b] == "1":
                out.append('<rect x="%g" y="%g" width="%g" height="%g" fill="%s"/>'
                           % (x + (i * 4 + b % 3) * px, y + (b // 3) * px, px, px, color))
    return '<g shape-rendering="crispEdges">%s</g>' % "".join(out)


# ----------------------------------------------------------------- sprite sheet files


def place(svg_body, name, cx, cy, k=1.0):
    sp = SPRITES[name]
    return '<g transform="translate(%g %g) scale(%g)">%s</g>' % (cx - sp["w"] * k / 2, cy - sp["h"] * k / 2, k,
                                                                 svg_body)


def render(style, svg, name):
    if style == "painted":
        return painted_sprite(svg, name)
    if style == "neon":
        return neon_sprite(svg, name)
    return pixel_sprite(name)


def single_file(style, name, k, pad=4):
    sp = SPRITES[name]
    svg = Svg()
    body = render(style, svg, name)
    w, h = sp["w"] * k + pad * 2, sp["h"] * k + pad * 2
    svg.add('<g transform="translate(%g %g) scale(%g)">%s</g>' % (pad, pad, k, body))
    extra = 'shape-rendering="crispEdges"' if style == "pixel" else ""
    return svg.doc(w, h, extra=extra)


# ----------------------------------------------------------------- scenes


def scene(style, seed=7):
    rng = random.Random(seed)
    W, H = 480, 720
    svg = Svg()
    if style == "painted":
        scene_bg_painted(svg, rng, W, H)
    elif style == "neon":
        scene_bg_neon(svg, rng, W, H)
    else:
        scene_bg_pixel(svg, rng, W, H)

    def put(name, x, y, k=1.0):
        svg.add(place(render(style, svg, name), name, x, y, k))

    def laser(x, y):
        if style == "painted":
            svg.add('<ellipse cx="%g" cy="%g" rx="3.4" ry="11" fill="#38a8ff" fill-opacity="0.45"/>'
                    '<ellipse cx="%g" cy="%g" rx="1.6" ry="9" fill="#e8fbff"/>' % (x, y, x, y))
        elif style == "neon":
            svg.add('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#7ff6ff" stroke-width="2.2" '
                    'stroke-linecap="round" filter="url(#%s)"/>' % (x, y - 10, x, y + 10, scene.nf))
        else:
            svg.add('<g shape-rendering="crispEdges"><rect x="%g" y="%g" width="4" height="16" fill="#38c8ff"/>'
                    '<rect x="%g" y="%g" width="2" height="12" fill="#ffffff"/></g>' % (x - 2, y - 8, x - 1, y - 6))

    def orb(x, y, big=False):
        r = 6 if big else 4.5
        col = (255, 140, 40) if big else (255, 60, 170)
        if style == "painted":
            gid = svg.uid("ob")
            svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#ffffff"/>'
                            '<stop offset="0.4" stop-color="%s"/><stop offset="1" stop-color="%s" stop-opacity="0"/>'
                            '</radialGradient>' % (gid, hexc(col), hexc(col)))
            svg.add('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>' % (x, y, r * 1.8, gid))
        elif style == "neon":
            svg.add('<circle cx="%g" cy="%g" r="%g" fill="none" stroke="%s" stroke-width="1.6" filter="url(#%s)"/>'
                    '<circle cx="%g" cy="%g" r="1.6" fill="#ffffff"/>' % (x, y, r, hexc(neon(col)), scene.nf, x, y))
        else:
            s = 2
            cells = ["0110", "1221", "1221", "0110"] if not big else ["001100", "012210", "122221", "122221",
                                                                      "012210", "001100"]
            cmap = {"1": hexc(col), "2": "#ffffff"}
            out = []
            n = len(cells)
            for j, row in enumerate(cells):
                for i, ch in enumerate(row):
                    if ch != "0":
                        out.append('<rect x="%g" y="%g" width="%d" height="%d" fill="%s"/>'
                                   % (x - n + i * s, y - n + j * s, s, s, cmap[ch]))
            svg.add('<g shape-rendering="crispEdges">%s</g>' % "".join(out))

    def flame(x, y, k=1.0):
        if style == "painted":
            gid = svg.uid("fl")
            svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff6d0"/>'
                            '<stop offset="0.35" stop-color="#ffb347"/><stop offset="1" stop-color="#ff5a1e" '
                            'stop-opacity="0"/></linearGradient>' % gid)
            svg.add('<path d="M%g %g q4 %g 0 %g q-4 %g 0 %g z" fill="url(#%s)"/>'
                    % (x - 3.5 * k, y, 8 * k, 18 * k, -10 * k, -18 * k, gid))
            svg.add('<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="url(#%s)"/>' % (x, y + 7 * k, 3.6 * k, 10 * k, gid))
        elif style == "neon":
            svg.add('<path d="M%g %g L%g %g L%g %g" fill="none" stroke="#ffb15a" stroke-width="1.5" '
                    'stroke-linejoin="round" filter="url(#%s)"/>' % (x - 3, y, x, y + 14 * k, x + 3, y, scene.nf))
        else:
            svg.add('<g shape-rendering="crispEdges"><rect x="%g" y="%g" width="4" height="4" fill="#fff6d0"/>'
                    '<rect x="%g" y="%g" width="4" height="4" fill="#ffb347"/>'
                    '<rect x="%g" y="%g" width="2" height="4" fill="#ff5a1e"/></g>'
                    % (x - 2, y, x - 2, y + 4, x - 1, y + 8))

    def explosion(x, y, r):
        if style == "painted":
            gid = svg.uid("ex")
            svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#ffffff"/>'
                            '<stop offset="0.25" stop-color="#ffe38a"/><stop offset="0.6" stop-color="#ff7a2a" '
                            'stop-opacity="0.85"/><stop offset="1" stop-color="#b0201a" stop-opacity="0"/>'
                            '</radialGradient>' % gid)
            for i in range(7):
                a = rng.uniform(0, 6.28)
                d = rng.uniform(0, r * 0.6)
                svg.add('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>'
                        % (x + math.cos(a) * d, y + math.sin(a) * d, rng.uniform(r * 0.35, r * 0.7), gid))
            svg.add('<circle cx="%g" cy="%g" r="%g" fill="none" stroke="#ffd27a" stroke-opacity="0.6" '
                    'stroke-width="2"/>' % (x, y, r * 1.25))
            for i in range(14):
                a = rng.uniform(0, 6.28)
                d = rng.uniform(r * 0.8, r * 1.8)
                svg.add('<circle cx="%g" cy="%g" r="%g" fill="#fff2c0"/>'
                        % (x + math.cos(a) * d, y + math.sin(a) * d, rng.uniform(0.8, 1.8)))
        elif style == "neon":
            out = []
            for i in range(16):
                a = i / 16 * 6.283 + rng.uniform(-0.1, 0.1)
                d0, d1 = r * rng.uniform(0.3, 0.5), r * rng.uniform(0.9, 1.5)
                out.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="%s" stroke-width="1.6" '
                           'stroke-linecap="round"/>' % (x + math.cos(a) * d0, y + math.sin(a) * d0,
                                                         x + math.cos(a) * d1, y + math.sin(a) * d1,
                                                         rng.choice(["#ffd25a", "#ff7a3a", "#ffffff"])))
            out.append('<circle cx="%g" cy="%g" r="%g" fill="none" stroke="#ffb24a" stroke-width="2"/>' % (x, y, r * 0.8))
            svg.add('<g filter="url(#%s)">%s</g>' % (scene.nf, "".join(out)))
        else:
            out = []
            for py in range(-int(r), int(r) + 1, 2):
                for px in range(-int(r), int(r) + 1, 2):
                    d = math.hypot(px, py) / r + rng.uniform(-0.18, 0.18)
                    if d < 1:
                        c = "#ffffff" if d < 0.3 else "#ffe38a" if d < 0.55 else "#ff7a2a" if d < 0.8 else "#b0201a"
                        out.append('<rect x="%g" y="%g" width="2" height="2" fill="%s"/>' % (x + px, y + py, c))
            svg.add('<g shape-rendering="crispEdges">%s</g>' % "".join(out))

    def halo(x, y, col):
        if style == "pixel":
            return
        gid = svg.uid("ha")
        svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="%s" stop-opacity="0.7"/>'
                        '<stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>'
                        % (gid, hexc(col), hexc(col)))
        svg.add('<circle cx="%g" cy="%g" r="26" fill="url(#%s)"/>' % (x, y, gid))

    scene.nf = neon_filter(svg, 1.4)

    # enemies
    put("tank", 240, 70)
    for i, (dx, dy) in enumerate([(-80, 0), (-40, 22), (0, 44), (40, 22), (80, 0)]):
        put("drone", 240 + dx, 170 + dy)
    put("fighter", 100, 290)
    put("fighter", 385, 255)
    put("dart", 312, 400)
    # enemy fire
    for x, y in [(110, 330), (122, 362), (134, 395), (380, 300), (360, 335), (340, 372), (300, 500), (180, 470)]:
        orb(x, y)
    for x, y in [(205, 120), (240, 128), (275, 120)]:
        orb(x, y, True)
    explosion(160, 230, 22)
    # power-up
    halo(345, 520, (255, 150, 40))
    put("pu_weapon", 345, 520)
    # player + lasers
    px, py = 225, 610
    for yy in (560, 505, 450):
        laser(px - 7, yy)
        laser(px + 7, yy)
    laser(px, 535 - 12)
    laser(px, 470 - 12)
    flame(px - 3, py + 24)
    flame(px + 3, py + 24)
    put("player_lance", px, py)
    hud(svg, style, W, H)
    extra = 'shape-rendering="auto"'
    return svg.doc(W, H, extra=extra)


def scene_bg_painted(svg, rng, W, H):
    gid = svg.uid("bg")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0b0820"/>'
                    '<stop offset="1" stop-color="#050611"/></linearGradient>' % gid)
    svg.add('<rect width="%d" height="%d" fill="url(#%s)"/>' % (W, H, gid))
    blur = svg.uid("bl")
    svg.defs.append('<filter id="%s" x="-50%%" y="-50%%" width="200%%" height="200%%">'
                    '<feGaussianBlur stdDeviation="38"/></filter>' % blur)
    neb = []
    for _ in range(14):
        col = rng.choice([(110, 40, 150), (40, 70, 170), (160, 50, 110), (30, 120, 150)])
        neb.append('<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="%s" fill-opacity="%g"/>'
                   % (rng.uniform(0, W), rng.uniform(0, H), rng.uniform(60, 160), rng.uniform(40, 120),
                      hexc(col), rng.uniform(0.25, 0.5)))
    svg.add('<g filter="url(#%s)">%s</g>' % (blur, "".join(neb)))
    # turbulence texture for dust
    tid = svg.uid("tu")
    svg.defs.append('<filter id="%s"><feTurbulence type="fractalNoise" baseFrequency="0.012 0.02" numOctaves="4" '
                    'seed="3"/><feColorMatrix values="0 0 0 0 0.55  0 0 0 0 0.35  0 0 0 0 0.75  0 0 0 0.55 -0.18"/>'
                    '</filter>' % tid)
    svg.add('<rect width="%d" height="%d" filter="url(#%s)" opacity="0.55"/>' % (W, H, tid))
    stars = []
    for _ in range(170):
        r = rng.choice([0.5, 0.6, 0.8, 1.0, 1.3])
        stars.append('<circle cx="%g" cy="%g" r="%g" fill="#ffffff" fill-opacity="%g"/>'
                     % (rng.uniform(0, W), rng.uniform(0, H), r, rng.uniform(0.35, 1)))
    svg.add("".join(stars))
    # planet
    pg, sh = svg.uid("pp"), svg.uid("ps")
    svg.defs.append('<radialGradient id="%s" cx="0.35" cy="0.35" r="0.75"><stop offset="0" stop-color="#e0a070"/>'
                    '<stop offset="0.6" stop-color="#9a5838"/><stop offset="1" stop-color="#2a1208"/></radialGradient>' % pg)
    svg.defs.append('<clipPath id="%s"><circle cx="420" cy="430" r="92"/></clipPath>' % sh)
    svg.add('<circle cx="420" cy="430" r="98" fill="#ff9a60" fill-opacity="0.12"/>')
    svg.add('<circle cx="420" cy="430" r="92" fill="url(#%s)"/>' % pg)
    bands = "".join('<ellipse cx="420" cy="%g" rx="110" ry="%g" fill="#f0c090" fill-opacity="0.18"/>'
                    % (360 + i * 22 + rng.uniform(-4, 4), rng.uniform(2, 6)) for i in range(7))
    term = svg.uid("pt")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="1" y2="1"><stop offset="0.35" stop-color="#05030a" '
                    'stop-opacity="0"/><stop offset="0.8" stop-color="#05030a" stop-opacity="0.85"/></linearGradient>'
                    % term)
    svg.add('<g clip-path="url(#%s)">%s<rect x="328" y="338" width="184" height="184" fill="url(#%s)"/></g>'
            % (sh, bands, term))


def scene_bg_neon(svg, rng, W, H):
    svg.add('<rect width="%d" height="%d" fill="#04030c"/>' % (W, H))
    grid = []
    for x in range(0, W + 1, 40):
        grid.append('<line x1="%d" y1="0" x2="%d" y2="%d"/>' % (x, x, H))
    for y in range(20, H, 40):
        grid.append('<line x1="0" y1="%d" x2="%d" y2="%d"/>' % (y, W, y))
    svg.add('<g stroke="#3a2a8a" stroke-opacity="0.35" stroke-width="1">%s</g>' % "".join(grid))
    stars = []
    for _ in range(90):
        x, y = rng.uniform(0, W), rng.uniform(0, H)
        ln = rng.choice([0, 0, 0, 3, 6])
        stars.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#bfe8ff" stroke-opacity="%g" stroke-width="1" '
                     'stroke-linecap="round"/>' % (x, y, x, y + ln + 0.01, rng.uniform(0.3, 0.9)))
    svg.add("".join(stars))
    nf = neon_filter(svg, 2.0)
    planet = ['<circle cx="400" cy="440" r="80"/>']
    for k in (0.25, 0.55, 0.85):
        planet.append('<ellipse cx="400" cy="440" rx="80" ry="%g"/>' % (80 * k))
    for k in (0.35, 0.75):
        planet.append('<ellipse cx="400" cy="440" rx="%g" ry="80"/>' % (80 * k))
    planet.append('<ellipse cx="400" cy="440" rx="130" ry="22" transform="rotate(-18 400 440)"/>')
    svg.add('<g fill="none" stroke="#b04aff" stroke-opacity="0.55" stroke-width="1.2" filter="url(#%s)">%s</g>'
            % (nf, "".join(planet)))


def scene_bg_pixel(svg, rng, W, H):
    svg.add('<rect width="%d" height="%d" fill="#0a0a22"/>' % (W, H))
    cell = 4
    cols, rows = W // cell, H // cell
    # smooth value noise from a few random blobs
    blobs = [(rng.uniform(0, cols), rng.uniform(0, rows), rng.uniform(15, 45), rng.uniform(0.5, 1.0)) for _ in range(9)]
    bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
    palette = ["#0a0a22", "#1a1446", "#2e1a5e", "#4a2470"]
    grid = []
    for j in range(rows):
        row = []
        for i in range(cols):
            v = 0
            for bx, by, br, bs in blobs:
                d2 = ((i - bx) ** 2 + (j - by) ** 2) / (br * br)
                v += bs * math.exp(-d2)
            v = min(0.999, v * 0.9)
            t = (bayer[j % 4][i % 4] + 0.5) / 16
            level = int(v * 3 + t)
            level = max(0, min(3, level))
            row.append(None if level == 0 else palette[level])
        grid.append(row)
    svg.add('<g shape-rendering="crispEdges">%s</g>' % grid_rects(grid, 0, 0, cell))
    stars = []
    for _ in range(110):
        x, y = rng.randrange(0, W // 2) * 2, rng.randrange(0, H // 2) * 2
        c = rng.choice(["#ffffff", "#9fd8ff", "#ffe9a0", "#6a6aa0"])
        stars.append('<rect x="%d" y="%d" width="2" height="2" fill="%s"/>' % (x, y, c))
    svg.add('<g shape-rendering="crispEdges">%s</g>' % "".join(stars))
    # pixel planet with dithered terminator
    out = []
    cx, cy, r = 410, 440, 84
    for py in range(-r, r + 1, 4):
        for px in range(-r, r + 1, 4):
            d = math.hypot(px, py)
            if d > r:
                continue
            band = int((py + r) / 18) % 2
            base = "#b06a40" if band else "#c88452"
            light = (px + 40) * 0.6 + (py + 30) * 0.4
            t = (bayer[(py // 4) % 4][(px // 4) % 4] + 0.5) / 16
            if light / 70 > 0.55 + t:
                base = "#3a1c14"
            elif light / 70 > 0.25 + t:
                base = "#7a4428"
            if d > r - 4:
                base = "#ffbe86" if px + py < 0 else base
            out.append('<rect x="%d" y="%d" width="4" height="4" fill="%s"/>' % (cx + px, cy + py, base))
    svg.add('<g shape-rendering="crispEdges">%s</g>' % "".join(out))


def hud(svg, style, W, H):
    if style == "pixel":
        px = 2
        svg.add('<rect x="0" y="0" width="%d" height="26" fill="#000000" fill-opacity="0.55"/>' % W)
        svg.add(pixel_text("SCORE 0012450", 10, 8, px, "#ffffff"))
        svg.add(pixel_text("HI 0050000", 190, 8, px, "#ffe38a"))
        for i in range(3):
            svg.add('<g transform="translate(%d 4)">%s</g>' % (400 + i * 24, pixel_sprite("player_lance", 1, 0.4)))
        svg.add('<rect x="0" y="%d" width="%d" height="34" fill="#000000" fill-opacity="0.55"/>' % (H - 34, W))
        svg.add(pixel_text("HULL", 10, H - 24, px, "#9fd8ff"))
        svg.add('<g shape-rendering="crispEdges"><rect x="44" y="%d" width="124" height="14" fill="#1a1446"/>'
                '<rect x="46" y="%d" width="88" height="10" fill="#46e070"/>'
                '<rect x="46" y="%d" width="88" height="2" fill="#a8ffbe"/></g>' % (H - 26, H - 24, H - 24))
        svg.add(pixel_text("WPN", 186, H - 24, px, "#ffb04a"))
        for i in range(5):
            svg.add('<rect x="%d" y="%d" width="8" height="10" fill="%s" shape-rendering="crispEdges"/>'
                    % (214 + i * 11, H - 24, "#ffb04a" if i < 3 else "#3a2a20"))
        svg.add(pixel_text("RAPID", 290, H - 24, px, "#ffe63c"))
        svg.add('<rect x="332" y="%d" width="40" height="10" fill="#ffe63c" shape-rendering="crispEdges"/>' % (H - 24))
        for i in range(2):
            svg.add('<g transform="translate(%d %d) scale(0.6)">%s</g>' % (392 + i * 22, H - 30, pixel_sprite("pu_bomb")))
        return
    if style == "neon":
        nf = neon_filter(svg, 1.0)
        font = 'font-family="DejaVu Sans Mono, Consolas, monospace" font-weight="700"'
        svg.add('<g filter="url(#%s)">' % nf)
        svg.add('<text x="14" y="26" font-size="16" fill="#7ff6ff" %s>SCORE 0012450</text>' % font)
        svg.add('<text x="240" y="26" font-size="13" fill="#ff7ad9" text-anchor="middle" %s>HI 0050000</text>' % font)
        svg.add('<text x="14" y="%d" font-size="12" fill="#7ff6ff" %s>HULL</text>' % (H - 18, font))
        svg.add('<rect x="54" y="%d" width="120" height="10" fill="none" stroke="#7ff6ff" stroke-width="1.2"/>'
                '<rect x="56" y="%d" width="86" height="6" fill="#5aff9a"/>' % (H - 28, H - 26))
        svg.add('<text x="190" y="%d" font-size="12" fill="#ffb15a" %s>WPN</text>' % (H - 18, font))
        for i in range(5):
            svg.add('<rect x="%d" y="%d" width="8" height="10" fill="%s" stroke="#ffb15a" stroke-width="1"/>'
                    % (222 + i * 12, H - 28, "#ffb15a" if i < 3 else "none"))
        svg.add('<text x="300" y="%d" font-size="12" fill="#fff35a" %s>RAPID</text>' % (H - 18, font))
        svg.add('<rect x="346" y="%d" width="40" height="4" fill="#fff35a"/>' % (H - 24))
        svg.add('</g>')
        for i in range(3):
            svg.add(place(neon_sprite(svg, "player_lance"), "player_lance", 400 + i * 26, 22, 0.42))
        for i in range(2):
            svg.add(place(neon_sprite(svg, "pu_bomb"), "pu_bomb", 420 + i * 24, H - 22, 0.6))
        return
    # painted: brushed metal plates
    font = 'font-family="DejaVu Sans, Segoe UI, sans-serif" font-weight="700"'
    pg = svg.uid("hp")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#3a4458"/>'
                    '<stop offset="1" stop-color="#151a26"/></linearGradient>' % pg)
    svg.add('<path d="M0 0 H%d V30 H330 L316 40 H164 L150 30 H0 Z" fill="url(#%s)" fill-opacity="0.92" '
            'stroke="#6a7a96" stroke-width="1"/>' % (W, pg))
    svg.add('<text x="12" y="21" font-size="15" fill="#e8f0ff" %s>SCORE <tspan fill="#ffd27a">0012450</tspan></text>'
            % font)
    svg.add('<text x="240" y="33" font-size="11" fill="#9fb0d0" text-anchor="middle" %s>HI 0050000</text>' % font)
    for i in range(3):
        svg.add(place(painted_sprite(svg, "player_lance"), "player_lance", 400 + i * 26, 15, 0.42))
    svg.add('<path d="M0 %d H200 L214 %d H%d V%d H0 Z" fill="url(#%s)" fill-opacity="0.92" stroke="#6a7a96" '
            'stroke-width="1"/>' % (H - 36, H - 46, W, H, pg))
    svg.add('<text x="12" y="%d" font-size="12" fill="#9fb0d0" %s>HULL</text>' % (H - 14, font))
    hb = svg.uid("hb")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#a8ffbe"/>'
                    '<stop offset="1" stop-color="#1f9a48"/></linearGradient>' % hb)
    svg.add('<rect x="52" y="%d" width="124" height="12" rx="3" fill="#0b0f18" stroke="#6a7a96"/>'
            '<rect x="54" y="%d" width="88" height="8" rx="2" fill="url(#%s)"/>' % (H - 25, H - 23, hb))
    svg.add('<text x="216" y="%d" font-size="12" fill="#ffb04a" %s>WPN</text>' % (H - 14, font))
    for i in range(5):
        svg.add('<rect x="%d" y="%d" width="9" height="12" rx="2" fill="%s" stroke="#6a7a96"/>'
                % (258 + i * 12, H - 25, "#ffb04a" if i < 3 else "#20242e"))
    svg.add('<text x="330" y="%d" font-size="11" fill="#ffe63c" %s>RAPID</text>' % (H - 25, font))
    svg.add('<rect x="330" y="%d" width="56" height="4" rx="2" fill="#ffe63c"/>' % (H - 18))
    for i in range(2):
        svg.add(place(painted_sprite(svg, "pu_bomb"), "pu_bomb", 420 + i * 24, H - 18, 0.6))


# ----------------------------------------------------------------- main


STYLES = ["neon", "painted", "pixel"]

SHEET_SCALE = {"player_lance": 3, "player_aegis": 3, "player_wisp": 3, "drone": 3, "fighter": 3, "dart": 3,
               "tank": 2.2, "boss": 1.3}


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "../../docs/design/round1")
    for style in STYLES:
        d = os.path.join(out, style)
        os.makedirs(d, exist_ok=True)
        for name in SPRITES:
            k = SHEET_SCALE.get(name, 2.4)
            with open(os.path.join(d, name + ".svg"), "w") as f:
                f.write(single_file(style, name, k))
        with open(os.path.join(d, "scene.svg"), "w") as f:
            f.write(scene(style))
    print("wrote concept art to", os.path.abspath(out))


if __name__ == "__main__":
    main()
