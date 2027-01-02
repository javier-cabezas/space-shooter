extends SceneTree
## Plays it through its own input events, without a window:
##   godot --headless --path godot --fixed-fps 60 --script tests/play.gd
## It flies, pauses, aims, loses the mission, tries the act again, and leaves.

var failed := 0


func check(ok: bool, what: String) -> void:
	print("ok    " if ok else "FAIL  ", what)
	failed += int(not ok)


func key(code: Key, down: bool) -> void:
	var e := InputEventKey.new()
	e.physical_keycode = code
	e.keycode = code
	e.pressed = down
	Input.parse_input_event(e)


func tap(code: Key) -> void:
	key(code, true)
	await frames(2)
	key(code, false)
	await frames(2)


func frames(n: int) -> void:
	for i in n:
		await process_frame


func _initialize() -> void:
	var main: Node = load("res://main.tscn").instantiate()
	root.add_child(main)
	main.seed_ = 1  # the same flights every time
	await frames(3)
	check(main.screen == main.Screen.TITLE, "it starts at the title")
	await tap(KEY_P)
	check(main.screen == main.Screen.TITLE, "P is no way out of it")
	await tap(KEY_ENTER)
	check(main.screen == main.Screen.FLYING, "enter flies")
	check(main.flight.state().act == 0, "from the first act")
	await frames(200)

	var from: Vector2 = main.flight.state().at
	key(KEY_A, true)
	await frames(30)
	key(KEY_A, false)
	check(main.flight.state().at.x < from.x - 30.0, "A moves to the left")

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
	var s: Dictionary = main.flight.state()
	var way: float = (goal - s.at).angle() + PI / 2
	check(absf(angle_difference(s.facing, way)) < 0.12, "the Lance turns to the mouse")
	click.pressed = false
	main.controls.handle(click, main.view)

	await tap(KEY_ESCAPE)
	check(main.screen == main.Screen.PAUSED, "escape pauses")
	var then: float = main.flight.state().time
	await frames(30)
	check(main.flight.state().time == then, "and time stands still")
	await tap(KEY_ENTER)
	check(main.screen == main.Screen.FLYING, "enter goes on")
	await tap(KEY_ESCAPE)
	var b := InputEventJoypadButton.new()
	b.button_index = JOY_BUTTON_B
	b.pressed = true
	Input.parse_input_event(b)
	await frames(2)
	check(main.screen == main.Screen.FLYING and main.controls.held() == 0, "B goes on, and charges nothing")
	b = b.duplicate()
	b.pressed = false
	Input.parse_input_event(b)
	await tap(KEY_V)
	await frames(60)
	check(main.view.lean > 0.9, "V takes the camera behind the ship")

	# Left alone, it is shot down in the end.
	main._fly(3)
	for i in 60 * 240:
		await process_frame
		if main.screen == main.Screen.RESULT:
			break
	s = main.flight.state()
	check(main.screen == main.Screen.RESULT and s.lost and not s.won, "left alone, the mission is lost: %s" % s.loss)
	var act: int = s.act
	await tap(KEY_ENTER)
	check(main.screen == main.Screen.FLYING and main.flight.state().act == act, "enter tries that act again")
	await tap(KEY_ESCAPE)
	await tap(KEY_Q)
	check(main.screen == main.Screen.TITLE, "Q leaves to the title")
	print("%d failed" % failed)
	quit(mini(failed, 1))
