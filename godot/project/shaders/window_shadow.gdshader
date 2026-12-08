// ReImagined (Godot shell): soft macOS-like shadow around a rounded window (shell/wm/shell_window.gd).
// Two layers: a large faint ambient shadow and a tight contact shadow under the edge. Each is a
// Gaussian-blurred rounded box (closed form along x with erf, a few samples along y), so there is no
// hard band where the dropped box sticks out below the window. Drawn on a rect larger than the
// window; transparent inside the window itself, so translucent glass is not darkened from behind.
shader_type canvas_item;

uniform vec2 rect_size = vec2(300.0, 200.0);
uniform vec2 box_pos = vec2(50.0, 50.0);      // window rect inside this rect
uniform vec2 box_size = vec2(200.0, 100.0);
uniform float corner_radius = 12.0;
uniform vec4 shadow_color : source_color = vec4(0.0, 0.0, 0.0, 0.4);   // ambient layer
uniform float sigma = 20.0;
uniform vec2 drop = vec2(0.0, 16.0);
uniform float contact_alpha = 0.3;             // contact layer (same colour)
uniform float contact_sigma = 2.5;
uniform vec2 contact_drop = vec2(0.0, 1.5);

float sd_round_box(vec2 p, vec2 b, float r) {
	vec2 q = abs(p) - b + vec2(r);
	return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

vec2 erf2(vec2 x) {
	vec2 s = sign(x);
	vec2 a = abs(x);
	x = 1.0 + (0.278393 + (0.230389 + 0.078108 * (a * a)) * a) * a;
	x *= x;
	return s - s / (x * x);
}

float gauss(float x, float s) {
	return exp(-(x * x) / (2.0 * s * s)) / (2.5066283 * s);
}

// Coverage of a rounded box blurred along x at height y (closed form).
float shadow_x(float x, float y, float s, float r, vec2 half_size) {
	float delta = min(half_size.y - r - abs(y), 0.0);
	float curved = half_size.x - r + sqrt(max(0.0, r * r - delta * delta));
	vec2 integral = 0.5 + 0.5 * erf2((x + vec2(-curved, curved)) * (0.70710678 / s));
	return integral.y - integral.x;
}

// Gaussian-blurred rounded box: integrate shadow_x along y with a few samples.
float rounded_shadow(vec2 p, vec2 half_size, float s, float r) {
	float lo = p.y - half_size.y;
	float hi = p.y + half_size.y;
	float start = clamp(-3.0 * s, lo, hi);
	float end = clamp(3.0 * s, lo, hi);
	float step = (end - start) / 6.0;
	float y = start + step * 0.5;
	float v = 0.0;
	for (int i = 0; i < 6; i++) {
		v += shadow_x(p.x, p.y - y, s, r, half_size) * gauss(y, s) * step;
		y += step;
	}
	return v;
}

void fragment() {
	float fade = COLOR.a;
	vec2 px = UV * rect_size;
	vec2 half_box = box_size * 0.5;
	vec2 centre = box_pos + half_box;
	float r = min(corner_radius, min(half_box.x, half_box.y));
	float ambient = rounded_shadow(px - (centre + drop), half_box, max(sigma, 0.5), r);
	float contact = rounded_shadow(px - (centre + contact_drop), half_box, max(contact_sigma, 0.5), r);
	float a = 1.0 - (1.0 - ambient * shadow_color.a) * (1.0 - contact * contact_alpha);
	float dw = sd_round_box(px - centre, half_box, r);
	float outside = clamp(dw + 0.5, 0.0, 1.0);
	COLOR = vec4(shadow_color.rgb, a * outside * fade);
}
