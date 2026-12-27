"""The homing missile of the player's pods: a white dart with a red nose, black fins and a burning tail."""

from kit import Model, light_mat, metal, plating


def build():
    m = Model("missile")
    white = plating("white", (196, 198, 204), panel=0.9, metallic=0.3, wear=0.5, grime=0.5)
    red = plating("red", (190, 34, 22), panel=2.0, metallic=0.3, wear=0.5, grime=0.4)
    black = metal("black", (38, 38, 46), roughness=0.45)
    jet = light_mat("jet", (255, 150, 60), 3.0)
    m.lathe([(-0.80, 0.0), (-0.80, 0.17), (0.42, 0.20), (0.44, 0.20)], white, n=28)
    m.lathe([(0.44, 0.205), (0.62, 0.19), (0.84, 0.12), (0.98, 0.0)], red, n=28)
    m.lathe([(0.30, 0.215), (0.36, 0.215)], red, n=28)
    m.lathe([(-0.78, 0.19), (-0.62, 0.20)], black, n=28)
    m.lathe([(-0.82, 0.13), (-0.84, 0.0)], jet, n=20)
    # Four fins in a cross, and a pair of small ones near the nose.
    for s in (-1.0, 1.0):
        m.plate([(s * 0.15, -0.30), (s * 0.52, -0.72), (s * 0.52, -0.92), (s * 0.15, -0.80)], black, thick=0.06, bevel=0.01)
        m.plate([(s * 0.17, 0.30), (s * 0.34, 0.12), (s * 0.34, 0.04), (s * 0.17, 0.08)], black, thick=0.05, bevel=0.01)
        m.box((0, -0.68, s * 0.32), (0.06, 0.34, 0.34), black, bevel=0.01, taper=0.8, rot=(0, 90 - 90 * s, 0))
    return m
