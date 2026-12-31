#!/usr/bin/env python3
"""Sprites for the campaign's missions in the locked round 2 style: painted hard-surface metal lit
from the upper left, with glow kept for what is a light.

  - station_perch   : the Perch, the Ninth's home, along the bottom of the field (360 x 72)
  - parcel          : supplies thrown from a moving ship (30 x 30, a round drum with gold bands)
  - gift            : one of Kane's, to leave alone (30 x 30, a square red box with a bow)
  - map_open, map_beaten, map_locked : a mission's marker on the star chart (52 x 52)
  - kind_*          : what a mission asks for, drawn on its marker (28 x 28)

A parcel and a gift differ in outline as well as colour, so they can be told apart without it. So do
the three markers: a beaten one has a tick and a locked one a padlock.
"""

import math
import os

LIGHT, MID, DARK = (168, 172, 182), (104, 110, 122), (42, 46, 56)
WARM = (255, 190, 104)
NEON = (255, 112, 92)
SIGN = (128, 204, 255)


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
    "C": [[(4, 1), (3, 0), (1, 0), (0, 1), (0, 5), (1, 6), (3, 6), (4, 5)]],
    "E": [[(4, 0), (0, 0), (0, 6), (4, 6)], [(0, 3), (3, 3)]],
    "H": [[(0, 0), (0, 6)], [(4, 0), (4, 6)], [(0, 3), (4, 3)]],
    "P": [[(0, 6), (0, 0), (3, 0), (4, 1), (4, 2.4), (3, 3.4), (0, 3.4)]],
    "R": [[(0, 6), (0, 0), (3, 0), (4, 1), (4, 2.4), (3, 3.4), (0, 3.4)], [(2, 3.4), (4, 6)]],
    "T": [[(0, 0), (4, 0)], [(2, 0), (2, 6)]],
    " ": [],
}


def sign(text, x, y, k, step):
    paths = []
    for i, ch in enumerate(text):
        for line in LETTERS[ch]:
            paths.append("M" + " L".join("%.2f %.2f" % (x + i * step + px * k, y + py * k) for px, py in line))
    d = " ".join(paths)
    common = 'fill="none" stroke-linecap="round" stroke-linejoin="round"'
    return [
        '<path d="%s" %s stroke="%s" stroke-width="4.6" opacity="0.35" filter="url(#blur)"/>' % (d, common, hexc(SIGN)),
        '<path d="%s" %s stroke="%s" stroke-width="1.7"/>' % (d, common, hexc(SIGN)),
        '<path d="%s" %s stroke="#eef9ff" stroke-width="0.7"/>' % (d, common),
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
    # Its guns are in pieces on the floor inside: only the mounts are left, and one barrel on the deck.
    for x in (88, 272):
        b.append('<path d="M%d 34 l3 -7 h14 l3 7 Z" fill="url(#hull)" stroke="#14171d" stroke-width="0.8"/>' % (x - 10))
        b.append('<ellipse cx="%d" cy="27" rx="7" ry="2" fill="#0d1016" stroke="#6a707c" stroke-width="0.8"/>' % x)
        b.append('<path d="M%d 27 q3 -8 8 -4" fill="none" stroke="#c8863c" stroke-width="1"/>' % x)
    b.append('<path d="M108 32.6 L125 29.4" stroke="#14171d" stroke-width="4.4" stroke-linecap="round"/>'
             '<path d="M108 32.4 L125 29.2" stroke="#8a909c" stroke-width="2.8" stroke-linecap="round"/>')
    # The mess: a rounded house in the middle with one long bright window and the station's sign.
    b.append('<ellipse cx="180" cy="52" rx="84" ry="26" fill="url(#warm)" opacity="0.35"/>')
    b.append('<path d="M126 62 V34 Q126 20 142 20 H218 Q234 20 234 34 V62 Z" fill="url(#hull)" stroke="#14171d" '
             'stroke-width="1"/>')
    b.append('<path d="M131 33 Q132 22.5 143 22 H216" fill="none" stroke="#fff" stroke-opacity="0.4" stroke-width="1"/>')
    window(136, 46, 88, 11)
    for x in (154, 172, 190, 208):
        b.append('<path d="M%d 46 V57" stroke="#3a2a1c" stroke-width="1"/>' % x)
    for x in (147, 163, 181, 199, 217):  # the squadron at the table
        b.append('<path d="M%.1f 57 v-3.4 a2.6 2.6 0 0 1 5.2 0 v3.4 Z M%.1f 50.6 a1.7 1.7 0 1 0 0.01 0 Z" '
                 'fill="#3a2418"/>' % (x - 2.6, x))
    b.append('<rect x="140" y="26" width="80" height="16" rx="3" fill="#12141b" stroke="#000" stroke-width="0.6"/>')
    b.extend(sign("THE PERCH", 143.4, 30.1, 1.3, 8.5))
    # Docking lights at both ends.
    for x in (12, 348):
        b.append('<circle cx="%d" cy="52" r="9" fill="url(#warm)"/><circle cx="%d" cy="52" r="1.9" fill="#fff4dc"/>' % (x, x))
    return svg(w, h, defs, b)


def parcel():
    gold = (246, 190, 82)
    defs = [
        '<linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#f4d9a8"/>'
        '<stop offset="0.5" stop-color="#b98a50"/><stop offset="1" stop-color="#5c3d1e"/></linearGradient>',
        '<linearGradient id="r" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#ffedb8"/>'
        '<stop offset="0.5" stop-color="%s"/><stop offset="1" stop-color="#7c4e18"/></linearGradient>' % hexc(gold),
        glow("s", gold),
    ]
    b = ['<circle cx="15" cy="15" r="15" fill="url(#s)" opacity="0.65"/>',
         '<circle cx="15.8" cy="16" r="10.8" fill="#000" opacity="0.4"/>',
         '<circle cx="15" cy="15" r="10.6" fill="url(#g)" stroke="#3c260c" stroke-width="0.9"/>',
         '<circle cx="15" cy="15" r="9" fill="none" stroke="url(#r)" stroke-width="2"/>']
    # Two straps over the lid, buckled where they cross.
    for turn in (0, 90):
        b.append('<g transform="rotate(%d 15 15)"><path d="M4.6 15 H25.4" stroke="#3c260c" stroke-width="4.2"/>'
                 '<path d="M4.8 15 H25.2" stroke="url(#r)" stroke-width="2.8"/></g>' % turn)
    b.append('<rect x="11.4" y="11.4" width="7.2" height="7.2" rx="1.4" fill="url(#r)" stroke="#3c260c" stroke-width="0.9"/>'
             '<rect x="13.3" y="13.3" width="3.4" height="3.4" rx="0.6" fill="#3c260c"/>')
    b.append('<path d="M7 11.2 A9 9 0 0 1 11.6 6.7" fill="none" stroke="#fff" stroke-opacity="0.85" stroke-width="1.2" '
             'stroke-linecap="round"/>')
    return svg(30, 30, defs, b)


def gift():
    ribbon = "#ffd98a"
    defs = [linear("p", [(0, "#ff7a62"), (0.5, "#d2342a"), (1, "#741412")], x2=1),
            linear("lid", [(0, "#ff9a84"), (1, "#c42a22")], x2=1), glow("s", (255, 64, 48))]
    edge = 'stroke="#360a08" stroke-width="0.9" stroke-linejoin="round"'
    b = ['<rect x="0" y="0" width="30" height="30" fill="url(#s)" opacity="0.6"/>',
         '<rect x="5.8" y="12.4" width="20" height="14" fill="#000" opacity="0.4"/>',
         '<rect x="5.4" y="13" width="19.2" height="12.6" fill="url(#p)" %s/>' % edge,
         '<rect x="4" y="9.4" width="22" height="5" rx="0.8" fill="url(#lid)" %s/>' % edge,
         '<path d="M15 9.6 V25.4" stroke="#7a4a12" stroke-width="4"/>'
         '<path d="M15 9.6 V25.4" stroke="%s" stroke-width="2.8"/>' % ribbon]
    for d in ("M15 9.4 C10 9.6 6.6 6.8 8.4 4.4 C10.2 2.2 14.2 5 15 9.4 Z", "M15 9.4 C20 9.6 23.4 6.8 21.6 4.4 C19.8 2.2 15.8 5 15 9.4 Z"):
        b.append('<path d="%s" fill="%s" stroke="#7a4a12" stroke-width="0.9"/>' % (d, ribbon))
    b.append('<circle cx="15" cy="9" r="1.9" fill="#fff0c8" stroke="#7a4a12" stroke-width="0.7"/>')
    # A cross on each side of the ribbon, for anyone who can't see that it is red.
    for x in (9.4, 20.6):
        b.append('<path d="M%.1f 17.6 l3.4 4 m0 -4 l-3.4 4" stroke="#fff" stroke-width="1.5" stroke-linecap="round"/>' % (x - 1.7))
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
    joins = 'stroke-linecap="round" stroke-linejoin="round"'
    b = []
    for d, w, fill in paths:
        b.append('<path d="%s" fill="%s" %s stroke="#000" opacity="0.5" stroke-width="%s" '
                 'transform="translate(0.7 0.9)"/>' % (d, "#000" if fill else "none", joins, w))
        b.append('<path d="%s" fill="%s" %s stroke="%s" stroke-width="%s"/>' % (d, col if fill else "none", joins, col, w))
    return svg(28, 28, [], b)


KINDS = {
    # formations coming down
    "waves": kind([("M7 6 L14 10.5 L21 6", 2.2, False), ("M7 12 L14 16.5 L21 12", 2.2, False),
                   ("M7 18 L14 22.5 L21 18", 2.2, False)]),
    # a shield
    "defend": kind([("M14 4.5 L22 7.5 V13.5 C22 18.8 18.6 22 14 24 C9.4 22 6 18.8 6 13.5 V7.5 Z", 2, False),
                    ("M14 9 V19 M10 13 H18", 1.8, False)]),
    # a parcel falling into a tray
    "catch": kind([("M14 5 a3.6 3.6 0 1 0 0.01 0 Z", 1.8, False), ("M5.5 14.5 V22.5 H22.5 V14.5", 2.2, False),
                   ("M11 15.6 L14 18.4 L17 15.6", 1.8, False)]),
    # a ring to stay inside
    "hold": kind([("M14 5 A9 9 0 0 1 23 14 M23 14 A9 9 0 0 1 14 23", 2.4, False),
                  ("M11 22.5 A9 9 0 0 1 5.5 17 M5.5 11 A9 9 0 0 1 11 5.5", 2, False),
                  ("M14 10.4 L17 17 L14 15.4 L11 17 Z", 1.2, True)]),
    # a stopwatch
    "race": kind([("M14 7.4 a8 8 0 1 0 0.01 0 Z", 2, False), ("M12 4 H16 M14 4 V7", 1.8, False),
                  ("M14 15.4 L17.6 11.6", 2, False), ("M20.6 7.4 L22 8.8", 1.8, False)]),
    # three ships, one ahead of the others
    "escort": kind([("M14 5 L18 12 H10 Z", 1.9, False), ("M8.5 14.5 L12 21 H5 Z M19.5 14.5 L23 21 H16 Z", 1.7, False)]),
    # an eye that is shut
    "quiet": kind([("M5 12 Q14 20.5 23 12", 2, False), ("M14 16.4 V20.4 M8.6 15 L6.4 18.6 M19.4 15 L21.6 18.6", 1.7, False)]),
    # a fuse, with the current through it
    "crack": kind([("M8.5 5.5 H19.5 V9.5 H8.5 Z M8.5 18.5 H19.5 V22.5 H8.5 Z", 1.9, False), ("M10 9.5 V18.5 M18 9.5 V18.5", 1.6, False),
                   ("M15.2 10.4 L12.6 14.2 H15.4 L12.8 17.6", 1.6, False)]),
    # a hook on a line
    "tow": kind([("M14 4 V9", 2, False), ("M14 9 a2.2 2.2 0 1 0 0.01 0 Z", 1.8, False),
                 ("M14 13.4 V16 C14 18 19.6 17.4 19.6 20.6 A5.4 4.4 0 0 1 8.6 19.8", 2.2, False)]),
    # the front of a big ship with one eye
    "boss": kind([("M4.5 8 L10 10 H18 L23.5 8 L22 17.5 L17.4 23 H10.6 L6 17.5 Z", 1.9, False),
                  ("M14 13 a2.6 2.6 0 1 0 0.01 0 Z", 1.4, True), ("M4.5 8 V4.6 M23.5 8 V4.6", 1.8, False)], "#ffb0a0"),
}


def all_mission_sprites():
    sprites = {"station_perch": station(), "parcel": parcel(), "gift": gift(),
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
