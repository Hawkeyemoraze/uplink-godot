extends Control
## ReImagined (Godot shell): one glass window (docs/reimagined/GODOT_SHELL.md, Window manager).
## Mouse handlers and the bot share drag_by / resize_by, so a real drag and `ui wm drag` match.
## Without a window manager connected, the window moves and resizes itself (unclamped).

signal focus_requested
signal close_requested
signal minimize_requested
signal move_requested(pos: Vector2)
signal resize_requested(new_size: Vector2)

const Tokens := preload("res://shell/theme/tokens.gd")
const GLASS_SHADER := preload("res://shaders/glass.gdshader")

var win_id: String = ""
var accent: Color = Tokens.ACCENT_DEFAULT
var min_size: Vector2 = Tokens.WINDOW_MIN
var resizable: bool = true
var closable: bool = true
var is_focused: bool = false

var _frame_style: StyleBoxFlat
var _title_label: Label
var _title_bar: HBoxContainer
var _content: MarginContainer
var _grip: Control
var _btn_close: Button
var _dragging: bool = false
var _resizing: bool = false


func _init() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	_build()


func _build() -> void:
	var glass := ColorRect.new()
	glass.name = "glass"
	var mat := ShaderMaterial.new()
	mat.shader = GLASS_SHADER
	mat.set_shader_parameter("tint", Tokens.GLASS_TINT)
	glass.material = mat
	glass.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	glass.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(glass)

	var frame := Panel.new()
	frame.name = "frame"
	_frame_style = StyleBoxFlat.new()
	_frame_style.bg_color = Color(Tokens.SURFACE, 0.0)
	_frame_style.set_corner_radius_all(Tokens.RADIUS_M)
	_frame_style.shadow_size = Tokens.SHADOW
	frame.add_theme_stylebox_override("panel", _frame_style)
	frame.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(frame)

	_title_bar = HBoxContainer.new()
	_title_bar.name = "title_bar"
	_title_bar.mouse_filter = Control.MOUSE_FILTER_STOP
	_title_bar.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	_title_bar.offset_left = Tokens.SPACE_M
	_title_bar.offset_right = -Tokens.SPACE_S
	_title_bar.offset_top = 0
	_title_bar.offset_bottom = Tokens.TITLE_BAR_H
	_title_bar.add_theme_constant_override("separation", Tokens.SPACE_XS)
	_title_bar.mouse_default_cursor_shape = Control.CURSOR_MOVE
	_title_bar.gui_input.connect(_on_title_input)
	add_child(_title_bar)

	_title_label = Label.new()
	_title_label.name = "title"
	_title_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_title_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_title_label.clip_text = true
	_title_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_title_label.add_theme_font_size_override("font_size", Tokens.FONT_S)
	_title_bar.add_child(_title_label)

	var btn_min := _title_button("btn_min", "_", "Minimise")
	btn_min.pressed.connect(func() -> void: minimize_requested.emit())
	_btn_close = _title_button("btn_close", "x", "Close")
	_btn_close.pressed.connect(func() -> void: close_requested.emit())

	_content = MarginContainer.new()
	_content.name = "content"
	_content.clip_contents = true
	_content.mouse_filter = Control.MOUSE_FILTER_PASS
	_content.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_content.offset_top = Tokens.TITLE_BAR_H
	for side in ["margin_left", "margin_right", "margin_bottom"]:
		_content.add_theme_constant_override(side, Tokens.SPACE_S)
	_content.add_theme_constant_override("margin_top", 0)
	add_child(_content)

	_grip = Control.new()
	_grip.name = "grip"
	_grip.mouse_filter = Control.MOUSE_FILTER_STOP
	_grip.mouse_default_cursor_shape = Control.CURSOR_FDIAGSIZE
	var g := float(Tokens.RESIZE_GRIP * 2)
	_grip.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	_grip.offset_left = -g
	_grip.offset_top = -g
	_grip.offset_right = 0
	_grip.offset_bottom = 0
	_grip.gui_input.connect(_on_grip_input)
	_grip.draw.connect(_draw_grip)
	add_child(_grip)

	gui_input.connect(_on_window_input)
	_apply_style()


func _title_button(node_name: String, text: String, tip: String) -> Button:
	var b := Button.new()
	b.name = node_name
	b.text = text
	b.tooltip_text = tip
	b.flat = true
	# Keyboard-reachable (Tab / Shift+Tab, theme focus ring). A mouse click takes focus too; the
	# window manager hands it back to the next window's content when this window goes away.
	b.focus_mode = Control.FOCUS_ALL
	b.custom_minimum_size = Vector2(Tokens.TITLE_BAR_H, Tokens.TITLE_BAR_H - Tokens.SPACE_XS)
	b.add_theme_font_size_override("font_size", Tokens.FONT_S)
	_title_bar.add_child(b)
	return b


func _draw_grip() -> void:
	var s := _grip.size
	var c := Color(accent, 0.6)
	for i in range(1, 3):
		var d := float(Tokens.RESIZE_GRIP * i) - Tokens.BORDER_W
		_grip.draw_line(Vector2(s.x - d, s.y - Tokens.BORDER_W), Vector2(s.x - Tokens.BORDER_W, s.y - d), c, Tokens.BORDER_W)


# ---- public ----------------------------------------------------------------------------

## The container apps put their UI into.
func content() -> Container:
	return _content


func set_title(text: String) -> void:
	_title_label.text = text


func get_title() -> String:
	return _title_label.text


func set_accent(c: Color) -> void:
	accent = c
	_apply_style()


func set_focused(on: bool) -> void:
	is_focused = on
	_apply_style()


func set_resizable(on: bool) -> void:
	resizable = on
	_grip.visible = on


func set_closable(on: bool) -> void:
	closable = on
	_btn_close.visible = on


## Move by delta (title-bar drag). Goes through the manager when one is connected.
func drag_by(delta: Vector2) -> void:
	if move_requested.get_connections().is_empty():
		position += delta
	else:
		move_requested.emit(position + delta)


## Grow by delta (grip drag). Goes through the manager when one is connected.
func resize_by(delta: Vector2) -> void:
	if not resizable:
		return
	if resize_requested.get_connections().is_empty():
		size = (size + delta).max(min_size)
	else:
		resize_requested.emit(size + delta)


# ---- input -----------------------------------------------------------------------------

func _on_window_input(event: InputEvent) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.pressed and mb.button_index == MOUSE_BUTTON_LEFT:
		focus_requested.emit()


func _on_title_input(event: InputEvent) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.button_index == MOUSE_BUTTON_LEFT:
		_dragging = mb.pressed
		if mb.pressed:
			focus_requested.emit()
		_title_bar.accept_event()
		return
	var mm := event as InputEventMouseMotion
	if mm != null and _dragging:
		if (mm.button_mask & MOUSE_BUTTON_MASK_LEFT) == 0:
			_dragging = false
			return
		drag_by(mm.relative)
		_title_bar.accept_event()


func _on_grip_input(event: InputEvent) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.button_index == MOUSE_BUTTON_LEFT:
		_resizing = mb.pressed and resizable
		if mb.pressed:
			focus_requested.emit()
		_grip.accept_event()
		return
	var mm := event as InputEventMouseMotion
	if mm != null and _resizing:
		if (mm.button_mask & MOUSE_BUTTON_MASK_LEFT) == 0:
			_resizing = false
			return
		resize_by(mm.relative)
		_grip.accept_event()


func _apply_style() -> void:
	if _frame_style == null:
		return
	if is_focused:
		_frame_style.border_color = Tokens.FOCUS
		_frame_style.set_border_width_all(Tokens.BORDER_W * 2)
		_frame_style.shadow_color = Color(Tokens.FOCUS, 0.35)
	else:
		_frame_style.border_color = Color(accent, 0.6)
		_frame_style.set_border_width_all(Tokens.BORDER_W)
		_frame_style.shadow_color = Color(accent, 0.2)
	if _title_label != null:
		_title_label.add_theme_color_override("font_color", accent if is_focused else Tokens.TEXT_DIM)
	if _grip != null:
		_grip.queue_redraw()
