extends Node3D
## One mission of the game, Tryouts, in real time 3D. ShooterFlight runs the game's own rules; this builds the scene that
## it is seen in, and the few screens around it. For what can follow `--` on the command line, see README.md.

enum Screen { TITLE, FLYING, PAUSED, RESULT }

const FIELD_ASPECT := 2.0 / 3.0
const SUN := Vector3(-0.75, 0.95, -0.55)
# How many of each may be seen at once.
const MODELS := {
	"player_lance": 1, "wing_tanaka": 2, "wing_bear": 2, "wing_hale": 2, "captain": 2, "missile": 64, "mine": 24,
	"drone": 64, "drone_gunner": 64, "drone_weaver": 64, "dart": 48, "target": 32, "target_face": 32, "asteroid_a": 24, "asteroid_b": 24,
	"debris_plate": 160, "debris_wing": 160, "debris_strut": 160, "debris_rock": 160, "debris_shard": 160,
}

var flight := ShooterFlight.new()
var view := View.new()
var controls := Controls.new()
var hud := ShooterHud.new()
var words := Control.new()
var flash := ColorRect.new()
var sound := ShooterSound.new()
var show := MeshInstance3D.new()  # the Lance on the title
var edges: Array[MeshInstance3D] = []
var spaces: Array[ShaderMaterial] = []
var planet: Node3D
var screen := Screen.TITLE
var seed_ := 1
var title_time := 0.0
var swoop := 0.0
var leaving := 0.0
var args := {}
var shots: Array[float] = []
var bench: Array[float] = []
var bench_gpu := 0.0
var flown := 0.0


func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		var part := a.trim_prefix("--").split("=")
		args[part[0]] = part[1] if part.size() > 1 else ""
	_light()
	_space()
	add_child(view)
	add_child(flight)
	flight.set_camera(view)
	_pictures()
	_models()
	flight.add_lights(40)
	_sound()
	_overlay()
	get_viewport().size_changed.connect(_lay_out)
	_lay_out()
	if args.has("size"):
		var size: PackedStringArray = args["size"].split("x")
		get_window().size = Vector2i(int(size[0]), int(size[1]))
	if args.has("full"):
		get_window().mode = Window.MODE_EXCLUSIVE_FULLSCREEN
	seed_ = int(args["seed"]) if args.has("seed") else int(Time.get_unix_time_from_system())
	view.behind = args.has("behind")
	flight.set_demo(args.has("demo"))
	if args.has("bench"):
		DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
		RenderingServer.viewport_set_measure_render_time(get_viewport().get_viewport_rid(), true)
	for t in args.get("shots", "").split(",", false):
		shots.append(float(t))
	if args.has("demo") or args.has("act"):
		_fly(int(args.get("act", "0")))
		if args.has("act"):
			swoop = 0.0
	else:
		_title()


# ---------------------------------------------------------------- the scene

func _light() -> void:
	var key := DirectionalLight3D.new()
	key.light_color = Color(1.0, 0.94, 0.86)
	key.light_energy = 2.0
	key.light_angular_distance = 1.0
	key.light_specular = 0.5
	key.shadow_enabled = true
	key.directional_shadow_mode = DirectionalLight3D.SHADOW_ORTHOGONAL
	key.directional_shadow_max_distance = 320.0
	key.shadow_bias = 0.04
	key.shadow_normal_bias = 1.2
	key.look_at_from_position(SUN, Vector3.ZERO)
	add_child(key)
	for l: Array in [[Vector3(0.95, 0.18, 0.35), Color(0.42, 0.62, 1.0), 0.9], [Vector3(0.2, 0.7, 0.8), Color(0.8, 0.75, 1.0), 0.12]]:
		var light := DirectionalLight3D.new()
		light.light_color = l[1]
		light.light_energy = l[2]
		light.look_at_from_position(l[0], Vector3.ZERO)
		add_child(light)
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color.BLACK
	var sky := Sky.new()
	var studio := ShaderMaterial.new()
	studio.shader = preload("res://shaders/studio.gdshader")
	sky.sky_material = studio
	sky.radiance_size = Sky.RADIANCE_SIZE_256
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_energy = 1.4
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	env.tonemap_exposure = 1.0
	env.glow_enabled = true
	env.glow_normalized = false
	env.glow_intensity = 0.55
	env.glow_strength = 1.0
	env.glow_bloom = 0.0
	env.glow_hdr_threshold = 1.1
	env.glow_blend_mode = Environment.GLOW_BLEND_MODE_ADDITIVE
	var world := WorldEnvironment.new()
	world.environment = env
	add_child(world)


func _material(shader: Shader, priority: int, values := {}) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = shader
	m.render_priority = priority
	for name: String in values:
		m.set_shader_parameter(name, values[name])
	return m


func _space() -> void:
	# Each picture of far space lies at a depth of its own, so that they move against each other when the camera does.
	var sky := Vector3(0.72, 0.88, 1.2)
	for l: Array in [["backdrop", 210.0, sky], ["stars_far", 180.0, sky * 0.9], ["stars_near", 150.0, Vector3.ONE]]:
		var plane := MeshInstance3D.new()
		var mesh := PlaneMesh.new()
		mesh.size = Vector2(4000, 4000)
		var m := _material(preload("res://shaders/space.gdshader"), -100 + spaces.size(),
			{"picture": load("res://baked/%s.png" % l[0]), "tint": l[2], "mirrored": l[0] == "backdrop", "reach": 2000.0})
		mesh.material = m
		plane.mesh = mesh
		plane.position.y = -l[1]
		plane.set_meta("depth", l[1])
		spaces.append(m)
		add_child(plane)
	planet = Node3D.new()
	var ball := MeshInstance3D.new()
	var round_ := SphereMesh.new()
	round_.radial_segments = 128
	round_.rings = 64
	round_.radius = 1.0
	round_.height = 2.0
	round_.material = _material(preload("res://shaders/planet.gdshader"), 0, {"map": load("res://baked/planet_ice.png"), "light": 0.48})
	ball.mesh = round_
	ball.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	ball.name = "ball"
	planet.add_child(ball)
	var air := MeshInstance3D.new()
	var outer: SphereMesh = round_.duplicate()
	outer.material = _material(preload("res://shaders/air.gdshader"), -50, {"light": 0.4})
	air.mesh = outer
	air.scale = Vector3.ONE * 1.14
	planet.add_child(air)
	add_child(planet)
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
		edges.append(edge)
		add_child(edge)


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
			flight.add_layer(layer, i, _material(shader, order[layer][i], {"sheet": sheets[i], "bright": bright}))


func _models() -> void:
	var ship := preload("res://shaders/ship.gdshader")
	for file in ResourceLoader.list_directory("res://models"):
		if file.get_extension() != "glb":
			continue
		var name := file.get_basename()
		var scene: Node = (load("res://models/" + file) as PackedScene).instantiate()
		var found := scene.find_children("*", "MeshInstance3D", true, false)
		var mesh: ArrayMesh = (found[0] as MeshInstance3D).mesh.duplicate()
		var of := "res://models/%s_%%s.webp" % name
		var m := _material(ship, 0, {
			"paint": load(of % "colour"), "surface": load(of % "orm"), "bumps": load(of % "normal"), "lamps": load(of % "lamps"),
		})
		mesh.surface_set_material(0, m)
		flight.add_model(name, mesh, MODELS.get(name, 24), not name.begins_with("debris"))
		if name == "player_lance":
			var own: ArrayMesh = mesh.duplicate()
			var lit: ShaderMaterial = m.duplicate()
			lit.set_shader_parameter("alone", true)
			own.surface_set_material(0, lit)
			show.mesh = own
			add_child(show)
		scene.free()
	flight.add_model("flame", _flame(), 32, false)
	var bubble := SphereMesh.new()
	bubble.radius = 1.0
	bubble.height = 2.0
	bubble.material = _material(preload("res://shaders/bubble.gdshader"), 6)
	flight.add_model("bubble", bubble, 4, false)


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
	st.set_material(_material(preload("res://shaders/flame.gdshader"), 5))
	return st.commit()


func _sound() -> void:
	sound.load("res://baked")
	var player := AudioStreamPlayer.new()
	player.stream = sound
	add_child(player)
	player.play()
	flight.set_sound(sound)


func _overlay() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	flash.color = Color(1, 1, 1, 0)
	flash.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(flash)
	var font: Texture2D = load("res://baked/font.png")
	hud.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	hud.set_flight(flight)
	hud.set_pictures(font, FileAccess.get_file_as_string("res://baked/font.txt").strip_edges(false, true).trim_suffix("\n"), load("res://baked/sprites.png"))
	words.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	words.draw.connect(_draw_words)
	for c: Control in [hud, words]:
		c.mouse_filter = Control.MOUSE_FILTER_IGNORE
		layer.add_child(c)


func _lay_out() -> void:
	var size := get_viewport().get_visible_rect().size
	if size.x < 1.0 or size.y < 1.0:
		return  # minimized
	# Above this many pixels the scene is drawn smaller and sharpened up to the window. The HUD never is.
	var scale_ := clampf(sqrt(float(args.get("pixels", "2400000")) / (size.x * size.y)), 0.5, 1.0)
	get_viewport().scaling_3d_mode = Viewport.SCALING_3D_MODE_FSR if scale_ < 1.0 else Viewport.SCALING_3D_MODE_BILINEAR
	get_viewport().scaling_3d_scale = scale_
	var tall := minf(size.y, size.x / FIELD_ASPECT)
	var part := Vector2(tall * FIELD_ASPECT, tall)
	flash.size = size
	for c: Control in [hud, words]:
		c.size = part
		c.position = (size - part) * 0.5
	for e in edges:
		e.visible = size.x / size.y > FIELD_ASPECT * 1.12
	# What is far away is as large, and where, as the game has it, when it is looked at from above.
	var rest := view.resting()
	var eye := rest.origin
	var on_field := func(p: Vector3, depth: float) -> Vector3: return p + (p - eye) * (depth / eye.y)
	for i in spaces.size():
		var depth: float = [210.0, 180.0, 150.0][i]
		var middle: Vector3 = on_field.call(Vector3.ZERO, depth)
		spaces[i].set_shader_parameter("size", View.FIELD * (1.0 + depth / eye.y))
		spaces[i].set_shader_parameter("middle", Vector2(middle.x, middle.z))


# ---------------------------------------------------------------- flow

func _title() -> void:
	screen = Screen.TITLE
	flight.stop()
	show.visible = true
	title_time = 0.0
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	controls.forget()


func _fly(act: int, again := false) -> void:
	screen = Screen.FLYING
	show.visible = false
	if again:
		flight.retry_act(seed_)
	else:
		flight.start(seed_, act)
	seed_ += 1
	flown = 0.0
	swoop = 1.0 if act == 0 and not again else 0.0
	leaving = 0.0
	view.close = swoop
	view.close_from = Vector3(-6, 13, 13)
	controls.forget()
	controls.new_flight()
	Input.mouse_mode = Input.MOUSE_MODE_HIDDEN


func _pause(on: bool) -> void:
	screen = Screen.PAUSED if on else Screen.FLYING
	flight.set_waiting(on)
	controls.forget()
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE if on else Input.MOUSE_MODE_HIDDEN


func _notification(what: int) -> void:
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT and screen == Screen.FLYING and not (args.has("demo") or args.has("bench") or args.has("shots")):
		_pause(true)


func _input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		match event.physical_keycode if event.physical_keycode != KEY_NONE else event.keycode:
			KEY_V:
				view.behind = not view.behind
			KEY_F11:
				var full := get_window().mode != Window.MODE_WINDOWED
				get_window().mode = Window.MODE_WINDOWED if full else Window.MODE_FULLSCREEN
			KEY_ESCAPE:
				_back()
			KEY_P when screen in [Screen.FLYING, Screen.PAUSED]:
				_back()
			KEY_R when screen == Screen.PAUSED:
				_fly(0)
			KEY_Q when screen == Screen.PAUSED:
				_title()
	if event is InputEventJoypadButton and event.pressed:
		if event.button_index == JOY_BUTTON_START:
			if screen in [Screen.FLYING, Screen.PAUSED]:
				_back()
			else:
				controls.pressed |= Controls.FIRE  # it starts as well
		elif event.button_index == JOY_BUTTON_B and screen != Screen.FLYING:
			_back()
			return  # in the flight it goes back to, it is the Rail Lance
		elif event.button_index == JOY_BUTTON_LEFT_STICK:
			view.behind = not view.behind
	controls.handle(event, view)


func _back() -> void:
	match screen:
		Screen.TITLE: get_tree().quit()
		Screen.FLYING when not flight.state().ending: _pause(true)
		Screen.PAUSED: _pause(false)
		Screen.RESULT: _title()


func _process(delta: float) -> void:
	if not shots.is_empty():
		delta = 1.0 / 60.0
	if screen != Screen.FLYING and controls.pressed & Controls.FIRE:
		match screen:
			Screen.TITLE: _fly(0)
			Screen.PAUSED: _pause(false)
			Screen.RESULT:
				var s := flight.state()
				_fly(0, s.lost and s.can_retry_act)
		controls.pressed = 0
	if not shots.is_empty():  # nothing between the pictures is looked at
		while _until_shot() > delta * 3.0 and screen == Screen.FLYING:
			_advance(delta)
			view.follow(delta, flight.ship_transform())
	if args.has("from") and flown == 0.0:  # a recording that starts later
		flight.set_sound(null)
		while flown < float(args["from"]) and screen == Screen.FLYING:
			_advance(1.0 / 60.0)
			view.follow(1.0 / 60.0, flight.ship_transform())
		flight.set_sound(sound)
	if args.has("turn") and flown >= float(args["turn"]):
		view.behind = not view.behind
		args.erase("turn")
	_advance(delta)
	_see(delta)
	words.queue_redraw()
	hud.queue_redraw()
	hud.visible = screen in [Screen.FLYING, Screen.PAUSED] and swoop < 0.35
	_report(delta)


func _advance(delta: float) -> void:
	flight.advance(delta, controls.axes(view), controls.held(), controls.take_pressed() if screen == Screen.FLYING else 0)
	if screen != Screen.FLYING:
		return
	flown += delta
	var s := flight.state()
	if swoop > 0.0 and s.time > 0.9:
		swoop = maxf(swoop - delta / 2.2, 0.0)
	if s.won and s.won_age > 1.0:
		leaving = minf(leaving + delta / 1.4, 0.8)
		view.close_from = Vector3(5, 16, 17)
	view.close = maxf(swoop, leaving)
	var jolt := flight.take_jolt()
	view.shake = maxf(view.shake, jolt)
	controls.rumble(jolt)
	if s.finished:
		screen = Screen.RESULT
		controls.forget()
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _see(delta: float) -> void:
	title_time += delta
	var s := flight.state()
	if screen == Screen.TITLE:
		# The Lance, right up close, turning.
		show.transform = Transform3D(Basis(Vector3.UP, title_time * 0.5) * Basis(Vector3.BACK, 0.35 * sin(title_time * 0.7)), Vector3.ZERO)
		var tall := get_viewport().get_visible_rect().size.max(Vector2.ONE)
		view.look_at_from_position(Vector3(0, 7.5, 9.5) * maxf(1.0, 0.72 * tall.y / tall.x), Vector3(0, 0.0, 0.6))
		view.fov = 40.0
	elif screen != Screen.PAUSED:
		view.follow(delta, flight.ship_transform())
	var scroll: Vector3 = s.scroll if s.flying else Vector3(title_time * 6.0, title_time * 14.0, title_time * 30.0)
	for i in 3:
		spaces[i].set_shader_parameter("scroll", scroll[i] / 900.0)
	planet.visible = s.flying
	if s.flying:
		var depth := 90.0
		var eye := view.resting().origin
		var at := Vector3(s.planet.x - 300.0, 0, s.planet.y - 450.0) * 0.1
		var far_ := 1.0 + depth / eye.y
		planet.position = at + (at - eye) * (depth / eye.y)
		planet.scale = Vector3.ONE * 15.0 * s.planet.z * far_
		planet.get_node("ball").basis = Basis(Vector3.BACK, -0.2) * Basis(Vector3.RIGHT, deg_to_rad(75.0)) * Basis(Vector3.UP, TAU * s.time / 260.0)
	flash.color.a = 0.55 * s.flash if s.flying else 0.0


# ---------------------------------------------------------------- words

func _draw_words() -> void:
	words.draw_set_transform(Vector2.ZERO, 0.0, words.size / Vector2(480, 720))
	var say := func(text: String, y: float, pixel: float, colour: Color) -> void:
		hud.text_at(words, text, 240, y, pixel, colour, 1)
	var bright := Color(1.0, 0.93, 0.8)
	var calm := Color(0.72, 0.78, 0.9, 0.9)
	var gold := Color(1.0, 0.77, 0.4)
	var pad := controls.on_pad
	match screen:
		Screen.TITLE:
			say.call("SPACE SHOOTER", 70, 5, bright)
			say.call("TRYOUTS, IN GODOT", 118, 2.2, gold)
			if fmod(title_time, 1.2) < 0.85:
				say.call("PRESS %s TO FLY" % ("A" if pad else "ENTER"), 520, 2.5, bright)
			var rows := ["LEFT STICK: MOVE   RIGHT STICK: AIM", "A: FIRE   B: RAIL LANCE, HOLD TO CHARGE   Y: BOMB",
				"PRESS LEFT STICK: CAMERA   START: PAUSE"] if pad else ["WASD OR ARROWS: MOVE   MOUSE: AIM", "SPACE OR LEFT CLICK: FIRE",
				"SHIFT OR RIGHT CLICK: RAIL LANCE, HOLD TO CHARGE", "CTRL: BOMB   V: CAMERA   F11: FULL SCREEN   ESC: QUIT"]
			for i in rows.size():
				say.call(rows[i], 580 + 20 * i, 1.4, calm)
		Screen.PAUSED:
			words.draw_rect(Rect2(0, 0, 480, 720), Color(0, 0, 0.03, 0.6))
			say.call("PAUSED", 260, 5, bright)
			say.call("%s: GO ON" % ("A" if pad else "ENTER"), 340, 2, calm)
			say.call("R: START AGAIN", 366, 2, calm)
			say.call("Q: LEAVE", 392, 2, calm)
		Screen.RESULT:
			var s := flight.state()
			words.draw_rect(Rect2(0, 0, 480, 720), Color(0, 0, 0.03, 0.55))
			say.call("MISSION COMPLETE" if s.won else "MISSION FAILED", 210, 4, gold if s.won else Color(1, 0.45, 0.35))
			if not s.won and s.loss != "":
				say.call(s.loss, 254, 1.8, calm)
			var rows := ["SCORE %d" % s.score, "TIME %d:%02d" % [int(s.seconds) / 60, int(s.seconds) % 60]]
			if s.bonus:
				rows.append("BONUS WON")
			for i in rows.size():
				say.call(rows[i], 300 + 28 * i, 2.2, bright)
			var go := "A" if pad else "ENTER"
			say.call("%s: %s" % [go, "TRY THE ACT AGAIN" if s.lost and s.can_retry_act else "FLY AGAIN"], 460, 2, calm)
			say.call("%s: TITLE" % ("B" if pad else "ESC"), 486, 2, calm)


# ---------------------------------------------------------------- pictures and measurements

## How long it still is until the next picture. With --won they are timed from the moment the mission is won.
func _until_shot() -> float:
	if screen == Screen.TITLE:
		return shots[0] - title_time
	if args.has("won") and screen == Screen.FLYING:
		var s := flight.state()
		return shots[0] - s.won_age if s.won else 1000.0
	return shots[0] - flown if screen == Screen.FLYING else 0.0


func _report(delta: float) -> void:
	if not shots.is_empty() and _until_shot() <= delta * 0.5:
		var t: float = shots.pop_front()
		await RenderingServer.frame_post_draw
		var path := "%s/%s.png" % [args.get("out", "."), "%s_%05.1f" % [args.get("name", "shot"), t]]
		get_viewport().get_texture().get_image().save_png(path)
		print("textures %d MB, all %d MB" % [RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TEXTURE_MEM_USED) / 1048576, RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_VIDEO_MEM_USED) / 1048576])
		print("saved ", path, "  screen ", Screen.keys()[screen], "  act ", flight.state().get("act", -1))
		if shots.is_empty():
			get_tree().quit()
		return
	if args.has("bench"):
		if flown > 3.0 and screen == Screen.FLYING:
			bench.append(delta)
			bench_gpu += RenderingServer.viewport_get_measured_render_time_gpu(get_viewport().get_viewport_rid())
		if flown >= float(args.get("seconds", "60")) + 3.0 or screen == Screen.RESULT:
			_print_bench()
			get_tree().quit()
	elif args.has("seconds") and flown >= float(args["seconds"]):
		get_tree().quit()


func _print_bench() -> void:
	var total := 0.0
	for d in bench:
		total += d
	bench.sort()
	var n := bench.size()
	var slowest := 0.0
	for i in range(n - maxi(n / 100, 1), n):
		slowest += bench[i]
	var out := "%s, %s\n%d x %d at %d%%, %s: %d frames in %.1f s, %.0f a second; the slowest hundredth %.0f a second; median %.2f ms, worst %.1f ms; on the graphics card %.2f ms a frame\n" % [
		RenderingServer.get_video_adapter_name(), RenderingServer.get_video_adapter_api_version(),
		get_window().size.x, get_window().size.y, roundi(get_viewport().scaling_3d_scale * 100.0), "behind" if view.behind else "above", n, total, n / total,
		maxi(n / 100, 1) / slowest, bench[n / 2] * 1000.0, bench[n - 1] * 1000.0, bench_gpu / n]
	print(out)
	if args.has("report"):
		var f := FileAccess.open(args["report"], FileAccess.READ_WRITE if FileAccess.file_exists(args["report"]) else FileAccess.WRITE)
		f.seek_end()
		f.store_string(out)
