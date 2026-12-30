"""The captain of Kane's raiders: a raider's claws grown into a pair of scythes, black and crimson with gold
trim, because Kane likes to know which one he is losing."""

from kit import Model, glass, light_mat, metal, plating


def build():
    hull = plating("hull", (40, 34, 46), panel=0.7, metallic=0.55)
    crimson = plating("crimson", (150, 24, 32), panel=0.8, metallic=0.4, wear=1.0)
    gold = plating("gold", (236, 172, 66), panel=9.0, metallic=0.8, roughness=0.26, wear=0.4, grime=0.5)
    dark = plating("dark", (52, 48, 60), panel=0.4, roughness=0.5)
    steel = metal("steel", (124, 122, 130))
    black = metal("black", (26, 24, 30), roughness=0.5)
    eye = light_mat("eye", (255, 20, 8), 3.0)
    lens = glass("lens", (150, 10, 14), glow=1.0)
    jet = light_mat("jet", (255, 110, 30), 10.0)
    m = Model("captain")
    m.loft([(3.70, 0, -0.05, 0.10, 0.10, 0.14, 2.2), (2.90, 0, 0.0, 0.62, 0.40, 0.32, 2.4), (1.50, 0, 0.08, 1.05, 0.72, 0.46, 2.6),
            (-0.60, 0, 0.10, 1.25, 0.86, 0.52, 2.8), (-2.20, 0, 0.08, 1.00, 0.64, 0.46, 3.0), (-3.10, 0, 0.04, 0.66, 0.42, 0.36, 3.0)], hull)
    # A crimson back with a crest of gold down it.
    m.loft([(2.60, 0, 0.42, 0.26, 0.10, 0.1, 3.0), (1.20, 0, 0.74, 0.62, 0.18, 0.1, 3.0), (-0.80, 0, 0.90, 0.72, 0.22, 0.1, 3.0),
            (-2.50, 0, 0.62, 0.40, 0.14, 0.1, 3.0)], crimson)
    for k in range(6):
        y = 1.55 - 0.72 * k
        m.plate([(0.0, y + 0.42), (0.17, y), (0.0, y - 0.22), (-0.17, y)], gold, z=0.96 + 0.05 * (2.5 - abs(k - 2.5)), thick=0.34, bevel=0.03)
    m.lathe([(0.0, 0.0), (0.0, 0.50), (0.20, 0.56), (0.30, 0.46), (0.20, 0.38), (0.16, 0.0)], gold, axis="Z", at=(0, 2.05, 0.50), rot=(-26, 0, 0), n=40)
    m.ball((0, 2.10, 0.66), (0.36, 0.36, 0.20), lens, rot=(-26, 0, 0))
    m.ball((0, 2.14, 0.79), (0.17, 0.17, 0.12), eye, rot=(-26, 0, 0))

    def side(s):
        def th(x, y):
            return max(0.62 - 0.12 * abs(x), 0.10)
        # The scythe: out from the shoulder, forwards, and in again to a point.
        scythe = [(0.9, 0.9), (2.1, 0.7), (2.85, 1.6), (2.75, 2.9), (1.75, 4.10), (3.35, 3.0), (3.85, 1.2), (3.55, -0.7), (2.5, -1.7), (0.9, -1.6)]
        m.plate([(s * x, y) for x, y in scythe], hull, thick=th, bevel=0.05)
        edge = [(2.85, 1.6), (2.75, 2.9), (1.75, 4.10), (3.35, 3.0), (3.85, 1.2), (3.60, 1.1), (3.10, 2.6), (2.98, 1.8)]
        m.plate([(s * x, y) for x, y in edge], gold, thick=lambda x, y: th(x, y) + 0.10, bevel=0.03)
        m.plate([(s * x, y) for x, y in [(1.35, 0.35), (2.35, 0.25), (3.05, 0.95), (3.25, -0.45), (2.40, -1.25), (1.35, -1.15)]], crimson,
                thick=lambda x, y: th(x, y) + 0.10, bevel=0.03)
        for k in range(3):
            m.box((s * (1.75 + 0.36 * k), -0.42, 0.33 - 0.02 * k), (0.15, 0.80, 0.08), black, rot=(0, 0, s * 14), bevel=0.02)
        # A pair of heavy guns, and the engines.
        for x in (1.30, 1.62):
            m.lathe([(0.4, 0.0), (0.4, 0.17), (1.5, 0.16), (1.55, 0.10), (2.45, 0.09), (2.47, 0.14), (2.70, 0.14), (2.70, 0.0)], steel,
                    at=(s * x, 0, 0.22), n=20)
            m.lathe([(2.705, 0.07), (2.71, 0.0)], eye, at=(s * x, 0, 0.22), n=12)
        m.lathe([(-1.6, 0.36), (-2.7, 0.44), (-3.15, 0.40), (-3.20, 0.32), (-2.95, 0.26), (-2.93, 0.0)], black, at=(s * 0.85, 0, 0.08), n=32)
        m.lathe([(-2.96, 0.27), (-2.97, 0.0)], jet, at=(s * 0.85, 0, 0.08), n=28)
        m.plate([(s * 1.05, -1.2), (s * 1.18, -1.2), (s * 1.65, -3.3), (s * 1.48, -3.35)], crimson, z=0.62,
                thick=lambda x, y: 0.66 if y < -2.2 else 0.2, bevel=0.03)
        m.pipe([(s * 0.95, 1.55, 0.42), (s * 1.30, 0.55, 0.62), (s * 1.10, -1.2, 0.58)], 0.07, gold)
    m.both(side)
    m.greeble((-0.9, -2.6, 0.9, -1.9), 0.48, 9, [steel, dark, black], seed=6, size=(0.14, 0.34), height=(0.05, 0.16))
    return m
