class_name Stage
extends Node3D
## The scene that a flight is seen in: its light, far space, the planet, and the models and pictures that ShooterFlight
## fills with instances.

const SUN := Vector3(-0.75, 0.95, -0.55)
const SHIPS := ["player_lance", "player_aegis", "player_wisp"]
# How many of each may be seen at once, where it isn't 24.
const MOST := {
	"captain": 2, "missile": 96, "target": 32, "target_face": 32, "drone": 48, "drone_gunner": 48, "drone_weaver": 48, "dart": 48, "dart_returner": 48,
	"debris_plate": 160, "debris_wing": 160, "debris_strut": 160, "debris_rock": 160, "debris_shard": 160,
	"station_perch": 1, "hauler": 1, "scow": 1, "mast": 1,
}
# What nearly every flight has. The rest is read when it is first seen, and by then it is still on its way in.
const ALWAYS := ["missile", "asteroid_a", "asteroid_b", "debris_plate", "debris_wing", "debris_strut", "debris_rock", "debris_shard",
	"drone", "dart", "fighter", "tank", "crate"]
# The planets, in the game's order: radius, how far the axis leans to the right, seconds to turn round, air, and whether it
# glows only at night. As in background.cpp.
const PLANETS := [
	["gas", 8.7, -0.30, 130.0, Color(0.42, 0.32, 0.22), false],
	["terran", 15.0, 0.35, 230.0, Color(0.24, 0.46, 0.90), true],
	["ice", 15.0, 0.20, 260.0, Color(0.30, 0.50, 0.66), false],
	["volcanic", 15.0, -0.22, 260.0, Color(0.62, 0.20, 0.08), false],
	["moon", 15.0, 0.14, 300.0, Color.BLACK, false],
]
const SKY := Vector3(0.72, 0.88, 1.2)

var flight: ShooterFlight
var at_once := false  # models are read on the spot, for pictures and recordings
var flame: Mesh
var key: DirectionalLight3D
var _like := {}
var _meshes := {}
var _loading := {}
var _edges: Array[MeshInstance3D] = []
var _spaces: Array[ShaderMaterial] = []
var _planet := Node3D.new()
var _ball: ShaderMaterial
var _air: ShaderMaterial
var _rings: MeshInstance3D
var _kind := -1


func _init(of: ShooterFlight) -> void:
	flight = of


func _ready() -> void:
	key = add_light(self)
	_space()
	_pictures()
	_like = JSON.parse_string(FileAccess.get_file_as_string("res://models/models.json"))
	for name: String in ALWAYS:
		_take(name)
	flame = _flame()
	flight.add_model("flame", flame, 64, false)
	var bubble := SphereMesh.new()
	bubble.radius = 1.0
	bubble.height = 2.0
	bubble.material = material(preload("res://shaders/bubble.gdshader"), 6)
	flight.add_model("bubble", bubble, 8, false)
	flight.add_lights(40)


static func material(shader: Shader, priority: int, values := {}) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = shader
	m.render_priority = priority
	for name: String in values:
		m.set_shader_parameter(name, values[name])
	return m


## The sun, the two lights that help it and what the hulls mirror. The hangar has the same in a world of its own.
static func add_light(to: Node, clear := false) -> DirectionalLight3D:
	var sun := DirectionalLight3D.new()
	sun.light_color = Color(1.0, 0.94, 0.86)
	sun.light_energy = 2.0
	sun.light_angular_distance = 1.0
	sun.light_specular = 0.5
	sun.shadow_enabled = true
	sun.directional_shadow_mode = DirectionalLight3D.SHADOW_ORTHOGONAL
	sun.directional_shadow_max_distance = 320.0
	sun.shadow_bias = 0.04
	sun.shadow_normal_bias = 1.2
	sun.look_at_from_position(SUN, Vector3.ZERO)
	to.add_child(sun)
	for l: Array in [[Vector3(0.95, 0.18, 0.35), Color(0.42, 0.62, 1.0), 0.9], [Vector3(0.2, 0.7, 0.8), Color(0.8, 0.75, 1.0), 0.12]]:
		var light := DirectionalLight3D.new()
		light.light_color = l[1]
		light.light_energy = l[2]
		light.look_at_from_position(l[0], Vector3.ZERO)
		to.add_child(light)
	var env := Environment.new()
	env.background_mode = Environment.BG_CLEAR_COLOR if clear else Environment.BG_COLOR
	env.background_color = Color.BLACK
	var sky := Sky.new()
	sky.sky_material = material(preload("res://shaders/studio.gdshader"), 0)
	sky.radiance_size = Sky.RADIANCE_SIZE_256
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_energy = 1.4
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	env.tonemap_exposure = 1.0
	if not clear:
		env.glow_enabled = true
		env.glow_normalized = false
		env.glow_intensity = 0.55
		env.glow_strength = 1.0
		env.glow_bloom = 0.0
		env.glow_hdr_threshold = 1.1
		env.glow_blend_mode = Environment.GLOW_BLEND_MODE_ADDITIVE
	var world := WorldEnvironment.new()
	world.environment = env
	to.add_child(world)
	return sun


# ---------------------------------------------------------------- far space

func _space() -> void:
	# Each picture of far space lies at a depth of its own, so that they move against each other when the camera does.
	for l: Array in [["backdrop", 210.0], ["stars_far", 180.0], ["stars_near", 150.0]]:
		var plane := MeshInstance3D.new()
		var mesh := PlaneMesh.new()
		mesh.size = Vector2(4000, 4000)
		var m := material(preload("res://shaders/space.gdshader"), -100 + _spaces.size(),
			{"picture": load("res://baked/%s.png" % l[0]), "mirrored": l[0] == "backdrop", "reach": 2000.0})
		mesh.material = m
		plane.mesh = mesh
		plane.position.y = -l[1]
		_spaces.append(m)
		add_child(plane)
	var ball := MeshInstance3D.new()
	var round_ := SphereMesh.new()
	round_.radial_segments = 128
	round_.rings = 64
	round_.radius = 1.0
	round_.height = 2.0
	_ball = material(preload("res://shaders/planet.gdshader"), 0)
	round_.material = _ball
	ball.mesh = round_
	ball.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	ball.name = "ball"
	_planet.add_child(ball)
	var air := MeshInstance3D.new()
	var outer: SphereMesh = round_.duplicate()
	_air = material(preload("res://shaders/air.gdshader"), -50)
	outer.material = _air
	air.mesh = outer
	air.scale = Vector3.ONE * 1.14
	_planet.add_child(air)
	_rings = MeshInstance3D.new()
	var flat := PlaneMesh.new()
	flat.size = Vector2(4, 4)
	flat.material = material(preload("res://shaders/rings.gdshader"), -49)
	_rings.mesh = flat
	_rings.basis = Basis(Vector3.UP, deg_to_rad(17.0)) * Basis(Vector3.RIGHT, deg_to_rad(-74.0))
	_rings.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_planet.add_child(_rings)
	add_child(_planet)
	# Where the field ends, for a window that shows more than it.
	for side in [-1.0, 1.0]:
		var edge := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(0.12, 0.12, View.FIELD.y * 1.6)
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.albedo_color = Color(0.35, 0.6, 1.0, 0.22)
		box.material = m
		edge.mesh = box
		edge.position.x = side * (View.FIELD.x * 0.5 + 0.1)
		edge.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_edges.append(edge)
		add_child(edge)


## What is far away is as large, and where, as the game has it, when it is looked at from above.
func lay_out(eye: Vector3) -> void:
	for i in _spaces.size():
		var depth: float = [210.0, 180.0, 150.0][i]
		var middle := eye * (-depth / eye.y)
		_spaces[i].set_shader_parameter("size", View.FIELD * (1.0 + depth / eye.y))
		_spaces[i].set_shader_parameter("middle", Vector2(middle.x, middle.z))


func show_space(s: Dictionary, eye: Vector3, with_planet: bool, with_edges: bool) -> void:
	for e in _edges:
		e.visible = with_edges
	var tint: Vector3 = s.sky * SKY
	for i in 3:
		_spaces[i].set_shader_parameter("scroll", s.scroll[i] / 900.0)
		_spaces[i].set_shader_parameter("tint", [tint, tint * 0.9, Vector3.ONE][i])
	_planet.visible = with_planet
	if not with_planet:
		return
	var look: Array = PLANETS[s.planet_kind]
	# One that is close fills a good part of the field: darker, so that shots and words stand out from it.
	var light := 0.82 * clampf(1.0 / s.planet.z, 0.5, 1.0)
	if _kind != s.planet_kind:
		_kind = s.planet_kind
		var of := "res://baked/planet_%s%s.png"
		for map: Array in [["map", ""], ["glow", "_glow"], ["clouds", "_clouds"]]:
			var path: String = of % [look[0], map[1]]
			_ball.set_shader_parameter(map[0], load(path) if ResourceLoader.exists(path) else null)
		for m: ShaderMaterial in [_ball, _air]:
			m.set_shader_parameter("air", look[4])
		_ball.set_shader_parameter("night_glow", look[5])
		_rings.visible = look[0] == "gas"
	_ball.set_shader_parameter("light", light)
	_air.set_shader_parameter("light", light * 0.8)
	(_rings.mesh as PlaneMesh).material.set_shader_parameter("light", light)
	var turned := fposmod(s.clock / look[3], 1.0)
	_ball.set_shader_parameter("drift", -fposmod(0.35 * s.clock / look[3], 1.0))
	var depth := 90.0
	var at := Vector3(s.planet.x - 300.0, 0, s.planet.y - 450.0) * 0.1
	_planet.position = at + (at - eye) * (depth / eye.y)
	_planet.scale = Vector3.ONE * look[1] * s.planet.z * (1.0 + depth / eye.y)
	_planet.get_node("ball").basis = Basis(Vector3.UP, -look[2]) * Basis(Vector3.RIGHT, deg_to_rad(-75.0)) * Basis(Vector3.UP, TAU * turned)


# ---------------------------------------------------------------- what flies

func _pictures() -> void:
	var sheets: Array[Texture2D] = []
	var sizes := []
	for name in ["shots", "sprites", "blasts", "sky"]:
		var t: Texture2D = load("res://baked/%s.png" % name)
		sheets.append(t)
		sizes.append(Vector2(t.get_size()))
	flight.load_pictures("res://baked/pictures.txt", sizes)
	# In the sky, then smoke, blasts and what can be picked up; then light over the ships; then what has to be dodged.
	var order := [[-20, -18, -19, -30], [10, 12, 11, 9], [20, 22, 21, 19]]
	for layer in 3:
		for i in 4:
			var shader: Shader = preload("res://shaders/picture.gdshader") if layer == 0 else preload("res://shaders/picture_over.gdshader")
			var bright: float = [1.5, 1.0, 1.9, 1.0][i]
			flight.add_layer(layer, i, material(shader, order[layer][i], {"sheet": sheets[i], "bright": bright}))


## Reads the models that have been asked for since the last time, and hands over those that are ready.
func stock() -> void:
	for name in flight.take_wanted():
		if at_once:
			_take(name)
			continue
		var files := _files(name)
		for path: String in files.values():
			ResourceLoader.load_threaded_request(path)
		_loading[name] = files
	for name: String in _loading.keys():
		var ready := true
		for path: String in _loading[name].values():
			ready = ready and ResourceLoader.load_threaded_get_status(path) != ResourceLoader.THREAD_LOAD_IN_PROGRESS
		if ready:
			_loading.erase(name)
			_take(name)
			break  # one a frame is enough


func _take(name: String) -> void:
	flight.add_model(name, mesh(name), MOST.get(name, 1 if name.begins_with("player_") else 24), not name.begins_with("debris") and not name.begins_with("ghost_"))


## The file of each part of a model. What it has in common with the one it is like is there.
func _files(name: String) -> Dictionary:
	var ghost := name.begins_with("ghost_")
	name = name.trim_prefix("ghost_")
	var parts := {}
	for part: String in ["glb", "colour", "lamps"] if ghost else ["glb", "colour", "orm", "normal", "lamps"]:
		var of: String = _like.get(name, {}).get(part, name)
		parts[part] = "res://models/%s.glb" % of if part == "glb" else "res://models/%s_%s.webp" % [of, part]
	if name == "ring":  # its lamps when a part of it is full, and when all of it is
		parts["lamps_part"] = _files("ring_amber").lamps
		parts["lamps_full"] = _files("ring_green").lamps
	return parts


## The mesh of a model with its material. With `alone` it is for a MeshInstance3D, and not one of many.
func mesh(name: String, alone := false) -> ArrayMesh:
	var key := name + ("!" if alone else "")
	if _meshes.has(key):
		return _meshes[key]
	var file := _files(name)
	var scene: Node = (load(file.glb) as PackedScene).instantiate()
	var found := scene.find_children("*", "MeshInstance3D", true, false)
	var made: ArrayMesh = (found[0] as MeshInstance3D).mesh.duplicate()
	scene.free()
	var m: ShaderMaterial
	if name.begins_with("ghost_"):
		m = material(preload("res://shaders/ghost.gdshader"), 7, {"paint": load(file.colour), "lamps": load(file.lamps)})
	else:
		var shader := preload("res://shaders/ship.gdshader")
		if name.begins_with("boss_"):
			shader = preload("res://shaders/boss.gdshader")
		elif name.begins_with("yard_wing_"):
			shader = preload("res://shaders/skin.gdshader")
		elif name == "ring":
			shader = preload("res://shaders/ring.gdshader")
		m = material(shader, 0, {"paint": load(file.colour), "surface": load(file.orm), "bumps": load(file.normal), "lamps": load(file.lamps), "alone": alone})
		if name == "ring":
			m.set_shader_parameter("lamps_part", load(file.lamps_part))
			m.set_shader_parameter("lamps_full", load(file.lamps_full))
		elif name in ["crate", "dock"]:
			m.set_shader_parameter("coloured_lamps", true)
	made.surface_set_material(0, m)
	_meshes[key] = made
	return made


## A spindle one unit long, whose V goes from 0 at the nozzle to 1 at its tip.
func _flame() -> Mesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var rings := 12
	var spokes := 20
	for r in rings + 1:
		var v := float(r) / rings
		var wide := (0.75 + 0.25 * sin(minf(v * 5.0, 1.0) * PI * 0.5)) * pow(1.0 - v, 0.6)
		for s in spokes + 1:
			var a := TAU * s / spokes
			st.set_normal(Vector3(cos(a), sin(a), 0))
			st.set_uv(Vector2(float(s) / spokes, v))
			st.add_vertex(Vector3(cos(a) * wide, sin(a) * wide, v))
	for r in rings:
		for s in spokes:
			var a := r * (spokes + 1) + s
			var b := a + spokes + 1
			for i in [a, b, a + 1, a + 1, b, b + 1]:
				st.add_index(i)
	st.set_material(material(preload("res://shaders/flame.gdshader"), 5))
	return st.commit()
