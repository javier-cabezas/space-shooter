extends Node3D
## The game in real time 3D. ShooterFlight runs the game's own rules, its menus too, and ShooterScreens draws the HUD and the
## screens. This has the window, the camera and what goes between them. For what can follow `--` on the command line, see
## README.md.

const FIELD_ASPECT := 2.0 / 3.0
const VIEW_FILE := "user://view.cfg"

var flight := ShooterFlight.new()
var stage := Stage.new(flight)
var view := View.new()
var controls := Controls.new()
var screens := ShooterScreens.new()
var sound := ShooterSound.new()
var flash := ColorRect.new()
var dim := ColorRect.new()
var squadron: Array[Showcase] = []  # the three on the title
var turntable := SubViewport.new()
var on_table: Showcase
var args := {}
var state := {}
var field := Rect2()
var flights := 0
var swoop := 0.0
var leaving := 0.0
var time := 0.0
var playing := false
var full := false
var graphics := 2  # as in the options: 0 low, 1 medium, 2 high
var keeps := false  # it is being played, and not looked at by a script
var alone := true  # nobody is at the controls: a demo, a picture, a measurement or a test
var shots: Array[float] = []
var taking := false
var stay_up := false  # the player wants no camera that goes behind the ship by itself in this duel
var presses: Array = []
var bench: Array[float] = []
var bench_gpu := 0.0
var ours := 0.0  # how long the last frame spent in here, in milliseconds
var hitches: Array[String] = []  # the frames that took much longer than they should, when measuring


func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		var part := a.trim_prefix("--").split("=")
		args[part[0]] = part[1] if part.size() > 1 else ""
	for t in args.get("shots", "").split(",", false):
		shots.append(float(t))
	for p in args.get("press", "").split(",", false):
		presses.append(p.split(":"))
	alone = args.has("demo") or args.has("shots") or args.has("press") or args.has("bench") or args.has("costs") or DisplayServer.get_name() == "headless"
	keeps = args.has("keep") or not (alone or args.has("fresh") or args.has("hull") or args.has("mission") or args.has("act") or args.has("wave"))
	stage.at_once = not shots.is_empty() or args.has("record") or args.has("costs")
	add_child(view)
	add_child(flight)
	add_child(stage)
	flight.set_camera(view)
	_sound()
	_ships()
	_overlay()
	get_viewport().size_changed.connect(_lay_out)
	Input.joy_connection_changed.connect(func(device: int, on: bool) -> void: if not on: controls.unplugged(device))
	_lay_out()
	if args.has("detail"):
		get_viewport().mesh_lod_threshold = float(args["detail"])
	if args.has("size"):
		var size: PackedStringArray = args["size"].split("x")
		get_window().size = Vector2i(int(size[0]), int(size[1]))
	if args.has("bench") or args.has("costs"):
		DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
		RenderingServer.viewport_set_measure_render_time(get_viewport().get_viewport_rid(), true)
	view.behind = args.has("behind")
	if keeps:
		var file := ConfigFile.new()
		if file.load(VIEW_FILE) == OK:
			view.behind = file.get_value("camera", "behind", false)
	flight.open({
		"seed": int(args["seed"]) if args.has("seed") else int(Time.get_unix_time_from_system()),
		"demo": args.has("demo"), "full": args.has("full"), "graphics": ["low", "medium", "high"].find(str(args.get("graphics", "")).to_lower()), "dives": args.has("dives"), "keep": keeps, "hull": args.get("hull", ""), "act": int(args.get("act", "0")), "wave": int(args.get("wave", "1")),
		"mission": args.get("mission", "tryouts" if args.has("act") else ""),
	})
	state = flight.state()


func _exit_tree() -> void:
	flight.close()
	controls.still()


# ---------------------------------------------------------------- what there is

func _sound() -> void:
	sound.load("res://baked")
	var player := AudioStreamPlayer.new()
	player.stream = sound
	add_child(player)
	player.play()
	flight.set_sound(sound)


func _ships() -> void:
	for i in 3:
		var ship := Showcase.new(stage)
		ship.display(Stage.SHIPS[i], i, 1 if i == 2 else 0)
		squadron.append(ship)
		add_child(ship)
	turntable.own_world_3d = true
	turntable.transparent_bg = true
	turntable.msaa_3d = Viewport.MSAA_4X
	turntable.size = Vector2i(512, 512)
	turntable.render_target_update_mode = SubViewport.UPDATE_DISABLED
	Stage.add_light(turntable, true)
	on_table = Showcase.new(stage)
	turntable.add_child(on_table)
	var camera := Camera3D.new()
	# As far off as in the pictures of it, and as far over.
	camera.fov = 15.0
	turntable.add_child(camera)
	camera.look_at_from_position(Vector3(0, cos(deg_to_rad(58.0)), sin(deg_to_rad(58.0))) * (13.75 / 2.0 / tan(deg_to_rad(7.5))), Vector3.ZERO)
	add_child(turntable)


func _overlay() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	flash.color = Color(1, 1, 1, 0)
	dim.color = Color(0, 0, 0, 0.43)  # so that text and cards read clearly
	screens.set_flight(flight)
	screens.set_turntable(turntable.get_texture())
	for c: Control in [flash, dim, screens]:
		c.mouse_filter = Control.MOUSE_FILTER_IGNORE
		c.set_anchors_preset(Control.PRESET_FULL_RECT)
		layer.add_child(c)


func _lay_out() -> void:
	var size := get_viewport().get_visible_rect().size
	if size.x < 1.0 or size.y < 1.0:
		return  # minimized
	# Above this many pixels the scene is drawn smaller and sharpened up to the window. The HUD never is.
	var most: float = float(args["pixels"]) if args.has("pixels") else [1000000.0, 1600000.0, 2400000.0][graphics]
	var scale_ := clampf(sqrt(most / (size.x * size.y)), 0.5, 1.0)
	get_viewport().scaling_3d_mode = Viewport.SCALING_3D_MODE_FSR if scale_ < 1.0 else Viewport.SCALING_3D_MODE_BILINEAR
	get_viewport().scaling_3d_scale = scale_
	var tall := minf(size.y, size.x / FIELD_ASPECT)
	field.size = Vector2(tall * FIELD_ASPECT, tall)
	field.position = (size - field.size) * 0.5
	stage.lay_out(view.resting().origin, size.x / size.y)


func _set_graphics(to: int) -> void:
	graphics = to
	get_viewport().msaa_3d = Viewport.MSAA_4X if to == 2 else Viewport.MSAA_2X
	stage.key.shadow_enabled = to > 0
	stage.set_quality(to)
	flight.warm()
	RenderingServer.directional_shadow_atlas_set_size(4096 if to == 2 else 2048, true)
	_lay_out()


# ---------------------------------------------------------------- what comes in

func _notification(what: int) -> void:
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT and not alone:
		_hold()
	elif what == NOTIFICATION_WM_MOUSE_EXIT:
		controls.mouse_left()


## Alt-Tab or a pad that was unplugged: the run doesn't go on unseen.
func _hold() -> void:
	flight.pause()
	controls.forget()


func _input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		match event.physical_keycode if event.physical_keycode != KEY_NONE else event.keycode:
			KEY_V:
				_turn_camera()
			KEY_F11:
				flight.set_fullscreen(not state.fullscreen)
	elif event is InputEventJoypadButton and event.pressed and event.button_index == JOY_BUTTON_LEFT_STICK:
		_turn_camera()
	controls.handle(event, view)


func _turn_camera() -> void:
	if not playing:
		return
	if view.duel:  # up again, for the rest of it
		stay_up = true
		if not view.behind:
			return
	view.behind = not view.behind
	if keeps:
		var file := ConfigFile.new()
		file.set_value("camera", "behind", view.behind)
		file.save(VIEW_FILE)


## Keys that the command line asks for, each at its time.
func _press_keys() -> void:
	while not presses.is_empty() and time >= float(presses[0][0]):
		var code := OS.find_keycode_from_string(presses.pop_front()[1])
		for down in [true, false]:
			var e := InputEventKey.new()
			e.physical_keycode = code
			e.pressed = down
			controls.handle(e, view)


# ---------------------------------------------------------------- a frame

func _process(delta: float) -> void:
	if taking:  # a picture: it all stands still for it
		return
	if not shots.is_empty():
		delta = 1.0 / 60.0
		while _until_shot() > delta * 3.0 and not state.quit:  # nothing between the pictures is looked at
			if args.has("won") and (state.flying and state.lost or time > 1800.0):
				push_error("it was not won, so there is nothing to take a picture of")
				get_tree().quit(1)
				return
			_advance(delta)
			view.follow(delta, flight.ship_transform())
	if args.has("costs") and time == 0.0:
		args["from"] = str(float(args["costs"]) - 0.5)  # the same moment on any computer
	if args.has("from") and time == 0.0:  # a recording that starts later
		flight.set_sound(null)
		while time < float(args["from"]):
			_advance(1.0 / 60.0)
			view.follow(1.0 / 60.0, flight.ship_transform())
		flight.set_sound(sound)
	if args.has("turn") and time >= float(args["turn"]):
		view.behind = not view.behind
		args.erase("turn")
	var start := Time.get_ticks_usec()
	_advance(delta)
	stage.stock()
	_see(delta)
	_report(delta)
	ours = (Time.get_ticks_usec() - start) * 0.001
	if state.quit:
		get_tree().quit()


func _advance(delta: float) -> void:
	time += delta
	_press_keys()
	if controls.lost:
		controls.lost = false
		_hold()
	flight.advance(delta, controls.axes(view), controls.held(), controls.take_pressed())
	state = flight.state()
	var was := playing
	playing = state.screen == "playing"
	controls.fly(playing)
	if state.flights != flights and state.flying:
		flights = state.flights
		swoop = 1.0 if state.act == 0 else 0.0
		leaving = 0.0
		view.close_from = Vector3(-6, 13, 13)
		controls.new_flight()
	var rumble: Vector3 = flight.take_rumble()
	var jolt: float = flight.take_jolt()
	if playing:
		view.shake = maxf(view.shake, jolt)
		controls.rumble(rumble)
	elif was:
		controls.still()
	if state.flying:
		if playing and swoop > 0.0 and state.time > 0.9:
			swoop = maxf(swoop - delta / 2.2, 0.0)
		if state.won and state.won_age > 1.0 and state.screen in ["playing", "over"]:
			leaving = minf(leaving + delta / 1.4, 0.8)
			view.close_from = Vector3(5, 16, 17)
		view.close = maxf(swoop, leaving)
		stay_up = stay_up and state.duel
		view.duel = state.duel and not stay_up
		view.depth = state.depth
	if state.graphics != graphics:
		_set_graphics(state.graphics)
	if state.fullscreen != full:
		full = state.fullscreen
		if DisplayServer.get_name() != "headless":
			get_window().mode = Window.MODE_FULLSCREEN if full else Window.MODE_WINDOWED


func _see(delta: float) -> void:
	var size := get_viewport().get_visible_rect().size.max(Vector2.ONE)
	var title: bool = state.screen in ["title", "options", "controls"] and not state.flying
	for i in 3:
		var ship := squadron[i]
		ship.visible = state.screen == "title"
		if ship.visible:
			# The Aegis and the Wisp a little behind the Lance, and all of them on the swell.
			var bob := sin(time * 1.1 + i * 2.1)
			ship.transform = Transform3D(Basis(Vector3.UP, 0.06 * sin(time * 0.5 + i)) * Basis(Vector3.BACK, 0.22 * sin(time * 0.8 + i * 1.7)) * Basis(Vector3.RIGHT, 0.05 * bob),
				[Vector3(0, 0, -0.8), Vector3(-6.0, -0.6, 3.6), Vector3(5.8, -0.3, 3.4)][i] + Vector3(0, 0.25 * bob, 0))
			ship.burn(time, 2.6)
	if title:
		var eye := Vector3(0, 24.5, 33.0) * maxf(1.0, 0.68 * size.y / size.x)
		view.look_at_from_position(eye, Vector3(0, 0.0, 2.6))
		view.fov = 40.0
	elif state.flying:
		if state.screen in ["playing", "over"]:
			view.follow(delta, flight.ship_transform())
	else:
		view.follow_none()
	var pilots: bool = not state.flying and not title
	stage.show_space(state, view.resting().origin, view.off if state.flying else Vector3.ZERO, not pilots, state.flying and size.x / size.y > FIELD_ASPECT * 1.12, delta)
	flash.color.a = 0.55 * state.flash if state.flying else 0.0
	dim.visible = not state.flying
	dim.color.a = 0.0 if state.screen == "title" else 0.43
	screens.modulate.a = 1.0 - smoothstep(0.2, 0.5, swoop) if playing else 1.0
	var pad: Array = controls.labels()
	screens.set_prompts(controls.on_pad, pad[0], pad[1], pad[2], pad[3])
	screens.render(field)
	_turn_table()
	if DisplayServer.get_name() != "headless":
		# In flight the mark stands in for the pointer. While the mouse aims it stays in the window, so that a shot at the
		# edge clicks nothing beside it.
		var mode := Input.MOUSE_MODE_VISIBLE
		if playing and not state.ending and not args.has("demo"):
			mode = Input.MOUSE_MODE_CONFINED_HIDDEN if controls.aims() else Input.MOUSE_MODE_HIDDEN
		if Input.mouse_mode != mode:
			Input.mouse_mode = mode


func _turn_table() -> void:
	var on := screens.turntable()
	turntable.render_target_update_mode = SubViewport.UPDATE_DISABLED if on.is_empty() else SubViewport.UPDATE_ALWAYS
	if on.is_empty():
		return
	turntable.size = Vector2i.ONE * clampi(roundi(on.pixels), 64, 2048)
	on_table.display(on.ship, on.hull, on.trail)
	on_table.basis = Basis(Vector3.UP, TAU * time / 14.0) * Basis(Vector3.BACK, 0.05 * sin(time * 0.9))
	on_table.burn(time, 1.9)


# ---------------------------------------------------------------- pictures and measurements

## How long it still is until the next picture. With --won they are timed from the moment the mission is won.
func _until_shot() -> float:
	if args.has("won"):
		return shots[0] - state.won_age if state.flying and state.won else 1000.0
	return shots[0] - time


func _report(delta: float) -> void:
	if not shots.is_empty() and _until_shot() <= delta * 0.5:
		var t: float = shots.pop_front()
		taking = true
		await RenderingServer.frame_post_draw
		if state.screen in ["hangar", "create"]:  # the picture of the turntable is a frame behind
			await RenderingServer.frame_post_draw
		var path := "%s/%s.png" % [args.get("out", "."), "%s_%05.1f" % [args.get("name", "shot"), t]]
		get_viewport().get_texture().get_image().save_png(path)
		taking = false
		print("saved ", path, "  ", state.screen, "  act ", state.get("act", -1), "  textures %d MB" % (RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TEXTURE_MEM_USED) / 1048576))
		if shots.is_empty():
			get_tree().quit()
		return
	if args.has("bench"):
		if time > 3.0 and playing:
			bench.append(delta)
			if delta > 0.02:
				hitches.append("%.1f ms (%.1f in the game's own code) at %.1f s%s" % [delta * 1000.0, ours, time, "" if stage.taken.is_empty() else ", after making ready " + ", ".join(stage.taken)])
			stage.taken.clear()
			bench_gpu += RenderingServer.viewport_get_measured_render_time_gpu(get_viewport().get_viewport_rid())
		if time >= float(args.get("seconds", "60")) + 3.0:
			_print_bench()
			get_tree().quit(1 if bench.is_empty() else 0)
	elif args.has("costs") and time >= float(args["costs"]):
		taking = true
		var costs: Node = preload("res://costs.gd").new(self)
		add_child(costs)
		await costs.run()
		_write(costs.result)
		get_tree().quit()
	elif args.has("seconds") and time >= float(args["seconds"]):
		get_tree().quit()


func _print_bench() -> void:
	if bench.is_empty():
		push_error("nothing was flown, so there is nothing to measure")
		return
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
	if not hitches.is_empty():
		out += "%d frames took more than 20 ms: %s\n" % [hitches.size(), "; ".join(hitches.slice(0, 20))]
	_write(out)


func _write(out: String) -> void:
	print(out)
	if args.has("report"):
		var f := FileAccess.open(args["report"], FileAccess.READ_WRITE if FileAccess.file_exists(args["report"]) else FileAccess.WRITE)
		f.seek_end()
		f.store_string(out)
