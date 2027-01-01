shader_type sky;

// What the hulls mirror. It is never seen itself: a dark floor, a bright band, and a dimmer top, as the models were lit
// when their pictures were rendered.
void sky() {
	float up = EYEDIR.y * 0.5 + 0.5;
	vec3 c = mix(vec3(0.010, 0.012, 0.025), vec3(0.10, 0.12, 0.19), clamp((up - 0.30) / 0.32, 0.0, 1.0));
	c = mix(c, vec3(0.85, 0.86, 0.92), clamp((up - 0.62) / 0.18, 0.0, 1.0));
	c = mix(c, vec3(0.22, 0.24, 0.32), clamp((up - 0.80) / 0.15, 0.0, 1.0));
	COLOR = c * 0.6;
}
