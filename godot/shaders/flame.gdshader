shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

varying vec3 tint;
varying float strength;

void vertex() {
	tint = pow(COLOR.rgb, vec3(2.2));
	strength = INSTANCE_CUSTOM.y;
}

void fragment() {
	float along = clamp(UV.y, 0.0, 1.0);  // 0 at the nozzle
	float facing = clamp(abs(dot(normalize(NORMAL), normalize(VIEW))), 0.0, 1.0);
	float body = pow(facing, 1.6) * pow(1.0 - along, 1.5);
	float core = pow(facing, 5.0) * pow(1.0 - along, 2.5);
	float diamonds = 0.75 + 0.25 * sin(along * 26.0 - TIME * 30.0);
	ALBEDO = (tint * body * 2.6 * diamonds + vec3(1.0) * core * 3.2) * strength;
}
