shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled, skip_vertex_transform;

// The star that is near enough to light the hulls: a white disc in its corona.
uniform vec3 tint : source_color = vec3(1.0, 0.92, 0.80);
uniform float strong = 1.0;

varying vec2 at;

void vertex() {
	at = VERTEX.xz * 2.0;
	float size = length(MODEL_MATRIX[0].xyz);
	POSITION = PROJECTION_MATRIX * (VIEW_MATRIX * vec4(MODEL_MATRIX[3].xyz + (INV_VIEW_MATRIX[0].xyz * at.x + INV_VIEW_MATRIX[1].xyz * at.y) * size, 1.0));
}

void fragment() {
	float r = length(at);
	float a = r > 1e-5 ? atan(at.y, at.x) : 0.0;
	float edge = pow(max(1.0 - r, 0.0), 2.0);
	float rays = 0.5 + 0.25 * sin(a * 7.0 + 0.6 + TIME * 0.05) + 0.25 * sin(a * 12.0 + 2.1 - TIME * 0.07);
	float disc = 1.0 - smoothstep(0.020, 0.040, r);
	float corona = 0.006 / (r * r + 0.004);
	ALBEDO = (mix(tint, vec3(1.0), 0.75) * disc * 5.0 + tint * (corona * (0.55 + 0.5 * rays) + 0.16 * edge)) * edge * strong;
}
