shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled, skip_vertex_transform;

// A comet in the depth: a bright nucleus in its coma, a short blue tail of gas, and the long trail of dust it leaves. The
// trail stays where the comet has been: the head flies on from it, while it spreads, breaks up and grows faint. Grains
// glitter in it, and drift apart. All of it is bands and points that turn to the eye.
//
// -z of the model is the way it flies, and a unit is the length of its trail. UV goes across a band and along it; UV2.x
// says which part it is: 0 the head, 1 the gas, 2 the trail, 3 a grain, whose number is UV2.y.
// Instance: a number of its own, how far it has come in lengths of its trail, and how bright its head is and its trail.
// COLOR.r is how wide the coma is, in the same lengths.
varying vec2 at;
varying flat float part;
varying flat float seed;
varying flat float come;
varying flat vec2 bright;
varying flat vec3 light_;

const float GRAINS = 150.0;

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

// How far the trail has spread, this far behind the head.
float wide_at(float t, float coma) {
	return coma * 0.16 + 0.105 * pow(max(t, 0.0), 0.8);
}

// Where it has drifted to by then. It is tied to the place, so the trail doesn't wag.
float drift(float t) {
	return (noise(vec2((come - t) * 5.0 + seed, seed)) - 0.5) * 0.11 * t;
}

void vertex() {
	vec3 nucleus = MODEL_MATRIX[3].xyz;
	float size = length(MODEL_MATRIX[2].xyz);
	vec3 back = MODEL_MATRIX[2].xyz / size;
	vec3 side = MODEL_MATRIX[0].xyz / size;
	vec3 above = MODEL_MATRIX[1].xyz / size;
	part = UV2.x;
	seed = INSTANCE_CUSTOM.x;
	come = INSTANCE_CUSTOM.y;
	bright = INSTANCE_CUSTOM.zw;
	light_ = vec3(0.0);
	float coma = COLOR.r;
	at = vec2(UV.x * 2.0 - 1.0, UV.y);
	vec3 p;
	if (part < 0.5) {
		at.y = UV.y * 2.0 - 1.0;
		p = nucleus + (INV_VIEW_MATRIX[0].xyz * at.x + INV_VIEW_MATRIX[1].xyz * at.y) * size * coma;
	} else if (part < 2.5) {
		bool gas = part < 1.5;
		float t = UV.y;
		vec3 line;
		float wide;
		if (gas) {
			line = back * t * coma * 4.5 + side * t * coma * 0.5;
			wide = coma * (0.14 + 0.34 * t);
		} else {
			line = back * t + side * drift(t);
			wide = wide_at(t, coma) * 1.5;
		}
		p = nucleus + line * size;
		p += normalize(cross(back, CAMERA_POSITION_WORLD - p)) * at.x * wide * size;
	} else {
		// The grains lie at places on its way. The last one goes out as a new one comes off the head.
		float place_ = floor(come * GRAINS) - UV2.y;
		float t = come - place_ / GRAINS;
		vec2 a = vec2(hash(vec2(place_, seed)), hash(vec2(seed, place_ + 0.5)));
		vec2 off = vec2(cos(a.x * TAU), sin(a.x * TAU)) * sqrt(a.y) * wide_at(t, coma) * 1.05;
		p = nucleus + (back * t + side * (drift(t) + off.x) + above * off.y) * size;
		float big = hash(vec2(place_ + 0.3, seed));
		float wide = (0.0011 + 0.0032 * big * big * big * big) * size;
		at.y = UV.y * 2.0 - 1.0;
		p += (INV_VIEW_MATRIX[0].xyz * at.x + INV_VIEW_MATRIX[1].xyz * at.y) * wide;
		float twinkle = 0.55 + 0.45 * sin(TIME * (2.0 + 5.0 * a.x) + a.y * 40.0);
		light_ = mix(vec3(1.0, 0.93, 0.80), vec3(0.62, 0.80, 1.0), a.y) * twinkle * smoothstep(0.0, 0.02, t) * pow(max(1.0 - t, 0.0), 1.3) * 1.6;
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
		light = ((vec3(0.80, 0.95, 0.92) * coma * 1.5 + vec3(0.16, 0.42, 0.36) * 0.45) * edge + vec3(1.0, 0.97, 0.90) * core) * bright.x;
	} else if (part < 1.5) {
		// Threads that run along it and waver, as the wind from the sun blows the gas away.
		float x = at.x + 0.25 * (noise(vec2(at.y * 5.0 - TIME * 0.5, seed)) - 0.5) * at.y;
		float threads = noise(vec2(x * 7.0 + seed, at.y * 2.0 - TIME * 0.5)) * 0.65 + noise(vec2(x * 15.0 - seed, at.y * 4.0 - TIME * 0.8)) * 0.35;
		float across = exp(-x * x * 5.0) * (1.0 - smoothstep(0.7, 1.0, abs(at.x)));
		float along = smoothstep(0.0, 0.03, at.y) * pow(max(1.0 - at.y, 0.0), 1.6);
		light = vec3(0.20, 0.48, 1.0) * across * along * (0.3 + 1.2 * threads * threads) * bright.x;
	} else if (part < 2.5) {
		float t = at.y;
		float where = come - t;  // on its way, where the dust has been since
		float x = at.x * 1.5;
		// Close to the head it is one band. Farther back it comes apart into puffs and threads that grow with it.
		float broad = noise(vec2(x * 1.6 + seed * 1.7, where * 13.0));
		float mid = noise(vec2(x * 3.7 - seed, where * 31.0 + x * 1.2));
		float fine = noise(vec2(x * 8.0 + seed, where * 60.0 - x * 2.0));
		float lumps = broad * 0.5 + mid * 0.32 + fine * 0.18;
		float loose = smoothstep(0.02, 0.55, t);
		float body = mix(1.0, smoothstep(0.26, 0.78, lumps) * 1.9, loose);
		float spread = x * (1.0 + (broad - 0.5) * 0.9 * loose);
		float across = exp(-spread * spread * mix(4.5, 2.6, loose)) * (1.0 - smoothstep(0.8, 1.0, abs(at.x)));
		float along = smoothstep(0.0, 0.012, t) * pow(max(1.0 - t, 0.0), 1.5) / (1.0 + 5.5 * t);
		vec3 dust = mix(vec3(0.92, 0.94, 0.90), vec3(0.86, 0.60, 0.42), smoothstep(0.0, 0.35, t));
		dust = mix(dust, vec3(0.42, 0.36, 0.52), smoothstep(0.35, 1.0, t));
		light = dust * across * along * body * 1.15 * bright.y;
	} else {
		light = light_ * exp(-dot(at, at) * 4.0) * (1.0 - smoothstep(0.8, 1.0, length(at))) * bright.y;
	}
	ALBEDO = light * 1.5;
}
