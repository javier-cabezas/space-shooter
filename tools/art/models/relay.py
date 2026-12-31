"""The relay of Blackout: a machine from the war as wide as the field, in the navy's slate and dull orange, with the
plate that said who built it taken off. Its body, one for each act, its guns, fuses and sockets, the plates of the ring
round its core, the core with its lids, and the locks."""

import math

from kit import Model, glass, light_mat, metal, plating

PER = 10.0  # game units in one of a model's


def paints():
    return dict(
        slate=plating("slate", (74, 86, 104), panel=1.7, metallic=0.45, wear=0.9, grime=1.5),
        deep=plating("deep", (44, 52, 66), panel=1.1, metallic=0.4, wear=0.7, grime=1.5),
        dark=plating("dark", (24, 27, 34), panel=0.7, roughness=0.55),
        orange=plating("orange", (176, 88, 34), panel=1.4, metallic=0.25, wear=1.1, grime=1.5),
        steel=metal("steel", (120, 126, 138)),
        brass=metal("brass", (178, 138, 70)),
        black=metal("black", (18, 19, 24), roughness=0.6),
        glow=light_mat("glow", (150, 220, 255), 6.0),
        white=light_mat("white", (235, 245, 255), 9.0),
        dim=light_mat("dim", (120, 150, 190), 1.4),
        tube=glass("tube", (150, 190, 215), glow=0.9))


# The middle of each body's picture on the field, in game units (relay.cpp draws them there).
MIDDLE = dict(fuses=(300, 155), ring=(300, 235), core=(300, 165))


def at(x, y, stage):
    mx, my = MIDDLE[stage]
    return (x - mx) / PER, (my - y) / PER


def bolts(m, p, points, z, size=0.11):
    for x, y in points:
        m.lathe([(0.0, size), (0.10, size), (0.10, 0.0)], p["steel"], axis="Z", at=(x, y, z), n=6)


def body(stage):
    """The hull that everything stands on. It goes off both sides of the screen."""
    m = Model("relay_" + stage)
    p = paints()
    low = dict(fuses=345, ring=280, core=355)[stage]
    x0, top = at(-20, -70, stage)
    x1, bottom = at(620, low, stage)
    mid = (top + bottom) / 2
    m.box((0, mid, -1.1), (x1 - x0, top - bottom, 1.4), p["deep"], bevel=0.25)
    # Slabs of armour with trenches between them, the same on both sides.
    rows = [(60, 62), (124, 50)] if stage == "ring" else [(60, 62), (124, 50), (268, 44), (-6, 60)]
    for i, (y, h) in enumerate(rows):
        for k in range(6):
            x = 50 + 100 * k
            if stage != "fuses" and k in (2, 3) and y > 60:
                continue
            cx, cy = at(x, y, stage)
            m.box((cx, cy, -0.30), (94 / PER, h / PER, 0.5 - 0.1 * i), p["slate"], bevel=0.14)
            if (k + i) % 3 == 0:
                m.box((cx, cy + h / PER * 0.30, 0.0), (80 / PER, 0.34, 0.12), p["orange"], bevel=0.03)
            m.greeble((cx - 3.2, cy - h / PER * 0.4, cx + 3.2, cy + h / PER * 0.2), -0.05, 7, [p["dark"], p["slate"], p["steel"]], seed=11 * i + k,
                      size=(0.3, 1.2), height=(0.06, 0.22), mirror=False)
    # Bundles of pipe along it.
    for y, r in ((92, 0.24), (97, 0.16), (152, 0.20)):
        a, b = at(-15, y, stage), at(615, y, stage)
        m.pipe([(a[0], a[1], -0.05), (b[0], b[1], -0.05)], r, p["steel"] if r > 0.2 else p["brass"])
    for s in (-1, 1):
        for y in (60, 124, 200, 268, 320):
            if y < low - 20 and not (stage == "ring" and y > 200):
                cx, cy = at(300 + s * 296, y, stage)
                m.box((cx, cy, 0.05), (1.0, 2.6, 0.9), p["orange"], bevel=0.10)
                m.ball((cx - s * 0.72, cy, 0.25), 0.16, p["dim"])
    # Where the maker's plate was: four holes for its screws, and the paint under it is still clean.
    cx, cy = at(300, 58, stage)
    m.box((cx, cy, 0.05), (9.5, 2.8, 0.36), p["dark"], bevel=0.05)
    m.box((cx, cy, 0.20), (8.9, 2.2, 0.10), plating("clean", (104, 118, 140), panel=30.0, metallic=0.4, wear=0.05, grime=0.05), bevel=0.02)
    for sx in (-4.1, 4.1):
        for sy in (-0.8, 0.8):
            m.lathe([(0.0, 0.15), (0.05, 0.15), (0.05, 0.0)], p["black"], axis="Z", at=(cx + sx, cy + sy, 0.24), n=16)
    if stage == "fuses":
        for i in range(6):  # a turntable under each gun
            cx, cy = at(60 + 96 * i, 215, stage)
            m.lathe([(-0.4, 0.0), (-0.4, 2.9), (0.0, 2.7), (0.0, 2.1), (-0.1, 2.0), (-0.1, 0.0)], p["dark"], axis="Z", at=(cx, cy, 0), n=56)
            m.lathe([(-0.02, 2.2), (0.08, 2.2), (0.08, 2.5), (-0.02, 2.5), (-0.02, 2.2)], p["brass"], axis="Z", at=(cx, cy, 0), n=56)
        a, b = at(0, 312, stage), at(600, 312, stage)
        m.box(((a[0] + b[0]) / 2, a[1], -0.20), (b[0] - a[0] + 3, 4.0, 0.6), p["slate"], bevel=0.12)
        m.box(((a[0] + b[0]) / 2, a[1] - 2.15, -0.10), (b[0] - a[0] + 3, 0.36, 0.6), p["orange"], bevel=0.05)
    elif stage == "ring":
        cx, cy = at(300, 300, stage)
        m.lathe([(-1.8, 0.0), (-1.8, 17.5), (-0.6, 17.7), (0.10, 17.3), (0.10, 16.5), (-0.30, 16.2), (-0.35, 0.0)], p["deep"], axis="Z", at=(cx, cy, 0), n=128)
        for r, w in ((16.9, 0.16), (12.1, 0.10), (6.2, 0.10)):
            z = 0.10 if r > 14 else -0.34
            m.lathe([(z, r - w), (z + 0.10, r - w), (z + 0.10, r + w), (z, r + w), (z, r - w)], p["brass"], axis="Z", at=(cx, cy, 0), n=128)
        for k in range(24):
            a = math.tau * k / 24
            r = 16.95
            m.box((cx + r * math.cos(a), cy + r * math.sin(a), 0.16), (0.5, 1.5, 0.3), p["orange"] if k % 4 == 0 else p["slate"], rot=(0, 0, math.degrees(a)), bevel=0.05)
        for k in range(12):  # the floor of the well
            a = math.tau * (k + 0.5) / 12
            for r in (4.6, 9.2, 14.2):
                m.box((cx + r * math.cos(a), cy + r * math.sin(a), -0.36), (2.6, 0.18 * r, 0.2), p["dark"] if (k + int(r)) % 2 else p["deep"], rot=(0, 0, math.degrees(a)), bevel=0.06)
    else:
        cx, cy = at(300, 225, stage)
        m.lathe([(-0.8, 0.0), (-0.8, 7.4), (0.2, 7.2), (0.45, 6.4), (0.45, 4.6), (0.1, 4.2), (-0.6, 4.0), (-0.6, 0.0)], p["slate"], axis="Z", at=(cx, cy, 0), n=96)
        for k in range(12):
            a = math.tau * k / 12
            m.box((cx + 5.5 * math.cos(a), cy + 5.5 * math.sin(a), 0.5), (1.3, 0.7, 0.35), p["orange"] if k % 3 == 0 else p["dark"], rot=(0, 0, math.degrees(a)), bevel=0.06)
        for i in range(3):  # the rail that each lock slides on, and the bolt from it to the core
            lx, ly = at(110 + 190 * i, 325, stage)
            for dy in (-0.9, 0.9):
                m.pipe([(lx - 8.6, ly + dy, 0.0), (lx + 8.6, ly + dy, 0.0)], 0.16, p["steel"])
            m.box((lx, ly, -0.35), (17.6, 3.6, 0.5), p["dark"], bevel=0.10)
            for s in (-1, 1):
                m.box((lx + s * 8.6, ly, 0.0), (0.5, 3.0, 0.7), p["orange"], bevel=0.06)
    return m


def gun():
    """Two long barrels on a turret with a visor. Nose up."""
    m = Model("relay_gun")
    p = paints()
    m.lathe([(-0.3, 0.0), (-0.3, 1.75), (0.25, 1.70), (0.75, 1.30), (0.85, 0.0)], p["slate"], axis="Z", n=48)
    m.box((0, 0.55, 0.45), (2.3, 1.7, 0.8), p["slate"], bevel=0.16)
    m.box((0, 1.35, 0.72), (1.5, 0.20, 0.24), p["dim"], bevel=0.03)
    m.box((0, -1.1, 0.5), (1.5, 0.8, 0.7), p["orange"], bevel=0.10)
    for s in (-1, 1):
        m.lathe([(0.9, 0.0), (0.9, 0.24), (2.0, 0.22), (2.0, 0.17), (3.1, 0.16), (3.1, 0.26), (3.5, 0.26), (3.5, 0.0)], p["steel"], at=(s * 0.58, 0, 0.45), n=24)
        m.box((s * 1.45, 0.0, 0.35), (0.42, 1.6, 0.6), p["dark"], bevel=0.08)
    m.greeble((-0.8, -0.7, 0.8, 0.2), 0.84, 5, [p["dark"], p["steel"]], seed=4, size=(0.14, 0.4), height=(0.04, 0.1))
    return m


def wreck():
    """What is left on the turntable."""
    m = Model("relay_gun_wreck")
    p = paints()
    char = metal("char", (26, 24, 24), roughness=0.85)
    ember = light_mat("ember", (255, 110, 40), 3.0)
    m.lathe([(-0.3, 0.0), (-0.3, 1.75), (0.20, 1.55), (0.10, 1.1), (-0.05, 0.0)], char, axis="Z", n=40)
    for x, y, r, w in ((0.5, 0.4, 30, 1.2), (-0.7, -0.2, -50, 1.0), (0.1, -0.8, 12, 0.9), (-0.3, 0.8, 70, 0.7)):
        m.box((x, y, 0.3), (w, 0.45, 0.22), p["deep"], rot=(18, 24, r), bevel=0.03)
    m.lathe([(0.0, 0.0), (0.0, 0.2), (1.9, 0.17), (1.9, 0.0)], char, at=(0.8, 0.2, 0.35), rot=(0, 0, -48), n=16)
    for x, y in ((0.0, 0.1), (-0.5, 0.35), (0.35, -0.4)):
        m.ball((x, y, 0.14), 0.12, ember)
    return m


def fuse(live=True):
    """A glass tube in its clamps with the power showing in it, white for the game to tint, or the empty socket."""
    m = Model("relay_fuse")
    p = paints()
    m.box((0, 0, -0.2), (2.7, 3.2, 0.5), p["dark"], bevel=0.14)
    for s in (-1, 1):
        m.box((0, s * 1.25, 0.15), (2.0, 0.55, 0.7), p["steel"], bevel=0.10)
        for x in (-1.1, 1.1):
            m.lathe([(0.0, 0.13), (0.12, 0.13), (0.12, 0.0)], p["brass"], axis="Z", at=(x, s * 0.75, 0.05), n=6)
    if live:
        m.lathe([(-1.05, 0.0), (-1.05, 0.72), (1.05, 0.72), (1.05, 0.0)], p["glow"], at=(0, 0, 0.55), n=40)
        m.lathe([(-0.9, 0.0), (-0.9, 0.22), (0.9, 0.22), (0.9, 0.0)], p["white"], at=(0, 0, 1.25), n=20)
        for y in (-1.0, 0.0, 1.0):
            m.lathe([(y - 0.10, 0.72), (y - 0.10, 0.84), (y + 0.10, 0.84), (y + 0.10, 0.72), (y - 0.10, 0.72)], p["steel"], at=(0, 0, 0.55), n=40)
    else:
        m.box((0, 0, 0.0), (1.1, 1.7, 0.2), p["black"], bevel=0.05)
        for s in (-1, 1):
            m.box((0, s * 0.72, 0.18), (0.5, 0.35, 0.25), p["brass"], bevel=0.03)
    return m


def ring_plate(radius, places):
    """One plate of a ring, in the first place clockwise from the top, with the ring's middle in the middle."""
    m = Model("relay_plate")
    p = paints()
    half = 11.0 / PER
    r = radius / PER
    a0, a1 = 0.015, math.tau / places - 0.015
    steps = 14
    turn = [a0 + (a1 - a0) * k / steps for k in range(steps + 1)]
    outline = [((r + half) * math.sin(a), (r + half) * math.cos(a)) for a in turn] + [((r - half) * math.sin(a), (r - half) * math.cos(a)) for a in reversed(turn)]
    m.plate(outline, p["slate"], z=0.0, thick=0.9, bevel=0.12)
    inset = 0.26
    turn = [a0 + 0.07 + (a1 - a0 - 0.14) * k / steps for k in range(steps + 1)]
    outline = [((r + inset) * math.sin(a), (r + inset) * math.cos(a)) for a in turn] + [((r - inset) * math.sin(a), (r - inset) * math.cos(a)) for a in reversed(turn)]
    m.plate(outline, p["dim"], z=0.50, thick=0.12, bevel=0.02)
    for a in (a0 + 0.05, a1 - 0.05):
        m.box(((r) * math.sin(a), (r) * math.cos(a), 0.35), (0.55, 2 * half + 0.14, 0.6), p["orange"], rot=(0, 0, -math.degrees(a)), bevel=0.06)
    return m


def core():
    """A reactor under glass, with three coils round it."""
    m = Model("relay_core")
    p = paints()
    m.lathe([(-0.5, 0.0), (-0.5, 3.0), (0.1, 2.9), (0.3, 2.5), (0.0, 2.3), (0.0, 0.0)], p["dark"], axis="Z", n=72)
    m.ball((0, 0, 0.05), (2.15, 2.15, 1.0), p["glow"])
    m.ball((0, 0, 0.75), (0.95, 0.95, 0.6), p["white"])
    for k in range(6):
        a = math.tau * k / 6
        c, s = math.cos(a), math.sin(a)
        m.pipe([(2.4 * c, 2.4 * s, 0.3), (1.8 * c, 1.8 * s, 1.05), (1.0 * c, 1.0 * s, 1.35)], 0.16, p["steel"])
    m.lathe([(1.25, 0.86), (1.25, 1.14), (1.45, 1.14), (1.45, 0.86), (1.25, 0.86)], p["orange"], axis="Z", n=48)
    return m


def lid(side):
    """Half of what closes over the core."""
    m = Model("relay_lid")
    p = paints()
    steps = 20
    arc = [(-90 + 180 * k / steps) for k in range(steps + 1)]
    outline = [(side * 2.95 * math.cos(math.radians(a)), 2.95 * math.sin(math.radians(a))) for a in arc]
    if side < 0:
        outline.reverse()
    m.plate(outline, p["slate"], z=0.5, thick=0.7, bevel=0.10)
    for y in (-1.6, 0.0, 1.6):
        m.box((side * 1.1, y, 0.92), (1.5, 0.34, 0.16), p["orange"], bevel=0.04)
    m.box((side * 0.16, 0, 0.92), (0.24, 5.2, 0.2), p["steel"], bevel=0.04)
    return m


def lock(broken=False):
    """A drum with a bolt through it, on its sledge."""
    m = Model("relay_lock")
    p = paints()
    m.box((0, 0, -0.1), (4.2, 3.2, 0.5), p["dark"], bevel=0.12)
    m.lathe([(-0.1, 0.0), (-0.1, 1.95), (0.5, 1.85), (0.75, 1.5), (0.75, 0.0)], p["slate"] if not broken else p["black"], axis="Z", n=56)
    if broken:
        for k in range(5):
            a = math.tau * k / 5 + 0.4
            m.box((1.15 * math.cos(a), 1.15 * math.sin(a), 0.85), (0.9, 0.5, 0.18), p["deep"], rot=(24, 10, math.degrees(a)), bevel=0.03)
        m.ball((0.1, 0, 0.75), 0.34, light_mat("ember", (255, 120, 40), 3.0))
        return m
    m.lathe([(0.72, 1.05), (0.72, 1.40), (0.90, 1.40), (0.90, 1.05), (0.72, 1.05)], p["orange"], axis="Z", n=56)
    m.ball((0, 0, 0.72), (0.86, 0.86, 0.42), p["glow"])
    for a in (45, 135):
        m.box((0, 0, 1.06), (2.5, 0.22, 0.14), p["steel"], rot=(0, 0, a), bevel=0.03)
    for s in (-1, 1):
        m.box((s * 1.95, 0, 0.35), (0.6, 1.3, 0.6), p["steel"], bevel=0.08)
    return m


def build(kind, **kw):
    return dict(body=body, gun=gun, wreck=wreck, fuse=fuse, plate=ring_plate, core=core, lid=lid, lock=lock)[kind](**kw)
