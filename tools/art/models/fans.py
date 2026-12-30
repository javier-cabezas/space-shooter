"""Kane's fan club: the fans with their foam hands and cameras, the two who say they are its president, and the
frames that his portrait hangs in all over the place."""

import math

from kit import Model, glass, light_mat, metal, plating


def _rosette(m, at, size, ribbon, middle, tails=True):
    """A pleated ribbon with a button in the middle, as won at a fair."""
    x, y, z = at
    for k in range(14):
        a = 2 * math.pi * k / 14
        m.ball((x + math.cos(a) * size * 0.72, y + math.sin(a) * size * 0.72, z), (size * 0.30, size * 0.30, size * 0.16), ribbon)
    m.lathe([(0.0, 0.0), (0.0, size * 0.80), (size * 0.20, size * 0.70), (size * 0.24, 0.0)], ribbon, axis="Z", at=(x, y, z), n=28)
    m.lathe([(size * 0.20, 0.0), (size * 0.20, size * 0.46), (size * 0.36, size * 0.38), (size * 0.38, 0.0)], middle, axis="Z", at=(x, y, z), n=28)
    if tails:
        for s in (-1, 1):
            m.plate([(x + s * size * 0.10, y - size * 0.5), (x + s * size * 0.52, y - size * 0.5), (x + s * size * 0.86, y - size * 1.9),
                     (x + s * size * 0.58, y - size * 1.7), (x + s * size * 0.36, y - size * 1.95)], ribbon, z=z - size * 0.08, thick=0.07, bevel=0.01)


def fan():
    """A little round runabout, painted by its owner: a foam hand on one side and a camera on the other."""
    m = Model("fan")
    pink = plating("pink", (214, 62, 112), panel=1.2, metallic=0.2, wear=0.4)
    cream = plating("cream", (232, 218, 188), panel=1.2, metallic=0.1, wear=0.4)
    gold = plating("gold", (236, 172, 66), panel=9.0, metallic=0.7, roughness=0.3, wear=0.3)
    foam = plating("foam", (250, 196, 40), panel=9.0, metallic=0.0, roughness=0.9, wear=0.0, grime=0.2)
    dark = plating("dark", (44, 40, 52), panel=0.6, roughness=0.5)
    steel = metal("steel", (130, 130, 138))
    window = glass("window", (90, 170, 220), glow=0.8)
    lens = glass("lens", (160, 220, 255), glow=1.6)
    jet = light_mat("jet", (255, 150, 60), 9.0)
    lamp = light_mat("lamp", (255, 240, 200), 7.0)
    m.loft([(1.95, 0, 0.0, 0.18, 0.14, 0.14, 2.4), (1.55, 0, 0.02, 0.72, 0.42, 0.34, 2.6), (0.6, 0, 0.04, 1.02, 0.62, 0.44, 2.8),
            (-0.7, 0, 0.04, 1.00, 0.60, 0.44, 3.0), (-1.55, 0, 0.02, 0.66, 0.40, 0.34, 3.0)], pink)
    m.loft([(1.30, 0, 0.42, 0.20, 0.10, 0.1, 2.6), (0.85, 0, 0.54, 0.56, 0.34, 0.1, 2.6), (0.10, 0, 0.56, 0.60, 0.36, 0.1, 2.6),
            (-0.35, 0, 0.50, 0.44, 0.22, 0.1, 2.6)], window)
    m.box((0, -0.98, 0.60), (0.50, 0.94, 0.10), cream, bevel=0.03)
    m.text("K", (0, -0.98, 0.68), 0.80, pink, rot=(0, 0, 180))
    # Bunting from the nose to both sides.
    for s in (-1, 1):
        for k in range(4):
            x, y = s * (0.46 + 0.22 * k), 1.52 - 0.42 * k
            m.plate([(x, y), (x + s * 0.12, y - 0.28), (x + s * 0.36, y + 0.0)], (gold, cream)[k % 2], z=0.50, thick=0.07, bevel=0.01)
    # The foam hand, larger than the pilot, with one finger up.
    m.pipe([(-0.90, 0.1, 0.1), (-1.45, 0.35, 0.20)], 0.12, steel)
    m.box((-1.62, 0.52, 0.28), (0.78, 0.82, 0.40), foam, bevel=0.14)
    m.box((-1.72, 1.36, 0.28), (0.30, 1.12, 0.36), foam, bevel=0.13)
    m.box((-1.18, 0.62, 0.30), (0.24, 0.50, 0.32), foam, bevel=0.10, rot=(0, 0, -28))
    for k in range(3):
        m.box((-1.46 + 0.0 * k, 0.86 - 0.24 * k, 0.50), (0.42, 0.05, 0.05), dark, bevel=0.01)
    # The camera, with its flash.
    m.pipe([(0.90, 0.1, 0.1), (1.42, 0.35, 0.18)], 0.12, steel)
    m.box((1.55, 0.55, 0.24), (0.72, 0.62, 0.46), dark, bevel=0.06)
    m.lathe([(0.0, 0.0), (0.0, 0.26), (0.50, 0.30), (0.56, 0.22), (0.44, 0.0)], steel, at=(1.55, 0.86, 0.24), n=28)
    m.lathe([(0.45, 0.22), (0.50, 0.0)], lens, at=(1.55, 0.86, 0.24), n=24)
    m.box((1.55, 0.72, 0.58), (0.34, 0.16, 0.16), lamp, bevel=0.03)
    for s in (-1, 1):
        m.lathe([(-1.35, 0.24), (-1.85, 0.30), (-2.05, 0.26), (-1.95, 0.18), (-1.92, 0.0)], dark, at=(s * 0.42, 0, 0.06), n=24)
        m.lathe([(-1.94, 0.18), (-1.95, 0.0)], jet, at=(s * 0.42, 0, 0.06), n=20)
    return m


def president(colour="red"):
    """A long parade car of a ship with a loudhailer on each wing, a sash, and the biggest rosette in the club."""
    m = Model("president_" + colour)
    ribbon_rgb = (206, 28, 40) if colour == "red" else (36, 92, 214)
    ribbon = plating("ribbon", ribbon_rgb, panel=9.0, metallic=0.1, roughness=0.5, wear=0.0, grime=0.2)
    white = plating("white", (232, 226, 212), panel=0.9, metallic=0.25, wear=0.4)
    gold = plating("gold", (236, 172, 66), panel=9.0, metallic=0.8, roughness=0.26, wear=0.3, grime=0.4)
    dark = plating("dark", (46, 42, 54), panel=0.5, roughness=0.5)
    window = glass("window", (60, 90, 130), glow=0.6)
    jet = light_mat("jet", (255, 130, 40), 10.0)
    lamp = light_mat("lamp", (255, 220, 150), 5.0)
    m.loft([(3.55, 0, 0.0, 0.30, 0.20, 0.2, 3.0), (3.10, 0, 0.02, 0.78, 0.36, 0.34, 3.4), (1.6, 0, 0.05, 1.05, 0.56, 0.46, 3.6),
            (-1.4, 0, 0.05, 1.12, 0.60, 0.48, 3.6), (-2.9, 0, 0.02, 0.86, 0.44, 0.40, 3.4)], white)
    m.loft([(1.55, 0, 0.50, 0.36, 0.10, 0.1, 3.0), (0.95, 0, 0.68, 0.66, 0.30, 0.1, 3.0), (-0.55, 0, 0.70, 0.70, 0.32, 0.1, 3.0),
            (-1.15, 0, 0.58, 0.46, 0.14, 0.1, 3.0)], window)
    # A sash over the bonnet, and the rosette it is pinned with.
    m.plate([(-1.02, 2.55), (-0.62, 2.95), (1.10, 1.30), (1.10, 0.66)], ribbon, z=0.50, thick=0.16, bevel=0.02)
    _rosette(m, (0.0, 2.05, 0.66), 0.74, ribbon, gold)

    def side(s):
        wing = [(s * 0.9, 1.05), (s * 2.55, 0.35), (s * 3.05, -0.45), (s * 2.95, -1.35), (s * 0.95, -1.75)]
        m.plate(wing, white, z=0.0, thick=lambda x, y: max(0.46 - 0.09 * abs(x), 0.16), bevel=0.04)
        m.plate([(s * 1.05, 0.42), (s * 2.70, -0.08), (s * 2.98, -0.55), (s * 1.05, -0.35)], ribbon, z=0.02,
                thick=lambda x, y: max(0.46 - 0.09 * abs(x), 0.16) + 0.08, bevel=0.02)
        # The loudhailer: it points where the ship does.
        m.lathe([(-0.55, 0.0), (-0.55, 0.26), (0.30, 0.30), (0.95, 0.44), (1.55, 0.86), (1.72, 0.92), (1.66, 0.80), (1.05, 0.38), (0.90, 0.0)], gold,
                at=(s * 2.35, 0.15, 0.36), n=40)
        m.lathe([(0.96, 0.32), (0.98, 0.0)], dark, at=(s * 2.35, 0.15, 0.36), n=28)
        # A flag at the front, a row of lamps, and fins like nobody has built for a century.
        m.pipe([(s * 0.78, 2.95, 0.30), (s * 0.92, 3.05, 1.00)], 0.04, gold)
        m.plate([(s * 0.92, 3.10), (s * 1.62, 2.86), (s * 0.92, 2.56)], ribbon, z=0.92, thick=0.05, bevel=0.01)
        for k in range(4):
            m.ball((s * 1.09, 0.95 - 0.70 * k, 0.40), (0.11, 0.11, 0.11), lamp)
        m.plate([(s * 0.72, -1.55), (s * 0.98, -1.55), (s * 1.30, -3.55), (s * 1.02, -3.40)], ribbon, z=0.62,
                thick=lambda x, y: 0.95 if y < -2.6 else 0.35, bevel=0.03)
        m.lathe([(-2.5, 0.34), (-3.1, 0.40), (-3.4, 0.36), (-3.3, 0.26), (-3.26, 0.0)], dark, at=(s * 0.46, 0, 0.05), n=28)
        m.lathe([(-3.27, 0.27), (-3.28, 0.0)], jet, at=(s * 0.46, 0, 0.05), n=24)
    m.both(side)
    return m


def frame():
    """The gilt frame of a portrait the size of a barn. The game hangs the picture in it."""
    m = Model("frame")
    gold = plating("gold", (226, 164, 62), panel=9.0, metallic=0.8, roughness=0.3, wear=0.5, grime=0.7)
    dark = plating("dark", (30, 22, 34), panel=1.4, metallic=0.2, roughness=0.8)
    red = plating("red", (150, 22, 34), panel=9.0, metallic=0.0, roughness=0.7, wear=0.2)
    lamp = light_mat("lamp", (255, 214, 140), 5.0)
    w, h = 5.2, 6.4
    m.box((0, 0, -0.25), (2 * w - 0.6, 2 * h - 0.6, 0.2), dark, bevel=0.0)
    for s in (-1, 1):
        m.box((s * w, 0, 0.0), (0.72, 2 * h + 0.7, 0.6), gold, bevel=0.10)
        m.box((s * (w - 0.40), 0, 0.12), (0.18, 2 * h - 0.5, 0.5), gold, bevel=0.04)
        m.box((0, s * h, 0.0), (2 * w + 0.7, 0.72, 0.6), gold, bevel=0.10)
        m.box((0, s * (h - 0.40), 0.12), (2 * w - 0.5, 0.18, 0.5), gold, bevel=0.04)
        for t in (-1, 1):
            m.lathe([(0.0, 0.0), (0.0, 0.85), (0.35, 0.80), (0.55, 0.40), (0.60, 0.0)], gold, axis="Z", at=(s * w, t * h, 0.1), n=32)
            m.ball((s * w, t * h, 0.70), (0.26, 0.26, 0.20), lamp)
    m.box((0, -h - 0.15, 0.36), (4.4, 1.15, 0.30), red, bevel=0.08)
    m.text("KANE", (0, -h - 0.15, 0.55), 1.05, gold)
    return m


def build(kind, **kw):
    return dict(fan=fan, president=president, frame=frame)[kind](**kw)
