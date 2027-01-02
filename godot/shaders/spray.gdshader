shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled, skip_vertex_transform;

// Glowing bits that an explosion throws to all sides, up and down too. Each flies on in a straight line at the speed it
// started with, and goes out as it cools. The same instances as the burst's.
varying vec2 at;
varying flat vec3 light;

float hash(float n) {
	return fract(sin(n * 12.9898) * 43758.5453);
}

void vertex() {
	float t = INSTANCE_CUSTOM.x;
	float n = UV2.x + INSTANCE_CUSTOM.y * 7.31;
	float size = length(MODEL_MATRIX[0].xyz);
	float up = hash(n) * 1.5 - 0.75;
	float round_ = hash(n + 0.37) * TAU;
	vec3 way = vec3(cos(round_) * sqrt(1.0 - up * up), up, sin(round_) * sqrt(1.0 - up * up));
	float speed = mix(0.45, 2.1, pow(hash(n + 0.71), 1.7));
	float life = mix(0.45, 1.0, hash(n + 0.53));
	float left = clamp(1.0 - t / life, 0.0, 1.0);
	float tail = min(0.13 * speed, t * speed);
	vec3 head = MODEL_MATRIX[3].xyz + way * (0.08 + speed * t) * size;
	vec3 over = normalize(cross(way, CAMERA_POSITION_WORLD - head));
	float wide = (0.005 + 0.011 * hash(n + 0.19) * hash(n + 0.23)) * size + 0.035;
	at = UV * 2.0 - 1.0;
	vec3 p = head + over * at.x * wide - way * (UV.y * (tail * size + 2.0 * wide) - wide);
	float heat = left * (0.7 + 0.5 * hash(n + 0.91));
	light = mix(mix(vec3(0.8, 0.07, 0.01), vec3(1.0, 0.45, 0.10), smoothstep(0.05, 0.5, heat)), vec3(1.0, 0.90, 0.72), smoothstep(0.5, 1.0, heat));
	light = mix(light, COLOR.rgb, INSTANCE_CUSTOM.z) * sqrt(left) * 1.7 * INSTANCE_CUSTOM.w;
	POSITION = left > 0.0 ? PROJECTION_MATRIX * (VIEW_MATRIX * vec4(p, 1.0)) : vec4(2.0, 2.0, 2.0, 1.0);
}

void fragment() {
	float along = at.y * 0.5 + 0.5;  // 0 at its head
	ALBEDO = light * exp(-at.x * at.x * 4.0) * smoothstep(0.0, 0.12, along) * pow(max(1.0 - along, 0.0), 1.3);
}
