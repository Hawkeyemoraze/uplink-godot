// ReImagined (Godot shell): soft drop shadow around a rounded window (shell/wm/shell_window.gd).
// Drawn on a rect larger than the window; transparent inside the window itself, so translucent
// glass is not darkened from behind. Gaussian-like falloff from a rounded-box distance.
shader_type canvas_item;

uniform vec2 rect_size = vec2(300.0, 200.0);
uniform vec2 box_pos = vec2(50.0, 50.0);      // window rect inside this rect
uniform vec2 box_size = vec2(200.0, 100.0);
uniform vec2 drop = vec2(0.0, 12.0);           // shadow offset from the window
uniform float corner_radius = 12.0;
uniform float blur = 34.0;
uniform vec4 shadow_color : source_color = vec4(0.0, 0.0, 0.0, 0.55);

float sd_round_box(vec2 p, vec2 b, float r) {
	vec2 q = abs(p) - b + vec2(r);
	return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

void fragment() {
	float fade = COLOR.a;
	vec2 px = UV * rect_size;
	vec2 half_box = box_size * 0.5;
	float ds = sd_round_box(px - (box_pos + drop + half_box), half_box, corner_radius);
	float sigma = max(blur * 0.45, 1.0);
	float a = exp(-max(ds + sigma * 0.35, 0.0) * max(ds + sigma * 0.35, 0.0) / (2.0 * sigma * sigma));
	float dw = sd_round_box(px - (box_pos + half_box), half_box, corner_radius);
	float outside = clamp(dw + 0.5, 0.0, 1.0);
	COLOR = vec4(shadow_color.rgb, shadow_color.a * a * outside * fade);
}
