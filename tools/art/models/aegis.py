"""The Aegis, the Defender's gunboat: a short armoured hull slung between two engine pods as big as
itself, each with a heavy cannon, and the shield projector across its back."""

from kit import Model, glass, light_mat, metal, plating
from paints import scheme

FACTORY = dict(hull=(122, 124, 116), panel=(56, 58, 56), accent=(196, 104, 14))


def build(paint="factory"):
    c = scheme(paint, FACTORY)
    hull = plating("hull", c["hull"], panel=0.66)
    dark = plating("panel", c["panel"], panel=0.4, roughness=0.5)
    accent = plating("accent", c["accent"], panel=0.8, roughness=0.36, metallic=0.25, wear=1.0, grime=0.5)
    steel = metal("steel", (112, 114, 120))
    black = metal("black", (34, 36, 42), roughness=0.5)
    canopy = glass("canopy", (10, 92, 72), glow=0.25)
    field = light_mat("field", (255, 104, 8), 2.0)
    jet = light_mat("jet", (255, 160, 70), 16.0)

    m = Model("aegis")

    # The hull: blunt and deep, with a sloped bow plate.
    m.loft([
        (2.45, 0, 0.02, 0.16, 0.10, 0.12, 3.0),
        (2.20, 0, 0.04, 0.46, 0.24, 0.24, 3.2),
        (1.45, 0, 0.08, 0.80, 0.46, 0.36, 3.2),
        (0.30, 0, 0.10, 0.94, 0.60, 0.42, 3.6),
        (-1.20, 0, 0.10, 0.90, 0.58, 0.42, 3.6),
        (-2.00, 0, 0.08, 0.66, 0.44, 0.34, 3.4),
        (-2.25, 0, 0.06, 0.52, 0.34, 0.28, 3.4),
    ], hull)
    m.plate([(-0.40, 2.28), (0.40, 2.28), (0.74, 1.52), (0.52, 1.36), (-0.52, 1.36), (-0.74, 1.52)], accent,
            thick=0.16, lift=lambda x, y: 0.30 + (2.28 - y) * 0.24, bevel=0.03)
    # Canopy in a heavy frame.
    m.ball((0, 0.98, 0.52), (0.36, 0.60, 0.30), canopy)
    m.box((0, 1.05, 0.80), (0.54, 0.07, 0.07), dark, bevel=0.02)
    m.box((0, 0.66, 0.78), (0.58, 0.07, 0.10), dark, bevel=0.02)
    m.box((0, 1.05, 0.80), (0.07, 0.86, 0.07), dark, bevel=0.02)

    # The shield projector: a drum across the back, its coils alight.
    m.lathe([(-1.18, 0.0), (-1.18, 0.34), (-1.04, 0.42), (1.04, 0.42), (1.18, 0.34), (1.18, 0.0)], accent, at=(0, -0.24, 0.48),
            axis="X")
    for x in (-0.78, -0.40, 0.0, 0.40, 0.78):
        m.lathe([(x - 0.07, 0.40), (x - 0.06, 0.455), (x + 0.06, 0.455), (x + 0.07, 0.40), (x - 0.07, 0.40)], field,
                at=(0, -0.24, 0.48), axis="X")
    for x in (-0.95, -0.59, -0.20, 0.20, 0.59, 0.95):
        m.lathe([(x - 0.05, 0.40), (x - 0.045, 0.475), (x + 0.045, 0.475), (x + 0.05, 0.40), (x - 0.05, 0.40)], black,
                at=(0, -0.24, 0.48), axis="X")
    # Engine deck behind it.
    m.box((0, -1.18, 0.66), (1.05, 0.90, 0.16), dark, bevel=0.04)
    for y in (-0.92, -1.12, -1.32, -1.52):
        m.box((0, y, 0.75), (0.74, 0.09, 0.06), black, bevel=0.012, rot=(-18, 0, 0))
    m.greeble((-0.50, -2.0, 0.50, -1.65), 0.52, 9, [steel, dark, black], seed=4, size=(0.10, 0.26), height=(0.05, 0.13))
    m.lathe([(-2.05, 0.36), (-2.30, 0.33), (-2.48, 0.36), (-2.50, 0.31), (-2.28, 0.25), (-2.26, 0.0)], black, at=(0, 0, 0.08))
    m.lathe([(-2.30, 0.24), (-2.32, 0.0)], jet, at=(0, 0, 0.08))

    def side(s):
        # Struts out to the pod.
        for y in (0.62, -1.06):
            m.box((s * 1.18, y, 0.02), (0.72, 0.46, 0.30), dark, bevel=0.05)
            m.box((s * 1.14, y, 0.19), (0.30, 0.30, 0.06), steel, bevel=0.02)
        m.pipe([(s * 0.86, 0.14, 0.20), (s * 1.16, 0.18, 0.30), (s * 1.44, 0.10, 0.20)], 0.06, steel)
        m.pipe([(s * 0.86, -0.66, 0.20), (s * 1.16, -0.62, 0.30), (s * 1.44, -0.70, 0.20)], 0.06, steel)
        # The pod.
        x = s * 2.02
        m.loft([
            (2.02, x - s * 0.10, 0.02, 0.20, 0.16, 0.16, 4.0),
            (1.55, x, 0.04, 0.48, 0.38, 0.32, 4.0),
            (0.60, x, 0.06, 0.60, 0.50, 0.38, 4.0),
            (-1.20, x, 0.06, 0.60, 0.50, 0.38, 4.0),
            (-1.95, x, 0.05, 0.50, 0.42, 0.34, 3.4),
            (-2.15, x, 0.05, 0.42, 0.36, 0.30, 2.6),
        ], hull)
        # Armour slabs standing off it, the outer one painted at its ends.
        m.box((s * 2.66, -0.20, 0.08), (0.14, 2.70, 0.66), hull, bevel=0.05)
        for y in (0.98, -1.38):
            m.box((s * 2.675, y, 0.08), (0.16, 0.42, 0.68), accent, bevel=0.05)
        m.box((x, 0.42, 0.565), (0.72, 0.86, 0.08), dark, bevel=0.03)
        m.box((x, 0.42, 0.62), (0.46, 0.60, 0.06), hull, bevel=0.03)
        m.box((x, -0.80, 0.57), (0.70, 0.96, 0.08), accent, bevel=0.03)
        for y in (-0.52, -0.72, -0.92, -1.12):
            m.box((x, y, 0.62), (0.50, 0.09, 0.05), black, bevel=0.012, rot=(-18, 0, 0))
        for y in (1.18, -1.52):
            m.box((x, y, 0.50), (0.34, 0.16, 0.08), steel, bevel=0.02)
        # Its cannon.
        m.lathe([(1.20, 0.0), (1.22, 0.22), (1.90, 0.22), (2.00, 0.16)], dark, at=(x, 0, 0.22))
        m.lathe([(1.80, 0.12), (2.90, 0.105), (2.92, 0.16), (3.16, 0.16), (3.18, 0.10), (3.05, 0.08), (3.04, 0.0)], steel,
                at=(x, 0, 0.22))
        for y in (2.12, 2.32, 2.52):
            m.lathe([(y - 0.04, 0.105), (y - 0.03, 0.15), (y + 0.03, 0.15), (y + 0.04, 0.105), (y - 0.04, 0.105)], black, at=(x, 0, 0.22))
        # Its engine.
        m.lathe([(-2.02, 0.40), (-2.36, 0.36), (-2.58, 0.42), (-2.60, 0.36), (-2.36, 0.28), (-2.34, 0.0)], black, at=(x, 0, 0.06))
        m.lathe([(-2.38, 0.275), (-2.40, 0.0)], jet, at=(x, 0, 0.06))
        m.box((s * 0.62, 0.36, 0.57), (0.20, 0.42, 0.07), dark, bevel=0.02)

    m.both(side)
    return m
