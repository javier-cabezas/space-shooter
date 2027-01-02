shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

// The rings of the gas giant, as in gas_ring() of tools/art/models/space.py: bands of ice and dust on a flat square that is
// 4 radii of the planet across. The planet's shadow falls on them.
uniform vec3 sun = vec3(-0.581, 0.641, -0.501);
uniform float light = 0.4;

varying vec3 from_middle;

void vertex() {
	from_middle = mat3(MODEL_MATRIX) * VERTEX / length(MODEL_MATRIX[0].xyz);
}

float noise(float x) {
	float i = floor(x);
	float f = fract(x);
	float a = fract(sin(i * 127.1) * 43758.5453);
	float b = fract(sin((i + 1.0) * 127.1) * 43758.5453);
	return mix(a, b, f * f * (3.0 - 2.0 * f));
}

void fragment() {
	float r = length(UV - 0.5) * 4.0 * 8.7;
	float broad = noise(r * 0.9) * 0.6 + noise(r * 2.1 + 9.0) * 0.4;
	float thin = mix(noise(r * 5.0) * 0.6 + noise(r * 11.0 + 3.0) * 0.4, 0.5, clamp(fwidth(r) * 5.0, 0.0, 1.0));  // too fine to see from far off
	float dense = smoothstep(0.42, 0.72, 0.6 * broad + 0.6 * thin) * smoothstep(11.0, 11.9, r) * smoothstep(17.2, 16.7, r);
	dense *= 1.0 - smoothstep(14.35, 14.5, r) * smoothstep(15.0, 14.85, r);
	// In the shadow: behind the planet, and no further from the line of the sun than the planet is wide.
	float along = dot(from_middle, sun);
	float off = length(from_middle - sun * along);
	float lit = along < 0.0 ? smoothstep(0.93, 1.03, off) : 1.0;
	ALBEDO = mix(vec3(0.30, 0.18, 0.10), vec3(0.83, 0.68, 0.50), smoothstep(0.35, 0.65, thin)) * light * (0.03 + 0.97 * lit);
	ALPHA = dense * 0.92;
}
