"""What drifts about in flight besides ships, for the Godot version, which shows it in 3D: a crate of loot, one of Dov's
parcels, one of Kane's gifts, and the trader's dock. The lamps of the crate and the dock are white, for the game to colour."""

import math

from kit import Model, glass, light_mat, metal, plating


def crate():
    """A steel case with its corners guarded, and a lamp in each side that shows what the part in it is worth."""
    m = Model("crate")
    steel = plating("steel", (104, 110, 126), panel=0.7, metallic=0.55, roughness=0.36, wear=0.9)
    dark = plating("dark", (40, 42, 52), panel=0.5, metallic=0.5, roughness=0.5, wear=0.6)
    lamp = light_mat("lamp", (255, 255, 255), 9.0)
    m.box((0, 0, 0), (1.9, 1.9, 1.7), dark, bevel=0.12)
    for x in (-1, 1):
        for y in (-1, 1):
            for z in (-1, 1):
                m.box((x * 0.80, y * 0.80, z * 0.72), (0.56, 0.56, 0.50), steel, bevel=0.10)
    for turn in range(4):
        a = math.radians(90 * turn)
        x, y = math.cos(a), math.sin(a)
        m.box((x * 0.94, y * 0.94, 0), (0.10, 0.96, 0.34), lamp, bevel=0.03, rot=(0, 0, 90 * turn))
    for z in (-1, 1):
        m.lathe([(z * 0.84, 0.34), (z * 0.94, 0.34), (z * 0.94, 0.56), (z * 0.84, 0.56), (z * 0.84, 0.34)], lamp, axis="Z", n=36)
        m.lathe([(z * 0.84, 0.0), (z * 0.84, 0.28), (z * 0.98, 0.22), (z * 0.98, 0.0)] if z > 0 else
                [(z * 0.98, 0.0), (z * 0.98, 0.22), (z * 0.84, 0.28), (z * 0.84, 0.0)], steel, axis="Z", n=28)
        for s in (-1, 1):
            m.box((s * 0.80, 0, z * 0.86), (0.20, 0.9, 0.10), steel, bevel=0.03)
    return m


def parcel():
    """A round tin of Dov's in brown paper, strapped twice over, with a buckle."""
    m = Model("parcel")
    paper = plating("paper", (206, 150, 72), panel=9.0, metallic=0.1, roughness=0.6, wear=0.5, grime=1.1)
    strap = plating("strap", (62, 40, 22), panel=9.0, metallic=0.1, roughness=0.55, wear=0.6)
    gold = plating("gold", (244, 190, 84), panel=9.0, metallic=0.85, roughness=0.24, wear=0.3)
    lamp = light_mat("lamp", (255, 190, 90), 5.0)
    m.lathe([(-0.52, 0.0), (-0.52, 0.86), (-0.42, 1.0), (0.42, 1.0), (0.52, 0.86), (0.52, 0.0)], paper, axis="Z", n=44)
    for rot in (0, 90):
        m.box((0, 0, 0), (0.34, 2.10, 1.14), strap, bevel=0.05, rot=(0, 0, rot))
    for z in (-1, 1):
        m.box((0, 0, z * 0.60), (0.62, 0.62, 0.12), gold, bevel=0.05)
        m.box((0, 0, z * 0.66), (0.24, 0.24, 0.10), lamp, bevel=0.03)
    return m


def gift():
    """One of Kane's: red paper, a gold ribbon, and what is ticking inside marked on two of its sides."""
    m = Model("gift")
    red = plating("red", (206, 30, 36), panel=9.0, metallic=0.15, roughness=0.32, wear=0.2, grime=0.4)
    gold = plating("gold", (248, 196, 92), panel=9.0, metallic=0.75, roughness=0.24, wear=0.1)
    white = light_mat("white", (255, 246, 240), 2.5)
    m.box((0, 0, -0.10), (1.60, 1.60, 1.10), red, bevel=0.07)
    m.box((0, 0, 0.50), (1.82, 1.82, 0.34), red, bevel=0.07)
    for rot in (0, 90):
        m.box((0, 0, -0.08), (0.28, 1.66, 1.14), gold, bevel=0.03, rot=(0, 0, rot))
        m.box((0, 0, 0.51), (0.28, 1.88, 0.38), gold, bevel=0.03, rot=(0, 0, rot))
    for turn in range(4):  # the bow
        a = math.radians(45 + 90 * turn)
        loop = [(0, 0, 0.70), (0.42 * math.cos(a - 0.5), 0.42 * math.sin(a - 0.5), 1.00), (0.78 * math.cos(a), 0.78 * math.sin(a), 0.98),
                (0.42 * math.cos(a + 0.5), 0.42 * math.sin(a + 0.5), 0.84), (0, 0, 0.72)]
        m.pipe(loop, 0.11, gold)
    m.ball((0, 0, 0.78), 0.19, gold)
    for s in (-1, 1):
        for x in (-0.48, 0.48):
            for tilt in (-45, 45):
                m.box((x, s * 0.81, -0.14), (0.52, 0.05, 0.13), white, bevel=0.015, rot=(0, tilt, 0))
    return m


def dock():
    """The trader's landing beacon: an eight-sided collar with a field across it to fly into, and a mast on four sides."""
    m = Model("dock")
    steel = plating("steel", (110, 114, 128), panel=0.8, metallic=0.55, roughness=0.36, wear=0.8)
    dark = plating("dark", (46, 48, 58), panel=0.6, metallic=0.5, roughness=0.5, wear=0.6)
    field = glass("field", (10, 30, 34), glow=0.15)
    lamp = light_mat("lamp", (255, 255, 255), 6.0)
    faint = light_mat("faint", (255, 255, 255), 2.2)
    warm = plating("warm", (240, 170, 52), panel=9.0, metallic=0.4, roughness=0.4, wear=0.5)

    m.lathe([(-0.30, 2.06), (-0.30, 2.62), (-0.12, 2.74), (0.34, 2.68), (0.46, 2.50), (0.30, 2.06), (-0.30, 2.06)], steel, axis="Z", n=8, rot=(0, 0, 22.5))
    m.lathe([(-0.26, 0.0), (-0.26, 2.10), (-0.14, 2.10), (-0.14, 0.0)], field, axis="Z", n=8, rot=(0, 0, 22.5))
    m.lathe([(-0.14, 1.96), (-0.06, 1.96), (-0.06, 2.06), (-0.14, 2.06), (-0.14, 1.96)], lamp, axis="Z", n=8, rot=(0, 0, 22.5))
    for r, wide, mat in ((0.24, 0.07, lamp), (0.52, 0.05, lamp), (1.18, 0.05, faint)):
        m.lathe([(-0.14, r), (-0.09, r), (-0.09, r + wide), (-0.14, r + wide), (-0.14, r)], mat, axis="Z", n=48)
    for k in range(4):  # brackets round the middle, chevrons on the way in
        a = math.radians(45 + 90 * k)
        x, y = 0.86 * math.cos(a), 0.86 * math.sin(a)
        m.box((x - 0.14 * math.copysign(1, x), y, -0.10), (0.34, 0.07, 0.06), lamp, bevel=0.01)
        m.box((x, y - 0.14 * math.copysign(1, y), -0.10), (0.07, 0.34, 0.06), lamp, bevel=0.01)
    for s in (-1, 1):
        for t in (-1, 1):
            m.box((t * 0.17, s * 1.52, -0.09), (0.42, 0.10, 0.07), warm, bevel=0.01, rot=(0, 0, t * s * 32))
    for k in range(4):
        a = 45 + 90 * k
        x, y = 2.50 * math.cos(math.radians(a)), 2.50 * math.sin(math.radians(a))
        m.box((x, y, 0.36), (0.42, 0.84, 0.34), dark, bevel=0.07, rot=(0, 0, a))
        m.box((x, y, 0.54), (0.16, 0.52, 0.08), lamp, bevel=0.03, rot=(0, 0, a))
        b = math.radians(90 * k)
        x, y = math.cos(b), math.sin(b)
        m.box((x * 2.95, y * 2.95, 0.10), (0.90, 0.34, 0.26), dark, bevel=0.05, rot=(0, 0, 90 * k), taper=0.7)
        m.box((x * 3.42, y * 3.42, 0.16), (0.30, 0.44, 0.34), steel, bevel=0.06, rot=(0, 0, 90 * k))
        m.ball((x * 3.62, y * 3.62, 0.24), 0.20, warm)
    return m


def build(kind):
    return dict(crate=crate, parcel=parcel, gift=gift, dock=dock)[kind]()
