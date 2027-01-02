shader_type spatial;
render_mode unshaded, blend_premul_alpha, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled, skip_vertex_transform;

// Something blows up: a fireball that several charges set off one after the other, each with a ball of its own. It is
// bright inside and where its surface folds in, and darker where it has met the cold. As it spreads it cools from white
// through yellow to a dark red and tears apart. There is no air, so no smoke stays behind: what has gone dark is gone.
//
// Instance: how far it is (0 to 1), a number of its own, 0 for fire and 1 for dust in the sun, and how bright.
uniform sampler3D lumps : repeat_enable, filter_linear;

uniform int steps : hint_range(4, 18) = 16;  // through the ball: the fewer, the cheaper and the grainier
uniform bool fine = true;

const int BALLS = 6;

varying vec2 at;
varying flat float reach;  // how far from the middle there can be anything by now
varying flat vec4 own;
varying flat vec3 tint;
varying flat vec3 right;
varying flat vec3 up;
varying flat vec3 near_;
varying flat vec4 ball_0;  // where the middle of each is, and how wide
varying flat vec4 ball_1;
varying flat vec4 ball_2;
varying flat vec4 ball_3;
varying flat vec4 ball_4;
varying flat vec4 ball_5;

float hash(float n) {
	return fract(sin(n * 12.9898) * 43758.5453);
}

// Fast at first and ever slower to look at, though it never stops.
float spread(float t) {
	return 0.72 * (1.0 - pow(1.0 - clamp(t, 0.0, 1.0), 4.0)) + 0.28 * t;
}

vec4 ball(int i, float t, float seed, float dust) {
	if (i == 0) {
		return vec4(0.0, 0.0, 0.0, 0.10 + 0.56 * spread(t));
	}
	float n = seed + float(i) * 3.17;
	float y = hash(n) * 1.4 - 0.7;
	float a = (float(i) + 0.8 * hash(n + 0.3)) * TAU / float(BALLS - 1);
	vec3 way = vec3(cos(a) * sqrt(1.0 - y * y), y, sin(a) * sqrt(1.0 - y * y));
	float since = t - (1.0 - dust) * 0.16 * hash(n + 0.6);
	if (since <= 0.0) {
		return vec4(way * 0.2, 0.0001);
	}
	float wide = mix(0.26, 0.46, hash(n + 0.9));
	return vec4(way * (0.12 + 0.28 * spread(t)), 0.06 + wide * spread(since / (1.0 - 0.16)));
}

// How far from the middle the folds of one can get.
float far_(vec4 b) {
	return length(b.xyz) + 1.35 * b.w;
}

void vertex() {
	own = INSTANCE_CUSTOM;
	tint = COLOR.rgb;
	float size = length(MODEL_MATRIX[0].xyz);
	right = INV_VIEW_MATRIX[0].xyz;
	up = INV_VIEW_MATRIX[1].xyz;
	near_ = INV_VIEW_MATRIX[2].xyz;
	ball_0 = ball(0, own.x, own.y, own.z);
	ball_1 = ball(1, own.x, own.y, own.z);
	ball_2 = ball(2, own.x, own.y, own.z);
	ball_3 = ball(3, own.x, own.y, own.z);
	ball_4 = ball(4, own.x, own.y, own.z);
	ball_5 = ball(5, own.x, own.y, own.z);
	reach = max(max(max(far_(ball_0), far_(ball_1)), max(far_(ball_2), far_(ball_3))), max(far_(ball_4), far_(ball_5)));
	reach = min(reach, 1.0);
	at = VERTEX.xz * 2.0 * reach;
	POSITION = PROJECTION_MATRIX * (VIEW_MATRIX * vec4(MODEL_MATRIX[3].xyz + (right * at.x + up * at.y) * size, 1.0));
}

// How deep a point is inside one: 1 in the middle, 0 at its edge.
float inside(vec3 p, vec4 b) {
	return 1.0 - length(p - b.xyz) / b.w;
}

vec3 glow_of(float heat) {
	vec3 c = mix(vec3(0.05, 0.003, 0.001), vec3(0.42, 0.030, 0.004), smoothstep(0.05, 0.32, heat));
	c = mix(c, vec3(1.15, 0.20, 0.015), smoothstep(0.28, 0.58, heat));
	c = mix(c, vec3(2.3, 0.85, 0.12), smoothstep(0.56, 0.88, heat));
	return mix(c, vec3(4.6, 3.6, 2.4), smoothstep(0.88, 1.5, heat));
}

void fragment() {
	float t = own.x;
	float r2 = dot(at, at);
	if (r2 >= reach * reach) {
		discard;
	}
	float deep = sqrt(reach * reach - r2);
	float grown = 0.16 + 0.84 * spread(t);
	vec3 shift = fract(vec3(own.y * 0.37, own.y * 0.71, own.y * 0.13));
	float step_ = 2.0 * deep / float(steps);
	float jitter = fract(52.9829189 * fract(dot(FRAGCOORD.xy, vec2(0.06711056, 0.00583715))));
	vec3 sum = vec3(0.0);
	float left = 1.0;
	float cooled = mix(1.6, 0.10, pow(t, 0.52));
	float torn = mix(-0.12, 0.95, smoothstep(0.10, 1.0, t));
	for (int i = 0; i < steps && left > 0.03; i++) {
		vec3 p = right * at.x + up * at.y + near_ * (deep - (float(i) + 0.25 + 0.5 * jitter) * step_);
		float f = max(max(max(inside(p, ball_0), inside(p, ball_1)), max(inside(p, ball_2), inside(p, ball_3))), max(inside(p, ball_4), inside(p, ball_5)));
		if (f < -0.35) {
			continue;
		}
		// Its folds spread with it, and roll a little on the way.
		vec3 q = p / grown;
		vec3 roll = textureLod(lumps, q * 0.20 + shift + vec3(0.0, 0.05 * t, 0.0), 0.0).rrr - 0.5;
		float broad = 1.0 - abs(textureLod(lumps, q * 0.34 + roll * 0.45 + shift.yzx, 0.0).r * 2.0 - 1.0);
		float small = broad;
		if (fine) {
			small = 1.0 - abs(textureLod(lumps, q * 0.95 + roll * 0.9 - vec3(0.0, 0.10 * t, 0.0) + shift.zxy, 0.0).r * 2.0 - 1.0);
		}
		float folds = broad * 0.62 + small * 0.38;  // near 1 in the creases
		float thick = smoothstep(0.0, 0.30, f + 1.25 * (0.60 - folds) - torn * (0.35 + 0.65 * folds));
		if (thick <= 0.0) {
			continue;
		}
		float heat = cooled * (0.16 + 0.95 * smoothstep(0.45, 1.0, folds) + 0.45 * clamp(f, 0.0, 1.0));
		vec3 light = glow_of(heat);
		float solid = thick * mix(9.0, 2.2, smoothstep(0.1, 0.9, t));
		if (own.z > 0.5) {
			light = tint * (0.25 + 0.75 * clamp(dot(normalize(p + 0.001), vec3(-0.56, 0.71, -0.41)) * 0.6 + 0.4, 0.0, 1.0)) * (1.3 - 0.7 * folds);
			solid *= 0.35;
		}
		float took = 1.0 - exp(-solid * step_);
		sum += left * took * light;
		left *= 1.0 - took;
	}
	float out_ = (1.0 - smoothstep(0.62, 1.0, t)) * (1.0 - smoothstep(0.90, 1.0, sqrt(r2)));
	ALBEDO = sum * out_ * own.w;
	ALPHA = (1.0 - left) * out_ * mix(0.85, 0.35, smoothstep(0.2, 0.8, t)) * min(own.w, 1.0);
}
