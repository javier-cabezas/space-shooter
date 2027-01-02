shader_type spatial;
render_mode diffuse_burley, specular_schlick_ggx;

uniform sampler2D paint : source_color, filter_linear_mipmap_anisotropic;
uniform sampler2D surface : hint_default_white, filter_linear_mipmap_anisotropic;  // occlusion, roughness, metal
uniform sampler2D bumps : hint_normal, filter_linear_mipmap_anisotropic;
uniform sampler2D lamps : source_color, hint_default_black, filter_linear_mipmap_anisotropic;
uniform float lamp_light = 6.0;
uniform bool alone = false;  // not one of many: it has no colour or flash of its own

varying vec2 own;

void vertex() {
	own = alone ? vec2(0.0, 1.0) : INSTANCE_CUSTOM.xy;
}

void fragment() {
	vec3 orm = texture(surface, UV).rgb;
	ALBEDO = texture(paint, UV).rgb * (alone ? vec3(1.0) : COLOR.rgb);
	AO = orm.r;
	AO_LIGHT_AFFECT = 0.35;
	ROUGHNESS = orm.g;
	METALLIC = orm.b;
	NORMAL_MAP = texture(bumps, UV).rgb;
	EMISSION = texture(lamps, UV).rgb * lamp_light * own.y + vec3(1.0, 0.95, 0.9) * own.x * 0.8;
}
