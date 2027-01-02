#!/usr/bin/env python3
"""Turns the game's Blender models (tools/art/models) into real-time ones for the Godot version.

    python godot/tools/export_models.py [name ...]      (needs bpy, as tools/art/models/render.py does)

The models are painted by Cycles' procedural materials, which a game engine can't run. So each one is joined
into a single mesh, unwrapped, and its paint, roughness, metal, bumps, hollows and lamps are baked into four
textures. The result is godot/models/<name>.glb and four pictures, nose along -Z and top along +Y, a unit being ten game units.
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
    "raider": enemy("raider"), "breaker": enemy("breaker"), "thief": enemy("thief"),
    "lancer": enemy("lancer"), "lancer_sweeper": enemy("lancer", "sweeper"),
    "riveter": ("depot", dict(kind="riveter"), 1024), "armour_patch": ("depot", dict(kind="patch"), 512),
    "sentry_red": ("depot", dict(kind="sentry", colour="red"), 1024), "sentry_blue": ("depot", dict(kind="sentry", colour="blue"), 1024),
    "depot_rack": ("depot", dict(kind="rack"), 1024),
    "station_perch": ("perch", {}, 2048), "perch_gun": ("perch_gun", {}, 512), "perch_gun_wreck": ("perch_gun", dict(wrecked=True), 512),
    "ring": ("fuel_ring", {}, 1024), "ring_amber": ("fuel_ring", dict(lamps="amber"), 1024),
    "ring_green": ("fuel_ring", dict(lamps="green"), 1024), "ring_collar": ("fuel_ring", dict(part="collar", lamps="amber"), 512),
    "van": ("dov", dict(kind="van"), 1024), "hauler": ("dov", dict(kind="hauler"), 1024),
    "lane_post": ("lane", dict(kind="post"), 512), "lane_barrier": ("lane", dict(kind="barrier"), 512),
    "lane_poster": ("lane", dict(kind="poster"), 512),
    "lane_door_left": ("lane", dict(kind="door", side=-1), 1024), "lane_door_right": ("lane", dict(kind="door", side=1), 1024),
    "lane_wreck_a": ("lane", dict(kind="wreck", seed=3, size=(9.6, 6.6, 3.6)), 1024),
    "lane_wreck_b": ("lane", dict(kind="wreck", seed=8, size=(6.6, 4.8, 2.8)), 1024),
    "lane_wreck_c": ("lane", dict(kind="wreck", seed=21, size=(3.8, 2.9, 1.9)), 512),
    "recorder_box": ("recorders", dict(kind="recorder", what="box"), 512), "recorder_drum": ("recorders", dict(kind="recorder", what="drum"), 512),
    "recorder_ball": ("recorders", dict(kind="recorder", what="ball"), 512), "recorder_kane": ("recorders", dict(kind="recorder", what="kane"), 512),
    "scrap_mine": ("recorders", dict(kind="mine"), 512), "scow": ("recorders", dict(kind="scow"), 1024),
    "yard_hull": ("yard", dict(kind="hull"), 1024), "yard_stand": ("yard", dict(kind="stand"), 1024),
    "yard_ribs_left": ("yard", dict(kind="wing", side=-1), 1024), "yard_ribs_right": ("yard", dict(kind="wing", side=1), 1024),
    "yard_wing_left": ("yard", dict(kind="wing", side=-1, skin=True), 1024), "yard_wing_right": ("yard", dict(kind="wing", side=1, skin=True), 1024),
    "yard_wren": ("yard", dict(kind="wren"), 512),
    **{"yard_part_" + what: ("yard", dict(kind="part", what=what), 512) for what in ("spar", "rib", "tank", "flap", "gun")},
    "beacon": ("beacons", dict(kind="beacon"), 512), "runner": ("beacons", dict(kind="runner"), 1024),
    "mast_lamp_open": ("beacons", dict(kind="lamp"), 512), "mast_lamp_shut": ("beacons", dict(kind="lamp", lit=False), 512),
    "mast": ("beacons", dict(kind="mast"), 1024),
    "crate": ("cargo", dict(kind="crate"), 512), "parcel": ("cargo", dict(kind="parcel"), 512), "gift": ("cargo", dict(kind="gift"), 512),
    "dock": ("cargo", dict(kind="dock"), 1024),
    "lap_light": ("show", dict(kind="light"), 512),
    "lap_stand_left": ("show", dict(kind="stand", side=-1, people=(12, 8)), 1024), "lap_stand_right": ("show", dict(kind="stand", side=1, people=(12, 8)), 1024),
    # With both guns whole, and with both shot off: the flight shows one half of each when only one is gone.
    "boss_dreadnought": ("dreadnought", {}, 2048), "boss_dreadnought_01": ("dreadnought", dict(port="wrecked", starboard="wrecked"), 2048),
    "boss_victory": ("victory", {}, 2048), "boss_victory_01": ("victory", dict(port="wrecked", starboard="wrecked"), 2048),
    "player_aegis": ("aegis", {}, 2048), "player_wisp": ("wisp", {}, 2048),
    **{"player_%s_%s" % (ship, paint): (ship, dict(paint=paint), 2048) for ship in ("lance", "aegis", "wisp") for paint in ("p1", "p2", "p3")},
}
# These differ from another only in some of their textures. What is the same isn't kept twice: see models.json.
LIKE = {"ring_amber": "ring", "ring_green": "ring", "sentry_blue": "sentry_red", "mast_lamp_shut": "mast_lamp_open", "target_face": "target",
        **{"player_%s_%s" % (ship, paint): "player_" + ship for ship in ("lance", "aegis", "wisp") for paint in ("p1", "p2", "p3")}}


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


def read_glb(name):
    """The corners of every triangle of a model that was exported: where they are, and where in its textures."""
    import json
    import struct
    import numpy as np
    with open(os.path.join(OUT, name + ".glb"), "rb") as f:
        data = f.read()
    length = struct.unpack("<I", data[12:16])[0]
    about, binary = json.loads(data[20:20 + length]), data[28 + length:]
    part = about["meshes"][0]["primitives"][0]

    def numbers(index, kind, across):
        a = about["accessors"][index]
        at = about["bufferViews"][a["bufferView"]].get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(binary, kind, a["count"] * across, at).reshape(-1, across)

    index = numbers(part["indices"], {5123: np.uint16, 5125: np.uint32}[about["accessors"][part["indices"]]["componentType"]], 1)[:, 0]
    return numbers(part["attributes"]["POSITION"], np.float32, 3)[index], numbers(part["attributes"]["TEXCOORD_0"], np.float32, 2)[index]


def unwrap_like(ob, name):
    """Lays `ob` out in its textures as the model it is like, which Blender by itself does a little differently each time,
    so that they can share them. False if their shapes aren't the same."""
    import numpy as np
    if not os.path.exists(os.path.join(OUT, name + ".glb")):
        return False
    at, uv = read_glb(name)
    mesh = ob.data
    loops = np.array([t.loops[:] for t in mesh.loop_triangles]).ravel()
    places = np.array([v.co[:] for v in mesh.vertices])[np.array([l.vertex_index for l in mesh.loops])[loops]][:, [0, 2, 1]] * (1, 1, -1)
    if len(places) != len(at):
        return False

    def ordered(corners):
        """The triangles in an order that only depends on where they are, each from its first corner on."""
        r = (corners.astype(np.float32) + 0.0).view(np.int32).astype(np.int64).reshape(-1, 3, 3)  # the same to the last bit
        key = (r[:, :, 0] * 73856093) ^ (r[:, :, 1] * 19349663) ^ (r[:, :, 2] * 83492791)
        first = np.argsort(key, axis=1, kind="stable")
        key = np.take_along_axis(key, first, axis=1)
        rows = np.lexsort(key.T)
        return (rows[:, None] * 3 + first[rows]).ravel()

    mine, its = ordered(places), ordered(at)
    if np.abs(places[mine] - at[its]).max() > 2e-3:
        return False
    flat = np.empty((len(mesh.loops), 2), np.float32)
    flat[loops[mine]] = uv[its] * (1, -1) + (0, 1)
    while mesh.uv_layers:
        mesh.uv_layers.remove(mesh.uv_layers[0])
    mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", flat.ravel())
    return True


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
    if not (name in LIKE and unwrap_like(ob, LIKE[name])):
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


# How Godot keeps a texture on the graphics card: compressed, and the Lance, which is seen from close by, with the better
# kind, which takes longer to make. Godot fills in the rest of the file when it imports.
IMPORT = """[remap]

importer="texture"
type="CompressedTexture2D"

[params]

compress/mode=2
compress/high_quality=%s
compress/normal_map=%d
mipmaps/generate=true
detect_3d/compress_to=0
"""


def split(name):
    """Takes the textures out of the .glb and keeps them beside it as WebP: a tenth of the size, for the repository."""
    import io
    import json
    import struct
    from PIL import Image
    path = os.path.join(OUT, name + ".glb")
    with open(path, "rb") as f:
        data = f.read()
    length = struct.unpack("<I", data[12:16])[0]
    scene = json.loads(data[20:20 + length])
    binary = data[20 + length + 8:]
    views = scene["bufferViews"]
    for image in scene.pop("images", []):
        view = views[image["bufferView"]]
        at = view.get("byteOffset", 0)
        picture = Image.open(io.BytesIO(binary[at:at + view["byteLength"]])).convert("RGB")
        out = os.path.join(OUT, image["name"] + ".webp")
        picture.save(out, quality=95 if name == "player_lance" else 90, method=6)
        with open(out + ".import", "w", encoding="ascii") as f:
            f.write(IMPORT % ("true" if name == "player_lance" else "false", 1 if out.endswith("_normal.webp") else 2))
    # The pictures come after the mesh, so what is left is the front of the file.
    used = sorted({a["bufferView"] for a in scene["accessors"]})
    assert used == list(range(len(used)))
    scene["bufferViews"] = views[:len(used)]
    end = max(v.get("byteOffset", 0) + v["byteLength"] for v in scene["bufferViews"])
    binary = binary[:end] + b"\0" * (-end % 4)
    scene["buffers"] = [{"byteLength": len(binary)}]
    for key in ("textures", "samplers", "materials"):
        scene.pop(key, None)
    for mesh in scene["meshes"]:
        for part in mesh["primitives"]:
            part.pop("material", None)
    text = json.dumps(scene, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(text) + 8 + len(binary)))
        f.write(struct.pack("<I4s", len(text), b"JSON") + text)
        f.write(struct.pack("<I4s", len(binary), b"BIN\0") + binary)


def share():
    """Drops what a model has in common with the one it is like, and notes in models.json where to find it."""
    import json
    import numpy as np
    from PIL import Image, ImageChops
    shared = {}
    for name, base in LIKE.items():
        def both(ending):
            return [os.path.join(OUT, n + ending) for n in (name, base)]

        for part in (".glb", "_colour", "_orm", "_normal", "_lamps"):
            mine, its = both(part if part == ".glb" else part + ".webp")
            if os.path.exists(mine) and os.path.exists(its):
                if part == ".glb":
                    (at, uv), (its_at, its_uv) = read_glb(name), read_glb(base)
                    a, b = (np.unique(np.round(np.hstack(x), 3), axis=0) for x in ((at, uv), (its_at, its_uv)))
                    same = a.shape == b.shape and np.abs(a - b).max() < 3e-3
                else:
                    # In any spot of 8 x 8, because a few small lamps are all that some differ in. WebP alone changes less.
                    with Image.open(mine) as a, Image.open(its) as b:
                        same = a.size == b.size and max(most for _, most in ImageChops.difference(a, b).reduce(8).getextrema()) < 25
                if not same:
                    if part == ".glb":
                        break  # its textures lie in another way
                    continue
                for path in (mine, mine + ".import"):
                    if os.path.exists(path):
                        os.remove(path)
            if not os.path.exists(mine):
                shared.setdefault(name, {})[part.strip("._")] = base
    with open(os.path.join(OUT, "models.json"), "w", encoding="ascii", newline="\n") as f:
        json.dump(shared, f, indent=1, sort_keys=True)
        f.write("\n")


if __name__ == "__main__":
    wanted = [n for n in sys.argv[1:] if n != "share"] or ([] if "share" in sys.argv else list(MODELS))
    # What is like one of them has its textures laid out as that one has, so it is made again too.
    for model in dict.fromkeys(wanted + [n for n, base in LIKE.items() if base in wanted]):
        export(model)
        split(model)
    if "share" in sys.argv or len(sys.argv) == 1:
        share()
