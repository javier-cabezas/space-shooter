#!/usr/bin/env python3
"""Turns the game's Blender models (tools/art/models) into real-time ones for the Godot trial.

    python godot/tools/export_models.py [name ...]      (needs bpy, as tools/art/models/render.py does)

The models are painted by Cycles' procedural materials, which a game engine can't run. So each one is joined
into a single mesh, unwrapped, and its paint, roughness, metal, bumps, hollows and lamps are baked into four
textures. The result is godot/models/<name>.glb, nose along -Z and top along +Y, a unit being ten game units.
"""

import importlib
import math
import os
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools", "art", "models"))
OUT = os.path.join(ROOT, "godot", "models")

LAMP = 16.0  # the strongest lamp of the kit: the emission texture is in parts of this


def enemy(kind, fit=None, size=1024):
    return ("enemies", dict(kind=kind, **({"fit": fit} if fit else {})), size)


MODELS = {
    "player_lance": ("lance", {}, 2048),
    "drone": enemy("drone"), "drone_gunner": enemy("drone", "gunner"), "drone_weaver": enemy("drone", "weaver"),
    "dart": enemy("dart"), "dart_returner": enemy("dart", "returner"),
    "fighter": ("fighter", {}, 1024), "fighter_burst": ("fighter", dict(fit="burst"), 1024),
    "fighter_flanker": ("fighter", dict(fit="flanker"), 1024),
    "tank": enemy("tank"), "tank_siege": enemy("tank", "siege"),
    "splitter": enemy("splitter"), "splitter_cluster": enemy("splitter", "cluster"),
    "sower": enemy("sower"), "sower_seeker": enemy("sower", "seeker"),
    "warden": enemy("warden"), "warden_turret": enemy("warden", "turret"),
    "mine": enemy("mine", size=512),
    "captain": ("captain", {}, 1024),
    "wing_tanaka": ("squad", dict(who="tanaka"), 1024), "wing_bear": ("squad", dict(who="bear"), 1024),
    "wing_hale": ("squad", dict(who="hale"), 1024),
    "target": ("show", dict(kind="target"), 512), "target_face": ("show", dict(kind="target", face=True), 512),
    "missile": ("missile", {}, 256),
    "debris_plate": ("debris", dict(piece="plate"), 256), "debris_wing": ("debris", dict(piece="wing"), 256),
    "debris_strut": ("debris", dict(piece="strut"), 256), "debris_rock": ("debris", dict(piece="rock"), 256),
    "debris_shard": ("debris", dict(piece="shard"), 256),
    "asteroid_a": ("space", dict(make="asteroid", kind="a"), 1024), "asteroid_b": ("space", dict(make="asteroid", kind="b"), 1024),
}


def join_all(model):
    """One mesh of everything there is, modifiers applied, in the model's own space."""
    import bpy
    from mathutils import Matrix
    model.root.matrix_world = Matrix.Scale(model.size, 4)
    bpy.context.view_layer.update()
    deps = bpy.context.evaluated_depsgraph_get()
    made = []
    for ob in [o for o in bpy.data.objects if o.type in ("MESH", "CURVE", "FONT")]:
        if ob.hide_render:
            continue
        mesh = bpy.data.meshes.new_from_object(ob.evaluated_get(deps), depsgraph=deps)
        mesh.transform(ob.matrix_world)
        made.append(bpy.data.objects.new("piece", mesh))
    for ob in list(bpy.data.objects):
        if ob not in made:
            bpy.data.objects.remove(ob)
    for ob in made:
        bpy.context.collection.objects.link(ob)
        ob.select_set(True)
    bpy.context.view_layer.objects.active = made[0]
    if len(made) > 1:
        bpy.ops.object.join()
    return bpy.context.view_layer.objects.active


def unwrap(ob, size):
    import bpy
    while ob.data.uv_layers:
        ob.data.uv_layers.remove(ob.data.uv_layers[0])
    ob.data.uv_layers.new(name="UVMap")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.0, area_weight=0.0, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(rotate=True, margin_method="FRACTION", margin=2.0 / size)
    bpy.ops.object.mode_set(mode="OBJECT")


def shader_of(mat):
    for n in mat.node_tree.nodes:
        if n.type in ("BSDF_PRINCIPLED", "EMISSION"):
            return n
    raise RuntimeError("no shader in " + mat.name)


class Showing:
    """While it lasts every material shows what `pick` makes of its shader as plain light, for baking."""

    def __init__(self, ob, pick):
        self.ob, self.pick = ob, pick

    def __enter__(self):
        self.undo = []
        for slot in self.ob.material_slots:
            nt = slot.material.node_tree
            out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
            was = out.inputs[0].links[0].from_socket
            before = set(nt.nodes)
            em = nt.nodes.new("ShaderNodeEmission")
            feed(nt, em.inputs[0], self.pick(shader_of(slot.material), nt))
            nt.links.new(em.outputs[0], out.inputs[0])
            self.undo.append((nt, out, was, set(nt.nodes) - before))

    def __exit__(self, *_):
        for nt, out, was, added in self.undo:
            nt.links.new(was, out.inputs[0])
            for n in added:
                if n.name != "bake to":
                    nt.nodes.remove(n)


def feed(nt, socket, value):
    """Has `socket` get what another socket gets, or a value."""
    if hasattr(value, "is_output"):
        if value.is_output:
            nt.links.new(value, socket)
            return
        if value.is_linked:
            nt.links.new(value.links[0].from_socket, socket)
            return
        value = value.default_value
        value = tuple(value) if hasattr(value, "__len__") else value
    if hasattr(value, "__len__") or not hasattr(socket.default_value, "__len__"):
        socket.default_value = value
    else:
        socket.default_value = (value, value, value, 1.0)


def colour_of(s, nt):
    return s.inputs["Base Color"] if s.type == "BSDF_PRINCIPLED" else (0.02, 0.02, 0.02, 1.0)


def hollow_rough_metal(s, nt):
    """All three in one picture, because they share what is slow to work out."""
    mix = nt.nodes.new("ShaderNodeCombineColor")
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.samples = 12
    ao.inputs["Distance"].default_value = 1.2
    feed(nt, mix.inputs[0], ao.outputs["AO"])
    feed(nt, mix.inputs[1], s.inputs["Roughness"] if s.type == "BSDF_PRINCIPLED" else 0.6)
    feed(nt, mix.inputs[2], s.inputs["Metallic"] if s.type == "BSDF_PRINCIPLED" else 0.0)
    return mix.outputs[0]


def lamp_of(s, nt):
    if s.type == "EMISSION":
        c, k = s.inputs[0].default_value, s.inputs[1].default_value
    else:
        c, k = s.inputs["Emission Color"].default_value, s.inputs["Emission Strength"].default_value
    return tuple(v * k / LAMP for v in c[:3]) + (1.0,)


def bake(ob, name, size, kind, samples, srgb=False):
    import bpy
    img = bpy.data.images.new(name, size, size, alpha=False, float_buffer=False)
    img.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
    for slot in ob.material_slots:
        nt = slot.material.node_tree
        node = nt.nodes.get("bake to") or nt.nodes.new("ShaderNodeTexImage")
        node.name = "bake to"
        node.image = img
        nt.nodes.active = node
    bpy.context.scene.cycles.samples = samples
    bpy.ops.object.bake(type=kind, margin=max(size // 128, 2), margin_type="EXTEND", use_clear=True)
    return img


def finish(ob, name, size):
    """Bakes, and gives the mesh one plain material made of the result."""
    import bpy
    with Showing(ob, colour_of):
        colour = bake(ob, name + "_colour", size, "EMIT", 3, srgb=True)
    with Showing(ob, hollow_rough_metal):
        orm = bake(ob, name + "_orm", size, "EMIT", 3)
    with Showing(ob, lamp_of):
        lamps = bake(ob, name + "_lamps", size // 2, "EMIT", 1, srgb=True)
    normal = bake(ob, name + "_normal", size, "NORMAL", 2)

    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    def tex(img):
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = img
        return n.outputs[0]

    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(tex(colour), bsdf.inputs["Base Color"])
    split = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(tex(orm), split.inputs[0])
    nt.links.new(split.outputs[1], bsdf.inputs["Roughness"])
    nt.links.new(split.outputs[2], bsdf.inputs["Metallic"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(tex(normal), nm.inputs["Color"])
    nt.links.new(nm.outputs[0], bsdf.inputs["Normal"])
    nt.links.new(tex(lamps), bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = 1.0
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(bsdf.outputs[0], out.inputs[0])
    # Where the exporter looks for the hollows.
    extra = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
    extra.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    group = nt.nodes.new("ShaderNodeGroup")
    group.node_tree = extra
    nt.links.new(split.outputs[0], group.inputs[0])
    ob.data.materials.clear()
    ob.data.materials.append(mat)


def export(name):
    import kit
    import bpy
    started = time.time()
    module, build, size = MODELS[name]
    kit.reset()
    made = importlib.import_module(module).build(**build)
    scene = bpy.context.scene
    scene.cycles.use_denoising = False
    scene.render.use_persistent_data = True
    bpy.data.worlds.new("dark")
    ob = join_all(made)
    ob.name = ob.data.name = name
    unwrap(ob, size)
    unwrapped = time.time()
    finish(ob, name, size)
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), use_selection=True, export_yup=True,
                              export_animations=False, export_image_format="AUTO")
    print("%-18s %6d triangles  unwrap %.0f s, in all %.0f s" % (
        name, sum(len(p.vertices) - 2 for p in ob.data.polygons), unwrapped - started, time.time() - started), flush=True)


if __name__ == "__main__":
    for model in sys.argv[1:] or list(MODELS):
        export(model)
