"""Kane's warning beacons, the messenger that goes with the alarm once they are out, and the mast that they all
call: a boom across the lane with a lamp in each of its six sockets. Crimson and gold, over the navy's grey."""

import math

from kit import Model, glass, light_mat, metal, plating


def paints():
    return dict(
        grey=plating("grey", (134, 140, 148), panel=0.8, metallic=0.35, wear=0.8, grime=1.4),
        crimson=plating("crimson", (138, 22, 36), panel=0.9, metallic=0.35, wear=0.6, grime=1.0),
        gold=metal("gold", (226, 170, 62)),
        dark=plating("dark", (42, 44, 52), panel=0.5, roughness=0.5),
        steel=metal("steel", (128, 130, 138)),
        yellow=plating("yellow", (214, 158, 26), panel=2.0, metallic=0.1, grime=1.4),
        red=light_mat("red", (255, 46, 30), 7.0),
        warm=light_mat("warm", (255, 176, 70), 1.5),
        core=light_mat("core", (255, 226, 160), 7.0),
        pane=glass("pane", (90, 24, 20), glow=0.6))


def beacon():
    """A buoy with a lamp under a cage, three fins to keep it still and the dish that it calls with."""
    m = Model("beacon")
    p = paints()
    m.lathe([(-0.5, 0.0), (-0.5, 1.45), (-0.2, 1.75), (0.25, 1.62), (0.42, 1.15), (0.42, 0.0)], p["grey"], axis="Z", n=48)
    m.lathe([(-0.24, 1.72), (-0.24, 1.90), (0.02, 1.90), (0.02, 1.70)], p["crimson"], axis="Z", n=48)
    for k in range(3):
        a = math.radians(90 + 120 * k)
        c, s = math.cos(a), math.sin(a)
        m.box((c * 1.95, s * 1.95, -0.05), (1.0, 0.42, 0.42), p["crimson"], rot=(0, 0, math.degrees(a)), bevel=0.06)
        m.box((c * 2.34, s * 2.34, 0.0), (0.24, 0.62, 0.58), p["gold"], rot=(0, 0, math.degrees(a)), bevel=0.05)
    m.lathe([(0.42, 1.02), (0.62, 0.96), (0.62, 0.72), (0.42, 0.72)], p["dark"], axis="Z", n=40)
    m.ball((0, 0, 0.70), (0.68, 0.68, 0.62), p["red"])
    for k in range(3):
        a = math.radians(30 + 60 * k)
        c, s = math.cos(a), math.sin(a)
        m.pipe([(c * 0.86, s * 0.86, 0.55), (c * 0.5, s * 0.5, 1.30), (0, 0, 1.46), (-c * 0.5, -s * 0.5, 1.30), (-c * 0.86, -s * 0.86, 0.55)], 0.07, p["steel"])
    for k in range(6):
        a = math.radians(60 * k + 15)
        m.box((math.cos(a) * 1.32, math.sin(a) * 1.32, 0.34), (0.30, 0.20, 0.14), p["yellow"] if k % 2 else p["dark"], rot=(0, 0, math.degrees(a)), bevel=0.03)
    return m


def runner():
    """A racer that flies itself, with an engine far too big for it, and a red lamp on its tail. Nose up the screen."""
    m = Model("runner")
    p = paints()
    m.loft([(2.5, 0, 0.0, 0.06, 0.06, 0.06, 2.2), (1.6, 0, 0.0, 0.28, 0.24, 0.2, 2.4), (0.3, 0, 0.0, 0.52, 0.42, 0.3, 2.8),
            (-1.1, 0, 0.0, 0.62, 0.46, 0.34, 3.0), (-1.9, 0, 0.0, 0.48, 0.38, 0.3, 3.0)], p["crimson"])
    m.loft([(1.0, 0, 0.26, 0.16, 0.18, 0.05, 2.4), (0.4, 0, 0.34, 0.27, 0.30, 0.05, 2.4), (-0.3, 0, 0.36, 0.20, 0.22, 0.05, 2.4)], p["pane"])
    m.box((0, 1.4, 0.16), (0.14, 1.3, 0.20), p["gold"], bevel=0.02)
    m.lathe([(-1.2, 0.0), (-1.2, 0.52), (-2.0, 0.60), (-2.5, 0.50), (-2.42, 0.36), (-2.3, 0.0)], p["dark"], at=(0, 0, 0.16), n=36)
    m.lathe([(-1.55, 0.62), (-1.72, 0.65), (-1.72, 0.58), (-1.55, 0.55), (-1.55, 0.62)], p["gold"], at=(0, 0, 0.16), n=36)

    def side(s):
        m.plate([(s * 0.45, 0.2), (s * 1.75, -1.25), (s * 1.75, -1.85), (s * 0.45, -1.35)], p["crimson"], z=0.0, thick=0.16, bevel=0.04)
        m.plate([(s * 1.42, -0.88), (s * 1.75, -1.25), (s * 1.75, -1.85), (s * 1.42, -1.73)], p["gold"], z=0.02, thick=0.17, bevel=0.03)
        m.lathe([(0.5, 0.0), (0.45, 0.15), (-0.7, 0.17), (-0.9, 0.12), (-0.9, 0.0)], p["grey"], at=(s * 0.95, -0.95, 0.10), n=24)
        m.box((s * 1.78, -1.55, 0.10), (0.10, 0.75, 0.34), p["dark"], bevel=0.03)
    m.both(side)
    m.ball((0, -1.35, 0.72), (0.20, 0.26, 0.16), p["red"])
    return m


def lamp(lit=True):
    """A lamp of the mast, with its four shutters folded back, or closed over it."""
    m = Model("mast_lamp")
    p = paints()
    m.lathe([(-0.5, 0.0), (-0.5, 2.05), (-0.1, 2.35), (0.25, 2.30), (0.25, 1.95), (0.05, 1.80), (0.05, 0.0)], p["dark"], axis="Z", n=56)
    m.lathe([(0.20, 1.98), (0.20, 2.26), (0.34, 2.26), (0.34, 1.98), (0.20, 1.98)], p["gold"], axis="Z", n=56)
    if lit:
        m.ball((0, 0, 0.10), (1.62, 1.62, 0.80), p["warm"])
        m.ball((0, 0, 0.60), (0.55, 0.55, 0.42), p["core"])
        for r in (0.95, 1.34):  # the rings of its lens
            m.lathe([(0.72, r), (0.72, r + 0.07), (0.92, r + 0.07), (0.92, r), (0.72, r)], p["steel"], axis="Z", n=56)
        for k in range(4):
            a = math.radians(45 + 90 * k)
            m.box((math.cos(a) * 2.30, math.sin(a) * 2.30, 0.75), (0.24, 2.1, 1.0), p["crimson"], rot=(0, 0, math.degrees(a)), bevel=0.06)
        return m
    for k in range(4):
        a = 45 + 90 * k
        r = math.radians(a)
        m.box((math.cos(r) * 0.92, math.sin(r) * 0.92, 0.52), (1.72, 1.72, 0.22), p["crimson"], rot=(0, 0, a), bevel=0.05)
        m.box((math.cos(r) * 1.45, math.sin(r) * 1.45, 0.68), (0.30, 1.0, 0.14), p["steel"], rot=(0, 0, a), bevel=0.03)
    for a in (0, 90):
        m.box((0, 0, 0.66), (3.4, 0.16, 0.10), p["yellow"], rot=(0, 0, a), bevel=0.01)
    m.lathe([(0.55, 0.0), (0.55, 0.42), (0.84, 0.36), (0.84, 0.0)], p["dark"], axis="Z", n=24)
    return m


def mast():
    """The boom that the lamps are on, across the top of the screen, and the dish in the middle of it."""
    m = Model("mast")
    p = paints()
    for y in (-4.0, -3.0):
        m.pipe([(-24.5, y, 0.0), (24.5, y, 0.0)], 0.26, p["steel"])
    for k in range(24):
        x = -23.5 + 2.0 * k
        m.pipe([(x - 0.8, -4.0, 0.0), (x + 0.8, -3.0, 0.0)] if k % 2 else [(x - 0.8, -3.0, 0.0), (x + 0.8, -4.0, 0.0)], 0.13, p["steel"])
    for y in (3.1, 4.1):
        m.pipe([(-12.5, y, 0.0), (12.5, y, 0.0)], 0.26, p["steel"])
    for k in range(12):
        x = -11.0 + 2.0 * k
        m.pipe([(x - 0.8, 3.1, 0.0), (x + 0.8, 4.1, 0.0)] if k % 2 else [(x - 0.8, 4.1, 0.0), (x + 0.8, 3.1, 0.0)], 0.13, p["steel"])

    def side(s):
        for x, y in ((21.0, -3.6), (3.0, -3.6), (9.0, 3.6)):
            m.box((s * x, y, -0.15), (5.4, 5.0 if y < 0 else 4.6, 0.7), p["grey"], bevel=0.3)
            m.box((s * x, y, 0.06), (4.6, 0.30, 0.50), p["crimson"], bevel=0.04)
        m.pipe([(s * 3.4, 0.4, 0.0), (s * 9.0, 2.4, 0.0)], 0.34, p["grey"])
        m.pipe([(s * 4.0, -1.0, 0.0), (s * 18.8, -2.6, 0.0)], 0.20, p["dark"])
        m.box((s * 25.0, -3.5, 0.1), (1.5, 2.6, 1.1), p["dark"], bevel=0.12)
        m.ball((s * 25.0, -3.5, 0.75), 0.30, p["red"])
        m.greeble((s * 12.4 if s > 0 else -17.6, -4.6, 17.6 if s > 0 else s * 12.4, -2.4), 0.2, 9, [p["dark"], p["grey"], p["steel"]], seed=6, size=(0.4, 1.1), mirror=False)
    m.both(side)
    # The body of the mast, and the dish on it, turned towards Kane.
    m.box((0, 1.2, -0.1), (7.0, 6.2, 1.5), p["grey"], bevel=0.35)
    m.box((0, 5.3, -0.1), (3.4, 3.0, 1.0), p["dark"], bevel=0.2)
    for y in (-1.3, 3.7):
        m.box((0, y, 0.70), (7.0, 0.42, 0.24), p["gold"], bevel=0.05)
    m.lathe([(0.75, 0.0), (0.80, 0.9), (1.10, 1.9), (1.60, 2.5), (1.72, 2.5), (1.30, 1.8), (1.05, 0.0)], p["crimson"], axis="Z", at=(0, 1.2, 0.0), n=64)
    m.lathe([(1.58, 2.44), (1.58, 2.62), (1.78, 2.62), (1.78, 2.44), (1.58, 2.44)], p["gold"], axis="Z", at=(0, 1.2, 0.0), n=64)
    for k in range(3):
        a = math.radians(90 + 120 * k)
        m.pipe([(math.cos(a) * 2.2, 1.2 + math.sin(a) * 2.2, 1.5), (0, 1.2, 2.7)], 0.08, p["steel"])
    m.ball((0, 1.2, 2.7), 0.26, p["red"])
    m.greeble((0.8, -0.9, 3.2, 0.0), 0.65, 8, [p["dark"], p["steel"]], seed=3, size=(0.25, 0.7))
    return m


def build(kind, **kw):
    return dict(beacon=beacon, runner=runner, lamp=lamp, mast=mast)[kind](**kw)
