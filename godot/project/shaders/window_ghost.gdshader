// ReImagined (Godot shell): a snapshot of a window clipped to its rounded corners, used by the
// minimise, close and merge animations (shell/wm/window_manager.gd). Fades with COLOR.a (modulate).
// `genie` > 0 bends it like the macOS genie effect: rows further down get narrower and lean towards
// `target_x` (the dock icon, in this rect's UV), so the window pours into the icon.
shader_type canvas_item;

uniform vec2 rect_size = vec2(200.0, 120.0);
uniform float corner_radius = 12.0;
uniform float genie = 0.0;
uniform float target_x = 0.5;

float sd_round_box(vec2 p, vec2 b, float r) {
	vec2 q = abs(p) - b + vec2(r);
	return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

void fragment() {
	vec2 uv = UV;
	float k = clamp(genie, 0.0, 1.0) * smoothstep(0.0, 1.0, uv.y);
	float w = max(1.0 - 0.85 * k, 0.05);
	float c = mix(0.5, clamp(target_x, 0.0, 1.0), k);
	uv.x = (uv.x - c) / w + 0.5;
	float inside_x = step(0.0, uv.x) * step(uv.x, 1.0);
	vec4 col = texture(TEXTURE, clamp(uv, vec2(0.0), vec2(1.0)));
	vec2 px = uv * rect_size;
	float d = sd_round_box(px - rect_size * 0.5, rect_size * 0.5, corner_radius);
	COLOR = vec4(col.rgb, col.a * clamp(0.5 - d, 0.0, 1.0) * inside_x * COLOR.a);
}
