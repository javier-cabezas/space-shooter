#!/usr/bin/env python3
"""Ship part icons in the locked round 2 style: painted hard-surface metal lit from the upper
left, one accent colour per part, glowing elements drawn additively.

Each part line gets an icon (part_<line>), and each kind a stock icon (part_stock_<kind>): the
same piece in bare grey with nothing lit, or an empty socket where nothing is fitted (the
shield emitter and module bay). Icons are 40 x 40 design units; the game draws them at 16 to
56 units on the loadout, the trader and the found-part notice.

    python3 tools/art/gen_parts.py            # writes the review sheet in docs/design/parts
    (export_game_art.py writes the icons themselves into assets/src/sprites)
"""

import math
import os
import re
import subprocess
import shutil
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SIZE = 40

# Accent colours: one per part, chosen to read apart at 16 units.
ACCENTS = {
    "plasma_core": (70, 170, 255),
    "swept_wings": (214, 140, 40),
    "ion_engine": (110, 170, 255),
    "alloy_plating": (200, 120, 52),
    "fusion_reactor": (255, 128, 48),
    "shield_emitter": (90, 220, 240),
    "tractor_module": (110, 235, 130),
    "salvage_scanner": (255, 196, 70),
}
STEEL = ((176, 182, 192), (112, 118, 130), (52, 56, 66))  # light, mid, dark
BARE = ((128, 128, 132), (90, 90, 94), (44, 44, 48))


def hexc(c, k=1.0):
    return "#%02x%02x%02x" % tuple(max(0, min(255, round(v * k))) for v in c)


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


class Icon:
    """One icon's SVG: shared gradients for the metal and the glows."""

    def __init__(self, prefix, metal, accent, lit):
        self.p = prefix
        self.metal = metal
        self.accent = accent
        self.lit = lit
        self.defs = []
        self.body = []
        light, mid, dark = metal
        # Metal lit from the upper left: highlight, soft terminator, dark lower-right edge.
        self.defs.append(
            '<linearGradient id="%sm" x1="0" y1="0" x2="1" y2="1">'
            '<stop offset="0" stop-color="%s"/><stop offset="0.45" stop-color="%s"/>'
            '<stop offset="1" stop-color="%s"/></linearGradient>' % (self.p, hexc(light), hexc(mid), hexc(dark)))
        self.defs.append(
            '<linearGradient id="%sa" x1="0" y1="0" x2="1" y2="1">'
            '<stop offset="0" stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient>'
            % (self.p, hexc(mix(accent, (255, 255, 255), 0.25)), hexc(accent, 0.55)))
        self.defs.append(
            '<radialGradient id="%sg"><stop offset="0" stop-color="#ffffff"/>'
            '<stop offset="0.3" stop-color="%s"/><stop offset="1" stop-color="%s" stop-opacity="0"/>'
            '</radialGradient>' % (self.p, hexc(accent), hexc(accent)))
        self.defs.append('<filter id="%sb" x="-60%%" y="-60%%" width="220%%" height="220%%">'
                         '<feGaussianBlur stdDeviation="1.6"/></filter>' % self.p)
        self.defs.append('<filter id="%ss" x="-30%%" y="-30%%" width="160%%" height="160%%">'
                         '<feGaussianBlur stdDeviation="0.9"/></filter>' % self.p)

    def metal_fill(self):
        return "url(#%sm)" % self.p

    def accent_fill(self):
        return "url(#%sa)" % self.p if self.lit else hexc(self.metal[1], 0.8)

    def add(self, s):
        self.body.append(s)

    def shadow(self, d):
        """A soft drop shadow down and to the right of a shape."""
        self.add('<path d="%s" transform="translate(1.2 1.6)" fill="#000" opacity="0.5" filter="url(#%ss)"/>'
                 % (d, self.p))

    def plate(self, d, fill=None, edge=0.35):
        self.shadow(d)
        self.add('<path d="%s" fill="%s" stroke="%s" stroke-width="0.7"/>'
                 % (d, fill or self.metal_fill(), hexc(self.metal[2], 0.6)))
        if edge:
            # Bright rim on the lit (upper-left) edges.
            self.add('<path d="%s" fill="none" stroke="#ffffff" stroke-opacity="%g" stroke-width="0.5" '
                     'transform="translate(-0.25 -0.25)"/>' % (d, edge))

    def line(self, x1, y1, x2, y2, alpha=0.45, w=0.5):
        self.add('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#000" stroke-opacity="%g" stroke-width="%g"/>'
                 % (x1, y1, x2, y2, alpha, w))

    def rivet(self, x, y, r=0.8):
        self.add('<circle cx="%g" cy="%g" r="%g" fill="%s"/><circle cx="%g" cy="%g" r="%g" fill="#fff" opacity="0.5"/>'
                 % (x, y, r, hexc(self.metal[2]), x - r * 0.3, y - r * 0.3, r * 0.4))

    def glow(self, cx, cy, r, alpha=0.9):
        """A light source: additive soft glow, only when the part is lit."""
        if not self.lit:
            return
        self.add('<circle cx="%g" cy="%g" r="%g" fill="url(#%sg)" opacity="%g" '
                 'style="mix-blend-mode:screen"/>' % (cx, cy, r, self.p, alpha))

    def lens(self, cx, cy, r):
        """A glowing window in the accent colour (dark glass when unlit)."""
        if self.lit:
            self.add('<circle cx="%g" cy="%g" r="%g" fill="%s"/>' % (cx, cy, r, hexc(self.accent, 0.7)))
            self.add('<circle cx="%g" cy="%g" r="%g" fill="%s"/>' % (cx, cy, r * 0.62, hexc(mix(self.accent, (255, 255, 255), 0.55))))
            self.glow(cx, cy, r * 2.6, 0.75)
        else:
            self.add('<circle cx="%g" cy="%g" r="%g" fill="#1a1c22"/>' % (cx, cy, r))
            self.add('<circle cx="%g" cy="%g" r="%g" fill="#ffffff" opacity="0.18"/>' % (cx - r * 0.35, cy - r * 0.35, r * 0.35))

    def doc(self):
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">'
                '<defs>%s</defs>%s</svg>' % (SIZE, SIZE, SIZE, SIZE, "".join(self.defs), "".join(self.body)))


# ---------------------------------------------------------------- the pieces


def plasma_core(ic):
    # A squat chamber with a barrel on top and a plasma window.
    ic.plate("M14 6 h12 v7 h-12 z")                            # barrel collar
    ic.plate("M17 2 h6 v5 h-6 z", edge=0.25)                   # muzzle
    ic.plate("M9 12 h22 l3 4 v14 l-3 5 h-22 l-3 -5 v-14 z")    # chamber
    ic.line(9, 30, 31, 30)
    ic.line(13, 13, 13, 34, 0.3)
    ic.line(27, 13, 27, 34, 0.3)
    ic.add('<rect x="15" y="17" width="10" height="10" rx="2" fill="%s"/>' % ("#10131a"))
    ic.lens(20, 22, 4)
    for x, y in ((10.5, 16), (29.5, 16), (10.5, 31), (29.5, 31)):
        ic.rivet(x, y)


def swept_wings(ic):
    # A pair of swept wings joined at a root spar, seen from above.
    left = "M19 15 L4 30 L5 34 L19 27 z"
    right = "M21 15 L36 30 L35 34 L21 27 z"
    ic.plate(left)
    ic.plate(right)
    ic.plate("M17 10 h6 v21 h-6 z")                            # root spar
    # Accent stripes along the leading edges.
    ic.add('<path d="M18.5 17 L6 29.5 L7 31 L18.5 20 z" fill="%s"/>' % ic.accent_fill())
    ic.add('<path d="M21.5 17 L34 29.5 L33 31 L21.5 20 z" fill="%s"/>' % ic.accent_fill())
    ic.line(12, 24, 13, 29, 0.35)
    ic.line(28, 24, 27, 29, 0.35)
    ic.rivet(20, 13)
    ic.rivet(20, 28)
    if ic.lit:  # wingtip lights
        ic.add('<circle cx="5.2" cy="32" r="0.9" fill="#ff6a5a"/><circle cx="34.8" cy="32" r="0.9" fill="#6aff9a"/>')


def ion_engine(ic):
    # A thruster: mount block, then a flared nozzle bell with blue fire inside.
    # Drawn high in the box so the plume and its glow end inside it.
    ic.plate("M13 2 h14 v9 h-14 z")
    ic.line(13, 6.5, 27, 6.5, 0.35)
    ic.plate("M15 10 h10 l7 17 h-24 z")
    ic.line(17, 15, 23, 15, 0.3)
    ic.line(13.5, 21.5, 26.5, 21.5, 0.3)
    ic.add('<ellipse cx="20" cy="27" rx="12" ry="3.2" fill="%s"/>' % hexc(ic.metal[2]))
    if ic.lit:
        ic.add('<ellipse cx="20" cy="27" rx="10" ry="2.3" fill="%s"/>' % hexc(ic.accent))
        ic.add('<path d="M12 28 Q20 38 28 28 z" fill="%s" opacity="0.85" filter="url(#%sb)"/>' % (hexc(ic.accent), ic.p))
        ic.glow(20, 29, 9, 0.8)
        ic.add('<ellipse cx="20" cy="27" rx="6" ry="1.4" fill="#ffffff" opacity="0.9"/>')
    else:
        ic.add('<ellipse cx="20" cy="27" rx="10" ry="2.3" fill="#15171c"/>')
    ic.rivet(15, 4.5)
    ic.rivet(25, 4.5)


def alloy_plating(ic):
    # Three overlapping armour plates, bolted, with a hazard band.
    ic.plate("M6 8 h20 l4 4 v8 h-24 z")
    ic.plate("M10 15 h22 l3 4 v9 h-25 z")
    ic.plate("M5 22 h24 l4 4 v8 h-28 z")
    ic.add('<path d="M5 30 h28 v4 h-28 z" fill="%s"/>' % ic.accent_fill())
    if ic.lit:
        for x in range(7, 33, 5):
            ic.add('<path d="M%g 30 l2 0 l-2 4 l-2 0 z" fill="#1b1b1f" opacity="0.75"/>' % x)
    for x, y in ((8, 11), (23, 11), (13, 18), (29, 18), (8, 25), (26, 25)):
        ic.rivet(x, y)
    ic.line(6, 26.5, 33, 26.5, 0.25)


def fusion_reactor(ic):
    # A ring housing round a glowing fusion bottle.
    ic.shadow("M20 5 a15 15 0 1 1 -0.01 0 z")
    ic.add('<circle cx="20" cy="20" r="15" fill="%s" stroke="%s" stroke-width="0.7"/>'
           % (ic.metal_fill(), hexc(ic.metal[2], 0.6)))
    ic.add('<circle cx="19.7" cy="19.7" r="15" fill="none" stroke="#fff" stroke-opacity="0.3" stroke-width="0.5"/>')
    ic.add('<circle cx="20" cy="20" r="9" fill="#101218"/>')
    for i in range(8):
        a = i * math.pi / 4
        ic.rivet(20 + math.cos(a) * 12.2, 20 + math.sin(a) * 12.2, 0.75)
    if ic.lit:
        ic.glow(20, 20, 16, 0.85)
        ic.add('<circle cx="20" cy="20" r="6.5" fill="%s"/>' % hexc(ic.accent, 0.9))
        ic.add('<circle cx="20" cy="20" r="3.6" fill="%s"/>' % hexc(mix(ic.accent, (255, 255, 230), 0.6)))
        ic.add('<ellipse cx="20" cy="20" rx="8" ry="2.4" fill="none" stroke="#fff4d8" stroke-width="0.6" opacity="0.7" '
               'transform="rotate(-30 20 20)"/>')
    else:
        ic.add('<circle cx="20" cy="20" r="6.5" fill="%s"/>' % hexc(ic.metal[2], 0.8))
        ic.add('<circle cx="18.6" cy="18.6" r="2" fill="#fff" opacity="0.15"/>')


def socket(ic, label_shape):
    """An empty mount: a recessed socket with a dashed outline."""
    ic.add('<rect x="7" y="7" width="26" height="26" rx="4" fill="#0e1016" stroke="%s" stroke-width="1" '
           'stroke-dasharray="3 2"/>' % hexc(BARE[0], 0.9))
    ic.add('<rect x="7.5" y="7.5" width="25" height="25" rx="3.6" fill="none" stroke="#000" stroke-opacity="0.6" '
           'stroke-width="1.2" transform="translate(0.6 0.8)"/>')
    for x, y in ((10, 10), (30, 10), (10, 30), (30, 30)):
        ic.rivet(x, y, 0.7)
    ic.add(label_shape)


def shield_emitter(ic):
    # A dish on a post, throwing shield arcs.
    if ic.lit:
        for r, a in ((15, 0.35), (11.5, 0.6)):
            ic.add('<path d="M%g %g A %g %g 0 0 1 %g %g" fill="none" stroke="%s" stroke-width="1.6" opacity="%g" '
                   'stroke-linecap="round"/>' % (20 - r, 19, r, r, 20 + r, 19, hexc(ic.accent), a))
        ic.glow(20, 15, 13, 0.55)
    ic.plate("M9 19 Q20 8 31 19 L28 23 Q20 16 12 23 z")        # dish
    ic.plate("M18 20 h4 v9 h-4 z", edge=0.2)                   # post
    ic.plate("M11 29 h18 l2 5 h-22 z")                         # base
    ic.line(11, 31.5, 30, 31.5, 0.3)
    ic.lens(20, 17.5, 2.2)
    ic.rivet(13, 31)
    ic.rivet(27, 31)


def tractor_module(ic):
    # A module box with two emitter prongs and a green beam between them.
    ic.plate("M8 18 h24 v14 h-24 z")
    ic.line(8, 24, 32, 24, 0.3)
    ic.plate("M10 7 h5 v12 h-5 z", edge=0.25)
    ic.plate("M25 7 h5 v12 h-5 z", edge=0.25)
    if ic.lit:
        ic.add('<path d="M15 9 Q20 13 25 9 L25 12 Q20 16 15 12 z" fill="%s" opacity="0.8" filter="url(#%sb)"/>'
               % (hexc(ic.accent), ic.p))
        ic.glow(20, 11, 9, 0.6)
        for x in (12.5, 27.5):
            ic.add('<circle cx="%g" cy="8" r="1.4" fill="%s"/>' % (x, hexc(mix(ic.accent, (255, 255, 255), 0.5))))
    ic.add('<rect x="12" y="26" width="16" height="3" rx="1" fill="%s"/>' % ic.accent_fill())
    for x, y in ((10, 20), (30, 20), (10, 30), (30, 30)):
        ic.rivet(x, y, 0.7)


def salvage_scanner(ic):
    # A module box with a scanner screen and a small dish.
    ic.plate("M7 14 h26 v19 h-26 z")
    ic.add('<rect x="10" y="17" width="15" height="12" rx="1.5" fill="#0d1012"/>')
    if ic.lit:
        ic.add('<rect x="11" y="18" width="13" height="10" rx="1" fill="%s" opacity="0.28"/>' % hexc(ic.accent))
        ic.add('<path d="M17.5 23 L23 19.5" stroke="%s" stroke-width="0.9"/>' % hexc(ic.accent))
        ic.add('<circle cx="17.5" cy="23" r="4.5" fill="none" stroke="%s" stroke-width="0.5" opacity="0.8"/>' % hexc(ic.accent))
        ic.add('<circle cx="20.5" cy="21" r="0.9" fill="%s"/>' % hexc(mix(ic.accent, (255, 255, 255), 0.5)))
        ic.glow(17.5, 23, 9, 0.4)
    ic.plate("M27 17 h4 v12 h-4 z", edge=0.2)
    ic.plate("M24 6 Q29 4 33 9 L29 12 z", edge=0.25)            # dish
    ic.line(29.5, 11, 29, 14, 0.6, 0.8)
    for x, y in ((9, 31), (31, 31)):
        ic.rivet(x, y, 0.7)


PIECES = [
    ("plasma_core", "core", plasma_core),
    ("swept_wings", "wings", swept_wings),
    ("ion_engine", "engine", ion_engine),
    ("alloy_plating", "plating", alloy_plating),
    ("fusion_reactor", "reactor", fusion_reactor),
    ("shield_emitter", "shield", shield_emitter),
    ("tractor_module", "module", tractor_module),
    ("salvage_scanner", None, salvage_scanner),
]


def icon(line, lit=True):
    ic = Icon("i_%s_%d_" % (line, lit), STEEL if lit else BARE, ACCENTS[line], lit)
    dict((p[0], p[2]) for p in PIECES)[line](ic)
    return ic.doc()


def stock_icon(kind):
    """The stock part: the bare grey piece, or an empty socket for the shield and module."""
    if kind == "shield":
        ic = Icon("s_shield_", BARE, ACCENTS["shield_emitter"], False)
        socket(ic, '<path d="M13 22 Q20 14 27 22" fill="none" stroke="%s" stroke-width="1.2" stroke-dasharray="2 1.6"/>'
               % hexc(BARE[0], 0.8))
        return ic.doc()
    if kind == "module":
        ic = Icon("s_module_", BARE, ACCENTS["tractor_module"], False)
        socket(ic, '<path d="M16 20 h8 M20 16 v8" stroke="%s" stroke-width="1.3"/>' % hexc(BARE[0], 0.8))
        return ic.doc()
    line = next(p[0] for p in PIECES if p[1] == kind)
    return icon(line, lit=False)


def all_icons():
    """name -> svg for every part icon the game draws (src/game/parts.cpp part_icons())."""
    out = {}
    for line, kind, _ in PIECES:
        out["part_" + line] = icon(line)
        if kind is not None:
            out["part_stock_" + kind] = stock_icon(kind)
    return out


def sheet():
    """A review sheet: every icon large and at in-game sizes, on the menu panel colour."""
    icons = all_icons()
    names = [n for n in icons if not n.startswith("part_stock")] + [n for n in icons if n.startswith("part_stock")]
    cols, cell = 8, 150
    rows = (len(names) + cols - 1) // cols
    w, h = cols * cell + 40, rows * cell + 90
    parts = ['<rect width="%d" height="%d" fill="#0b0d14"/>' % (w, h),
             '<text x="20" y="38" font-family="DejaVu Sans Mono, monospace" font-size="22" fill="#e8dcc8">Ship part icons (40 units, '
             'shown at 2x, 1x and 0.5x)</text>']
    for i, n in enumerate(names):
        x, y = 20 + (i % cols) * cell, 60 + (i // cols) * cell
        body = icons[n].split(">", 1)[1].rsplit("</svg>", 1)[0]
        # The smaller copies use the defs of the first, so each id appears once in the sheet.
        bare = re.sub(r"<defs>.*?</defs>", "", body, flags=re.S)
        parts.append('<rect x="%d" y="%d" width="%d" height="%d" rx="6" fill="#141826" stroke="#3a3f52"/>'
                     % (x, y, cell - 12, cell - 12))
        parts.append('<g transform="translate(%d %d) scale(2)">%s</g>' % (x + 6, y + 4, body))
        parts.append('<g transform="translate(%d %d) scale(1)">%s</g>' % (x + 92, y + 30, bare))
        parts.append('<g transform="translate(%d %d) scale(0.5)">%s</g>' % (x + 100, y + 74, bare))
        parts.append('<text x="%d" y="%d" font-family="DejaVu Sans Mono, monospace" font-size="11" fill="#b8b0a0">%s</text>'
                     % (x + 6, y + cell - 22, n[5:]))
    return '<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d">%s</svg>' % (w, h, "".join(parts))


def main():
    out_dir = os.path.join(ROOT, "docs", "design", "parts")
    os.makedirs(out_dir, exist_ok=True)
    svg_path = os.path.join(out_dir, "part_icons.svg")
    with open(svg_path, "w", encoding="utf-8") as f:
        f.write(sheet())
    resvg = shutil.which("resvg") or (sys.argv[1] if len(sys.argv) > 1 else None)
    if resvg:
        subprocess.run([resvg, svg_path, os.path.join(out_dir, "part_icons.png")], check=True)
    print("wrote", os.path.relpath(out_dir, os.getcwd()))


if __name__ == "__main__":
    main()
