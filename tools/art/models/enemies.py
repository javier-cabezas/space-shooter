"""The raiders' machines other than the fighter: each a kind of its own in shape and colour, with the
fits (docs/design/STORY.md) that tell its variants apart. Build one with build(kind, fit)."""

import math

from kit import Model, glass, light_mat, metal, plating


def parts():
    """What every machine is put together from."""
    return dict(
        dark=plating("dark", (44, 42, 52), panel=0.4, roughness=0.5),
        steel=metal("steel", (112, 112, 120)),
        black=metal("black", (30, 30, 36), roughness=0.5),
        red=light_mat("red", (255, 4, 6), 1.7),
        amber=light_mat("amber", (255, 78, 0), 1.25),
        lens=glass("lens", (120, 4, 18), glow=0.8),
    )


def around(count, start=0.0):
    """Evenly spaced angles, clockwise from the nose, as (degrees, x, y)."""
    for k in range(count):
        a = start + 360.0 * k / count
        yield a, math.sin(math.radians(a)), math.cos(math.radians(a))


def sight(m, p, at, size, ball, lens, tilt=0.0):
    """An eye in a dark socket."""
    m.lathe([(0.0, 0.0), (0.0, size * 1.45), (size * 0.6, size * 1.6), (size * 0.9, size * 1.35), (size * 0.6, size * 1.1), (size * 0.5, 0.0)],
            p["black"], axis="Z", at=at, rot=(tilt, 0, 0), n=36)
    m.ball((at[0], at[1], at[2] + size * 0.55), (size, size, size * 0.6), lens, rot=(tilt, 0, 0))
    m.ball((at[0], at[1], at[2] + size * 0.95), (size * 0.52, size * 0.52, size * 0.35), ball, rot=(tilt, 0, 0))


def gun(m, p, x, y, z, length, r, lamp=None):
    """A barrel pointing ahead, its breech at `y`."""
    m.lathe([(y - 0.25, 0.0), (y - 0.25, r * 1.9), (y + length * 0.34, r * 1.9), (y + length * 0.40, r * 1.1)], p["dark"], at=(x, 0, z), n=24)
    m.lathe([(y + length * 0.3, r), (y + length * 0.86, r), (y + length * 0.87, r * 1.55), (y + length, r * 1.55), (y + length, r * 0.8),
             (y + length * 0.9, 0.0)], p["steel"], at=(x, 0, z), n=24)
    if lamp:
        m.lathe([(y + length * 0.95, r * 0.85), (y + length * 0.96, 0.0)], lamp, at=(x, 0, z), n=16)


def engine(m, p, x, y, z, r, jet):
    m.lathe([(y + 0.5, r * 0.9), (y + 0.1, r * 1.1), (y - 0.2, r), (y - 0.24, r * 0.8), (y - 0.05, r * 0.6), (y - 0.04, 0.0)], p["black"],
            at=(x, 0, z), n=28)
    m.lathe([(y - 0.08, r * 0.64), (y - 0.09, 0.0)], jet, at=(x, 0, z), n=24)


def drone(m, p, fit):
    """A round, spiked red thing with one eye."""
    skin = (134, 26, 26) if fit is None else ((142, 62, 20) if fit == "gunner" else (30, 104, 70))
    shell = plating("shell", skin, panel=0.5, metallic=0.4)
    m.lathe([(-0.42, 0.0), (-0.40, 0.70), (-0.16, 1.42), (0.06, 1.58), (0.22, 1.50), (0.40, 1.14), (0.50, 0.70), (0.50, 0.0)], shell, axis="Z", n=56)
    m.lathe([(0.02, 1.52), (0.0, 1.68), (0.12, 1.68), (0.16, 1.50)], p["dark"], axis="Z", n=56)
    for a, x, y in around(6, 30.0):
        m.box((x * 1.18, y * 1.18, 0.36), (0.30, 0.42, 0.10), p["dark"], rot=(-24, 0, -a), bevel=0.02)
    sight(m, p, (0, 0.18, 0.44), 0.46, p["amber"] if fit == "gunner" else (light_mat("green", (30, 255, 90), 1.8) if fit == "weaver" else p["red"]),
          p["lens"] if fit != "weaver" else glass("green_lens", (6, 90, 40), glow=0.6), tilt=-12)
    if fit == "weaver":
        # Long fins, swept back, to swing on.
        for s in (-1, 1):
            m.plate([(s * a, b) for a, b in [(1.05, 0.55), (1.60, 0.36), (3.05, -1.10), (2.95, -1.50), (1.55, -0.72), (1.00, -0.75)]], shell,
                    thick=lambda x, y: max(0.34 - 0.08 * abs(x), 0.08), bevel=0.03)
            m.plate([(s * a, b) for a, b in [(2.20, -0.28), (3.05, -1.10), (2.95, -1.50), (2.30, -1.14)]], p["dark"],
                    thick=lambda x, y: max(0.40 - 0.08 * abs(x), 0.12), bevel=0.02)
    else:
        for a, x, y in around(6):
            if fit == "gunner" and a == 0:
                continue
            m.lathe([(1.45, 0.26), (1.75, 0.17), (2.12, 0.0)], p["steel"], at=(0, 0, 0.05), rot=(0, 0, -a), n=20)
    if fit == "gunner":
        for s in (-1, 1):
            gun(m, p, s * 0.52, 0.95, 0.20, 1.75, 0.10, p["amber"])
        m.box((0, 1.16, 0.22), (1.50, 0.36, 0.34), p["dark"], bevel=0.05)
    engine(m, p, 0, -1.48, 0.0, 0.32, light_mat("jet", (255, 70, 20), 5.0))


def dart(m, p, fit):
    """A splinter: all nose and tail blades. It dives, so it looks like a thrown knife."""
    skin = plating("skin", (168, 122, 40) if fit is None else (42, 96, 138), panel=0.6, metallic=0.45, roughness=0.34)
    trim = plating("trim", (150, 34, 18) if fit is None else (190, 196, 204), panel=0.8, metallic=0.4)
    m.loft([(2.55, 0, 0.0, 0.04, 0.04, 0.04, 1.4), (1.40, 0, 0.03, 0.26, 0.20, 0.14, 1.4), (0.10, 0, 0.06, 0.42, 0.36, 0.20, 1.5),
            (-0.90, 0, 0.06, 0.38, 0.32, 0.20, 1.8), (-1.45, 0, 0.04, 0.26, 0.22, 0.16, 2.2)], skin)
    m.loft([(1.20, 0, 0.20, 0.05, 0.05, 0.1, 1.4), (0.40, 0, 0.32, 0.15, 0.14, 0.1, 1.6), (-0.90, 0, 0.32, 0.13, 0.14, 0.1, 2.0),
            (-1.35, 0, 0.20, 0.08, 0.08, 0.1, 2.0)], trim)
    m.ball((0, 0.86, 0.27), (0.12, 0.34, 0.11), p["red"] if fit is None else light_mat("blue", (0, 100, 255), 1.4))

    def th(x, y):
        return max(0.34 - 0.13 * abs(x), 0.06)
    for s in (-1, 1):
        if fit == "returner":
            # Wings swept forwards, to turn round on, and thrusters that swivel.
            m.plate([(s * a, b) for a, b in [(0.25, 0.15), (0.90, 0.30), (2.05, 1.35), (2.15, 0.85), (1.55, -0.35), (0.85, -1.15), (0.25, -1.25)]],
                    skin, thick=th, bevel=0.03)
            m.plate([(s * a, b) for a, b in [(1.35, 0.72), (2.05, 1.35), (2.15, 0.85), (1.62, -0.20), (1.40, 0.10)]], trim,
                    thick=lambda x, y: th(x, y) + 0.06, bevel=0.02)
            m.lathe([(-0.55, 0.0), (-0.52, 0.20), (0.10, 0.24), (0.42, 0.18), (0.45, 0.0)], p["dark"], at=(s * 1.42, -0.42, 0.08), n=24)
            m.lathe([(-0.56, 0.15), (-0.57, 0.0)], light_mat("jet2", (40, 150, 255), 6.0), at=(s * 1.42, -0.42, 0.08), n=20)
        else:
            m.plate([(s * a, b) for a, b in [(0.25, 0.75), (0.62, -0.10), (1.80, -2.25), (1.62, -2.30), (0.72, -1.20), (0.25, -1.30)]], skin,
                    thick=th, bevel=0.03)
            m.plate([(s * a, b) for a, b in [(1.12, -1.02), (1.80, -2.25), (1.62, -2.30), (1.00, -1.55)]], trim,
                    thick=lambda x, y: th(x, y) + 0.06, bevel=0.02)
        m.box((s * 0.52, -0.62, 0.20), (0.10, 0.62, 0.05), p["black"], rot=(0, 0, s * 16), bevel=0.01)
    engine(m, p, 0, -1.55, 0.04, 0.26, light_mat("jet", (255, 120, 20) if fit is None else (40, 150, 255), 6.0))


def tank(m, p, fit):
    """A six-sided block of armour with a furnace for a heart and a turret at three of its corners."""
    grey = plating("grey", (92, 96, 104) if fit is None else (86, 78, 62), panel=0.8, metallic=0.55, wear=1.1)
    rust = plating("rust", (176, 82, 16) if fit is None else (150, 40, 20), panel=0.6, metallic=0.3, wear=1.1)
    glow = p["amber"]

    def hexagon(r, squash=1.0):
        return [(x * r, y * r * squash) for _, x, y in around(6)]
    m.plate(hexagon(3.45), grey, thick=0.95, bevel=0.10, z=0.0)
    m.plate(hexagon(3.62), p["dark"], thick=0.34, bevel=0.06, z=0.0)
    m.plate(hexagon(2.45), p["dark"], thick=0.30, bevel=0.05, z=0.56)
    m.plate(hexagon(2.22), grey, thick=0.34, bevel=0.06, z=0.62)
    for a, x, y in around(6, 30.0):
        m.box((x * 2.62, y * 2.62, 0.54), (1.60, 0.34, 0.20), rust if a % 120 < 60 else p["dark"], rot=(0, 0, -a), bevel=0.04)
        for off in (-0.5, 0.0, 0.5):
            m.box((x * 2.98 + y * off, y * 2.98 - x * off, 0.42), (0.18, 0.16, 0.22), p["steel"], rot=(0, 0, -a), bevel=0.03)
    # The furnace.
    m.lathe([(0.70, 1.28), (1.02, 1.20), (1.06, 1.02), (0.92, 0.90), (0.80, 0.0)], p["black"], axis="Z", n=48)
    m.ball((0, 0, 0.88), (0.88, 0.88, 0.30), glass("furnace", (190, 56, 0), glow=0.7))
    m.ball((0, 0, 1.06), (0.46, 0.46, 0.18), glow)
    for a, x, y in around(8, 22.5):
        m.box((x * 1.12, y * 1.12, 1.06), (0.16, 0.30, 0.10), rust, rot=(0, 0, -a), bevel=0.02)
    if fit == "siege":
        # Four mortars, looking up and out, instead of the turrets.
        for sx, y, a in ((-1, 1.75, -38), (1, 1.75, 38), (-1, -0.75, -96), (1, -0.75, 96)):
            x = sx * (2.10 if y > 0 else 2.55)
            m.lathe([(-0.30, 0.0), (-0.30, 0.74), (0.28, 0.70), (0.34, 0.58)], p["dark"], axis="Z", at=(x, y, 0.55), n=36)
            m.lathe([(-0.55, 0.0), (-0.55, 0.50), (0.95, 0.46), (0.97, 0.60), (1.35, 0.60), (1.36, 0.42), (0.80, 0.38), (0.78, 0.0)], p["steel"],
                    at=(x, y, 0.95), rot=(34, 0, -a), n=32)
            m.lathe([(1.02, 0.605), (1.03, 0.66), (1.17, 0.66), (1.18, 0.605), (1.02, 0.605)], rust, at=(x, y, 0.95), rot=(34, 0, -a), n=32)
            m.lathe([(0.84, 0.39), (0.85, 0.0)], glow, at=(x, y, 0.95), rot=(34, 0, -a), n=24)
    else:
        for x, y in ((0.0, 2.55), (-2.25, -1.30), (2.25, -1.30)):
            m.lathe([(0.40, 0.0), (0.40, 0.72), (0.70, 0.74), (0.98, 0.58), (1.10, 0.30), (1.10, 0.0)], rust, axis="Z", at=(x, y, 0.05), n=40)
            m.box((x, y + 0.12, 1.14), (0.34, 0.50, 0.14), p["dark"], bevel=0.03)
            for dx in (-0.17, 0.17):
                m.lathe([(0.2, 0.0), (0.2, 0.10), (1.32, 0.09), (1.33, 0.14), (1.58, 0.14), (1.58, 0.0)], p["steel"], at=(x + dx, y, 0.86), n=20)
    m.greeble((-1.6, -2.6, 1.6, -1.9), 0.78, 8, [p["steel"], p["dark"], p["black"]], seed=3, size=(0.14, 0.36), height=(0.06, 0.18))


def splitter(m, p, fit):
    """Two darts' worth of hull clamped round one hot core, waiting to come apart."""
    skin = plating("skin", (72, 108, 98) if fit is None else (134, 40, 84), panel=0.7, metallic=0.45)
    trim = plating("trim", (190, 112, 18) if fit is None else (206, 176, 150), panel=0.7, metallic=0.35)
    glow = p["amber"] if fit is None else light_mat("pink", (255, 6, 60), 1.3)
    if fit == "cluster":
        # Four pods on a cross, round the core.
        for a, x, y in around(4, 45.0):
            pod = m.loft([(1.55, 0, 0.0, 0.06, 0.05, 0.05, 1.6), (0.75, 0, 0.05, 0.50, 0.36, 0.24, 1.8), (-0.35, 0, 0.08, 0.66, 0.46, 0.30, 2.2),
                    (-1.00, 0, 0.05, 0.42, 0.32, 0.24, 2.4)], skin)
            turn(pod, a, (x * 1.85, y * 1.85, 0.05))
            m.box((x * 1.72, y * 1.72, 0.50), (0.34, 0.66, 0.14), trim, rot=(0, 0, -a), bevel=0.03)
            m.lathe([(2.38, 0.17), (2.40, 0.22), (2.58, 0.19), (2.60, 0.0)], glow, at=(0, 0, 0.30), rot=(0, 0, -a), n=20)
            m.box((x * 0.98, y * 0.98, 0.08), (0.42, 0.90, 0.32), p["dark"], rot=(0, 0, -a), bevel=0.05)
        m.lathe([(-0.42, 0.0), (-0.40, 0.92), (0.10, 1.05), (0.46, 0.82), (0.50, 0.0)], p["dark"], axis="Z", n=40)
        sight(m, p, (0, 0, 0.44), 0.52, glow, glass("core", (150, 8, 50), glow=1.0))
        return
    for s in (-1, 1):
        half = [(0.16, 3.05), (0.70, 1.90), (1.35, 0.20), (3.10, -2.15), (2.80, -2.85), (1.75, -2.05), (0.95, -2.35), (0.16, -2.05)]
        m.plate([(s * a, b) for a, b in half], skin, thick=lambda x, y: max(0.72 - 0.19 * abs(x), 0.10), lift=lambda x, y: 0.02, bevel=0.05)
        m.plate([(s * a, b) for a, b in [(0.34, 1.90), (0.66, 1.35), (0.98, 0.30), (0.98, -1.20), (0.40, -1.35)]], p["dark"],
                thick=lambda x, y: max(0.80 - 0.19 * abs(x), 0.16), bevel=0.03)
        m.plate([(s * a, b) for a, b in [(1.95, -0.95), (3.10, -2.15), (2.80, -2.85), (2.05, -2.05)]], trim,
                thick=lambda x, y: max(0.80 - 0.19 * abs(x), 0.18), bevel=0.03)
        for y in (0.70, 0.40, 0.10):
            m.box((s * 0.68, y, 0.36), (0.36, 0.10, 0.06), p["steel"], bevel=0.01, rot=(0, s * 10, 0))
        engine(m, p, s * 1.10, -2.18, 0.05, 0.30, light_mat("jet", (255, 120, 20), 6.0))
    # The gap, alight, and the clamps across it.
    m.box((0, 0.15, 0.06), (0.24, 4.9, 0.30), glow, bevel=0.01)
    for y, w in ((1.05, 1.15), (-1.15, 1.9)):
        m.box((0, y, 0.40), (w, 0.34, 0.26), p["steel"], bevel=0.05)
        for s in (-1, 1):
            m.box((s * w * 0.5, y, 0.40), (0.26, 0.46, 0.34), p["dark"], bevel=0.05)
    sight(m, p, (0, -0.05, 0.30), 0.48, glow, glass("core", (170, 70, 6), glow=1.0))


def sower(m, p, fit):
    """A broad olive bomber with its mines hung in a row along the front edge."""
    skin = plating("skin", (74, 88, 40) if fit is None else (126, 98, 26), panel=0.8, metallic=0.4)
    trim = plating("trim", (118, 134, 60) if fit is None else (60, 58, 54), panel=0.7, metallic=0.35)
    glow = light_mat("green", (110, 255, 20), 2.0) if fit is None else light_mat("yellow", (255, 140, 0), 1.3)
    for s in (-1, 1):
        wing = [(0.0, 1.15), (1.30, 0.95), (3.65, -0.55), (3.60, -1.15), (2.70, -0.95), (1.20, -1.30), (0.0, -1.45)]
        m.plate([(s * a, b) for a, b in wing], skin, thick=lambda x, y: max(0.62 - 0.13 * abs(x), 0.14), bevel=0.05)
        m.plate([(s * a, b) for a, b in [(2.55, 0.18), (3.65, -0.55), (3.60, -1.15), (2.75, -0.90)]], trim,
                thick=lambda x, y: max(0.70 - 0.13 * abs(x), 0.2), bevel=0.03)
        m.ball((s * 3.50, -0.78, 0.14), (0.13, 0.13, 0.10), glow)
        for x in (1.05, 1.85, 2.60):
            # A rack with a mine in it.
            y = 0.95 - 0.60 * (x - 1.3) if x > 1.3 else 0.98
            m.box((s * x, y - 0.12, 0.02), (0.56, 0.66, 0.40), p["dark"], bevel=0.05)
            m.ball((s * x, y + 0.34, 0.06), (0.27, 0.27, 0.25), p["black"])
            for a, dx, dy in around(6):
                m.box((s * x + dx * 0.29, y + 0.34 + dy * 0.29, 0.06), (0.06, 0.16, 0.06), p["steel"], rot=(0, 0, -a), bevel=0.01)
            m.ball((s * x, y + 0.36, 0.27), (0.09, 0.09, 0.07), p["red"] if fit is None else glow)
        m.box((s * 1.55, -0.42, 0.36), (0.80, 0.10, 0.05), p["black"], rot=(0, s * 7, s * 8), bevel=0.01)
        m.box((s * 1.55, -0.62, 0.36), (0.80, 0.10, 0.05), p["black"], rot=(0, s * 7, s * 8), bevel=0.01)
        engine(m, p, s * 0.66, -1.45, 0.06, 0.27, light_mat("jet", (120, 255, 60) if fit is None else (255, 170, 30), 4.0))
    m.loft([(1.60, 0, 0.0, 0.30, 0.16, 0.16, 2.4), (1.10, 0, 0.08, 0.78, 0.44, 0.30, 2.4), (0.0, 0, 0.12, 1.02, 0.62, 0.36, 2.6),
            (-1.10, 0, 0.10, 0.78, 0.46, 0.30, 2.6), (-1.60, 0, 0.06, 0.52, 0.28, 0.24, 2.8)], skin)
    m.box((0, -0.78, 0.62), (0.80, 0.62, 0.14), trim, rot=(-12, 0, 0), bevel=0.04)
    sight(m, p, (0, 0.62, 0.54), 0.34, glow, glass("bug", (50, 110, 6) if fit is None else (150, 100, 4), glow=0.7), tilt=-18)
    if fit == "seeker":
        # The dish that steers its mines.
        m.lathe([(0.60, 0.0), (0.60, 0.20), (1.05, 0.14), (1.06, 0.0)], p["steel"], axis="Z", at=(0, -0.42, 0), n=20)
        m.lathe([(1.02, 0.0), (1.10, 0.45), (1.30, 0.86), (1.36, 0.84), (1.18, 0.42), (1.10, 0.0)], p["steel"], axis="Z", at=(0, -0.42, 0), n=44)
        m.lathe([(1.10, 0.05), (1.62, 0.03), (1.64, 0.11), (1.78, 0.0)], glow, axis="Z", at=(0, -0.42, 0), n=16)


def mine(m, p, fit):
    m.ball((0, 0, 0), (0.80, 0.80, 0.72), plating("case", (56, 58, 66), panel=0.5, wear=1.2))
    m.lathe([(-0.09, 0.78), (-0.09, 0.87), (0.09, 0.87), (0.09, 0.78)], p["dark"], axis="Z", n=36)
    for a, x, y in around(8):
        m.lathe([(0.74, 0.12), (0.84, 0.075), (1.18, 0.065), (1.19, 0.11), (1.32, 0.11), (1.33, 0.0)], p["steel"], rot=(0, 0, -a), n=16)
    sight(m, p, (0, 0, 0.58), 0.24, p["red"], p["lens"])


def warden(m, p, fit):
    """A beetle-backed guard: thick blue plates over a shield projector it carries out in front."""
    blue = plating("blue", (44, 74, 126) if fit is None else (26, 104, 122), panel=0.8, metallic=0.45, wear=1.0)
    trim = plating("trim", (186, 140, 44), panel=0.8, metallic=0.6)
    glow = light_mat("cyan", (0, 110, 255), 1.3)
    m.loft([(1.45, 0, 0.0, 1.30, 0.30, 0.30, 2.6), (1.00, 0, 0.05, 1.95, 0.62, 0.40, 2.6), (0.0, 0, 0.08, 2.45, 0.92, 0.46, 2.6),
            (-1.10, 0, 0.06, 2.20, 0.78, 0.42, 2.6), (-2.00, 0, 0.02, 1.40, 0.42, 0.32, 2.8), (-2.25, 0, 0.0, 1.05, 0.28, 0.26, 3.0)], blue, n=56)
    # Overlapping back plates, split down the middle.
    for y, w, z in ((0.72, 1.80, 0.96), (-0.18, 2.02, 1.10), (-1.06, 1.74, 0.94)):
        for s in (-1, 1):
            m.plate([(s * a, y + b) for a, b in [(0.14, 0.52), (w * 0.72, 0.42), (w, 0.02), (w * 0.92, -0.44), (0.14, -0.50)]], blue, thick=0.20,
                    lift=lambda x, yy, z=z, y=y: z - 0.12 * x * x + 0.10 * (yy - y), bevel=0.05)
    m.box((0, -0.15, 1.10), (0.17, 2.90, 0.20), trim, bevel=0.03)
    # The projector.
    m.lathe([(1.40, 0.0), (1.40, 0.72), (1.72, 0.82), (2.02, 0.74), (2.10, 0.60), (1.98, 0.50), (1.96, 0.0)], p["steel"], at=(0, 0, 0.06), n=44)
    m.ball((0, 2.00, 0.10), (0.46, 0.30, 0.44), glow)
    m.plate([(-1.9, 1.0), (1.9, 1.0), (2.1, -0.2), (1.7, -1.4), (-1.7, -1.4), (-2.1, -0.2)], p["dark"], thick=0.20,
            lift=lambda x, y: 0.94 - 0.12 * x * x, bevel=0.03)  # what shows between them
    for s in (-1, 1):
        # Emitters, one each side, held out on arms.
        m.box((s * 2.36, 0.72, 0.10), (0.70, 0.40, 0.30), p["dark"], bevel=0.05, rot=(0, 0, s * -14))
        m.lathe([(-1.20, 0.0), (-1.18, 0.17), (1.55, 0.15), (1.60, 0.21), (1.78, 0.21), (1.80, 0.0)], p["steel"], at=(s * 2.74, 0.0, 0.16), n=24)
        for y in (-0.7, -0.3, 0.1, 0.5):
            m.lathe([(y - 0.05, 0.16), (y - 0.04, 0.24), (y + 0.04, 0.24), (y + 0.05, 0.16), (y - 0.05, 0.16)], trim, at=(s * 2.74, 0, 0.16), n=24)
        m.ball((s * 2.74, 1.86, 0.16), (0.17, 0.17, 0.17), glow)
        engine(m, p, s * 0.60, -2.22, 0.0, 0.30, light_mat("jet", (60, 160, 255), 6.0))
    if fit == "turret":
        # The ring its shield turns on.
        m.lathe([(1.10, 1.62), (1.14, 1.84), (1.34, 1.86), (1.40, 1.70), (1.34, 1.54), (1.14, 1.54), (1.10, 1.62)], p["steel"], axis="Z",
                at=(0, -0.15, 0), n=64)
        for a, x, y in around(12):
            m.box((x * 1.71, -0.15 + y * 1.71, 1.39), (0.16, 0.26, 0.10), trim if a % 90 else glow, rot=(0, 0, -a), bevel=0.02)
        m.lathe([(0.9, 0.0), (0.9, 0.70), (1.25, 0.66), (1.42, 0.40), (1.44, 0.0)], p["dark"], axis="Z", at=(0, -0.15, 0), n=40)
        m.ball((0, -0.15, 1.42), (0.30, 0.30, 0.14), glow)
        m.box((0, 0.80, 1.36), (0.34, 1.10, 0.18), p["steel"], bevel=0.04)


def lancer(m, p, fit):
    """A gun with a ship on the back of it."""
    skin = plating("skin", (118, 24, 32) if fit is None else (150, 54, 18), panel=0.6, metallic=0.45)
    trim = plating("trim", (176, 176, 182), panel=0.7, metallic=0.6)
    m.loft([(0.95, 0, 0.0, 0.42, 0.30, 0.26, 2.6), (0.10, 0, 0.05, 0.72, 0.50, 0.34, 2.4), (-1.20, 0, 0.06, 1.00, 0.62, 0.38, 2.2),
            (-2.30, 0, 0.04, 0.78, 0.44, 0.32, 2.2), (-3.10, 0, 0.0, 0.30, 0.20, 0.20, 2.4)], skin)
    m.loft([(0.55, 0, 0.42, 0.16, 0.14, 0.1, 3.0), (-0.70, 0, 0.60, 0.30, 0.20, 0.1, 3.0), (-2.30, 0, 0.40, 0.22, 0.16, 0.1, 3.0)], p["dark"])
    for s in (-1, 1):
        m.plate([(s * a, b) for a, b in [(0.55, -0.15), (1.35, -0.10), (2.05, 0.62), (2.12, -0.55), (1.45, -1.75), (0.60, -2.35)]], skin,
                thick=lambda x, y: max(0.46 - 0.15 * abs(x), 0.10), bevel=0.04)
        m.plate([(s * a, b) for a, b in [(1.42, -0.02), (2.05, 0.62), (2.12, -0.55), (1.62, -1.40)]], trim,
                thick=lambda x, y: max(0.52 - 0.15 * abs(x), 0.16), bevel=0.03)
        engine(m, p, s * 0.42, -2.90, 0.0, 0.24, light_mat("jet", (255, 60, 40), 5.0))
        for y in (0.9, 1.45, 2.0):
            m.box((s * 0.24, y, 0.06), (0.12, 0.34, 0.30), p["dark"], bevel=0.03)
    # The barrel, wound with coils, and the lens it burns through.
    m.lathe([(0.4, 0.0), (0.4, 0.24), (2.95, 0.19), (2.96, 0.31), (3.22, 0.33), (3.30, 0.24), (3.20, 0.0)], p["steel"], at=(0, 0, 0.06), n=32)
    for y in (0.75, 1.15, 1.72, 2.28, 2.62):
        m.lathe([(y - 0.08, 0.20), (y - 0.06, 0.31), (y + 0.06, 0.31), (y + 0.08, 0.20), (y - 0.08, 0.20)], trim, at=(0, 0, 0.06), n=32)
    m.ball((0, 3.24, 0.08), (0.20, 0.16, 0.20), p["red"])
    sight(m, p, (0, -1.10, 0.62), 0.34, p["red"], p["lens"], tilt=-8)
    if fit == "sweeper":
        # The barrel pivots in a drum, pushed by a ram each side.
        m.lathe([(-0.42, 0.0), (-0.40, 0.92), (0.50, 0.92), (0.58, 0.80), (0.58, 0.0)], p["dark"], axis="Z", at=(0, 0.40, 0.0), n=48)
        m.lathe([(0.56, 0.62), (0.70, 0.60), (0.72, 0.0)], trim, axis="Z", at=(0, 0.40, 0.0), n=40)
        for s in (-1, 1):
            m.pipe([(s * 1.45, -0.55, 0.36), (s * 0.40, 1.95, 0.22)], 0.10, p["steel"])
            m.pipe([(s * 1.45, -0.55, 0.36), (s * 0.95, 0.65, 0.29)], 0.17, p["black"])
            m.ball((s * 1.45, -0.55, 0.36), (0.24, 0.24, 0.22), p["amber"])


def raider(m, p, fit):
    """A wrecking tug: a stubby hull in hazard yellow behind two long claws, with a cutting torch between them."""
    skin = plating("skin", (186, 132, 30), panel=0.6, metallic=0.3, wear=1.2)
    stripe = plating("stripe", (30, 28, 32), panel=0.6)
    torch = light_mat("torch", (60, 170, 255), 5.0)
    m.loft([(0.95, 0, 0.0, 0.50, 0.26, 0.22, 2.8), (0.55, 0, 0.04, 0.78, 0.46, 0.30, 3.0), (-0.70, 0, 0.06, 0.86, 0.54, 0.34, 3.2),
            (-1.35, 0, 0.04, 0.58, 0.40, 0.28, 3.2)], skin)
    for y in (0.22, -0.22, -0.66):
        m.box((0, y, 0.53), (1.30, 0.17, 0.14), stripe, rot=(0, 0, 24), bevel=0.02)
    m.lathe([(0.7, 0.0), (0.7, 0.20), (1.25, 0.17), (1.28, 0.24), (1.62, 0.12), (1.62, 0.0)], p["steel"], at=(0, 0, 0.06), n=24)
    m.ball((0, 1.72, 0.06), (0.13, 0.20, 0.13), torch)
    sight(m, p, (0, 0.62, 0.36), 0.24, p["red"], p["lens"], tilt=-20)

    def side(s):
        # The arm: out from the shoulder, then ahead, with a hooked jaw at its end.
        m.pipe([(s * 0.70, 0.10, 0.05), (s * 1.45, 0.35, 0.10), (s * 1.42, 1.05, 0.05)], 0.17, p["steel"])
        m.lathe([(-0.24, 0.0), (-0.24, 0.27), (0.24, 0.27), (0.24, 0.0)], p["dark"], axis="Z", at=(s * 1.38, 0.42, 0.10), n=24)
        m.plate([(s * a, b) for a, b in [(1.15, 0.92), (1.68, 0.88), (1.76, 1.60), (0.62, 2.28), (0.52, 2.06), (1.16, 1.56)]], skin, thick=0.30, bevel=0.05)
        m.plate([(s * a, b) for a, b in [(1.00, 1.92), (0.62, 2.28), (0.52, 2.06), (0.92, 1.76)]], p["steel"], thick=0.38, bevel=0.03)
        m.lathe([(-1.5, 0.0), (-1.5, 0.24), (-0.3, 0.27), (0.0, 0.16), (0.0, 0.0)], p["dark"], at=(s * 0.98, 0, 0.0), n=24)
        engine(m, p, s * 0.98, -1.35, 0.0, 0.26, light_mat("jet", (255, 120, 20), 6.0))
    m.both(side)


def breaker(m, p, fit):
    """A slab of a ship behind a ram as wide as itself: the ram is what no gun of ours gets through."""
    hull = plating("hull", (58, 60, 72), panel=0.9, metallic=0.55, wear=1.2)
    ram = plating("ram", (150, 34, 22), panel=1.2, metallic=0.4, wear=1.3)
    bone = plating("bone", (182, 172, 150), panel=0.8, metallic=0.2, wear=1.2)
    furnace = light_mat("furnace", (255, 84, 8), 2.6)
    m.plate([(-2.5, 2.0), (2.5, 2.0), (3.5, 0.6), (3.3, -2.4), (1.9, -3.5), (-1.9, -3.5), (-3.3, -2.4), (-3.5, 0.6)], hull, thick=1.1, bevel=0.14)
    m.plate([(-1.7, 1.2), (1.7, 1.2), (2.2, -0.2), (1.8, -2.6), (-1.8, -2.6), (-2.2, -0.2)], p["dark"], z=0.72, thick=0.42, bevel=0.08)
    # The ram, in three plates with a gap that glows behind them.
    m.box((0, 2.35, 0.05), (7.0, 0.30, 0.9), furnace, bevel=0.02)
    for x, w, y, a in ((0.0, 2.9, 3.10, 0), (-2.75, 2.75, 2.72, 20), (2.75, 2.75, 2.72, -20)):
        m.box((x, y, 0.12), (w, 0.95, 1.55), ram, rot=(-12, 0, a), bevel=0.12)
        m.box((x, y + 0.10, 0.90), (w * 0.86, 0.34, 0.16), bone, rot=(-12, 0, a), bevel=0.03)
    for x in (-3.4, -2.1, -0.95, 0.95, 2.1, 3.4):  # its teeth
        y = 3.58 if abs(x) < 1.5 else 3.58 - (abs(x) - 1.2) * 0.38
        m.lathe([(0.0, 0.30), (0.62, 0.05), (0.64, 0.0)], bone, at=(x, y - 0.12, 0.10), n=8)
    # Three heavy guns looking over the ram.
    for x in (-1.5, 0.0, 1.5):
        m.lathe([(-0.1, 0.0), (-0.1, 0.52), (0.45, 0.46), (0.5, 0.0)], hull, axis="Z", at=(x, 0.55, 0.85), n=32)
        gun(m, p, x, 0.75, 1.22, 2.5, 0.20, p["amber"])
    # The bridge at the back, and the furnace's grilles.
    m.box((0, -1.75, 1.15), (1.5, 1.0, 0.7), hull, taper=0.8, bevel=0.08)
    m.box((0, -1.22, 1.28), (1.1, 0.12, 0.16), p["red"], bevel=0.0)
    for s in (-1, 1):
        for y in (-0.5, -0.9, -1.3, -1.7):
            m.box((s * 2.65, y, 0.58), (0.80, 0.20, 0.08), furnace, bevel=0.0)
        m.box((s * 3.32, -0.9, 0.2), (0.5, 2.4, 0.9), ram, bevel=0.10)
        engine(m, p, s * 1.15, -3.55, 0.0, 0.52, light_mat("jet", (255, 120, 20), 6.0))
    m.greeble((-1.5, -2.5, 1.5, -0.2), 0.93, 14, [p["steel"], p["dark"], p["black"]], seed=9, size=(0.14, 0.40), height=(0.06, 0.22))


def thief(m, p, fit):
    """A little pump with a stolen tank on its back, twice too big for it, and a reel of hose at its nose."""
    skin = plating("skin", (120, 44, 96), panel=0.6, metallic=0.35, wear=1.2)
    tank = plating("tank", (196, 184, 166), panel=0.8, metallic=0.55, wear=1.3)
    fuel = light_mat("fuel", (255, 150, 20), 2.4)
    m.loft([(1.55, 0, 0.0, 0.34, 0.24, 0.20, 2.6), (1.10, 0, 0.02, 0.62, 0.40, 0.28, 3.0), (-0.40, 0, 0.0, 0.74, 0.36, 0.30, 3.2),
            (-1.60, 0, 0.0, 0.50, 0.30, 0.26, 3.2)], skin)
    # The tank, strapped on, with a gauge down its middle.
    m.lathe([(-1.55, 0.0), (-1.50, 0.42), (-1.20, 0.80), (0.10, 0.80), (0.42, 0.42), (0.46, 0.0)], tank, at=(0, 0, 0.52), n=40)
    for y in (-1.05, -0.05):
        m.lathe([(y - 0.09, 0.79), (y - 0.09, 0.88), (y + 0.09, 0.88), (y + 0.09, 0.79)], p["dark"], at=(0, 0, 0.52), n=40)
    m.box((0, -0.55, 1.32), (0.20, 0.66, 0.10), fuel, bevel=0.02)
    # The reel at the nose, the hose wound round it.
    m.lathe([(-0.30, 0.0), (-0.30, 0.46), (-0.20, 0.46), (-0.20, 0.32), (0.20, 0.32), (0.20, 0.46), (0.30, 0.46), (0.30, 0.0)], p["steel"], axis="X",
            at=(0, 1.35, 0.34), n=32)
    m.lathe([(-0.18, 0.33), (-0.10, 0.42), (0.0, 0.42), (0.10, 0.42), (0.18, 0.33)], fuel, axis="X", at=(0, 1.35, 0.34), n=32)
    for s in (-1, 1):
        m.plate([(s * a, b) for a, b in [(0.60, 0.70), (1.80, 0.95), (1.95, 0.50), (1.50, -0.80), (0.62, -0.90)]], skin, thick=0.24, bevel=0.05)
        m.plate([(s * a, b) for a, b in [(1.52, 0.90), (1.80, 0.95), (1.95, 0.50), (1.72, -0.16)]], p["dark"], thick=0.32, bevel=0.03)
        sight(m, p, (s * 0.52, 0.72, 0.40), 0.17, p["red"], p["lens"], tilt=-20)
        engine(m, p, s * 0.98, -1.25, 0.0, 0.34, light_mat("jet", (255, 120, 20), 6.0))


def turn(ob, angle, to):
    """Turns a part that was made at the middle and moves it to where it goes."""
    ob.rotation_euler = (0, 0, math.radians(-angle))
    ob.location = to


KINDS = dict(drone=drone, dart=dart, tank=tank, splitter=splitter, sower=sower, mine=mine, warden=warden, lancer=lancer,
             raider=raider, breaker=breaker, thief=thief)


def build(kind, fit=None):
    m = Model(kind)
    KINDS[kind](m, parts(), fit)
    if kind == "breaker":
        m.size = 1.2  # to the size of its hit circle
    return m
