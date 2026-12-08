extends Control
## ReImagined (Godot front end): drawn pieces for the high-security gate panels (gate_base.gd):
## a rounded glyph tile (shield, key, cypher grid, voice wave, puzzle, check), the cypher's character
## grid and the voice print's analysis graph. One Control, `mode` picks what it draws. Colours come
## from Tokens.c(key) only; animation stops with Tokens.reduce_motion.

const Tokens := preload("res://shell/theme/tokens.gd")

var mode := "glyph"          # glyph | cypher | wave
var glyph := "shield"        # glyph: shield, key, cypher, voice, puzzle, check, lock
var tint := "focus"          # glyph: the Tokens key the tile is drawn in
# cypher
var rows: PackedStringArray = []
var locks: PackedStringArray = []
var _scramble: PackedStringArray = []   # what the unlocked characters show this frame (they cycle, as the screen's do)
var _flash := {}                         # "x,y" -> seconds since it locked (a short glow)
# wave
var samples: PackedFloat32Array = []     # target bar heights 0..1
var _shown: PackedFloat32Array = []      # drawn heights, easing toward samples
var wave_state := "none"                 # none listening analysing passed failed
var _t := 0.0
var _cycle := 0.0

const CYPHER_CHARS := "0123456789ABCDEF"


static func make_glyph(kind: String, colour_key: String, side: float) -> Control:
	var g: Control = (load("res://apps/browser/panels/gate_art.gd") as GDScript).new()
	g.mode = "glyph"
	g.glyph = kind
	g.tint = colour_key
	g.custom_minimum_size = Vector2(side, side)
	g.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return g


func set_cypher(new_rows: Array, new_locks: Array) -> void:
	var was := locks
	rows = PackedStringArray(new_rows.map(func(x: Variant) -> String: return str(x)))
	locks = PackedStringArray(new_locks.map(func(x: Variant) -> String: return str(x)))
	for y in locks.size():
		for x in locks[y].length():
			if locks[y][x] == "#" and (y >= was.size() or x >= was[y].length() or was[y][x] != "#") and not was.is_empty():
				_flash["%d,%d" % [x, y]] = 0.0
	_rescramble()
	queue_redraw()


func set_wave(values: Array, state: String) -> void:
	var top := 40.0
	for v: Variant in values:
		top = maxf(top, float(v))
	samples.resize(values.size())
	for i in values.size():
		samples[i] = clampf(float(values[i]) / top, 0.0, 1.0)
	if _shown.size() != samples.size():
		_shown = samples.duplicate()
	wave_state = state
	queue_redraw()


func _process(delta: float) -> void:
	if not is_visible_in_tree() or mode == "glyph" or Tokens.reduce_motion:
		return
	_t += delta
	if mode == "cypher":
		_cycle += delta
		if _cycle > 0.08:
			_cycle = 0.0
			_rescramble()
		for k: String in _flash.keys():
			_flash[k] += delta
			if _flash[k] > 0.9:
				_flash.erase(k)
		queue_redraw()
	elif mode == "wave":
		for i in _shown.size():
			_shown[i] = lerpf(_shown[i], samples[i], minf(1.0, delta * 8.0))
		queue_redraw()


func _rescramble() -> void:
	_scramble.resize(rows.size())
	for y in rows.size():
		var s := ""
		for x in rows[y].length():
			s += CYPHER_CHARS[randi() % CYPHER_CHARS.length()]
		_scramble[y] = s


func _draw() -> void:
	match mode:
		"glyph":
			_draw_glyph()
		"cypher":
			_draw_cypher()
		"wave":
			_draw_wave()


# ---- glyph tiles ----

func _draw_glyph() -> void:
	var s := minf(size.x, size.y)
	var r := Rect2(Vector2.ZERO, Vector2(s, s))
	var col := Tokens.accent(tint.substr(4)) if tint.begins_with("app:") else Tokens.c(tint)
	var box := StyleBoxFlat.new()
	box.bg_color = col
	box.set_corner_radius_all(int(s * 0.26))
	box.anti_aliasing = true
	draw_style_box(box, r)
	# soft top sheen, as macOS app tiles have
	var sheen := StyleBoxFlat.new()
	sheen.bg_color = Color(1, 1, 1, 0.16)
	sheen.set_corner_radius_all(int(s * 0.26))
	sheen.corner_radius_bottom_left = 0
	sheen.corner_radius_bottom_right = 0
	sheen.anti_aliasing = true
	draw_style_box(sheen, Rect2(r.position, Vector2(s, s * 0.48)))
	var ink := Tokens.c("text_inverse")
	var w := maxf(1.5, s / 16.0)
	var c := r.get_center()
	match glyph:
		"shield":
			var pts := PackedVector2Array([c + Vector2(0, -s * 0.30), c + Vector2(s * 0.24, -s * 0.20), c + Vector2(s * 0.22, s * 0.04),
					c + Vector2(0, s * 0.30), c + Vector2(-s * 0.22, s * 0.04), c + Vector2(-s * 0.24, -s * 0.20), c + Vector2(0, -s * 0.30)])
			draw_polyline(pts, ink, w, true)
			draw_polyline(PackedVector2Array([c + Vector2(-s * 0.09, 0), c + Vector2(-s * 0.02, s * 0.08), c + Vector2(s * 0.11, -s * 0.08)]), ink, w, true)
		"key", "userid", "password":
			draw_arc(c + Vector2(-s * 0.12, 0), s * 0.12, 0, TAU, 24, ink, w, true)
			draw_line(c + Vector2(0, 0), c + Vector2(s * 0.28, 0), ink, w, true)
			draw_line(c + Vector2(s * 0.20, 0), c + Vector2(s * 0.20, s * 0.10), ink, w, true)
			draw_line(c + Vector2(s * 0.28, 0), c + Vector2(s * 0.28, s * 0.12), ink, w, true)
		"cypher":
			var g := s * 0.13
			for y in 3:
				for x in 3:
					var p := c + Vector2((x - 1) * g * 1.5, (y - 1) * g * 1.5)
					if (x + y) % 2 == 0:
						draw_rect(Rect2(p - Vector2(g, g) * 0.5, Vector2(g, g)), ink, true)
					else:
						draw_rect(Rect2(p - Vector2(g, g) * 0.5, Vector2(g, g)), ink, false, w * 0.6)
		"voice":
			var hs := [0.10, 0.22, 0.32, 0.18, 0.27, 0.12]
			for i in hs.size():
				var x := c.x + (i - 2.5) * s * 0.1
				draw_line(Vector2(x, c.y - s * hs[i]), Vector2(x, c.y + s * hs[i]), ink, w * 1.2, true)
		"puzzle":
			var g2 := s * 0.17
			for y in 2:
				for x in 2:
					var rr := Rect2(c + Vector2((x - 1) * g2 * 1.2 + g2 * 0.1, (y - 1) * g2 * 1.2 + g2 * 0.1), Vector2(g2, g2))
					draw_rect(rr, ink, (x + y) % 2 == 0, -1.0 if (x + y) % 2 == 0 else w * 0.7)
		"check":
			draw_polyline(PackedVector2Array([c + Vector2(-s * 0.2, 0), c + Vector2(-s * 0.05, s * 0.15), c + Vector2(s * 0.22, -s * 0.15)]), ink, w * 1.3, true)
		_:   # lock
			draw_arc(c + Vector2(0, -s * 0.06), s * 0.13, PI, TAU, 16, ink, w, true)
			draw_rect(Rect2(c + Vector2(-s * 0.19, -s * 0.06), Vector2(s * 0.38, s * 0.28)), ink, true)


# ---- the cypher grid ----

func _draw_cypher() -> void:
	var box := StyleBoxFlat.new()
	box.bg_color = Tokens.c("field")
	box.border_color = Tokens.c("border")
	box.set_border_width_all(1)
	box.set_corner_radius_all(Tokens.RADIUS_M)
	box.anti_aliasing = true
	draw_style_box(box, Rect2(Vector2.ZERO, size))
	if rows.is_empty():
		return
	var font := get_theme_font("font", "Label")
	var h := rows.size()
	var w := rows[0].length()
	var pad := Vector2(Tokens.SPACE_M, Tokens.SPACE_M)
	var cell := Vector2((size.x - pad.x * 2) / maxf(1, w), (size.y - pad.y * 2) / maxf(1, h))
	var fs := int(clampf(minf(cell.x * 1.05, cell.y * 0.78), 8, 22))
	var on := Tokens.c("focus")
	var off := Tokens.c("text_dim")
	var glow := Tokens.c("focus_glow")
	for y in h:
		var row := rows[y]
		var lk := locks[y] if y < locks.size() else ""
		var sc := _scramble[y] if y < _scramble.size() else row
		for x in row.length():
			var locked := x < lk.length() and lk[x] == "#"
			var p := pad + Vector2(x * cell.x, y * cell.y)
			var key := "%d,%d" % [x, y]
			if locked:
				var a := 0.0
				if _flash.has(key):
					a = 1.0 - _flash[key] / 0.9
				var pill := StyleBoxFlat.new()
				pill.bg_color = Color(glow, glow.a * (0.55 + a))
				pill.set_corner_radius_all(3)
				draw_style_box(pill, Rect2(p + Vector2(0.5, 0.5), cell - Vector2(1, 1)))
			var ch := row[x] if locked or Tokens.reduce_motion else sc[x]
			var tw := font.get_string_size(ch, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
			var base := p + Vector2((cell.x - tw) * 0.5, cell.y * 0.5 + fs * 0.36)
			draw_string(font, base, ch, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, on if locked else Color(off, off.a * 0.75))


# ---- the voice print graph ----

func _draw_wave() -> void:
	var box := StyleBoxFlat.new()
	box.bg_color = Tokens.c("field")
	box.border_color = Tokens.c("border")
	box.set_border_width_all(1)
	box.set_corner_radius_all(Tokens.RADIUS_M)
	box.anti_aliasing = true
	draw_style_box(box, Rect2(Vector2.ZERO, size))
	var mid := size.y * 0.5
	draw_line(Vector2(Tokens.SPACE_M, mid), Vector2(size.x - Tokens.SPACE_M, mid), Tokens.c("border"), 1.0)
	var n := _shown.size()
	if n == 0:
		n = 25
	var key: String = {"listening": "info", "analysing": "warning", "passed": "success", "failed": "danger"}.get(wave_state, "text_dim")
	var col := Tokens.c(key)
	var inner := size.x - Tokens.SPACE_M * 2
	var step := inner / n
	var bw := maxf(2.0, step * 0.56)
	for i in n:
		var v := _shown[i] if i < _shown.size() else 0.04
		if wave_state == "listening" and not Tokens.reduce_motion:
			v = maxf(v, 0.08 + 0.06 * sin(_t * 6.0 + i * 0.7))
		var hh := maxf(bw, v * (size.y * 0.5 - Tokens.SPACE_M) * 2.0)
		var x := Tokens.SPACE_M + step * (i + 0.5) - bw * 0.5
		var bar := StyleBoxFlat.new()
		bar.bg_color = col
		bar.set_corner_radius_all(int(bw * 0.5))
		bar.anti_aliasing = true
		draw_style_box(bar, Rect2(Vector2(x, mid - hh * 0.5), Vector2(bw, hh)))
