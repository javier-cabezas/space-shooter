class_name View
extends Camera3D
## Looks down on the field. From above all of it is in view; from behind it leans back and goes along with the ship.

const FIELD := Vector2(60, 90)  # in Godot's units: ten of the game's each

var behind := false
var duel := false  # behind the ship for now, whichever it is
var lean := 0.0  # 0 above, 1 behind
var close := 0.0  # 1 when it is right at the ship, for the start and the end
var close_from := Vector3(-6, 13, 13)
var depth := 0.0  # how deep the ship is under the field: from behind, the camera sinks a little with it
var shake := 0.0
var off := Vector3.ZERO  # how far it is from where it would be with the ship in the middle
var _follow := Vector2.ZERO


func _init() -> void:
	near = 1.0
	far = 12000.0  # the last of the stars


## Where it looks from above, without any shake, for what has to fit that view.
func resting() -> Transform3D:
	return _pose(0.0, Vector2.ZERO)[0]


func _pose(k: float, ship: Vector2) -> Array:
	var size := Vector2(get_viewport().get_visible_rect().size).max(Vector2.ONE)  # Windows makes it 0 x 0 when it is minimized
	var wide := size.x / size.y
	var tilt := deg_to_rad(lerpf(15.0, 46.0, k))
	var angle := lerpf(28.0, 46.0, k)
	var t := tan(deg_to_rad(angle) * 0.5)
	var c := cos(tilt)
	var s := sin(tilt)
	# As near as it can be with the near and the far edge in view, and then back until the near one fits across.
	var d_tall := FIELD.y / (t * (1.0 / (c + t * s) + 1.0 / (c - t * s)))
	var d_wide := FIELD.x * 0.5 / (wide * c) * (c + t * s) / t
	var d := maxf(d_tall, lerpf(d_wide, minf(d_wide, d_tall * 1.25), k)) * 1.01
	var toward := FIELD.y * 0.5 - t * d / (c + t * s)
	var loose := clampf(1.0 - wide * (t * (d - (FIELD.y * 0.5 - toward) * s)) / (FIELD.x * 0.5), 0.0, 1.0)
	var target := Vector3(ship.x * maxf(loose, 0.12 * k), 0, toward + 0.06 * k * ship.y)
	return [Transform3D(Basis(Vector3.RIGHT, tilt - PI * 0.5), target + Vector3(0, c, s) * d), angle]


func follow(delta: float, ship: Transform3D) -> void:
	_follow = _follow.lerp(Vector2(ship.origin.x, ship.origin.z), 1.0 - exp(-delta * 5.0))
	lean = move_toward(lean, 1.0 if behind or duel else 0.0, delta * (0.8 if duel else 1.6))
	var pose := _pose(smoothstep(0.0, 1.0, lean), _follow)
	var at: Transform3D = pose[0]
	var usual: Vector3 = _pose(smoothstep(0.0, 1.0, lean), Vector2.ZERO)[0].origin
	var angle: float = pose[1]
	at.origin.y -= 2.5 * depth * smoothstep(0.0, 1.0, lean)
	if close > 0.0:
		var k := smoothstep(0.0, 1.0, close)
		var from := ship.origin + close_from
		# What it looks at goes from the ship to the field's middle, so that the ship stays in sight on the way.
		var eye := at.origin.lerp(from, k)
		var target := at.origin - at.basis.z * (at.origin.y / at.basis.z.y)
		at = Transform3D(Basis(), eye).looking_at(target.lerp(ship.origin + Vector3(0, 0, -4), sqrt(k)), Vector3(0, 0.001, -1))
		angle = lerpf(angle, 42.0, k)
	shake = maxf(shake - delta * 2.2, 0.0)
	var time := Time.get_ticks_msec() * 0.001
	var much := shake * shake * 0.010
	var turn := Basis.from_euler(Vector3(sin(time * 61.0), sin(time * 53.0 + 1.0), sin(time * 47.0 + 2.0) * 1.5) * much)
	transform = Transform3D(at.basis * turn, at.origin)
	off = at.origin - usual
	fov = angle


## Straight from above, for the menus.
func follow_none() -> void:
	transform = resting()
	fov = 28.0
	lean = 1.0 if behind else 0.0
	_follow = Vector2.ZERO
	off = Vector3.ZERO
	shake = 0.0


## The point of the field under a point of the window, in the game's units.
func field_at(pixel: Vector2) -> Vector2:
	var from := project_ray_origin(pixel)
	var way := project_ray_normal(pixel)
	if way.y > -0.01:
		way.y = -0.01
	var p := from + way * (from.y / -way.y)
	return Vector2(p.x + FIELD.x * 0.5, p.z + FIELD.y * 0.5) * 10.0
