extends Node
## Finds out what each part of the picture costs on this graphics card. The flight stands still at a moment, and the same
## frame is drawn again and again, each time without one of its parts. For `--costs=SECONDS`.

var settle := 4
var rounds := 3
var frames := 14  # measured each time, after a few to settle

var game: Node
var result := ""


func _init(of: Node) -> void:
	game = of
	if game.args.has("quick"):  # to see whether it works, not how long it takes
		settle = 1
		rounds = 1
		frames = 1


## The time of a frame on the graphics card, in milliseconds.
func _measure() -> float:
	var rid := game.get_viewport().get_viewport_rid()
	for i in settle:
		await RenderingServer.frame_post_draw
	var all: Array[float] = []
	for i in frames:
		await RenderingServer.frame_post_draw
		all.append(RenderingServer.viewport_get_measured_render_time_gpu(rid))
	all.sort()
	return all[frames / 2]


func run() -> void:
	var stage: Stage = game.stage
	var flight: ShooterFlight = game.flight
	var viewport: Viewport = game.get_viewport()
	var env: Environment = (stage.find_children("*", "WorldEnvironment", true, false)[0] as WorldEnvironment).environment
	# The name of each part, and what turns it off and on.
	var parts := {}
	var there := flight.batches()
	var ships: Array[String] = []
	for name: String in there:
		if name in ["burst", "spray", "shock", "bolt", "enemy_bolt", "comet", "flame", "bubble", "lights"] or name.begins_with("pictures"):
			parts["%s (%d)" % [name, there[name]]] = func(out: bool) -> void: flight.leave_out(name, out)
		else:
			ships.append(name)
	parts["all models"] = func(out: bool) -> void:
		for name in ships:
			flight.leave_out(name, out)
	for name in ships:
		parts["model %s (%d)" % [name, there[name]]] = func(out: bool) -> void: flight.leave_out(name, out)
	for named: String in stage.parts:
		var node: Node3D = stage.parts[named]
		if node.visible:
			parts[named] = func(out: bool) -> void: node.visible = not out
	var shadows := stage.key.shadow_enabled
	parts["shadows"] = func(out: bool) -> void: stage.key.shadow_enabled = shadows and not out
	var wide := stage.key.light_angular_distance
	parts["soft edges of the shadows"] = func(out: bool) -> void: stage.key.light_angular_distance = 0.0 if out else wide
	parts["glow"] = func(out: bool) -> void: env.glow_enabled = not out
	var sky := env.ambient_light_source
	parts["mirrored sky"] = func(out: bool) -> void:
		env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR if out else sky
		env.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED if out else Environment.REFLECTION_SOURCE_SKY
	var smooth := viewport.msaa_3d
	parts["smoothing (to 2x)"] = func(out: bool) -> void: viewport.msaa_3d = Viewport.MSAA_2X if out else smooth
	parts["smoothing (to none)"] = func(out: bool) -> void: viewport.msaa_3d = Viewport.MSAA_DISABLED if out else smooth
	var sharp := viewport.scaling_3d_mode
	parts["sharpening"] = func(out: bool) -> void: viewport.scaling_3d_mode = Viewport.SCALING_3D_MODE_BILINEAR if out else sharp
	parts["words and marks"] = func(out: bool) -> void: game.screens.visible = not out
	parts["all 3D"] = func(out: bool) -> void: viewport.disable_3d = out
	parts["nothing (a check)"] = func(_out: bool) -> void: pass

	var saved := {}
	var whole := 0.0
	await _measure()
	var triangles := RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME)
	viewport.mesh_lod_threshold = 0.0
	await _measure()
	var full := RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME)
	viewport.mesh_lod_threshold = 1.0
	print(there, "  triangles ", triangles, ", in full detail ", full)
	for i in rounds:
		for name: String in parts:
			# Right before and right after, as the card gets slower when it gets warm.
			var before: float = await _measure()
			parts[name].call(true)
			var without: float = await _measure()
			parts[name].call(false)
			saved.get_or_add(name, []).append(before - without)
			whole += before
	whole /= rounds * parts.size()
	var names := parts.keys()
	for name: String in names:
		saved[name].sort()
	names.sort_custom(func(a: String, b: String) -> bool: return saved[a][rounds / 2] > saved[b][rounds / 2])
	result = "%s\n%d x %d at %d%%, %s, at %.1f s: %.2f ms a frame on the graphics card, %d triangles (%d in full detail). Without each part it takes this much less:\n" % [
		RenderingServer.get_video_adapter_name(), game.get_window().size.x, game.get_window().size.y, roundi(viewport.scaling_3d_scale * 100.0),
		"behind" if game.view.behind else "above", game.time, whole, triangles, full]
	for name: String in names:
		result += "%7.2f ms  %s\n" % [saved[name][rounds / 2], name]
