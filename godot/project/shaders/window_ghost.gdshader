// ReImagined (Godot shell): a snapshot of a window clipped to its rounded corners, used by the
// minimise and close animations (shell/wm/window_manager.gd). Fades with COLOR.a (modulate).
shader_type canvas_item;

uniform vec2 rect_size = vec2(200.0, 120.0);
uniform float corner_radius = 12.0;

float sd_round_box(vec2 p, vec2 b, float r) {
	vec2 q = abs(p) - b + vec2(r);
	return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

void fragment() {
	vec4 c = texture(TEXTURE, UV);
	vec2 px = UV * rect_size;
	float d = sd_round_box(px - rect_size * 0.5, rect_size * 0.5, corner_radius);
	COLOR = vec4(c.rgb, c.a * clamp(0.5 - d, 0.0, 1.0) * COLOR.a);
}
