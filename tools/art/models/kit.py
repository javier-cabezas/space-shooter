"""Building blocks for the game's 3D models, made and rendered with Blender's Python module.

Everything is modelled in code. One Blender unit is ten game units. A ship is built with its nose
along +Y and its top along +Z, centred on the point the game calls its position.
"""

import math
import random

import bpy  # first: it brings the other two
import bmesh
from mathutils import Matrix, Vector

UNIT = 10.0          # game units in a Blender unit
CAMERA_TILT = 28.0   # degrees the camera leans back from straight overhead


# ---------------------------------------------------------------- scene


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 6
    scene.render.film_transparent = True
    scene.render.use_persistent_data = True  # many frames of one model
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = 0.35
    return scene


def _sun(name, direction, energy, color, angle, diffuse=True, glossy=True):
    """A sun shining from `direction` (x right, y up the screen, z towards the viewer)."""
    light = bpy.data.lights.new(name, "SUN")
    light.energy = energy
    light.color = color
    light.angle = math.radians(angle)
    ob = bpy.data.objects.new(name, light)
    ob.rotation_euler = Vector(direction).to_track_quat("Z", "Y").to_euler()
    bpy.context.collection.objects.link(ob)
    ob.visible_diffuse = diffuse
    ob.visible_glossy = glossy
    return ob


SHINE = 0.55  # of the key light's strength


def light_rig(key=4.2, rim=2.6, fill=0.35):
    """The style guide's light: warm from the upper left, a cold rim from the lower right."""
    _sun("key", (-0.75, 0.55, 0.95), key, (1.0, 0.94, 0.86), 6, glossy=False)
    # Its shine is spread wide and dimmer: a small sun turns a whole flat wing white at the one angle where
    # it mirrors it, which flashes as a ship banks.
    _sun("shine", (-0.75, 0.55, 0.95), key * SHINE, (1.0, 0.94, 0.86), 55, diffuse=False)
    _sun("rim", (0.95, -0.35, 0.18), rim, (0.42, 0.62, 1.0), 10)
    _sun("fill", (0.2, -0.8, 0.7), fill, (0.8, 0.75, 1.0), 60)
    world = bpy.data.worlds.new("space")
    bpy.context.scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    # Something for the metal to reflect: a bright band overhead fading to a dark, bluish floor.
    coord = nt.nodes.new("ShaderNodeTexCoord")
    split = nt.nodes.new("ShaderNodeSeparateXYZ")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.30
    ramp.color_ramp.elements[0].color = (0.010, 0.012, 0.025, 1)
    ramp.color_ramp.elements[1].position = 0.62
    ramp.color_ramp.elements[1].color = (0.10, 0.12, 0.19, 1)
    bright = ramp.color_ramp.elements.new(0.80)
    bright.color = (0.85, 0.86, 0.92, 1)
    top = ramp.color_ramp.elements.new(0.95)
    top.color = (0.22, 0.24, 0.32, 1)
    half = nt.nodes.new("ShaderNodeMath")
    half.operation = "MULTIPLY_ADD"
    half.inputs[1].default_value = 0.5
    half.inputs[2].default_value = 0.5
    back = nt.nodes.new("ShaderNodeBackground")
    back.inputs["Strength"].default_value = 0.6
    out = nt.nodes.new("ShaderNodeOutputWorld")
    nt.links.new(coord.outputs["Generated"], split.inputs[0])
    nt.links.new(split.outputs["Z"], half.inputs[0])
    nt.links.new(half.outputs[0], ramp.inputs[0])
    nt.links.new(ramp.outputs[0], back.inputs[0])
    nt.links.new(back.outputs[0], out.inputs[0])


def camera(width, height, scale, tilt=CAMERA_TILT, aim=(0, 0, 0), perspective=None):
    """A camera over the model showing `width` x `height` game units at `scale` pixels each."""
    scene = bpy.context.scene
    scene.render.resolution_x = round(width * scale)
    scene.render.resolution_y = round(height * scale)
    cam = bpy.data.cameras.new("camera")
    ob = bpy.data.objects.new("camera", cam)
    bpy.context.collection.objects.link(ob)
    t = math.radians(tilt)
    away = Vector((0, -math.sin(t), math.cos(t)))
    if perspective:
        cam.lens = perspective
        cam.sensor_width = 36.0
        dist = max(width, height) / UNIT * perspective / 36.0
    else:
        cam.type = "ORTHO"
        cam.ortho_scale = max(width, height) / UNIT
        dist = 60.0
    ob.location = Vector(aim) + away * dist
    ob.rotation_euler = (t, 0.0, 0.0)  # a tracking quaternion would roll it over when it looks straight down
    cam.clip_end = 500
    scene.camera = ob
    return ob


def render(path, samples=64):
    scene = bpy.context.scene
    scene.cycles.samples = samples
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def show_heights(step, middle):
    """From here on everything is rendered in the grey of its height: `middle` for level with the middle of the
    model, out of 255, and one more for every `step` game units above it."""
    scene = bpy.context.scene
    g = _Graph("heights")
    z = g.node("ShaderNodeSeparateXYZ", {0: g.node("ShaderNodeNewGeometry").outputs["Position"]}).outputs[2]
    grey = g.math("DIVIDE", g.math("ADD", g.math("MULTIPLY", z, UNIT / step), middle), 255.0)
    g.set(g.node("ShaderNodeOutputMaterial").inputs[0], g.node("ShaderNodeEmission", {"Color": grey, "Strength": 1.0}).outputs[0])
    scene.view_layers[0].material_override = g.mat
    scene.view_settings.view_transform = "Raw"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = 0.0
    scene.cycles.use_denoising = False
    scene.cycles.pixel_filter_type = "BOX"
    scene.cycles.filter_width = 0.01  # one point of each pixel: a mix of two heights is neither


# ---------------------------------------------------------------- materials


class _Graph:
    def __init__(self, name):
        self.mat = bpy.data.materials.new(name)
        self.mat.use_nodes = True
        self.nt = self.mat.node_tree
        self.nt.nodes.clear()

    def node(self, kind, inputs=None, **props):
        n = self.nt.nodes.new(kind)
        for k, v in props.items():
            setattr(n, k, v)
        for k, v in (inputs or {}).items():
            self.set(n.inputs[k], v)
        return n

    def set(self, socket, v):
        if isinstance(v, bpy.types.NodeSocket):
            self.nt.links.new(v, socket)
        else:
            socket.default_value = v

    def math(self, op, a, b=0.0, clamp=False):
        n = self.node("ShaderNodeMath", operation=op, use_clamp=clamp)
        self.set(n.inputs[0], a)
        self.set(n.inputs[1], b)
        return n.outputs[0]

    def mix(self, fac, a, b):
        n = self.node("ShaderNodeMix", data_type="RGBA")
        self.set(n.inputs[0], fac)
        self.set(n.inputs[6], a)
        self.set(n.inputs[7], b)
        return n.outputs[2]

    def ramp(self, fac, lo, hi):
        n = self.node("ShaderNodeMapRange", clamp=True)
        self.set(n.inputs[0], fac)
        n.inputs[1].default_value = lo
        n.inputs[2].default_value = hi
        return n.outputs[0]


def rgb(r, g, b):
    """An sRGB 0..255 colour as the linear one Blender wants."""
    def lin(c):
        c /= 255.0
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return (lin(r), lin(g), lin(b), 1.0)


def plating(name, paint, metal=(150, 152, 158), panel=0.55, metallic=0.55, roughness=0.38, wear=0.9, grime=0.95,
            seam=0.032, variation=0.38, stripes=None):
    """Painted armour: panels with seams, each a slightly different shade; bare metal where the
    edges are worn, dirt where the hollows are."""
    g = _Graph(name)
    coord = g.node("ShaderNodeTexCoord").outputs["Object"]
    xyz = g.node("ShaderNodeSeparateXYZ", {0: coord})
    # Mirrored left to right, so both sides carry the same panels.
    mirrored = g.node("ShaderNodeCombineXYZ",
                      {0: g.math("ABSOLUTE", xyz.outputs[0]), 1: xyz.outputs[1],
                       2: xyz.outputs[2]}).outputs[0]
    bricks = g.node("ShaderNodeTexBrick", {
        "Vector": mirrored, "Color1": (0, 0, 0, 1), "Color2": (1, 1, 1, 1), "Mortar": (0.5, 0.5, 0.5, 1),
        "Scale": 1.0, "Mortar Size": seam * 0.5, "Mortar Smooth": 0.3, "Bias": 0.0,
        "Brick Width": panel * 1.35, "Row Height": panel}, offset=0.37, squash=0.7, squash_frequency=3)
    shade = bricks.outputs["Color"]
    finer = g.node("ShaderNodeTexBrick", {
        "Vector": g.node("ShaderNodeMapping", {"Vector": mirrored, "Location": (0.31, 0.17, 0.0),
                                               "Rotation": (0.0, 0.0, math.pi / 2)}).outputs[0],
        "Color1": (0, 0, 0, 1), "Color2": (1, 1, 1, 1), "Mortar": (0.5, 0.5, 0.5, 1), "Scale": 1.0,
        "Mortar Size": seam * 0.22, "Mortar Smooth": 0.2, "Bias": 0.0,
        "Brick Width": panel * 0.9, "Row Height": panel * 0.43}, offset=0.45)
    shade = g.math("ADD", g.math("MULTIPLY", shade, 0.6), g.math("MULTIPLY", finer.outputs["Color"], 0.4))
    seams = g.math("MAXIMUM", bricks.outputs["Fac"], g.math("MULTIPLY", finer.outputs["Fac"], 0.55))
    noise = g.node("ShaderNodeTexNoise", {"Vector": coord, "Scale": 2.6, "Detail": 8.0, "Roughness": 0.68}).outputs[0]
    fine = g.node("ShaderNodeTexNoise", {"Vector": coord, "Scale": 14.0, "Detail": 6.0, "Roughness": 0.7}).outputs[0]
    # Streaks run back along the hull, the way the dirt blows.
    stretch = g.node("ShaderNodeMapping", {"Vector": coord, "Scale": (9.0, 0.9, 9.0)}).outputs[0]
    streak = g.node("ShaderNodeTexNoise", {"Vector": stretch, "Scale": 1.0, "Detail": 5.0}).outputs[0]

    base = rgb(*paint)
    dark = tuple(c * (1.0 - variation) for c in base[:3]) + (1.0,)
    light = tuple(min(c * (1.0 + variation), 1.0) for c in base[:3]) + (1.0,)
    colour = g.mix(shade, dark, light)
    if stripes:
        for (y0, y1, paint2) in stripes:
            inside = g.math("MULTIPLY", g.math("GREATER_THAN", xyz.outputs[1], y0),
                            g.math("LESS_THAN", xyz.outputs[1], y1))
            colour = g.mix(inside, colour, rgb(*paint2))

    geo = g.node("ShaderNodeNewGeometry")
    bevel = g.node("ShaderNodeBevel", {"Radius": 0.07}, samples=6)
    edge = g.node("ShaderNodeVectorMath", operation="DOT_PRODUCT")
    g.set(edge.inputs[0], bevel.outputs[0])
    g.set(edge.inputs[1], geo.outputs["Normal"])
    edge = g.ramp(edge.outputs["Value"], 0.995, 0.90)
    chips = g.math("MULTIPLY", edge, g.ramp(fine, 0.38, 0.52))
    chips = g.math("MULTIPLY", chips, wear, clamp=True)
    colour = g.mix(chips, colour, rgb(*metal))

    ao = g.node("ShaderNodeAmbientOcclusion", {"Distance": 0.35}, samples=8).outputs["AO"]
    dirt = g.math("MULTIPLY", g.ramp(ao, 1.0, 0.30), 1.15)
    dirt = g.math("ADD", dirt, g.math("MULTIPLY", g.ramp(streak, 0.46, 0.72), 0.55))
    dirt = g.math("ADD", dirt, g.math("MULTIPLY", g.ramp(noise, 0.48, 0.72), 0.35))
    dirt = g.math("ADD", dirt, g.math("MULTIPLY", seams, 0.7))
    dirt = g.math("MULTIPLY", dirt, grime, clamp=True)
    colour = g.mix(dirt, colour, (0.012, 0.011, 0.012, 1.0))

    rough = g.math("ADD", roughness, g.math("MULTIPLY", g.math("SUBTRACT", noise, 0.5), 0.35))
    rough = g.math("ADD", rough, g.math("MULTIPLY", dirt, 0.25), clamp=True)
    metal_fac = g.math("ADD", metallic, g.math("MULTIPLY", chips, 0.6), clamp=True)
    height = g.math("SUBTRACT", g.math("MULTIPLY", fine, 0.05), seams)
    bump = g.node("ShaderNodeBump", {"Strength": 0.55, "Distance": 0.03, "Height": height}).outputs[0]
    bsdf = g.node("ShaderNodeBsdfPrincipled", {"Base Color": colour, "Metallic": metal_fac, "Roughness": rough,
                                               "Normal": bump})
    out = g.node("ShaderNodeOutputMaterial")
    g.nt.links.new(bsdf.outputs[0], out.inputs[0])
    return g.mat


def metal(name, colour=(120, 122, 128), roughness=0.32):
    """Bare machined metal, for guns, pipes and frames."""
    return plating(name, colour, panel=9.0, metallic=0.95, roughness=roughness, wear=0.4, grime=0.55, variation=0.05)


def glass(name, colour, glow=0.0):
    g = _Graph(name)
    bsdf = g.node("ShaderNodeBsdfPrincipled", {"Base Color": rgb(*colour), "Metallic": 0.0, "Roughness": 0.06,
                                               "Coat Weight": 1.0, "Coat Roughness": 0.02,
                                               "Emission Color": rgb(*colour), "Emission Strength": glow})
    out = g.node("ShaderNodeOutputMaterial")
    g.nt.links.new(bsdf.outputs[0], out.inputs[0])
    return g.mat


def light_mat(name, colour, strength):
    g = _Graph(name)
    em = g.node("ShaderNodeEmission", {"Color": rgb(*colour), "Strength": strength})
    out = g.node("ShaderNodeOutputMaterial")
    g.nt.links.new(em.outputs[0], out.inputs[0])
    return g.mat


# ---------------------------------------------------------------- shapes


def on_side(s, x0, y0, x1, y1):
    """An area of the right half of a model, or the same one on the left for `s` = -1, for `greeble`."""
    return (min(s * x0, s * x1), y0, max(s * x0, s * x1), y1)


class Model:
    """Collects the parts of a model under one parent, so it can be turned as a whole."""

    def __init__(self, name):
        self.root = bpy.data.objects.new(name, None)
        bpy.context.collection.objects.link(self.root)
        self.root.rotation_mode = "XYZ"
        self.size = 1.0  # what pose() multiplies it by

    # -- basics

    def add(self, bm, mat, bevel=0.0, segments=2, smooth=True, angle=35.0, name="part"):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        mesh = bpy.data.meshes.new(name)
        bm.to_mesh(mesh)
        bm.free()
        ob = bpy.data.objects.new(name, mesh)
        bpy.context.collection.objects.link(ob)
        ob.parent = self.root
        mesh.materials.append(mat)
        if smooth:
            mesh.shade_smooth()
            mesh.set_sharp_from_angle(angle=math.radians(angle))
        if bevel > 0.0:
            mod = ob.modifiers.new("bevel", "BEVEL")
            mod.width = bevel
            mod.segments = segments
            mod.limit_method = "ANGLE"
            mod.angle_limit = math.radians(28)
            mod.harden_normals = False
        return ob

    def both(self, fn):
        """Calls `fn(side)` for the left (-1) and the right (1)."""
        return [fn(s) for s in (-1.0, 1.0)]

    # -- parts

    def loft(self, sections, mat, n=40, **kw):
        """A hull through superellipse sections: (y, x, z, half width, up, down, squareness)."""
        bm = bmesh.new()
        rings = []
        for (y, cx, cz, w, up, down, p) in sections:
            ring = []
            for i in range(n):
                a = 2 * math.pi * i / n
                c, s = math.cos(a), math.sin(a)
                x = math.copysign(abs(c) ** (2.0 / p), c) * w
                z = math.copysign(abs(s) ** (2.0 / p), s) * (up if s >= 0 else down)
                ring.append(bm.verts.new((cx + x, y, cz + z)))
            rings.append(ring)
        for a, b in zip(rings, rings[1:]):
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new((a[i], a[j], b[j], b[i]))
        bm.faces.new(rings[0])
        bm.faces.new(rings[-1])
        return self.add(bm, mat, **kw)

    def plate(self, outline, mat, z=0.0, thick=0.2, bevel=0.03, lift=None, **kw):
        """A slab with the given plan. `thick` may be a function of (x, y); `lift` raises points."""
        th = thick if callable(thick) else (lambda x, y: thick)
        up = lift if callable(lift) else (lambda x, y: 0.0)
        bm = bmesh.new()
        top = [bm.verts.new((x, y, z + up(x, y) + th(x, y) * 0.5)) for (x, y) in outline]
        low = [bm.verts.new((x, y, z + up(x, y) - th(x, y) * 0.5)) for (x, y) in outline]
        bm.faces.new(top)
        bm.faces.new(list(reversed(low)))
        k = len(outline)
        for i in range(k):
            j = (i + 1) % k
            bm.faces.new((top[i], low[i], low[j], top[j]))
        return self.add(bm, mat, bevel=bevel, **kw)

    def box(self, centre, size, mat, bevel=0.025, rot=(0, 0, 0), taper=1.0, **kw):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        for v in bm.verts:
            if v.co.z > 0:
                v.co.x *= taper
                v.co.y *= taper
        m = Matrix.Translation(centre) @ _euler(rot) @ Matrix.Diagonal((*size, 1.0))
        bm.transform(m)
        return self.add(bm, mat, bevel=bevel, **kw)

    def lathe(self, profile, mat, at=(0, 0, 0), axis="Y", n=40, rot=(0, 0, 0), **kw):
        """A turned part: `profile` is a list of (distance along the axis, radius)."""
        bm = bmesh.new()
        rings = []
        for (d, r) in profile:
            if r <= 1e-5:
                rings.append([bm.verts.new((0, d, 0))])
            else:
                rings.append([bm.verts.new((math.cos(2 * math.pi * i / n) * r, d, math.sin(2 * math.pi * i / n) * r))
                              for i in range(n)])
        for a, b in zip(rings, rings[1:]):
            if len(a) == 1 and len(b) == 1:
                continue
            for i in range(n):
                j = (i + 1) % n
                if len(a) == 1:
                    bm.faces.new((a[0], b[j], b[i]))
                elif len(b) == 1:
                    bm.faces.new((a[i], a[j], b[0]))
                else:
                    bm.faces.new((a[i], a[j], b[j], b[i]))
        if profile[0] == profile[-1]:  # a closed section: a hoop, with nothing to cap
            bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
        else:
            for ring in (rings[0], rings[-1]):
                if len(ring) > 1:
                    bm.faces.new(ring)
        turn = {"Y": Matrix(), "Z": Matrix.Rotation(math.pi / 2, 4, "X"),
                "X": Matrix.Rotation(-math.pi / 2, 4, "Z")}[axis]
        bm.transform(Matrix.Translation(at) @ _euler(rot) @ turn)
        return self.add(bm, mat, **kw)

    def ball(self, centre, size, mat, rot=(0, 0, 0), segments=(40, 24), **kw):
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=segments[0], v_segments=segments[1], radius=1.0)
        s = size if isinstance(size, (tuple, list)) else (size,) * 3
        bm.transform(Matrix.Translation(centre) @ _euler(rot) @ Matrix.Diagonal((*s, 1.0)))
        return self.add(bm, mat, angle=80, **kw)

    def pipe(self, points, radius, mat, n=12, smooth_steps=8):
        """A tube along a curve through `points`."""
        curve = bpy.data.curves.new("pipe", "CURVE")
        curve.dimensions = "3D"
        curve.bevel_depth = radius
        curve.bevel_resolution = max(n // 4, 2)
        curve.use_fill_caps = True
        spline = curve.splines.new("NURBS" if len(points) > 2 else "POLY")
        spline.points.add(len(points) - 1)
        for p, co in zip(spline.points, points):
            p.co = (*co, 1.0)
        if len(points) > 2:
            spline.use_endpoint_u = True
            spline.order_u = 3
            spline.resolution_u = smooth_steps
        ob = bpy.data.objects.new("pipe", curve)
        bpy.context.collection.objects.link(ob)
        ob.parent = self.root
        curve.materials.append(mat)
        return ob


    def text(self, words, centre, size, mat, depth=0.06, rot=(0, 0, 0), spacing=1.0, bevel=0.012):
        curve = bpy.data.curves.new("text", "FONT")
        curve.body = words
        curve.size = size
        curve.extrude = depth * 0.5
        curve.bevel_depth = bevel
        curve.align_x = "CENTER"
        curve.align_y = "CENTER"
        curve.space_character = spacing
        curve.offset = 0.012 * size
        ob = bpy.data.objects.new("text", curve)
        bpy.context.collection.objects.link(ob)
        ob.matrix_world = Matrix.Translation(centre) @ _euler(rot)
        ob.parent = self.root
        curve.materials.append(mat)
        return ob

    def greeble(self, area, z, count, mats, seed=1, size=(0.10, 0.42), height=(0.04, 0.16), mirror=True):
        """Scatters small machinery over the rectangle `area` = (x0, y0, x1, y1), standing on `z`
        (a number, or a function of x and y; None there leaves the spot bare)."""
        rng = random.Random(seed)
        ground = z if callable(z) else (lambda x, y: z)
        for _ in range(count):
            x, y = rng.uniform(area[0], area[2]), rng.uniform(area[1], area[3])
            h = rng.uniform(*height)
            w, d = rng.uniform(*size), rng.uniform(*size)
            mat = rng.choice(mats)
            kind = rng.random()
            base = ground(x, y)
            if base is None:
                continue
            for s in ((-1.0, 1.0) if mirror else (1.0,)):
                if kind < 0.72:
                    self.box((s * x, y, base + h * 0.5), (w, d, h), mat, bevel=0.012)
                elif kind < 0.88:
                    self.lathe([(0.0, 0.0), (0.0, w * 0.45), (h, w * 0.45), (h * 1.2, w * 0.3), (h * 1.2, 0.0)], mat,
                               at=(s * x, y, base), axis="Z", n=20)
                else:
                    self.pipe([(s * x, y, base + 0.05), (s * x, y + d * 2.0, base + 0.05)], 0.035, mat)

    def row(self, a, b, count, size, mat, rot=(0, 0, 0)):
        """`count` small boxes from `a` to `b`: windows, lamps, rivets."""
        a, b = Vector(a), Vector(b)
        for i in range(count):
            t = i / max(count - 1, 1)
            self.box(a.lerp(b, t), size, mat, bevel=0.0, rot=rot)


def _euler(rot):
    x, y, z = (math.radians(a) for a in rot)
    return Matrix.Rotation(z, 4, "Z") @ Matrix.Rotation(y, 4, "Y") @ Matrix.Rotation(x, 4, "X")


def heading_for(screen_heading, tilt=CAMERA_TILT):
    """The heading to give a model so that its nose points `screen_heading` on the screen: the
    leaning camera squeezes the picture from top to bottom, which would turn it a little."""
    h = math.radians(screen_heading)
    return math.degrees(math.atan2(math.sin(h) * math.cos(math.radians(tilt)), math.cos(h)))


def pose(model, heading=0.0, bank=0.0, pitch=0.0):
    """Turns the model: `heading` clockwise on the screen from up, `bank` to its own right."""
    h = Matrix.Rotation(math.radians(-heading), 4, "Z")
    p = Matrix.Rotation(math.radians(pitch), 4, "X")
    b = Matrix.Rotation(math.radians(bank), 4, "Y")
    model.root.matrix_world = h @ p @ b @ Matrix.Scale(model.size, 4)
