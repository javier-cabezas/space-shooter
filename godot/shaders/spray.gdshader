shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled, skip_vertex_transform;

// Embers that an explosion leaves: small glowing bits that drift apart from all over the fireball, each at a speed of its
// own, flicker and go out. They are points, and not rays from its middle. The same instances as the burst's.
varying vec2 at;
varying flat vec3 light;

float hash(float n) {
	return fract(sin(n * 12.9898) * 43758.5453);
}

float spread_(float t) {
	return 0.55 * t + 0.45 * (1.0 - pow(1.0 - t, 3.0));
}

vec3 any_way(float n) {
	float y = hash(n) * 2.0 - 1.0;
	float a = hash(n + 0.37) * TAU;
	return vec3(cos(a) * sqrt(1.0 - y * y), y, sin(a) * sqrt(1.0 - y * y));
}

void vertex() {
	float t = INSTANCE_CUSTOM.x;
	float n = UV2.x + INSTANCE_CUSTOM.y * 7.31;
	float size = length(MODEL_MATRIX[0].xyz);
	vec3 from = any_way(n) * 0.34 * hash(n + 0.11);
	vec3 way = normalize(from * 2.0 + any_way(n + 5.0) * 0.6 + vec3(1e-5));
	float speed = mix(0.15, 1.25, pow(hash(n + 0.71), 2.2));
	float life = mix(0.45, 1.0, hash(n + 0.53));
	float left = clamp(1.0 - t / life, 0.0, 1.0) * smoothstep(0.02, 0.10, t);
	vec3 head = MODEL_MATRIX[3].xyz + (from + way * speed * spread_(t)) * size;
	vec3 over = cross(way, CAMERA_POSITION_WORLD - head);
	over = dot(over, over) > 1e-8 ? normalize(over) : INV_VIEW_MATRIX[0].xyz;
	float wide = (0.004 + 0.016 * pow(hash(n + 0.19), 3.0)) * size + 0.05;
	at = UV * 2.0 - 1.0;
	vec3 p = head + over * at.x * wide - way * at.y * wide * (1.0 + 0.9 * speed);
	float flicker = 0.7 + 0.3 * sin(t * 60.0 * (0.5 + hash(n + 0.83)) + n);
	float heat = left * (0.75 + 0.4 * hash(n + 0.91));
	light = mix(mix(vec3(0.7, 0.05, 0.01), vec3(1.0, 0.36, 0.07), smoothstep(0.05, 0.5, heat)), vec3(1.0, 0.80, 0.50), smoothstep(0.5, 1.0, heat));
	light = mix(light, COLOR.rgb, INSTANCE_CUSTOM.z) * sqrt(left) * flicker * 2.6 * INSTANCE_CUSTOM.w;
	POSITION = left > 0.0 ? PROJECTION_MATRIX * (VIEW_MATRIX * vec4(p, 1.0)) : vec4(2.0, 2.0, 2.0, 1.0);
}

void fragment() {
	ALBEDO = light * exp(-dot(at, at) * 5.0) * (1.0 - smoothstep(0.8, 1.0, length(at)));
}
