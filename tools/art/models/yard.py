"""The yard outside the Perch: the fifth ship, whose wings Wren welds on, the stand it is on, the parts of its right
wing, and Wren herself in a suit. The hull and the wings are separate models in frames of the same size, so that the
game can lay them over each other and uncover the skin of a wing as it is welded."""

import math

from kit import Model, glass, light_mat, metal, plating

TIP = 15.6   # how far out a wing goes, in tenths of a game unit
ROOT = 2.4


def lead(x):
    """The front edge of a wing this far out."""
    return 2.5 - 0.17 * (x - ROOT)


def trail(x):
    return -3.4 - 0.10 * (x - ROOT)


def paints():
    return dict(
        primer=plating("primer", (118, 128, 116), panel=1.0, metallic=0.35, wear=0.8, grime=1.1),
        skin=plating("skin", (176, 178, 172), panel=1.25, metallic=0.45, wear=0.55, grime=0.8),
        amber=plating("amber", (226, 140, 40), panel=3.0, metallic=0.3, wear=0.8, grime=0.9),
        dark=plating("dark", (46, 48, 56), panel=0.6, roughness=0.5),
        steel=metal("steel", (132, 134, 142)),
        copper=metal("copper", (196, 112, 60), roughness=0.4))


def hull():
    """A heavy fighter from the war, seen from above, nose up the screen. Its engine is newer than the rest."""
    m = Model("yard_hull")
    p = paints()
    pane = glass("pane", (60, 110, 130), glow=0.7)
    lamp = light_mat("lamp", (120, 230, 255), 5.0)
    m.loft([(10.4, 0, 0.0, 0.25, 0.20, 0.2, 2.4), (9.2, 0, 0.0, 0.85, 0.6, 0.5, 2.6), (6.0, 0, 0.0, 1.55, 1.0, 0.8, 2.8), (2.4, 0, 0.0, 2.1, 1.2, 0.95, 3.2),
            (-3.6, 0, 0.0, 2.3, 1.15, 0.95, 3.4), (-7.2, 0, 0.0, 1.75, 0.95, 0.8, 3.0)], p["skin"])
    m.loft([(8.9, 0, 0.10, 0.55, 0.62, 0.2, 2.4), (6.6, 0, 0.35, 0.86, 1.0, 0.2, 2.4), (3.8, 0, 0.45, 0.72, 0.95, 0.2, 2.4)], pane)
    for y in (4.6, 6.0, 7.4):
        m.box((0, y, 1.02), (1.70, 0.14, 0.62), p["primer"], bevel=0.04)
    # The deck behind the seat is open down to the frames: half of it is still being built.
    m.box((0, 0.3, 0.92), (2.5, 4.6, 0.62), p["dark"], bevel=0.05)
    for k in range(5):
        m.box((0, -1.6 + 0.95 * k, 1.22), (2.8, 0.16, 0.24), p["primer"], bevel=0.03)
    for s in (-1, 1):
        m.pipe([(s * 0.7, -1.9, 1.32), (s * 0.55, 0.3, 1.40), (s * 0.8, 2.4, 1.28)], 0.12, p["copper"])
        m.pipe([(s * 0.25, -1.9, 1.32), (s * 0.35, 0.6, 1.38), (s * 0.15, 2.4, 1.30)], 0.09, p["steel"])
    m.greeble((0.1, -1.5, 1.1, 2.3), 1.2, 9, [p["dark"], p["steel"], p["copper"]], seed=8, size=(0.2, 0.5))

    def side(s):
        # The stubs that the wings go on, bolts and all.
        m.box((s * 2.55, -0.45, 0.0), (0.9, 5.4, 0.95), p["primer"], bevel=0.10)
        for y in (-2.6, -1.2, 0.3, 1.7):
            m.lathe([(0.0, 0.0), (0.0, 0.22), (0.24, 0.20), (0.24, 0.0)], p["steel"], axis="Z", at=(s * 2.7, y, 0.46), n=6)
        # Two engines, and tail fins.
        m.lathe([(-3.4, 0.0), (-3.4, 0.86), (-5.0, 1.02), (-8.2, 0.94), (-9.0, 0.78), (-8.8, 0.60), (-8.5, 0.0)], p["dark"], at=(s * 1.35, 0, 0.15), n=36)
        m.lathe([(-5.0, 1.04), (-5.5, 1.08), (-5.5, 1.00), (-5.0, 0.98), (-5.0, 1.04)], p["amber"], at=(s * 1.35, 0, 0.15), n=36)
        m.plate([(s * 1.9, -5.6), (s * 4.7, -8.2), (s * 4.7, -9.3), (s * 1.9, -8.0)], p["skin"], z=0.1, thick=0.22, bevel=0.05)
        m.plate([(s * 3.9, -7.45), (s * 4.7, -8.2), (s * 4.7, -9.3), (s * 3.9, -8.93)], p["amber"], z=0.12, thick=0.23, bevel=0.03)
        m.ball((s * 2.55, 2.45, 0.35), 0.16, lamp)
    m.both(side)
    return m


def wing(side=-1, skin=False):
    """One wing: its ribs and wiring, or with the skin on, ready to fly."""
    m = Model("yard_wing")
    p = paints()
    s = side
    span = TIP - ROOT
    if not skin:
        for t in (0.16, 0.50, 0.84):
            y = [lead(x) + (trail(x) - lead(x)) * t for x in (ROOT, TIP)]
            m.pipe([(s * ROOT, y[0], 0.0), (s * TIP, y[1], 0.0)], 0.21, p["steel"])
        for k in range(12):
            x = ROOT + 0.5 + (span - 0.9) * k / 11
            top, low = lead(x) - 0.12, trail(x) + 0.12
            m.box((s * x, (top + low) * 0.5, 0.0), (0.20, top - low, 0.62), p["primer"], bevel=0.05)
            for t in (0.33, 0.67):
                m.lathe([(-0.13, 0.0), (-0.13, 0.30), (0.13, 0.30), (0.13, 0.0)], p["dark"], axis="X", at=(s * x, top + (low - top) * t, 0.12), n=18)
        m.pipe([(s * ROOT, 0.9, 0.3), (s * 6.0, 0.2, 0.42), (s * 10.0, -0.6, 0.3), (s * TIP, -0.9, 0.3)], 0.09, p["copper"])
        m.pipe([(s * ROOT, -0.9, 0.3), (s * 7.0, -1.1, 0.40), (s * TIP, -2.3, 0.3)], 0.07, light_mat("wire", (60, 90, 190), 0.4))
        return m
    lamp = light_mat("lamp", (255, 60, 40) if s < 0 else (70, 255, 120), 9.0)
    xs = [ROOT, 6.0, 10.0, TIP - 0.6]
    outline = [(s * x, lead(x)) for x in xs] + [(s * TIP, lead(TIP) - 0.8), (s * TIP, trail(TIP) + 0.4)] + [(s * x, trail(x)) for x in reversed(xs)]
    m.plate(outline, p["skin"], z=0.05, thick=lambda x, y: 0.95 - 0.045 * abs(x), bevel=0.16, segments=3)
    # The flaps along the back, and the bands of the Ninth near the tip.
    for a, b in ((3.4, 7.8), (8.1, 12.4)):
        m.plate([(s * a, trail(a) + 0.95), (s * b, trail(b) + 0.95), (s * b, trail(b) - 0.12), (s * a, trail(a) - 0.12)], p["primer"], z=0.14, thick=0.62, bevel=0.05)
    m.plate([(s * 12.9, lead(12.9) + 0.04), (s * 14.0, lead(14.0) + 0.04), (s * 14.0, trail(14.0) - 0.04), (s * 12.9, trail(12.9) - 0.04)], p["amber"], z=0.07, thick=0.60, bevel=0.03)
    # Somebody else's mark, nearly painted over: a ring with two bars in it.
    ghost = plating("ghost", (150, 154, 156), panel=3.0, metallic=0.45, wear=0.4, grime=0.8)
    m.lathe([(0.0, 0.98), (0.0, 1.16), (0.05, 1.16), (0.05, 0.98), (0.0, 0.98)], ghost, axis="Z", at=(s * 6.4, -0.7, 0.40), n=44)
    for x in (-0.28, 0.28):
        m.box((s * 6.4 + x, -0.7, 0.42), (0.22, 1.25, 0.05), ghost, bevel=0.0)
    # The gun, its barrels ahead of the edge.
    gun = 10.4
    m.box((s * gun, 0.0, 0.42), (1.35, 2.7, 0.60), p["dark"], bevel=0.12)
    for x in (-0.32, 0.32):
        m.lathe([(0.8, 0.0), (0.8, 0.17), (3.0, 0.15), (3.0, 0.22), (3.4, 0.22), (3.4, 0.0)], p["steel"], at=(s * gun + x, 0, 0.45), n=20)
    m.box((s * TIP, lead(TIP) - 1.6, 0.05), (0.34, 1.0, 0.34), p["dark"], bevel=0.08)
    m.ball((s * (TIP + 0.12), lead(TIP) - 1.3, 0.12), (0.18, 0.34, 0.18), lamp)
    return m


def stand():
    """What holds the ship: two arms with pads, reaching up from the edge of the Perch, with work lights."""
    m = Model("yard_stand")
    p = paints()
    yellow = plating("yellow", (206, 156, 44), panel=2.0, metallic=0.2, wear=1.0, grime=1.4)
    rust = plating("rust", (132, 72, 42), panel=0.9, metallic=0.3, roughness=0.6, grime=1.4)
    lamp = light_mat("lamp", (255, 226, 170), 11.0)
    m.box((0, -8.9, -0.6), (30.0, 2.6, 0.8), p["dark"], bevel=0.12)
    m.box((0, -7.75, -0.15), (30.0, 0.22, 0.12), yellow, bevel=0.02)
    m.row((-14.4, -9.7, -0.12), (14.4, -9.7, -0.12), 15, (0.22, 0.14, 0.12), lamp)

    def side(s):
        m.pipe([(s * 9.0, -8.2, -0.5), (s * 8.4, -3.0, -0.6), (s * 5.4, 3.0, -0.6)], 0.42, rust)
        m.pipe([(s * 9.7, -8.2, -0.5), (s * 9.1, -3.0, -0.6), (s * 6.1, 3.0, -0.6)], 0.30, p["steel"])
        for t in range(5):
            y = -7.2 + 1.9 * t
            x = 8.9 - 0.05 * t * t * 2.4
            m.box((s * x, y, -0.25), (1.6, 0.30, 0.26), rust, bevel=0.04)
        m.box((s * 5.4, 3.3, -0.3), (2.0, 1.1, 0.6), yellow, bevel=0.10)
        # A lamp on a pole, and coils of cable on the edge.
        m.pipe([(s * 13.6, -8.4, 0.0), (s * 13.9, -5.4, 1.2)], 0.14, p["steel"])
        m.box((s * 13.9, -5.2, 1.3), (1.1, 0.5, 0.4), p["dark"], bevel=0.06)
        m.box((s * 13.9, -4.92, 1.3), (0.9, 0.10, 0.26), lamp, bevel=0.0)
        m.lathe([(-0.2, 0.45), (-0.2, 0.75), (0.2, 0.75), (0.2, 0.45), (-0.2, 0.45)], p["copper"], axis="Z", at=(s * 4.6, -8.9, 0.1), n=36)
    m.both(side)
    # The winch that her line runs from.
    m.lathe([(-0.9, 0.0), (-0.9, 0.72), (-0.7, 0.72), (-0.7, 0.46), (0.7, 0.46), (0.7, 0.72), (0.9, 0.72), (0.9, 0.0)], yellow, axis="X", at=(0, -8.6, 0.4), n=32)
    m.lathe([(-0.68, 0.0), (-0.68, 0.60), (0.68, 0.60), (0.68, 0.0)], p["steel"], axis="X", at=(0, -8.6, 0.4), n=32)
    return m


def wren():
    """Wren in a white suit with orange sleeves, from above, her head towards the top of the screen and a torch in her right hand."""
    m = Model("yard_wren")
    white = plating("white", (232, 228, 216), panel=9.0, metallic=0.05, wear=0.25, grime=0.9)
    orange = plating("orange", (236, 120, 36), panel=9.0, metallic=0.05, wear=0.3, grime=0.8)
    dark = plating("dark", (52, 54, 62), panel=9.0, roughness=0.6)
    steel = metal("steel", (140, 142, 150))
    visor = glass("visor", (240, 170, 60), glow=1.1)
    lamp = light_mat("lamp", (140, 235, 255), 9.0)
    m.ball((0, 0.62, 0.35), (0.50, 0.50, 0.48), white)
    m.ball((0, 0.86, 0.42), (0.36, 0.34, 0.32), visor)
    m.ball((0, -0.12, 0.0), (0.62, 0.55, 0.42), white)
    m.box((0, -0.18, 0.42), (0.78, 0.80, 0.40), dark, bevel=0.10)
    m.box((0, -0.18, 0.64), (0.20, 0.44, 0.08), lamp, bevel=0.0)
    for s in (-1, 1):
        m.pipe([(s * 0.52, 0.10, 0.0), (s * 0.98, 0.34, 0.05), (s * 0.70, 1.10, 0.10)], 0.20, orange)
        m.ball((s * 0.70, 1.16, 0.10), 0.20, dark)
        m.pipe([(s * 0.26, -0.50, -0.05), (s * 0.36, -1.10, -0.05), (s * 0.30, -1.62, -0.10)], 0.23, white)
        m.box((s * 0.30, -1.68, -0.08), (0.36, 0.34, 0.30), dark, bevel=0.08)
        m.lathe([(-0.06, 0.24), (0.06, 0.24), (0.06, 0.0)], orange, at=(s * 0.34, -1.05, -0.05), n=20)
    m.lathe([(0.0, 0.0), (0.0, 0.09), (0.55, 0.07), (0.55, 0.0)], steel, at=(0.66, 1.2, 0.14), n=16)
    return m


def part(what):
    """A part of the right wing, big enough to tell from the others: a spar, a rib, a tank, a flap or the gun."""
    m = Model("yard_part_" + what)
    p = paints()
    red = light_mat("red", (255, 90, 40), 6.0)
    if what == "spar":
        for x in (-0.34, 0.34):
            m.box((x, 0, 0), (0.22, 3.3, 0.36), p["steel"], bevel=0.05)
        for k in range(5):
            m.box((0, -1.3 + 0.65 * k, 0.02), (0.62, 0.16, 0.22), p["amber"], bevel=0.03, rot=(0, 0, 32 if k % 2 else -32))
    elif what == "rib":
        m.plate([(-1.6, 0.20), (-1.2, 0.62), (0.4, 0.66), (1.6, 0.14), (1.6, -0.20), (0.4, -0.52), (-1.2, -0.50), (-1.6, -0.20)], p["primer"], thick=0.32, bevel=0.06)
        for x, r in ((-0.86, 0.32), (0.08, 0.34), (0.92, 0.22)):
            m.lathe([(0.12, r), (0.12, r * 0.75), (0.22, r * 0.75), (0.22, r), (0.12, r)], p["steel"], axis="Z", at=(x, 0.05, 0), n=28)
            m.lathe([(0.0, 0.0), (0.0, r * 0.74), (0.19, r * 0.74), (0.19, 0.0)], p["dark"], axis="Z", at=(x, 0.05, 0), n=28)
    elif what == "tank":
        m.lathe([(-1.35, 0.0), (-1.30, 0.38), (-1.0, 0.70), (1.0, 0.70), (1.30, 0.38), (1.35, 0.0)], p["skin"], n=36)
        for y in (-0.7, 0.7):
            m.lathe([(-0.10, 0.70), (-0.10, 0.80), (0.10, 0.80), (0.10, 0.70), (-0.10, 0.70)], p["amber"], at=(0, y, 0), n=36)
        m.lathe([(0.0, 0.0), (0.0, 0.22), (0.30, 0.22), (0.30, 0.0)], p["copper"], axis="Z", at=(0, 0, 0.60), n=16)
    elif what == "flap":
        m.plate([(-1.55, 0.62), (1.55, 0.44), (1.55, -0.54), (-1.55, -0.62)], p["skin"], thick=0.28, bevel=0.06)
        m.plate([(0.55, 0.53), (1.05, 0.50), (1.05, -0.60), (0.55, -0.61)], p["amber"], z=0.03, thick=0.27, bevel=0.02)
        for x in (-1.0, 0.0, 1.0):
            m.box((x, 0.72, 0.0), (0.26, 0.30, 0.24), p["dark"], bevel=0.05)
    else:
        m.box((0, -0.55, 0), (0.95, 1.5, 0.62), p["dark"], bevel=0.12)
        for x in (-0.24, 0.24):
            m.lathe([(0.0, 0.0), (0.0, 0.14), (1.45, 0.12), (1.45, 0.19), (1.75, 0.19), (1.75, 0.0)], p["steel"], at=(x, 0, 0.05), n=18)
        m.box((0, -0.75, 0.34), (0.46, 0.60, 0.10), p["amber"], bevel=0.02)
    m.ball((0, -0.05, 0.42 if what != "tank" else 0.94), 0.10, red)
    return m


def build(kind, **kw):
    return dict(hull=hull, wing=wing, stand=stand, wren=wren, part=part)[kind](**kw)
