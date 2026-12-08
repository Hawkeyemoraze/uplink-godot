// ReImagined (Godot shell): window body (shell/wm/shell_window.gd). Frosted glass clipped to a
// rounded rectangle (anti-aliased edge from a signed distance), with the unified title bar tinted
// by a soft accent gradient, a hairline under the bar and a faint top highlight. Box blur, so it
// runs on the Compatibility renderer. Multiplies by COLOR.a so window fades (modulate) work.
shader_type canvas_item;

uniform sampler2D screen_tex : hint_screen_texture, filter_linear;
uniform vec2 rect_size = vec2(200.0, 120.0);
uniform float corner_radius = 12.0;
uniform float blur = 7.0;
uniform vec4 tint : source_color = vec4(0.07, 0.11, 0.18, 0.62);
uniform vec4 accent : source_color = vec4(0.3, 0.76, 0.97, 1.0);
uniform float bar_h = 38.0;
uniform float tint_start = 0.3;
uniform float tint_end = 0.07;
uniform vec4 bar_line : source_color = vec4(1.0, 1.0, 1.0, 0.12);
uniform vec4 highlight : source_color = vec4(1.0, 1.0, 1.0, 0.12);
// How opaque the body under the title bar is (1 = solid tint). Playtests (s3 F11, s4 #8) found
// text of windows behind readable through a translucent body: like macOS, only the title bar
// keeps the frosted vibrancy; the content area is solid.
uniform float body_opaque = 1.0;

float sd_round_box(vec2 p, vec2 b, float r) {
	vec2 q = abs(p) - b + vec2(r);
	return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

void fragment() {
	float fade = COLOR.a;
	vec2 px = UV * rect_size;
	float d = sd_round_box(px - rect_size * 0.5, rect_size * 0.5, corner_radius);
	float inside = clamp(0.5 - d, 0.0, 1.0);
	vec3 sum = vec3(0.0);
	float n = 0.0;
	for (int x = -3; x <= 3; x++) {
		for (int y = -3; y <= 3; y++) {
			vec2 o = vec2(float(x), float(y)) * blur / 3.0 * SCREEN_PIXEL_SIZE;
			sum += texture(screen_tex, SCREEN_UV + o).rgb;
			n += 1.0;
		}
	}
	float body = clamp(px.y - bar_h + 0.5, 0.0, 1.0) * body_opaque;
	vec3 col = mix(sum / n, tint.rgb, mix(tint.a, 1.0, body));
	if (px.y < bar_h) {
		// Diagonal accent wash: strongest top-left, fading right and slightly downwards.
		float a = mix(tint_start, tint_end, clamp(UV.x * 1.15, 0.0, 1.0));
		a *= mix(1.0, 0.75, px.y / bar_h);
		col = mix(col, accent.rgb, a);
	}
	float line = 1.0 - clamp(abs(px.y - (bar_h - 0.5)), 0.0, 1.0);
	col = mix(col, bar_line.rgb, bar_line.a * line);
	// Inner top highlight (1px), following the rounded corners.
	float rim = 1.0 - clamp(abs(d + 1.0), 0.0, 1.0);
	col = mix(col, highlight.rgb, highlight.a * rim * (1.0 - clamp(px.y / (rect_size.y * 0.5), 0.0, 1.0)));
	COLOR = vec4(col, inside * fade);
}
