// Frosted glass: blurs what is behind the panel and tints it (Glasswire look).
// A fixed box blur instead of screen-texture mipmaps, so it also runs on the
// Compatibility renderer.
shader_type canvas_item;

uniform sampler2D screen_tex : hint_screen_texture, filter_linear;
uniform float radius = 6.0;
uniform vec4 tint : source_color = vec4(0.07, 0.11, 0.18, 0.62);

void fragment() {
	vec3 sum = vec3(0.0);
	float n = 0.0;
	for (int x = -3; x <= 3; x++) {
		for (int y = -3; y <= 3; y++) {
			vec2 o = vec2(float(x), float(y)) * radius / 3.0 * SCREEN_PIXEL_SIZE;
			sum += texture(screen_tex, SCREEN_UV + o).rgb;
			n += 1.0;
		}
	}
	COLOR = vec4(mix(sum / n, tint.rgb, tint.a), 1.0);
}
