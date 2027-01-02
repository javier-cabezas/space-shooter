"""What is in the scrapyard at night: the ship without a name, the machines that are switched off, Kane's watch
lights and the crate that the ship leaves."""

import math

from kit import Model, glass, light_mat, metal, plating


def paints():
    return dict(
        slate=plating("slate", (58, 72, 92), panel=0.7, metallic=0.5, wear=1.0, grime=1.3),
        patch=plating("patch", (92, 100, 108), panel=0.5, metallic=0.4, wear=1.2, grime=1.6),
        bone=plating("bone", (176, 172, 158), panel=0.9, metallic=0.2, wear=1.2, grime=1.6),
        dark=plating("dark", (34, 37, 44), panel=0.5, roughness=0.5),
        steel=metal("steel", (120, 124, 132)),
        rust=plating("rust", (112, 66, 44), panel=0.7, metallic=0.4, wear=1.4, grime=2.0),
        crimson=plating("crimson", (138, 22, 36), panel=0.9, metallic=0.35, wear=0.6, grime=1.0),
        gold=metal("gold", (226, 170, 62)),
        wood=plating("wood", (124, 88, 54), panel=0.45, metallic=0.0, wear=0.8, grime=1.2),
        rope=plating("rope", (188, 168, 126), panel=3.0, metallic=0.0, grime=1.0),
        pane=glass("pane", (28, 44, 58), glow=0.25),
        amber=light_mat("amber", (255, 170, 80), 5.0),
        blue=light_mat("blue", (70, 150, 255), 3.0),
        lens=light_mat("lens", (255, 238, 200), 6.0),
        jet=light_mat("jet", (120, 200, 255), 5.0))


def quarry():
    """Slim and old, with wings that bend down at the tips, and a coat of paint over whatever it was before."""
    m = Model("quarry")
    p = paints()
    m.loft([(3.2, 0, 0.0, 0.05, 0.06, 0.06, 2.2), (2.3, 0, 0.0, 0.24, 0.22, 0.2, 2.4), (1.0, 0, 0.04, 0.44, 0.40, 0.3, 2.7),
            (-0.6, 0, 0.06, 0.56, 0.50, 0.36, 3.0), (-2.0, 0, 0.04, 0.46, 0.40, 0.32, 3.0), (-2.7, 0, 0.0, 0.34, 0.30, 0.26, 2.8)], p["slate"])
    m.loft([(1.55, 0, 0.30, 0.10, 0.12, 0.04, 2.3), (0.95, 0, 0.42, 0.25, 0.30, 0.05, 2.3), (0.25, 0, 0.48, 0.24, 0.28, 0.05, 2.3),
            (-0.35, 0, 0.46, 0.12, 0.14, 0.04, 2.3)], p["pane"])
    m.box((0.18, -0.95, 0.55), (0.42, 0.62, 0.05), p["patch"], rot=(0, 0, 8), bevel=0.02)  # mended by hand
    m.box((0, -1.6, 0.48), (0.12, 1.1, 0.34), p["slate"], bevel=0.03)

    def side(s):
        m.plate([(s * 0.42, 0.95), (s * 1.75, -0.35), (s * 1.75, -1.25), (s * 0.45, -1.35)], p["slate"], z=0.02, thick=0.17, bevel=0.05)
        m.plate([(s * 1.72, -0.32), (s * 2.55, -1.35), (s * 2.50, -1.85), (s * 1.72, -1.25)], p["slate"], z=-0.16, thick=0.14, bevel=0.04)
        m.plate([(s * 1.05, 0.12), (s * 1.45, -0.27), (s * 1.45, -1.18), (s * 1.05, -1.24)], p["patch"], z=0.06, thick=0.13, bevel=0.03)
        m.lathe([(0.55, 0.0), (0.5, 0.20), (0.1, 0.27), (-1.3, 0.27), (-1.55, 0.20), (-1.5, 0.12), (-1.45, 0.0)], p["dark"], at=(s * 0.62, -1.0, 0.06), n=28)
        m.lathe([(-1.44, 0.13), (-1.46, 0.0)], p["jet"], at=(s * 0.62, -1.0, 0.06), n=24)
        # What is left of the two bars that were on it once.
        m.box((s * 0.80, -0.42, 0.13), (0.07, 0.42, 0.04), p["bone"], bevel=0.01)
        m.box((s * 0.93, -0.50, 0.13), (0.07, 0.42, 0.04), p["bone"], bevel=0.01)
        m.box((s * 2.50, -1.62, -0.12), (0.10, 0.50, 0.12), p["amber"], bevel=0.02)
        m.pipe([(s * 0.34, 0.9, 0.16), (s * 0.40, -0.4, 0.26)], 0.05, p["steel"])
    m.both(side)
    m.ball((0, -2.62, 0.22), (0.17, 0.17, 0.13), p["amber"])
    return m


def sleeper():
    """A fighting machine that has been switched off: folded up, rusty, with a dim blue eye."""
    m = Model("sleeper")
    p = paints()
    m.lathe([(-0.6, 0.0), (-0.6, 0.85), (-0.2, 1.10), (0.3, 1.02), (0.62, 0.66), (0.66, 0.0)], p["rust"], axis="Z", n=44)
    m.lathe([(0.56, 0.74), (0.72, 0.62), (0.72, 0.46), (0.60, 0.44)], p["dark"], axis="Z", n=40)
    m.ball((0, 0, 0.52), (0.36, 0.36, 0.26), p["blue"])
    for k in range(4):  # its arms, folded in against it
        a = math.radians(45 + 90 * k)
        c, s = math.cos(a), math.sin(a)
        m.box((c * 1.32, s * 1.32, 0.02), (0.72, 0.52, 0.46), p["patch"] if k % 2 else p["rust"], rot=(0, 0, 45 + 90 * k), bevel=0.08)
        m.pipe([(c * 1.5, s * 1.5, 0.2), (c * 1.2 - s * 0.75, s * 1.2 + c * 0.75, 0.34), (-s * 1.15 + c * 0.45, c * 1.15 + s * 0.45, 0.2)], 0.10, p["steel"])
    m.pipe([(0.3, 0.9, 0.35), (0.9, 1.5, 0.1), (1.6, 1.55, -0.1)], 0.05, p["dark"])  # a cable that came loose
    return m


def watchlight():
    """A lamp on a buoy with a turning head: the light itself is drawn by the game."""
    m = Model("watchlight")
    p = paints()
    m.lathe([(-0.7, 0.0), (-0.7, 1.6), (-0.3, 1.85), (0.1, 1.72), (0.25, 1.1), (0.25, 0.0)], p["dark"], axis="Z", n=48)
    m.lathe([(-0.28, 1.84), (-0.28, 2.02), (-0.06, 2.02), (-0.06, 1.80)], p["crimson"], axis="Z", n=48)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        m.box((math.cos(a) * 1.72, math.sin(a) * 1.72, 0.02), (0.5, 0.34, 0.30), p["gold"], rot=(0, 0, 45 + 90 * k), bevel=0.05)
    m.box((-0.52, 0, 0.72), (0.16, 0.6, 0.9), p["steel"], bevel=0.04)
    m.box((0.52, 0, 0.72), (0.16, 0.6, 0.9), p["steel"], bevel=0.04)
    m.lathe([(-0.72, 0.0), (-0.72, 0.42), (0.3, 0.62), (0.82, 0.74), (0.86, 0.66), (0.5, 0.52), (0.45, 0.0)], p["crimson"], at=(0, 0, 0.86), n=40)
    m.lathe([(0.58, 0.60), (0.56, 0.0)], p["lens"], at=(0, 0, 0.86), n=36)
    return m


def crate():
    """What it leaves: a wooden box with rope round it, and a lamp so that it is found."""
    m = Model("seat_crate")
    p = paints()
    m.box((0, 0, 0), (2.9, 2.5, 1.6), p["wood"], bevel=0.08)
    for x in (-1.36, 1.36):
        m.box((x, 0, 0.03), (0.26, 2.62, 1.66), p["steel"], bevel=0.04)
    for y in (-0.8, 0.0, 0.8):
        m.box((0, y, 0.82), (2.5, 0.05, 0.03), p["dark"], bevel=0.0)
    m.pipe([(0, -1.3, 0.3), (0, -1.28, 0.9), (0, 1.28, 0.9), (0, 1.3, 0.3)], 0.09, p["rope"])
    m.pipe([(-1.5, 0, 0.3), (-1.48, 0, 0.92), (1.48, 0, 0.92), (1.5, 0, 0.3)], 0.09, p["rope"])
    for s in (-1, 1):
        m.pipe([(0, 0, 1.0), (s * 0.35, 0.30, 1.05), (s * 0.55, 0.02, 1.0), (s * 0.3, -0.18, 1.0), (0, 0, 1.0)], 0.07, p["rope"])
    m.ball((1.05, 0.85, 0.95), (0.19, 0.19, 0.16), p["amber"])
    return m


def build(kind):
    return dict(quarry=quarry, sleeper=sleeper, watchlight=watchlight, crate=crate)[kind]()
