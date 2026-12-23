"""The fighter, the raiders' workhorse: a hunched, claw-winged gunship, oxide and rust, with one red
sight for an eye. Its fits: "burst" fires three barrels one after the other, and "flanker" has long
swept wings to keep level with a ship on."""

from kit import Model, glass, light_mat, metal, plating


COLOURS = {None: ((84, 56, 98), (138, 46, 26)), "burst": ((52, 54, 64), (176, 34, 20)), "flanker": ((96, 84, 150), (196, 190, 204))}


def build(fit=None):
    paint, trim = COLOURS[fit]
    hull = plating("hull", paint, panel=0.5, metallic=0.5)
    dark = plating("dark", (44, 40, 54), panel=0.4, roughness=0.5)
    rust = plating("rust", trim, panel=0.6, metallic=0.35, wear=1.0)
    steel = metal("steel", (112, 110, 120))
    black = metal("black", (30, 28, 34), roughness=0.5)
    eye = light_mat("eye", (255, 4, 8), 1.7)
    lens = glass("lens", (120, 4, 24), glow=0.8)
    jet = light_mat("jet", (200, 60, 255), 5.0)
    m = Model("fighter")

    # A beetle of a hull, highest at the shoulders, with the sight sunk in its brow.
    m.loft([
        (1.95, 0, -0.02, 0.10, 0.10, 0.12, 2.2),
        (1.60, 0, 0.02, 0.34, 0.26, 0.20, 2.2),
        (0.90, 0, 0.06, 0.56, 0.46, 0.28, 2.4),
        (0.00, 0, 0.08, 0.68, 0.58, 0.32, 2.6),
        (-0.90, 0, 0.06, 0.58, 0.48, 0.30, 2.8),
        (-1.55, 0, 0.04, 0.40, 0.30, 0.24, 3.0),
    ], hull)
    m.loft([(1.30, 0, 0.36, 0.16, 0.08, 0.1, 3.0), (0.70, 0, 0.50, 0.30, 0.12, 0.1, 3.0), (-0.60, 0, 0.60, 0.34, 0.14, 0.1, 3.0),
            (-1.35, 0, 0.40, 0.20, 0.10, 0.1, 3.0)], rust)
    m.lathe([(0.0, 0.0), (0.0, 0.30), (0.14, 0.34), (0.20, 0.28), (0.14, 0.24), (0.12, 0.0)], black, axis="Z", at=(0, 1.02, 0.42),
            rot=(-32, 0, 0), n=32)
    m.ball((0, 1.07, 0.52), (0.215, 0.215, 0.13), lens, rot=(-32, 0, 0))
    m.ball((0, 1.10, 0.585), (0.10, 0.10, 0.08), eye, rot=(-32, 0, 0))

    def side(s):
        def th(x, y):
            return max(0.42 - 0.15 * abs(x), 0.07)

        def lift(x, y):
            return 0.16 - 0.13 * max(abs(x) - 1.0, 0.0)
        # The claw: out, then sharply forwards.
        claw = [(0.35, 0.55), (1.05, 0.30), (1.55, 0.75), (2.02, 1.95), (2.30, 0.70), (2.22, -0.40), (1.55, -1.10), (0.95, -0.95),
                (0.35, -1.15)]
        blade = [(1.50, 0.62), (2.02, 1.98), (2.32, 0.70), (2.24, -0.42), (1.92, -0.05), (1.86, 0.72)]
        if fit == "flanker":
            claw = [(0.35, 0.65), (1.00, 0.45), (2.95, -1.75), (2.85, -2.30), (2.45, -2.10), (1.45, -1.05), (0.35, -1.15)]
            blade = [(1.85, -0.50), (2.95, -1.75), (2.85, -2.30), (2.45, -2.10), (1.85, -1.46)]
        m.plate([(s * x, y) for x, y in claw], hull, thick=th, lift=lift, bevel=0.035)
        m.plate([(s * x, y) for x, y in blade], rust,
                thick=lambda x, y: th(x, y) + 0.07, lift=lift, bevel=0.03)
        m.plate([(s * x, y) for x, y in [(0.80, 0.08), (1.35, 0.05), (1.62, -0.35), (1.40, -0.82), (0.80, -0.72)]], dark,
                thick=lambda x, y: th(x, y) + 0.06, lift=lift, bevel=0.02)
        for k in range(3):
            m.box((s * (0.98 + 0.17 * k), -0.36, 0.43 - 0.022 * k), (0.07, 0.42, 0.05), steel, bevel=0.01)
        # Shoulder guards.
        m.plate([(s * x, y) for x, y in [(0.42, 0.85), (0.80, 0.55), (0.86, -0.30), (0.50, -0.62)]], rust, z=0.42, thick=0.12,
                lift=lambda x, y: -0.30 * (abs(x) - 0.42), bevel=0.03)
        # Guns under the shoulders.
        m.lathe([(-0.2, 0.0), (-0.2, 0.13), (0.72, 0.13), (0.80, 0.075), (1.62, 0.07), (1.64, 0.10), (1.80, 0.10), (1.80, 0.055), (1.60, 0.0)],
                steel, at=(s * 0.92, 0, -0.02), n=24)
        m.lathe([(1.70, 0.05), (1.705, 0.0)], eye, at=(s * 0.92, 0, -0.02), n=16)
        # Engines.
        m.lathe([(-0.85, 0.20), (-1.45, 0.24), (-1.72, 0.20), (-1.76, 0.16), (-1.55, 0.12), (-1.54, 0.0)], black, at=(s * 0.62, 0, 0.08), n=28)
        m.lathe([(-1.58, 0.13), (-1.59, 0.0)], jet, at=(s * 0.62, 0, 0.08), n=24)
        m.plate([(s * 0.60, -0.70), (s * 0.68, -0.70), (s * 0.68, -1.65), (s * 0.60, -1.65)], rust, z=0.50,
                thick=lambda x, y: 0.34 if y < -1.2 else 0.12, bevel=0.02)
    if fit == "burst":
        # Three long barrels in a collar over the brow, the middle one the longest.
        m.box((0, 1.05, 0.72), (1.30, 0.62, 0.34), dark, bevel=0.06)
        for x, reach in ((-0.42, 2.55), (0.0, 2.95), (0.42, 2.55)):
            m.lathe([(0.55, 0.0), (0.55, 0.15), (1.50, 0.15), (1.56, 0.095), (reach - 0.32, 0.09), (reach - 0.30, 0.15), (reach, 0.15),
                     (reach, 0.08), (reach - 0.2, 0.0)], steel, at=(x, 0, 0.80), n=24)
            m.lathe([(reach - 0.04, 0.085), (reach - 0.03, 0.0)], eye, at=(x, 0, 0.80), n=16)
    m.both(side)
    m.both(lambda s: m.pipe([(s * 0.30, 0.55, 0.52), (s * 0.44, 0.0, 0.60), (s * 0.36, -0.8, 0.52)], 0.04, steel))
    return m
