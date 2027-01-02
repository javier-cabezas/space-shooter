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
const STARS := [  # the star near each of them: the light on the hulls, and its colour in the sky
	Color(1.0, 0.84, 0.64), Color(1.0, 0.94, 0.84), Color(0.80, 0.90, 1.0), Color(1.0, 0.76, 0.58), Color(0.93, 0.95, 1.0),
]
const STAR_AT := Vector2(16, 232)  # on the field as seen from above, where the light comes from
const STEADY := 0.97  # how much of the way the camera goes what is far off goes along, so that it hardly moves in the picture
const CLOUDS := 210.0  # how far under the field they are
const SKY := Vector3(0.72, 0.88, 1.2)

var flight: ShooterFlight
var at_once := false  # models are read on the spot, for pictures and recordings
var flame: Mesh
var key: DirectionalLight3D
var _like := {}
var _meshes := {}
var _loading := {}
var _edges: Array[MeshInstance3D] = []
var _far_plane: MeshInstance3D
var _clouds: ShaderMaterial
var _stars: ShaderMaterial
var _dust: ShaderMaterial
var _scroll := 0.0
var _whose := Vector2i(-1, 0)
var _travel := 0.0  # in seconds of the usual speed
var _fire: ShaderMaterial
var _sky_points: MultiMesh
var _haste := 1.0   # and how fast that is now
var _planet := Node3D.new()
var parts := {}  # what costs.gd can leave out, by name
var taken: Array[String] = []  # the models that were made ready, for who measures
var _ball: ShaderMaterial
var _air: ShaderMaterial
var _rings: MeshInstance3D
var _kind := -1
var _star: MeshInstance3D
var _star_look: ShaderMaterial
var _nova: DirectionalLight3D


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
	flight.add_model("comet", _comet(), 8, false)
	_bursts()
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
	sun.light_energy = 2.9
	sun.light_angular_distance = 1.0
	sun.light_specular = 0.8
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
	env.ambient_light_energy = 1.1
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

## Points of light that the shader places by their number.
func _points(many: int, priority: int, values: Dictionary) -> ShaderMaterial:
	var square := PlaneMesh.new()
	square.size = Vector2.ONE
	var m := material(preload("res://shaders/stars.gdshader"), priority, values)
	square.material = m
	var all := MultiMesh.new()
	all.transform_format = MultiMesh.TRANSFORM_3D
	all.mesh = square
	all.instance_count = many
	var points := MultiMeshInstance3D.new()
	points.multimesh = all
	points.custom_aabb = AABB(Vector3(-9000, -3000, -9000), Vector3(18000, 3100, 18000))
	points.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(points)
	return m


func _space() -> void:
	# The clouds are a picture far under the field. The stars are all over the space behind the planet, and dust goes by in front of it.
	_far_plane = MeshInstance3D.new()
	var clouds := PlaneMesh.new()
	clouds.size = Vector2(4000, 4000)
	_clouds = material(preload("res://shaders/space.gdshader"), -100, {"picture": load("res://baked/backdrop.png")})
	clouds.material = _clouds
	_far_plane.mesh = clouds
	add_child(_far_plane)
	_stars = _points(36000, -99, {})
	_sky_points = (get_child(-1) as MultiMeshInstance3D).multimesh
	_dust = _points(2600, -25, {"dust": true, "depths": Vector2(9, 110), "reach": Vector4(-1.6, 1.6, -2.6, 0.7), "size": 0.8, "bright": 0.3,
		"tint": Vector3(0.62, 0.72, 0.95)})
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
	_rings.basis = Basis(Vector3.UP, deg_to_rad(17.0)) * Basis(Vector3.RIGHT, deg_to_rad(-62.0))
	_rings.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_planet.add_child(_rings)
	add_child(_planet)
	parts.merge({"clouds": _far_plane, "stars": get_child(_far_plane.get_index() + 1), "dust": get_child(_far_plane.get_index() + 2), "planet": ball, "its air": air, "its rings": _rings})
	_star = MeshInstance3D.new()
	var square := PlaneMesh.new()
	square.size = Vector2.ONE
	_star_look = material(preload("res://shaders/star.gdshader"), -70)
	square.material = _star_look
	square.custom_aabb = AABB(Vector3.ONE * -1.0, Vector3.ONE * 2.0)  # it is drawn twice as large, and faces the eye
	_star.mesh = square
	_star.scale = Vector3.ONE * 40.0
	_star.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_star)
	parts["the star"] = _star
	_nova = DirectionalLight3D.new()
	_nova.light_color = Color(0.72, 0.84, 1.0)
	_nova.visible = false
	add_child(_nova)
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
func lay_out(eye: Vector3, wide: float) -> void:
	var out := maxf(1.0, wide / 1.7)  # a very wide window sees farther to the sides
	_stars.set_shader_parameter("reach", Vector4(-1.9 * out, 1.9 * out, -2.9, 0.6))
	_dust.set_shader_parameter("reach", Vector4(-1.6 * out, 1.6 * out, -2.6, 0.7))
	flight.set_resting_eye(eye)
	_clouds.set_shader_parameter("eye", eye)
	for m: ShaderMaterial in [_stars, _dust]:
		m.set_shader_parameter("eye_height", eye.y)


## 0 is for the weakest graphics chips and 2 for the strong ones.
func set_quality(to: int) -> void:
	_fire.set_shader_parameter("steps", [8, 12, 16][to])
	_fire.set_shader_parameter("fine", to > 0)
	flight.set_most_lights([16, 28, 40][to])
	key.light_angular_distance = 1.0 if to == 2 else 0.0  # a shadow whose edge gets softer with the distance takes many looks at it
	_sky_points.visible_instance_count = [14000, 24000, 36000][to]


## `eye` is where the camera rests, and `off` how far from its usual place it is now.
func show_space(s: Dictionary, eye: Vector3, off: Vector3, with_planet: bool, with_edges: bool, delta: float) -> void:
	var along := off * STEADY
	flight.set_far_shift(along)
	_stars.set_shader_parameter("along", along)
	_far_plane.position = along + Vector3(0, -CLOUDS, 0)  # it stays behind the planet
	for e in _edges:
		e.visible = with_edges
	_clouds.set_shader_parameter("scroll", s.scroll[0] / 900.0)
	_clouds.set_shader_parameter("tint", s.sky * SKY)
	# The game counts how far the sky has gone by, and starts over every two screens. Here it goes on.
	var gone := fposmod(s.scroll[2] - _scroll, 1800.0)
	_scroll = s.scroll[2]
	var sky := Vector2i(s.flights, 1 if s.flying else 0)
	if sky != _whose or gone > 200.0:  # the sky of another flight, or of the menus, or a jump between two pictures
		_whose = sky
		gone = 0.0
		if _travel > 3600.0:
			_travel = 0.0  # the numbers would get too large to be exact
	_travel += gone / 55.0
	if not s.flying or s.screen in ["playing", "over"]:  # while it waits, the streaks stay as they are
		_haste = lerpf(_haste, gone / 55.0 / maxf(delta, 0.001), 1.0 - exp(-delta * 12.0))
	for l: Array in [[_stars, 1.9], [_dust, 10.0]]:
		l[0].set_shader_parameter("travel", _travel * l[1])
		l[0].set_shader_parameter("trail", _haste * l[1] * 0.02)
	_planet.visible = with_planet
	_star.visible = with_planet
	_nova.visible = false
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
	var star: Color = STARS[s.planet_kind]
	key.light_color = star
	_star_look.set_shader_parameter("tint", star)
	var there := Vector3(STAR_AT.x - 300.0, 0, STAR_AT.y - 450.0) * 0.1
	_star.position = there + (there - eye) * (170.0 / eye.y) + along
	# One that blows up in the distance throws its light on the hulls too.
	var burst: Vector3 = s.nova
	_nova.visible = burst.z > 0.02
	if _nova.visible:
		_nova.light_energy = 2.6 * burst.z
		_nova.look_at_from_position(Vector3(burst.x, 0.35, burst.y), Vector3.ZERO, Vector3.FORWARD)
	_ball.set_shader_parameter("light", light)
	_air.set_shader_parameter("light", light * 0.8)
	(_rings.mesh as PlaneMesh).material.set_shader_parameter("light", light)
	var turned := fposmod(s.clock / look[3], 1.0)
	_ball.set_shader_parameter("drift", -fposmod(0.35 * s.clock / look[3], 1.0))
	var depth := 90.0
	var at := Vector3(s.planet.x - 300.0, 0, s.planet.y - 450.0) * 0.1
	_planet.position = at + (at - eye) * (depth / eye.y) + along
	_planet.scale = Vector3.ONE * look[1] * s.planet.z * (1.0 + depth / eye.y)
	_planet.get_node("ball").basis = Basis(Vector3.UP, -look[2]) * Basis(Vector3.RIGHT, deg_to_rad(-75.0)) * Basis(Vector3.UP, TAU * turned)


# ---------------------------------------------------------------- what flies

func _pictures() -> void:
	var sheets: Array[Texture2D] = []
	var sizes := []
	for name in ["shots", "sprites", "sky"]:
		var t: Texture2D = load("res://baked/%s.png" % name)
		sheets.append(t)
		sizes.append(Vector2(t.get_size()))
	flight.load_pictures("res://baked/pictures.txt", sizes)
	# In the sky, then glows and what can be picked up; then light over the ships; then what has to be dodged.
	var order := [[-20, -18, -30], [10, 12, 9], [20, 22, 19]]
	for layer in 3:
		for i in 3:
			var shader: Shader = preload("res://shaders/picture.gdshader") if layer == 0 else preload("res://shaders/picture_over.gdshader")
			var bright: float = [1.5, 1.0, 1.0][i]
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
	taken.append(name)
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


## What an explosion is made of: a fireball, embers that fly out of it and the shock that runs ahead. And the shots.
func _bursts() -> void:
	var lumps := FastNoiseLite.new()
	lumps.seed = 5
	lumps.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	lumps.frequency = 0.07
	lumps.fractal_octaves = 4
	var cube := ImageTexture3D.new()
	var slices := lumps.get_seamless_image_3d(48, 48, 48)
	cube.create(slices[0].get_format(), 48, 48, 48, false, slices)
	var square := PlaneMesh.new()
	square.size = Vector2.ONE
	square.custom_aabb = AABB(Vector3.ONE * -1.0, Vector3.ONE * 2.0)
	# Under what can be picked up, the shields, the beams and the bars of what is hurt, which it would cover.
	_fire = material(preload("res://shaders/burst.gdshader"), -19, {"lumps": cube})
	square.material = _fire
	flight.add_model("burst", square, 64, false)
	flight.add_model("spray", _spray_mesh(), 64, false)
	var flat := PlaneMesh.new()
	flat.size = Vector2(2, 2)
	flat.material = material(preload("res://shaders/shock.gdshader"), 12)
	flight.add_model("shock", flat, 24, false)
	for l: Array in [["bolt", 12, 256], ["enemy_bolt", 21, 512]]:
		var long_ := PlaneMesh.new()
		long_.size = Vector2(2, 2)
		long_.custom_aabb = AABB(Vector3.ONE * -6.0, Vector3.ONE * 12.0)
		long_.material = material(preload("res://shaders/bolt.gdshader"), l[1])
		flight.add_model(l[0], long_, l[2], false)


func _spray_mesh() -> Mesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 80:
		for corner: Vector2 in [Vector2(0, 0), Vector2(1, 0), Vector2(0, 1), Vector2(1, 0), Vector2(1, 1), Vector2(0, 1)]:
			st.set_uv(corner)
			st.set_uv2(Vector2(i, 0))
			st.add_vertex(Vector3(corner.x, 0, corner.y))
	var bits := st.commit()
	bits.custom_aabb = AABB(Vector3.ONE * -3.0, Vector3.ONE * 6.0)
	bits.surface_set_material(0, material(preload("res://shaders/spray.gdshader"), 21))
	return bits


## The head of a comet, its gas, its trail and the grains in it, as squares and bands that the shader lays out.
func _comet() -> Mesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var first := 0
	var parts := [[2, 0, 56], [1, 0, 12]]
	for i in 150:
		parts.append([3, i, 1])
	parts.append([0, 0, 1])
	for part: Array in parts:
		for row: int in part[2] + 1:
			for x in 2:
				st.set_uv(Vector2(x, float(row) / part[2]))
				st.set_uv2(Vector2(part[0], part[1]))
				st.add_vertex(Vector3(x, 0, row))
		for row: int in part[2]:
			var a := first + row * 2
			for i in [a, a + 1, a + 2, a + 1, a + 3, a + 2]:
				st.add_index(i)
		first += (part[2] + 1) * 2
	var made := st.commit()
	made.custom_aabb = AABB(Vector3.ONE * -2.0, Vector3.ONE * 4.0)
	made.surface_set_material(0, material(preload("res://shaders/comet.gdshader"), -60))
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
