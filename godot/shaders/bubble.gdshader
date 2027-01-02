shader_type spatial;
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled, fog_disabled;

varying vec3 tint;
varying vec2 own;
varying vec3 on;

void vertex() {
	tint = pow(COLOR.rgb, vec3(2.2));
	own = INSTANCE_CUSTOM.xy;
	on = NORMAL;
}

// Hexagons: how near the edge of one is.
float cells(vec2 p) {
	const vec2 s = vec2(1.0, 1.7320508);
	vec2 a = mod(p, s) - s * 0.5;
	vec2 b = mod(p - s * 0.5, s) - s * 0.5;
	vec2 q = abs(dot(a, a) < dot(b, b) ? a : b);
	return max(q.x, dot(q, s * 0.5));
}

void fragment() {
	float rim = pow(1.0 - min(abs(dot(normalize(NORMAL), normalize(VIEW))), 1.0), 3.6);
	float web = smoothstep(0.43, 0.5, cells(on.xz * 5.0 + vec2(0.0, TIME * 0.12)));
	float sweep = smoothstep(0.9, 1.0, sin(on.z * 3.0 - TIME * 2.2));
	float k = rim * 0.8 + web * (0.03 + 0.16 * rim + 0.5 * own.x) + 0.008 + sweep * 0.03;
	ALBEDO = mix(tint, vec3(1.0), own.x * 0.5) * k * own.y * (1.0 + 2.5 * own.x);
}
