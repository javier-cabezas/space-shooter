shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, depth_test_disabled, shadows_disabled, fog_disabled, skip_vertex_transform;

// A bolt of plasma in flight, as from a blaster: a rod that is white hot inside, in a sheath of its colour, which glows
// around it. It is thick and bright at the front, and thinner behind. It turns its flat side to the eye from anywhere.
//
// The model's -z is the way it flies, and its length there is half the rod's. Its x is as long as the rod is wide, half of
// it too. Instance: how bright, a number of its own, how white its middle is, and how much it boils.
varying vec2 at;            // from the middle, in widths
varying flat float long_;   // half its length, in widths
varying flat vec4 own;
varying flat vec3 tint;

const float HALO = 3.7;  // how far around it the glow goes, in widths

void vertex() {
	float half_ = length(MODEL_MATRIX[2].xyz);
	float wide = length(MODEL_MATRIX[0].xyz);
	vec3 ahead = -MODEL_MATRIX[2].xyz / half_;
	vec3 to_eye = normalize(CAMERA_POSITION_WORLD - MODEL_MATRIX[3].xyz);
	vec3 over = cross(ahead, to_eye);
	over = dot(over, over) > 1e-8 ? normalize(over) : INV_VIEW_MATRIX[0].xyz;  // right at the eye
	vec3 along = cross(to_eye, over);  // as it is seen: shorter when it flies at the eye or away
	along *= dot(along, ahead) < 0.0 ? -1.0 : 1.0;
	float seen = max(abs(dot(along, ahead)), 0.25);
	own = INSTANCE_CUSTOM;
	tint = pow(COLOR.rgb, vec3(2.2));
	long_ = half_ * seen / wide;
	at = (UV * 2.0 - 1.0) * vec2(HALO, long_ + HALO);
	vec3 p = MODEL_MATRIX[3].xyz + (over * at.x + along * at.y) * wide;
	POSITION = PROJECTION_MATRIX * (VIEW_MATRIX * vec4(p, 1.0));
}

void fragment() {
	float rod = max(long_ - 1.0, 0.0);
	float up = at.y;  // 1 rod ahead at its tip
	float back = clamp((rod - up) / max(2.0 * rod, 0.001), 0.0, 1.0);
	float off = length(vec2(at.x, up - clamp(up, -rod, rod)));
	// It tapers to the back, and boils if it is a big one.
	float boil = own.w * 0.22 * (sin(at.x * 5.0 + TIME * 31.0 + own.y) + sin(up * 4.0 + TIME * 47.0 + own.y * 3.0));
	float r = off / mix(1.0, 0.55, back * back) + boil * 0.5;
	float core = 1.0 - smoothstep(0.22, 0.62, r);
	float sheath = 1.0 - smoothstep(0.55, 1.15, r);
	float glow = exp(-off * 1.25) * (1.0 - smoothstep(HALO - 1.5, HALO, off));
	float strong = mix(1.0, 0.55, back);
	vec3 light = tint * (sheath * 1.9 + glow * 0.5) + mix(tint, vec3(1.0), own.z) * core * 2.3;
	ALBEDO = light * strong * own.x;
}
