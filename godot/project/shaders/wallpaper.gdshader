// ReImagined (Godot shell): the desktop wallpaper, an original abstract of soft flowing colour
// ribbons over a gentle gradient (docs/reimagined/GODOT_SHELL.md, "Theme"). Computed per pixel,
// so it is sharp at any resolution. Colours come from the palette (wall_base, wall_a..wall_d);
// `dark` switches the blend so the ribbons glow over a deep base instead of tinting a light one.
// `speed` is Tokens.WALLPAPER_SPEED, 0 with reduce_motion (then the picture is static at `phase`).
shader_type canvas_item;

uniform vec4 base : source_color = vec4(0.93, 0.95, 0.98, 1.0);
uniform vec4 col_a : source_color = vec4(0.35, 0.64, 1.0, 1.0);
uniform vec4 col_b : source_color = vec4(0.66, 0.52, 1.0, 1.0);
uniform vec4 col_c : source_color = vec4(1.0, 0.56, 0.72, 1.0);
uniform vec4 col_d : source_color = vec4(1.0, 0.79, 0.47, 1.0);
uniform float dark = 0.0;
uniform float speed = 0.035;
uniform float phase = 0.0;
uniform float grain = 0.010;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

// Signed vertical distance from p to a slow sine ribbon.
float ribbon(vec2 p, float center, float amp, float freq, float ph, float t) {
	float y = center
		+ amp * sin(p.x * freq + ph + t)
		+ amp * 0.45 * sin(p.x * freq * 2.1 - ph * 1.7 + t * 1.3)
		+ amp * 0.2 * sin(p.x * freq * 3.7 + ph * 0.6 - t * 0.8);
	return p.y - y;
}

// A folded sheet: bright crest along the ribbon edge, a long soft fall-off under it.
float sheet(float d, float width) {
	float above = smoothstep(0.0, width * 0.18, -d);          // 1 on the far side of the edge
	float body = exp(-max(d, 0.0) / width) * (1.0 - above * 0.75);
	float crest = exp(-(d * d) / (width * width * 0.012));
	return clamp(body * 0.85 + crest * 0.35, 0.0, 1.0);
}

void fragment() {
	vec2 res = 1.0 / SCREEN_PIXEL_SIZE;
	float aspect = res.x / max(res.y, 1.0);
	vec2 p = vec2(UV.x * aspect, UV.y);
	float t = TIME * speed + phase;

	// Gentle domain warp so the ribbons breathe instead of sliding.
	p += 0.035 * vec2(sin(p.y * 3.1 + t * 2.0), cos(p.x * 2.3 - t * 1.6));

	// Base: a soft diagonal wash of two ribbon colours over the base colour.
	vec3 col = base.rgb;
	float wash = smoothstep(-0.2, 1.4, p.x / aspect * 0.7 + p.y * 0.6);
	col = mix(col, mix(col_a.rgb, col_c.rgb, wash), mix(0.16, 0.10, dark));

	// Four ribbons, back to front.
	float d1 = ribbon(p, 0.30, 0.10, 1.6, 0.0, t * 3.0);
	float d2 = ribbon(p, 0.48, 0.12, 1.25, 2.1, -t * 2.4);
	float d3 = ribbon(p, 0.66, 0.09, 1.9, 4.2, t * 2.0);
	float d4 = ribbon(p, 0.84, 0.08, 1.4, 1.1, -t * 2.8);
	float s1 = sheet(d1, 0.32);
	float s2 = sheet(d2, 0.28);
	float s3 = sheet(d3, 0.26);
	float s4 = sheet(d4, 0.24);

	if (dark < 0.5) {
		col = mix(col, col_a.rgb, s1 * 0.78);
		col = mix(col, col_b.rgb, s2 * 0.74);
		col = mix(col, col_c.rgb, s3 * 0.70);
		col = mix(col, col_d.rgb, s4 * 0.66);
		// Light sheen along each crest.
		float sheen = exp(-d1 * d1 * 900.0) + exp(-d2 * d2 * 900.0) + exp(-d3 * d3 * 900.0) + exp(-d4 * d4 * 900.0);
		col = mix(col, vec3(1.0), clamp(sheen, 0.0, 1.0) * 0.22);
		// Lift towards the top so the menu bar sits on a bright sky.
		col = mix(col, vec3(1.0), smoothstep(0.35, 0.0, UV.y) * 0.25);
	} else {
		col += col_a.rgb * s1 * 0.55;
		col += col_b.rgb * s2 * 0.55;
		col += col_c.rgb * s3 * 0.50;
		col += col_d.rgb * s4 * 0.45;
		float sheen = exp(-d1 * d1 * 900.0) + exp(-d2 * d2 * 900.0) + exp(-d3 * d3 * 900.0) + exp(-d4 * d4 * 900.0);
		col += vec3(1.0) * clamp(sheen, 0.0, 1.0) * 0.10;
		col = mix(col, base.rgb, smoothstep(0.4, 0.0, UV.y) * 0.45);
	}

	// Vignette and dither.
	vec2 v = UV - 0.5;
	col *= 1.0 - dot(v, v) * mix(0.18, 0.55, dark);
	col += (hash(FRAGCOORD.xy) - 0.5) * grain;
	COLOR = vec4(clamp(col, 0.0, 1.0), 1.0);
}
