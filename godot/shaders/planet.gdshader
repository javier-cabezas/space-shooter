shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled;

// The same daylight as in the game: a soft edge to the night, and air that shines along the sunny side.
uniform sampler2D map : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 sun = vec3(-0.581, 0.641, -0.501);
uniform vec3 air : source_color = vec3(0.30, 0.50, 0.66);
uniform float light = 0.6;
uniform sampler2D glow : source_color, hint_default_black, filter_linear_mipmap_anisotropic, repeat_enable;
uniform bool night_glow = false;  // it is only seen at night
uniform sampler2D clouds : source_color, hint_default_transparent, filter_linear_mipmap_anisotropic, repeat_enable;
uniform float drift = 0.0;        // the clouds go round faster than the ground

varying vec3 way;

void vertex() {
	way = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	vec3 n = normalize(way);
	float toward = dot(n, sun);
	float day = pow(clamp((toward + 0.05) / 0.8, 0.0, 1.0), 1.5) * light;
	float edge = 1.0 - clamp(dot(normalize(NORMAL), normalize(VIEW)), 0.0, 1.0);
	vec3 ground = texture(map, UV).rgb;
	vec2 above = UV + vec2(drift, 0.0);
	ground *= 1.0 - 0.45 * textureGrad(clouds, above + vec2(0.006, 0.004), dFdx(UV), dFdy(UV)).a;  // their shadow
	vec4 cloud = textureGrad(clouds, above, dFdx(UV), dFdy(UV));
	ground = mix(ground, cloud.rgb, cloud.a * 0.92);
	float shown = night_glow ? clamp(1.0 - day / max(light, 0.01) * 4.0, 0.0, 1.0) * (1.0 - cloud.a) : 0.75 - 0.25 * day;
	ALBEDO = ground * day * vec3(1.0, 0.86 + 0.14 * day, 0.74 + 0.26 * day)
		+ air * clamp((toward + 0.25) / 1.05, 0.0, 1.0) * edge * edge * edge * light * 1.6
		+ texture(glow, UV).rgb * shown;
}
