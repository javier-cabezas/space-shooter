"""The Dreadnought that ends every fifth wave: an iron war machine nobody flies, round as a shield,
with a red eye in a deep socket, jaws below it and the same two wing cannons as the Victory."""

import math

from kit import Model, glass, light_mat, metal, plating
from victory import cannon


def build(port="whole", starboard="whole"):
    iron = plating("iron", (76, 58, 74), panel=0.95, metallic=0.6, roughness=0.42, wear=1.15)
    rust = plating("rust", (112, 40, 34), panel=0.8, metallic=0.45, roughness=0.45, wear=1.2)
    dark = plating("dark", (42, 42, 50), panel=0.55, roughness=0.5)
    brass = plating("brass", (138, 104, 60), panel=2.0, metallic=0.75, roughness=0.36, wear=0.8)
    steel = metal("steel", (112, 112, 122))
    black = metal("black", (28, 28, 34), roughness=0.5)
    eye = light_mat("eye", (255, 5, 3), 2.0)
    core = light_mat("core", (255, 80, 30), 4.0)
    port_light = light_mat("port_light", (10, 220, 190), 1.6)
    ember = light_mat("ember", (255, 70, 4), 1.4)
    jet = light_mat("jet", (255, 120, 60), 14.0)
    lens = glass("lens", (150, 4, 8), glow=1.0)

    m = Model("dreadnought")
    at = (0, 0.05, 0)
    # The shield of a hull, in three tiers like a wound spring.
    m.lathe([(-1.10, 0.0), (-1.00, 3.6), (-0.40, 5.7), (0.10, 6.15), (0.45, 5.95), (0.75, 5.35), (0.95, 4.75), (0.95, 0.0)], iron, axis="Z", at=at, n=96)
    m.lathe([(0.00, 6.05), (-0.05, 6.40), (0.22, 6.40), (0.30, 6.00)], dark, axis="Z", at=at, n=96)
    m.lathe([(0.90, 4.60), (1.22, 4.45), (1.42, 4.05), (1.42, 0.0)], rust, axis="Z", at=at, n=96)
    m.lathe([(1.36, 3.35), (1.72, 3.22), (1.86, 2.95), (1.86, 0.0)], iron, axis="Z", at=at, n=96)
    # Armour teeth round the rim, bolts on the tier inside, and lamps in a dead cold green.
    for k in range(24):
        a = 15.0 * k + 7.5
        r = math.radians(a)
        x, y = math.sin(r), math.cos(r)
        if abs(x) < 0.86:
            m.box((x * 5.55, 0.05 + y * 5.55, 0.62), (1.02, 0.74, 0.34), rust if k % 3 == 0 else iron, rot=(-28, 0, -a), bevel=0.05)
        m.box((x * 4.62, 0.05 + y * 4.62, 1.10), (0.26, 0.26, 0.20), steel, rot=(0, 0, -a), bevel=0.05)
        if k % 2 == 0:
            m.ball((x * 3.72, 0.05 + y * 3.72, 1.46), (0.13, 0.13, 0.10), port_light)
    # The eye, held by eight iron claws.
    m.lathe([(1.70, 2.45), (2.10, 2.35), (2.26, 2.10), (2.16, 1.82), (1.80, 1.62)], black, axis="Z", at=at, n=72)
    m.lathe([(2.04, 1.86), (1.60, 1.62), (1.58, 0.0)], black, axis="Z", at=at, n=72)
    m.ball((0, 0.05, 1.56), (1.40, 1.40, 0.70), lens)
    m.lathe([(2.25, 0.78), (2.29, 0.70), (2.30, 0.0)], eye, axis="Z", at=at, n=48)
    m.lathe([(2.31, 0.34), (2.34, 0.28), (2.35, 0.0)], core, axis="Z", at=at, n=48)
    m.lathe([(1.76, 1.58), (1.86, 1.50), (1.76, 1.42)], eye, axis="Z", at=at, n=72)
    for k in range(8):
        a = 45.0 * k + 22.5
        r = math.radians(a)
        x, y = math.sin(r), math.cos(r)
        m.box((x * 2.55, 0.05 + y * 2.55, 2.02), (0.52, 1.30, 0.42), brass if k % 2 else rust, rot=(14, 0, -a), bevel=0.07, taper=0.7)
        m.box((x * 1.72, 0.05 + y * 1.72, 2.22), (0.30, 0.52, 0.24), steel, rot=(26, 0, -a), bevel=0.05, taper=0.6)

    # The jaws: two iron mandibles ahead of the hull, a furnace glowing between them.
    m.plate([(-1.55, 5.2), (1.55, 5.2), (1.15, 6.5), (-1.15, 6.5)], dark, z=0.10, thick=0.95, bevel=0.10)
    for k in range(5):
        m.box((-0.80 + 0.40 * k, 6.02, 0.60), (0.20, 0.86, 0.10), ember, bevel=0.02)
        m.box((-1.00 + 0.40 * k, 6.02, 0.64), (0.12, 1.02, 0.16), black, bevel=0.02)
    m.box((1.00, 6.02, 0.64), (0.12, 1.02, 0.16), black, bevel=0.02)

    def deck(x, y):
        return 0.55 - 0.045 * (abs(x) - 4.0) + 0.10

    def side(s, state):
        jaw = [(1.35, 4.7), (2.75, 4.35), (2.95, 5.35), (2.35, 6.55), (1.05, 7.35), (0.72, 7.05), (1.45, 6.35), (1.62, 5.5)]
        m.plate([(s * x, y) for x, y in jaw], iron, z=0.10, thick=1.10, bevel=0.12)
        m.plate([(s * x, y) for x, y in [(2.05, 4.75), (2.70, 4.65), (2.72, 5.30), (2.20, 6.25), (1.70, 6.55), (2.05, 5.6)]], rust, z=0.24, thick=1.05,
                bevel=0.06)
        # Wings: slabs of plate, stepped, cut square like doors.
        def th(x, y):
            return max(1.25 - 0.085 * (abs(x) - 4.0), 0.5)
        wing = [(4.2, 3.05), (6.3, 2.15), (8.6, 3.35), (10.15, 1.10), (10.45, -1.90), (9.55, -4.55), (7.6, -3.75), (5.2, -3.85), (3.6, -4.6)]
        m.plate([(s * x, y) for x, y in wing], iron, thick=th, bevel=0.09)
        m.plate([(s * x, y) for x, y in [(9.05, 2.70), (10.15, 1.10), (10.45, -1.90), (9.55, -4.55), (8.75, -4.22), (9.35, -1.6), (9.15, 0.8)]], rust,
                thick=lambda x, y: th(x, y) + 0.26, bevel=0.07)
        m.plate([(s * x, y) for x, y in [(6.35, -0.55), (8.55, -0.55), (8.85, -1.75), (8.25, -3.45), (6.55, -3.05)]], dark,
                thick=lambda x, y: th(x, y) + 0.18, bevel=0.05)
        for k in range(4):
            m.box((s * 7.55, -1.05 - 0.52 * k, 0.72), (1.75, 0.24, 0.14), black, rot=(-20, 0, 0), bevel=0.02)
        m.box((s * 7.55, -2.05, 0.60), (1.55, 1.70, 0.06), ember, bevel=0.0)
        m.greeble((4.9, -3.3, 6.1, 1.4), 0.66, 16, [dark, steel, rust], seed=31 if s > 0 else 32, size=(0.18, 0.56), height=(0.08, 0.30), mirror=False)
        m.greeble((8.7, -3.4, 9.2, 0.6), 0.55, 8, [dark, steel], seed=41 if s > 0 else 42, size=(0.12, 0.34), height=(0.08, 0.22), mirror=False)
        for x, y in ((5.2, 2.15), (8.6, 2.55), (9.75, -4.1)):
            m.ball((s * x, y, 0.66), (0.16, 0.16, 0.12), port_light)
        # Struts bracing the wing to the hull.
        for y in (1.55, -2.35):
            m.box((s * 5.65, y, 0.80), (1.70, 0.46, 0.30), steel, rot=(0, s * 6, 0), bevel=0.06)
        # Twin turrets on the shoulders.
        for x, y in ((3.90, 2.95), (4.15, -2.90)):
            m.lathe([(0, 0.62), (0.26, 0.62), (0.50, 0.44), (0.52, 0.0)], dark, axis="Z", at=(s * x, y, 1.02), n=32)
            for d in (-0.18, 0.18):
                m.lathe([(0, 0.08), (1.00, 0.075), (1.02, 0.11), (1.24, 0.11), (1.24, 0.0)], steel, at=(s * x + d, y + 0.2, 1.32), n=20)
        cannon(m, s, state, dict(wine=dark, gold=rust, steel=steel, black=black, jet=jet, eye=ember), th)
        for x in (0.95, 2.60):
            m.lathe([(-4.6, 0.72), (-6.0, 0.72), (-6.5, 0.64), (-6.6, 0.52), (-6.2, 0.40), (-6.15, 0.0)], black, at=(s * x, 0, 0.05), n=36)
            m.lathe([(-6.22, 0.42), (-6.24, 0.0)], jet, at=(s * x, 0, 0.05), n=28)

    side(-1.0, port)
    side(1.0, starboard)
    m.greeble((0.4, -4.4, 2.6, -3.6), 1.30, 10, [dark, steel, rust], seed=22, size=(0.18, 0.5), height=(0.1, 0.34))
    return m
