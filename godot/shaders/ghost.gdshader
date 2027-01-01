shader_type spatial;
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled, fog_disabled;

// A hologram of a ship: its edges, its paint as faint light, and lines that run over it.
uniform sampler2D paint : source_color, filter_linear_mipmap_anisotropic;
uniform sampler2D lamps : source_color, hint_default_black, filter_linear_mipmap_anisotropic;

varying vec3 tint;
varying float strength;
varying vec3 on;

void vertex() {
	tint = pow(COLOR.rgb, vec3(2.2));
	strength = INSTANCE_CUSTOM.y;
	on = VERTEX;
}

void fragment() {
	float rim = pow(1.0 - clamp(dot(normalize(NORMAL), normalize(VIEW)), 0.0, 1.0), 2.0);
	float lines = 0.7 + 0.3 * sin(on.z * 26.0 + TIME * 9.0);
	vec3 own = texture(paint, UV).rgb;
	float grey = dot(own, vec3(0.3, 0.6, 0.1));
	ALBEDO = (tint * (0.10 + 0.55 * grey + 0.9 * rim) * lines + texture(lamps, UV).rgb * 1.5) * strength;
}
