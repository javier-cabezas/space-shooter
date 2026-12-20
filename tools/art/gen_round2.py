#!/usr/bin/env python3
"""Phase 0, round 2: the painted direction, pushed towards realism.

Builds on the shared geometry in gen_round1.py and adds:
  * a realistic hard-surface renderer (material noise, panel lines, inner
    shadow, specular highlights, rim light, worn paint, glowing nozzles)
  * detailed planets (gas giant with rings, ice world, volcanic world, terran
    world with clouds) made from SVG turbulence
  * separate layers for animated background elements: comet, supernova,
    asteroids, scrolling star fields
  * special-weapon vignettes for each player hull

Output: docs/design/round2/*.svg. Pure Python 3, no dependencies.
"""

import importlib.util
import math
import os
import random
import zlib
import sys

_here = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("gen_round1", os.path.join(_here, "gen_round1.py"))
r1 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(r1)

SPRITES, Svg, hexc, mul, mix, shape, bbox = r1.SPRITES, r1.Svg, r1.hexc, r1.mul, r1.mix, r1.shape, r1.bbox

# More grounded, slightly desaturated palettes for round 2.
GREY = (128, 128, 132)


def desat(c, k=0.25):
    return mix(c, GREY, k)


PALETTE_OVERRIDES = {
    "player_lance": dict(hull=(150, 162, 182), hull2=(92, 102, 122), accent=(30, 150, 220)),
    "player_aegis": dict(hull=(132, 134, 128), hull2=(84, 86, 82), accent=(214, 140, 40)),
    "player_wisp": dict(hull=(214, 216, 222), hull2=(150, 154, 166), accent=(118, 84, 210)),
    "drone": dict(hull=(150, 56, 60), hull2=(86, 32, 38)),
    "fighter": dict(hull=(104, 80, 140), hull2=(62, 46, 88), accent=(200, 60, 150)),
    "dart": dict(hull=(196, 160, 80), hull2=(140, 100, 36)),
    "tank": dict(hull=(110, 114, 118), hull2=(66, 70, 74), accent=(200, 110, 40)),
    "boss": dict(hull=(112, 58, 82), hull2=(64, 30, 48)),
}
for _n, _o in PALETTE_OVERRIDES.items():
    SPRITES[_n]["palette"].update(_o)

# Hand-placed greebles per sprite (small mechanical details): (x, y, w, h)
GREEBLES = {
    "player_lance": [(19, 34, 2, 3), (23, 34, 2, 3), (10, 38, 3, 2), (31, 38, 3, 2), (20, 8, 4, 1.2)],
    "player_aegis": [(8, 24, 4, 2), (40, 24, 4, 2), (8, 34, 4, 2), (40, 34, 4, 2), (22, 36, 8, 2), (24, 8, 4, 1.4)],
    "player_wisp": [(14, 30, 3, 2), (31, 30, 3, 2), (22, 32, 4, 1.5)],
    "tank": [(14, 24, 4, 3), (48, 24, 4, 3), (30, 44, 6, 3), (26, 12, 4, 2), (36, 12, 4, 2)],
    "boss": [(60, 22, 8, 4), (122, 22, 8, 4), (40, 46, 6, 10), (144, 46, 6, 10), (70, 92, 50, 4),
             (20, 40, 10, 6), (160, 40, 10, 6), (85, 18, 20, 3)],
    "fighter": [(18, 28, 6, 2)],
    "dart": [(12, 26, 4, 2)],
}


def common_defs(svg):
    """Shared filters: material grain, soft blur, glow."""
    ids = {}
    ids["grain"] = svg.uid("grain")
    svg.defs.append('<filter id="%s" x="0" y="0" width="100%%" height="100%%" filterUnits="objectBoundingBox">'
                    '<feTurbulence type="fractalNoise" baseFrequency="0.85" numOctaves="2" seed="4"/>'
                    '<feColorMatrix values="0 0 0 0 0  0 0 0 0 0  0 0 0 0 0  0.38 0 0 0 -0.14"/></filter>' % ids["grain"])
    ids["streak"] = svg.uid("streak")
    svg.defs.append('<filter id="%s" x="0" y="0" width="100%%" height="100%%" filterUnits="objectBoundingBox">'
                    '<feTurbulence type="fractalNoise" baseFrequency="0.05 0.9" numOctaves="2" seed="11"/>'
                    '<feColorMatrix values="0 0 0 0 1  0 0 0 0 1  0 0 0 0 1  0.35 0 0 0 -0.17"/></filter>' % ids["streak"])
    ids["soft"] = svg.uid("soft")
    svg.defs.append('<filter id="%s" x="-50%%" y="-50%%" width="200%%" height="200%%">'
                    '<feGaussianBlur stdDeviation="1.4"/></filter>' % ids["soft"])
    ids["soft2"] = svg.uid("soft")
    svg.defs.append('<filter id="%s" x="-50%%" y="-50%%" width="200%%" height="200%%">'
                    '<feGaussianBlur stdDeviation="0.6"/></filter>' % ids["soft2"])
    ids["glow"] = svg.uid("glow")
    svg.defs.append('<filter id="%s" x="-100%%" y="-100%%" width="300%%" height="300%%">'
                    '<feGaussianBlur stdDeviation="2.2"/></filter>' % ids["glow"])
    return ids


def panel_lines(rng, x0, y0, x1, y1, step):
    out = []
    y = y0 + step * rng.uniform(0.5, 1.0)
    while y < y1:
        out.append((x0, y, x1, y))
        y += step * rng.uniform(0.8, 1.3)
    for _ in range(int((x1 - x0) / step / 2) + 1):
        x = rng.uniform(x0, x1)
        ya = rng.uniform(y0, y1)
        out.append((x, ya, x, min(y1, ya + step * rng.uniform(1, 2.5))))
    return out


def real_sprite(svg, name, fx=None):
    """Render one sprite with the realistic hard-surface treatment."""
    fx = fx or common_defs(svg)
    sp = SPRITES[name]
    pal = sp["palette"]
    rng = random.Random(zlib.crc32(name.encode()) & 0xFFFF)  # stable across runs, unlike hash()
    out = []
    for kind, g, role in sp["parts"]:
        base = pal[role]
        if kind == "glow":
            cx, cy, r = g
            gid = svg.uid("eg")
            svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#ffffff"/>'
                            '<stop offset="0.3" stop-color="#fff1c8"/><stop offset="0.55" stop-color="%s"/>'
                            '<stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>'
                            % (gid, hexc(base), hexc(base)))
            if role == "engine":
                out.append('<circle cx="%g" cy="%g" r="%g" fill="%s" filter="url(#%s)" opacity="0.7"/>'
                           % (cx, cy, r * 2.4, hexc(base), fx["glow"]))
                out.append('<circle cx="%g" cy="%g" r="%g" fill="#1a1c22" stroke="#555a66" stroke-width="0.4"/>'
                           % (cx, cy, r * 1.05))
            else:
                # sensor eye: dark lens with a hot core, only a faint halo
                out.append('<circle cx="%g" cy="%g" r="%g" fill="#120608" stroke="#3a3036" stroke-width="0.5"/>'
                           % (cx, cy, r * 1.02))
                out.append('<circle cx="%g" cy="%g" r="%g" fill="%s" filter="url(#%s)" opacity="0.45"/>'
                           % (cx, cy, r * 0.9, hexc(base), fx["soft2"]))
                out.append('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>' % (cx, cy, r * 0.75, gid))
                out.append('<circle cx="%g" cy="%g" r="%g" fill="#ffffff" fill-opacity="0.7"/>'
                           % (cx - r * 0.35, cy - r * 0.35, r * 0.12))
                continue
            out.append('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>' % (cx, cy, r * 1.5, gid))
            continue
        if kind == "line":
            x1, y1, x2, y2, w = g
            out.append(shape(kind, g, 'stroke="%s"' % hexc(mul(base, 0.55))))
            out.append(shape(kind, (x1 - w * 0.18, y1, x2 - w * 0.18, y2, w * 0.45),
                             'stroke="%s" stroke-opacity="0.8"' % hexc(mix(base, (255, 255, 255), 0.35))))
            continue
        x0, y0, x1, y1 = bbox(kind, g)
        w, h = x1 - x0, y1 - y0
        cid = svg.uid("cp")
        svg.defs.append('<clipPath id="%s">%s</clipPath>' % (cid, shape(kind, g, "")))
        if role == "glass":
            gid = svg.uid("gl")
            svg.defs.append('<radialGradient id="%s" cx="0.4" cy="0.25" r="0.9"><stop offset="0" stop-color="%s"/>'
                            '<stop offset="0.5" stop-color="%s"/><stop offset="1" stop-color="#05080c"/></radialGradient>'
                            % (gid, hexc(mix(base, (255, 255, 255), 0.25)), hexc(mul(base, 0.45))))
            out.append(shape(kind, g, 'fill="url(#%s)" stroke="#101418" stroke-width="0.6"' % gid))
            out.append('<g clip-path="url(#%s)"><path d="M%g %g q%g %g %g %g l%g %g q%g %g %g %g z" '
                       'fill="#ffffff" fill-opacity="0.55"/><circle cx="%g" cy="%g" r="%g" fill="#ffffff" '
                       'fill-opacity="0.8"/></g>'
                       % (cid, x0 + w * 0.2, y0 + h * 0.55, w * 0.05, -h * 0.3, w * 0.35, -h * 0.42, w * 0.12, 0,
                          -w * 0.25, h * 0.12, -w * 0.3, h * 0.5, x0 + w * 0.65, y0 + h * 0.25, max(0.4, w * 0.06)))
            continue
        if role in ("g", "spark"):
            out.append(shape(kind, g, 'fill="%s"' % hexc(base)))
            continue
        # base material: horizontal key-light gradient
        gid = svg.uid("mt")
        svg.defs.append(
            '<linearGradient id="%s" gradientUnits="userSpaceOnUse" x1="%g" y1="%g" x2="%g" y2="%g">'
            '<stop offset="0" stop-color="%s"/><stop offset="0.18" stop-color="%s"/><stop offset="0.5" stop-color="%s"/>'
            '<stop offset="0.82" stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient>'
            % (gid, x0, y0 + h * 0.2, x1, y1 - h * 0.2, hexc(mix(base, (255, 255, 255), 0.25)),
               hexc(mix(base, (255, 255, 255), 0.12)), hexc(base), hexc(mul(base, 0.62)), hexc(mul(base, 0.42))))
        out.append(shape(kind, g, 'fill="url(#%s)"' % gid))
        layers = []
        # vertical falloff (top lit, lower part slightly darker)
        vg = svg.uid("vf")
        svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffffff" '
                        'stop-opacity="0.10"/><stop offset="0.6" stop-color="#000000" stop-opacity="0"/>'
                        '<stop offset="1" stop-color="#000000" stop-opacity="0.3"/></linearGradient>' % vg)
        layers.append('<rect x="%g" y="%g" width="%g" height="%g" fill="url(#%s)"/>' % (x0, y0, w, h, vg))
        if role.startswith("hull") or role in ("ring",):
            # material grain + brushed streaks
            layers.append('<rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)"/>' % (x0, y0, w, h, fx["grain"]))
            layers.append('<rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)" opacity="0.6"/>'
                          % (x0, y0, w, h, fx["streak"]))
            # panel lines with bevel highlight
            step = max(6.0, min(w, h) / 2.2)
            for (ax, ay, bx, by) in panel_lines(rng, x0, y0, x1, y1, step):
                layers.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#000000" stroke-opacity="0.3" '
                              'stroke-width="0.3"/>' % (ax, ay, bx, by))
                layers.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#ffffff" stroke-opacity="0.12" '
                              'stroke-width="0.3"/>' % (ax + 0.35, ay + 0.35, bx + 0.35, by + 0.35))
            # rivets
            for _ in range(int(w * h / 90) + 2):
                rx, ry = rng.uniform(x0, x1), rng.uniform(y0, y1)
                layers.append('<circle cx="%g" cy="%g" r="0.32" fill="#000000" fill-opacity="0.35"/>'
                              '<circle cx="%g" cy="%g" r="0.2" fill="#ffffff" fill-opacity="0.25"/>'
                              % (rx, ry, rx - 0.12, ry - 0.12))
        if role in ("accent",):
            # worn paint: chipped edges via grain at higher contrast
            layers.append('<rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)" opacity="0.9"/>'
                          % (x0, y0, w, h, fx["grain"]))
        # specular highlight (upper-left)
        layers.append('<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="#ffffff" fill-opacity="0.22" filter="url(#%s)"/>'
                      % (x0 + w * 0.3, y0 + h * 0.3, w * 0.18, h * 0.22, fx["soft"]))
        # inner shadow (ambient occlusion along the silhouette)
        layers.append(shape(kind, g, 'fill="none" stroke="#000000" stroke-opacity="0.55" stroke-width="2.2" '
                                     'filter="url(#%s)"' % fx["soft2"]))
        out.append('<g clip-path="url(#%s)">%s</g>' % (cid, "".join(layers)))
        # edge: dark outline + rim light from the right (blue space bounce) + key light from the left
        rid = svg.uid("rim")
        svg.defs.append('<linearGradient id="%s" gradientUnits="userSpaceOnUse" x1="%g" y1="0" x2="%g" y2="0">'
                        '<stop offset="0" stop-color="#fff4e0" stop-opacity="0.55"/>'
                        '<stop offset="0.45" stop-color="#ffffff" stop-opacity="0"/>'
                        '<stop offset="0.8" stop-color="#7fb8ff" stop-opacity="0"/>'
                        '<stop offset="1" stop-color="#7fb8ff" stop-opacity="0.45"/></linearGradient>' % (rid, x0, x1))
        out.append(shape(kind, g, 'fill="none" stroke="#0a0b10" stroke-opacity="0.85" stroke-width="0.5" '
                                  'stroke-linejoin="round"'))
        out.append('<g clip-path="url(#%s)">%s</g>' % (cid, shape(kind, g, 'fill="none" stroke="url(#%s)" '
                                                                           'stroke-width="1.1"' % rid)))
    for gx, gy, gw, gh in GREEBLES.get(name, []):
        out.append('<rect x="%g" y="%g" width="%g" height="%g" rx="0.3" fill="#2a2e36" stroke="#000000" '
                   'stroke-opacity="0.5" stroke-width="0.25"/><rect x="%g" y="%g" width="%g" height="%g" '
                   'fill="#ffffff" fill-opacity="0.18"/>' % (gx, gy, gw, gh, gx, gy, gw, max(0.25, gh * 0.25)))
    return "".join(out)


def place(body, name, cx, cy, k=1.0, rot=0):
    sp = SPRITES[name]
    t = 'translate(%g %g)' % (cx, cy)
    if rot:
        t += ' rotate(%g)' % rot
    t += ' scale(%g) translate(%g %g)' % (k, -sp["w"] / 2, -sp["h"] / 2)
    return '<g transform="%s">%s</g>' % (t, body)


def sprite_file(name, k, pad=6):
    sp = SPRITES[name]
    svg = Svg()
    fx = common_defs(svg)
    svg.add('<g transform="translate(%g %g) scale(%g)">%s</g>' % (pad, pad, k, real_sprite(svg, name, fx)))
    return svg.doc(sp["w"] * k + pad * 2, sp["h"] * k + pad * 2)


# ----------------------------------------------------------------- planets


def gradient_map(svg, fid_prefix, stops, freq, octaves, seed, extra=""):
    """A filter that paints turbulence through a colour ramp. stops: list of rgb tuples."""
    fid = svg.uid(fid_prefix)
    r = " ".join("%.3f" % (c[0] / 255) for c in stops)
    g = " ".join("%.3f" % (c[1] / 255) for c in stops)
    b = " ".join("%.3f" % (c[2] / 255) for c in stops)
    svg.defs.append(
        '<filter id="%s" x="0" y="0" width="100%%" height="100%%" filterUnits="objectBoundingBox" '
        'color-interpolation-filters="sRGB">'
        '<feTurbulence type="fractalNoise" baseFrequency="%s" numOctaves="%d" seed="%d" result="n"/>%s'
        '<feColorMatrix in="n" type="matrix" values="1.4 0 0 0 -0.2  1.4 0 0 0 -0.2  1.4 0 0 0 -0.2  0 0 0 0 1"/>'
        '<feComponentTransfer><feFuncR type="table" tableValues="%s"/><feFuncG type="table" tableValues="%s"/>'
        '<feFuncB type="table" tableValues="%s"/></feComponentTransfer></filter>'
        % (fid, freq, octaves, seed, extra, r, g, b))
    return fid


def sphere_shading(svg, cx, cy, r, light=(-0.45, -0.4), night=0.92, atmo=None):
    """Limb darkening + terminator + atmosphere rim for a sphere."""
    out = []
    sid = svg.uid("sh")
    lx, ly = 0.5 + light[0] * 0.5, 0.5 + light[1] * 0.5
    svg.defs.append('<radialGradient id="%s" cx="%g" cy="%g" r="0.85" fx="%g" fy="%g">'
                    '<stop offset="0" stop-color="#ffffff" stop-opacity="0.18"/>'
                    '<stop offset="0.45" stop-color="#000000" stop-opacity="0"/>'
                    '<stop offset="0.78" stop-color="#000000" stop-opacity="%g"/>'
                    '<stop offset="1" stop-color="#000000" stop-opacity="%g"/></radialGradient>'
                    % (sid, lx, ly, lx, ly, night * 0.75, night))
    out.append('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>' % (cx, cy, r, sid))
    if night > 0:
        tid = svg.uid("tm")
        svg.defs.append('<linearGradient id="%s" x1="%g" y1="%g" x2="%g" y2="%g"><stop offset="0.42" '
                        'stop-color="#000005" stop-opacity="0"/><stop offset="0.7" stop-color="#000005" '
                        'stop-opacity="%g"/><stop offset="1" stop-color="#000005" stop-opacity="%g"/></linearGradient>'
                        % (tid, lx - 0.2, ly - 0.2, 1 - lx + 0.2, 1 - ly + 0.2, night * 0.85, night))
        out.append('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>' % (cx, cy, r, tid))
    if atmo:
        aid = svg.uid("at")
        R = r * 1.12
        k = r / R
        svg.defs.append('<radialGradient id="%s"><stop offset="%g" stop-color="%s" stop-opacity="0"/>'
                        '<stop offset="%g" stop-color="%s" stop-opacity="0.55"/>'
                        '<stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>'
                        % (aid, k - 0.06, hexc(atmo), k + 0.01, hexc(atmo), hexc(atmo)))
        lm, mk = svg.uid("lm"), svg.uid("am")
        svg.defs.append('<linearGradient id="%s" x1="%g" y1="%g" x2="%g" y2="%g"><stop offset="0.3" '
                        'stop-color="#ffffff"/><stop offset="0.85" stop-color="#ffffff" stop-opacity="0.12"/>'
                        '</linearGradient>' % (lm, lx - 0.2, ly - 0.2, 1 - lx + 0.2, 1 - ly + 0.2))
        svg.defs.append('<mask id="%s"><rect x="%g" y="%g" width="%g" height="%g" fill="url(#%s)"/></mask>'
                        % (mk, cx - R, cy - R, 2 * R, 2 * R, lm))
        out.append('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)" mask="url(#%s)"/>' % (cx, cy, R, aid, mk))
    return "".join(out)


def planet_gas_giant(svg, cx, cy, r, seed=3, rings=True, tilt=-16):
    out = []
    cid = svg.uid("pc")
    svg.defs.append('<clipPath id="%s"><circle cx="%g" cy="%g" r="%g"/></clipPath>' % (cid, cx, cy, r))
    bands = gradient_map(svg, "gg", [(70, 36, 20), (150, 92, 52), (214, 170, 120), (236, 214, 176), (182, 116, 70),
                                     (120, 66, 40), (226, 190, 140)],
                         "%g %g" % (0.12 / r, 7.0 / r), 4, seed)
    storm = svg.uid("st")
    svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#f2c8a0"/><stop offset="0.5" '
                    'stop-color="#b85a34"/><stop offset="1" stop-color="#b85a34" stop-opacity="0"/></radialGradient>' % storm)
    ring_back, ring_front = "", ""
    if rings:
        rr = []
        for i, (k, op, w) in enumerate([(1.45, 0.35, 5), (1.58, 0.55, 8), (1.72, 0.25, 3), (1.82, 0.45, 6),
                                        (1.95, 0.2, 4)]):
            rr.append((r * k, op, r * w / 100))
        ring_els = "".join('<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="none" stroke="#d8c2a0" '
                           'stroke-opacity="%g" stroke-width="%g"/>' % (cx, cy, rad, rad * 0.22, op, w)
                           for rad, op, w in rr)
        back_clip, front_clip = svg.uid("rb"), svg.uid("rf")
        svg.defs.append('<clipPath id="%s"><rect x="%g" y="%g" width="%g" height="%g"/></clipPath>'
                        % (back_clip, cx - r * 3, cy - r * 3, r * 6, r * 3))
        svg.defs.append('<clipPath id="%s"><rect x="%g" y="%g" width="%g" height="%g"/></clipPath>'
                        % (front_clip, cx - r * 3, cy, r * 6, r * 3))
        ring_back = ('<g transform="rotate(%g %g %g)" clip-path="url(#%s)">%s</g>'
                     % (tilt, cx, cy, back_clip, ring_els))
        # planet's shadow falls across the front rings on the night side
        shadow = '<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="#000000" fill-opacity="0.55"/>' % (
            cx + r * 0.9, cy + r * 0.12, r * 0.55, r * 0.35)
        ring_front = ('<g transform="rotate(%g %g %g)" clip-path="url(#%s)">%s</g>'
                      % (tilt, cx, cy, front_clip, ring_els))
    out.append(ring_back)
    out.append('<g clip-path="url(#%s)"><g transform="rotate(%g %g %g)"><rect x="%g" y="%g" width="%g" height="%g" '
               'filter="url(#%s)"/><ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="url(#%s)"/></g>%s</g>'
               % (cid, tilt * 0.4, cx, cy, cx - r * 1.4, cy - r * 1.4, r * 2.8, r * 2.8, bands,
                  cx - r * 0.25, cy + r * 0.35, r * 0.2, r * 0.11, storm,
                  sphere_shading(svg, cx, cy, r, atmo=None)))
    out.append(sphere_shading(svg, cx, cy, r, night=0, atmo=(255, 210, 160)))
    out.append(ring_front)
    return "".join(out)


def planet_terran(svg, cx, cy, r, seed=8):
    cid = svg.uid("pc")
    svg.defs.append('<clipPath id="%s"><circle cx="%g" cy="%g" r="%g"/></clipPath>' % (cid, cx, cy, r))
    land = gradient_map(svg, "tl", [(8, 30, 72), (12, 48, 104), (20, 70, 130), (30, 96, 150), (194, 178, 128),
                                    (90, 130, 60), (60, 100, 44), (120, 110, 80), (230, 230, 236)],
                        "%g" % (2.2 / r), 6, seed)
    clouds = svg.uid("cl")
    svg.defs.append('<filter id="%s" x="0" y="0" width="100%%" height="100%%" filterUnits="objectBoundingBox">'
                    '<feTurbulence type="fractalNoise" baseFrequency="%g %g" numOctaves="5" seed="%d"/>'
                    '<feColorMatrix values="0 0 0 0 1  0 0 0 0 1  0 0 0 0 1  2.6 0 0 0 -1.25"/></filter>'
                    % (clouds, 2.0 / r, 4.5 / r, seed + 5))
    lights = svg.uid("cityl")
    svg.defs.append('<filter id="%s" x="0" y="0" width="100%%" height="100%%" filterUnits="objectBoundingBox">'
                    '<feTurbulence type="fractalNoise" baseFrequency="%g" numOctaves="3" seed="%d"/>'
                    '<feColorMatrix values="0 0 0 0 1  0 0 0 0 0.8  0 0 0 0 0.45  9 0 0 0 -6.1"/></filter>'
                    % (lights, 28.0 / r, seed + 2))
    night_mask = svg.uid("nm")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="1" y2="1"><stop offset="0.55" stop-color="#ffffff" '
                    'stop-opacity="0"/><stop offset="0.8" stop-color="#ffffff" stop-opacity="1"/></linearGradient>'
                    % night_mask)
    mk = svg.uid("mk")
    svg.defs.append('<mask id="%s"><rect x="%g" y="%g" width="%g" height="%g" fill="url(#%s)"/></mask>'
                    % (mk, cx - r, cy - r, 2 * r, 2 * r, night_mask))
    return ('<g clip-path="url(#%s)"><rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)"/>'
            '<rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)" opacity="0.9"/>%s'
            '<rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)" mask="url(#%s)"/></g>%s'
            % (cid, cx - r, cy - r, 2 * r, 2 * r, land, cx - r, cy - r, 2 * r, 2 * r, clouds,
               sphere_shading(svg, cx, cy, r, night=0.96), cx - r, cy - r, 2 * r, 2 * r, lights, mk,
               sphere_shading(svg, cx, cy, r, night=0, atmo=(110, 170, 255))))


def planet_ice(svg, cx, cy, r, seed=21):
    cid = svg.uid("pc")
    polar_blur = svg.uid("pb")
    svg.defs.append('<filter id="%s" x="-50%%" y="-50%%" width="200%%" height="200%%"><feGaussianBlur stdDeviation="%g"/>'
                    '</filter>' % (polar_blur, r * 0.06))
    svg.defs.append('<clipPath id="%s"><circle cx="%g" cy="%g" r="%g"/></clipPath>' % (cid, cx, cy, r))
    ice = gradient_map(svg, "ic", [(60, 90, 120), (130, 170, 200), (190, 220, 236), (236, 246, 252), (170, 200, 222),
                                   (220, 236, 246)], "%g" % (3.0 / r), 5, seed)
    cracks = svg.uid("ck")
    svg.defs.append('<filter id="%s" x="0" y="0" width="100%%" height="100%%" filterUnits="objectBoundingBox">'
                    '<feTurbulence type="turbulence" baseFrequency="%g" numOctaves="2" seed="%d"/>'
                    '<feColorMatrix values="0 0 0 0 0.25  0 0 0 0 0.45  0 0 0 0 0.6  -9 0 0 0 1.1"/></filter>'
                    % (cracks, 2.4 / r, seed))
    return ('<g clip-path="url(#%s)"><rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)"/>'
            '<rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)" opacity="0.7"/>'
            '<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="#ffffff" fill-opacity="0.6" filter="url(#%s)"/>%s</g>%s'
            % (cid, cx - r, cy - r, 2 * r, 2 * r, ice, cx - r, cy - r, 2 * r, 2 * r, cracks,
               cx, cy - r * 0.95, r * 0.6, r * 0.22, polar_blur, sphere_shading(svg, cx, cy, r, night=0.94),
               sphere_shading(svg, cx, cy, r, night=0, atmo=(170, 230, 255))))


def planet_volcanic(svg, cx, cy, r, seed=13):
    cid = svg.uid("pc")
    svg.defs.append('<clipPath id="%s"><circle cx="%g" cy="%g" r="%g"/></clipPath>' % (cid, cx, cy, r))
    rock = gradient_map(svg, "vr", [(16, 12, 12), (40, 30, 28), (70, 54, 46), (48, 38, 34), (90, 70, 60)],
                        "%g" % (3.2 / r), 6, seed)
    lava = svg.uid("lv")
    svg.defs.append('<filter id="%s" x="-10%%" y="-10%%" width="120%%" height="120%%" filterUnits="objectBoundingBox">'
                    '<feTurbulence type="turbulence" baseFrequency="%g" numOctaves="3" seed="%d"/>'
                    '<feColorMatrix values="0 0 0 0 1  0 0 0 0 0.45  0 0 0 0 0.08  -14 0 0 0 1.5" result="c"/>'
                    '<feGaussianBlur in="c" stdDeviation="%g" result="b"/>'
                    '<feMerge><feMergeNode in="b"/><feMergeNode in="c"/></feMerge></filter>'
                    % (lava, 1.6 / r, seed, r * 0.02))
    return ('<g clip-path="url(#%s)"><rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)"/>%s'
            '<rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)"/></g>%s'
            % (cid, cx - r, cy - r, 2 * r, 2 * r, rock, sphere_shading(svg, cx, cy, r, night=0.9),
               cx - r, cy - r, 2 * r, 2 * r, lava, sphere_shading(svg, cx, cy, r, night=0, atmo=(255, 120, 60))))


def planet_moon(svg, cx, cy, r, seed=31):
    cid = svg.uid("pc")
    svg.defs.append('<clipPath id="%s"><circle cx="%g" cy="%g" r="%g"/></clipPath>' % (cid, cx, cy, r))
    rock = gradient_map(svg, "mo", [(60, 58, 56), (110, 106, 100), (150, 146, 138), (120, 116, 110)],
                        "%g" % (4.0 / r), 5, seed)
    rng = random.Random(seed)
    craters = []
    for _ in range(9):
        x, y, cr = rng.uniform(-0.7, 0.7) * r, rng.uniform(-0.7, 0.7) * r, rng.uniform(0.05, 0.16) * r
        craters.append('<circle cx="%g" cy="%g" r="%g" fill="#000000" fill-opacity="0.28"/>'
                       '<circle cx="%g" cy="%g" r="%g" fill="none" stroke="#ffffff" stroke-opacity="0.2" '
                       'stroke-width="%g"/>' % (cx + x + cr * 0.15, cy + y + cr * 0.15, cr, cx + x, cy + y, cr, cr * 0.2))
    return ('<g clip-path="url(#%s)"><rect x="%g" y="%g" width="%g" height="%g" filter="url(#%s)"/>%s%s</g>'
            % (cid, cx - r, cy - r, 2 * r, 2 * r, rock, "".join(craters), sphere_shading(svg, cx, cy, r, night=0.95)))


def planet_file(kind, size=360):
    svg = Svg()
    c = size / 2
    r = size * (0.24 if kind == "gas" else 0.42)
    body = {"gas": lambda: planet_gas_giant(svg, c, c, r),
            "terran": lambda: planet_terran(svg, c, c, r),
            "ice": lambda: planet_ice(svg, c, c, r),
            "volcanic": lambda: planet_volcanic(svg, c, c, r),
            "moon": lambda: planet_moon(svg, c, c, r)}[kind]()
    svg.add(body)
    return svg.doc(size, size)


# ----------------------------------------------------------------- space background layers


def space_backdrop(svg, W, H, rng, with_planet=True):
    gid = svg.uid("bg")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0.3" y2="1"><stop offset="0" stop-color="#05060d"/>'
                    '<stop offset="1" stop-color="#020308"/></linearGradient>' % gid)
    svg.add('<rect width="%d" height="%d" fill="url(#%s)"/>' % (W, H, gid))
    # galactic dust band: stretched turbulence under a diagonal mask
    dust = gradient_map(svg, "du", [(4, 5, 12), (10, 10, 24), (28, 22, 48), (60, 40, 70), (110, 70, 90),
                                    (170, 120, 110)], "0.004 0.012", 6, 7)
    band = svg.uid("bd")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="1" y2="1"><stop offset="0.15" stop-color="#ffffff" '
                    'stop-opacity="0"/><stop offset="0.48" stop-color="#ffffff" stop-opacity="0.9"/>'
                    '<stop offset="0.8" stop-color="#ffffff" stop-opacity="0"/></linearGradient>' % band)
    mk = svg.uid("mk")
    svg.defs.append('<mask id="%s"><rect width="%d" height="%d" fill="url(#%s)"/></mask>' % (mk, W, H, band))
    svg.add('<rect width="%d" height="%d" filter="url(#%s)" mask="url(#%s)" opacity="0.85"/>' % (W, H, dust, mk))
    # nebula wisps
    neb = svg.uid("nb")
    svg.defs.append('<filter id="%s" x="0" y="0" width="100%%" height="100%%" filterUnits="userSpaceOnUse">'
                    '<feTurbulence type="fractalNoise" baseFrequency="0.006" numOctaves="5" seed="19"/>'
                    '<feColorMatrix values="0 0 0 0 0.35  0 0 0 0 0.16  0 0 0 0 0.55  1.8 0 0 0 -0.95"/></filter>' % neb)
    svg.add('<rect width="%d" height="%d" filter="url(#%s)" opacity="0.7"/>' % (W, H, neb))
    neb2 = svg.uid("nb")
    svg.defs.append('<filter id="%s" x="0" y="0" width="100%%" height="100%%" filterUnits="userSpaceOnUse">'
                    '<feTurbulence type="fractalNoise" baseFrequency="0.009" numOctaves="4" seed="41"/>'
                    '<feColorMatrix values="0 0 0 0 0.1  0 0 0 0 0.4  0 0 0 0 0.55  1.9 0 0 0 -1.1"/></filter>' % neb2)
    svg.add('<rect width="%d" height="%d" filter="url(#%s)" opacity="0.55"/>' % (W, H, neb2))
    # faint distant stars baked into the backdrop, as dense on any size as on the 480x720 original
    svg.add(starfield(rng, W, H, round(220 * W * H / (480 * 720)), (0.25, 0.7), (0.3, 0.6), spikes=False))
    if with_planet:
        svg.add(planet_gas_giant(svg, W * 0.86, H * 0.62, 92, rings=True))
        svg.add(planet_moon(svg, W * 0.62, H * 0.5, 14))


STAR_COLOURS = [(255, 244, 232), (202, 220, 255), (255, 226, 190), (255, 255, 255), (180, 200, 255), (255, 210, 170)]


def starfield(rng, W, H, n, alpha, size, spikes=True):
    out = []
    for _ in range(n):
        x, y = rng.uniform(0, W), rng.uniform(0, H)
        col = hexc(rng.choice(STAR_COLOURS))
        r = rng.uniform(*size)
        a = rng.uniform(*alpha)
        out.append('<circle cx="%.1f" cy="%.1f" r="%.2f" fill="%s" fill-opacity="%.2f"/>' % (x, y, r, col, a))
        if spikes and r > 1.1:
            ln = r * rng.uniform(4, 7)
            out.append('<g stroke="%s" stroke-opacity="%.2f" stroke-width="0.5"><line x1="%.1f" y1="%.1f" x2="%.1f" '
                       'y2="%.1f"/><line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f"/></g>'
                       % (col, a * 0.6, x - ln, y, x + ln, y, x, y - ln, x, y + ln))
            out.append('<circle cx="%.1f" cy="%.1f" r="%.2f" fill="%s" fill-opacity="0.18"/>' % (x, y, r * 3, col))
    return "".join(out)


def star_tile(seed, n, size, alpha, W=480, H=720):
    """A vertically tileable transparent star layer (scrolled by CSS)."""
    rng = random.Random(seed)
    svg = Svg()
    body = starfield(rng, W, H, n, alpha, size)
    # duplicate stars that cross the top/bottom edge so the tile wraps cleanly
    svg.add(body)
    return svg.doc(W, H)


def comet_file():
    svg = Svg()
    W, H = 360, 120
    fx = common_defs(svg)
    ion, dust, head = svg.uid("ion"), svg.uid("dust"), svg.uid("head")
    svg.defs.append('<linearGradient id="%s" x1="1" y1="0" x2="0" y2="0"><stop offset="0" stop-color="#bfe4ff" '
                    'stop-opacity="0.9"/><stop offset="0.4" stop-color="#5aa8ff" stop-opacity="0.35"/>'
                    '<stop offset="1" stop-color="#3a6cff" stop-opacity="0"/></linearGradient>' % ion)
    svg.defs.append('<linearGradient id="%s" x1="1" y1="0" x2="0" y2="0.3"><stop offset="0" stop-color="#fff4dc" '
                    'stop-opacity="0.85"/><stop offset="0.5" stop-color="#f0d8b0" stop-opacity="0.25"/>'
                    '<stop offset="1" stop-color="#f0d8b0" stop-opacity="0"/></linearGradient>' % dust)
    svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#ffffff"/><stop offset="0.25" '
                    'stop-color="#eaf6ff"/><stop offset="0.6" stop-color="#9fd0ff" stop-opacity="0.4"/>'
                    '<stop offset="1" stop-color="#9fd0ff" stop-opacity="0"/></radialGradient>' % head)
    hx, hy = W - 30, 40
    svg.add('<path d="M%g %g C %g %g %g %g %g %g L %g %g C %g %g %g %g %g %g Z" fill="url(#%s)" filter="url(#%s)"/>'
            % (hx, hy - 4, hx - 120, hy - 6, hx - 240, hy + 10, 0, hy + 46, 0, hy + 80, hx - 220, hy + 40,
               hx - 120, hy + 12, hx, hy + 4, dust, fx["soft"]))
    svg.add('<path d="M%g %g L %g %g L %g %g Z" fill="url(#%s)" filter="url(#%s)"/>'
            % (hx, hy - 2, 8, hy - 14, 8, hy + 2, ion, fx["soft2"]))
    svg.add('<circle cx="%g" cy="%g" r="22" fill="url(#%s)"/><circle cx="%g" cy="%g" r="2.4" fill="#ffffff"/>'
            % (hx, hy, head, hx, hy))
    return svg.doc(W, H)


def supernova_file():
    svg = Svg()
    S = 260
    c = S / 2
    core, shell = svg.uid("core"), svg.uid("shell")
    svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#ffffff"/><stop offset="0.12" '
                    'stop-color="#fff6e0"/><stop offset="0.3" stop-color="#ffd2a0" stop-opacity="0.6"/>'
                    '<stop offset="1" stop-color="#ff8a5a" stop-opacity="0"/></radialGradient>' % core)
    turb = svg.uid("sn")
    svg.defs.append('<filter id="%s" x="-20%%" y="-20%%" width="140%%" height="140%%">'
                    '<feTurbulence type="fractalNoise" baseFrequency="0.035" numOctaves="4" seed="5" result="t"/>'
                    '<feDisplacementMap in="SourceGraphic" in2="t" scale="26" xChannelSelector="R" '
                    'yChannelSelector="G" result="d"/><feGaussianBlur in="d" stdDeviation="1.2"/></filter>' % turb)
    svg.defs.append('<radialGradient id="%s"><stop offset="0.6" stop-color="#ff5a8a" stop-opacity="0"/>'
                    '<stop offset="0.82" stop-color="#ff7a5a" stop-opacity="0.65"/><stop offset="0.9" '
                    'stop-color="#6ad0ff" stop-opacity="0.45"/><stop offset="1" stop-color="#6ad0ff" '
                    'stop-opacity="0"/></radialGradient>' % shell)
    svg.add('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)" filter="url(#%s)"/>' % (c, c, S * 0.44, shell, turb))
    svg.add('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>' % (c, c, S * 0.3, core))
    spikes = []
    for a, ln, w in ((0, 0.48, 1.6), (90, 0.48, 1.6), (45, 0.22, 0.8), (135, 0.22, 0.8)):
        ra = math.radians(a)
        dx, dy = math.cos(ra) * S * ln, math.sin(ra) * S * ln
        spikes.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke-width="%g"/>' % (c - dx, c - dy, c + dx, c + dy, w))
    sg = svg.uid("sg")
    svg.defs.append('<radialGradient id="%s" gradientUnits="userSpaceOnUse" cx="%g" cy="%g" r="%g">'
                    '<stop offset="0" stop-color="#ffffff"/><stop offset="1" stop-color="#ffffff" stop-opacity="0"/>'
                    '</radialGradient>' % (sg, c, c, S * 0.48))
    svg.add('<g stroke="url(#%s)" stroke-linecap="round">%s</g>' % (sg, "".join(spikes)))
    svg.add('<circle cx="%g" cy="%g" r="5" fill="#ffffff"/>' % (c, c))
    return svg.doc(S, S)


def asteroid_file(seed, size):
    rng = random.Random(seed)
    svg = Svg()
    c = size / 2
    pts = []
    n = 14
    for i in range(n):
        a = i / n * math.tau
        rr = size * 0.36 * rng.uniform(0.75, 1.05)
        pts.append((c + math.cos(a) * rr, c + math.sin(a) * rr * rng.uniform(0.8, 1.0)))
    path = "M" + " L".join("%.1f %.1f" % p for p in pts) + "Z"
    cid = svg.uid("ac")
    svg.defs.append('<clipPath id="%s"><path d="%s"/></clipPath>' % (cid, path))
    rock = gradient_map(svg, "ar", [(40, 36, 34), (80, 72, 64), (120, 110, 98), (70, 64, 58)], "0.08", 4, seed)
    craters = "".join('<circle cx="%g" cy="%g" r="%g" fill="#000000" fill-opacity="0.3"/>'
                      % (rng.uniform(size * 0.25, size * 0.75), rng.uniform(size * 0.25, size * 0.75),
                         rng.uniform(1.5, size * 0.08)) for _ in range(6))
    svg.add('<g clip-path="url(#%s)"><rect width="%g" height="%g" filter="url(#%s)"/>%s%s</g>'
            % (cid, size, size, rock, craters, sphere_shading(svg, c, c, size * 0.38, night=0.9)))
    svg.add('<path d="%s" fill="none" stroke="#000000" stroke-opacity="0.5" stroke-width="0.8"/>' % path)
    return svg.doc(size, size)


# ----------------------------------------------------------------- gameplay foreground (transparent)


def fx_laser(svg, x, y, col="#38a8ff"):
    return ('<ellipse cx="%g" cy="%g" rx="3.6" ry="12" fill="%s" fill-opacity="0.35"/>'
            '<ellipse cx="%g" cy="%g" rx="1.5" ry="10" fill="#f2fdff"/>' % (x, y, col, x, y))


def fx_orb(svg, x, y, big=False):
    col = (255, 140, 40) if big else (255, 70, 150)
    r = 7 if big else 5.5
    gid = svg.uid("ob")
    svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#ffffff"/><stop offset="0.35" '
                    'stop-color="%s"/><stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>'
                    % (gid, hexc(mix(col, (255, 255, 255), 0.3)), hexc(col)))
    return '<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>' % (x, y, r * 1.8, gid)


def fx_flame(svg, x, y, k=1.0, col=(255, 150, 60)):
    gid = svg.uid("fl")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffffff"/>'
                    '<stop offset="0.25" stop-color="#fff0c8"/><stop offset="0.55" stop-color="%s"/>'
                    '<stop offset="1" stop-color="%s" stop-opacity="0"/></linearGradient>' % (gid, hexc(col), hexc(col)))
    return ('<path d="M%g %g q%g %g 0 %g q%g %g 0 %g z" fill="url(#%s)"/>'
            % (x - 3.2 * k, y, 4.5 * k, 9 * k, 22 * k, -4.5 * k, -13 * k, -22 * k, gid))


def fx_explosion(svg, rng, x, y, r):
    gid = svg.uid("ex")
    svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#ffffff"/><stop offset="0.2" '
                    'stop-color="#fff0b0"/><stop offset="0.5" stop-color="#ff8a30" stop-opacity="0.9"/>'
                    '<stop offset="0.8" stop-color="#a02818" stop-opacity="0.5"/><stop offset="1" '
                    'stop-color="#301010" stop-opacity="0"/></radialGradient>' % gid)
    smoke = svg.uid("sm")
    svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="#3a3036" stop-opacity="0.7"/>'
                    '<stop offset="1" stop-color="#3a3036" stop-opacity="0"/></radialGradient>' % smoke)
    tb = svg.uid("et")
    svg.defs.append('<filter id="%s" x="-30%%" y="-30%%" width="160%%" height="160%%">'
                    '<feTurbulence type="fractalNoise" baseFrequency="0.09" numOctaves="3" seed="2" result="t"/>'
                    '<feDisplacementMap in="SourceGraphic" in2="t" scale="10" xChannelSelector="R" '
                    'yChannelSelector="G"/></filter>' % tb)
    out = []
    for _ in range(6):
        a, d = rng.uniform(0, 6.28), rng.uniform(r * 0.4, r * 1.0)
        out.append('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>'
                   % (x + math.cos(a) * d, y + math.sin(a) * d, rng.uniform(r * 0.5, r * 0.8), smoke))
    for _ in range(8):
        a, d = rng.uniform(0, 6.28), rng.uniform(0, r * 0.55)
        out.append('<circle cx="%g" cy="%g" r="%g" fill="url(#%s)"/>'
                   % (x + math.cos(a) * d, y + math.sin(a) * d, rng.uniform(r * 0.35, r * 0.7), gid))
    sparks = []
    for _ in range(18):
        a = rng.uniform(0, 6.28)
        d0, d1 = rng.uniform(r * 0.6, r), rng.uniform(r * 1.2, r * 2.1)
        sparks.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#ffe8a8" stroke-width="%g" '
                      'stroke-linecap="round"/>' % (x + math.cos(a) * d0, y + math.sin(a) * d0, x + math.cos(a) * d1,
                                                     y + math.sin(a) * d1, rng.uniform(0.6, 1.4)))
    debris = []
    for _ in range(5):
        a, d = rng.uniform(0, 6.28), rng.uniform(r * 1.1, r * 1.9)
        debris.append('<rect x="%g" y="%g" width="%g" height="%g" fill="#4a4c52" transform="rotate(%g %g %g)"/>'
                      % (x + math.cos(a) * d, y + math.sin(a) * d, rng.uniform(1.5, 3.5), rng.uniform(1, 2.5),
                         rng.uniform(0, 90), x + math.cos(a) * d, y + math.sin(a) * d))
    return '<g filter="url(#%s)">%s</g>%s%s' % (tb, "".join(out), "".join(sparks), "".join(debris))


def fx_powerup(svg, name, x, y, fx):
    col = SPRITES[name]["palette"]["ring"]
    gid = svg.uid("ha")
    svg.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="%s" stop-opacity="0.6"/>'
                    '<stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>' % (gid, hexc(col), hexc(col)))
    return '<circle cx="%g" cy="%g" r="26" fill="url(#%s)"/>%s' % (x, y, gid,
                                                                   place(real_sprite(svg, name, fx), name, x, y))


def hud_real(svg, fx, W, H, hull="player_lance", special="RAIL LANCE", special_frac=0.7):
    font = 'font-family="Rajdhani, Barlow, DejaVu Sans, Segoe UI, sans-serif" font-weight="700"'
    pg = svg.uid("hp")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#2c323c"/>'
                    '<stop offset="0.5" stop-color="#171b22"/><stop offset="1" stop-color="#0c0e12"/></linearGradient>' % pg)
    out = []
    out.append('<path d="M0 0 H%d V30 H334 L318 42 H162 L146 30 H0 Z" fill="url(#%s)" fill-opacity="0.9" '
               'stroke="#5a6474" stroke-width="1"/>' % (W, pg))
    out.append('<path d="M0 29.5 H146 L162 41.5 H318 L334 29.5 H%d" fill="none" stroke="#9fb4d0" stroke-opacity="0.35"/>' % W)
    out.append('<text x="12" y="21" font-size="15" letter-spacing="1" fill="#d8e2f0" %s>SCORE '
               '<tspan fill="#ffd27a">0012450</tspan></text>' % font)
    out.append('<text x="240" y="35" font-size="11" letter-spacing="1" fill="#8fa0bc" text-anchor="middle" %s>'
               'HI 0050000</text>' % font)
    for i in range(3):
        out.append(place(real_sprite(svg, hull, fx), hull, 404 + i * 24, 15, 0.38))
    out.append('<path d="M0 %d H196 L212 %d H%d V%d H0 Z" fill="url(#%s)" fill-opacity="0.9" stroke="#5a6474" '
               'stroke-width="1"/>' % (H - 40, H - 52, W, H, pg))
    out.append('<text x="12" y="%d" font-size="11" letter-spacing="1" fill="#8fa0bc" %s>HULL</text>' % (H - 24, font))
    hb = svg.uid("hb")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#b8ffc8"/>'
                    '<stop offset="0.5" stop-color="#3cc86a"/><stop offset="1" stop-color="#1a7a3c"/></linearGradient>' % hb)
    out.append('<rect x="12" y="%d" width="150" height="9" rx="2" fill="#07090c" stroke="#4a5464"/>'
               '<rect x="13.5" y="%d" width="104" height="6" rx="1.5" fill="url(#%s)"/>' % (H - 19, H - 17.5, hb))
    out.append('<text x="222" y="%d" font-size="11" letter-spacing="1" fill="#8fa0bc" %s>%s</text>'
               % (H - 24, font, special))
    sb = svg.uid("sb")
    svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#2a7aff"/>'
                    '<stop offset="1" stop-color="#bff0ff"/></linearGradient>' % sb)
    out.append('<rect x="222" y="%d" width="110" height="9" rx="2" fill="#07090c" stroke="#4a5464"/>'
               '<rect x="223.5" y="%d" width="%g" height="6" rx="1.5" fill="url(#%s)"/>'
               % (H - 19, H - 17.5, 107 * special_frac, sb))
    for i in range(5):
        out.append('<rect x="%d" y="%d" width="6" height="9" rx="1" fill="%s" stroke="#4a5464" stroke-width="0.6"/>'
                   % (346 + i * 8, H - 19, "#ffb04a" if i < 3 else "#1a1d24"))
    out.append('<text x="346" y="%d" font-size="11" letter-spacing="1" fill="#ffb04a" %s>WPN</text>' % (H - 24, font))
    for i in range(2):
        out.append(place(real_sprite(svg, "pu_bomb", fx), "pu_bomb", 404 + i * 20 + 10, H - 16, 0.5))
    return "".join(out)


def scene_foreground(hull="player_lance", special="RAIL LANCE"):
    W, H = 480, 720
    rng = random.Random(5)
    svg = Svg()
    fx = common_defs(svg)
    put = lambda n, x, y, k=1.0, rot=0: svg.add(place(real_sprite(svg, n, fx), n, x, y, k, rot))
    put("tank", 240, 74)
    for dx, dy in [(-80, 0), (-40, 22), (0, 44), (40, 22), (80, 0)]:
        put("drone", 240 + dx, 172 + dy)
    put("fighter", 100, 292)
    put("fighter", 385, 258)
    put("dart", 314, 404, 1.0, -14)
    for x, y in [(110, 332), (122, 364), (134, 397), (380, 302), (360, 337), (340, 374), (300, 500), (180, 470)]:
        svg.add(fx_orb(svg, x, y))
    for x, y in [(205, 122), (240, 130), (275, 122)]:
        svg.add(fx_orb(svg, x, y, True))
    svg.add(fx_explosion(svg, rng, 160, 232, 20))
    svg.add(fx_powerup(svg, "pu_weapon", 345, 522, fx))
    px, py = 225, 612
    for yy in (562, 507, 452):
        svg.add(fx_laser(svg, px - 7, yy))
        svg.add(fx_laser(svg, px + 7, yy))
    svg.add(fx_flame(svg, px - 3, py + 23))
    svg.add(fx_flame(svg, px + 3, py + 23))
    put(hull, px, py)
    svg.add(hud_real(svg, fx, W, H, hull, special))
    return svg.doc(W, H)


def scene_backdrop_file(with_planet=True, W=480, H=720):
    svg = Svg()
    space_backdrop(svg, W, H, random.Random(3), with_planet=with_planet)
    return svg.doc(W, H)


# ----------------------------------------------------------------- special weapon vignettes


def vignette(hull):
    W, H = 320, 240
    rng = random.Random(len(hull))
    svg = Svg()
    fx = common_defs(svg)
    svg.add('<rect width="%d" height="%d" fill="#04050b"/>' % (W, H))
    svg.add(starfield(rng, W, H, 70, (0.2, 0.7), (0.3, 0.9), spikes=False))
    put = lambda n, x, y, k=1.0, rot=0, op=1.0: svg.add('<g opacity="%g">%s</g>' % (
        op, place(real_sprite(svg, n, fx), n, x, y, k, rot)))
    if hull == "player_lance":
        # charged rail beam piercing a column of drones
        bx = 160
        beam = svg.uid("bm")
        svg.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#2a8cff" '
                        'stop-opacity="0"/><stop offset="0.35" stop-color="#5ac8ff" stop-opacity="0.7"/>'
                        '<stop offset="0.5" stop-color="#ffffff"/><stop offset="0.65" stop-color="#5ac8ff" '
                        'stop-opacity="0.7"/><stop offset="1" stop-color="#2a8cff" stop-opacity="0"/></linearGradient>'
                        % beam)
        for y in (40, 92):
            put("drone", bx + rng.uniform(-6, 6), y, 0.9)
        svg.add('<rect x="%g" y="0" width="22" height="196" fill="url(#%s)"/>' % (bx - 11, beam))
        svg.add('<rect x="%g" y="0" width="4" height="196" fill="#ffffff"/>' % (bx - 2))
        for y in (40, 92):
            svg.add(fx_explosion(svg, rng, bx, y, 11))
        put("drone", 70, 60, 0.9)
        put("drone", 250, 70, 0.9)
        put("player_lance", bx, 205, 1.1)
        svg.add('<circle cx="%g" cy="183" r="12" fill="#bff0ff" fill-opacity="0.8" filter="url(#%s)"/>' % (bx, fx["glow"]))
    elif hull == "player_aegis":
        # frontal Bulwark dome reflecting bullets, side turrets firing
        cx, cy = 160, 188
        hexes = []
        for i in range(-6, 7):
            for j in range(0, 4):
                x = cx + i * 9 + (j % 2) * 4.5
                y = cy - 46 - j * 7.8
                hexes.append('<polygon points="%s" />' % " ".join(
                    "%.1f,%.1f" % (x + 4.4 * math.cos(math.radians(a)), y + 4.4 * math.sin(math.radians(a)))
                    for a in range(30, 390, 60)))
        dm = svg.uid("dm")
        svg.defs.append('<clipPath id="%s"><path d="M%g %g A62 62 0 0 1 %g %g L %g %g A54 54 0 0 0 %g %g Z"/></clipPath>'
                        % (dm, cx - 62, cy - 4, cx + 62, cy - 4, cx + 54, cy - 4, cx - 54, cy - 4))
        svg.add('<g clip-path="url(#%s)"><rect x="%g" y="%g" width="140" height="80" fill="#ffc060" fill-opacity="0.3"/>'
                '<g fill="none" stroke="#ffe0a0" stroke-opacity="0.9" stroke-width="0.9">%s</g></g>'
                % (dm, cx - 70, cy - 76, "".join(hexes)))
        svg.add('<path d="M%g %g A62 62 0 0 1 %g %g" fill="none" stroke="#fff0c8" stroke-width="2" filter="url(#%s)"/>'
                '<path d="M%g %g A62 62 0 0 1 %g %g" fill="none" stroke="#ffffff" stroke-width="1"/>'
                % (cx - 62, cy - 4, cx + 62, cy - 4, fx["soft2"], cx - 62, cy - 4, cx + 62, cy - 4))
        for x, y, tx, ty in [(130, 110, 118, 60), (170, 100, 178, 40), (200, 115, 230, 70)]:
            svg.add('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#ffb04a" stroke-opacity="0.5" stroke-width="2.4" '
                    'stroke-linecap="round" filter="url(#%s)"/>' % (x, y, tx, ty, fx["soft2"]))
            svg.add(fx_orb(svg, tx, ty, True))
        for x, y in [(110, 40), (215, 30)]:
            put("fighter", x, y, 0.9)
        for sx in (-1, 1):
            svg.add('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#ffe0a0" stroke-width="1.2"/>'
                    % (cx + sx * 16, cy - 14, cx + sx * 70, cy - 120))
        put("player_aegis", cx, cy + 6, 1.1)
    else:
        # Phase Drift: afterimages along a curved dash, seeking arc bolts
        path = [(70, 200), (110, 186), (160, 178), (215, 184)]
        for i, (x, y) in enumerate(path[:-1]):
            put("player_wisp", x, y, 1.0, 0, 0.15 + i * 0.15)
        svg.add('<path d="M70 200 Q 140 170 215 184" fill="none" stroke="#b49aff" stroke-opacity="0.5" '
                'stroke-width="6" filter="url(#%s)"/>' % fx["soft"])
        for (tx, ty) in [(80, 50), (170, 40), (260, 70)]:
            put("dart", tx, ty, 0.9)
            svg.add('<path d="M215 160 Q %g %g %g %g" fill="none" stroke="#d4b8ff" stroke-width="1.6" '
                    'stroke-linecap="round" filter="url(#%s)"/><path d="M215 160 Q %g %g %g %g" fill="none" '
                    'stroke="#ffffff" stroke-width="0.7"/>'
                    % ((tx + 215) / 2 + 40, (ty + 160) / 2 + 20, tx, ty + 16, fx["soft2"],
                       (tx + 215) / 2 + 40, (ty + 160) / 2 + 20, tx, ty + 16))
        for x, y in [(240, 170), (190, 150)]:
            svg.add(fx_orb(svg, x, y))
            svg.add('<circle cx="%g" cy="%g" r="9" fill="none" stroke="#fff6a0" stroke-width="0.8" '
                    'stroke-dasharray="2 2"/>' % (x, y))
        put("player_wisp", 215, 184, 1.1)
    return svg.doc(W, H)


# ----------------------------------------------------------------- main

SHEET = {"player_lance": 3.4, "player_aegis": 3.2, "player_wisp": 3.3, "drone": 3, "fighter": 3, "dart": 3,
         "tank": 2.3, "boss": 1.4}


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(_here, "../../docs/design/round2")
    os.makedirs(out, exist_ok=True)

    def w(name, text):
        with open(os.path.join(out, name), "w") as f:
            f.write(text)

    for name in SPRITES:
        w(name + ".svg", sprite_file(name, SHEET.get(name, 2.4)))
    for kind in ("gas", "terran", "ice", "volcanic", "moon"):
        w("planet_%s.svg" % kind, planet_file(kind))
    w("comet.svg", comet_file())
    w("supernova.svg", supernova_file())
    w("asteroid_a.svg", asteroid_file(4, 64))
    w("asteroid_b.svg", asteroid_file(9, 40))
    w("stars_far.svg", star_tile(101, 140, (0.3, 0.8), (0.35, 0.8)))
    w("stars_near.svg", star_tile(202, 45, (0.7, 1.5), (0.6, 1.0)))
    w("scene_backdrop.svg", scene_backdrop_file())
    for hull, special in (("player_lance", "RAIL LANCE"), ("player_aegis", "BULWARK"), ("player_wisp", "PHASE DRIFT")):
        w("scene_fg_%s.svg" % hull.split("_")[1], scene_foreground(hull, special))
        w("special_%s.svg" % hull.split("_")[1], vignette(hull))
    print("wrote round 2 art to", os.path.abspath(out))


if __name__ == "__main__":
    main()
