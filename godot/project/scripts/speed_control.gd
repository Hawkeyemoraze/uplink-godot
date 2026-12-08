extends Control
## ReImagined (Godot front end): the menu bar's game speed control, a small macOS-style segmented
## control: pause, normal, fast, mega fast (game.speed 0..3). Icons are drawn, so they stay crisp
## at any scale. Mega fast is disabled while connected (set_state). game_bar.gd owns it.

signal speed_chosen(speed: int)

const Tokens := preload("res://shell/theme/tokens.gd")
const SEG_W := 28.0
const TIPS: PackedStringArray = ["Pause the game", "Normal speed", "Fast: hours pass in seconds",
	"Mega fast: only while not connected (a trace would finish at once)"]

var speed := 1
var connected := false
var _hover := -1


func _init() -> void:
	custom_minimum_size = Vector2(SEG_W * 4 + 16, 0)
	mouse_filter = Control.MOUSE_FILTER_STOP
	focus_mode = Control.FOCUS_NONE
	tooltip_text = "Game speed"
	mouse_exited.connect(func() -> void:
		_hover = -1
		queue_redraw())


func set_state(s: int, is_connected: bool) -> void:
	if s == speed and is_connected == connected:
		return
	speed = s
	connected = is_connected
	queue_redraw()


func enabled(s: int) -> bool:
	return s >= 0 and s <= 3 and not (s == 3 and connected)


## Presses a segment like a click does; the reply says what happened.
func press(s: int) -> String:
	if not enabled(s):
		return "error: speed %d is disabled" % s
	speed_chosen.emit(s)
	return "speed=%d" % speed


func _get_tooltip(at: Vector2) -> String:
	var i := _segment_at(at)
	return TIPS[i] if i >= 0 else tooltip_text


func _segment_at(p: Vector2) -> int:
	var x0 := (size.x - SEG_W * 4) / 2.0
	var i := int(floor((p.x - x0) / SEG_W))
	return i if i >= 0 and i < 4 else -1


func _gui_input(event: InputEvent) -> void:
	var mm := event as InputEventMouseMotion
	if mm != null:
		var h := _segment_at(mm.position)
		if h != _hover:
			_hover = h
			queue_redraw()
	var mb := event as InputEventMouseButton
	if mb != null and mb.pressed and mb.button_index == MOUSE_BUTTON_LEFT:
		var i := _segment_at(mb.position)
		if i >= 0 and enabled(i):
			speed_chosen.emit(i)
		accept_event()


func _draw() -> void:
	var h := minf(size.y - 8.0, 20.0)
	var x0 := (size.x - SEG_W * 4) / 2.0
	var y0 := (size.y - h) / 2.0
	var track := Rect2(x0, y0, SEG_W * 4, h)
	draw_style_box(_box(Tokens.widget("segment_track"), 6), track)
	for i in 4:
		var r := Rect2(x0 + SEG_W * i + 1.5, y0 + 1.5, SEG_W - 3.0, h - 3.0)
		if i == speed:
			draw_style_box(_box(Tokens.widget("segment_selected"), 5, true), r)
		elif i == _hover and enabled(i):
			draw_style_box(_box(Tokens.widget("segment_hover"), 5), r)
		var col := Tokens.c("text") if enabled(i) else Tokens.c("text_disabled")
		if i == speed and i == 0:
			col = Tokens.c("warning")
		_icon(i, r.get_center(), col)


func _box(col: Color, radius: int, shadow := false) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = col
	sb.set_corner_radius_all(radius)
	sb.corner_detail = 6
	sb.anti_aliasing = true
	if shadow:
		sb.shadow_color = Tokens.widget("button_shadow")
		sb.shadow_size = 2
		sb.shadow_offset = Vector2(0, 1)
	return sb


## 0: two bars; 1..3: one, two, three play triangles.
func _icon(i: int, c: Vector2, col: Color) -> void:
	var s := 4.5
	if i == 0:
		draw_rect(Rect2(c.x - 3.5, c.y - s, 2.5, s * 2), col)
		draw_rect(Rect2(c.x + 1.0, c.y - s, 2.5, s * 2), col)
		return
	var w := 6.0 if i == 1 else 4.0
	var gap := 0.8
	var total := w * i + gap * (i - 1)
	var x := c.x - total / 2.0
	for k in i:
		draw_colored_polygon(PackedVector2Array([Vector2(x, c.y - s), Vector2(x + w, c.y), Vector2(x, c.y + s)]), col)
		x += w + gap
