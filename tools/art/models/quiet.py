"""What still searches in Hale's Hour: a lamp on a buoy, a patrol, and the pair that carries a wall of light. They are
from the war, like the relay: blue grey, orange clamps, and nobody has looked after them for years."""

import math

from kit import Model, glass, light_mat, metal, plating


def paints():
    return dict(
        hull=plating("hull", (92, 106, 122), panel=0.9, metallic=0.45, wear=1.3, grime=1.8),
        dark=plating("dark", (40, 46, 54), panel=0.6, roughness=0.55, grime=1.4),
        rust=plating("rust", (110, 72, 52), panel=0.8, metallic=0.4, wear=1.3, grime=2.0),
        clamp=plating("clamp", (204, 112, 44), panel=1.4, metallic=0.2, wear=1.2, grime=1.4),
        steel=metal("steel", (124, 130, 138)),
        black=metal("black", (20, 22, 26), roughness=0.6),
        lens=light_mat("lens", (214, 238, 255), 7.0),
        eye=light_mat("eye", (120, 190, 255), 3.0))


def lamp(m, p, at, r):
    """A big lamp that points up the picture."""
    x, y, z = at
    m.lathe([(-0.9 * r, 0.0), (-0.9 * r, 0.55 * r), (-0.1 * r, 0.80 * r), (0.75 * r, 1.0 * r), (0.80 * r, 0.90 * r), (0.4 * r, 0.70 * r), (0.35 * r, 0.0)], p["dark"], at=at, n=44)
    m.lathe([(0.52 * r, 0.80 * r), (0.50 * r, 0.0)], p["lens"], at=at, n=40)
    m.lathe([(0.62 * r, 1.00 * r), (0.84 * r, 1.05 * r), (0.84 * r, 0.93 * r), (0.62 * r, 0.93 * r), (0.62 * r, 1.00 * r)], p["clamp"], at=at, n=44)


def post():
    m = Model("search_post")
    p = paints()
    m.lathe([(-0.7, 0.0), (-0.7, 1.5), (-0.3, 1.8), (0.1, 1.7), (0.25, 1.1), (0.25, 0.0)], p["hull"], axis="Z", n=48)
    for k in range(3):
        a = math.radians(30 + 120 * k)
        m.box((math.cos(a) * 1.75, math.sin(a) * 1.75, -0.1), (0.8, 0.5, 0.4), p["rust"], rot=(0, 0, 30 + 120 * k), bevel=0.06)
        m.ball((math.cos(a) * 2.05, math.sin(a) * 2.05, 0.05), 0.16, p["eye"])
    for s in (-1, 1):
        m.box((s * 1.05, 0.0, 0.7), (0.24, 0.8, 1.0), p["steel"], bevel=0.05)
    lamp(m, p, (0, 0.1, 0.95), 0.95)
    return m


def patrol():
    """A long body behind the lamp, with fins that it turns on."""
    m = Model("search_patrol")
    p = paints()
    m.loft([(1.6, 0, 0.0, 0.70, 0.62, 0.5, 2.6), (0.6, 0, 0.05, 1.05, 0.80, 0.6, 2.8), (-1.2, 0, 0.05, 0.90, 0.70, 0.5, 2.8), (-2.9, 0, 0.0, 0.42, 0.40, 0.3, 2.6)], p["hull"])
    for s in (-1, 1):
        m.plate([(s * 0.8, 0.8), (s * 2.6, -0.3), (s * 2.7, -1.3), (s * 0.8, -1.0)], p["hull"], z=0.0, thick=0.24, bevel=0.05)
        m.plate([(s * 2.2, -0.08), (s * 2.6, -0.3), (s * 2.7, -1.3), (s * 2.2, -1.2)], p["clamp"], z=0.02, thick=0.27, bevel=0.03)
        m.plate([(s * 0.3, -1.9), (s * 1.3, -2.7), (s * 1.3, -3.2), (s * 0.3, -2.8)], p["dark"], z=0.05, thick=0.2, bevel=0.04)
        m.lathe([(0.7, 0.0), (0.6, 0.30), (-1.0, 0.34), (-1.4, 0.24), (-1.3, 0.0)], p["dark"], at=(s * 1.45, -0.7, 0.18), n=28)
        m.lathe([(-1.32, 0.18), (-1.34, 0.0)], p["eye"], at=(s * 1.45, -0.7, 0.18), n=24)
        m.pipe([(s * 0.5, 1.2, 0.55), (s * 0.72, 0.0, 0.72), (s * 0.4, -1.4, 0.60)], 0.07, p["steel"])
    m.box((0, -0.6, 0.72), (0.5, 2.0, 0.20), p["rust"], bevel=0.05)
    m.box((0, -2.2, 0.6), (0.14, 1.2, 0.7), p["hull"], bevel=0.04)
    lamp(m, p, (0, 1.9, 0.15), 0.92)
    return m


def wall(side):
    """One of the pair. Its row of lamps points at the other one, across the lane."""
    m = Model("search_wall")
    p = paints()
    s = -side  # towards the middle
    m.box((-s * 0.9, 0, 0), (2.6, 8.6, 1.3), p["hull"], bevel=0.28)
    m.box((-s * 0.7, 0, 0.72), (1.3, 7.0, 0.3), p["dark"], bevel=0.08)
    for y in (-4.45, 4.45):
        m.box((-s * 0.7, y, 0.1), (2.2, 0.5, 1.5), p["clamp"], bevel=0.12)
    m.box((s * 0.75, 0, 0.1), (0.7, 8.8, 0.9), p["dark"], bevel=0.12)
    for k in range(7):
        y = -3.9 + 1.3 * k
        m.ball((s * 1.12, y, 0.25), (0.30, 0.46, 0.36), p["lens"])
        m.box((s * 0.72, y, 0.62), (0.5, 0.20, 0.16), p["steel"], bevel=0.03)
    for y in (-2.4, 2.4):
        m.lathe([(0.0, 0.0), (0.0, 0.62), (0.30, 0.52), (0.34, 0.0)], p["rust"], axis="Z", at=(-s * 0.9, y, 0.7), n=36)
    m.ball((-s * 0.9, 0.0, 0.92), (0.30, 0.30, 0.20), p["eye"])
    return m


def build(kind, side=1):
    return wall(side) if kind == "wall" else dict(post=post, patrol=patrol)[kind]()
