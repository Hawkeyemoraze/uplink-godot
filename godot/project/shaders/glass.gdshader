// ReImagined (Godot shell): frosted glass for windows, the dock and the menu bar
// (docs/reimagined/GODOT_SHELL.md, "Theme"). Blurs what is behind the rect with a golden-angle
// spiral of taps (soft, round blur from 25 samples), boosts saturation like a vibrancy material,
// then lays the tint over it. Optional rounded corners (rect_size + corner_radius) and a thin
// light rim along the top edge. Runs on the Compatibility renderer (no screen mipmaps needed).
//   tint       palette "glass_tint" / "menu_bar" / "dock" (Tokens.c(...)); alpha = how opaque
//   radius     blur radius in px (Tokens.GLASS_BLUR)
//   saturation 1 = unchanged; >1 makes the colours behind more vivid (light 1.6, dark 1.4)
//   rect_size  the rect's size in px; with corner_radius > 0 the corners are cut round
shader_type canvas_item;

uniform sampler2D screen_tex : hint_screen_texture, filter_linear;
uniform float radius = 14.0;
uniform vec4 tint : source_color = vec4(0.98, 0.98, 0.99, 0.70);
uniform float saturation = 1.6;
uniform float brightness = 0.0;          // added after the blur (+ lightens, - darkens)
uniform vec2 rect_size = vec2(0.0);
uniform float corner_radius = 0.0;
uniform vec4 rim : source_color = vec4(1.0, 1.0, 1.0, 0.0); // top-edge highlight; alpha 0 = off
uniform float grain = 0.012;             // tiny noise against banding in large flat areas

const int TAPS = 25;
const float GOLDEN = 2.39996323;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

float rounded_mask(vec2 uv) {
	if (corner_radius <= 0.0 || rect_size.x <= 0.0) {
		return 1.0;
	}
	vec2 p = (uv - 0.5) * rect_size;
	vec2 q = abs(p) - (rect_size * 0.5 - vec2(corner_radius));
	float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - corner_radius;
	return clamp(0.5 - d, 0.0, 1.0);
}

void fragment() {
	vec3 sum = texture(screen_tex, SCREEN_UV).rgb;
	float wsum = 1.0;
	for (int i = 1; i < TAPS; i++) {
		float fi = float(i);
		float r = sqrt(fi / float(TAPS)) * radius;
		float a = fi * GOLDEN;
		vec2 o = vec2(cos(a), sin(a)) * r * SCREEN_PIXEL_SIZE;
		float w = 1.0 - 0.5 * fi / float(TAPS);
		sum += texture(screen_tex, SCREEN_UV + o).rgb * w;
		wsum += w;
	}
	vec3 col = sum / wsum;
	float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));
	col = mix(vec3(luma), col, saturation) + brightness;
	col = mix(col, tint.rgb, tint.a);
	if (rim.a > 0.0 && rect_size.y > 0.0) {
		float px = UV.y * rect_size.y;
		col = mix(col, rim.rgb, rim.a * clamp(1.5 - px, 0.0, 1.0));
	}
	col += (hash(FRAGCOORD.xy) - 0.5) * grain;
	COLOR = vec4(clamp(col, 0.0, 1.0), rounded_mask(UV));
}
