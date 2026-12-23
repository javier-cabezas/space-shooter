"""The Victory, Viktor Kane's flagship: crimson and gold, a reactor like a great eye behind a gold
iris, his name on the deck and searchlights to be admired by. Its two wing cannons come off."""

import math

from kit import Model, glass, light_mat, metal, on_side, plating


def build(port="whole", starboard="whole", cannons=True):
    red = plating("red", (134, 26, 34), panel=1.05, metallic=0.45, roughness=0.34)
    wine = plating("wine", (70, 18, 28), panel=0.7, metallic=0.5, roughness=0.42)
    dark = plating("dark", (40, 40, 48), panel=0.55, roughness=0.5)
    gold = plating("gold", (236, 172, 66), panel=9.0, metallic=0.80, roughness=0.26, wear=0.3, grime=0.55, variation=0.08)
    steel = metal("steel", (112, 112, 122))
    black = metal("black", (30, 30, 36), roughness=0.5)
    eye = light_mat("eye", (255, 8, 4), 2.2)
    core = light_mat("core", (255, 90, 40), 5.0)
    lamp = light_mat("lamp", (255, 236, 190), 14.0)
    window = light_mat("window", (255, 190, 96), 5.0)
    jet = light_mat("jet", (255, 120, 60), 14.0)
    lens = glass("lens", (150, 4, 8), glow=1.2)

    m = Model("victory")

    # The keel: a long armoured body, broad in the beam, with a ram for a prow.
    m.loft([
        (6.35, 0, -0.20, 0.12, 0.10, 0.18, 2.4),
        (5.60, 0, -0.15, 0.85, 0.32, 0.40, 2.6),
        (4.20, 0, -0.10, 1.75, 0.62, 0.60, 3.0),
        (2.40, 0, 0.00, 2.95, 0.95, 0.80, 3.2),
        (0.40, 0, 0.05, 3.85, 1.15, 0.95, 3.4),
        (-2.40, 0, 0.05, 3.95, 1.10, 0.95, 3.6),
        (-4.60, 0, 0.05, 3.10, 0.90, 0.85, 3.8),
        (-5.90, 0, 0.00, 2.30, 0.65, 0.70, 4.0),
    ], red, n=64)
    # Stepped armour over it, each tier edged in gold.
    m.plate([(0.0, 6.0), (0.55, 5.3), (1.35, 3.7), (0.95, 2.95), (-0.95, 2.95), (-1.35, 3.7), (-0.55, 5.3)],
            wine, z=0.52, thick=0.34, bevel=0.06, lift=lambda x, y: 0.11 * (4.4 - y))
    m.pipe([(-1.40, 3.62, 0.74), (-0.58, 5.30, 0.58), (0, 6.12, 0.46), (0.58, 5.30, 0.58), (1.40, 3.62, 0.74)], 0.085, gold)
    m.lathe([(1.00, 3.10), (1.22, 3.10), (1.34, 2.98), (1.34, 0.0)], wine, axis="Z", at=(0, -0.45, 0), n=72)
    m.lathe([(1.10, 3.14), (1.16, 3.24), (1.26, 3.24), (1.32, 3.14)], gold, axis="Z", at=(0, -0.45, 0), n=72)
    m.lathe([(1.30, 2.42), (1.62, 2.36), (1.74, 2.22), (1.74, 0.0)], red, axis="Z", at=(0, -0.45, 0), n=72)

    # The eye: a glowing reactor in a deep well, held by a gold iris.
    at = (0, -0.45, 0)
    m.lathe([(1.60, 1.86), (2.02, 1.80), (2.14, 1.66), (2.10, 1.46), (1.70, 1.34)], gold, axis="Z", at=at, n=72)
    m.lathe([(2.02, 1.48), (1.62, 1.32), (1.60, 0.0)], black, axis="Z", at=at, n=72)
    m.ball((0, -0.45, 1.50), (1.12, 1.12, 0.62), lens)
    m.lathe([(2.11, 0.62), (2.145, 0.56), (2.15, 0.0)], eye, axis="Z", at=at, n=48)
    m.lathe([(2.16, 0.30), (2.19, 0.24), (2.20, 0.0)], core, axis="Z", at=at, n=48)
    m.lathe([(1.72, 1.27), (1.80, 1.22), (1.72, 1.16)], eye, axis="Z", at=at, n=72)
    for k in range(16):
        a = 360.0 / 16 * k
        r = math.radians(a)
        m.box((math.sin(r) * 2.02, -0.45 + math.cos(r) * 2.02, 1.84), (0.16, 0.44, 0.22), gold, rot=(0, 0, -a), bevel=0.02)
    for k in range(8):
        a = 45.0 * k + 22.5
        r = math.radians(a)
        m.plate([(-0.17, 0.92), (0.17, 0.92), (0.05, 1.40), (-0.05, 1.40)], gold, z=0.0, thick=0.10, bevel=0.015)
        blade = bpy_last()
        place(blade, (0, -0.45, 2.00), -a)
        m.box((math.sin(r) * 2.70, -0.45 + math.cos(r) * 2.70, 1.42), (0.34, 0.50, 0.16), dark, rot=(0, 0, -a), bevel=0.02)

    # His name, to be read by whoever is in front of him, on a plaque across the bows.
    m.box((0, 3.10, 1.12), (3.5, 0.92, 0.22), black, rot=(-7, 0, 0), bevel=0.05)
    m.text("VICTORY", (0, 3.10, 1.27), 0.80, gold, depth=0.10, rot=(7, 0, 180), spacing=1.06)
    m.both(lambda s: m.box((s * 1.84, 3.10, 1.16), (0.20, 1.04, 0.30), gold, rot=(-7, 0, 0), bevel=0.04))

    # The bridge, aft, all windows.
    m.box((0, -3.75, 1.40), (2.30, 1.10, 0.90), wine, taper=0.82, bevel=0.07)
    m.box((0, -3.75, 1.98), (1.60, 0.78, 0.46), red, taper=0.80, bevel=0.06)
    m.box((0, -3.75, 2.26), (1.10, 0.46, 0.12), gold, bevel=0.03)
    for z, w, y in ((1.42, 0.90, -3.165), (2.00, 0.64, -3.345)):
        m.row((-w, y, z), (w, y, z), 9, (0.11, 0.05, 0.13), window)
    m.both(lambda s: m.lathe([(0, 0.05), (1.15, 0.025), (1.15, 0.0)], steel, axis="Z", at=(s * 0.55, -3.95, 2.2)))

    def side(s, state):
        # The wing sweeps forwards and ends in a gold-edged blade.
        def th(x, y):
            return max(1.05 - 0.080 * abs(x), 0.24)

        def lift(x, y):
            return 0.06 - 0.018 * abs(x)

        wing = [(2.6, 1.9), (4.6, 1.35), (6.2, 1.75), (8.4, 2.45), (9.75, 1.85), (10.45, 0.2), (10.10, -2.6), (8.7, -4.35),
                (7.6, -3.15), (5.6, -3.55), (4.2, -4.6), (2.6, -4.9)]
        m.plate([(s * x, y) for x, y in wing], red, thick=th, lift=lift, bevel=0.08)
        inner = [(4.35, 0.75), (6.1, 1.05), (8.25, 1.75), (9.30, 1.25), (9.80, 0.05), (9.50, -2.3), (8.55, -3.35),
                 (7.55, -2.45), (5.5, -2.85), (4.35, -3.55)]
        m.plate([(s * x, y) for x, y in inner], wine, thick=lambda x, y: th(x, y) + 0.16, lift=lift, bevel=0.05)

        def deck(x, y):
            return lift(x, y) + th(x, y) * 0.5

        def rail(points, raise_by=0.03, radius=0.10):
            m.pipe([(s * x, y, deck(x, y) + raise_by) for x, y in points], radius, gold)
        rail([(4.0, 1.42), (6.2, 1.70), (8.4, 2.38), (9.66, 1.82), (10.36, 0.2), (10.02, -2.55), (8.7, -4.22)])
        # Feathers: gold blades over the trailing half of the wing.
        for k in range(5):
            x = 5.35 + 0.92 * k
            y = -1.55 - 0.10 * k
            m.plate([(s * (x - 0.30), y + 1.15), (s * (x + 0.30), y + 1.02), (s * (x + 0.42), y - 0.75), (s * (x + 0.10), y - 1.25),
                     (s * (x - 0.22), y - 0.80)], gold if k % 2 == 0 else red, z=0.0,
                    thick=lambda a, b: th(a, b) + 0.40, lift=lambda a, b: lift(a, b), bevel=0.035)
        m.greeble(on_side(s, 4.6, -0.10, 9.2, 0.85), lambda x, y: deck(x, y) + 0.07, 26, [dark, steel, wine], seed=5 if s > 0 else 6,
                  size=(0.14, 0.50), height=(0.06, 0.22), mirror=False)
        m.row((s * 4.55, -3.62, deck(4.6, -3.6) - 0.10), (s * 5.55, -3.24, deck(5.5, -3.2) - 0.10), 5, (0.12, 0.10, 0.10), window)
        # A searchlight on a gold drum.
        m.lathe([(0.0, 0.62), (0.30, 0.62), (0.36, 0.54), (0.36, 0.0)], gold, axis="Z", at=(s * 8.62, 0.62, deck(8.6, 0.6)), n=40)
        m.lathe([(0.0, 0.0), (0.0, 0.40), (0.55, 0.50), (0.60, 0.46), (0.50, 0.0)], black, at=(s * 8.62, 0.40, deck(8.6, 0.6) + 0.72),
                rot=(24, 0, 0), n=32)
        m.lathe([(0.52, 0.0), (0.52, 0.42), (0.56, 0.0)], lamp, at=(s * 8.62, 0.42, deck(8.6, 0.6) + 0.74), rot=(24, 0, 0), n=32)
        # Turrets between the eye and the wing.
        for (x, y) in ((3.45, 1.10), (3.55, -2.20)):
            m.lathe([(0, 0.46), (0.22, 0.46), (0.40, 0.34), (0.42, 0.0)], dark, axis="Z", at=(s * x, y, 1.02), n=28)
            for d in (-0.13, 0.13):
                m.lathe([(0, 0.06), (0.78, 0.055), (0.80, 0.075), (0.95, 0.075), (0.95, 0.0)], steel, at=(s * x + d, y + 0.2, 1.24))
        if cannons:
            cannon(m, s, state, dict(red=red, wine=wine, gold=gold, steel=steel, black=black, dark=dark, jet=jet, eye=eye))
        # Engines.
        for x in (0.75, 2.05):
            m.lathe([(-5.2, 0.62), (-6.0, 0.62), (-6.35, 0.55), (-6.45, 0.46), (-6.1, 0.36), (-6.05, 0.0)], black, at=(s * x, 0, 0.10))
            m.lathe([(-5.55, 0.64), (-5.62, 0.72), (-5.78, 0.72), (-5.85, 0.64)], gold, at=(s * x, 0, 0.10))
            m.lathe([(-6.12, 0.37), (-6.14, 0.0)], jet, at=(s * x, 0, 0.10))

    side(-1.0, port)
    side(1.0, starboard)
    m.greeble((0.35, -5.5, 2.4, -4.55), 0.62, 14, [dark, steel, wine], seed=9)
    m.greeble((2.75, -1.9, 3.7, 0.7), 0.90, 14, [dark, steel, wine], seed=12)
    return m


def cannon(m, s, state, mats):
    """The big gun under each wing; `state` is whole or wrecked."""
    x = s * 7.3
    z = 0.42
    m.lathe([(-1.2, 0.0), (-1.2, 0.52), (-1.0, 0.66), (1.2, 0.66), (1.5, 0.56), (1.5, 0.0)], mats["wine"], at=(x, 0.9, z), n=36)
    for y in (0.1, 0.9, 1.7):
        m.lathe([(y - 0.12, 0.66), (y - 0.08, 0.74), (y + 0.08, 0.74), (y + 0.12, 0.66)], mats["gold"], at=(x, 0.35, z), n=36)
    if state == "whole":
        m.lathe([(2.2, 0.40), (3.9, 0.34), (3.95, 0.46), (4.75, 0.46), (4.82, 0.38), (4.82, 0.27), (4.2, 0.24), (4.2, 0.0)],
                mats["steel"], at=(x, 0, z), n=36)
        m.lathe([(4.12, 0.47), (4.18, 0.52), (4.32, 0.52), (4.38, 0.47)], mats["gold"], at=(x, 0, z), n=36)
        m.lathe([(4.55, 0.262), (4.56, 0.0)], mats["jet"], at=(x, 0, z), n=36)
        for k in range(4):
            m.box((x, 2.55 + 0.36 * k, z + 0.36), (0.16, 0.18, 0.10), mats["eye"], bevel=0.01)
    else:
        # A torn stump: bent barrel, split shroud, glowing inside.
        m.lathe([(2.2, 0.40), (2.75, 0.38), (2.95, 0.30), (2.70, 0.22), (2.6, 0.0)], mats["black"], at=(x, 0, z), n=9)
        m.lathe([(2.68, 0.20), (2.69, 0.0)], mats["jet"], at=(x, 0, z), n=12)
        for k, (dx, a) in enumerate(((-0.34, 24), (0.30, -34), (0.05, 8))):
            m.box((x + dx, 2.95 + 0.1 * k, z + 0.10 * k), (0.12, 0.85 - 0.15 * k, 0.06), mats["black"], rot=(18 - 20 * k, 0, a), bevel=0.01)


def bpy_last():
    import bpy
    return bpy.context.collection.objects[-1]


def place(ob, at, turn):
    from mathutils import Matrix
    ob.matrix_world = Matrix.Translation(at) @ Matrix.Rotation(math.radians(turn), 4, "Z")
