"""What there is to shoot at in the tryouts and at Kane's show: Wren's painted targets, and the lights and
grandstands of the Victory Lap."""

import math
import random

from kit import Model, glass, light_mat, metal, plating


def target(face=False):
    """A round hatch off some wreck, still with a bit of its frame, and a target painted on it by hand."""
    m = Model("target")
    scrap = plating("scrap", (96, 92, 90), panel=0.5, metallic=0.4, grime=2.2)
    red = plating("red", (196, 30, 26), panel=9.0, metallic=0.0, roughness=0.7, wear=1.4)
    white = plating("white", (222, 216, 200), panel=9.0, metallic=0.0, roughness=0.7, wear=1.4)
    steel = metal("steel", (120, 118, 116))
    black = plating("black", (26, 24, 26), panel=9.0, metallic=0.0, roughness=0.8, wear=0.3)
    lamp = light_mat("lamp", (255, 150, 40), 3.0)
    m.lathe([(-0.22, 0.0), (-0.22, 1.72), (-0.05, 1.86), (0.14, 1.78), (0.18, 1.66), (0.18, 0.0)], scrap, axis="Z", n=56)
    for outer, height, paint in ((1.60, 0.215, white), (1.24, 0.23, red), (0.88, 0.245, white), (0.50, 0.26, red)):
        m.lathe([(height - 0.05, outer), (height, outer - 0.02), (height, 0.0)], paint, axis="Z", n=56)
    for k in range(8):
        a = math.radians(45 * k + 11)
        m.lathe([(0.10, 0.09), (0.24, 0.08), (0.26, 0.0)], steel, axis="Z", at=(math.cos(a) * 1.70, math.sin(a) * 1.70, 0.0), n=12)
    m.box((1.30, 1.36, -0.02), (0.95, 0.42, 0.20), scrap, rot=(0, 0, 40), bevel=0.04)
    m.box((-1.45, -1.18, -0.02), (0.80, 0.34, 0.16), steel, rot=(0, 0, 60), bevel=0.03)
    m.ball((1.62, 1.62, 0.10), (0.13, 0.13, 0.13), lamp)
    if face:
        for x in (-0.36, 0.36):
            m.ball((x, 0.34, 0.27), (0.13, 0.19, 0.06), black)
        m.pipe([(-0.62, -0.28, 0.29), (-0.32, -0.60, 0.30), (0.32, -0.60, 0.30), (0.62, -0.28, 0.29)], 0.075, black)
    return m


def light():
    """A lamp as big as a van in a gold cradle, on a floating stand with Kane's K on it."""
    m = Model("light")
    crimson = plating("crimson", (132, 20, 34), panel=0.8, metallic=0.4)
    gold = plating("gold", (236, 172, 66), panel=9.0, metallic=0.8, roughness=0.26, wear=0.3, grime=0.5)
    dark = plating("dark", (40, 40, 48), panel=0.5, roughness=0.5)
    steel = metal("steel", (120, 122, 130))
    bulb = light_mat("bulb", (255, 232, 170), 9.0)
    red = light_mat("red", (255, 30, 24), 4.0)
    m.lathe([(-0.55, 0.0), (-0.55, 1.95), (-0.25, 2.30), (0.0, 2.25), (0.10, 1.90), (0.10, 0.0)], crimson, axis="Z", n=8, smooth=False)
    m.lathe([(-0.02, 2.02), (0.18, 1.98), (0.18, 1.72), (0.08, 1.70)], gold, axis="Z", n=48)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        m.box((math.cos(a) * 2.05, math.sin(a) * 2.05, 0.0), (0.62, 0.62, 0.42), dark, rot=(0, 0, 45), bevel=0.06)
        m.ball((math.cos(a) * 2.05, math.sin(a) * 2.05, 0.26), (0.14, 0.14, 0.12), red)
    m.both(lambda s: m.box((s * 1.42, 0, 0.75), (0.28, 0.95, 1.30), gold, bevel=0.06))
    m.lathe([(0.30, 0.55), (0.55, 1.10), (1.35, 1.24), (1.48, 1.30), (1.62, 1.26), (1.62, 1.12), (1.40, 1.04)], dark, axis="Z", n=48)
    m.lathe([(1.40, 1.06), (1.46, 0.6), (1.50, 0.0)], bulb, axis="Z", n=48)
    for x in (-0.55, 0.0, 0.55):
        m.box((x, 0, 1.64), (0.07, 2.30, 0.07), steel, bevel=0.01)
    return m


def stand(side=1, people=(40, 24)):
    """A length of grandstand down one side of the lane: rows of seats that rise away from it, full. It ends
    flush at both ends, so that lengths follow each other. `people` is how finely those in the seats are made."""
    m = Model("stand")
    r = random.Random(7)
    crimson = plating("crimson", (92, 18, 30), panel=0.8, metallic=0.3, grime=1.2)
    deck = plating("deck", (46, 42, 52), panel=0.6, metallic=0.3, grime=1.4)
    gold = plating("gold", (206, 148, 54), panel=9.0, metallic=0.75, roughness=0.3, wear=0.4)
    lamp = light_mat("lamp", (255, 190, 90), 4.0)
    crowd = [plating("c%d" % k, c, panel=9.0, metallic=0.0, roughness=0.9, wear=0.0, grime=0.2)
             for k, c in enumerate(((176, 150, 120), (92, 116, 150), (170, 74, 60), (110, 138, 92), (196, 176, 90), (128, 96, 140)))]
    long = 15.0
    for k in range(5):  # the steps, the lowest by the lane
        x = side * (0.6 + 1.42 * k) - side * 3.6
        m.box((x, 0, -0.8 + 0.30 * k), (1.44, long, 0.5 + 0.30 * k), deck if k % 2 else crimson, bevel=0.0)
        y = -long / 2 + 0.30
        while y < long / 2 - 0.15:
            if r.random() < 0.86 and abs(y) > 0.55:
                body = r.choice(crowd)
                dx = r.uniform(-0.12, 0.12)
                m.ball((x + dx, y, -0.28 + 0.45 * k), (0.23, 0.21, 0.24), body, segments=people)
                m.ball((x + dx - side * 0.05, y, 0.0 + 0.45 * k), (0.14, 0.14, 0.14), crowd[0], segments=people)
            y += 0.56
    m.box((-side * 3.78, 0, -0.1), (0.30, long, 0.55), gold, bevel=0.0)  # the rail along the lane
    for k in range(6):
        m.ball((-side * 3.78, -long / 2 + long * (k + 0.5) / 6, 0.26), (0.17, 0.17, 0.14), lamp)
    m.box((0, 0, 0.55), (7.4, 0.42, 1.9), crimson, bevel=0.0)  # the stairs between two blocks
    m.box((0, 0, 1.56), (7.4, 0.10, 0.10), gold, bevel=0.0)
    return m


def build(kind, **kw):
    return dict(target=target, light=light, stand=stand)[kind](**kw)
