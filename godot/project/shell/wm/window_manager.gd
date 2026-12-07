extends Control
## ReImagined (Godot shell): window manager (docs/reimagined/GODOT_SHELL.md, Window manager).
## Full-rect layer that ignores the mouse itself, so the desktop below still gets clicks.
## Windows are children named "win_<id>"; child order is z-order (last = top).

signal window_opened(id: String)
signal window_closed(id: String)
signal window_focused(id: String)
signal window_minimized(id: String)
signal window_restored(id: String)

const Tokens := preload("res://shell/theme/tokens.gd")
const ShellWindow := preload("res://shell/wm/shell_window.gd")

const CASCADE_STEPS := 8

var _windows: Dictionary[String, ShellWindow] = {}
var _focused: String = ""
var top_inset := 0.0
var _opened_count: int = 0


func _init() -> void:
	name = "window_manager"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)


## Focus a window on any left click inside it, even on a child that stops the event.
func _input(event: InputEvent) -> void:
	var mb := event as InputEventMouseButton
	if mb == null or not mb.pressed or mb.button_index != MOUSE_BUTTON_LEFT:
		return
	var order := ids()
	for i in range(order.size() - 1, -1, -1):
		var win := _windows[order[i]]
		if win.visible and win.get_global_rect().has_point(mb.position):
			focus(order[i])
			return


# ---- API -------------------------------------------------------------------------------

## Opens a window (or restores and focuses the open one with this id).
## opts: pos, size (Vector2), accent (Color, or an app id / hex String), min_size (Vector2),
## resizable, closable (bool). `content` may already have a parent: it is adopted (reparented).
func open(id: String, title: String, content: Control = null, opts: Dictionary = {}) -> Control:
	if _windows.has(id):
		var existing := _windows[id]
		if not existing.visible:
			restore(id)
		focus(id)
		return existing
	var win := ShellWindow.new()
	win.name = "win_" + id
	win.win_id = id
	win.set_title(title)
	win.min_size = opts.get("min_size", Tokens.WINDOW_MIN)
	win.set_accent(_accent_from(opts.get("accent", id)))
	win.set_resizable(bool(opts.get("resizable", true)))
	win.set_closable(bool(opts.get("closable", true)))
	win.focus_requested.connect(func() -> void: focus(id))
	win.close_requested.connect(func() -> void: close(id))
	win.minimize_requested.connect(func() -> void: minimize(id))
	win.move_requested.connect(func(p: Vector2) -> void: move(id, p))
	win.resize_requested.connect(func(s: Vector2) -> void: resize(id, s))
	if content != null:
		if content.get_parent() != null:
			content.get_parent().remove_child(content)
		content.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		content.size_flags_vertical = Control.SIZE_EXPAND_FILL
		win.content().add_child(content)
	_windows[id] = win
	add_child(win)
	var step := float(Tokens.TITLE_BAR_H * (_opened_count % CASCADE_STEPS))
	_opened_count += 1
	var default_pos := Vector2(Tokens.SPACE_XL + step, maxf(top_inset, Tokens.MENU_BAR_H) + Tokens.SPACE_S + step)
	var default_size := Tokens.WINDOW_MIN * 3.0
	win.size = (opts.get("size", default_size) as Vector2).max(win.min_size)
	move(id, opts.get("pos", default_pos))
	resize(id, win.size)
	window_opened.emit(id)
	focus(id)
	return win


func window(id: String) -> Control:
	return _windows.get(id, null)


func close(id: String) -> bool:
	if not _windows.has(id):
		return false
	var win := _windows[id]
	_windows.erase(id)
	remove_child(win)
	win.queue_free()
	window_closed.emit(id)
	if _focused == id:
		_focused = ""
		_focus_top_visible()
	return true


## Raises to the top and marks focused. A minimised window is restored first.
func focus(id: String) -> bool:
	if not _windows.has(id):
		return false
	var win := _windows[id]
	if not win.visible:
		win.visible = true
		window_restored.emit(id)
	move_child(win, get_child_count() - 1)
	if _focused == id:
		win.set_focused(true)
		return true
	if _windows.has(_focused):
		_windows[_focused].set_focused(false)
	_focused = id
	win.set_focused(true)
	focus_content(id)
	window_focused.emit(id)
	return true


## Gives keyboard focus to the window's first focusable content control (FOCUS_ALL, visible,
## enabled), unless focus is already inside the window. Called when a window becomes focused, so
## typing follows the focused window (e.g. the classic game view). Returns true if focus is in it.
func focus_content(id: String) -> bool:
	if not _windows.has(id) or not is_inside_tree():
		return false
	var win := _windows[id]
	var holder := get_viewport().gui_get_focus_owner()
	if holder != null and win.is_ancestor_of(holder):
		return true
	var target := _first_focusable(win.content())
	if target == null:
		return false
	target.grab_focus()
	return true


func _first_focusable(node: Node) -> Control:
	for child in node.get_children():
		var c := child as Control
		if c == null or not c.visible:
			continue
		var disabled := c is BaseButton and (c as BaseButton).disabled
		if c.focus_mode == Control.FOCUS_ALL and not disabled:
			return c
		var inner := _first_focusable(c)
		if inner != null:
			return inner
	return null


## Hides the window (kept open); focus passes to the next top visible window.
func minimize(id: String) -> bool:
	if not _windows.has(id):
		return false
	var win := _windows[id]
	if not win.visible:
		return true
	win.visible = false
	win.set_focused(false)
	window_minimized.emit(id)
	if _focused == id:
		_focused = ""
		_focus_top_visible()
	return true


func restore(id: String) -> bool:
	if not _windows.has(id):
		return false
	return focus(id)


## Moves the window, kept wholly inside the manager's rect (so the title bar stays reachable).
func move(id: String, pos: Vector2) -> void:
	if not _windows.has(id):
		return
	var win := _windows[id]
	win.position = _clamp_pos(pos, win.size)


## Resizes, at least the window's min size and at most what fits right/below its position.
func resize(id: String, new_size: Vector2) -> void:
	if not _windows.has(id):
		return
	var win := _windows[id]
	var min_s: Vector2 = win.min_size
	var s := new_size.max(min_s)
	if size.x > 0.0:
		s.x = minf(s.x, maxf(min_s.x, size.x - win.position.x))
	if size.y > 0.0:
		s.y = minf(s.y, maxf(min_s.y, size.y - win.position.y))
	win.size = s
	win.position = _clamp_pos(win.position, s)


## Window ids bottom to top.
func ids() -> PackedStringArray:
	var out := PackedStringArray()
	for child in get_children():
		var win := child as ShellWindow
		if win != null and _windows.get(win.win_id) == win:
			out.append(win.win_id)
	return out


func focused() -> String:
	return _focused


## Focuses the lowest visible window that is not focused (repeat to walk all, like alt-tab).
func cycle() -> String:
	for id in ids():
		if _windows[id].visible and id != _focused:
			focus(id)
			return id
	return _focused


func state() -> Dictionary:
	var wins := {}
	for id in ids():
		var w := _windows[id]
		wins[id] = {"title": w.get_title(), "visible": w.visible, "focused": id == _focused,
			"rect": Rect2(w.position, w.size)}
	return {"count": _windows.size(), "focused": _focused, "order": ids(), "windows": wins}


# ---- bot -------------------------------------------------------------------------------

## list | open <id> [title...] | close <id> | focus <id> | min <id> | restore <id> |
## move <id> <x> <y> | resize <id> <w> <h> | drag <id> <dx> <dy> | cycle | state
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	if words.is_empty():
		return "error: usage: list|open|close|focus|min|restore|move|resize|drag|cycle|state"
	var cmd := words[0]
	match cmd:
		"list":
			var lines := PackedStringArray()
			for id in ids():
				lines.append(_record(id))
			return "\n".join(lines)
		"state":
			return "count=%d\nfocused=%s\norder=%s" % [_windows.size(), _focused, ",".join(ids())]
		"cycle":
			if _visible_count() == 0:
				return "error: no visible window"
			cycle()
			return "focused=" + _focused
		"open":
			if words.size() < 2:
				return "error: usage: open <id> [title]"
			var title := " ".join(words.slice(2)) if words.size() > 2 else words[1]
			open(words[1], title)
			return _record(words[1])
		"close", "focus", "min", "restore":
			if words.size() != 2:
				return "error: usage: %s <id>" % cmd
			var id := words[1]
			if not _windows.has(id):
				return "error: no window '%s'" % id
			match cmd:
				"close":
					close(id)
					return "closed=" + id
				"focus":
					focus(id)
				"min":
					minimize(id)
				"restore":
					restore(id)
			return _record(id)
		"move", "resize", "drag":
			var names := {"move": "<x> <y>", "resize": "<w> <h>", "drag": "<dx> <dy>"}
			if words.size() != 4:
				return "error: usage: %s <id> %s" % [cmd, names[cmd]]
			var id := words[1]
			if not _windows.has(id):
				return "error: no window '%s'" % id
			for w in [words[2], words[3]]:
				if not w.is_valid_float():
					return "error: bad number '%s'" % w
			var v := Vector2(words[2].to_float(), words[3].to_float())
			match cmd:
				"move":
					move(id, v)
				"resize":
					resize(id, v)
				"drag":
					_windows[id].drag_by(v)
			return _record(id)
	return "error: unknown wm command '%s'" % cmd


# ---- helpers ---------------------------------------------------------------------------

func _record(id: String) -> String:
	var w := _windows[id]
	return "%s|%s|%s|%d,%d,%d,%d|%s" % [id, int(w.visible), int(id == _focused),
		roundi(w.position.x), roundi(w.position.y), roundi(w.size.x), roundi(w.size.y), w.get_title()]


func _visible_count() -> int:
	var n := 0
	for id in _windows:
		if _windows[id].visible:
			n += 1
	return n


func _focus_top_visible() -> void:
	var order := ids()
	for i in range(order.size() - 1, -1, -1):
		if _windows[order[i]].visible:
			focus(order[i])
			return


func _clamp_pos(pos: Vector2, win_size: Vector2) -> Vector2:
	var p := pos
	if size.x > 0.0:
		p.x = clampf(p.x, 0.0, maxf(0.0, size.x - win_size.x))
	if size.y > 0.0:
		p.y = clampf(p.y, top_inset, maxf(top_inset, size.y - win_size.y))
	return p


## Keeps windows below a bar drawn over the top of the manager (the desktop's menu bar), so title
## bars stay clickable. The desktop updates it whenever the menu bar resizes.
func set_top_inset(px: float) -> void:
	top_inset = maxf(0.0, px)
	for id in _windows:
		var w := _windows[id]
		w.position = _clamp_pos(w.position, w.size)


func _accent_from(v: Variant) -> Color:
	if v is Color:
		return v
	var s := str(v)
	if Tokens.ACCENTS.has(s):
		return Tokens.accent(s)
	if Color.html_is_valid(s):
		return Color.html(s)
	return Tokens.ACCENT_DEFAULT
