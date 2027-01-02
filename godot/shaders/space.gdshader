shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

// The clouds of far space. They are so far away that only the way one looks at them counts, and not where from. From above
// the picture fills the field. It is laid out as on the inside of a ball, so that a low view doesn't draw it into stripes,
// and tiled by mirroring it, so that it has no seams.
uniform sampler2D picture : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 eye = vec3(0.0, 180.0, 45.0);  // where the field is looked at from when the camera rests
uniform vec2 field = vec2(60.0, 90.0);
uniform float scroll = 0.0;                 // in tiles
uniform vec3 tint = vec3(1.0);

varying vec3 way;

vec2 flat_(vec3 w) {
	return w.xz * 1.6 / (abs(w.y) + 0.6 * length(w));
}

void vertex() {
	way = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz - CAMERA_POSITION_WORLD;
}

void fragment() {
	vec2 uv = (flat_(way) - flat_(-eye)) * eye.y / field + 0.5 - vec2(0.0, scroll);
	vec2 at_ = clamp(1.0 - abs(mod(uv, 2.0) - 1.0), 0.002, 0.998);
	vec4 c = textureGrad(picture, at_, dFdx(uv), dFdy(uv));
	// Beside the field the clouds are others of the same kind, so that a wide or a low view shows no pattern.
	vec2 turned = mat2(vec2(0.62, 0.35), vec2(-0.35, 0.62)) * uv + vec2(0.37, 0.21);
	vec2 other = clamp(1.0 - abs(mod(turned, 2.0) - 1.0), 0.002, 0.998);
	vec2 again = mat2(vec2(0.43, -0.71), vec2(0.71, 0.43)) * uv + vec2(0.11, 0.63);
	vec2 third = clamp(1.0 - abs(mod(again, 2.0) - 1.0), 0.002, 0.998);
	// Worked out for all of them: what is inside a branch has no neighbours to compare with.
	vec2 wide_x = dFdx(turned);
	vec2 wide_y = dFdy(turned);
	vec2 more_x = dFdx(again);
	vec2 more_y = dFdy(again);
	float beside = max(smoothstep(0.35, 0.75, abs(uv.x - 0.5)), smoothstep(0.6, 1.1, abs(uv.y + scroll - 0.5)));
	if (beside > 0.0) {
		vec4 wide = mix(textureGrad(picture, other, wide_x, wide_y), textureGrad(picture, third, more_x, more_y), 0.5 + 0.5 * sin(uv.x * 1.9 + uv.y * 1.3));
		c = mix(c, wide, beside);
	}
	ALBEDO = c.rgb * c.a * tint;
}
