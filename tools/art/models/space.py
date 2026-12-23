"""What is far behind the action: planets, asteroids, a gas giant's ring, a comet and a supernova.

A planet is a map of its whole surface, twice as wide as tall, which the game wraps round a sphere and
turns (Renderer::draw_planet). The map carries the colours and the light on its hills, which comes from the
west and north on all of it, as the sun does in the game; day and night are the game's.
"""

import math
import random

import kit
from kit import bmesh, bpy, rgb, Matrix, Model, Vector


# ---------------------------------------------------------------- maps


class _Map(kit._Graph):
    """A material on a flat map that is worked out on the sphere, so nothing is stretched at the poles."""

    def __init__(self, name):
        super().__init__(name)
        uv = self.node("ShaderNodeSeparateXYZ", {0: self.node("ShaderNodeTexCoord").outputs["UV"]})
        self.lon = self.math("MULTIPLY", self.math("SUBTRACT", uv.outputs[0], 0.5), 2 * math.pi)
        self.lat = self.math("MULTIPLY", self.math("SUBTRACT", uv.outputs[1], 0.5), math.pi)
        c = self.math("COSINE", self.lat)
        self.p = self.xyz(self.math("MULTIPLY", c, self.math("SINE", self.lon)), self.math("SINE", self.lat),
                          self.math("MULTIPLY", c, self.math("COSINE", self.lon)))

    def xyz(self, x, y, z):
        return self.node("ShaderNodeCombineXYZ", {0: x, 1: y, 2: z}).outputs[0]

    def scaled(self, p, s):
        return self.node("ShaderNodeMapping", {"Vector": p, "Scale": s}).outputs[0]

    def noise(self, scale, detail=8.0, rough=0.6, p=None, at=(0, 0, 0), kind="FBM", distort=0.0, lac=2.0):
        v = self.node("ShaderNodeMapping", {"Vector": p or self.p, "Location": at}).outputs[0]
        return self.node("ShaderNodeTexNoise", {"Vector": v, "Scale": scale, "Detail": detail, "Roughness": rough, "Lacunarity": lac,
                                                "Distortion": distort}, noise_type=kind, normalize=True).outputs

    def warped(self, scale, amount, detail=4.0, p=None):
        """The sphere with every point pushed about, for swirls."""
        p = p or self.p
        push = self.node("ShaderNodeVectorMath", operation="SUBTRACT")
        self.set(push.inputs[0], self.noise(scale, detail, p=p)["Color"])
        push.inputs[1].default_value = (0.5, 0.5, 0.5)
        out = self.node("ShaderNodeVectorMath", operation="MULTIPLY_ADD")
        self.set(out.inputs[0], push.outputs[0])
        out.inputs[1].default_value = (amount,) * 3
        self.set(out.inputs[2], p)
        return out.outputs[0]

    def cracks(self, scale, width, p):
        """1 on the borders between cells, 0 a `width` away from them."""
        v = self.node("ShaderNodeTexVoronoi", {"Vector": p, "Scale": scale}, feature="DISTANCE_TO_EDGE")
        return self.ramp(v.outputs["Distance"], width, 0.0)

    def craters(self, scale, at=(0, 0, 0)):
        """The height of a field of craters: bowls with raised rims, all sizes up to what fits a cell."""
        v = self.node("ShaderNodeMapping", {"Vector": self.warped(9.0, 0.02), "Location": at}).outputs[0]
        cell = self.node("ShaderNodeTexVoronoi", {"Vector": v, "Scale": scale, "Randomness": 0.9}, feature="F1")
        rnd = self.node("ShaderNodeSeparateColor", {0: cell.outputs["Color"]}).outputs[0]
        size = self.math("ADD", 0.06, self.math("MULTIPLY", self.math("POWER", rnd, 2.5), 0.30))
        d = self.math("DIVIDE", cell.outputs["Distance"], size)
        bowl = self.math("MINIMUM", self.math("SUBTRACT", self.math("MULTIPLY", d, d), 1.0), 0.0)
        off = self.math("MULTIPLY", self.math("SUBTRACT", d, 1.05), 4.5)
        rim = self.math("EXPONENT", self.math("MULTIPLY", self.math("MULTIPLY", off, off), -1.0))
        return self.math("MULTIPLY", self.math("ADD", bowl, self.math("MULTIPLY", rim, 0.55)), size)

    def colours(self, fac, *stops):
        n = self.node("ShaderNodeValToRGB", {0: fac})
        els = n.color_ramp.elements
        for i, (at, c) in enumerate(stops):
            e = els[i] if i < 2 else els.new(at)
            e.position, e.color = at, rgb(*c)
        return n.outputs[0]

    def total(self, *terms):
        out = 0.0
        for value, weight in terms:
            out = self.math("ADD", out, self.math("MULTIPLY", value, weight))
        return out

    def ground(self, colour, height, strength):
        bump = self.node("ShaderNodeBump", {"Strength": 1.0, "Distance": strength, "Height": height}).outputs[0]
        self.end(self.node("ShaderNodeBsdfDiffuse", {"Color": colour, "Normal": bump}))

    def glow(self, colour):
        self.end(self.node("ShaderNodeEmission", {"Color": colour, "Strength": 1.0}))

    def end(self, shader):
        self.set(self.node("ShaderNodeOutputMaterial").inputs[0], shader.outputs[0])
        bpy.ops.mesh.primitive_plane_add(size=1.0)
        flat = bpy.context.object
        flat.scale = (2 * math.pi, math.pi, 1.0)  # as many units as the sphere has radians
        flat.data.materials.append(self.mat)


def gas():
    g = _Map("gas")
    # Bands that run round it, torn where they meet, with small storms along them.
    p = g.warped(2.6, 0.13, detail=2.0)
    p = g.warped(7.0, 0.075, detail=3.0, p=p)
    band = g.noise(1.0, 3.0, 0.55, p=g.scaled(p, (0.30, 6.0, 0.30)))["Fac"]
    fine = g.noise(1.0, 4.0, 0.5, p=g.scaled(p, (1.6, 22.0, 1.6)))["Fac"]
    t = g.total((band, 0.95), (fine, 0.25))
    colour = g.colours(g.ramp(t, 0.38, 0.82), (0.0, (92, 50, 30)), (1.0, (238, 220, 190)), (0.22, (150, 90, 54)), (0.40, (206, 160, 112)),
                       (0.55, (226, 196, 152)), (0.68, (178, 118, 76)), (0.82, (232, 208, 172)))
    # The great storm, an oval that everything is wound round.
    x = g.math("MULTIPLY", g.math("SUBTRACT", g.lon, 0.7), 2.6)
    y = g.math("MULTIPLY", g.math("ADD", g.lat, 0.36), 5.6)
    wob = g.math("MULTIPLY", g.math("SUBTRACT", g.noise(7.0, 5.0)["Fac"], 0.5), 0.35)
    r = g.math("ADD", g.math("SQRT", g.math("ADD", g.math("MULTIPLY", x, x), g.math("MULTIPLY", y, y))), wob)
    whorl = g.math("SINE", g.math("ADD", g.math("MULTIPLY", r, 21.0), g.math("ARCTAN2", y, x)))
    storm = g.colours(g.ramp(g.math("ADD", r, g.math("MULTIPLY", whorl, 0.07)), 0.0, 1.0), (0.0, (196, 92, 56)), (1.0, (236, 214, 180)),
                      (0.55, (176, 78, 46)), (0.78, (222, 178, 132)))
    colour = g.mix(g.ramp(r, 1.08, 0.86), colour, storm)
    poles = g.ramp(g.math("ABSOLUTE", g.lat), 0.85, 1.4)
    colour = g.mix(g.math("MULTIPLY", poles, 0.75), colour, rgb(96, 92, 96))
    g.ground(colour, 0.0, 0.0)


def _land(g):
    p = g.warped(2.2, 0.35, detail=6.0)
    broad = g.noise(1.15, 14.0, 0.56, p=p, at=(3.1, 1.7, 0.4))["Fac"]
    return g.total((broad, 1.0), (g.noise(7.0, 8.0, 0.6)["Fac"], 0.10))


SHORE = 0.555


def terran():
    g = _Map("terran")
    h = _land(g)
    up = g.ramp(h, SHORE, SHORE + 0.16)  # above the sea
    ridge = g.noise(4.5, 12.0, 0.62, kind="RIDGED_MULTIFRACTAL", p=g.warped(3.0, 0.15))["Fac"]
    peaks = g.math("MULTIPLY", g.ramp(ridge, 0.35, 0.9), g.ramp(up, 0.15, 0.7))
    north = g.math("ABSOLUTE", g.math("ADD", g.lat, g.math("MULTIPLY", g.math("SUBTRACT", g.noise(3.5, 8.0)["Fac"], 0.5), 0.7)))
    wet = g.noise(2.3, 9.0, 0.6, at=(7, 2, 5))["Fac"]
    green = g.colours(g.ramp(g.math("ADD", wet, g.math("MULTIPLY", g.ramp(north, 0.7, 0.25), -0.10)), 0.36, 0.62),
                      (0.0, (190, 156, 104)), (1.0, (28, 66, 30)), (0.35, (148, 134, 78)), (0.6, (70, 98, 44)))
    green = g.mix(g.ramp(north, 0.75, 1.05), green, rgb(108, 106, 84))  # tundra
    green = g.mix(g.math("MULTIPLY", peaks, 0.8), green, rgb(112, 98, 84))
    sea = g.colours(g.ramp(h, SHORE - 0.16, SHORE), (0.0, (6, 22, 58)), (1.0, (44, 128, 146)), (0.6, (10, 42, 92)), (0.9, (22, 78, 120)))
    colour = g.mix(g.ramp(h, SHORE - 0.002, SHORE + 0.004), sea, green)
    snow = g.math("MAXIMUM", g.ramp(north, 1.16, 1.26), g.math("MULTIPLY", g.ramp(peaks, 0.55, 0.8), g.ramp(north, 0.35, 0.8)))
    colour = g.mix(snow, colour, rgb(226, 234, 242))
    height = g.math("ADD", g.math("MULTIPLY", up, 0.5), g.math("MULTIPLY", g.math("MULTIPLY", ridge, up), 0.9))
    g.ground(colour, height, 0.10)


def terran_clouds():
    """White where there is cloud; the game reads it as how solid the cloud is."""
    g = _Map("clouds")
    p = g.warped(1.3, 0.75, detail=3.0)
    p = g.warped(4.0, 0.22, detail=5.0, p=p)
    soft = g.noise(1.0, 12.0, 0.62, p=g.scaled(p, (1.7, 3.0, 1.7)))["Fac"]
    puff = g.noise(9.0, 9.0, 0.66, p=p)["Fac"]
    cover = g.noise(1.4, 3.0, at=(9, 4, 1))["Fac"]
    t = g.total((soft, 1.0), (puff, 0.28), (cover, 0.35))
    g.glow(g.colours(g.ramp(t, 0.80, 1.12), (0.0, (0, 0, 0)), (1.0, (255, 255, 255))))


def terran_glow():
    """The lights of its cities, thick along the shores."""
    g = _Map("cities")
    h = _land(g)
    near = g.math("MULTIPLY", g.ramp(h, SHORE + 0.002, SHORE + 0.012), g.ramp(h, SHORE + 0.13, SHORE + 0.03))
    where = g.ramp(g.noise(5.5, 5.0, at=(1, 8, 3))["Fac"], 0.50, 0.66)
    town = g.node("ShaderNodeTexVoronoi", {"Vector": g.warped(20.0, 0.03), "Scale": 46.0}, feature="F1").outputs["Distance"]
    lit = g.math("MULTIPLY", g.ramp(town, 0.42, 0.05), g.math("MULTIPLY", near, where))
    warm = g.math("MULTIPLY", g.ramp(g.math("ABSOLUTE", g.lat), 1.1, 0.95), lit)
    g.glow(g.mix(warm, (0, 0, 0, 1), rgb(255, 196, 112)))


def ice():
    g = _Map("ice")
    p = g.warped(2.0, 0.28, detail=7.0)
    soft = g.noise(1.6, 10.0, 0.6, p=p)["Fac"]
    ridge = g.noise(5.0, 12.0, 0.65, kind="RIDGED_MULTIFRACTAL", p=p)["Fac"]
    wide = g.math("MULTIPLY", g.cracks(2.1, 0.035, p), g.ramp(g.noise(2.0, 4.0, at=(5, 5, 5))["Fac"], 0.42, 0.56))
    thin = g.math("MULTIPLY", g.cracks(5.5, 0.030, g.warped(3.0, 0.2, p=p)), 0.6)
    crack = g.math("MAXIMUM", wide, thin)
    colour = g.colours(g.ramp(g.total((soft, 0.8), (ridge, 0.25)), 0.34, 0.74), (0.0, (84, 124, 158)), (1.0, (232, 240, 246)),
                       (0.45, (156, 188, 210)), (0.7, (206, 222, 234)))
    colour = g.mix(g.math("MULTIPLY", crack, 0.6), colour, rgb(74, 108, 144))
    height = g.total((soft, 0.5), (ridge, 0.55), (crack, -0.22), (g.craters(7.0), 1.6))
    g.ground(colour, height, 0.09)


def _lava(g):
    p = g.warped(2.4, 0.42, detail=7.0)
    hot = g.ramp(g.noise(1.5, 6.0, at=(2, 9, 4))["Fac"], 0.50, 0.68)
    rivers = g.math("MULTIPLY", g.math("POWER", g.cracks(2.6, 0.075, p), 2.2), hot)
    veins = g.math("MULTIPLY", g.math("POWER", g.cracks(7.5, 0.08, p), 2.8), g.math("MULTIPLY", hot, 0.6))
    return g.math("MAXIMUM", rivers, veins), hot


def volcanic():
    g = _Map("volcanic")
    lava, hot = _lava(g)
    ridge = g.noise(3.8, 13.0, 0.66, kind="RIDGED_MULTIFRACTAL", p=g.warped(2.5, 0.2))["Fac"]
    soft = g.noise(2.2, 10.0, 0.62)["Fac"]
    colour = g.colours(g.ramp(g.total((soft, 0.8), (ridge, 0.3)), 0.36, 0.78), (0.0, (38, 30, 30)), (1.0, (146, 122, 108)),
                       (0.5, (76, 62, 58)))
    colour = g.mix(g.math("MULTIPLY", hot, 0.6), colour, rgb(40, 24, 22))
    colour = g.mix(lava, colour, rgb(60, 14, 6))
    height = g.total((soft, 0.4), (ridge, 0.7), (lava, -0.4), (g.craters(5.0, (4, 4, 4)), 1.6))
    g.ground(colour, height, 0.13)


def volcanic_glow():
    g = _Map("lava")
    lava, _ = _lava(g)
    flicker = g.math("MULTIPLY", lava, g.ramp(g.noise(14.0, 6.0)["Fac"], 0.2, 0.62))
    g.glow(g.colours(flicker, (0.0, (0, 0, 0)), (1.0, (255, 224, 130)), (0.18, (120, 16, 4)), (0.55, (255, 104, 20))))


def moon():
    g = _Map("moon")
    soft = g.noise(1.3, 9.0, 0.58, p=g.warped(1.8, 0.4))["Fac"]
    fine = g.noise(16.0, 10.0, 0.68)["Fac"]
    maria = g.ramp(soft, 0.54, 0.47)
    colour = g.colours(g.ramp(g.total((fine, 0.6), (soft, 0.5)), 0.38, 0.72), (0.0, (112, 108, 106)), (1.0, (196, 190, 184)))
    colour = g.mix(g.math("MULTIPLY", maria, 0.62), colour, rgb(74, 74, 80))
    old = g.math("SUBTRACT", 1.0, g.math("MULTIPLY", maria, 0.7))  # the seas of lava drowned the older craters
    height = g.total((g.craters(2.3), 1.5), (g.math("MULTIPLY", g.craters(5.0, (3, 1, 2)), old), 1.4),
                     (g.math("MULTIPLY", g.craters(11.0, (1, 5, 2)), old), 1.3), (g.math("MULTIPLY", g.craters(24.0, (8, 5, 2)), old), 1.2),
                     (fine, 0.035), (soft, 0.10))
    g.ground(colour, height, 0.42)


def draw_map(kind, width, height, samples):
    """Sets up the map `kind`, a function of this file, seen from straight above."""
    scene = bpy.context.scene
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = 0.0
    scene.cycles.use_denoising = False  # it would smear the craters
    globals()[kind]()
    # Straight from the west and a little north, as steep as leaves flat ground its own colour.
    way = Vector((-0.80, 0.38, 0.75)).normalized()
    kit._sun("light", way, math.pi / way.z, (1, 1, 1), 1.0)
    cam = bpy.data.cameras.new("camera")
    ob = bpy.data.objects.new("camera", cam)
    bpy.context.collection.objects.link(ob)
    cam.type = "ORTHO"
    cam.ortho_scale = 2 * math.pi
    ob.location = (0, 0, 5)
    scene.camera = ob
    scene.render.resolution_x, scene.render.resolution_y = width, height


# ---------------------------------------------------------------- things with a shape


def _rock(name, dark, light, dust=0.6):
    """Bare stone, paler where the edges are worn."""
    g = kit._Graph(name)
    at = g.node("ShaderNodeTexCoord").outputs["Object"]
    soft = g.node("ShaderNodeTexNoise", {"Vector": at, "Scale": 0.9, "Detail": 9.0, "Roughness": 0.65}).outputs[0]
    fine = g.node("ShaderNodeTexNoise", {"Vector": at, "Scale": 5.0, "Detail": 9.0, "Roughness": 0.7}).outputs[0]
    colour = g.mix(g.ramp(g.math("ADD", g.math("MULTIPLY", soft, 0.6), g.math("MULTIPLY", fine, 0.4)), 0.36, 0.64), rgb(*dark), rgb(*light))
    worn = g.ramp(g.node("ShaderNodeNewGeometry").outputs["Pointiness"], 0.50, 0.58)
    colour = g.mix(g.math("MULTIPLY", worn, dust), colour, rgb(*(min(255, c * 1.35) for c in light)))
    bump = g.node("ShaderNodeBump", {"Strength": 0.7, "Distance": 0.10, "Height": fine}).outputs[0]
    bsdf = g.node("ShaderNodeBsdfPrincipled", {"Base Color": colour, "Metallic": 0.0, "Roughness": 0.92, "Normal": bump})
    g.set(g.node("ShaderNodeOutputMaterial").inputs[0], bsdf.outputs[0])
    return g.mat


def _boulder(m, radius, seed, mat, stretch=(1.0, 0.86, 0.9), dents=16, level=6):
    """A lump of rock: a ball pushed out of shape, cut by old collisions and pitted with craters."""
    from mathutils import noise
    rng = random.Random(seed)
    way = lambda: Vector((rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1))).normalized()
    cuts = [(way(), rng.uniform(0.80, 0.93)) for _ in range(9)]
    pits = [(way(), 0.12 + 0.38 * rng.random() ** 2.2) for _ in range(dents)]
    off = Vector((seed * 3.7, seed * 1.3, seed * 2.1))
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=level, radius=1.0)
    for v in bm.verts:
        d = v.co.normalized()
        r = 1.0 + 0.30 * noise.fractal(d * 0.9 + off, 1.0, 2.0, 3)
        for n, far in cuts:  # flat faces, a little rounded where they meet
            facing = d.dot(n)
            if facing > 0.2:
                r = min(r, far / facing + 0.02)
        for n, size in pits:
            x = d.angle(n) / size
            if x < 1.6:
                r += size * (0.26 * (min(x * x, 1.0) - 1.0) + 0.10 * math.exp(-((x - 1.05) * 4.0) ** 2))
        r += 0.05 * noise.fractal(d * 5.0 + off, 0.8, 2.0, 5)
        v.co = Vector([d[i] * r * stretch[i] for i in range(3)])
    # `radius` is the average, whatever was cut off.
    bm.transform(Matrix.Scale(radius * len(bm.verts) / sum(v.co.length for v in bm.verts), 4))
    return m.add(bm, mat, angle=180, name="boulder")


def asteroid(kind="a"):
    m = Model("asteroid")
    if kind == "a":
        _boulder(m, 2.8, 4, _rock("rock", (34, 30, 30), (92, 83, 76)))
    else:
        _boulder(m, 1.75, 11, _rock("rock", (40, 30, 26), (100, 78, 64)), stretch=(0.86, 1.0, 0.82), dents=11, level=5)
    return m


SUN = (-0.58, 0.50, 0.64)  # where the day side of the planets faces (kSun in the renderer)


def gas_ring():
    """The ring of the gas giant, in front of a planet that isn't drawn but hides what is behind it and casts
    its shadow. Its size and lean are those of Renderer::draw_planet."""
    m = Model("ring")
    radius = 8.7
    hidden = m.ball((0, 0, 0), radius, light_off("hidden"))
    hidden.is_holdout = True
    g = kit._Graph("ice")
    at = g.node("ShaderNodeSeparateXYZ", {0: g.node("ShaderNodeTexCoord").outputs["Object"]})
    r = g.math("SQRT", g.math("ADD", g.math("MULTIPLY", at.outputs[0], at.outputs[0]), g.math("MULTIPLY", at.outputs[1], at.outputs[1])))
    line = g.node("ShaderNodeCombineXYZ", {0: r, 1: 0.0, 2: 0.0}).outputs[0]
    broad = g.node("ShaderNodeTexNoise", {"Vector": line, "Scale": 0.9, "Detail": 2.0}).outputs[0]
    thin = g.node("ShaderNodeTexNoise", {"Vector": line, "Scale": 6.0, "Detail": 6.0, "Roughness": 0.75}).outputs[0]
    dense = g.math("MULTIPLY", g.ramp(g.math("ADD", g.math("MULTIPLY", broad, 0.6), g.math("MULTIPLY", thin, 0.6)), 0.42, 0.72),
                   g.math("MULTIPLY", g.ramp(r, 11.0, 11.9), g.ramp(r, 17.2, 16.7)))
    gap = g.math("SUBTRACT", 1.0, g.math("MULTIPLY", g.ramp(r, 14.35, 14.5), g.ramp(r, 15.0, 14.85)))
    dense = g.math("MULTIPLY", g.math("MULTIPLY", dense, gap), 0.92)
    colour = g.mix(g.ramp(thin, 0.35, 0.65), rgb(150, 118, 88), rgb(236, 216, 188))
    lit = g.node("ShaderNodeAddShader")
    g.set(lit.inputs[0], g.node("ShaderNodeBsdfDiffuse", {"Color": colour}).outputs[0])
    g.set(lit.inputs[1], g.node("ShaderNodeBsdfTranslucent", {"Color": colour}).outputs[0])
    mix = g.node("ShaderNodeMixShader", {0: dense})
    g.set(mix.inputs[1], g.node("ShaderNodeBsdfTransparent").outputs[0])
    g.set(mix.inputs[2], lit.outputs[0])
    g.set(g.node("ShaderNodeOutputMaterial").inputs[0], mix.outputs[0])
    bm = bmesh.new()
    bmesh.ops.create_circle(bm, cap_ends=True, segments=256, radius=17.3)
    m.add(bm, g.mat, smooth=False, name="ring")
    for light in [o for o in bpy.data.objects if o.type == "LIGHT"]:
        bpy.data.objects.remove(light)
    kit._sun("sun", SUN, 5.0, (1.0, 0.94, 0.86), 1.0)
    # Laid nearly edge on, then rolled over with the planet.
    m.root.matrix_world = Matrix.Rotation(math.radians(17), 4, "Z") @ Matrix.Rotation(math.radians(-74), 4, "X")
    return m


def light_off(name):
    return kit.light_mat(name, (0, 0, 0), 0.0)


def _dark_sky():
    """Glowing gas is added to what is behind it, so it is rendered on black."""
    bpy.context.scene.render.film_transparent = False
    world = bpy.context.scene.world.node_tree
    world.nodes["Background"].inputs["Strength"].default_value = 0.0


def _cloud(name, centre, size, build):
    """A box of glowing gas: `build(graph, position)` returns its colour and how bright it burns there."""
    g = kit._Graph(name)
    at = g.node("ShaderNodeNewGeometry").outputs["Position"]
    colour, burn = build(g, at)
    vol = g.node("ShaderNodeVolumePrincipled", {"Color": (0, 0, 0, 1), "Density": 0.0, "Emission Color": colour, "Emission Strength": burn})
    g.set(g.node("ShaderNodeOutputMaterial").inputs[1], vol.outputs[0])
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=centre)
    box = bpy.context.object
    box.scale = size
    box.data.materials.append(g.mat)
    return box


def comet():
    """A dirty snowball at the right end, its gas blown straight back and its dust in a curve."""
    m = Model("comet")
    _dark_sky()
    head = Vector((13.0, 1.5, 0.0))
    ice = _boulder(m, 0.55, 7, _rock("ice", (60, 66, 74), (190, 204, 214)), dents=8, level=4)
    ice.location = head

    def gas(g, at):
        p = g.node("ShaderNodeSeparateXYZ", {0: at})
        back = g.math("SUBTRACT", head.x, p.outputs[0])
        t = g.ramp(back, 0.0, 29.0)

        def plume(bend, narrow, wide, grain, seed):
            cy = g.math("SUBTRACT", head.y, g.math("MULTIPLY", g.math("MULTIPLY", t, t), bend))
            dy = g.math("SUBTRACT", p.outputs[1], cy)
            dist = g.math("SQRT", g.math("ADD", g.math("MULTIPLY", dy, dy), g.math("MULTIPLY", p.outputs[2], p.outputs[2])))
            width = g.math("ADD", narrow, g.math("MULTIPLY", t, wide))
            k = g.math("DIVIDE", dist, width)
            body = g.math("EXPONENT", g.math("MULTIPLY", g.math("MULTIPLY", k, k), -2.2))
            v = g.node("ShaderNodeCombineXYZ", {0: g.math("MULTIPLY", p.outputs[0], 0.10), 1: g.math("DIVIDE", dy, width),
                                                2: g.math("DIVIDE", p.outputs[2], width)}).outputs[0]
            n = g.node("ShaderNodeTexNoise", {"Vector": g.node("ShaderNodeMapping", {"Vector": v, "Location": (seed, seed, 0)}).outputs[0],
                                              "Scale": grain, "Detail": 6.0, "Roughness": 0.62, "Distortion": 0.4}).outputs[0]
            fade = g.math("MULTIPLY", g.math("POWER", g.math("SUBTRACT", 1.0, t), 1.6), g.ramp(back, -0.4, 0.5))
            return g.math("MULTIPLY", g.math("DIVIDE", g.math("MULTIPLY", body, g.ramp(n, 0.30, 0.72)), width), fade)

        ion = plume(-1.6, 0.35, 0.9, 3.2, 3.0)
        dust = plume(5.4, 0.50, 2.6, 2.4, 8.0)
        away = g.node("ShaderNodeVectorMath", operation="DISTANCE")
        g.set(away.inputs[0], at)
        away.inputs[1].default_value = head
        near = away.outputs["Value"]
        coma = g.math("EXPONENT", g.math("MULTIPLY", near, -2.4))
        total = g.math("ADD", g.math("ADD", ion, dust), g.math("MULTIPLY", coma, 3.2))
        blue = g.math("DIVIDE", g.math("ADD", ion, g.math("MULTIPLY", coma, 1.3)), g.math("ADD", total, 0.0001))
        return g.mix(blue, rgb(232, 196, 156), rgb(108, 176, 255)), g.math("MULTIPLY", total, 0.85)

    _cloud("gas", (0, 0, 0), (36.0, 12.0, 6.0), gas)
    return m


def supernova(age=0.5):
    """A star that has blown up, `age` from 0 to 1: a torn shell of gas flying outwards round what is left."""
    m = Model("supernova")
    _dark_sky()
    shell = 9.4  # always this big: the game makes it grow

    def gas(g, at):
        r = g.node("ShaderNodeVectorMath", operation="LENGTH")
        g.set(r.inputs[0], at)
        r = g.math("DIVIDE", r.outputs["Value"], shell)
        way = g.node("ShaderNodeVectorMath", operation="NORMALIZE")
        g.set(way.inputs[0], at)
        v = g.node("ShaderNodeVectorMath", operation="SCALE")  # the same knots all along, flying out with the shell
        g.set(v.inputs[0], at)
        v.inputs["Scale"].default_value = 1.0 / shell
        v = v.outputs[0]
        lumps = g.node("ShaderNodeTexNoise", {"Vector": way.outputs[0], "Scale": 2.6, "Detail": 7.0, "Roughness": 0.62, "Distortion": 0.5}).outputs[0]
        def threads(scale, sharp):
            """Where a cloud of noise crosses its middle is a sheet, and seen edge on, a thread."""
            n = g.node("ShaderNodeTexNoise", {"Vector": v, "Scale": scale, "Detail": 5.0, "Roughness": 0.55, "Distortion": 0.35}).outputs[0]
            off = g.math("ABSOLUTE", g.math("SUBTRACT", n, 0.5))
            return g.math("POWER", g.math("MAXIMUM", g.math("SUBTRACT", 1.0, g.math("MULTIPLY", off, 5.0)), 0.0), sharp)

        knots = g.math("ADD", threads(2.6, 7.0), g.math("MULTIPLY", threads(6.5, 5.0), 0.7))
        edge = g.math("ADD", 0.52, g.math("MULTIPLY", lumps, 0.62))  # not quite round
        k = g.math("DIVIDE", r, edge)
        thick = 0.30 - 0.10 * age
        off = g.math("DIVIDE", g.math("SUBTRACT", k, 0.92), thick)
        skin = g.math("EXPONENT", g.math("MULTIPLY", g.math("MULTIPLY", off, off), -2.6))
        skin = g.math("MULTIPLY", skin, g.math("ADD", 0.03, g.math("MULTIPLY", knots, 1.2)))
        inner = g.math("MULTIPLY", g.math("EXPONENT", g.math("MULTIPLY", r, -4.5)), 1.6 * (1.0 - age) ** 1.5 + 0.06)
        core = g.math("MULTIPLY", g.math("EXPONENT", g.math("MULTIPLY", r, -20.0)), 22.0 * (1.0 - age) + 5.0)
        colour = g.node("ShaderNodeValToRGB", {0: g.ramp(k, 0.45, 1.25)})
        els = colour.color_ramp.elements
        els[0].position, els[0].color = 0.0, rgb(255, 214, 160)
        els[1].position, els[1].color = 1.0, rgb(70, 130, 255)
        for pos, c in ((0.36, (255, 138, 70)), (0.58, (222, 66, 60)), (0.74, (134, 70, 190))):
            els.new(pos).color = rgb(*c)
        burn = g.math("MULTIPLY", g.math("ADD", g.math("ADD", skin, inner), core), 1.0 / shell * (1.25 - 0.55 * age))
        return colour.outputs[0], burn

    size = shell * 2.5
    _cloud("gas", (0, 0, 0), (size, size, size), gas)
    return m


def build(make, **options):
    return globals()[make](**options)
