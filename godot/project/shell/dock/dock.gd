extends PanelContainer
## ReImagined (Godot shell): the dock, bottom-centre: one button per app, running and focused
## markers under the buttons, count badges. docs/reimagined/GODOT_SHELL.md. Bot prefix: `ui dock`.
## Node names: slot_<id> (VBoxContainer) > dock_<id> (Button, with badge_<id> Label) + run_<id> (ColorRect).

signal app_pressed(id: String)

const Tokens := preload("res://shell/theme/tokens.gd")

const RUN_H := Tokens.BORDER_W * 2        # running marker height
const FOCUS_H := Tokens.SPACE_XS          # focused marker height
const BADGE_MAX := 99

var _box: HBoxContainer
var _ids := PackedStringArray()
var _titles := {}
var _running := {}
var _badges := {}
var _focused := ""


func _init() -> void:
	name = "dock"
	var sb := StyleBoxFlat.new()
	sb.bg_color = Tokens.SURFACE
	sb.border_color = Tokens.BORDER
	sb.set_border_width_all(Tokens.BORDER_W)
	sb.set_corner_radius_all(Tokens.RADIUS_L)
	sb.content_margin_left = Tokens.SPACE_M
	sb.content_margin_right = Tokens.SPACE_M
	sb.content_margin_top = Tokens.SPACE_S
	sb.content_margin_bottom = Tokens.SPACE_XS
	add_theme_stylebox_override("panel", sb)
	_box = HBoxContainer.new()
	_box.name = "dock_box"
	_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	add_child(_box)
	set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, Tokens.SPACE_L)
	grow_horizontal = Control.GROW_DIRECTION_BOTH
	grow_vertical = Control.GROW_DIRECTION_BEGIN


## Builds one button per app with dock == true, in the given order. Replaces any earlier buttons.
func setup(apps: Array[Dictionary]) -> void:
	for c in _box.get_children():
		_box.remove_child(c)
		c.free()
	_ids = PackedStringArray()
	_titles.clear()
	_running.clear()
	_badges.clear()
	_focused = ""
	for app in apps:
		if not bool(app.get("dock", true)):
			continue
		var id := String(app.get("id", ""))
		if id.is_empty() or _titles.has(id):
			continue
		_ids.append(id)
		_titles[id] = String(app.get("title", id))
		_running[id] = false
		_badges[id] = 0
		_box.add_child(_make_slot(id, _titles[id]))
	reset_size()


func _make_slot(id: String, title: String) -> Control:
	var accent := Tokens.accent(id)
	var slot := VBoxContainer.new()
	slot.name = "slot_" + id
	slot.add_theme_constant_override("separation", Tokens.SPACE_XS)
	var b := Button.new()
	b.name = "dock_" + id
	b.text = title
	b.tooltip_text = title
	b.custom_minimum_size = Tokens.DOCK_BUTTON
	b.focus_mode = Control.FOCUS_NONE
	b.add_theme_color_override("font_color", accent)
	b.add_theme_color_override("font_hover_color", accent.lightened(0.3))
	b.add_theme_color_override("font_pressed_color", accent.lightened(0.3))
	b.add_theme_font_size_override("font_size", Tokens.FONT_S)
	b.pressed.connect(_on_pressed.bind(id))
	var badge := Label.new()
	badge.name = "badge_" + id
	badge.visible = false
	badge.mouse_filter = Control.MOUSE_FILTER_IGNORE
	badge.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	badge.add_theme_font_size_override("font_size", Tokens.FONT_S)
	badge.add_theme_color_override("font_color", Tokens.TEXT)
	var bsb := StyleBoxFlat.new()
	bsb.bg_color = Tokens.DANGER
	bsb.set_corner_radius_all(Tokens.RADIUS_S)
	bsb.content_margin_left = Tokens.SPACE_XS
	bsb.content_margin_right = Tokens.SPACE_XS
	badge.add_theme_stylebox_override("normal", bsb)
	badge.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE)
	badge.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	b.add_child(badge)
	slot.add_child(b)
	var run := ColorRect.new()
	run.name = "run_" + id
	run.mouse_filter = Control.MOUSE_FILTER_IGNORE
	run.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	slot.add_child(run)
	_style_marker(id, run)
	return slot


func _style_marker(id: String, run: ColorRect) -> void:
	var accent := Tokens.accent(id)
	var focused := id == _focused
	run.custom_minimum_size = Vector2(Tokens.DOCK_BUTTON.x / (2.0 if focused else 4.0), FOCUS_H if focused else RUN_H)
	run.color = accent.lightened(0.35) if focused else accent
	# Keep the slot height fixed: the marker is transparent when the app is not running.
	run.self_modulate.a = 1.0 if (_running[id] or focused) else 0.0


func _on_pressed(id: String) -> void:
	app_pressed.emit(id)


func has_app(id: String) -> bool:
	return _titles.has(id)


func get_button(id: String) -> Button:
	return _box.get_node_or_null(NodePath("slot_%s/dock_%s" % [id, id])) as Button


func _marker(id: String) -> ColorRect:
	return _box.get_node_or_null(NodePath("slot_%s/run_%s" % [id, id])) as ColorRect


func _badge(id: String) -> Label:
	return _box.get_node_or_null(NodePath("slot_%s/dock_%s/badge_%s" % [id, id, id])) as Label


func set_running(id: String, running: bool) -> void:
	if not has_app(id):
		return
	_running[id] = running
	_style_marker(id, _marker(id))


## Marks one app focused (brighter, thicker marker); "" clears. Unknown ids clear too.
func set_focused(id: String) -> void:
	var old := _focused
	_focused = id if has_app(id) else ""
	if has_app(old):
		_style_marker(old, _marker(old))
	if _focused != "":
		_style_marker(_focused, _marker(_focused))


## Count badge; hidden at 0 (or below), "99+" above 99.
func set_badge(id: String, n: int) -> void:
	if not has_app(id):
		return
	n = maxi(n, 0)
	_badges[id] = n
	var badge := _badge(id)
	badge.visible = n > 0
	badge.text = "%d+" % BADGE_MAX if n > BADGE_MAX else str(n)


func ids() -> PackedStringArray:
	return _ids.duplicate()


func is_running(id: String) -> bool:
	return bool(_running.get(id, false))


func focused() -> String:
	return _focused


func badge(id: String) -> int:
	return int(_badges.get(id, 0))


## {count, ids, running: PackedStringArray, focused, badges: {id: n}}
func state() -> Dictionary:
	var running := PackedStringArray()
	for id in _ids:
		if _running[id]:
			running.append(id)
	return {"count": _ids.size(), "ids": _ids.duplicate(), "running": running,
		"focused": _focused, "badges": _badges.duplicate()}


## Bot: list | click <id> | badge <id> <n> | state.
func bot(args: String) -> String:
	var parts := args.strip_edges().split(" ", false)
	var cmd := parts[0] if parts.size() > 0 else "state"
	match cmd:
		"list":
			var out := ""
			for id in _ids:
				out += "%s|%d|%d|%d|%s\n" % [id, int(_running[id]), int(id == _focused), _badges[id], _titles[id]]
			return out
		"click":
			if parts.size() < 2:
				return "error: dock click <id>\n"
			var b := get_button(parts[1])
			if b == null:
				return "error: no dock app '%s'\n" % parts[1]
			b.pressed.emit()
			return "ok\n"
		"badge":
			if parts.size() < 3:
				return "error: dock badge <id> <n>\n"
			if not has_app(parts[1]):
				return "error: no dock app '%s'\n" % parts[1]
			if not parts[2].is_valid_int():
				return "error: badge count '%s' is not a number\n" % parts[2]
			set_badge(parts[1], parts[2].to_int())
			return "ok\n"
		"state":
			var st := state()
			return "count=%d\nrunning=%s\nfocused=%s\n" % [st["count"], ",".join(st["running"]), st["focused"]]
	return "error: unknown dock command '%s'\n" % cmd
