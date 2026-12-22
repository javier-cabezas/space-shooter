#!/usr/bin/env python3
"""Sprites for the campaign's missions in the locked round 2 style: painted hard-surface metal lit
from the upper left, with glow kept for what is a light.

  - station_halfway : Halfway, the bar you inherit, along the bottom of the field (360 x 72)
  - tab             : what a regular owes, thrown from a moving ship (30 x 30, round and gold)
  - bill            : one of the Tally's bills, to leave alone (30 x 30, square and red)
  - map_open, map_beaten, map_locked : a mission's marker on the star chart (52 x 52)
  - kind_*          : what a mission asks for, drawn on its marker (28 x 28)

A tab and a bill differ in outline as well as colour, so they can be told apart without it. So do the three markers: a beaten one has a tick and a locked one a padlock.
"""

import math
import os

LIGHT, MID, DARK = (168, 172, 182), (104, 110, 122), (42, 46, 56)
WARM = (255, 190, 104)
NEON = (255, 112, 92)


def hexc(c, k=1.0):
    return "#%02x%02x%02x" % tuple(max(0, min(255, round(v * k))) for v in c)


def linear(name, stops, x2=0, y2=1):
    return '<linearGradient id="%s" x1="0" y1="0" x2="%s" y2="%s">%s</linearGradient>' % (
        name, x2, y2, "".join('<stop offset="%s" stop-color="%s"/>' % s for s in stops))


def glow(name, col):
    return ('<radialGradient id="%s"><stop offset="0" stop-color="%s" stop-opacity="0.85"/>'
            '<stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>' % (name, hexc(col), hexc(col)))


def svg(w, h, defs, body):
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">'
            '<defs>%s</defs>%s</svg>' % (w, h, w, h, "".join(defs), "".join(body)))


# The sign's letters as strokes on a 4 x 6 grid, so the art needs no font.
LETTERS = {
    "H": [[(0, 0), (0, 6)], [(4, 0), (4, 6)], [(0, 3), (4, 3)]],
    "A": [[(0, 6), (2, 0), (4, 6)], [(0.8, 4), (3.2, 4)]],
    "L": [[(0, 0), (0, 6), (4, 6)]],
    "F": [[(4, 0), (0, 0), (0, 6)], [(0, 3), (3, 3)]],
    "W": [[(0, 0), (1, 6), (2, 2), (3, 6), (4, 0)]],
    "Y": [[(0, 0), (2, 3), (4, 0)], [(2, 3), (2, 6)]],
}


def sign(text, x, y, k, step):
    paths = []
    for i, ch in enumerate(text):
        for line in LETTERS[ch]:
            paths.append("M" + " L".join("%.2f %.2f" % (x + i * step + px * k, y + py * k) for px, py in line))
    d = " ".join(paths)
    common = 'fill="none" stroke-linecap="round" stroke-linejoin="round"'
    return [
        '<path d="%s" %s stroke="%s" stroke-width="4.6" opacity="0.35" filter="url(#blur)"/>' % (d, common, hexc(NEON)),
        '<path d="%s" %s stroke="%s" stroke-width="1.7"/>' % (d, common, hexc(NEON)),
        '<path d="%s" %s stroke="#ffe9e0" stroke-width="0.7"/>' % (d, common),
    ]


def station():
    w, h = 360, 72
    defs = [
        linear("hull", [(0, hexc(LIGHT)), (0.35, hexc(MID)), (1, hexc(DARK))]),
        linear("low", [(0, hexc(MID, 0.8)), (0.5, hexc(DARK, 1.1)), (1, hexc(DARK, 0.6))]),
        linear("patch", [(0, "#9a6a4a"), (1, "#54382c")]),
        linear("lamp", [(0, "#fff0cc"), (1, hexc(WARM))]),
        glow("warm", WARM),
        glow("red", NEON),
        '<filter id="blur" x="-20%" y="-60%" width="140%" height="220%"><feGaussianBlur stdDeviation="1.8"/></filter>',
    ]
    b = []

    def box(x, y, bw, bh, fill, r=3.0):
        b.append('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" rx="%.1f" fill="url(#%s)" stroke="#14171d" '
                 'stroke-width="0.9"/>' % (x, y, bw, bh, r, fill))
        b.append('<path d="M%.1f %.1f H%.1f" stroke="#fff" stroke-opacity="0.32" stroke-width="0.8"/>'
                 % (x + r, y + 0.9, x + bw - r))

    def window(x, y, ww, wh, lit=True):
        if lit:
            b.append('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="url(#warm)" opacity="0.55"/>'
                     % (x + ww / 2, y + wh / 2, ww * 1.1, wh * 1.5))
        b.append('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" rx="1.2" fill="%s" stroke="#14171d" '
                 'stroke-width="0.6"/>' % (x, y, ww, wh, "url(#lamp)" if lit else "#1a1e27"))

    # Masts behind everything: a dish on the left, a leaning aerial on the right.
    b.append('<path d="M58 40 V18" stroke="%s" stroke-width="2"/>' % hexc(MID))
    b.append('<path d="M46 12 Q58 26 70 12 Z" fill="url(#hull)" stroke="#14171d" stroke-width="0.8"/>')
    b.append('<path d="M302 40 L309 14 M298 30 L311 27" stroke="%s" stroke-width="1.6"/>' % hexc(MID))
    b.append('<circle cx="309" cy="13" r="7" fill="url(#red)"/><circle cx="309" cy="13" r="1.7" fill="#ffd8cc"/>')
    # The long hull, with the older, lower deck under it.
    box(6, 46, 348, 30, "low", 5)
    box(22, 34, 316, 26, "hull", 5)
    for x in (62, 104, 142, 218, 256, 298):  # panel seams
        b.append('<path d="M%d 36 V59" stroke="#14171d" stroke-opacity="0.55" stroke-width="0.8"/>' % x)
    # Repairs over the years: plates that never matched.
    for x, y, pw, ph in ((108, 38, 26, 12), (306, 42, 24, 14), (30, 50, 20, 8)):
        b.append('<rect x="%d" y="%d" width="%d" height="%d" fill="url(#patch)" stroke="#14171d" stroke-width="0.6"/>'
                 % (x, y, pw, ph))
        for cx, cy in ((x + 2, y + 2), (x + pw - 2, y + 2), (x + 2, y + ph - 2), (x + pw - 2, y + ph - 2)):
            b.append('<circle cx="%.1f" cy="%.1f" r="0.7" fill="#d0b090"/>' % (cx, cy))
    # Cabin windows: not everyone is home.
    for i, lit in enumerate((True, False, True, True)):
        window(36 + i * 17, 41, 9, 6, lit)
    for i, lit in enumerate((True, False, True)):
        window(243 + i * 17, 41, 9, 6, lit)
    # The bar itself: a rounded house in the middle with one long bright window and its sign.
    b.append('<ellipse cx="180" cy="52" rx="84" ry="26" fill="url(#warm)" opacity="0.35"/>')
    b.append('<path d="M126 62 V34 Q126 20 142 20 H218 Q234 20 234 34 V62 Z" fill="url(#hull)" stroke="#14171d" '
             'stroke-width="1"/>')
    b.append('<path d="M131 33 Q132 22.5 143 22 H216" fill="none" stroke="#fff" stroke-opacity="0.4" stroke-width="1"/>')
    window(136, 46, 88, 11)
    for x in (154, 172, 190, 208):
        b.append('<path d="M%d 46 V57" stroke="#3a2a1c" stroke-width="1"/>' % x)
    for x in (147, 181, 199):  # regulars at the bar
        b.append('<path d="M%.1f 57 v-3.4 a2.6 2.6 0 0 1 5.2 0 v3.4 Z M%.1f 50.6 a1.7 1.7 0 1 0 0.01 0 Z" '
                 'fill="#3a2418"/>' % (x - 2.6, x))
    b.append('<rect x="140" y="26" width="80" height="16" rx="3" fill="#12141b" stroke="#000" stroke-width="0.6"/>')
    b.extend(sign("HALFWAY", 145.5, 29.4, 1.5, 10.6))
    # Docking lights at both ends.
    for x in (12, 348):
        b.append('<circle cx="%d" cy="52" r="9" fill="url(#warm)"/><circle cx="%d" cy="52" r="1.9" fill="#fff4dc"/>' % (x, x))
    return svg(w, h, defs, b)


def tab():
    gold = (246, 190, 82)
    defs = [
        '<linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#ffe9ac"/>'
        '<stop offset="0.5" stop-color="%s"/><stop offset="1" stop-color="#7c4e18"/></linearGradient>' % hexc(gold),
        glow("s", gold),
    ]
    b = ['<circle cx="15" cy="15" r="15" fill="url(#s)" opacity="0.6"/>',
         '<circle cx="15.8" cy="16" r="10.6" fill="#000" opacity="0.4"/>',
         '<circle cx="15" cy="15" r="10.4" fill="url(#g)" stroke="#4a2c0c" stroke-width="0.9"/>']
    for i in range(12):  # a milled edge
        a = math.radians(i * 30)
        b.append('<path d="M%.2f %.2f L%.2f %.2f" stroke="#6a4214" stroke-width="0.9"/>'
                 % (15 + math.cos(a) * 8.6, 15 + math.sin(a) * 8.6, 15 + math.cos(a) * 10.0, 15 + math.sin(a) * 10.0))
    b.append('<circle cx="15" cy="15" r="7.6" fill="none" stroke="#6a4214" stroke-width="0.8"/>')
    # A glass, stamped in the middle.
    b.append('<path d="M11 11 H19 L17.8 19.4 H12.2 Z" fill="#6a4214"/>'
             '<path d="M12.3 14 H17.7 L17 18.4 H13 Z" fill="#ffe2a0"/>')
    b.append('<path d="M7.6 11.4 A8.4 8.4 0 0 1 12 7.2" fill="none" stroke="#fff" stroke-opacity="0.8" stroke-width="1.2" '
             'stroke-linecap="round"/>')
    return svg(30, 30, defs, b)


def bill():
    defs = [linear("p", [(0, "#ff8a74"), (0.5, "#d43c30"), (1, "#7c1a18")], x2=1),
            glow("s", (255, 64, 48))]
    b = ['<rect x="0" y="0" width="30" height="30" fill="url(#s)" opacity="0.55"/>',
         '<g transform="rotate(-12 15 15)">',
         '<rect x="7.2" y="5.2" width="17" height="22" fill="#000" opacity="0.4"/>',
         '<path d="M6 4 H19 L23 8 V26 H6 Z" fill="url(#p)" stroke="#3c0c0a" stroke-width="0.9"/>',
         '<path d="M19 4 V8 H23 Z" fill="#ffc0b0" stroke="#3c0c0a" stroke-width="0.6"/>']
    for y, x2 in ((11, 20), (14, 18.4)):
        b.append('<path d="M8.6 %s H%s" stroke="#ffe4dc" stroke-width="1.3"/>' % (y, x2))
    b.append('<path d="M10.4 17.4 L18.6 23.4 M18.6 17.4 L10.4 23.4" stroke="#fff" stroke-width="2" '
             'stroke-linecap="round"/></g>')
    return svg(30, 30, defs, b)


def marker(ring, lit, badge=None):
    """A round instrument set in brushed steel, its rim lit in the colour of its state."""
    defs = [linear("m", [(0, hexc(LIGHT, 1.1)), (0.45, hexc(MID)), (1, hexc(DARK))], x2=1),
            '<radialGradient id="d" cx="0.42" cy="0.36" r="0.8"><stop offset="0" stop-color="#26303f"/>'
            '<stop offset="1" stop-color="#090c14"/></radialGradient>',
            glow("g", ring)]
    b = []
    if lit:
        b.append('<circle cx="26" cy="26" r="26" fill="url(#g)" opacity="0.55"/>')
    b += ['<circle cx="26.8" cy="27.2" r="20.6" fill="#000" opacity="0.45"/>',
          '<circle cx="26" cy="26" r="20" fill="url(#m)" stroke="#10131a" stroke-width="0.9"/>',
          '<circle cx="26" cy="26" r="16.6" fill="url(#d)" stroke="#05070c" stroke-width="0.8"/>',
          '<circle cx="26" cy="26" r="17.4" fill="none" stroke="%s" stroke-width="1.8" opacity="%s"/>'
          % (hexc(ring), 1 if lit else 0.55),
          '<path d="M10.5 18 A17.4 17.4 0 0 1 22 9.2" fill="none" stroke="#fff" stroke-opacity="0.55" '
          'stroke-width="1" stroke-linecap="round"/>']
    for a in (45, 135, 225, 315):  # rivets
        r = math.radians(a)
        b.append('<circle cx="%.2f" cy="%.2f" r="0.9" fill="#d5d9e0" stroke="#1a1d25" stroke-width="0.4"/>'
                 % (26 + math.cos(r) * 18.7, 26 + math.sin(r) * 18.7))
    if badge:
        b.append('<circle cx="40" cy="40" r="8.6" fill="#0c1018" stroke="%s" stroke-width="1.4"/>' % hexc(ring))
        b.append(badge)
    return svg(52, 52, defs, b)


TICK = ('<path d="M36 40.4 L39 43.4 L44.4 36.8" fill="none" stroke="#c8ffd6" stroke-width="2.4" '
        'stroke-linecap="round" stroke-linejoin="round"/>')
PADLOCK = ('<path d="M37.4 39.6 V37.6 a2.6 2.6 0 0 1 5.2 0 V39.6" fill="none" stroke="#c4cad4" stroke-width="1.5"/>'
           '<rect x="35.9" y="39.4" width="8.2" height="5.8" rx="1.1" fill="#c4cad4"/>'
           '<circle cx="40" cy="42.2" r="1" fill="#10131a"/>')


def kind(paths, col="#ffe6c0"):
    """One glyph in even strokes on a 28 unit square, with a soft shadow so it reads on the dial."""
    common = 'fill="none" stroke-linecap="round" stroke-linejoin="round"'
    b = []
    for d, w, fill in paths:
        f = 'fill="%s"' % col if fill else common
        b.append('<path d="%s" %s stroke="#000" stroke-opacity="0.5" stroke-width="%s" transform="translate(0.7 0.9)"/>'
                 % (d, common, w))
        b.append('<path d="%s" %s stroke="%s" stroke-width="%s" stroke-linejoin="round"/>' % (d, f, col, w)
                 if fill else '<path d="%s" %s stroke="%s" stroke-width="%s"/>' % (d, common, col, w))
    return svg(28, 28, [], b)


KINDS = {
    # formations coming down
    "waves": kind([("M7 6 L14 10.5 L21 6", 2.2, False), ("M7 12 L14 16.5 L21 12", 2.2, False),
                   ("M7 18 L14 22.5 L21 18", 2.2, False)]),
    # a shield
    "defend": kind([("M14 4.5 L22 7.5 V13.5 C22 18.8 18.6 22 14 24 C9.4 22 6 18.8 6 13.5 V7.5 Z", 2, False),
                    ("M14 9 V19 M10 13 H18", 1.8, False)]),
    # a tab falling into a tray
    "catch": kind([("M14 5 a3.6 3.6 0 1 0 0.01 0 Z", 1.8, False), ("M5.5 14.5 V22.5 H22.5 V14.5", 2.2, False),
                   ("M11 15.6 L14 18.4 L17 15.6", 1.8, False)]),
    # a ring to stay inside
    "hold": kind([("M14 5 A9 9 0 0 1 23 14 M23 14 A9 9 0 0 1 14 23", 2.4, False),
                  ("M11 23 A9 9 0 0 1 5 17 M5 11 A9 9 0 0 1 11 5.4", 2, False),
                  ("M14 10.4 L17 17 L14 15.4 L11 17 Z", 1.2, True)]),
    # a stopwatch
    "race": kind([("M14 7.4 a8 8 0 1 0 0.01 0 Z", 2, False), ("M12 4 H16 M14 4 V7", 1.8, False),
                  ("M14 15.4 L17.6 11.6", 2, False), ("M20.6 7.4 L22 8.8", 1.8, False)]),
    # the front of a big ship with one eye
    "boss": kind([("M4.5 8 L10 10 H18 L23.5 8 L22 17.5 L17.4 23 H10.6 L6 17.5 Z", 1.9, False),
                  ("M14 13 a2.6 2.6 0 1 0 0.01 0 Z", 1.4, True), ("M4.5 8 V4.6 M23.5 8 V4.6", 1.8, False)], "#ffb0a0"),
}


def all_mission_sprites():
    sprites = {"station_halfway": station(), "tab": tab(), "bill": bill(),
               "map_open": marker((255, 190, 96), True),
               "map_beaten": marker((104, 226, 138), True, TICK),
               "map_locked": marker((120, 130, 148), False, PADLOCK)}
    sprites.update({"kind_" + name: text for name, text in KINDS.items()})
    return sprites


if __name__ == "__main__":
    out_dir = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                            "..", "..", "assets", "src", "sprites"))
    os.makedirs(out_dir, exist_ok=True)
    for name, text in all_mission_sprites().items():
        with open(os.path.join(out_dir, name + ".svg"), "w", encoding="utf-8") as f:
            f.write(text)
        print("wrote", name + ".svg")
