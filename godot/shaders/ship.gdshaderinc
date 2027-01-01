// The paint, metal, bumps and lamps of a model, as export_models.py bakes them. COLOR darkens or colours one of many;
// INSTANCE_CUSTOM has how much it flashes, how bright its lamps are, and two more for the shaders that need them.
uniform sampler2D paint : source_color, filter_linear_mipmap_anisotropic;
uniform sampler2D surface : hint_default_white, filter_linear_mipmap_anisotropic;  // occlusion, roughness, metal
uniform sampler2D bumps : hint_normal, filter_linear_mipmap_anisotropic;
uniform sampler2D lamps : source_color, hint_default_black, filter_linear_mipmap_anisotropic;
uniform float lamp_light = 6.0;
uniform bool coloured_lamps = false;  // the colour is that of the lamps, not of the paint
uniform bool alone = false;  // not one of many: it has no colour or flash of its own

varying vec4 own;
varying vec3 on;  // where it is on the model
#ifdef WEDGE
uniform sampler2D lamps_part : source_color, hint_default_black, filter_linear_mipmap_anisotropic;
uniform sampler2D lamps_full : source_color, hint_default_black, filter_linear_mipmap_anisotropic;
#endif

void vertex() {
	own = alone ? vec4(0.0, 1.0, 0.0, 0.0) : INSTANCE_CUSTOM;
	on = VERTEX;
}

#ifdef HALF
float grain(vec3 p) {
	return fract(sin(dot(floor(p), vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}
#endif

void fragment() {
	vec3 light = texture(lamps, UV).rgb;
#ifdef HALF
	// Two halves of a boss are drawn apart, each with or without its gun. It goes in pieces at the end.
	if (own.z * on.x < 0.0 || grain(on * 5.0) * 0.6 + grain(on * 1.7) * 0.4 < own.w) {
		discard;
	}
#endif
#ifdef SKIN
	if (abs(on.x) > own.z) {  // plated this far out
		discard;
	}
#endif
#ifdef WEDGE
	// Lit from the top round to the right, as far as it is full, and in another colour once it is.
	if (own.z > 1.5) {
		light = texture(lamps_full, UV).rgb;
	} else if (fract(atan(on.x, -on.z) / TAU + 1.0) < own.z) {
		light = texture(lamps_part, UV).rgb;
	}
#endif
	vec3 orm = texture(surface, UV).rgb;
	ALBEDO = texture(paint, UV).rgb * (alone || coloured_lamps ? vec3(1.0) : COLOR.rgb);
	AO = orm.r;
	AO_LIGHT_AFFECT = 0.35;
	ROUGHNESS = orm.g;
	METALLIC = orm.b;
	NORMAL_MAP = texture(bumps, UV).rgb;
	EMISSION = light * lamp_light * own.y * (coloured_lamps && !alone ? pow(COLOR.rgb, vec3(2.2)) : vec3(1.0)) + vec3(1.0, 0.95, 0.9) * own.x * 0.3;
}
