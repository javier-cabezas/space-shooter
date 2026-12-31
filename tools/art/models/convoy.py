"""What flies in Straight Through: three old freighters with food and water for a mining town, and Kane's toll gate with
its guns."""

import math

from kit import Model, glass, light_mat, metal, plating


def freighter(cargo, lame=False):
    """Seen from above, nose up: a blunt cab, a long back with the cargo on it, and two engines."""
    m = Model("freighter_" + cargo)
    body = dict(bear=(64, 104, 78), flour=(150, 132, 98), water=(78, 108, 132))[cargo]
    hull = plating("hull", body, panel=1.1, metallic=0.3, wear=1.1, grime=1.5)
    pale = plating("pale", (206, 200, 184), panel=1.6, metallic=0.2, wear=1.0, grime=1.3)
    dark = plating("dark", (46, 46, 52), panel=0.7, roughness=0.55, grime=1.2)
    orange = plating("orange", (214, 120, 44), panel=1.4, metallic=0.2, wear=0.9, grime=1.2)
    steel = metal("steel", (128, 130, 136))
    black = metal("black", (20, 20, 24), roughness=0.6)
    jet = light_mat("jet", (120, 190, 255), 8.0)
    warm = light_mat("warm", (255, 206, 130), 5.0)
    window = glass("window", (90, 140, 170), glow=0.9)
    # The back that carries it all, with ribs.
    m.box((0, -0.5, -0.35), (3.3, 6.6, 0.6), dark, bevel=0.12)
    for s in (-1, 1):
        m.box((s * 1.72, -0.5, 0.05), (0.34, 6.8, 0.8), hull, bevel=0.09)
        for y in (-3.2, -1.4, 0.4, 2.2):
            m.box((s * 1.72, y, 0.40), (0.46, 0.22, 0.26), orange if y in (-3.2, 2.2) else steel, bevel=0.04)
        # Engines, out on short arms.
        m.box((s * 1.9, -3.2, -0.1), (1.0, 0.9, 0.5), dark, bevel=0.10)
        dead = lame and s > 0
        m.lathe([(-2.4, 0.0), (-2.4, 0.42), (-2.7, 0.58), (-4.2, 0.62), (-4.7, 0.50), (-4.5, 0.42), (-4.48, 0.0)], black if dead else hull, at=(s * 2.15, 0, 0.0), n=32)
        if not dead:
            m.lathe([(-4.52, 0.42), (-4.56, 0.0)], jet, at=(s * 2.15, 0, 0.0), n=28)
        m.ball((s * 1.72, 3.0, 0.55), 0.12, warm)
    # The cab.
    m.box((0, 3.45, 0.1), (3.0, 1.7, 1.2), hull, bevel=0.28)
    m.box((0, 4.32, 0.0), (2.2, 0.5, 0.8), pale, bevel=0.16)
    m.box((0, 3.95, 0.62), (2.2, 0.55, 0.40), window, bevel=0.10)
    m.box((0, 3.05, 0.74), (1.2, 0.5, 0.22), pale, bevel=0.06)
    m.pipe([(0.95, 2.8, 0.7), (0.95, 2.8, 1.3)], 0.05, steel)
    if cargo == "water":
        for y in (1.35, -0.75, -2.85):
            m.lathe([(-0.95, 0.0), (-0.92, 0.5), (-0.72, 1.18), (0.72, 1.18), (0.92, 0.5), (0.95, 0.0)], pale, at=(0, y, 0.5), n=48)
            m.lathe([(-0.12, 1.20), (0.12, 1.20), (0.12, 1.24), (-0.12, 1.24), (-0.12, 1.20)], plating("blue", (60, 130, 190), panel=2.0), at=(0, y, 0.5), n=48)
    elif cargo == "flour":
        sack = plating("sack", (216, 202, 170), panel=9.0, metallic=0.0, roughness=0.9, wear=0.3, grime=0.9)
        for j in range(6):
            for i in range(3):
                m.ball((-0.95 + 0.95 * i + 0.12 * (j % 2), 1.75 - 0.98 * j, 0.42 + 0.08 * ((i + j) % 2)), (0.56, 0.60, 0.42), sack)
        for y in (1.2, -1.2, -3.2):  # and a strap over them
            m.box((0, y, 0.92), (3.3, 0.12, 0.06), orange, bevel=0.02)
    else:
        for j, (c, z) in enumerate(((orange, 0.75), (pale, 0.65), (hull, 0.75))):
            y = 1.35 - 2.1 * j
            m.box((0, y, z * 0.6), (2.9, 1.9, 1.1), c, bevel=0.12)
            for x in (-0.95, 0.0, 0.95):
                m.box((x, y, z * 0.6 + 0.57), (0.10, 1.7, 0.08), dark, bevel=0.02)
        m.box((0, -0.75, 1.00), (2.2, 0.95, 0.10), orange, bevel=0.02)
        m.text("FOOD", (0, -0.75, 1.08), 0.72, dark)
    if lame:
        ember = light_mat("ember", (255, 120, 40), 4.0)
        char = metal("char", (26, 24, 24), roughness=0.9)
        for x, y, r in ((1.5, -2.6, 0.62), (1.0, -3.4, 0.45), (1.9, -1.6, 0.40)):
            m.ball((x, y, 0.42), (r, r * 0.9, 0.24), char)
            m.ball((x + 0.05, y - 0.05, 0.60), r * 0.34, ember)
        for a in (20, -35, 70):
            m.box((1.5, -2.6, 0.62), (0.14, 1.4, 0.10), steel, rot=(12, 0, a), bevel=0.02)
    return m


def paints():
    return dict(crimson=plating("crimson", (138, 24, 34), panel=1.2, metallic=0.4, wear=0.7, grime=1.1),
                gold=plating("gold", (240, 178, 70), panel=9.0, metallic=0.8, roughness=0.28, wear=0.4, grime=0.6),
                dark=plating("dark", (42, 38, 46), panel=0.8, roughness=0.5, grime=1.1),
                steel=metal("steel", (120, 120, 128)),
                black=metal("black", (22, 20, 26), roughness=0.6),
                red=light_mat("red", (255, 60, 50), 7.0),
                lamp=light_mat("lamp", (255, 220, 140), 6.0))


def bar(side):
    """Half of the bar, from the middle of the lane to the edge and a bit beyond. The guns stand at 90, 230, 370 and 510."""
    m = Model("toll_bar")
    p = paints()
    m.box((0, 0, -0.2), (30.0, 3.4, 1.0), p["dark"], bevel=0.22)
    for s in (-1, 1):
        m.box((0, s * 1.85, 0.05), (30.0, 0.5, 1.1), p["crimson"], bevel=0.12)
        m.box((0, s * 1.85, 0.65), (30.0, 0.18, 0.12), p["gold"], bevel=0.03)
    for k in range(14):  # stripes, slanting to the middle
        x = -14.2 + 2.18 * k
        if abs(x - 1.0 * -side) > 2.7 and abs(x) < 12.9 and min(abs(x - g) for g in ((-6.0, 8.0) if side < 0 else (-8.0, 6.0))) > 2.6:
            m.box((x, 0, 0.34), (0.8, 2.9, 0.10), p["gold"], rot=(0, 0, 32 * side), bevel=0.02)
    for g in ((-6.0, 8.0) if side < 0 else (-8.0, 6.0)):
        m.lathe([(0.2, 0.0), (0.2, 2.5), (0.7, 2.3), (0.7, 1.95), (0.5, 1.9), (0.5, 0.0)], p["crimson"], axis="Z", at=(g, 0, 0), n=56)
        m.lathe([(0.70, 2.0), (0.80, 2.0), (0.80, 2.25), (0.70, 2.25), (0.70, 2.0)], p["gold"], axis="Z", at=(g, 0, 0), n=56)
    # The end where the halves meet.
    x = 14.3 * -side
    m.box((x, 0, 0.2), (1.2, 4.4, 1.5), p["gold"], bevel=0.14)
    for y in (-1.3, 0.0, 1.3):
        m.ball((x, y, 1.0), 0.20, p["red"])
    if side < 0:
        m.text("TOLL", (1.0, 0, 0.45), 1.7, p["gold"])
    else:
        m.text("KANE", (-1.0, 0, 0.45), 1.7, p["gold"])
    for k in range(16):  # what hangs the curtain
        m.lathe([(0.0, 0.0), (0.0, 0.18), (0.25, 0.16), (0.25, 0.0)], p["lamp"], axis="Z", at=(-14.0 + 1.87 * k, -2.15, 0.2), n=12)
    return m


def gun(wreck=False):
    """One fat barrel in a gold collar. Nose up."""
    m = Model("toll_gun")
    p = paints()
    if wreck:
        char = metal("char", (26, 24, 24), roughness=0.85)
        ember = light_mat("ember", (255, 110, 40), 3.0)
        m.lathe([(-0.2, 0.0), (-0.2, 1.7), (0.3, 1.5), (0.2, 1.0), (0.0, 0.0)], char, axis="Z", n=40)
        for x, y, r, w in ((0.5, 0.3, 30, 1.3), (-0.6, -0.3, -50, 1.1), (0.0, -0.7, 12, 0.9)):
            m.box((x, y, 0.35), (w, 0.28, 0.24), p["steel"], rot=(8, -10, r), bevel=0.05)
        m.ball((0.1, 0.0, 0.30), 0.36, ember)
        return m
    m.lathe([(-0.2, 0.0), (-0.2, 1.72), (0.35, 1.66), (0.80, 1.20), (0.90, 0.0)], p["crimson"], axis="Z", n=48)
    m.lathe([(0.34, 1.45), (0.46, 1.45), (0.50, 1.66), (0.34, 1.70), (0.34, 1.45)], p["gold"], axis="Z", n=48)
    m.lathe([(0.6, 0.0), (0.6, 0.50), (1.6, 0.44), (1.6, 0.36), (2.5, 0.34), (2.5, 0.50), (2.95, 0.50), (2.95, 0.28), (2.7, 0.26), (2.7, 0.0)], p["black"], at=(0, 0, 0.55), n=28)
    m.lathe([(1.55, 0.36), (1.85, 0.36), (1.85, 0.50), (1.55, 0.50), (1.55, 0.36)], p["gold"], at=(0, 0, 0.55), n=28)
    m.ball((0, -0.35, 0.90), (0.42, 0.42, 0.26), p["red"])
    for s in (-1, 1):
        m.box((s * 1.15, -0.3, 0.55), (0.45, 1.3, 0.5), p["dark"], bevel=0.08)
    return m


def build(kind, **kw):
    return dict(freighter=freighter, bar=bar, gun=gun)[kind](**kw)
