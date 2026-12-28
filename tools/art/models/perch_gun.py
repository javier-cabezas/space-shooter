"""One of the guns on the Perch's roof, which Wren puts back together in Home Field: a turret in the
diner's own colours with two long barrels, its muzzles up the screen. The wrecked one is what the
raiders left of it."""

import math

from kit import Model, light_mat, metal, plating


def build(wrecked=False):
    teal = plating("teal", (34, 112, 116) if not wrecked else (38, 52, 54), panel=0.6, metallic=0.35, grime=1.2)
    cream = plating("cream", (206, 190, 154) if not wrecked else (84, 76, 64), panel=0.6, metallic=0.2, grime=1.2)
    dark = plating("dark", (50, 54, 64), panel=0.4, roughness=0.5)
    steel = metal("steel", (124, 126, 134) if not wrecked else (70, 68, 70))
    black = metal("black", (26, 26, 32), roughness=0.5)
    lamp = light_mat("lamp", (60, 255, 130), 2.6) if not wrecked else light_mat("ember", (255, 70, 10), 1.4)
    m = Model("perch_gun")
    m.lathe([(-0.40, 0.0), (-0.40, 1.42), (-0.12, 1.42), (0.0, 1.24), (0.0, 0.0)], dark, axis="Z", n=48)
    for k in range(8):
        a = math.radians(45.0 * k + 22.5)
        m.lathe([(0.0, 0.10), (0.08, 0.10), (0.10, 0.0)], steel, axis="Z", at=(math.sin(a) * 1.27, math.cos(a) * 1.27, -0.12), n=12)
    if wrecked:
        # The shell split open, one barrel gone and the other hanging.
        m.plate([(-0.95, -0.9), (0.1, -1.0), (0.3, -0.1), (-0.25, 0.7), (-0.9, 0.5)], teal, z=0.22, thick=0.42, bevel=0.05)
        m.box((0.55, 0.25, 0.10), (0.75, 0.9, 0.16), cream, rot=(18, -14, 32), bevel=0.03)
        m.lathe([(0.0, 0.0), (0.0, 0.17), (1.05, 0.15), (1.05, 0.10), (0.9, 0.0)], steel, at=(-0.35, 0.35, 0.30), rot=(-14, 0, 34), n=20)
        m.pipe([(0.2, -0.3, 0.3), (0.6, -0.5, 0.75), (0.95, -0.2, 0.35)], 0.05, black)
        m.pipe([(0.0, 0.2, 0.3), (0.3, 0.55, 0.7), (0.15, 0.9, 0.25)], 0.05, black)
        m.ball((0.12, -0.05, 0.30), (0.26, 0.22, 0.12), lamp)
        m.greeble((-0.6, -0.7, 0.6, 0.6), 0.10, 9, [steel, dark, black], seed=5, size=(0.12, 0.30), height=(0.08, 0.24), mirror=False)
        return m
    m.plate([(-0.80, -1.05), (0.80, -1.05), (1.02, -0.30), (0.78, 0.72), (-0.78, 0.72), (-1.02, -0.30)], teal, z=0.38, thick=0.66, bevel=0.10)
    m.plate([(-0.56, -0.86), (0.56, -0.86), (0.70, -0.28), (0.50, 0.40), (-0.50, 0.40), (-0.70, -0.28)], cream, z=0.78, thick=0.20, bevel=0.06)
    m.box((0, -0.22, 0.92), (0.26, 0.62, 0.12), lamp, bevel=0.02)
    for s in (-1, 1):
        m.lathe([(0.45, 0.0), (0.45, 0.27), (1.02, 0.25), (1.05, 0.15), (2.02, 0.13), (2.03, 0.21), (2.36, 0.21), (2.36, 0.12), (2.2, 0.0)], steel,
                at=(s * 0.40, 0, 0.42), n=24)
        m.lathe([(1.25, 0.15), (1.25, 0.19), (1.42, 0.19), (1.42, 0.15)], cream, at=(s * 0.40, 0, 0.42), n=24)
        m.box((s * 0.98, -0.42, 0.36), (0.26, 0.80, 0.46), dark, bevel=0.05)
    return m
