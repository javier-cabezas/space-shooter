"""The Wisp, the Phantom's ship: a flat faceted delta that hides from radar, with violet light in its
seams where the phase drive shows through."""

from kit import Model, glass, light_mat, metal, plating
from paints import scheme

FACTORY = dict(hull=(158, 160, 176), panel=(52, 50, 70), accent=(78, 40, 168))


def build(paint="factory"):
    c = scheme(paint, FACTORY)
    hull = plating("hull", c["hull"], panel=0.9, roughness=0.42, wear=0.7, grime=0.7)
    dark = plating("panel", c["panel"], panel=0.5, roughness=0.5)
    accent = plating("accent", c["accent"], panel=0.9, roughness=0.32, metallic=0.3, wear=0.8, grime=0.4)
    steel = metal("steel", (112, 114, 126))
    black = metal("black", (30, 30, 40), roughness=0.5)
    canopy = glass("canopy", (120, 24, 92), glow=0.25)
    seam = light_mat("seam", (112, 24, 255), 2.4)
    jet = light_mat("jet", (70, 150, 255), 14.0)

    m = Model("wisp")

    # One wing and body, thick along the spine and thin at the edges.
    def thick(x, y):
        return max(0.50 - 0.17 * abs(x), 0.05)

    delta = [(0.0, 3.05), (0.20, 2.45), (1.05, 0.70), (2.86, -1.42), (2.62, -1.92), (1.70, -1.42), (0.98, -2.05), (0.42, -1.72),
             (0.0, -2.12)]
    m.plate(delta + [(-x, y) for x, y in reversed(delta[1:-1])], hull, thick=thick, bevel=0.04)
    # A faceted spine.
    m.loft([
        (2.55, 0, 0.14, 0.07, 0.05, 0.1, 1.2),
        (1.60, 0, 0.18, 0.34, 0.20, 0.1, 1.2),
        (0.40, 0, 0.20, 0.48, 0.38, 0.1, 1.25),
        (-0.90, 0, 0.20, 0.46, 0.36, 0.1, 1.3),
        (-1.90, 0, 0.14, 0.26, 0.16, 0.1, 1.3),
    ], hull)
    m.ball((0, 0.92, 0.34), (0.24, 0.74, 0.25), canopy)
    m.box((0, 0.62, 0.575), (0.36, 0.05, 0.05), dark, bevel=0.012)
    m.box((0, 1.20, 0.545), (0.30, 0.045, 0.05), dark, bevel=0.012)
    # The phase drive, a slot down the back.
    m.box((0, -0.62, 0.55), (0.30, 1.16, 0.10), dark, bevel=0.03)
    m.box((0, -0.62, 0.60), (0.085, 0.94, 0.05), seam, bevel=0.01)
    for y in (-0.26, -0.50, -0.74, -0.98):
        m.box((0, y, 0.625), (0.26, 0.07, 0.05), black, bevel=0.012)

    def side(s):
        def on_wing(points, mat, proud, bevel=0.02):
            m.plate([(s * x, y) for x, y in points], mat, thick=lambda x, y: thick(x, y) + proud, bevel=bevel)

        # Painted blades at the tips, with a lit seam inside them.
        on_wing([(1.92, -0.40), (2.86, -1.42), (2.62, -1.92), (2.22, -1.70), (1.62, -0.72)], accent, 0.05, 0.025)
        on_wing([(1.56, -0.52), (1.62, -0.60), (2.16, -1.52), (2.06, -1.52), (1.50, -0.60)], seam, 0.075, 0.008)
        # A dark inlay, saw-toothed so that no edge faces a radar.
        on_wing([(0.72, 0.86), (1.36, -0.06), (1.22, -0.34), (1.46, -0.62), (1.24, -1.12), (0.66, -0.88), (0.80, -0.40), (0.62, 0.0)],
                dark, 0.05)
        on_wing([(0.84, 0.36), (1.08, 0.02), (1.02, -0.10), (0.78, 0.18)], hull, 0.08)
        on_wing([(0.92, -0.44), (1.18, -0.62), (1.10, -0.84), (0.86, -0.66)], accent, 0.08)
        # The nose's lit chine.
        on_wing([(0.13, 2.52), (0.17, 2.52), (0.56, 1.62), (0.50, 1.62)], seam, 0.06, 0.006)
        # Slim cannons in the leading edge.
        x = s * 1.30
        m.lathe([(-0.10, 0.0), (-0.08, 0.09), (0.62, 0.09), (0.70, 0.05)], dark, at=(x, 0, 0.17))
        m.lathe([(0.60, 0.045), (1.28, 0.040), (1.30, 0.06), (1.42, 0.06), (1.43, 0.0)], steel, at=(x, 0, 0.17))
        # Flat engines, sunk between the tail's teeth.
        m.loft([
            (-0.90, s * 0.66, 0.10, 0.26, 0.16, 0.16, 4.0),
            (-1.40, s * 0.68, 0.10, 0.31, 0.21, 0.18, 4.0),
            (-2.10, s * 0.68, 0.08, 0.29, 0.18, 0.17, 4.0),
        ], dark)
        m.box((s * 0.68, -2.13, 0.09), (0.50, 0.10, 0.26), black, bevel=0.02)
        m.box((s * 0.68, -2.185, 0.09), (0.40, 0.03, 0.16), jet, bevel=0.005)
        # Fins, leaning in.
        m.plate([(s * a, y) for a, y in [(1.02, -0.98), (1.10, -0.98), (1.22, -2.12), (1.14, -2.18)]], accent, z=0.30,
                thick=lambda a, y: 0.46 if y < -1.5 else 0.14, bevel=0.02)

    m.both(side)
    return m
