"""Dov's ships: the van his drivers throw our supplies out of, and the hauler that brings the big order
and tows a fuel ring. Bottle green and cream, with a green lamp: ours to look after, not to shoot at."""

import math

from kit import Model, glass, light_mat, metal, plating


def parts():
    return dict(
        green=plating("green", (26, 92, 58), panel=0.6, metallic=0.35, grime=1.2),
        cream=plating("cream", (208, 192, 156), panel=0.7, metallic=0.2, grime=1.3),
        dark=plating("dark", (46, 48, 56), panel=0.4, roughness=0.5),
        steel=metal("steel", (126, 128, 134)),
        black=metal("black", (26, 26, 32), roughness=0.5),
        glass=glass("glass", (24, 60, 74), glow=0.5),
        lamp=light_mat("lamp", (60, 255, 130), 2.6),
        amber=light_mat("amber", (255, 120, 10), 2.0),
        jet=light_mat("jet", (90, 190, 255), 6.0),
    )


def engine(m, p, x, y, z, r):
    m.lathe([(y + 0.5, r * 0.9), (y + 0.1, r * 1.1), (y - 0.2, r), (y - 0.24, r * 0.8), (y - 0.05, r * 0.6), (y - 0.04, 0.0)], p["black"],
            at=(x, 0, z), n=28)
    m.lathe([(y - 0.08, r * 0.64), (y - 0.09, 0.0)], p["jet"], at=(x, 0, z), n=24)


def van(m, p):
    """A cream box behind a green cab, with stubby fins and its hatch open on one side."""
    m.box((0, -0.55, 0.12), (1.75, 2.9, 0.95), p["cream"], bevel=0.12)
    for y in (0.55, -0.85, -1.70):
        m.box((0, y, 0.14), (1.86, 0.16, 1.02), p["green"], bevel=0.04)
    m.loft([(2.35, 0, -0.10, 0.42, 0.20, 0.16, 2.6), (1.95, 0, 0.0, 0.72, 0.36, 0.26, 3.0), (1.20, 0, 0.06, 0.84, 0.50, 0.34, 3.4),
            (0.80, 0, 0.06, 0.84, 0.50, 0.34, 3.4)], p["green"])
    m.box((0, 1.62, 0.44), (1.05, 0.42, 0.16), p["glass"], rot=(-24, 0, 0), bevel=0.05)
    m.box((0, 1.05, 0.62), (0.70, 0.16, 0.12), p["amber"], bevel=0.02)  # the lamps on the cab
    m.text("DOV", (0, -0.15, 0.62), 0.82, p["green"], rot=(0, 0, 90))
    for s in (-1, 1):
        m.plate([(s * 0.85, -0.55), (s * 1.75, -1.30), (s * 1.75, -1.95), (s * 0.85, -1.75)], p["green"], thick=0.16, bevel=0.04)
        m.box((s * 1.72, -1.60, 0.05), (0.16, 0.80, 0.28), p["dark"], bevel=0.04)
        m.ball((s * 1.72, -1.16, 0.08), (0.09, 0.12, 0.09), p["lamp"])
        engine(m, p, s * 0.50, -2.05, 0.05, 0.34)
        m.box((s * 0.52, 2.22, -0.02), (0.20, 0.10, 0.12), p["amber"], bevel=0.02)


def hauler(m, p):
    """A long spine with a cab at the front, six crates of the big order down its sides and four engines."""
    m.box((0, -0.8, 0.0), (1.5, 11.2, 0.9), p["dark"], bevel=0.10)
    m.greeble((-0.6, -5.6, 0.6, 3.6), 0.45, 22, [p["steel"], p["dark"], p["black"]], seed=12, size=(0.16, 0.5), height=(0.06, 0.20))
    m.loft([(7.4, 0, 0.0, 0.9, 0.42, 0.34, 2.8), (6.6, 0, 0.1, 1.55, 0.75, 0.52, 3.2), (4.9, 0, 0.15, 1.75, 0.95, 0.62, 3.6),
            (4.2, 0, 0.12, 1.45, 0.80, 0.55, 3.6)], p["green"])
    m.box((0, 6.25, 0.82), (2.1, 0.60, 0.26), p["glass"], rot=(-20, 0, 0), bevel=0.06)
    for x in (-0.75, -0.25, 0.25, 0.75):
        m.box((x, 5.35, 1.12), (0.30, 0.18, 0.16), p["amber"], bevel=0.02)
    m.box((0, 4.65, 1.05), (2.3, 0.22, 0.16), p["cream"], bevel=0.03)

    def side(s):
        for k, y in enumerate((2.55, -0.35, -3.25)):
            crate = p["cream"] if (k + (s > 0)) % 2 else p["green"]
            band = p["green"] if crate is p["cream"] else p["cream"]
            m.box((s * 2.05, y, 0.22), (2.3, 2.55, 1.5), crate, bevel=0.12)
            for d in (-0.72, 0.72):
                m.box((s * 2.05, y + d, 0.24), (2.40, 0.22, 1.58), band, bevel=0.03)
            m.box((s * 1.05, y, 0.65), (0.5, 0.6, 0.20), p["steel"], bevel=0.04)
            m.ball((s * 3.16, y + 1.12, 0.66), (0.13, 0.13, 0.13), p["lamp"])
        m.box((s * 1.15, 6.95, 0.10), (0.36, 0.16, 0.22), p["amber"], bevel=0.02)
        m.plate([(s * 0.7, -4.9), (s * 3.0, -5.3), (s * 3.0, -6.5), (s * 0.7, -6.7)], p["green"], thick=0.30, bevel=0.06)
        engine(m, p, s * 0.72, -7.0, 0.05, 0.60)
        engine(m, p, s * 2.35, -6.9, 0.0, 0.52)
    m.both(side)
    m.box((0, -6.4, 0.10), (2.8, 1.3, 1.1), p["dark"], bevel=0.12)
    m.text("DOV", (0, -0.5, 0.62), 1.15, p["cream"], rot=(0, 0, 90))
    m.lathe([(-0.12, 0.0), (-0.12, 0.42), (0.12, 0.42), (0.12, 0.0)], p["steel"], axis="Z", at=(0, -6.6, 0.75), n=28)  # the tow hook


def build(kind):
    m = Model(kind)
    dict(van=van, hauler=hauler)[kind](m, parts())
    return m
