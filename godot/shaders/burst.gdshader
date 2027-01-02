shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled, skip_vertex_transform;

// Something blows up where there is no air: a ball of hot gas that spreads evenly to all sides, thins out as it does and
// cools from white through yellow to a dark red. Nothing holds it back, so it doesn't roll up, and no smoke stays behind.
// The lumps in it fly apart with it.
//
// Instance: how far it is (0 to 1), a number of its own, 0 for fire and 1 for dust in the sun, and how bright.
uniform sampler3D lumps : repeat_enable, filter_linear;

varying vec2 at;
varying flat vec4 own;
varying flat vec3 tint;
varying flat vec3 right;
varying flat vec3 up;
varying flat vec3 near_;

void vertex() {
	own = INSTANCE_CUSTOM;
	tint = COLOR.rgb;
	float size = length(MODEL_MATRIX[0].xyz);
	at = VERTEX.xz * 2.0;
	right = INV_VIEW_MATRIX[0].xyz;
	up = INV_VIEW_MATRIX[1].xyz;
	near_ = INV_VIEW_MATRIX[2].xyz;
	POSITION = PROJECTION_MATRIX * (VIEW_MATRIX * vec4(MODEL_MATRIX[3].xyz + (right * at.x + up * at.y) * size, 1.0));
}

vec3 glow_of(float heat) {
	// As hot things glow, from red to blue-white.
	vec3 c = mix(vec3(0.55, 0.035, 0.008), vec3(1.0, 0.20, 0.02), smoothstep(0.0, 0.35, heat));
	c = mix(c, vec3(1.0, 0.50, 0.11), smoothstep(0.3, 0.7, heat));
	return mix(c, vec3(1.0, 0.93, 0.85), smoothstep(0.7, 1.15, heat));
}

void fragment() {
	float t = own.x;
	// Fast at first, and then ever on at the same speed.
	float ball = 0.16 + 0.84 * (0.55 * t + 0.45 * (1.0 - pow(1.0 - t, 5.0)));
	vec2 q = at / ball;
	float r2 = dot(q, q);
	if (r2 >= 1.0) {
		discard;
	}
	float deep = sqrt(1.0 - r2);
	float a = own.y * 0.731;
	vec3 shift = fract(vec3(own.y * 0.37, own.y * 0.71, own.y * 0.13));
	mat3 turn = mat3(vec3(cos(a), sin(a), 0.0), vec3(-sin(a), cos(a), 0.0), vec3(0.0, 0.0, 1.0));
	const int STEPS = 14;
	float step_ = 2.0 * deep / float(STEPS);
	float jitter = 0.38 + 0.24 * fract(52.9829189 * fract(dot(FRAGCOORD.xy, vec2(0.06711056, 0.00583715))));
	vec3 sum = vec3(0.0);
	float cooled = 1.1 * pow(1.0 - t, 1.3);
	for (int i = 0; i < STEPS; i++) {
		float z = -deep + (float(i) + jitter) * step_;
		vec3 p = turn * (right * q.x + up * q.y + near_ * z);
		float r = length(p);
		vec3 way = p / max(r, 0.001);
		// The lumps are drawn out along the way they fly, and the fast ones are ahead of the rest.
		float coarse = texture(lumps, way * 0.30 + p * 0.06 + shift).r;
		float fine = texture(lumps, way * 0.85 + p * 0.28 + shift.zxy).r;
		float edge = 0.40 + 1.25 * clamp(coarse - 0.22, 0.0, 0.45);
		float fringe = (1.0 - smoothstep(edge * 0.45, edge, r)) * mix(1.0, smoothstep(0.0, edge * 0.8, r), smoothstep(0.05, 0.5, t));
		float knots = mix(0.5, smoothstep(0.36, 0.74, fine * 0.7 + coarse * 0.3), smoothstep(0.05, 0.45, r));  // in the middle they are too close together to be told apart
		float density = fringe * (0.06 + 2.6 * knots * knots);
		float heat = cooled * (0.45 + 0.8 * knots) * (1.25 - 0.7 * r);
		sum += mix(glow_of(heat) * (0.2 + heat * 1.5), tint * (0.55 + 0.45 * dot(transpose(turn) * way, normalize(vec3(-0.56, 0.71, -0.41)))), own.z) * density * step_;
	}
	float thin = pow(1.0 - t, 1.2) / (0.25 + 1.5 * ball * ball);
	ALBEDO = sum * thin * own.w;
}
