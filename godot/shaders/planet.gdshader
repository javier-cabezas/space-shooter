shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled;

// The same daylight as in the game: a soft edge to the night, and air that shines along the sunny side.
uniform sampler2D map : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 sun = vec3(-0.581, 0.641, -0.501);
uniform vec3 air : source_color = vec3(0.30, 0.50, 0.66);
uniform float light = 0.6;

varying vec3 way;

void vertex() {
	way = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	vec3 n = normalize(way);
	float toward = dot(n, sun);
	float day = pow(clamp((toward + 0.05) / 0.8, 0.0, 1.0), 1.5) * light;
	float edge = 1.0 - clamp(dot(normalize(NORMAL), normalize(VIEW)), 0.0, 1.0);
	ALBEDO = texture(map, UV).rgb * day * vec3(1.0, 0.86 + 0.14 * day, 0.74 + 0.26 * day)
		+ air * clamp((toward + 0.25) / 1.05, 0.0, 1.0) * edge * edge * edge * light * 1.6;
}
