"""The Lance, the Striker's interceptor: a needle hull around one long rail gun, swept wings, two
big engines at the back."""

from kit import Model, glass, light_mat, metal, plating
from paints import scheme

FACTORY = dict(hull=(132, 140, 154), panel=(58, 64, 78), accent=(24, 74, 176))


def build(paint="factory"):
    c = scheme(paint, FACTORY)
    hull = plating("hull", c["hull"], panel=0.62)
    dark = plating("panel", c["panel"], panel=0.4, roughness=0.5)
    accent = plating("accent", c["accent"], panel=0.7, roughness=0.34, metallic=0.25, wear=0.9, grime=0.5)
    steel = metal("steel", (104, 108, 118))
    black = metal("black", (34, 36, 42), roughness=0.5)
    canopy = glass("canopy", (18, 70, 120), glow=0.25)
    coil = light_mat("coil", (90, 190, 255), 7.0)
    jet = light_mat("jet", (255, 160, 70), 16.0)

    m = Model("lance")

    # Fuselage: a flat-bellied needle with a chine along each side.
    m.loft([
        (3.05, 0, 0.00, 0.05, 0.04, 0.04, 2.0),
        (2.55, 0, 0.02, 0.19, 0.13, 0.10, 1.9),
        (1.80, 0, 0.05, 0.36, 0.25, 0.17, 1.8),
        (0.90, 0, 0.08, 0.52, 0.38, 0.24, 1.9),
        (0.00, 0, 0.10, 0.62, 0.46, 0.30, 2.2),
        (-1.00, 0, 0.10, 0.66, 0.46, 0.32, 2.6),
        (-1.90, 0, 0.08, 0.58, 0.38, 0.30, 3.0),
        (-2.25, 0, 0.06, 0.46, 0.28, 0.24, 3.0),
    ], hull)
    # A painted nose and a dark spine that carries the rail gun.
    m.loft([
        (3.08, 0, 0.00, 0.06, 0.05, 0.05, 2.0),
        (2.60, 0, 0.02, 0.20, 0.14, 0.11, 1.9),
        (2.30, 0, 0.03, 0.27, 0.185, 0.135, 1.85),
    ], accent)
    m.loft([
        (-0.10, 0, 0.44, 0.20, 0.10, 0.2, 3.0),
        (-0.40, 0, 0.50, 0.27, 0.16, 0.2, 3.4),
        (-1.70, 0, 0.46, 0.25, 0.15, 0.2, 3.4),
        (-2.15, 0, 0.36, 0.17, 0.10, 0.2, 3.0),
    ], dark)
    for y in (-0.55, -0.85, -1.15, -1.45):
        m.box((0, y, 0.655), (0.30, 0.085, 0.05), coil, bevel=0.01)
        m.both(lambda s: m.box((s * 0.21, y, 0.62), (0.08, 0.16, 0.12), steel, bevel=0.015))

    # Canopy, long and low, with its frame.
    m.ball((0, 0.62, 0.36), (0.27, 0.78, 0.26), canopy)
    m.box((0, 0.30, 0.60), (0.40, 0.055, 0.06), dark, bevel=0.015)
    m.box((0, 0.86, 0.575), (0.36, 0.05, 0.06), dark, bevel=0.015)

    def side(s):
        # Wings: swept back, thick at the root, lifted a little towards the tips.
        def th(x, y):
            return max(0.34 - 0.115 * abs(x), 0.05)

        def lift(x, y):
            return -0.10 + 0.035 * (abs(x) - 0.4)

        wing = [(0.40, 1.05), (0.72, 0.62), (2.45, -1.10), (2.62, -1.42), (2.58, -1.95), (2.05, -1.80), (1.05, -1.62),
                (0.40, -1.85)]
        m.plate([(s * x, y) for x, y in wing], hull, thick=th, lift=lift, bevel=0.035)
        # The painted leading edge and wing tip, a touch proud of the wing.
        m.plate([(s * x, y) for x, y in [(0.92, 0.42), (2.45, -1.10), (2.62, -1.42), (2.26, -1.24), (1.10, -0.10)]],
                accent, thick=lambda x, y: th(x, y) + 0.05, lift=lift, bevel=0.025)
        m.plate([(s * x, y) for x, y in [(1.25, -0.62), (1.95, -1.18), (1.88, -1.55), (1.25, -1.42)]],
                dark, thick=lambda x, y: th(x, y) + 0.045, lift=lift, bevel=0.02)
        m.box((s * 1.58, -1.18, 0.075), (0.42, 0.07, 0.05), accent, rot=(0, -2, s * -38), bevel=0.01)
        # Winglets.
        m.plate([(s * x, y) for x, y in [(2.50, -1.02), (2.66, -1.05), (2.66, -2.25), (2.50, -2.30)]],
                accent, thick=lambda x, y: 0.46 if y < -1.5 else 0.16, bevel=0.03)
        # Intakes beside the cockpit.
        m.loft([
            (0.82, s * 0.60, 0.10, 0.17, 0.19, 0.17, 4.0),
            (0.60, s * 0.64, 0.10, 0.22, 0.24, 0.20, 4.0),
            (-0.60, s * 0.72, 0.10, 0.28, 0.30, 0.24, 3.4),
            (-1.40, s * 0.74, 0.08, 0.32, 0.33, 0.28, 2.6),
        ], hull)
        m.box((s * 0.60, 0.815, 0.11), (0.25, 0.05, 0.25), black, bevel=0.01)
        m.box((s * 0.68, 0.18, 0.375), (0.26, 0.30, 0.05), dark, bevel=0.015)
        for k in range(3):
            m.box((s * 0.70, -0.32 - 0.16 * k, 0.395), (0.30, 0.07, 0.05), black, bevel=0.01, rot=(-18, 0, 0))
        # Engines: ribbed nacelles with glowing throats.
        x = s * 0.76
        m.lathe([(-0.95, 0.22), (-1.05, 0.37), (-1.35, 0.42), (-1.95, 0.42), (-2.10, 0.38)], dark, at=(x, 0, 0.06))
        for y in (-1.40, -1.58, -1.76):
            m.lathe([(y + 0.05, 0.44), (y + 0.035, 0.465), (y - 0.035, 0.465), (y - 0.05, 0.44)], steel, at=(x, 0, 0.06))
        m.lathe([(-2.02, 0.36), (-2.34, 0.31), (-2.52, 0.34), (-2.54, 0.30), (-2.30, 0.24), (-2.28, 0.0)], black,
                at=(x, 0, 0.06))
        m.lathe([(-2.33, 0.235), (-2.35, 0.0)], jet, at=(x, 0, 0.06))
        # The twin pulse lasers, on the wing roots, clear of the leading edge.
        m.lathe([(0.10, 0.085), (0.05, 0.10), (-0.62, 0.10), (-0.70, 0.06)], dark, at=(s * 1.22, 0, 0.14))
        m.lathe([(1.12, 0.0), (1.12, 0.045), (0.95, 0.06), (0.90, 0.045), (0.05, 0.045)], steel, at=(s * 1.22, 0, 0.14))
        m.lathe([(1.13, 0.032), (1.135, 0.0)], coil, at=(s * 1.22, 0, 0.14))
        # Fins over the engines, canted outwards.
        m.plate([(s * 0.78, -1.30), (s * 0.86, -1.30), (s * 0.86, -2.22), (s * 0.78, -2.22)],
                accent, z=0.62, thick=lambda x, y: 0.30 if y < -1.6 else 0.10, bevel=0.02)

    m.both(side)
    # The rail gun's muzzle, under the nose.
    m.lathe([(2.95, 0.0), (2.95, 0.05), (2.70, 0.07), (1.6, 0.08)], steel, at=(0, 0, -0.16))
    m.both(lambda s: m.box((s * 0.42, 1.30, 0.10), (0.34, 0.30, 0.05), accent, rot=(0, 0, s * -30), bevel=0.012))
    return m
