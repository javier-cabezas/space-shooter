class_name Controls
extends RefCounted
## Keyboard, mouse and gamepad, with the same keys and the same rules for when the mouse aims as the game.

const FIRE := 1
const SPECIAL := 2
const BOMB := 4
const LEFT := 8
const RIGHT := 16
const UP := 32
const DOWN := 64
const SPECIAL_RELEASED := 128
const PAUSE := 256
const BACK := 512
const START := 1024
const CARGO := 2048
const DIVE := 4096

const KEYS := {
	KEY_SPACE: FIRE, KEY_J: FIRE, KEY_Z: FIRE, KEY_ENTER: FIRE, KEY_KP_ENTER: FIRE,
	KEY_SHIFT: SPECIAL, KEY_K: SPECIAL, KEY_X: SPECIAL,
	KEY_CTRL: BOMB, KEY_L: BOMB, KEY_C: BOMB,
	KEY_LEFT: LEFT, KEY_A: LEFT, KEY_RIGHT: RIGHT, KEY_D: RIGHT,
	KEY_UP: UP, KEY_W: UP, KEY_DOWN: DOWN, KEY_S: DOWN,
	KEY_ESCAPE: PAUSE | BACK, KEY_P: PAUSE, KEY_BACKSPACE: BACK, KEY_I: CARGO, KEY_TAB: CARGO, KEY_E: DIVE,
}
const PAD := {
	JOY_BUTTON_A: FIRE, JOY_BUTTON_X: DIVE, JOY_BUTTON_B: SPECIAL | BACK, JOY_BUTTON_Y: BOMB, JOY_BUTTON_RIGHT_SHOULDER: BOMB,
	JOY_BUTTON_DPAD_LEFT: LEFT, JOY_BUTTON_DPAD_RIGHT: RIGHT, JOY_BUTTON_DPAD_UP: UP, JOY_BUTTON_DPAD_DOWN: DOWN,
	JOY_BUTTON_START: PAUSE | START, JOY_BUTTON_BACK: BACK, JOY_BUTTON_LEFT_SHOULDER: CARGO,
}
# The family of a pad, by words in its name, and what its lower, right and upper button are called: see Prompts in
# src/platform/input.hpp and SDL_GamepadButtonLabel.
const FAMILIES := [
	[["xbox", "x-box", "xinput", "microsoft"], [0, 1, 2, 4]],
	[["playstation", "dualshock", "dualsense", "ps3", "ps4", "ps5", "sony"], [1, 5, 6, 8]],
	[["nintendo", "switch", "joy-con", "pro controller"], [2, 2, 1, 3]],
]
const UNKNOWN := [3, 1, 2, 4]

var flying := false  # the mouse is only used in flight
var lost := false  # the pad in use was unplugged
var pad := 0
var on_pad := false
var pressed := 0
var _down := {}  # what is held, by key, button or trigger
var _pixel := Vector2.ZERO
var _mouse := Vector2.ZERO  # the same on the field
var _from := Vector2.ZERO
var _moved_at := -10.0
var _seen := false
var _mouse_aims := false


func handle(event: InputEvent, view: View) -> void:
	if event is InputEventKey and not event.echo:
		var key: int = event.physical_keycode if event.physical_keycode != KEY_NONE else event.keycode
		if KEYS.has(key):
			if event.pressed:
				on_pad = false
				if key in [KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN] and _now() - _moved_at >= 3.0:
					_let_go_of_mouse()
			_button("k%d" % key, KEYS[key], event.pressed)
	elif event is InputEventMouseMotion:
		var was := view.field_at(_pixel)
		_pixel = event.position
		if not flying:
			_seen = false
			return
		var at := view.field_at(_pixel)
		if not _seen or _now() - _moved_at > 0.3:
			# Where it lay until now, as the camera sees that now.
			_from = was if _seen else at
		_seen = true
		_mouse = at
		_moved_at = _now()
		if on_pad:
			_from = at
		elif at.distance_to(_from) >= 24.0:
			_mouse_aims = true
	elif event is InputEventMouseButton and event.button_index in [MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT]:
		if event.pressed:
			if not flying:
				return
			on_pad = false
			_seen = true
			_mouse_aims = true
			_pixel = event.position
			_mouse = view.field_at(_pixel)
			_from = _mouse
			_moved_at = _now()
		_button("m%d" % event.button_index, FIRE if event.button_index == MOUSE_BUTTON_LEFT else SPECIAL, event.pressed)
	elif event is InputEventJoypadButton:
		if event.pressed:
			_use_pad(event.device)
		if event.device == pad and PAD.has(event.button_index):
			_button("j%d" % event.button_index, PAD[event.button_index], event.pressed)
	elif event is InputEventJoypadMotion:
		if absf(event.axis_value) > (0.35 if event.axis in [JOY_AXIS_RIGHT_X, JOY_AXIS_RIGHT_Y] else 0.5):
			_use_pad(event.device)
		if event.device == pad and event.axis in [JOY_AXIS_TRIGGER_LEFT, JOY_AXIS_TRIGGER_RIGHT]:
			var name := "t%d" % event.axis
			var down: bool = event.axis_value > 0.5
			if down != _down.has(name):
				_button(name, FIRE if event.axis == JOY_AXIS_TRIGGER_RIGHT else SPECIAL, down)


## Move x and y, aim x and y, the point that is aimed at, whether there is one, and the left stick as it is.
func axes(view: View) -> PackedFloat32Array:
	if _seen or _mouse_aims:  # the camera may have moved under it
		_from += view.field_at(_pixel) - _mouse
		_mouse = view.field_at(_pixel)
	var bits := held()
	var move := Vector2(float(bits & RIGHT != 0) - float(bits & LEFT != 0), float(bits & DOWN != 0) - float(bits & UP != 0))
	var aim := Vector2.ZERO
	var stick := Vector2.ZERO
	if on_pad:
		stick = _stick(JOY_AXIS_LEFT_X, JOY_AXIS_LEFT_Y, 0.2)
		if move == Vector2.ZERO:
			move = stick
		aim = _stick(JOY_AXIS_RIGHT_X, JOY_AXIS_RIGHT_Y, 0.35)
	return PackedFloat32Array([move.x, move.y, aim.x, aim.y, _mouse.x, _mouse.y, 1.0 if aims() else 0.0, stick.x, stick.y])


## Whether the mouse is what aims.
func aims() -> bool:
	return flying and _mouse_aims


func fly(on: bool) -> void:
	if flying and not on:
		for button in ["m1", "m2"]:
			_down.erase(button)  # held into a menu, it is no press there
	flying = on


## The pointer left the window: where it comes back says nothing about how it was moved.
func mouse_left() -> void:
	_seen = false


## A new flight starts pointing up the screen, until the mouse is moved or clicked again.
func new_flight() -> void:
	_let_go_of_mouse()


## The family of the pad and the labels of three of its buttons.
func labels() -> Array:
	var name := Input.get_joy_name(pad).to_lower()
	for family: Array in FAMILIES:
		for word: String in family[0]:
			if name.contains(word):
				return family[1]
	return UNKNOWN


func unplugged(device: int) -> void:
	if device == pad and on_pad:
		lost = true
		on_pad = false
		forget()


func held() -> int:
	var bits := 0
	for bit: int in _down.values():
		bits |= bit
	return bits


func take_pressed() -> int:
	var bits := pressed
	pressed = 0
	return bits


func forget() -> void:
	_down.clear()
	pressed = 0


func rumble(r: Vector3) -> void:
	if on_pad and r.z > 0.0:
		Input.start_joy_vibration(pad, r.y, r.x, r.z)


func still() -> void:
	Input.stop_joy_vibration(pad)


func _button(name: String, bit: int, down: bool) -> void:
	if down:
		_down[name] = bit
		pressed |= bit
	elif _down.has(name):
		_down.erase(name)
		if bit & SPECIAL:
			pressed |= SPECIAL_RELEASED


func _use_pad(device: int) -> void:
	if device != pad:  # nobody will say that what the other one held was let go
		for name: String in _down.keys():
			if name[0] in ["j", "t"]:
				_down.erase(name)
	pad = device
	on_pad = true
	_let_go_of_mouse()


func _let_go_of_mouse() -> void:
	_mouse_aims = false
	_from = _mouse


func _stick(x: JoyAxis, y: JoyAxis, dead: float) -> Vector2:
	var v := Vector2(Input.get_joy_axis(pad, x), Input.get_joy_axis(pad, y))
	return Vector2.ZERO if v.length() < dead else v.normalized() * minf((v.length() - dead) / (1.0 - dead), 1.0)


func _now() -> float:
	return Time.get_ticks_msec() * 0.001
