// A picture of an effect: part of a texture on a square, coloured, that either covers what is behind it or adds to it.
// COLOR.a from 2 up means it adds. A rectangle of no size is a plain colour.
uniform sampler2D sheet : source_color, filter_linear, repeat_disable;
uniform float bright = 1.0;

varying vec4 part;
varying vec4 tint;

void vertex() {
	part = INSTANCE_CUSTOM;
	tint = COLOR;
	tint.rgb = pow(max(tint.rgb, vec3(0.0)), vec3(2.2));
}

void fragment() {
	bool adds = tint.a > 1.5;
	float alpha = adds ? tint.a - 2.0 : tint.a;
	vec4 c = vec4(1.0);
	if (part.z > 0.0) {
		c = texture(sheet, part.xy + UV * part.zw);
	}
	float cover = c.a * alpha;
	ALBEDO = c.rgb * tint.rgb * cover * bright;
	ALPHA = adds ? 0.0 : cover;
}
