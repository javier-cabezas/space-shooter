"""The Perch, the squadron's home: a worn-out space diner with a hangar bolted to it. It lies along
the bottom of the field, 360 game units wide, its front towards the bottom of the screen."""

import math

from kit import Model, glass, light_mat, metal, plating


def build(lit=True):
    on = 1.0 if lit else 0.0
    grey = plating("grey", (126, 130, 138), panel=1.0, grime=1.1)
    dark = plating("dark", (56, 60, 70), panel=0.6, roughness=0.5)
    cream = plating("cream", (188, 172, 138), panel=1.1, grime=1.1, metallic=0.2)
    rust = plating("rust", (150, 74, 38), panel=0.8, metallic=0.3, roughness=0.6)
    teal = plating("teal", (34, 104, 108), panel=0.9, metallic=0.35)
    steel = metal("steel", (118, 120, 128))
    black = plating("black", (22, 22, 28), panel=3.0)
    yellow = plating("yellow", (222, 168, 40), panel=4.0, metallic=0.2)
    window = light_mat("window", (255, 140, 44), 3.2 * on + 0.02)
    neon = light_mat("neon", (40, 190, 255), 4.0 * on + 0.02)
    pink = light_mat("pink", (255, 24, 84), 3.6 * on + 0.02)
    lamp = light_mat("lamp", (255, 226, 170), 14.0 * on + 0.02)
    red = light_mat("red", (255, 14, 8), 3.0 * on + 0.02)
    bay = light_mat("bay", (60, 150, 255), 1.6 * on + 0.01)
    dome = glass("dome", (24, 60, 70), glow=0.3 * on)
    m = Model("perch")

    # The deck everything stands on, chamfered, with a walkway and lamps along the front.
    m.plate([(-17.6, -2.2), (-16.9, -3.1), (16.9, -3.1), (17.6, -2.2), (17.6, 0.9), (16.4, 2.2), (-16.4, 2.2), (-17.6, 0.9)], dark,
            z=-0.45, thick=0.9, bevel=0.10)
    m.plate([(-16.6, -2.15), (16.6, -2.15), (16.6, -2.95), (-16.6, -2.95)], steel, z=0.02, thick=0.10, bevel=0.02)
    for i in range(34):
        x = -16.4 + i * (32.8 / 33)
        m.box((x, -3.11, -0.30), (0.42, 0.04, 0.16), yellow if i % 2 else black, bevel=0.0)
    m.row((-15.8, -2.96, 0.13), (15.8, -2.96, 0.13), 13, (0.16, 0.10, 0.12), lamp)

    # The mess: a round-ended diner, cream over teal, long windows and a neon sign on the roof.
    body = []
    for k in range(13):
        a = math.pi * (k / 12.0) - math.pi / 2
        body.append((3.6 + 1.7 * math.cos(a), -0.15 + 1.75 * math.sin(a)))
    outline = body + [(-x, y) for x, y in reversed(body)]
    m.plate(outline, teal, z=0.55, thick=1.1, bevel=0.06)
    m.plate(outline, steel, z=1.13, thick=0.10, bevel=0.02)
    m.plate([(x * 0.985, -0.15 + (y + 0.15) * 0.97) for x, y in outline], window, z=1.50, thick=0.66, bevel=0.0)
    m.plate([(x * 1.02, -0.15 + (y + 0.15) * 1.05) for x, y in outline], cream, z=1.98, thick=0.32, bevel=0.10, segments=3)
    m.plate([(x * 0.80, -0.05 + (y + 0.15) * 0.74) for x, y in outline], cream, z=2.24, thick=0.26, bevel=0.08)
    for i in range(12):  # window posts
        x = -4.4 + i * 0.8
        m.box((x, -1.87, 1.50), (0.09, 0.08, 0.70), steel, bevel=0.01)
    m.row((-4.6, -1.92, 1.98), (4.6, -1.92, 1.98), 24, (0.10, 0.05, 0.10), pink)
    # The door, its steps and the light over them.
    m.box((0, -1.95, 0.80), (1.05, 0.30, 1.45), steel, bevel=0.05)
    m.box((0, -2.11, 0.78), (0.70, 0.05, 1.10), window, bevel=0.0)
    m.box((0, -2.30, 0.12), (1.5, 0.5, 0.12), yellow, bevel=0.02)
    # The sign.
    m.box((0, 0.10, 3.05), (6.5, 0.30, 1.42), black, rot=(-24, 0, 0), bevel=0.07)
    m.both(lambda s: m.box((s * 2.6, 0.42, 2.55), (0.18, 0.18, 1.1), steel, bevel=0.02))
    sign = math.radians(24)
    front = (0, 0.10 - 0.17 * math.cos(sign) , 3.05 + 0.17 * math.sin(sign))
    m.text("THE PERCH", front, 1.02, neon, depth=0.06, rot=(66, 0, 0), spacing=1.10, bevel=0.02)
    edge = [(-3.12, -0.62), (3.12, -0.62), (3.12, 0.62), (-3.12, 0.62), (-3.12, -0.62)]
    up = (0.0, math.sin(sign), math.cos(sign))
    pts = [(x, front[1] + v * up[1], front[2] + v * up[2]) for x, v in edge]
    for a, b in zip(pts, pts[1:]):
        m.pipe([a, b], 0.045, pink)
    m.greeble((-4.2, 0.55, 4.2, 1.05), 2.36, 12, [steel, dark, rust], seed=3, height=(0.10, 0.40), mirror=False)

    # The hangar on the right: a vaulted bay, its door half open and light inside.
    for k in range(9):
        a = math.pi * k / 8
        m.box((10.6 - 2.95 * math.cos(a), -0.10, 0.10 + 2.05 * math.sin(a)), (0.95, 3.5, 0.20), grey if k % 2 else cream,
              rot=(0, math.degrees(a) - 90, 0), bevel=0.04)
    m.lathe([(1.50, 0.0), (1.50, 2.35)], dark, at=(10.6, 0, 0.05), n=40)
    m.box((10.6, -1.35, 0.85), (4.7, 0.05, 1.6), bay, bevel=0.0)
    m.box((10.6, -1.62, 1.55), (5.0, 0.10, 0.55), steel, bevel=0.03)
    for i in range(8):
        m.box((8.45 + i * 0.615, -1.70, 1.34), (0.32, 0.05, 0.14), yellow if i % 2 else black, rot=(0, 25, 0), bevel=0.0)
    m.both(lambda s: m.box((10.6 + s * 2.65, -1.75, 0.85), (0.38, 0.36, 1.75), rust, bevel=0.05))
    m.both(lambda s: m.ball((10.6 + s * 2.65, -1.85, 1.85), 0.15, red))
    # Somebody's ship inside, nose out.
    m.loft([(-2.35, 10.6, 0.60, 0.05, 0.05, 0.05, 2.0), (-1.6, 10.6, 0.62, 0.40, 0.30, 0.22, 2.0), (-0.9, 10.6, 0.62, 0.55, 0.36, 0.25, 2.2)],
           rust, n=24)
    m.both(lambda s: m.plate([(10.6 + s * 0.4, -1.6), (10.6 + s * 1.6, -1.15), (10.6 + s * 1.6, -0.9), (10.6 + s * 0.4, -0.9)], grey,
                             z=0.55, thick=0.12))
    m.pipe([(13.4, 0.6, 0.4), (14.2, 0.6, 1.1), (15.1, 0.3, 0.9), (15.4, 0.0, 0.2)], 0.16, steel)
    # Fuel tanks at the end of the deck.
    for i, (x, mat) in enumerate(((14.6, rust), (15.7, cream))):
        m.lathe([(0.0, 0.52), (1.55, 0.52), (1.85, 0.34), (1.95, 0.0)], mat, axis="Z", at=(x, -0.9 + 0.5 * i, 0), n=36)
        for z in (0.45, 1.15):
            m.lathe([(z - 0.05, 0.53), (z - 0.03, 0.57), (z + 0.03, 0.57), (z + 0.05, 0.53)], steel, axis="Z", at=(x, -0.9 + 0.5 * i, 0), n=36)

    # Crew quarters on the left: stacked, patched containers and a glass garden.
    m.box((-8.0, 0.10, 0.80), (3.7, 2.9, 1.6), grey, bevel=0.07)
    m.box((-11.4, 0.05, 0.70), (2.8, 2.8, 1.4), rust, bevel=0.07)
    m.box((-7.6, 0.45, 2.00), (2.5, 1.8, 0.95), cream, rot=(0, 0, 4), bevel=0.07)
    for (x0, x1, y, z, n) in ((-9.3, -6.7, -1.37, 1.00, 5), (-12.3, -10.5, -1.37, 0.90, 4), (-8.4, -6.8, -0.50, 2.05, 3)):
        m.row((x0, y, z), (x1, y, z), n, (0.40, 0.05, 0.34), window)
        for i in range(n):
            t = i / (n - 1)
            m.box((x0 + (x1 - x0) * t, y - 0.03, z - 0.24), (0.54, 0.10, 0.07), steel, bevel=0.01)
    m.box((-9.95, -1.0, 0.75), (0.5, 0.9, 1.3), black, bevel=0.03)
    m.box((-11.0, -1.40, 0.35), (0.75, 0.06, 0.50), grey, rot=(0, 7, 0), bevel=0.02)   # a patch
    m.box((-6.6, 0.10, 1.63), (0.95, 0.8, 0.06), rust, rot=(0, 0, 11), bevel=0.02)      # and another
    m.ball((-11.4, 0.05, 1.42), (1.12, 1.12, 0.92), dome)
    m.lathe([(-0.02, 1.30), (0.14, 1.26), (0.14, 1.08)], steel, axis="Z", at=(-11.4, 0.05, 1.40), n=40)
    for a in (0, 60, 120):
        r = math.radians(a)
        m.pipe([(-11.4 + 1.14 * math.cos(r), 0.05 + 1.14 * math.sin(r), 1.42), (-11.4 + 0.85 * math.cos(r), 0.05 + 0.85 * math.sin(r), 2.10),
                (-11.4, 0.05, 2.38), (-11.4 - 0.85 * math.cos(r), 0.05 - 0.85 * math.sin(r), 2.10),
                (-11.4 - 1.14 * math.cos(r), 0.05 - 1.14 * math.sin(r), 1.42)], 0.045, steel)
    # The big dish, looking up and away.
    m.lathe([(0.0, 0.42), (0.7, 0.26), (1.35, 0.20), (1.35, 0.0)], dark, axis="Z", at=(-14.8, 0.2, 0), n=28)
    m.lathe([(0.00, 0.0), (0.05, 0.5), (0.22, 1.05), (0.48, 1.45), (0.55, 1.48), (0.50, 1.40), (0.28, 1.0), (0.13, 0.5), (0.09, 0.0)], cream,
            axis="Z", at=(-14.8, 0.1, 1.45), rot=(38, -16, 0), n=56)
    m.lathe([(0.0, 0.05), (1.1, 0.03), (1.12, 0.12), (1.25, 0.10), (1.25, 0.0)], steel, axis="Z", at=(-14.8, 0.1, 1.45), rot=(38, -16, 0), n=16)
    # Masts, pipes and clutter.
    for (x, y, h) in ((-5.75, 1.3, 3.6), (5.9, 1.2, 4.2), (6.4, 1.4, 3.0)):
        m.lathe([(0.0, 0.09), (h, 0.03), (h, 0.0)], steel, axis="Z", at=(x, y, 0.4), n=12)
        m.ball((x, y, h + 0.45), 0.11, red)
        m.box((x, y, h * 0.72), (0.9, 0.04, 0.04), steel, bevel=0.0)
        m.box((x, y, h * 0.86), (0.6, 0.04, 0.04), steel, bevel=0.0)
    m.pipe([(5.4, 0.9, 0.5), (6.1, 0.9, 1.2), (7.0, 0.9, 1.2), (7.8, 0.9, 0.6)], 0.20, teal)
    m.pipe([(-5.3, 0.8, 0.6), (-5.7, 0.8, 1.0), (-6.1, 0.8, 0.8)], 0.22, teal)
    m.greeble((-16.2, 1.0, -13.4, 2.0), 0.0, 10, [steel, dark, rust], seed=21, height=(0.1, 0.5), mirror=False)
    m.greeble((5.6, -1.7, 7.4, 0.5), 0.0, 14, [steel, rust, yellow, grey], seed=22, size=(0.2, 0.6), height=(0.2, 0.7), mirror=False)
    m.greeble((-16.6, -1.8, -15.6, 0.6), 0.0, 8, [steel, rust, cream], seed=23, size=(0.2, 0.6), height=(0.2, 0.7), mirror=False)
    return m
