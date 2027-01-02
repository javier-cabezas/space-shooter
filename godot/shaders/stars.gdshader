shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled, skip_vertex_transform;

// Points of light in the depth under the field: the stars, far away, or the motes of dust that the ship flies through. Each
// has a place of its own in space, so the near ones go by faster than the far ones from any side. Nothing is stored: the
// number of a point gives all of it.
uniform vec2 depths = vec2(260.0, 2600.0);  // under the field, from the nearest to the farthest
uniform vec4 reach = vec4(-1.9, 1.9, -2.9, 0.6);  // what of that depth is filled, as tangents from the eye: x, then z
uniform float eye_height = 190.0;
uniform float travel = 0.0;  // how far the ship has come
uniform float trail = 0.0;   // how far it gets while the picture is taken
uniform float bright = 0.25;
uniform float size = 1.0;
uniform vec3 tint = vec3(1.0);
uniform bool dust = false;
uniform vec3 along = vec3(0.0);  // how far they go with the camera

varying vec2 at;            // from the middle of the point, in its own sizes
varying flat float length_; // of its streak, in the same
varying flat float halo;
varying flat vec3 light;

uvec3 scramble(uvec3 v) {
	v = v * 1664525u + 1013904223u;
	v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
	v ^= v >> 16u;
	v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
	return v;
}

vec3 chance(uint n, uint of) {
	return vec3(scramble(uvec3(n, of, n ^ 77u)) >> 8u) / 16777216.0;
}

float patch_(vec2 p) {
	vec2 i = floor(p);
	vec2 f = p - i;
	f = f * f * (3.0 - 2.0 * f);
	uvec2 u = uvec2(ivec2(i) + 4096);
	float a = chance(u.x + u.y * 9176u, 5u).x;
	float b = chance(u.x + 1u + u.y * 9176u, 5u).x;
	float c = chance(u.x + (u.y + 1u) * 9176u, 5u).x;
	float d = chance(u.x + 1u + (u.y + 1u) * 9176u, 5u).x;
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void vertex() {
	uint n = uint(INSTANCE_ID);
	vec3 a = chance(n, 1u);
	vec3 b = chance(n, 2u);
	float depth = depths.x * pow(depths.y / depths.x, a.z);
	float away = eye_height + depth;
	float long_ = (reach.w - reach.z) * away;
	vec3 p = vec3(mix(reach.x, reach.y, a.x) * away, -depth, 0.0);
	p.z = reach.z * away + mod(a.y * long_ + travel, long_);

	// Few are bright, as in the sky, and what is farther off is fainter.
	float power = pow(max(b.x, 0.0001), -0.55);
	p += along;
	vec3 from = p - CAMERA_POSITION_WORLD;
	float slant = from.y * from.y / dot(from, from);
	float flux = power * slant * bright;
	if (dust) {
		flux = bright * (0.4 + 0.6 * b.x) * slant * smoothstep(depths.x, depths.x * 1.6, depth) * (1.0 - smoothstep(depths.y * 0.5, depths.y, depth));
		light = tint;
	} else {
		// They stand closer together in some parts of the sky than in others.
		vec2 where = vec2(a.x, a.y) * vec2(13.0, 11.0);
		float crowd = 0.62 * patch_(where) + 0.38 * patch_(where * 2.7 + 31.0);
		flux *= 0.25 + 2.6 * crowd * crowd;
		vec3 warm = mix(vec3(1.0, 0.56, 0.30), vec3(1.0, 0.86, 0.68), smoothstep(0.0, 0.30, b.y));
		light = mix(mix(warm, vec3(1.0, 0.97, 0.94), smoothstep(0.25, 0.5, b.y)), vec3(0.58, 0.74, 1.0), smoothstep(0.55, 0.95, b.y)) * tint;
	}
	// The faint ones are as small as a pixel allows and only get fainter; the bright ones get a soft glow around them.
	float pixel = max(VIEWPORT_SIZE.y / 1080.0, 0.6);
	float over = max(flux - 1.0, 0.0);
	float wide = size * pixel * (1.25 + 0.55 * min(sqrt(over), 2.5));
	wide = max(wide, 1.15);
	halo = clamp(over * 0.3, 0.0, 1.0);
	light *= min(flux, 1.0 + 0.35 * sqrt(over));

	vec4 here = PROJECTION_MATRIX * (VIEW_MATRIX * vec4(p, 1.0));
	vec4 then = PROJECTION_MATRIX * (VIEW_MATRIX * vec4(p - vec3(0.0, 0.0, trail), 1.0));
	vec2 way = (here.xy / here.w - then.xy / then.w) * VIEWPORT_SIZE * 0.5;
	float far_ = length(way);
	way = far_ > 0.001 ? way / far_ : vec2(0.0, 1.0);
	far_ = min(far_, 90.0 * pixel);
	length_ = far_ / wide;
	light /= 1.0 + 0.45 * length_;  // the same light on more of the picture
	float room = halo > 0.0 ? 3.0 : 1.7;  // those without a glow need less
	at = VERTEX.xz * 2.0 * vec2(room, room + length_ * 0.5);
	vec2 off = (vec2(-way.y, way.x) * at.x + way * (at.y - length_ * 0.5)) * wide;
	here.xy += off / VIEWPORT_SIZE * 2.0 * here.w;
	if (here.w <= 0.0 || flux < 0.02) {
		here = vec4(2.0, 2.0, 2.0, 1.0);
	}
	POSITION = here;
}

void fragment() {
	vec2 d = vec2(at.x, max(abs(at.y) - length_ * 0.5, 0.0));
	float r = dot(d, d);
	float core = exp(-r * 2.6);
	float glow = halo * 0.07 * max(1.0 / (0.35 + r) - 1.0 / 9.35, 0.0);
	ALBEDO = light * (core + glow);
}
