"""The depot that Kane broke open: the repair machines and the plates they throw, the two sentries that still guard
it, and the racks that its ammunition stands in."""

import math

from kit import Model, glass, light_mat, metal, plating


def riveter():
    """A repair machine from the war: a round body with a rack of plates on one side and a welding arm on the other."""
    m = Model("riveter")
    orange = plating("orange", (206, 106, 34), panel=0.9, metallic=0.4, wear=1.0, grime=1.2)
    white = plating("white", (196, 194, 184), panel=0.9, metallic=0.3, wear=0.9, grime=1.2)
    dark = plating("dark", (44, 44, 52), panel=0.5, roughness=0.5)
    steel = metal("steel", (128, 130, 138))
    plate = plating("plate", (118, 126, 134), panel=9.0, metallic=0.7, wear=0.8)
    eye = glass("eye", (90, 220, 255), glow=2.4)
    torch = light_mat("torch", (150, 215, 255), 16.0)
    jet = light_mat("jet", (255, 150, 60), 9.0)
    m.lathe([(-0.50, 0.0), (-0.50, 1.02), (-0.20, 1.30), (0.22, 1.30), (0.50, 0.98), (0.62, 0.52), (0.62, 0.0)], orange, axis="Z", n=10)
    m.lathe([(0.46, 0.70), (0.46, 0.98), (0.62, 0.90), (0.64, 0.70), (0.46, 0.70)], white, axis="Z", n=30)
    m.lathe([(0.58, 0.0), (0.58, 0.56), (0.76, 0.50), (0.80, 0.0)], dark, axis="Z", n=28)
    # One eye, ahead, under a hood.
    m.box((0, 1.16, 0.20), (0.92, 0.50, 0.46), dark, bevel=0.10)
    m.ball((0, 1.44, 0.20), (0.24, 0.12, 0.18), eye)
    # The plates it carries, on its left.
    m.box((-1.62, -0.05, 0.05), (0.30, 1.70, 0.56), dark, bevel=0.05)
    for k in range(5):
        m.box((-1.52 - 0.0 * k, -0.64 + 0.30 * k, 0.24), (0.98, 0.13, 0.94), plate, bevel=0.03, rot=(-24, 0, 0))
    m.box((-1.62, 0.88, 0.15), (1.02, 0.12, 0.40), white, bevel=0.03)
    # The arm, on its right, with the torch at the end.
    m.ball((1.28, 0.0, 0.15), 0.38, steel)
    m.pipe([(1.28, 0.0, 0.2), (1.78, 0.22, 0.42), (1.82, 0.62, 0.36)], 0.17, steel)
    m.ball((1.82, 0.62, 0.36), 0.25, orange)
    m.lathe([(0.0, 0.20), (0.45, 0.17), (0.70, 0.08), (0.70, 0.0)], dark, at=(1.80, 0.66, 0.34), n=20)
    m.ball((1.80, 1.42, 0.34), 0.13, torch)
    for s in (-1, 1):
        m.box((s * 0.62, -0.98, 0.44), (0.40, 0.40, 0.16), white, bevel=0.04)
        m.lathe([(-1.05, 0.30), (-1.50, 0.34), (-1.78, 0.28), (-1.66, 0.18), (-1.62, 0.0)], dark, at=(s * 0.52, 0, 0.0), n=22)
        m.lathe([(-1.65, 0.18), (-1.66, 0.0)], jet, at=(s * 0.52, 0, 0.0), n=18)
    return m


def sentry(colour="red"):
    """A gunship that has stood in the dark for twelve years: a slab of armour with a turret, dust on it, and one row of lamps awake."""
    m = Model("sentry_" + colour)
    lamp_rgb = (255, 60, 40) if colour == "red" else (70, 150, 255)
    paint_rgb = (128, 40, 36) if colour == "red" else (44, 72, 122)
    hull = plating("hull", (92, 98, 92), panel=0.8, metallic=0.5, wear=1.0, grime=1.6)
    armour = plating("armour", (66, 72, 70), panel=0.6, metallic=0.6, wear=1.0, grime=1.4)
    paint = plating("paint", paint_rgb, panel=1.0, metallic=0.3, wear=1.0, grime=1.3)
    dark = plating("dark", (30, 32, 36), panel=0.5, roughness=0.6)
    steel = metal("steel", (104, 108, 112))
    lamp = light_mat("lamp", lamp_rgb, 11.0)
    jet = light_mat("jet", lamp_rgb, 7.0)
    # A wide bow with a notch in it, armour stepped back along the sides.
    m.loft([(3.1, 0, -0.05, 0.62, 0.28, 0.2, 4.0), (2.5, 0, 0.0, 1.05, 0.50, 0.42, 4.5), (0.8, 0, 0.0, 1.32, 0.62, 0.52, 5.0),
            (-1.8, 0, 0.0, 1.36, 0.64, 0.54, 5.0), (-3.0, 0, 0.0, 1.00, 0.46, 0.42, 4.5)], hull)

    def side(s):
        m.plate([(s * 1.0, 2.7), (s * 1.9, 3.35), (s * 2.65, 2.3), (s * 2.75, 0.5), (s * 1.15, 0.2)], armour, z=0.05, thick=0.80, bevel=0.10)
        m.plate([(s * 1.1, 0.1), (s * 3.1, 0.0), (s * 3.45, -1.4), (s * 2.6, -2.7), (s * 1.1, -2.3)], hull, z=0.0, thick=0.62, bevel=0.10)
        m.plate([(s * 1.35, -0.35), (s * 2.95, -0.45), (s * 3.15, -1.05), (s * 1.35, -0.95)], paint, z=0.06, thick=0.62, bevel=0.03)
        # Twin cannon through the bow plate, and a rotary one on the wing.
        for x in (1.62, 2.12):
            m.lathe([(2.4, 0.0), (2.4, 0.19), (3.4, 0.17), (3.95, 0.15), (3.95, 0.22), (4.25, 0.22), (4.25, 0.10), (3.9, 0.0)], steel, at=(s * x, 0, 0.36), n=20)
        m.lathe([(-0.6, 0.0), (-0.6, 0.34), (0.5, 0.36), (0.7, 0.24), (1.45, 0.24), (1.45, 0.0)], dark, at=(s * 3.05, 0, 0.42), n=24)
        for k in range(4):
            m.ball((s * 1.12, 1.6 - 0.62 * k, 0.60), (0.12, 0.20, 0.08), lamp)
        m.greeble((s * 1.4, -2.2, s * 2.6, -1.2) if s > 0 else (-2.6, -2.2, -1.4, -1.2), 0.32, 8, [dark, steel], seed=5, mirror=False)
        m.lathe([(-2.4, 0.42), (-3.1, 0.50), (-3.6, 0.44), (-3.45, 0.30), (-3.4, 0.0)], dark, at=(s * 0.62, 0, 0.0), n=26)
        m.lathe([(-3.42, 0.31), (-3.43, 0.0)], jet, at=(s * 0.62, 0, 0.0), n=22)
        m.lathe([(-2.2, 0.30), (-2.9, 0.36), (-3.2, 0.30), (-3.1, 0.20), (-3.06, 0.0)], dark, at=(s * 2.1, 0, 0.0), n=24)
        m.lathe([(-3.08, 0.21), (-3.09, 0.0)], jet, at=(s * 2.1, 0, 0.0), n=20)
    m.both(side)
    # The turret, with its eye open.
    m.lathe([(0.45, 0.0), (0.45, 1.02), (0.70, 0.98), (0.98, 0.66), (1.02, 0.0)], armour, axis="Z", at=(0, -0.3, 0), n=8)
    m.box((0, 0.46, 0.78), (0.92, 0.36, 0.22), lamp, bevel=0.05)
    m.lathe([(0.3, 0.16), (1.9, 0.13), (1.9, 0.20), (2.2, 0.20), (2.2, 0.0)], steel, at=(0, 0, 0.80), n=20)
    m.text("I" if colour == "red" else "II", (0, -1.95, 0.60), 1.1, paint, rot=(0, 0, 180))
    # The socket where a transponder goes, with nothing in it.
    m.box((0, -2.75, 0.44), (0.62, 0.36, 0.10), dark, bevel=0.02)
    return m


def rack():
    """A gantry of the depot, with shells as long as a ship standing in it. It goes by behind everything."""
    m = Model("rack")
    steel = plating("steel", (92, 96, 100), panel=1.6, metallic=0.5, wear=0.9, grime=1.4)
    olive = plating("olive", (104, 110, 74), panel=9.0, metallic=0.3, wear=0.8, grime=1.3)
    brass = plating("brass", (186, 142, 62), panel=9.0, metallic=0.8, roughness=0.3, wear=0.5, grime=0.9)
    red = plating("red", (158, 44, 34), panel=9.0, metallic=0.2, wear=0.7)
    dark = plating("dark", (30, 32, 38), panel=0.8, roughness=0.7)
    lamp = light_mat("lamp", (255, 190, 90), 5.0)
    w, h = 5.6, 7.4
    m.box((0, 0, -0.9), (2 * w, 2 * h, 0.3), dark, bevel=0.05)
    for s in (-1, 1):
        m.box((s * w, 0, 0.0), (0.7, 2 * h + 0.8, 1.6), steel, bevel=0.10)
        for k in range(6):
            m.ball((s * w, -h + 0.9 + k * (2 * h - 1.8) / 5, 0.84), (0.16, 0.16, 0.10), lamp)
    for t in range(3):
        y = -h + 0.4 + t * (h - 0.4)
        m.box((0, y, 0.15), (2 * w, 0.55, 1.5), steel, bevel=0.08)
        for k in range(8):
            m.box((-w + 1.0 + k * 1.33, y, 0.93), (0.50, 0.57, 0.06), (brass, dark)[k % 2], bevel=0.0, rot=(0, 0, 25))
    for row in range(2):
        y0 = -h + 0.9 + row * (h - 0.4)
        for k in range(6):
            x = -w + 1.15 + k * 1.78
            if (row, k) in ((0, 4), (1, 1)):
                continue  # somebody has been at it
            m.lathe([(0.0, 0.0), (0.0, 0.70), (0.25, 0.76), (0.32, 0.66), (2.5, 0.66), (2.5, 0.0)], brass, at=(x, y0, 0.1), n=26)
            m.lathe([(2.5, 0.0), (2.5, 0.68), (4.1, 0.66), (4.9, 0.50), (5.5, 0.24), (5.75, 0.0)], olive, at=(x, y0, 0.1), n=26)
            m.lathe([(3.0, 0.69), (3.35, 0.69), (3.35, 0.60), (3.0, 0.60), (3.0, 0.69)], red, at=(x, y0, 0.1), n=26)
    return m


def patch():
    """A plate for mending a warship, with a magnet at each corner."""
    m = Model("patch")
    plate = plating("plate", (128, 138, 146), panel=1.5, metallic=0.7, wear=1.0, grime=0.8)
    edge = plating("edge", (206, 106, 34), panel=9.0, metallic=0.3, wear=0.9)
    dark = plating("dark", (44, 46, 54), panel=9.0, roughness=0.5)
    steel = metal("steel", (170, 172, 180))
    glow = light_mat("glow", (110, 200, 255), 6.0)
    c = 0.62
    w, h = 2.45, 2.75
    m.plate([(-w + c, -h), (w - c, -h), (w, -h + c), (w, h - c), (w - c, h), (-w + c, h), (-w, h - c), (-w, -h + c)], edge, z=0.0, thick=0.34, bevel=0.06)
    k = 0.86
    m.plate([(x * k, y * k) for x, y in ((-w + c, -h), (w - c, -h), (w, -h + c), (w, h - c), (w - c, h), (-w + c, h), (-w, h - c), (-w, -h + c))], plate,
            z=0.12, thick=0.36, bevel=0.05)
    for s in (-1, 1):
        for t in (-1, 1):
            m.lathe([(0.26, 0.0), (0.26, 0.42), (0.46, 0.38), (0.50, 0.0)], dark, axis="Z", at=(s * 1.55, t * 1.85, 0), n=24)
            m.lathe([(0.48, 0.0), (0.48, 0.18), (0.54, 0.16), (0.55, 0.0)], glow, axis="Z", at=(s * 1.55, t * 1.85, 0), n=18)
        for j in range(5):
            m.ball((s * 0.55, -1.7 + 0.85 * j, 0.32), (0.13, 0.13, 0.08), steel)
    m.box((0, 0, 0.32), (0.30, 4.0, 0.10), dark, bevel=0.02)
    return m


def build(kind, **kw):
    return dict(riveter=riveter, sentry=sentry, rack=rack, patch=patch)[kind](**kw)
