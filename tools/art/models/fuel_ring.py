"""A fuel ring from Fill Her Up: a tanker's docking hoop the ship holds station in. The hoop has a
gauge of lamps around it, and an inner collar with four fuel arms that turns.

The game's ring is a circle of radius 60, so it faces the camera squarely (tilt 0)."""

import math

from kit import Model, light_mat, metal, plating

LAMPS = 36
COLLAR_TURN = 90.0  # the collar looks the same after this many degrees


def _around(m, count, radius, fn, start=0.0):
    for k in range(count):
        a = start + 360.0 / count * k
        r = math.radians(a)
        fn(k, math.sin(r) * radius, math.cos(r) * radius, -a)


def build(part="hoop", lamps="off"):
    """`part` is the still hoop or the turning collar; `lamps` is off, amber or green."""
    white = plating("white", (176, 174, 166), panel=0.9)
    orange = plating("orange", (214, 104, 26), panel=1.3, metallic=0.3, wear=1.0)
    dark = plating("dark", (50, 52, 60), panel=0.5, roughness=0.5)
    steel = metal("steel", (120, 122, 130))
    black = plating("black", (26, 26, 30), panel=4.0)
    yellow = plating("yellow", (232, 176, 34), panel=4.0, metallic=0.2)
    m = Model("ring")
    glow = {"off": plating("lamp_off", (60, 44, 26), panel=9.0, roughness=0.2),
            "amber": light_mat("lamp", (255, 92, 0), 1.9),
            "green": light_mat("lamp", (10, 255, 50), 1.5)}[lamps]

    beacon = glow if lamps == "green" else light_mat("beacon", (255, 92, 0), 1.9)  # the same in "ring" and "ring_amber"

    if part == "hoop":
        # The hoop: a square-shouldered tube, light plating between dark clamps.
        m.lathe([(-0.55, 5.55), (0.20, 5.42), (0.50, 5.60), (0.58, 5.95), (0.50, 6.42), (0.15, 6.62), (-0.55, 6.50), (-0.55, 5.55)],
                white, axis="Z", n=144)
        m.lathe([(0.50, 5.78), (0.64, 5.80), (0.64, 6.20), (0.50, 6.24), (0.50, 5.78)], dark, axis="Z", n=144)
        _around(m, LAMPS, 6.0, lambda k, x, y, a: m.box((x, y, 0.66), (0.62, 0.22, 0.10), glow, rot=(0, 0, a), bevel=0.02), start=5.0)
        _around(m, 12, 6.0, lambda k, x, y, a: m.box((x, y, 0.40), (0.34, 1.42, 0.62), dark, rot=(0, 0, a), bevel=0.06))
        _around(m, 12, 6.02, lambda k, x, y, a: m.box((x, y, 0.735), (0.15, 0.90, 0.06), orange, rot=(0, 0, a), bevel=0.02))
        _around(m, 24, 6.52, lambda k, x, y, a: m.box((x, y, 0.12), (0.46, 0.16, 0.34), steel, rot=(0, 0, a), bevel=0.03), start=7.5)

        # Four fuel tanks outside, striped as a warning, with hoses to the hoop.
        def tank(k, x, y, a):
            r = math.radians(-a)
            out = (math.sin(r), math.cos(r))
            along = (math.cos(r), -math.sin(r))

            def at(o, t, z):
                return (out[0] * o + along[0] * t, out[1] * o + along[1] * t, z)
            m.box(at(6.72, 0, 0.05), (2.7, 0.55, 0.5), dark, rot=(0, 0, a), bevel=0.05)
            m.lathe([(-1.25, 0.0), (-1.22, 0.26), (-1.05, 0.44), (1.05, 0.44), (1.22, 0.26), (1.25, 0.0)], orange, axis="X",
                    at=at(6.98, 0, 0.34), rot=(0, 0, a), n=36)
            for t in (-0.70, 0.0, 0.70):
                m.lathe([(-0.10, 0.45), (-0.10, 0.475), (0.10, 0.475), (0.10, 0.45)], black, axis="X", at=at(6.98, t, 0.34),
                        rot=(0, 0, a), n=36)
            for t in (-1.5, 1.5):
                m.pipe([at(6.98, t * 0.80, 0.34), at(6.98, t * 1.12, 0.52), at(6.55, t * 1.22, 0.62), at(6.2, t * 1.15, 0.50)], 0.10, steel)
        _around(m, 4, 0, tank, start=45)
        # Approach lights on short masts.
        _around(m, 4, 6.85, lambda k, x, y, a: (
            m.lathe([(0.0, 0.20), (0.35, 0.16), (0.45, 0.10), (0.45, 0.0)], yellow, axis="Z", at=(x, y, 0.10), n=20),
            m.ball((x, y, 0.62), 0.14, beacon)))
        return m

    # The collar: a slim toothed ring just inside the hoop, and four arms that reach for the ship.
    m.lathe([(-0.10, 4.98), (0.16, 4.92), (0.28, 5.02), (0.28, 5.24), (0.16, 5.34), (-0.10, 5.30), (-0.10, 4.98)], steel, axis="Z",
            n=144)
    _around(m, 48, 5.33, lambda k, x, y, a: m.box((x, y, 0.08), (0.20, 0.16, 0.24), dark, rot=(0, 0, a), bevel=0.02))
    _around(m, 24, 5.13, lambda k, x, y, a: m.box((x, y, 0.29), (0.28, 0.14, 0.03), yellow if k % 2 else black, rot=(0, 0, a), bevel=0.0))

    def arm(k, x, y, a):
        r = math.radians(-a)
        ux, uy = math.sin(r), math.cos(r)

        def at(d, z):
            return (ux * d, uy * d, z)
        m.box(at(4.86, 0.26), (0.95, 0.60, 0.44), orange, rot=(0, 0, a), bevel=0.06)
        m.box(at(4.86, 0.50), (0.40, 0.34, 0.12), dark, rot=(0, 0, a), bevel=0.02)
        m.box(at(4.36, 0.26), (0.30, 0.62, 0.24), white, rot=(0, 0, a), bevel=0.04)
        m.lathe([(0.0, 0.0), (0.0, 0.11), (0.18, 0.16), (0.42, 0.20), (0.46, 0.14), (0.46, 0.0)], steel,
                at=at(3.62, 0.26), rot=(0, 0, a), n=24)
        m.ball(at(3.60, 0.26), 0.095, glow)
    _around(m, 4, 0, arm, start=0)
    return m
