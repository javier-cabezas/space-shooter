#!/usr/bin/env python3
"""Larger, animated power-ups: style C (gyro) is in the game, A and B were the other options.

Each style draws all eight power-ups as a looping animation of FRAMES frames,
rendered with resvg and packed into one sprite sheet per style:
row = power-up kind, column = frame.

    python3 tools/art/gen_powerup_options.py --resvg /opt/resvg/resvg --out /tmp/pu_options

Styles:
  A  medallion  a heavy painted-metal coin that spins in 3D, with a glint when face-on
  B  crystal    a faceted energy crystal turning in place, the glyph as a flickering hologram
  C  gyro       a plasma core inside two metal gimbal rings tumbling on different axes
"""

import argparse
import math
import os
import subprocess
import tempfile

FRAMES = 16
UNITS = 56  # frame size in game units; the pickup itself is about 44 across
SCALE = 2   # same as the atlas

KINDS = [
    ("weapon", (255, 150, 40)), ("heal", (70, 235, 110)), ("speed", (70, 160, 255)),
    ("rapid", (255, 230, 60)), ("shield", (90, 240, 255)), ("missile", (200, 110, 255)),
    ("bomb", (255, 70, 70)), ("life", (255, 120, 200)),
]


def hexc(c, k=1.0):
    return "#%02x%02x%02x" % tuple(max(0, min(255, int(v * k))) for v in c)


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def glyph(kind, fill="#ffffff", extra="", spark="#ffdc78"):
    """The power-up symbols on a 30-unit grid centred on (15, 15)."""
    c = 15
    s = []
    if kind == "weapon":
        for x0, x1 in ((c - 4, c - 6), (c, c), (c + 4, c + 6)):
            s.append('<line x1="%g" y1="22" x2="%g" y2="%g" stroke="%s" stroke-width="2.4" stroke-linecap="round"/>'
                     % (x0, x1, 9 if x0 != c else 7, fill))
    elif kind == "heal":
        s.append('<path d="M12.5 8h5v4.5H22v5h-4.5V22h-5v-4.5H8v-5h4.5z" fill="%s"/>' % fill)
    elif kind == "speed":
        s.append('<path d="M8 15l7-7 7 7-3 2-4-4-4 4z M8 21l7-7 7 7-3 2-4-4-4 4z" fill="%s"/>' % fill)
    elif kind == "rapid":
        s.append('<path d="M17 6l-8 10h5l-2 8 9-11h-5z" fill="%s"/>' % fill)
    elif kind == "shield":
        s.append('<path d="M15 7l7 3-1 7-6 7-6-7-1-7z" fill="%s"/>' % fill)
    elif kind == "missile":
        s.append('<path d="M15 6l3 5v9h-6v-9z M12 16l-3 7 3-2z M18 16l3 7-3-2z" fill="%s"/>' % fill)
    elif kind == "bomb":
        s.append('<circle cx="14" cy="17" r="6.5" fill="%s"/>' % fill)
        s.append('<line x1="18" y1="12" x2="21" y2="8" stroke="%s" stroke-width="2" stroke-linecap="round"/>' % fill)
        s.append('<circle cx="22" cy="7" r="2" fill="%s"/>' % spark)
    elif kind == "life":
        s.append('<path d="M15 23L7.6 14.6A4 4 0 1 1 15 10.2A4 4 0 1 1 22.4 14.6z" fill="%s"/>' % fill)
    return '<g %s>%s</g>' % (extra, "".join(s))


class Doc:
    def __init__(self):
        self.defs = []
        self.body = []
        self.n = 0

    def uid(self, p):
        self.n += 1
        return "%s%d" % (p, self.n)

    def lin(self, x1, y1, x2, y2, stops):
        i = self.uid("l")
        self.defs.append('<linearGradient id="%s" gradientUnits="userSpaceOnUse" x1="%g" y1="%g" x2="%g" y2="%g">%s'
                         '</linearGradient>' % (i, x1, y1, x2, y2, "".join(
                             '<stop offset="%g" stop-color="%s" stop-opacity="%g"/>' % s for s in stops)))
        return "url(#%s)" % i

    def rad(self, cx, cy, r, stops, fx=None, fy=None):
        i = self.uid("r")
        self.defs.append('<radialGradient id="%s" gradientUnits="userSpaceOnUse" cx="%g" cy="%g" r="%g" fx="%g" fy="%g">%s'
                         '</radialGradient>' % (i, cx, cy, r, cx if fx is None else fx, cy if fy is None else fy, "".join(
                             '<stop offset="%g" stop-color="%s" stop-opacity="%g"/>' % s for s in stops)))
        return "url(#%s)" % i

    def blur(self, sd):
        i = self.uid("b")
        self.defs.append('<filter id="%s" x="-100%%" y="-100%%" width="300%%" height="300%%">'
                         '<feGaussianBlur stdDeviation="%g"/></filter>' % (i, sd))
        return "url(#%s)" % i

    def grain(self, seed):
        i = self.uid("g")
        self.defs.append('<filter id="%s" x="0" y="0" width="100%%" height="100%%"><feTurbulence type="fractalNoise" '
                         'baseFrequency="0.9" numOctaves="2" seed="%d"/><feColorMatrix values="0 0 0 0 0  0 0 0 0 0  '
                         '0 0 0 0 0  0.35 0 0 0 -0.13"/></filter>' % (i, seed))
        return "url(#%s)" % i

    def svg(self, view=(0, 0, UNITS, UNITS)):
        x, y, w, h = view
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%g" height="%g" viewBox="%g %g %g %g"><defs>%s</defs>%s'
                '</svg>' % (w, h, x, y, w, h, "".join(self.defs), "".join(self.body)))


C = UNITS / 2


def halo(d, col, strength, r=26):
    d.body.append('<circle cx="%g" cy="%g" r="%g" fill="%s"/>' % (C, C, r, d.rad(C, C, r, [
        (0, hexc(col), 0.55 * strength), (0.45, hexc(col), 0.22 * strength), (1, hexc(col), 0)])))


def glint(d, x, y, size, alpha):
    if alpha <= 0.01:
        return
    g = d.blur(0.5)
    d.body.append('<g opacity="%g" filter="%s"><path d="M%g %gL%g %gL%g %gL%g %gZ M%g %gL%g %gL%g %gL%g %gZ" '
                  'fill="#fffaf0"/></g>' % (alpha, g,
                                            x, y - size, x + size * 0.12, y, x, y + size, x - size * 0.12, y,
                                            x - size, y, x, y - size * 0.12, x + size, y, x, y + size * 0.12))


# ----------------------------------------------------------------- A: medallion

def frame_medallion(kind, col, f):
    """A thick coin spinning about its vertical axis."""
    d = Doc()
    th = 2 * math.pi * f / FRAMES
    cs = math.cos(th)
    sn = math.sin(th)
    r = 20.0
    t = 5.0  # rim thickness
    face = abs(cs)
    halo(d, col, 0.8 + 0.4 * face, r=27)
    dark = mix(col, (20, 14, 10), 0.72)
    # Edge: the band between the two faces, seen as the coin turns.
    edge_w = t * abs(sn)
    side = 1 if sn >= 0 else -1
    rx = max(r * face, 0.6)
    edge = d.lin(C - rx - edge_w, 0, C + rx + edge_w, 0, [
        (0, hexc(dark, 0.7), 1), (0.5, hexc(mix(col, (255, 255, 255), 0.25)), 1), (1, hexc(dark, 0.6), 1)])
    # Back face ellipse shifted by the thickness, then the band, then the front face.
    bx = C - side * edge_w
    d.body.append('<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="%s"/>' % (bx, C, rx, r, edge))
    d.body.append('<rect x="%g" y="%g" width="%g" height="%g" fill="%s"/>' % (min(bx, C), C - r, abs(C - bx), 2 * r, edge))
    # Ridges on the rim (milled edge) when it shows.
    if edge_w > 0.8:
        lines = []
        for k in range(14):
            yy = C - r + (k + 0.5) * 2 * r / 14
            half = r * math.sqrt(max(0.0, 1 - ((yy - C) / r) ** 2))
            if half < 2:
                continue
            lines.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#000" stroke-opacity="0.25" stroke-width="0.5"/>'
                         % (min(bx, C), yy, max(bx, C), yy))
        d.body.append("".join(lines))
    # Front face: painted metal ring + dark core + glyph, squashed by the turn.
    light = 0.55 + 0.45 * face  # brightest face-on
    ring = d.lin(C - r, C - r, C + r, C + r, [
        (0, hexc(mix(col, (255, 255, 255), 0.35), light), 1), (0.45, hexc(col, light), 1),
        (1, hexc(col, 0.45 * light), 1)])
    core = d.rad(C - 4, C - 5, 18, [(0, hexc(mix(col, (0, 0, 0), 0.55), 1.2), 1), (1, hexc(dark, 0.6), 1)])
    gr = d.grain(f + 3)
    inner = []
    inner.append('<circle cx="%g" cy="%g" r="%g" fill="%s"/>' % (C, C, r, ring))
    inner.append('<circle cx="%g" cy="%g" r="%g" fill="none"/>' % (C, C, r))
    inner.append('<circle cx="%g" cy="%g" r="%g" fill="none" stroke="#000" stroke-opacity="0.45" stroke-width="0.7"/>' % (C, C, r - 0.4))
    inner.append('<circle cx="%g" cy="%g" r="%g" fill="%s"/>' % (C, C, r - 4.2, core))
    inner.append('<circle cx="%g" cy="%g" r="%g" fill="none" stroke="#fff" stroke-opacity="0.18" stroke-width="0.6"/>' % (C, C, r - 4.2))
    inner.append('<rect x="%g" y="%g" width="%g" height="%g" filter="%s" opacity="0.7"/>' % (C - r, C - r, 2 * r, 2 * r, gr))
    # Glyph, with a soft coloured glow under it.
    gl = d.blur(1.4)
    inner.append('<g transform="translate(%g %g) scale(1.15)" filter="%s" opacity="0.9">%s</g>'
                 % (C - 15 * 1.15, C - 15 * 1.15, gl, glyph(kind, hexc(col))))
    inner.append('<g transform="translate(%g %g) scale(1.15)">%s</g>' % (C - 15 * 1.15, C - 15 * 1.15, glyph(kind)))
    # Moving sheen across the face.
    sheen_x = C + sn * r * 0.8
    sh = d.lin(sheen_x - 8, C - r, sheen_x + 8, C + r, [(0, "#ffffff", 0), (0.5, "#ffffff", 0.35 * face), (1, "#ffffff", 0)])
    inner.append('<circle cx="%g" cy="%g" r="%g" fill="%s"/>' % (C, C, r, sh))
    cp = d.uid("cp")
    d.defs.append('<clipPath id="%s"><circle cx="%g" cy="%g" r="%g"/></clipPath>' % (cp, C, C, r))
    d.body.append('<g transform="translate(%g 0) scale(%g 1) translate(%g 0)"><g clip-path="url(#%s)">%s</g></g>'
                  % (C, max(face, 0.03), -C, cp, "".join(inner)))
    # Glint when the face turns towards the light.
    glint(d, C - 8 * face, C - 11, 9, max(0.0, (face - 0.92) / 0.08))
    return d.svg()


# ----------------------------------------------------------------- B: crystal

def frame_crystal(kind, col, f):
    """A hexagonal bipyramid of tinted crystal turning about its vertical axis."""
    d = Doc()
    th = 2 * math.pi * f / FRAMES / 3  # six-fold symmetric: a third of a turn loops
    halo(d, col, 0.8 + 0.2 * math.sin(2 * math.pi * f / FRAMES), r=27)
    # Light rays turning slowly behind it.
    rays = []
    for k in range(6):
        a = th * 1.5 + k * math.pi / 3
        x1, y1 = C + math.cos(a - 0.09) * 26, C + math.sin(a - 0.09) * 26
        x2, y2 = C + math.cos(a + 0.09) * 26, C + math.sin(a + 0.09) * 26
        rays.append('<path d="M%g %gL%g %gL%g %gZ" fill="%s" fill-opacity="0.22"/>' % (C, C, x1, y1, x2, y2, hexc(col)))
    d.body.append('<g filter="%s">%s</g>' % (d.blur(1.2), "".join(rays)))

    R, H, MID = 15.0, 23.0, 2.5  # radius, half height, a short prism band in the middle
    light = (-0.5, -0.6, 0.62)
    ln = math.sqrt(sum(v * v for v in light))
    light = tuple(v / ln for v in light)
    tilt = 0.32  # look down on it slightly

    def proj(p):
        x, y, z = p
        # rotate about y by th, then tilt about x
        x, z = x * math.cos(th) + z * math.sin(th), -x * math.sin(th) + z * math.cos(th)
        y, z = y * math.cos(tilt) - z * math.sin(tilt), y * math.sin(tilt) + z * math.cos(tilt)
        return (x, y, z)

    ring_top = [(R * math.cos(k * math.pi / 3), -MID, R * math.sin(k * math.pi / 3)) for k in range(6)]
    ring_bot = [(x, MID, z) for x, _, z in ring_top]
    top = (0.0, -H, 0.0)
    bot = (0.0, H, 0.0)
    faces = []
    for k in range(6):
        k2 = (k + 1) % 6
        faces.append([top, ring_top[k2], ring_top[k]])
        faces.append([ring_top[k], ring_top[k2], ring_bot[k2], ring_bot[k]])
        faces.append([bot, ring_bot[k], ring_bot[k2]])
    polys = []
    for fc in faces:
        pts = [proj(p) for p in fc]
        a = [pts[1][i] - pts[0][i] for i in range(3)]
        b = [pts[2][i] - pts[0][i] for i in range(3)]
        n = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
        nl = math.sqrt(sum(v * v for v in n)) or 1
        n = tuple(v / nl for v in n)
        depth = sum(p[2] for p in pts) / len(pts)
        polys.append((depth, n, pts))
    polys.sort(key=lambda t: t[0])  # far first
    out = []
    for depth, n, pts in polys:
        facing = n[2] < 0  # towards the viewer (viewer at -z)
        diff = max(0.0, -(n[0] * light[0] + n[1] * light[1] + n[2] * light[2]))
        if facing:
            c = mix(mix(col, (10, 10, 30), 0.55), mix(col, (255, 255, 255), 0.45), diff)
            op = 0.78
        else:
            c = mix(col, (0, 0, 0), 0.5)
            op = 0.45
        path = "M" + "L".join("%g %g" % (C + p[0], C + p[1]) for p in pts) + "Z"
        out.append('<path d="%s" fill="%s" fill-opacity="%g" stroke="%s" stroke-opacity="%g" stroke-width="0.6" '
                   'stroke-linejoin="round"/>' % (path, hexc(c), op, hexc(mix(col, (255, 255, 255), 0.6)),
                                                   0.7 if facing else 0.25))
        if facing and diff > 0.82:  # specular flash on the facet facing the light
            out.append('<path d="%s" fill="#ffffff" fill-opacity="%g"/>' % (path, (diff - 0.82) * 3.0))
    d.body.append("".join(out))
    # Inner core glow.
    d.body.append('<circle cx="%g" cy="%g" r="11" fill="%s"/>' % (C, C, d.rad(C, C, 11, [
        (0, "#ffffff", 0.75), (0.4, hexc(col), 0.5), (1, hexc(col), 0)])))
    # The glyph as a hologram: flicker, scanlines, chromatic edge.
    flick = 0.85 + 0.15 * math.sin(f * 2.7) * math.sin(f * 1.3)
    s = 0.95
    gx, gy = C - 15 * s, C - 15 * s
    d.body.append('<g transform="translate(%g %g) scale(%g)" filter="%s" opacity="%g">%s</g>'
                  % (gx - 0.6, gy, s, d.blur(0.9), 0.8 * flick, glyph(kind, hexc(col))))
    lines = "".join('<rect x="0" y="%g" width="30" height="0.7" fill="#000" fill-opacity="0.35"/>' % (y + (f % 3) * 0.5)
                    for y in range(6, 25, 2))
    mk = d.uid("m")
    d.defs.append('<mask id="%s"><rect width="30" height="30" fill="#fff"/>%s</mask>' % (mk, lines))
    d.body.append('<g transform="translate(%g %g) scale(%g)" opacity="%g"><g mask="url(#%s)">%s</g></g>'
                  % (gx, gy, s, flick, mk, glyph(kind, "#f4fbff")))
    glint(d, C - 6 + 4 * math.sin(th * 3), C - 15, 7, max(0.0, math.cos(th * 3 * 2)) ** 6)
    return d.svg()


# ----------------------------------------------------------------- C: gyro

ICON_UNITS = 30  # the static HUD icon: the core and symbol alone, without rings or halo


def frame_gyro(kind, col, f, icon=False):
    """A plasma core inside two tumbling gimbal rings (icon=True: the core and symbol alone)."""
    d = Doc()
    ph = 2 * math.pi * f / FRAMES
    if not icon:
        halo(d, col, 0.75 + 0.25 * math.sin(ph * 2), r=27)

    def ring_points(radius, axis_tilt, spin, n=48):
        pts = []
        for k in range(n + 1):
            a = 2 * math.pi * k / n
            x, y, z = radius * math.cos(a), radius * math.sin(a), 0.0
            # spin the ring about its own x axis, then tilt it about z
            y, z = y * math.cos(spin), y * math.sin(spin)
            x, y = x * math.cos(axis_tilt) - y * math.sin(axis_tilt), x * math.sin(axis_tilt) + y * math.cos(axis_tilt)
            pts.append((C + x, C + y, z))
        return pts

    rings = [] if icon else [ring_points(21.5, math.radians(-25), ph), ring_points(18.5, math.radians(55), -ph + 0.9)]
    metal = (200, 196, 188)

    def ring_segments(pts, front):
        """Continuous runs of the ring on one side of the core (back or front), as smooth paths."""
        runs, cur = [], []
        for k in range(len(pts) - 1):
            p, q = pts[k], pts[k + 1]
            # Within 1e-6 of the core's plane counts as front, so the face-on frames (0 and 8,
            # where sin(pi) is 1.2e-16 rather than 0) light the whole ring the same way.
            if ((p[2] + q[2]) / 2 <= 1e-6) == front:
                if not cur:
                    cur.append(p)
                cur.append(q)
            elif cur:
                runs.append(cur)
                cur = []
        if cur:
            runs.append(cur)
        out = []
        for run in runs:
            dpath = "M" + "L".join("%g %g" % (x, y) for x, y, _ in run)
            lit = 1.0 if front else 0.55
            out.append('<path d="%s" fill="none" stroke="%s" stroke-width="3.2" stroke-linecap="round" '
                       'stroke-linejoin="round"/>' % (dpath, hexc(metal, 0.32 * lit)))
            out.append('<path d="%s" fill="none" stroke="%s" stroke-width="2.2" stroke-linecap="round" '
                       'stroke-linejoin="round"/>' % (dpath, hexc(metal, 0.85 * lit)))
            out.append('<path d="%s" fill="none" stroke="%s" stroke-opacity="%g" stroke-width="0.9" '
                       'stroke-linecap="round" transform="translate(0 -0.6)"/>'
                       % (dpath, hexc(mix(col, (255, 255, 255), 0.55)), 0.9 if front else 0.4))
        return "".join(out)

    if not icon:
        d.body.append("".join(ring_segments(r, False) for r in rings))
    # Core: a plasma sphere with a swirl that turns.
    # A deep, glowing core: dark in the middle so the white symbol reads, bright at the rim.
    core = d.rad(C, C, 14, [(0, hexc(mix(col, (0, 0, 0), 0.8)), 1), (0.6, hexc(mix(col, (0, 0, 0), 0.6)), 1),
                            (0.88, hexc(col), 1), (1, hexc(mix(col, (255, 255, 255), 0.35)), 1)])
    d.body.append('<circle cx="%g" cy="%g" r="14" fill="%s"/>' % (C, C, core))
    d.body.append('<ellipse cx="%g" cy="%g" rx="5" ry="3.2" fill="#ffffff" fill-opacity="0.28" filter="%s"/>'
                  % (C - 5, C - 8, d.blur(1.0)))
    swirl = []
    for k in range(3):
        a = ph + k * 2 * math.pi / 3
        x1, y1 = C + math.cos(a) * 11, C + math.sin(a) * 11
        x2, y2 = C + math.cos(a + 2.2) * 6, C + math.sin(a + 2.2) * 6
        swirl.append('<path d="M%g %gQ%g %g %g %g" fill="none" stroke="%s" stroke-opacity="0.35" stroke-width="1.6" '
                     'stroke-linecap="round"/>' % (x1, y1, C + math.cos(a + 1.1) * 12, C + math.sin(a + 1.1) * 12, x2, y2,
                                                   hexc(col)))
    cp = d.uid("cp")
    d.defs.append('<clipPath id="%s"><circle cx="%g" cy="%g" r="14"/></clipPath>' % (cp, C, C))
    d.body.append('<g clip-path="url(#%s)" filter="%s">%s</g>' % (cp, d.blur(0.6), "".join(swirl)))
    # White glyph with a soft dark shadow, so it reads on every colour.
    s = 0.92
    d.body.append('<g transform="translate(%g %g) scale(%g)" filter="%s" opacity="0.75">%s</g>'
                  % (C - 15 * s + 0.4, C - 15 * s + 0.6, s, d.blur(1.1), glyph(kind, "#000000", spark="#000000")))
    d.body.append('<g transform="translate(%g %g) scale(%g)">%s</g>' % (C - 15 * s, C - 15 * s, s, glyph(kind)))
    if icon:
        h = ICON_UNITS / 2
        return d.svg((C - h, C - h, ICON_UNITS, ICON_UNITS))
    d.body.append("".join(ring_segments(r, True) for r in rings))
    # Two motes orbiting the core.
    for k in range(2):
        a = ph * 2 + k * math.pi
        x, y = C + math.cos(a) * 24, C + math.sin(a) * 9 - 2
        d.body.append('<circle cx="%g" cy="%g" r="2.6" fill="%s"/>' % (x, y, d.rad(x, y, 2.6, [
            (0, "#ffffff", 1), (0.5, hexc(col), 0.8), (1, hexc(col), 0)])))
    return d.svg()


STYLES = {"A_medallion": frame_medallion, "B_crystal": frame_crystal, "C_gyro": frame_gyro}


def main():
    from PIL import Image  # only the option sheets need Pillow; the game export does not

    ap = argparse.ArgumentParser()
    ap.add_argument("--resvg", default="resvg")
    ap.add_argument("--out", required=True)
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    px = UNITS * SCALE
    with tempfile.TemporaryDirectory() as tmp:
        for style, fn in STYLES.items():
            sheet = Image.new("RGBA", (px * FRAMES, px * len(KINDS)))
            for row, (kind, col) in enumerate(KINDS):
                for f in range(FRAMES):
                    src = os.path.join(tmp, "f.svg")
                    dst = os.path.join(tmp, "f.png")
                    with open(src, "w") as fh:
                        fh.write(fn(kind, col, f))
                    subprocess.run([args.resvg, "--zoom", str(SCALE), src, dst], check=True)
                    with Image.open(dst) as im:
                        sheet.paste(im.convert("RGBA"), (f * px, row * px))
            sheet.save(os.path.join(args.out, style + ".png"))
            print("wrote", style)


if __name__ == "__main__":
    main()
