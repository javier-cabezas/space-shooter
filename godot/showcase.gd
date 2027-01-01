class_name Showcase
extends Node3D
## One of the player's ships up close with its engines lit, for the title and the hangar's turntable.

# As in flight.cpp: where the engines of each hull are, in Godot's units, and how wide their flames are.
const ENGINES := [
	[Vector3(-0.76, 0.06, 2.54), 0.27, Vector3(0.76, 0.06, 2.54), 0.27],
	[Vector3(-2.02, 0.06, 2.6), 0.30, Vector3(0, 0.06, 2.5), 0.34, Vector3(2.02, 0.06, 2.6), 0.30],
	[Vector3(-0.68, 0.06, 2.2), 0.24, Vector3(0.68, 0.06, 2.2), 0.24],
]
const TRAILS := [Color(1.0, 0.60, 0.24), Color(0.38, 0.66, 1.0), Color(0.38, 1.0, 0.52), Color(0.74, 0.44, 1.0)]

var stage: Stage
var _ship := MeshInstance3D.new()
var _flames := MultiMeshInstance3D.new()
var _name := ""
var _hull := 0
var _trail := 0


func _init(of: Stage) -> void:
	stage = of
	add_child(_ship)
	_flames.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_flames)


func display(name: String, hull: int, trail: int) -> void:
	_hull = hull
	_trail = trail
	if _name != name:
		_name = name
		_ship.mesh = stage.mesh(name, true)
	if _flames.multimesh == null:
		var many := MultiMesh.new()
		many.transform_format = MultiMesh.TRANSFORM_3D
		many.use_colors = true
		many.use_custom_data = true
		many.mesh = stage.flame
		many.instance_count = 3
		_flames.multimesh = many


func burn(time: float, length := 2.0) -> void:
	var engines: Array = ENGINES[_hull]
	_flames.multimesh.visible_instance_count = engines.size() / 2
	for i in engines.size() / 2:
		var wide: float = engines[i * 2 + 1]
		var flicker := 0.95 + 0.05 * sin(time * 31.0 + i)
		_flames.multimesh.set_instance_transform(i, Transform3D(Basis.from_scale(Vector3(wide, wide, length * wide / 0.27 * flicker)), engines[i * 2]))
		_flames.multimesh.set_instance_color(i, TRAILS[_trail])
		_flames.multimesh.set_instance_custom_data(i, Color(0, 1.1, 0, 0))
