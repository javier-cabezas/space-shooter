"""Pieces that fly off: of the enemies' hulls, of an asteroid, and of a recorder's casing."""

import random

from kit import Model, _Graph, metal, plating, rgb


def _rock():
    g = _Graph("rock")
    noise = g.node("ShaderNodeTexNoise", {"Scale": 3.0, "Detail": 8.0, "Roughness": 0.7}).outputs[0]
    colour = g.mix(g.ramp(noise, 0.35, 0.65), rgb(66, 58, 54), rgb(142, 126, 112))
    bump = g.node("ShaderNodeBump", {"Strength": 0.9, "Distance": 0.12, "Height": noise}).outputs[0]
    bsdf = g.node("ShaderNodeBsdfPrincipled", {"Base Color": colour, "Roughness": 0.92, "Normal": bump})
    g.nt.links.new(bsdf.outputs[0], g.node("ShaderNodeOutputMaterial").inputs[0])
    return g.mat


def build(piece):
    m = Model(piece)
    dark = metal("dark", (52, 50, 58), roughness=0.5)
    steel = metal("steel", (120, 120, 128))
    if piece == "plate":  # a torn sheet of a red hull with a rib under it
        red = plating("red", (150, 34, 28), panel=0.5, metallic=0.4, wear=1.3)
        m.plate([(-0.52, -0.30), (-0.20, -0.52), (0.10, -0.36), (0.50, -0.42), (0.38, 0.06), (0.56, 0.34), (0.06, 0.30), (-0.22, 0.56), (-0.40, 0.18)],
                red, thick=0.10, lift=lambda x, y: 0.22 * x * x)
        m.box((0.0, -0.02, -0.09), (0.80, 0.10, 0.10), dark)
    elif piece == "wing":  # the tip of a green wing
        green = plating("green", (44, 104, 78), panel=0.5, metallic=0.4, wear=1.3)
        m.plate([(-0.24, -0.62), (0.22, -0.48), (0.16, 0.10), (0.02, 0.66), (-0.12, 0.24), (-0.30, 0.02)], green, thick=0.12)
        m.box((-0.05, -0.50, 0.0), (0.34, 0.12, 0.18), dark)
    elif piece == "strut":  # a bent frame with a pipe
        m.box((0, 0, 0), (0.16, 1.10, 0.16), steel)
        m.box((0.18, 0.34, 0.0), (0.46, 0.14, 0.14), steel, rot=(0, 0, 28))
        m.pipe([(-0.16, -0.50, 0.05), (-0.18, 0.0, 0.10), (-0.30, 0.42, 0.0)], 0.05, dark)
    elif piece == "shard":  # a third of a casing, bent
        white = plating("white", (214, 208, 198), panel=0.9, metallic=0.2, roughness=0.4, wear=0.9, grime=1.0)
        m.plate([(-0.56, 0.30), (-0.30, 0.52), (0.08, 0.58), (0.42, 0.46), (0.52, 0.32), (0.18, 0.02), (0.10, -0.46), (-0.12, -0.10)],
                white, thick=0.09, lift=lambda x, y: 0.35 * max(y, 0.0) ** 2)
    else:
        rng = random.Random(4)
        stone = m.ball((0, 0, 0), (0.56, 0.44, 0.40), _rock())
        for v in stone.data.vertices:
            v.co *= 1.0 + 0.16 * (rng.random() - 0.5)
        flat = stone.modifiers.new("facets", "DECIMATE")
        flat.ratio = 0.10
        stone.data.shade_flat()
    return m
