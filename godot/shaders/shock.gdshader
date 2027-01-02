shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

// What a big explosion drives ahead of it: a thin shell of gas in the plane the ship broke in, ever wider and thinner. It
// lies askew, as each has a plane of its own. The same instances as the burst's.
varying flat vec4 own;
varying flat vec3 tint;

float hash(float n) {
	return fract(sin(n * 12.9898) * 43758.5453);
}

// Round and round without a seam.
float ragged(float a, float many, float seed) {
	float x = (a / TAU + 0.5) * many;
	float i = floor(x);
	float f = x - i;
	f = f * f * (3.0 - 2.0 * f);
	return mix(hash(mod(i, many) + seed), hash(mod(i + 1.0, many) + seed), f);
}

void vertex() {
	own = INSTANCE_CUSTOM;
	tint = COLOR.rgb;
}

void fragment() {
	vec2 at = UV * 2.0 - 1.0;
	float r = length(at);
	float t = own.x;
	float a = r > 1e-5 ? atan(at.y, at.x) : 0.0;
	float most = 0.08 + 0.90 * (1.0 - pow(1.0 - t, 1.7));
	if (r > most + 0.09 || r < most * 0.97 - 4.5 * (0.05 + 0.16 * t)) {
		discard;
	}
	float rough = ragged(a, 9.0, own.y) * 0.5 + ragged(a, 31.0, own.y + 4.0) * 0.3 + ragged(a, 83.0, own.y + 9.0) * 0.2;
	float front = most * (0.97 + 0.03 * ragged(a, 7.0, own.y + 2.0));
	float thin = 0.007 + 0.016 * t;
	float behind = front - r;
	float edge = exp(-behind * behind / (thin * thin));
	float wake = behind > 0.0 ? exp(-behind / (0.05 + 0.16 * t)) * (0.15 + 0.85 * rough) : 0.0;
	float left = pow(max(1.0 - t, 0.0), 1.6);
	vec3 light = mix(vec3(0.60, 0.82, 1.0), vec3(1.0, 0.55, 0.22), clamp(behind / 0.14, 0.0, 1.0));
	ALBEDO = light * tint * (edge * (0.25 + 1.5 * rough * rough) + wake * 0.42) * left * own.w * (1.0 - smoothstep(0.97, 1.0, r));
}
