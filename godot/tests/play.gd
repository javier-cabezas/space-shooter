extends SceneTree
## Plays it through its own input events, without a window:
##   godot --headless --path godot --fixed-fps 60 --script tests/play.gd
## It makes a pilot, goes round the hangar, flies, pauses, aims, loses Tryouts, and leaves. Nothing is saved.

var failed := 0
var main: Node


func check(ok: bool, what: String) -> void:
	print("ok    " if ok else "FAIL  ", what, "" if ok else "  (%s)" % main.state.screen)
	failed += int(not ok)


func on(screen: String, what: String) -> void:
	check(main.state.screen == screen, what)


func key(code: Key, down: bool) -> void:
	var e := InputEventKey.new()
	e.physical_keycode = code
	e.keycode = code
	e.pressed = down
	Input.parse_input_event(e)


func tap(code: Key) -> void:
	key(code, true)
	await frames(3)
	key(code, false)
	await frames(3)


func frames(n: int) -> void:
	for i in n:
		await process_frame


func press(button: JoyButton) -> void:
	for down in [true, false]:
		var e := InputEventJoypadButton.new()
		e.button_index = button
		e.pressed = down
		e.pressure = 1.0 if down else 0.0
		Input.parse_input_event(e)
		await frames(3)


## Goes up or down through the hangar's lines until one opens that screen.
func open(screen: String, way: Key) -> void:
	for i in 7:
		await tap(way)
		await tap(KEY_ENTER)
		if main.state.screen == screen:
			break
		if main.state.screen != "hangar":
			await tap(KEY_ESCAPE)
	on(screen, "the hangar opens: " + screen)


func _initialize() -> void:
	main = load("res://main.tscn").instantiate()
	main.args["seed"] = "1"  # the same flights each time
	root.add_child(main)
	await frames(30)
	on("title", "it starts at the title")
	await menus()
	await flight()
	await lose()
	print("%d failed" % failed)
	quit(mini(failed, 1))


func menus() -> void:
	await tap(KEY_DOWN)
	await tap(KEY_ENTER)
	on("options", "the title has options")
	await tap(KEY_ESCAPE)
	await tap(KEY_DOWN)
	await tap(KEY_ENTER)
	on("controls", "and controls")
	await tap(KEY_ESCAPE)
	on("title", "escape leaves them")
	await press(JOY_BUTTON_DPAD_UP)
	await press(JOY_BUTTON_DPAD_UP)
	await press(JOY_BUTTON_A)
	on("pilots", "a gamepad starts the game")
	check(main.controls.on_pad, "and the screens name its buttons")
	await press(JOY_BUTTON_B)
	on("title", "and goes back")
	await tap(KEY_ENTER)
	on("pilots", "start goes to the pilots")
	check(not main.controls.on_pad, "with the keys named again")
	await tap(KEY_ENTER)
	on("create", "an empty slot makes one")
	await tap(KEY_UP)
	await tap(KEY_ENTER)
	on("hangar", "and the new pilot is in the hangar")
	check(not main.screens.turntable().is_empty(), "with the ship on the turntable")
	await open("loadout", KEY_UP)
	await tap(KEY_ESCAPE)
	on("hangar", "escape goes back")
	await tap(KEY_I)
	on("cargo", "I opens the cargo")
	await tap(KEY_ESCAPE)


func flight() -> void:
	await open("missions", KEY_DOWN)
	await tap(KEY_ENTER)
	for i in 40:  # what is said before it
		if main.state.screen != "scene":
			break
		await tap(KEY_ENTER)
	on("playing", "the map flies Tryouts")
	check(main.state.act == 0, "from the first act")
	await frames(200)

	var from: Vector2 = main.state.at
	key(KEY_A, true)
	await frames(30)
	key(KEY_A, false)
	check(main.state.at.x < from.x - 30.0, "A moves to the left")

	# The point under the mouse is the point that is aimed at.
	var goal := Vector2(450, 300)
	var at: Vector2 = main.view.unproject_position(Vector3(goal.x / 10 - 30, 0, goal.y / 10 - 45))
	check(main.view.field_at(at).distance_to(goal) < 0.5, "the mouse finds its place on the field")
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.position = at
	click.pressed = true
	main.controls.handle(click, main.view)
	await frames(60)
	var way: float = (goal - main.state.at).angle() + PI / 2
	check(absf(angle_difference(main.state.facing, way)) < 0.12, "the Lance turns to the mouse")
	click.pressed = false
	main.controls.handle(click, main.view)

	await tap(KEY_ESCAPE)
	on("paused", "escape pauses")
	var then: float = main.state.time
	await frames(30)
	check(main.state.time == then, "and time stands still")
	await tap(KEY_ENTER)
	on("playing", "enter goes on")
	await tap(KEY_V)
	await frames(60)
	check(main.view.lean > 0.9, "V takes the camera behind the ship")


## Left alone, it is shot down in the end.
func lose() -> void:
	for i in 60 * 400:
		await process_frame
		if main.state.screen == "over":
			break
	on("over", "left alone, the mission is lost")
	check(main.state.lost and not main.state.won, "and says so")
	await frames(120)
	var flights: int = main.state.flights
	await tap(KEY_ENTER)
	check(main.state.screen == "playing" and main.state.flights == flights + 1, "enter tries it again")
	await tap(KEY_ESCAPE)
	await tap(KEY_UP)
	await tap(KEY_ENTER)
	check(main.state.screen in ["title", "hangar", "missions"] and not main.state.flying, "and the last line of the pause leaves")
