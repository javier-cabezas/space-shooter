"""What lies across the lane of a race: the posts of its gates, wrecks, Kane's barriers and posters, and the
two doors at the end of it. The lane's own things are white and teal, Kane's are crimson and gold."""

import math
import random

from kit import Model, glass, light_mat, metal, plating


def parts():
    return dict(
        white=plating("white", (196, 200, 204), panel=0.6, metallic=0.25, grime=1.1),
        teal=plating("teal", (24, 104, 112), panel=0.6, metallic=0.35, grime=1.1),
        crimson=plating("crimson", (128, 20, 34), panel=0.7, metallic=0.35, grime=1.0),
        poster=plating("poster", (150, 22, 38), panel=9.0, metallic=0.0, roughness=0.8, grime=0.6),
        gold=metal("gold", (226, 170, 62)),
        hull=plating("hull", (104, 100, 98), panel=0.45, metallic=0.4, grime=2.2),
        rust=plating("rust", (116, 70, 44), panel=0.4, metallic=0.3, grime=2.4),
        dark=plating("dark", (44, 46, 54), panel=0.4, roughness=0.5),
        steel=metal("steel", (126, 128, 134)),
        black=metal("black", (24, 24, 30), roughness=0.5),
        yellow=plating("yellow", (214, 158, 26), panel=2.0, metallic=0.1, grime=1.4),
        lamp=light_mat("lamp", (255, 190, 70), 4.0),
        red=light_mat("red", (255, 40, 30), 4.0),
        ember=light_mat("ember", (255, 96, 20), 2.4),
        glass=glass("glass", (24, 60, 74), glow=0.4),
    )


def post(m, p):
    """A buoy: a weighted ring with a lamp on a stem, and a teal collar."""
    m.lathe([(-0.35, 0.0), (-0.35, 1.05), (-0.10, 1.25), (0.15, 1.05), (0.20, 0.62), (0.20, 0.0)], p["white"], axis="Z", n=40)
    m.lathe([(-0.14, 1.20), (-0.14, 1.34), (0.02, 1.34), (0.02, 1.16)], p["teal"], axis="Z", n=40)
    m.lathe([(0.15, 0.50), (0.75, 0.42), (0.80, 0.30), (0.80, 0.0)], p["teal"], axis="Z", n=32)
    m.ball((0, 0, 1.0), (0.42, 0.42, 0.42), p["lamp"])
    for k in range(4):
        a = math.radians(45 + 90 * k)
        m.box((math.cos(a) * 1.18, math.sin(a) * 1.18, -0.05), (0.62, 0.26, 0.26), p["dark"], rot=(0, 0, math.degrees(a)), bevel=0.04)


def barrier(m, p):
    """One length of a crowd barrier built like a bank vault. It ends flush, so that lengths make a wall."""
    m.box((0, 0, 0.0), (6.0, 1.9, 1.1), p["crimson"], bevel=0.10)
    for s in (-1, 1):
        m.box((0, s * 0.92, 0.42), (6.0, 0.24, 0.42), p["gold"], bevel=0.05)
        m.box((s * 2.80, 0, 0.30), (0.36, 2.3, 1.2), p["dark"], bevel=0.06)
        m.ball((s * 2.80, 0, 0.98), (0.24, 0.24, 0.20), p["red"])
    for k in range(-3, 4):
        m.box((k * 0.72, 0.0, 0.58), (0.26, 1.75, 0.08), p["yellow"] if k % 2 else p["black"], rot=(0, 0, 32), bevel=0.01)


def poster(m, p):
    """The same length, but only a frame with Kane's name stretched over it: it tears."""
    for s in (-1, 1):
        m.box((0, s * 1.35, 0.0), (6.0, 0.16, 0.24), p["gold"], bevel=0.04)
        m.box((s * 2.90, 0, 0.0), (0.16, 2.8, 0.24), p["gold"], bevel=0.04)
        for t in (-1, 1):
            m.ball((s * 2.90, t * 1.35, 0.10), (0.20, 0.20, 0.20), p["lamp"])
    m.box((0, 0, 0.02), (5.5, 2.4, 0.05), p["poster"], bevel=0.01)
    m.text("KANE", (0, -0.02, 0.06), 1.55, p["gold"], depth=0.04)
    for k in range(-3, 4):
        m.pipe([(k * 0.80, 1.18, 0.05), (k * 0.80, 1.38, 0.08)], 0.04, p["black"])
        m.pipe([(k * 0.80, -1.18, 0.05), (k * 0.80, -1.38, 0.08)], 0.04, p["black"])


def wreck(m, p, seed, size):
    """A piece of a broken freighter: a length of hull, torn open at both ends, with its ribs showing."""
    r = random.Random(seed)
    long, wide, tall = size
    m.loft([(long * 0.50, 0.10, 0.0, wide * 0.34, tall * 0.34, tall * 0.34, 3.0), (long * 0.30, 0, 0.0, wide * 0.50, tall * 0.5, tall * 0.5, 3.2),
            (-long * 0.20, 0, 0.0, wide * 0.52, tall * 0.5, tall * 0.5, 3.2), (-long * 0.42, -0.12, 0.0, wide * 0.40, tall * 0.4, tall * 0.4, 3.0)],
           p["hull"])
    m.box((0, long * 0.04, tall * 0.34), (wide * 0.62, long * 0.30, tall * 0.42), p["black"], bevel=0.04)  # a hold, torn open
    for k in range(4):
        y = long * (-0.08 + 0.08 * k)
        m.box((0, y, tall * 0.54), (wide * 0.70, long * 0.022, tall * 0.10), p["steel"], bevel=0.01, rot=(0, 0, r.uniform(-8, 8)))
    m.ball((wide * 0.10, long * 0.02, tall * 0.44), (wide * 0.14, long * 0.07, tall * 0.08), p["ember"])
    for k in range(9):  # plates peeled back along the tears
        end = 1 if k % 2 else -1
        x = r.uniform(-0.42, 0.42) * wide
        y = end * long * r.uniform(0.36, 0.52)
        m.box((x, y, r.uniform(-0.1, 0.4) * tall), (wide * r.uniform(0.10, 0.26), long * r.uniform(0.08, 0.20), 0.10),
              p[r.choice(("hull", "rust", "dark"))], rot=(r.uniform(-50, 50), r.uniform(-35, 35), r.uniform(-40, 40)), bevel=0.02)
    for k in range(5):
        x = r.uniform(-0.3, 0.3) * wide
        end = 1 if k % 2 else -1
        m.pipe([(x, end * long * 0.34, 0.1), (x + r.uniform(-0.3, 0.3), end * long * 0.50, r.uniform(0.0, 0.5)),
                (x + r.uniform(-0.7, 0.7), end * long * 0.62, r.uniform(-0.3, 0.6))], 0.06, p["steel"])
    m.greeble((-wide * 0.42, -long * 0.34, wide * 0.42, -long * 0.12), tall * 0.44, 14, [p["steel"], p["dark"], p["rust"]], seed=seed,
              size=(0.12, 0.45), height=(0.05, 0.18), mirror=False)


def door(m, p, side):
    """Half of the gate at the end of the lane. `side` is where its frame is: -1 is the half on the left."""
    inner = -side
    m.box((0, 0, 0.0), (32.0, 7.2, 1.8), p["white"], bevel=0.16)
    for y in (-3.1, 3.1):
        m.box((0, y, 0.86), (32.0, 0.7, 0.36), p["teal"], bevel=0.06)
    for k in range(-4, 5):
        m.box((k * 3.5, 0, 0.92), (0.30, 5.4, 0.22), p["dark"], bevel=0.04)
    m.greeble((-14.0, 1.5, 14.0, 2.6), 0.92, 40, [p["steel"], p["dark"], p["white"]], seed=5, size=(0.2, 0.7), height=(0.05, 0.22))
    m.box((inner * 15.2, 0, 0.55), (1.7, 7.4, 1.5), p["black"], bevel=0.08)  # the edge that meets the other half
    for k in range(-3, 4):
        m.box((inner * 15.2, k * 1.02, 1.34), (1.75, 0.44, 0.06), p["yellow"], rot=(0, 0, 26), bevel=0.01)
        if k % 3 == 0:
            m.ball((inner * 13.9, k * 0.95, 1.05), (0.30, 0.30, 0.24), p["red"])
    m.box((inner * 5.6, -0.55, 0.98), (14.4, 3.3, 0.14), p["dark"], bevel=0.05)
    m.text("MIND" if side < 0 else "THE GAP", (inner * 5.6, -0.55, 1.06), 2.5, p["lamp"], depth=0.05)


def build(kind, **kw):
    m = Model(kind)
    dict(post=post, barrier=barrier, poster=poster, wreck=wreck, door=door)[kind](m, parts(), **kw)
    return m
