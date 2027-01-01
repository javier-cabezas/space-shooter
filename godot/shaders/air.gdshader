shader_type spatial;
render_mode unshaded, blend_add, cull_front, depth_draw_never, shadows_disabled, fog_disabled;

// The air beyond the edge of the planet: the inside of a slightly larger ball.
uniform vec3 sun = vec3(-0.581, 0.641, -0.501);
uniform vec3 air : source_color = vec3(0.30, 0.50, 0.66);
uniform float light = 0.6;

varying vec3 way;

void vertex() {
	way = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	float in_ = abs(dot(normalize(NORMAL), normalize(VIEW)));
	float toward = dot(normalize(way), sun);
	ALBEDO = air * pow(clamp(in_ / 0.48, 0.0, 1.0), 3.0) * clamp((toward + 0.35) / 1.1, 0.0, 1.0) * light;
}
