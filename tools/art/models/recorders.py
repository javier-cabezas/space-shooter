"""The scow that Kane throws scrap from the war out of, and what is in it: the flight recorders of nine squadrons,
for the game to give each squadron's colour, one of his own, and the mines that he has hidden among them."""

import math
import random

from kit import Model, glass, light_mat, metal, plating


def recorder(what):
    """A casing built to outlast the ship around it: pale, so that the game can tint it, scorched, and with a lamp still lit."""
    m = Model("recorder_" + what)
    pale = plating("pale", (232, 228, 218), panel=0.9, metallic=0.15, roughness=0.42, wear=0.9, grime=1.2)
    dark = plating("dark", (62, 60, 66), panel=0.6, metallic=0.5, roughness=0.5, wear=0.7)
    steel = metal("steel", (150, 150, 158))
    lamp = light_mat("lamp", (255, 250, 235), 9.0)
    if what == "box":  # a fighter's
        m.box((0, 0, 0), (1.7, 1.25, 0.95), pale, bevel=0.14)
        for s in (-1, 1):
            m.box((s * 0.86, 0, 0), (0.26, 1.40, 1.10), dark, bevel=0.08)
            m.pipe([(s * 0.5, -0.66, 0.3), (s * 0.5, -0.92, 0.3), (s * 0.5, -0.92, -0.3), (s * 0.5, -0.66, -0.3)], 0.07, steel)
        for z in (-1, 1):
            m.box((0, 0.1, z * 0.49), (1.0, 0.24, 0.06), dark, bevel=0.02)
            m.ball((0.42, -0.34, z * 0.48), 0.13, lamp)
    elif what == "drum":  # a bomber's
        m.lathe([(-0.98, 0.0), (-0.98, 0.60), (-0.88, 0.68), (0.88, 0.68), (0.98, 0.60), (0.98, 0.0)], pale, axis="X", n=36)
        for x in (-0.62, 0.62):
            m.lathe([(x - 0.13, 0.66), (x - 0.13, 0.78), (x + 0.13, 0.78), (x + 0.13, 0.66), (x - 0.13, 0.66)], dark, axis="X", n=36)
        for s in (-1, 1):
            m.ball((s * 1.0, 0, 0), 0.17, lamp)
            m.ball((0, 0, s * 0.68), 0.13, lamp)
    elif what == "ball":  # a scout's
        m.ball((0, 0, 0), 0.86, pale)
        m.lathe([(-0.14, 0.84), (-0.14, 0.95), (0.14, 0.95), (0.14, 0.84), (-0.14, 0.84)], dark, axis="Z", n=40)
        for s in (-1, 1):
            m.lathe([(s * 0.78, 0.0), (s * 0.78, 0.34), (s * 0.98, 0.26), (s * 0.98, 0.0)] if s > 0 else
                    [(-0.98, 0.0), (-0.98, 0.26), (-0.78, 0.34), (-0.78, 0.0)], dark, axis="Z", n=28)
            m.ball((0, 0, s * 1.0), 0.14, lamp)
    else:  # Kane's: he had it gilded, and the tape is gone from behind the open hatch
        black = plating("black", (40, 34, 40), panel=0.8, metallic=0.5, roughness=0.35, wear=0.5)
        gold = plating("gold", (236, 172, 66), panel=9.0, metallic=0.8, roughness=0.26, wear=0.4)
        hole = metal("hole", (8, 8, 10), roughness=0.9)
        m.box((0, 0, 0), (2.1, 1.35, 1.05), black, bevel=0.14)
        for s in (-1, 1):
            m.box((s * 1.06, 0, 0), (0.24, 1.50, 1.20), gold, bevel=0.07)
            m.box((0, s * 0.62, 0), (1.9, 0.18, 1.12), gold, bevel=0.05)
            m.ball((0.70, -0.30, s * 0.54), 0.13, lamp)
            m.box((-0.15, 0.02, s * 0.50), (1.05, 0.62, 0.10), hole, bevel=0.03)
        m.box((-0.15, 0.40, 0.86), (1.05, 0.08, 0.66), gold, bevel=0.03, rot=(24, 0, 0))
    return m


def mine():
    """One of Kane's, in red and gold, with the fuse lit."""
    m = Model("scrap_mine")
    red = plating("red", (150, 24, 32), panel=0.9, metallic=0.4, roughness=0.4, wear=0.6)
    gold = plating("gold", (240, 176, 66), panel=9.0, metallic=0.85, roughness=0.24, wear=0.2)
    hot = light_mat("hot", (255, 90, 40), 12.0)
    m.ball((0, 0, 0), 0.92, red)
    m.lathe([(-0.16, 0.90), (-0.16, 1.02), (0.16, 1.02), (0.16, 0.90), (-0.16, 0.90)], gold, axis="Y", n=44)
    for k in range(8):
        a = math.tau * (k + 0.5) / 8
        x, y = math.cos(a), math.sin(a)
        m.pipe([(x * 0.86, y * 0.86, 0), (x * 1.30, y * 1.30, 0)], 0.13, gold)
        m.ball((x * 1.34, y * 1.34, 0), 0.16, gold)
    m.lathe([(0.80, 0.0), (0.80, 0.42), (0.98, 0.34), (0.98, 0.0)], gold, axis="Z", n=32)
    m.ball((0, 0, 1.0), 0.24, hot)
    return m


def chain_mine():
    """One of the row that Kane hangs across the way home: plated all over but for the seams, with a ring at each side."""
    m = Model("chain_mine")
    dark = plating("dark", (58, 52, 60), panel=0.6, metallic=0.5, roughness=0.4, wear=0.8)
    red = plating("red", (168, 28, 36), panel=0.9, metallic=0.4, roughness=0.4, wear=0.6)
    gold = plating("gold", (240, 176, 66), panel=9.0, metallic=0.85, roughness=0.24, wear=0.2)
    hot = light_mat("hot", (255, 90, 40), 10.0)
    m.ball((0, 0, 0), 0.80, hot)
    for ring, z, n, r in ((0, 0.92, 1, 0.0), (1, 0.62, 6, 0.66), (2, 0.05, 8, 0.96)):
        for k in range(n):
            a = 360.0 * (k + 0.5 * (ring % 2)) / n
            x, y = r * math.cos(math.radians(a)), r * math.sin(math.radians(a))
            tilt = (0, 0, 0) if n == 1 else (0, 48 if ring == 1 else 84, a)
            m.box((x, y, z), (0.62, 0.62, 0.16), red if ring == 1 else dark, rot=tilt, bevel=0.05)
            m.ball((x * 1.10, y * 1.10, z + 0.10), 0.09, gold)
    for s in (-1, 1):
        m.lathe([(-0.07, 0.17), (-0.07, 0.30), (0.07, 0.30), (0.07, 0.17), (-0.07, 0.17)], gold, axis="Z", at=(s * 1.22, 0, 0.1), n=24)
    return m


def scow():
    """Kane's scrap barge: an open hopper full of what was left of other people's ships, with a flap at the front."""
    m = Model("scow")
    crimson = plating("crimson", (128, 22, 32), panel=1.2, metallic=0.4, wear=0.9, grime=1.3)
    gold = plating("gold", (236, 172, 66), panel=9.0, metallic=0.8, roughness=0.28, wear=0.4, grime=0.7)
    dark = plating("dark", (44, 40, 48), panel=0.7, roughness=0.5, grime=1.2)
    steel = metal("steel", (116, 116, 124))
    black = metal("black", (22, 20, 26), roughness=0.6)
    jet = light_mat("jet", (255, 130, 40), 9.0)
    lamp = light_mat("lamp", (255, 220, 140), 6.0)
    window = glass("window", (70, 100, 130), glow=0.7)
    # The hull: two long sides, a deep back, and a low lip at the front (down the screen is +Y).
    m.box((0, 0, -0.45), (11.0, 4.6, 0.7), dark, bevel=0.18)
    for s in (-1, 1):
        m.box((s * 5.15, 0, 0.25), (1.15, 5.0, 1.9), crimson, bevel=0.20)
        m.box((s * 5.15, 0, 1.26), (0.62, 4.7, 0.16), gold, bevel=0.06)
        m.box((s * 5.78, 0.2, 0.2), (0.22, 3.4, 0.9), gold, bevel=0.05)
        for y in (-1.6, 0.0, 1.6):
            m.ball((s * 5.15, y, 1.38), (0.17, 0.17, 0.12), lamp)
        # Engines at the back corners.
        m.lathe([(-1.9, 0.66), (-2.5, 0.84), (-3.3, 0.80), (-3.4, 0.62), (-3.1, 0.50), (-3.08, 0.0)], black, at=(s * 3.4, 0, 0.0), n=32)
        m.lathe([(-3.12, 0.50), (-3.14, 0.0)], jet, at=(s * 3.4, 0, 0.0), n=28)
        m.pipe([(s * 4.5, -2.1, 0.9), (s * 3.4, -2.5, 0.8), (s * 2.2, -2.2, 0.9)], 0.14, steel)
    m.box((0, -2.25, 0.35), (10.0, 0.9, 2.0), crimson, bevel=0.18)
    m.box((0, -2.25, 1.40), (9.4, 0.42, 0.16), gold, bevel=0.05)
    # The wheelhouse, small, off to one side.
    m.box((3.0, -2.5, 1.65), (1.7, 1.2, 0.9), crimson, bevel=0.14)
    m.box((3.0, -1.86, 1.75), (1.3, 0.12, 0.45), window, bevel=0.03)
    # The flap at the front, let down.
    m.box((0, 2.35, -0.10), (8.8, 0.55, 0.35), gold, bevel=0.08, rot=(-18, 0, 0))
    m.box((0, 2.72, -0.25), (8.2, 0.55, 0.16), steel, bevel=0.04, rot=(-24, 0, 0))
    m.text("KANE", (-1.2, -2.25, 1.52), 0.86, crimson, rot=(0, 0, 180))
    # And what is in it: bent plates and struts, with recorders among them, their lamps still lit.
    rng = random.Random(9)
    hulls = [plating("hull%d" % k, c, panel=0.7, metallic=0.4, wear=1.0, grime=1.4)
             for k, c in enumerate([(112, 110, 116), (86, 92, 104), (124, 108, 92), (78, 76, 82)])]
    casing = plating("casing", (224, 120, 44), panel=0.8, metallic=0.15, wear=0.9, grime=1.2)
    lit = light_mat("lit", (255, 246, 225), 7.0)

    def spot():
        x, y = rng.uniform(-4.2, 4.2), rng.uniform(-1.4, 1.7)
        return x, y, 0.05 + 0.95 * (1.0 - abs(x) / 5.0) * rng.uniform(0.5, 1.0)

    for k in range(44):
        tilt = tuple(rng.uniform(-32, 32) for _ in range(2)) + (rng.uniform(0, 180),)
        m.box(spot(), (rng.uniform(0.7, 1.7), rng.uniform(0.35, 0.9), 0.12), hulls[k % 4], bevel=0.03, rot=tilt)
    for k in range(9):
        x, y, z = spot()
        a, r = rng.uniform(0, math.tau), rng.uniform(0.6, 1.1)
        m.pipe([(x - r * math.cos(a), y - 0.6 * r * math.sin(a), z), (x + r * math.cos(a), y + 0.6 * r * math.sin(a), z + 0.3)], 0.08, steel)
    for k in range(10):
        x, y = -3.8 + 0.85 * k, rng.uniform(-1.0, 1.3)
        z = 0.55 + 0.75 * (1.0 - abs(x) / 5.0)
        turn = rng.uniform(-50, 50)
        m.box((x, y, z), (0.78, 0.52, 0.46), casing, bevel=0.08, rot=(0, 0, turn))
        m.ball((x, y, z + 0.27), 0.10, lit)
    return m


def build(kind, **kw):
    return dict(recorder=recorder, mine=mine, chain_mine=chain_mine, scow=scow)[kind](**kw)
