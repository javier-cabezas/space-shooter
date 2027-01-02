shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled, skip_vertex_transform;

// A comet in the depth: a bright nucleus in its coma, a wide tail of dust that bends, and a straight thin one of glowing
// gas. The tails are bands along lines in space that turn their flat side to the eye, so they get shorter and longer as
// the eye goes round them.
//
// UV goes across a band and along it; UV2.x says which part it is: 0 the head, 1 the gas, 2 the dust.
varying vec2 at;
varying flat float part;
varying flat float seed;

float hash(vec2 p) {
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = p - i;
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

void vertex() {
	// -z of the model is the way it flies, and a unit is the length of its tails.
	vec3 nucleus = MODEL_MATRIX[3].xyz;
	float size = length(MODEL_MATRIX[2].xyz);
	vec3 back = MODEL_MATRIX[2].xyz / size;
	vec3 side = MODEL_MATRIX[0].xyz / size;
	part = UV2.x;
	seed = INSTANCE_CUSTOM.x;
	float t = UV.y;
	at = vec2(UV.x * 2.0 - 1.0, t);
	vec3 p;
	if (part < 0.5) {
		at.y = t * 2.0 - 1.0;
		p = nucleus + (INV_VIEW_MATRIX[0].xyz * at.x + INV_VIEW_MATRIX[1].xyz * at.y) * size * 0.17;
	} else {
		bool gas = part < 1.5;
		float bend = gas ? 0.0 : 0.30;
		float far_ = gas ? 1.0 : 0.82;
		float lean = gas ? -0.10 : 0.02;
		vec3 along = normalize(back + side * (lean + 2.0 * bend * t));
		p = nucleus + (back * t + side * (lean * t + bend * t * t)) * size * far_;
		vec3 over = normalize(cross(along, CAMERA_POSITION_WORLD - p));
		float wide = gas ? 0.022 + 0.05 * t : 0.028 + 0.19 * pow(t, 0.75);
		p += over * at.x * wide * size;
	}
	POSITION = PROJECTION_MATRIX * (VIEW_MATRIX * vec4(p, 1.0));
}

void fragment() {
	vec3 light;
	if (part < 0.5) {
		float r = length(at);
		float edge = pow(max(1.0 - r, 0.0), 1.6);
		float coma = 0.016 / (r * r + 0.016);
		float core = 5.0 * exp(-r * r * 700.0);
		light = (vec3(0.80, 0.95, 0.92) * coma * 1.5 + vec3(0.16, 0.42, 0.36) * 0.45) * edge + vec3(1.0, 0.97, 0.90) * core;
	} else if (part < 1.5) {
		// Threads that run along it and waver, as the wind from the sun blows the gas away.
		float x = at.x + 0.25 * (noise(vec2(at.y * 7.0 - TIME * 0.5, seed)) - 0.5) * at.y;
		float threads = noise(vec2(x * 7.0 + seed, at.y * 2.5 - TIME * 0.35)) * 0.65 + noise(vec2(x * 17.0 - seed, at.y * 5.0 - TIME * 0.6)) * 0.35;
		float across = exp(-x * x * 5.0) * (1.0 - smoothstep(0.7, 1.0, abs(at.x)));
		float along = smoothstep(0.0, 0.03, at.y) * pow(max(1.0 - at.y, 0.0), 1.6);
		light = vec3(0.20, 0.48, 1.0) * across * along * (0.25 + 1.35 * threads * threads) * 1.25;
	} else {
		// The heavy grains lag behind: that edge is softer, and there are faint bands across it.
		float bands = 0.8 + 0.35 * noise(vec2(at.x * 2.5 + seed, at.y * 4.0 + at.x * 1.5)) + 0.18 * noise(vec2(at.x * 9.0, at.y * 1.5 + seed));
		float across = smoothstep(-1.0, -0.15, at.x) * (1.0 - smoothstep(0.05, 1.0, at.x));
		float along = smoothstep(0.0, 0.03, at.y) * pow(max(1.0 - at.y, 0.0), 1.9);
		light = mix(vec3(1.0, 0.90, 0.74), vec3(1.0, 0.66, 0.42), at.y) * across * along * bands * mix(1.25, 0.5, sqrt(max(at.y, 0.0)));
	}
	ALBEDO = light * 1.5;
}
