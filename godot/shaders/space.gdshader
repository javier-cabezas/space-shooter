shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

// A picture of far space on a wide plane. Clouds are tiled by mirroring them, so that they have no seams. Stars would
// show that, so each column of theirs is shifted instead.
uniform sampler2D picture : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec2 size = vec2(60.0, 90.0);  // of one tile, in Godot's units
uniform vec2 middle = vec2(0.0);
uniform float scroll = 0.0;            // in tiles
uniform vec3 tint = vec3(1.0);
uniform bool mirrored = true;
uniform float reach = 500.0;

varying vec2 at;

void vertex() {
	at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xz - middle;
}

void fragment() {
	vec2 uv = at / size + 0.5 - vec2(0.0, scroll);
	vec2 at_ = mirrored ? clamp(1.0 - abs(mod(uv, 2.0) - 1.0), 0.002, 0.998) : uv + vec2(0.0, floor(uv.x) * 0.37);
	vec4 c = textureGrad(picture, at_, dFdx(uv), dFdy(uv));
	if (mirrored) {
		// Beside the field the clouds are others of the same kind, so that a wide or a low view shows no pattern.
		vec2 turned = mat2(vec2(0.62, 0.35), vec2(-0.35, 0.62)) * uv + vec2(0.37, 0.21);
		vec2 other = clamp(1.0 - abs(mod(turned, 2.0) - 1.0), 0.002, 0.998);
		vec2 again = mat2(vec2(0.43, -0.71), vec2(0.71, 0.43)) * uv + vec2(0.11, 0.63);
		vec2 third = clamp(1.0 - abs(mod(again, 2.0) - 1.0), 0.002, 0.998);
		vec4 wide = mix(textureGrad(picture, other, dFdx(turned), dFdy(turned)), textureGrad(picture, third, dFdx(again), dFdy(again)), 0.5 + 0.5 * sin(uv.x * 1.9 + uv.y * 1.3));
		c = mix(c, wide, smoothstep(0.35, 0.75, abs(uv.x - 0.5)));
	}
	ALBEDO = c.rgb * c.a * tint * (1.0 - smoothstep(reach * 0.45, reach, length(at)));
}
