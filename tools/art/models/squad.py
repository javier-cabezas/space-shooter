"""The squadron's own ships, for when they fly beside you: Tanaka's, all wing and engine, with her score
down the side; Bear's gunship, broad and slow, with the tow hook on its back; and Hale's, the oldest there is
in the Reach. All three wear the Ninth's teal."""

from kit import Model, glass, light_mat, metal, plating


def parts(hull, trim):
    return dict(
        hull=plating("hull", hull, panel=0.6, metallic=0.4),
        trim=plating("trim", trim, panel=0.7, metallic=0.3, wear=1.0),
        teal=plating("teal", (20, 122, 126), panel=0.7, metallic=0.3, wear=1.0),
        dark=plating("dark", (48, 52, 62), panel=0.4, roughness=0.5),
        white=plating("white", (206, 206, 200), panel=2.0, metallic=0.1),
        steel=metal("steel", (124, 128, 136)),
        black=metal("black", (28, 30, 36), roughness=0.5),
        glass=glass("glass", (16, 86, 112), glow=0.35),
        lamp=light_mat("lamp", (60, 230, 220), 3.0),
        jet=light_mat("jet", (90, 200, 255), 12.0),
    )


def engine(m, p, x, y, z, r):
    m.lathe([(y + 0.9, r * 0.8), (y + 0.5, r * 1.08), (y - 0.1, r * 1.05), (y - 0.3, r * 0.85), (y - 0.1, r * 0.65), (y - 0.08, 0.0)], p["black"],
            at=(x, 0, z), n=28)
    m.lathe([(y - 0.12, r * 0.66), (y - 0.13, 0.0)], p["jet"], at=(x, 0, z), n=24)


def tanaka():
    """Wings swept forwards, one great engine and two long guns."""
    p = parts((198, 196, 190), (184, 26, 34))
    m = Model("tanaka")
    m.loft([(3.15, 0, 0.0, 0.05, 0.05, 0.05, 2.0), (2.30, 0, 0.04, 0.27, 0.20, 0.15, 2.0), (1.00, 0, 0.10, 0.46, 0.38, 0.24, 2.2),
            (-0.60, 0, 0.12, 0.60, 0.46, 0.30, 2.6), (-1.90, 0, 0.10, 0.62, 0.44, 0.32, 3.0), (-2.30, 0, 0.08, 0.50, 0.34, 0.28, 3.0)], p["hull"])
    m.loft([(3.18, 0, 0.0, 0.07, 0.06, 0.06, 2.0), (2.62, 0, 0.03, 0.215, 0.16, 0.13, 2.0), (2.35, 0, 0.04, 0.275, 0.205, 0.155, 2.0)], p["trim"])
    m.ball((0, 0.95, 0.42), (0.24, 0.72, 0.25), p["glass"])
    m.box((0, 0.55, 0.64), (0.36, 0.06, 0.06), p["dark"], bevel=0.015)
    m.box((0, -0.95, 0.60), (0.34, 1.6, 0.16), p["trim"], bevel=0.04)

    def side(s):
        def th(x, y):
            return max(0.32 - 0.10 * abs(x), 0.06)
        wing = [(0.40, -0.35), (2.55, 1.25), (2.72, 1.10), (2.66, 0.35), (1.35, -1.35), (0.45, -1.90)]
        m.plate([(s * x, y) for x, y in wing], p["hull"], thick=th, bevel=0.035)
        m.plate([(s * x, y) for x, y in [(1.75, 0.65), (2.55, 1.25), (2.72, 1.10), (2.66, 0.35), (2.05, -0.44)]], p["trim"],
                thick=lambda x, y: th(x, y) + 0.05, bevel=0.025)
        m.plate([(s * x, y) for x, y in [(0.85, -0.32), (1.30, 0.02), (1.42, -0.62), (0.90, -1.20)]], p["teal"],
                thick=lambda x, y: th(x, y) + 0.05, bevel=0.02)
        for k in range(5):  # her score, in fives
            m.box((s * (1.52 + 0.10 * k), -0.16 - 0.02 * k, 0.16), (0.045, 0.34, 0.03), p["black"], bevel=0.0)
        m.box((s * 1.72, -0.20, 0.175), (0.62, 0.045, 0.03), p["black"], rot=(0, 0, s * 28), bevel=0.0)
        m.lathe([(-0.4, 0.0), (-0.4, 0.13), (0.7, 0.13), (0.8, 0.07), (2.25, 0.06), (2.27, 0.10), (2.45, 0.10), (2.45, 0.0)], p["steel"],
                at=(s * 0.92, 0, -0.02), n=24)
        m.plate([(s * 0.42, -1.30), (s * 0.50, -1.30), (s * 0.80, -2.55), (s * 0.70, -2.60)], p["trim"], z=0.55,
                thick=lambda x, y: 0.42 if y < -1.8 else 0.14, bevel=0.02)
        m.ball((s * 2.66, 0.95, 0.10), (0.08, 0.12, 0.08), p["lamp"])
    m.both(side)
    engine(m, p, 0.0, -2.30, 0.10, 0.46)
    return m


def bear(dead=False):
    """A gunship as broad as it is long: four engines, a galley where the bombs should be and a tow hook.

    `dead` is how it hangs on the line in Bring It Back: no lights, one pod torn open and burned."""
    p = parts((92, 98, 72), (206, 148, 28))
    if dead:
        p["jet"] = p["lamp"] = metal("out", (34, 32, 34), roughness=0.7)
    m = Model("bear")
    m.loft([(2.30, 0, 0.0, 0.50, 0.24, 0.22, 3.0), (1.95, 0, 0.04, 0.88, 0.46, 0.36, 3.2), (0.60, 0, 0.08, 1.10, 0.66, 0.44, 3.4),
            (-1.50, 0, 0.08, 1.06, 0.64, 0.44, 3.4), (-2.35, 0, 0.06, 0.80, 0.46, 0.36, 3.4)], p["hull"])
    m.box((0, 1.72, 0.46), (1.05, 0.46, 0.18), p["glass"], rot=(-22, 0, 0), bevel=0.05)
    for x in (-0.28, 0.28):
        m.box((x, 1.74, 0.53), (0.06, 0.50, 0.14), p["dark"], rot=(-22, 0, 0), bevel=0.01)
    m.box((0, 0.35, 0.72), (1.30, 1.10, 0.20), p["teal"], bevel=0.05)
    m.text("9", (0, 0.33, 0.83), 0.95, p["white"])
    # The ball turret and its two barrels, looking ahead over the cockpit.
    m.lathe([(0.0, 0.46), (0.22, 0.42), (0.40, 0.24), (0.44, 0.0)], p["dark"], axis="Z", at=(0, 1.05, 0.62), n=32)
    m.both(lambda s: m.lathe([(1.2, 0.0), (1.2, 0.085), (2.75, 0.075), (2.77, 0.115), (2.95, 0.115), (2.95, 0.0)], p["steel"], at=(s * 0.17, 0, 0.88), n=20))
    # The tow gear: a winch, its cable and a hook nobody has ever cut.
    m.lathe([(-0.42, 0.0), (-0.42, 0.34), (-0.34, 0.34), (-0.34, 0.24), (0.34, 0.24), (0.34, 0.34), (0.42, 0.34), (0.42, 0.0)], p["trim"], axis="X",
            at=(0, -0.95, 0.80), n=28)
    m.box((0, -1.72, 0.66), (0.24, 1.10, 0.16), p["trim"], bevel=0.03)
    m.pipe([(0, -2.20, 0.68), (0, -2.75, 0.66), (0.26, -2.95, 0.64), (0.36, -2.70, 0.64)], 0.075, p["steel"])

    def side(s):
        m.box((s * 1.38, 0.05, 0.02), (0.90, 1.70, 0.34), p["dark"], bevel=0.07)
        m.loft([(1.55, s * 2.00, 0.0, 0.26, 0.20, 0.18, 3.6), (1.10, s * 2.00, 0.04, 0.52, 0.42, 0.34, 3.6), (-1.40, s * 2.00, 0.06, 0.54, 0.44, 0.36, 3.6),
                (-1.90, s * 2.00, 0.04, 0.42, 0.34, 0.30, 3.6)], p["hull"])
        for y in (0.72, 0.32):
            m.box((s * 2.00, y, 0.42), (0.98, 0.20, 0.16), p["trim"], bevel=0.03)
        m.box((s * 2.52, -0.35, 0.06), (0.14, 1.70, 0.44), p["teal"], bevel=0.04)
        m.lathe([(1.2, 0.0), (1.2, 0.15), (2.0, 0.13), (2.02, 0.18), (2.28, 0.18), (2.28, 0.0)], p["steel"], at=(s * 2.00, 0, -0.02), n=20)
        engine(m, p, s * 2.00, -1.95, 0.05, 0.34)
        engine(m, p, s * 0.50, -2.40, 0.05, 0.34)
        m.plate([(s * 1.90, -0.95), (s * 2.06, -0.95), (s * 2.10, -2.15), (s * 1.94, -2.15)], p["trim"], z=0.60,
                thick=lambda x, y: 0.44 if y < -1.6 else 0.14, bevel=0.02)
        m.ball((s * 2.56, 0.62, 0.12), (0.09, 0.14, 0.09), p["lamp"])
    m.both(side)
    m.greeble((-0.7, -1.9, 0.7, -1.3), 0.50, 8, [p["steel"], p["dark"], p["black"]], seed=3, size=(0.12, 0.28), height=(0.05, 0.12))
    if dead:
        burned, ember = metal("burned", (20, 18, 18), roughness=0.9), light_mat("ember", (255, 96, 30), 5.0)
        m.box((1.98, -0.62, 0.36), (0.86, 0.94, 0.30), burned, rot=(4, 6, 12), bevel=0.05)
        for x, y, turn in ((1.70, -0.20, 30), (2.24, -0.38, -24), (1.82, -1.04, -40), (2.22, -0.96, 18)):
            m.box((x, y, 0.56), (0.34, 0.26, 0.05), p["hull"], rot=(24, 18, turn), bevel=0.01)
        for x, y in ((1.90, -0.50), (2.08, -0.76), (1.98, -0.92)):
            m.ball((x, y, 0.52), (0.07, 0.09, 0.05), ember)
        m.pipe([(1.80, -0.55, 0.5), (1.62, -0.75, 0.78), (1.46, -0.66, 0.84)], 0.045, p["steel"])
        # The hook at the front, where the line is made fast.
        m.pipe([(-0.30, 2.24, 0.10), (-0.18, 2.62, 0.12), (0.18, 2.62, 0.12), (0.30, 2.24, 0.10)], 0.085, p["steel"])
    return m


def hale():
    """Straight wings, two tail booms and a bubble canopy: a design from before the war, looked after."""
    p = parts((66, 84, 112), (188, 190, 194))
    m = Model("hale")
    m.loft([(2.55, 0, 0.0, 0.10, 0.10, 0.10, 2.2), (2.20, 0, 0.04, 0.34, 0.28, 0.22, 2.2), (1.20, 0, 0.08, 0.54, 0.46, 0.30, 2.4),
            (-0.50, 0, 0.08, 0.56, 0.44, 0.32, 2.6), (-1.55, 0, 0.06, 0.36, 0.28, 0.24, 2.8)], p["hull"])
    m.lathe([(2.42, 0.20), (2.38, 0.27), (2.18, 0.35), (2.10, 0.345)], p["trim"], at=(0, 0, 0.05), n=32)
    m.ball((0, 0.72, 0.50), (0.33, 0.62, 0.34), p["glass"])
    for y in (0.48, 0.92):
        m.box((0, y, 0.78), (0.44, 0.05, 0.05), p["trim"], bevel=0.01)

    def side(s):
        def th(x, y):
            return max(0.30 - 0.07 * abs(x), 0.07)
        wing = [(0.40, 0.75), (2.85, 0.35), (2.98, 0.05), (2.90, -0.42), (0.40, -0.72)]
        m.plate([(s * x, y) for x, y in wing], p["hull"], thick=th, bevel=0.035)
        m.plate([(s * x, y) for x, y in [(2.30, 0.44), (2.85, 0.35), (2.98, 0.05), (2.90, -0.42), (2.30, -0.50)]], p["trim"],
                thick=lambda x, y: th(x, y) + 0.04, bevel=0.025)
        for k, paint in enumerate(("white", "teal", "white")):  # the bands of the old Ninth
            m.plate([(s * (1.62 + 0.18 * k), 0.57 - 0.03 * k), (s * (1.80 + 0.18 * k), 0.54 - 0.03 * k), (s * (1.80 + 0.18 * k), -0.57),
                     (s * (1.62 + 0.18 * k), -0.59)], p[paint], thick=lambda x, y: th(x, y) + 0.045, bevel=0.01)
        # The boom, with its engine at the front and the tail at the end.
        x = s * 1.12
        m.loft([(1.50, x, 0.02, 0.16, 0.16, 0.16, 2.4), (1.15, x, 0.04, 0.30, 0.30, 0.28, 2.4), (-0.60, x, 0.06, 0.32, 0.30, 0.28, 2.6),
                (-1.80, x, 0.08, 0.20, 0.18, 0.18, 2.6), (-2.45, x, 0.08, 0.17, 0.15, 0.15, 2.6)], p["hull"])
        m.lathe([(1.53, 0.0), (1.53, 0.10), (1.38, 0.19), (1.30, 0.20)], p["trim"], at=(x, 0, 0.03), n=24)
        engine(m, p, x, -2.42, 0.08, 0.20)
        m.plate([(x - 0.05, -1.75), (x + 0.05, -1.75), (x + 0.05, -2.70), (x - 0.05, -2.70)], p["teal"], z=0.36,
                thick=lambda a, y: 0.56 if y < -2.2 else 0.20, bevel=0.02)
        for k in range(2):
            m.lathe([(0.4, 0.0), (0.4, 0.06), (1.30, 0.055), (1.30, 0.0)], p["steel"], at=(s * (1.66 + 0.30 * k), 0, 0.02), n=16)
        m.ball((s * 2.94, 0.0, 0.08), (0.08, 0.12, 0.08), p["lamp"])
    m.both(side)
    m.box((0, -2.42, 0.14), (2.05, 0.46, 0.12), p["hull"], bevel=0.03)
    m.box((0, -2.62, 0.15), (1.90, 0.14, 0.13), p["trim"], bevel=0.02)
    return m


def build(who, **kw):
    return dict(tanaka=tanaka, bear=bear, hale=hale)[who](**kw)
