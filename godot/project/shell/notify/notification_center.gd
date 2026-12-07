extends Control
## ReImagined (Godot shell): notification centre, toasts and history (docs/reimagined/GODOT_SHELL.md).
## Full-rect overlay that ignores the mouse except on toasts and the history panel. Expiry is
## advanced by _process(delta) and by advance(seconds) (tests and bot), never by timers.

signal notified(id: int)
signal dismissed(id: int)
signal activated(id: int)

const Tokens := preload("res://shell/theme/tokens.gd")

const MAX_VISIBLE := 4
const MAX_HISTORY := 50
const LEVELS := {
	"info": Tokens.INFO, "success": Tokens.SUCCESS,
	"warning": Tokens.WARNING, "danger": Tokens.DANGER,
}
# Widths derived from tokens (no size literals in shell components).
const TOAST_W: float = Tokens.WINDOW_MIN.x + Tokens.SPACE_XL * 5    # 320
const PANEL_W: float = TOAST_W + Tokens.SPACE_XL * 2                # 368

## When false, _process does not advance expiry (tests drive time with advance()).
var auto_advance := true
## Lifetime of a toast that does not pass opts.seconds (the desktop sets it from settings).
var default_seconds: float = Tokens.TOAST_SECONDS

var _next_id := 1
var _last_id := 0
# Visible toasts, newest first: {id, remaining, seconds, node}.
var _toasts: Array[Dictionary] = []
# History, oldest first: {id, title, body, level, app, time, read}.
var _history: Array[Dictionary] = []
var _stack: VBoxContainer
var _panel: PanelContainer
var _panel_list: VBoxContainer


func _init() -> void:
	name = "notify"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)

	_stack = VBoxContainer.new()
	_stack.name = "toasts"
	_stack.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stack.add_theme_constant_override("separation", Tokens.SPACE_S)
	_stack.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	_stack.offset_left = -TOAST_W - Tokens.SPACE_M
	_stack.offset_right = -Tokens.SPACE_M
	_stack.offset_top = Tokens.MENU_BAR_H + Tokens.SPACE_M
	_stack.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	add_child(_stack)

	_build_panel()


func _process(delta: float) -> void:
	if auto_advance and not _toasts.is_empty():
		advance(delta)


# ---- public API ----------------------------------------------------------------------

func notify(title: String, body := "", level := "info", opts := {}) -> int:
	if not LEVELS.has(level):
		level = "info"
	var id := _next_id
	_next_id += 1
	_last_id = id
	var app: String = str(opts.get("app", ""))
	var seconds: float = float(opts.get("seconds", default_seconds))
	if seconds < 0.0:
		seconds = 0.0
	_history.append({
		"id": id, "title": title, "body": body, "level": level, "app": app,
		"time": Time.get_unix_time_from_system(), "read": _panel.visible,
	})
	while _history.size() > MAX_HISTORY:
		_history.pop_front()

	var node := _make_toast(id, title, body, level, app)
	_stack.add_child(node)
	_stack.move_child(node, 0)
	_toasts.push_front({"id": id, "remaining": seconds, "seconds": seconds, "node": node})
	if node.is_inside_tree() and not Tokens.reduce_motion:
		node.modulate.a = 0.0
		node.create_tween().tween_property(node, "modulate:a", 1.0, Tokens.ANIM_NORMAL)
	# Older toasts leave the screen but stay in history.
	while _toasts.size() > MAX_VISIBLE:
		_remove_toast(_toasts.size() - 1)
	_refresh_panel()
	notified.emit(id)
	return id


## Removes a visible toast. False if it is not on screen.
func dismiss(id: int) -> bool:
	var i := _toast_index(id)
	if i < 0:
		return false
	_remove_toast(i)
	return true


## Dismisses a visible toast as if clicked and emits activated(id).
func activate(id: int) -> bool:
	var i := _toast_index(id)
	if i < 0:
		return false
	var h := _history_entry(id)
	if not h.is_empty():
		h["read"] = true
	_remove_toast(i)
	activated.emit(id)
	_refresh_panel()
	return true


## Advances toast expiry by `seconds`; sticky toasts (seconds 0) never expire.
func advance(seconds: float) -> void:
	var expired: Array[int] = []
	for t in _toasts:
		if float(t["seconds"]) <= 0.0:
			continue
		t["remaining"] = float(t["remaining"]) - seconds
		if float(t["remaining"]) <= 0.0:
			expired.append(int(t["id"]))
	for id in expired:
		dismiss(id)


## Dismisses every toast and empties the history.
func clear() -> void:
	while not _toasts.is_empty():
		_remove_toast(_toasts.size() - 1)
	_history.clear()
	_refresh_panel()


func visible_ids() -> PackedInt32Array:
	var out := PackedInt32Array()
	for t in _toasts:
		out.append(int(t["id"]))
	return out


func remaining(id: int) -> float:
	var i := _toast_index(id)
	return float(_toasts[i]["remaining"]) if i >= 0 else 0.0


func history() -> Array[Dictionary]:
	return _history.duplicate(true)


func unread_count() -> int:
	var n := 0
	for h in _history:
		if not bool(h["read"]):
			n += 1
	return n


func is_panel_open() -> bool:
	return _panel.visible


## Opens or closes the history panel; opening marks every entry read.
func set_panel_open(open: bool) -> void:
	_panel.visible = open
	if open:
		for h in _history:
			h["read"] = true
	_refresh_panel()


func toggle_panel() -> bool:
	set_panel_open(not _panel.visible)
	return _panel.visible


func state() -> Dictionary:
	return {
		"visible": _toasts.size(), "history": _history.size(),
		"unread": unread_count(), "last": _last_id, "panel": 1 if _panel.visible else 0,
	}


# ---- bot -----------------------------------------------------------------------------

func bot(args: String) -> String:
	var a := args.strip_edges()
	var parts := a.split(" ", false, 1)
	var cmd := parts[0] if parts.size() > 0 else ""
	var rest := parts[1].strip_edges() if parts.size() > 1 else ""
	match cmd:
		"send":
			var p := rest.split(" ", false, 1)
			if p.size() < 2:
				return "error: usage: send <level> <title>[|body]"
			if not LEVELS.has(p[0]):
				return "error: unknown level '%s'" % p[0]
			var tb := p[1].split("|", true, 1)
			var title := tb[0].strip_edges()
			if title.is_empty():
				return "error: usage: send <level> <title>[|body]"
			var body := tb[1].strip_edges() if tb.size() > 1 else ""
			return "id=%d" % notify(title, body, p[0])
		"list":
			var lines: PackedStringArray = []
			for t in _toasts:
				var h := _history_entry(int(t["id"]))
				var rem := "-" if float(t["seconds"]) <= 0.0 else "%.1f" % float(t["remaining"])
				lines.append("%d|%s|%s|%s" % [t["id"], h.get("level", "info"), rem, h.get("title", "")])
			return "\n".join(lines)
		"history":
			var lines: PackedStringArray = []
			for h in _history:
				lines.append("%d|%s|%d|%s" % [h["id"], h["level"], 1 if h["read"] else 0, h["title"]])
			return "\n".join(lines)
		"dismiss", "activate":
			if rest.is_empty() or not rest.is_valid_int():
				return "error: bad id '%s'" % rest
			var id := rest.to_int()
			var ok := dismiss(id) if cmd == "dismiss" else activate(id)
			if not ok:
				return "error: no toast %d" % id
			return "%s=%d" % ["dismissed" if cmd == "dismiss" else "activated", id]
		"advance":
			if not rest.is_valid_float() or rest.to_float() < 0.0:
				return "error: bad seconds '%s'" % rest
			advance(rest.to_float())
			return "visible=%d" % _toasts.size()
		"clear":
			var n := _history.size()
			clear()
			return "cleared=%d" % n
		"panel":
			return "panel=%d" % (1 if toggle_panel() else 0)
		"state":
			var s := state()
			return "visible=%d\nhistory=%d\nunread=%d\nlast=%d\npanel=%d" % [
				s["visible"], s["history"], s["unread"], s["last"], s["panel"]]
	return "error: unknown notify command '%s'" % cmd


# ---- internals -----------------------------------------------------------------------

func _toast_index(id: int) -> int:
	for i in _toasts.size():
		if int(_toasts[i]["id"]) == id:
			return i
	return -1


func _history_entry(id: int) -> Dictionary:
	for h in _history:
		if int(h["id"]) == id:
			return h
	return {}


func _remove_toast(i: int) -> void:
	var t: Dictionary = _toasts[i]
	_toasts.remove_at(i)
	var node: Node = t["node"]
	if is_instance_valid(node):
		if node.get_parent() != null:
			node.get_parent().remove_child(node)
		node.queue_free()
	dismissed.emit(int(t["id"]))


func _make_toast(id: int, title: String, body: String, level: String, app: String) -> PanelContainer:
	var toast := PanelContainer.new()
	toast.name = "toast_%d" % id
	toast.theme_type_variation = &"Toast"
	toast.mouse_filter = Control.MOUSE_FILTER_STOP
	toast.custom_minimum_size.x = TOAST_W
	toast.mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND
	var sb := StyleBoxFlat.new()
	# ReImagined (look/theme): colours from the active palette (Tokens.c), restyled on a theme switch.
	sb.bg_color = Tokens.surface_raised()
	sb.border_color = Tokens.accent(app) if not app.is_empty() else Tokens.border()
	sb.set_border_width_all(Tokens.BORDER_W)
	sb.set_corner_radius_all(Tokens.RADIUS_M + Tokens.SPACE_XS)
	sb.shadow_size = Tokens.SHADOW
	sb.shadow_color = Tokens.shadow()
	sb.shadow_offset = Vector2(0, Tokens.SHADOW_OFFSET)
	sb.anti_aliasing = true
	sb.content_margin_left = Tokens.SPACE_S
	sb.content_margin_right = Tokens.SPACE_S
	sb.content_margin_top = Tokens.SPACE_S
	sb.content_margin_bottom = Tokens.SPACE_S
	toast.add_theme_stylebox_override("panel", sb)

	var row := HBoxContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_PASS
	row.add_theme_constant_override("separation", Tokens.SPACE_S)
	toast.add_child(row)

	var stripe := ColorRect.new()
	stripe.name = "toast_stripe"
	stripe.color = LEVELS[level]
	stripe.custom_minimum_size.x = Tokens.SPACE_XS
	stripe.mouse_filter = Control.MOUSE_FILTER_PASS
	row.add_child(stripe)

	var col := VBoxContainer.new()
	col.mouse_filter = Control.MOUSE_FILTER_PASS
	col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	col.add_theme_constant_override("separation", Tokens.SPACE_XS)
	row.add_child(col)

	var t := Label.new()
	t.name = "toast_title"
	t.text = title
	t.add_theme_color_override("font_color", Tokens.text())
	t.add_theme_font_size_override("font_size", Tokens.FONT_M)
	t.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	col.add_child(t)
	if not body.is_empty():
		var b := Label.new()
		b.name = "toast_body"
		b.text = body
		b.add_theme_color_override("font_color", Tokens.text_dim())
		b.add_theme_font_size_override("font_size", Tokens.FONT_S)
		b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		col.add_child(b)

	var close := Button.new()
	close.name = "toast_close_%d" % id
	close.text = "×"
	close.tooltip_text = "Dismiss"
	close.flat = true
	close.focus_mode = Control.FOCUS_NONE
	close.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	close.add_theme_color_override("font_color", Tokens.text_dim())
	close.pressed.connect(dismiss.bind(id))
	row.add_child(close)

	toast.gui_input.connect(_on_toast_input.bind(id))
	return toast


func _on_toast_input(event: InputEvent, id: int) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.pressed and mb.button_index == MOUSE_BUTTON_LEFT:
		if is_inside_tree():
			get_viewport().set_input_as_handled()
		activate(id)


func _build_panel() -> void:
	_panel = PanelContainer.new()
	_panel.name = "notify_history"
	_panel.visible = false
	_panel.mouse_filter = Control.MOUSE_FILTER_STOP
	_panel.set_anchors_preset(Control.PRESET_RIGHT_WIDE)
	_panel.offset_left = -PANEL_W
	_panel.offset_right = 0
	_panel.offset_top = Tokens.MENU_BAR_H
	_panel.offset_bottom = 0
	_panel.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	var sb := StyleBoxFlat.new()
	sb.bg_color = Tokens.surface_raised()
	sb.border_color = Tokens.border()
	sb.border_width_left = Tokens.BORDER_W
	sb.content_margin_left = Tokens.SPACE_M
	sb.content_margin_right = Tokens.SPACE_M
	sb.content_margin_top = Tokens.SPACE_M
	sb.content_margin_bottom = Tokens.SPACE_M
	_panel.add_theme_stylebox_override("panel", sb)

	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", Tokens.SPACE_S)
	_panel.add_child(col)

	var head := HBoxContainer.new()
	col.add_child(head)
	var title := Label.new()
	title.name = "notify_title"
	title.text = "Notifications"
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	title.add_theme_color_override("font_color", Tokens.text())
	title.add_theme_font_size_override("font_size", Tokens.FONT_L)
	head.add_child(title)
	var clear_btn := Button.new()
	clear_btn.name = "notify_clear"
	clear_btn.text = "Clear"
	clear_btn.pressed.connect(clear)
	head.add_child(clear_btn)

	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	col.add_child(scroll)
	_panel_list = VBoxContainer.new()
	_panel_list.name = "notify_history_list"
	_panel_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_panel_list.add_theme_constant_override("separation", Tokens.SPACE_S)
	scroll.add_child(_panel_list)
	add_child(_panel)


func _notification(what: int) -> void:
	if what == NOTIFICATION_THEME_CHANGED and _panel != null:
		_restyle()


## Re-reads the active palette (Tokens.c) after the desktop switched themes.
func _restyle() -> void:
	var psb := _panel.get_theme_stylebox("panel") as StyleBoxFlat
	if psb != null:
		psb.bg_color = Tokens.surface_raised()
		psb.border_color = Tokens.border()
	var pt := _panel.find_child("notify_title", true, false) as Label
	if pt != null:
		pt.add_theme_color_override("font_color", Tokens.text())
	for toast in _stack.get_children():
		var sb := (toast as Control).get_theme_stylebox("panel") as StyleBoxFlat
		if sb != null:
			sb.bg_color = Tokens.surface_raised()
			sb.shadow_color = Tokens.shadow()
		for n in ["toast_title", "toast_body"]:
			var l := (toast as Node).find_child(n, true, false) as Label
			if l != null:
				l.add_theme_color_override("font_color", Tokens.text() if n == "toast_title" else Tokens.text_dim())
	_refresh_panel()


## Rebuilds the history list (newest first) while the panel is open.
func _refresh_panel() -> void:
	for c in _panel_list.get_children():
		_panel_list.remove_child(c)
		c.queue_free()
	if not _panel.visible:
		return
	for i in range(_history.size() - 1, -1, -1):
		var h: Dictionary = _history[i]
		var row := HBoxContainer.new()
		row.name = "history_%d" % int(h["id"])
		row.add_theme_constant_override("separation", Tokens.SPACE_S)
		var stripe := ColorRect.new()
		stripe.color = LEVELS[h["level"]]
		stripe.custom_minimum_size.x = Tokens.SPACE_XS
		row.add_child(stripe)
		var col := VBoxContainer.new()
		col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(col)
		var t := Label.new()
		t.text = str(h["title"])
		t.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		t.add_theme_color_override("font_color", Tokens.text())
		col.add_child(t)
		if not str(h["body"]).is_empty():
			var b := Label.new()
			b.text = str(h["body"])
			b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			b.add_theme_color_override("font_color", Tokens.text_dim())
			b.add_theme_font_size_override("font_size", Tokens.FONT_S)
			col.add_child(b)
		_panel_list.add_child(row)
