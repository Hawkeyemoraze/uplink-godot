extends Control
## ReImagined (Godot shell): window manager (docs/reimagined/GODOT_SHELL.md, Window manager).
## Full-rect layer that ignores the mouse itself, so the desktop below still gets clicks.
## Windows are children named "win_<id>"; child order is z-order (last = top).
## Zoom and edge snapping fill the zoom area (below the menu bar, above the dock). Windows can be
## merged into one window with tabs; every id stays addressable (window(id) is the window showing
## it). State changes at once; open, close, minimise, restore and zoom only animate visuals
## (skipped with Tokens.reduce_motion or `instant`). Motion is macOS-like: ease-out quint/expo,
## no overshoot; minimise is a genie into the dock icon (narrower first, then shorter); merging
## shrinks the window into its tab, detaching grows the window out of the tab.

signal window_opened(id: String)
signal window_closed(id: String)
signal window_focused(id: String)
signal window_minimized(id: String)
signal window_restored(id: String)

const Tokens := preload("res://shell/theme/tokens.gd")
const ShellWindow := preload("res://shell/wm/shell_window.gd")
const GHOST_SHADER := preload("res://shaders/window_ghost.gdshader")

const CASCADE_STEPS := 8
const SNAP_MODES := ["left", "right", "max", "restore"]

var _windows: Dictionary[String, ShellWindow] = {}   # id -> its own window (merged ones stay hidden children)
var _group_of := {}                                  # tabbed id -> host id (only windows with 2+ tabs)
var _focused: String = ""
var _floating := {}                                  # ids of windows kept above the others (utility panels)
var top_inset := 0.0
var bottom_inset := 0.0          # space kept free at the bottom by zoom and snap (the dock)
var _opened_count: int = 0
var instant := false             # tests: no animations at all (state is immediate either way)
var edge_snap := true            # dragging a title bar to a screen edge snaps (left, right, top = max)
var drag_merge := true           # dropping a title bar on another window's title bar merges them
var merge_dwell := Tokens.ANIM_WINDOW_MERGE_DWELL   # ... after hovering there this long (s; 0 = at once)
## Where minimise animates to: minimize_target.call(id) -> Vector2 (in this layer's coordinates)
## or null; the desktop answers with the dock button's centre. Fallback: bottom centre.
var minimize_target: Callable = Callable()
var _tweens: Array[Tween] = []
var _preview: Panel
var _preview_style: StyleBoxFlat
var _preview_kind := ""          # "", "snap", "merge"
var _preview_arg := ""           # snap mode, or the merge target id
var _merge_cand := ""            # title bar under the dragged pointer (merge after merge_dwell)
var _merge_since := 0
var _dwell_timer: Timer
var _drag_win: ShellWindow
var _drag_ptr := Vector2.ZERO


func _init() -> void:
	name = "window_manager"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_preview = Panel.new()
	_preview.name = "snap_preview"
	_preview.visible = false
	_preview.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_preview_style = StyleBoxFlat.new()
	_preview_style.set_corner_radius_all(Tokens.WIN_RADIUS)
	_preview_style.set_border_width_all(Tokens.BORDER_W * 2)
	_preview_style.anti_aliasing = true
	_preview.add_theme_stylebox_override("panel", _preview_style)
	add_child(_preview)
	_dwell_timer = Timer.new()
	_dwell_timer.one_shot = true
	_dwell_timer.timeout.connect(_on_dwell)
	add_child(_dwell_timer, false, Node.INTERNAL_MODE_FRONT)
	resized.connect(_reapply_zoom)


## Focus a window on any left click inside it, even on a child that stops the event.
func _input(event: InputEvent) -> void:
	var mb := event as InputEventMouseButton
	if mb == null or not mb.pressed or mb.button_index != MOUSE_BUTTON_LEFT:
		return
	var hosts := _hosts()
	for i in range(hosts.size() - 1, -1, -1):
		var win := hosts[i]
		if win.visible and win.get_global_rect().has_point(mb.position):
			focus(win.active_tab)
			return


# ---- API -------------------------------------------------------------------------------

## Opens a window (or restores and focuses the open one with this id).
## opts: pos, size (Vector2), accent (Color, or an app id / hex String), min_size (Vector2),
## resizable, closable, floating (bool: kept above normal windows, like a macOS utility panel).
## `content` may already have a parent: it is adopted (reparented).
func open(id: String, title: String, content: Control = null, opts: Dictionary = {}) -> Control:
	if _windows.has(id):
		var existing := _win(id)
		if not existing.visible:
			restore(id)
		focus(id)
		return existing
	var win := ShellWindow.new()
	win.name = "win_" + id
	win.set_id(id)
	win.set_title(title)
	win.min_size = opts.get("min_size", Tokens.WINDOW_MIN)
	win.set_accent(_accent_from(opts.get("accent", id)))
	win.set_resizable(bool(opts.get("resizable", true)))
	win.set_closable(bool(opts.get("closable", true)))
	win.focus_requested.connect(func() -> void: focus(win.active_tab))
	win.close_requested.connect(func() -> void: close(win.active_tab))
	win.minimize_requested.connect(func() -> void: minimize(win.active_tab))
	win.zoom_requested.connect(func() -> void: zoom(win.active_tab))
	win.move_requested.connect(func(p: Vector2) -> void: move(win.win_id, p))
	win.resize_requested.connect(func(s: Vector2) -> void: resize(win.win_id, s))
	win.rect_requested.connect(func(r: Rect2) -> void: _edge_rect(win, r))
	win.drag_moved.connect(func(d: Vector2, p: Vector2) -> void: _drag_moved(win, d, p))
	win.drag_ended.connect(func(p: Vector2, commit: bool) -> void: _drag_ended(win, p, commit))
	win.tab_selected.connect(func(t: String) -> void: focus(t))
	win.tab_detach_requested.connect(func(t: String, p: Vector2) -> void: _detach_at(t, p))
	win.tab_close_requested.connect(func(t: String) -> void: close(t))
	win.tab_move_requested.connect(func(t: String, i: int) -> void: tab_move(t, i))
	win.anim_gate = _animations_on
	if content != null:
		if content.get_parent() != null:
			content.get_parent().remove_child(content)
		content.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		content.size_flags_vertical = Control.SIZE_EXPAND_FILL
		win.content().add_child(content)
	_windows[id] = win
	if bool(opts.get("floating", false)):
		_floating[id] = true
	add_child(win)
	var step := float(Tokens.TITLE_BAR_H * (_opened_count % CASCADE_STEPS))
	_opened_count += 1
	var default_pos := Vector2(Tokens.SPACE_XL + step, maxf(top_inset, Tokens.MENU_BAR_H) + Tokens.SPACE_S + step)
	var default_size := Tokens.WINDOW_MIN * 3.0
	win.size = (opts.get("size", default_size) as Vector2).max(win.min_size)
	move(id, opts.get("pos", default_pos))
	resize(id, win.size)
	_fit_above_dock(win)
	window_opened.emit(id)
	focus(id)
	win.finish_fx()     # a new window starts with the focused look (the open animation covers it)
	_anim_open(win)
	return win


## The window showing `id` (for a tab: the window holding the tab), or null.
func window(id: String) -> Control:
	return _win(id)


## The container holding `id`'s content (its own window's, or its page in a tabbed window).
func content_of(id: String) -> Container:
	var w := _win(id)
	return w.page(id) if w != null else null


func close(id: String) -> bool:
	if not _windows.has(id):
		return false
	var win := _windows[id]
	if _group_of.has(id):
		return _close_tab(id)
	_ghost_out(win, "close", id)
	_windows.erase(id)
	_floating.erase(id)
	remove_child(win)
	win.queue_free()
	window_closed.emit(id)
	if _focused == id:
		_focused = ""
		_focus_top_visible()
	return true


## Raises to the top and marks focused. A minimised window is restored first; a tab is selected.
func focus(id: String) -> bool:
	if not _windows.has(id):
		return false
	var win := _win(id)
	var restored := false
	if not win.visible:
		win.visible = true
		restored = true
		window_restored.emit(id)
	if win.active_tab != id:
		win.select_tab(id)
	move_child(win, get_child_count() - 1)
	_raise_floating(win)
	_raise_ghosts()
	if restored:
		_anim_restore(win, id)
	if _focused == id:
		win.set_focused(true)
		return true
	var old := _win(_focused)
	if old != null and old != win:
		old.set_focused(false)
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
	var win := _win(id)
	var holder := get_viewport().gui_get_focus_owner()
	if holder != null and win.is_ancestor_of(holder) and holder.is_visible_in_tree():
		return true
	var target := _first_focusable(content_of(id))
	if target == null:
		return false
	target.grab_focus()
	return true


func _first_focusable(node: Node) -> Control:
	if node == null:
		return null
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


## Hides the window (kept open); focus passes to the next top visible window. Animates a copy of
## the window into minimize_target (the dock icon); the window itself is hidden at once.
func minimize(id: String) -> bool:
	if not _windows.has(id):
		return false
	var win := _win(id)
	if not win.visible:
		return true
	_ghost_out(win, "min", id)
	_stop_fx(win)
	win.visible = false
	win.set_focused(false)
	window_minimized.emit(id)
	if _focused != "" and _win(_focused) == win:
		_focused = ""
		_focus_top_visible()
	return true


func restore(id: String) -> bool:
	if not _windows.has(id):
		return false
	return focus(id)


## Moves the window, kept wholly inside the manager's rect (so the title bar stays reachable).
## A zoomed or snapped window counts as normal again afterwards.
func move(id: String, pos: Vector2) -> void:
	var win := _win(id)
	if win == null:
		return
	win.zoom_mode = ""
	win.position = _clamp_pos(pos, win.size)


## Resizes, at least the window's min size and at most what fits right/below its position.
func resize(id: String, new_size: Vector2) -> void:
	var win := _win(id)
	if win == null:
		return
	win.zoom_mode = ""
	win.size = _fit_size(win, win.position, new_size)
	win.position = _clamp_pos(win.position, win.size)


## Zoom button / title double-click: fills the zoom area, or restores the size from before.
## False for an unknown id or a window that is not resizable.
func zoom(id: String) -> bool:
	var win := _win(id)
	if win == null or not win.resizable:
		return false
	return snap(id, "restore" if win.zoom_mode != "" else "max")


## Snaps to the left or right half of the zoom area, fills it ("max"), or puts back the rect from
## before the first zoom or snap ("restore"; no-op when not zoomed). False for unknown ids or modes.
func snap(id: String, mode: String) -> bool:
	var win := _win(id)
	if win == null or not SNAP_MODES.has(mode):
		return false
	if mode == "restore":
		if win.zoom_mode == "":
			return true
		win.zoom_mode = ""
		_set_rect(win, win.restore_rect, true)
		return true
	if not win.resizable:
		return false
	if win.zoom_mode == "":
		win.restore_rect = Rect2(win.position, win.size)
	_set_rect(win, snap_rect(mode), true)
	win.zoom_mode = mode
	return true


func is_zoomed(id: String) -> bool:
	var win := _win(id)
	return win != null and win.zoom_mode != ""


## "" (normal), "max", "left" or "right".
func zoom_mode(id: String) -> String:
	var win := _win(id)
	return win.zoom_mode if win != null else ""


## The area zoom and snapping fill: below the menu bar (top_inset), above the dock (bottom_inset).
func zoom_area() -> Rect2:
	var g := float(Tokens.WIN_SNAP_GAP)
	var top := top_inset + g
	var bottom := size.y - bottom_inset - g
	return Rect2(g, top, maxf(0.0, size.x - g * 2.0), maxf(0.0, bottom - top))


func snap_rect(mode: String) -> Rect2:
	var z := zoom_area()
	var g := float(Tokens.WIN_SNAP_GAP)
	var half := (z.size.x - g) * 0.5
	match mode:
		"left":
			return Rect2(z.position, Vector2(half, z.size.y))
		"right":
			return Rect2(Vector2(z.end.x - half, z.position.y), Vector2(half, z.size.y))
	return z


## Window ids bottom to top (tabs of one window in tab order, at that window's place).
func ids() -> PackedStringArray:
	var out := PackedStringArray()
	for win in _hosts():
		out.append_array(win.tab_ids)
	return out


func focused() -> String:
	return _focused


## Focuses the lowest visible window that is not focused (repeat to walk all, like alt-tab).
func cycle() -> String:
	var cur := _win(_focused)
	for win in _hosts():
		if win.visible and win != cur:
			focus(win.active_tab)
			return _focused
	return _focused


func state() -> Dictionary:
	var wins := {}
	for id in ids():
		var w := _win(id)
		wins[id] = {"title": _windows[id].get_title(), "visible": w.visible, "focused": id == _focused,
			"rect": Rect2(w.position, w.size)}
	return {"count": _windows.size(), "focused": _focused, "order": ids(), "windows": wins}


# ---- tabs ------------------------------------------------------------------------------

## Puts b's window (all its tabs) into a's window as tabs, b selected and focused. The group keeps
## a's place and size. False when either is unknown, a == b, or they already share a window.
func merge(a: String, b: String) -> bool:
	var ha := _win(a)
	var hb := _win(b)
	if ha == null or hb == null or ha == hb:
		return false
	var members := ha.tab_ids.duplicate()
	members.append_array(hb.tab_ids)
	var rect := Rect2(ha.position, ha.size)
	var keep := [ha.zoom_mode, ha.restore_rect]
	_stop_fx(ha)
	_stop_fx(hb)
	var ghost: Control = _ghost_begin(hb) if hb.visible and _animations_on() else null
	var from := Rect2(hb.position, hb.size)
	_dissolve(ha)
	_dissolve(hb)
	var host := _build_group(members, rect, b, true, get_child_count() - 1, keep)
	_refresh_focus_marks()
	focus(b)
	if ghost != null:
		var slot := host.tab_slot_rect(b)
		_ghost_into(ghost, from, Rect2(host.position + slot.position, slot.size))
	return true


## Takes tab `id` out of its window into a window of its own (offset from the group), focused.
## The new window grows out of the tab's place in the strip.
func detach(id: String) -> bool:
	return _detach(id, null)


## pointer: Vector2 = put the new window's title bar under it (tab dragged out), null = offset.
func _detach(id: String, pointer: Variant) -> bool:
	if not _group_of.has(id):
		return false
	var host := _win(id)
	var slot := host.tab_slot_rect(id)
	var from := Rect2(host.position + slot.position, slot.size)
	var members := host.tab_ids.duplicate()
	var idx := members.find(id)
	members.remove_at(idx)
	var active := host.active_tab if host.active_tab != id else members[mini(idx, members.size() - 1)]
	var rect := Rect2(host.position, host.size)
	var keep := [host.zoom_mode, host.restore_rect]
	var vis := host.visible
	var z := host.get_index()
	_stop_fx(host)
	_dissolve(host)
	_build_group(members, rect, active, vis, z, keep)
	var w := _windows[id]
	w.zoom_mode = ""
	w.visible = true
	w.size = _fit_size(w, w.position, rect.size)
	var off := float(Tokens.TITLE_BAR_H)
	w.position = _clamp_pos(rect.position + Vector2(off, off), w.size)
	if pointer is Vector2:
		w.position = _clamp_pos((pointer as Vector2) - Vector2(w.size.x * 0.5, Tokens.WIN_TITLE_H * 0.5), w.size)
	_refresh_focus_marks()
	focus(id)
	if vis and from.size.x > 0.0:
		_anim_rect(w, from, Tokens.ANIM_WINDOW_DETACH, Tokens.ANIM_WINDOW_OPEN_TRANS, Tokens.WIN_DETACH_FADE)
	return true


## Moves tab `id` to `index` in its window's strip (clamped). False when id is not a tab.
func tab_move(id: String, index: int) -> bool:
	if not _group_of.has(id):
		return false
	return _win(id).move_tab(id, index)


## Tabs of the window showing `id` (just [id] for a window without tabs; empty when unknown).
func tabs_of(id: String) -> PackedStringArray:
	var w := _win(id)
	return w.tab_ids.duplicate() if w != null else PackedStringArray()


func _detach_at(id: String, pointer: Vector2) -> void:
	_detach(id, pointer)


func _close_tab(id: String) -> bool:
	var host := _win(id)
	var members := host.tab_ids.duplicate()
	var idx := members.find(id)
	members.remove_at(idx)
	var active := host.active_tab if host.active_tab != id else members[mini(idx, members.size() - 1)]
	var rect := Rect2(host.position, host.size)
	var keep := [host.zoom_mode, host.restore_rect]
	var vis := host.visible
	var z := host.get_index()
	_stop_fx(host)
	_dissolve(host)
	_build_group(members, rect, active, vis, z, keep)
	var win := _windows[id]
	_windows.erase(id)
	remove_child(win)
	win.queue_free()
	window_closed.emit(id)
	if _focused == id:
		_focused = ""
		if vis:
			focus(active)
		else:
			_focus_top_visible()
	_refresh_focus_marks()
	return true


## Gives every tab of `host` its own window back (hidden, except the host).
func _dissolve(host: ShellWindow) -> void:
	for t in host.tab_ids:
		if t == host.win_id:
			continue
		var g := _windows[t]
		g.restore_own_content(host.release_page(t))
		g.is_guest = false
		g.visible = false
		g.set_focused(false)
		_group_of.erase(t)
	_group_of.erase(host.win_id)
	host.set_tabs(PackedStringArray([host.win_id]))


## Makes members[0]'s window hold every member as a tab, at rect.
func _build_group(members: PackedStringArray, rect: Rect2, active: String, vis: bool, z: int,
		keep: Array) -> ShellWindow:
	var host := _windows[members[0]]
	host.is_guest = false
	for i in range(1, members.size()):
		var t := members[i]
		var g := _windows[t]
		g.is_guest = true
		g.visible = false
		g.set_focused(false)
		host.adopt_page(t, g.take_own_content(), g.get_title(), g.accent)
		_group_of[t] = host.win_id
	if members.size() > 1:
		_group_of[host.win_id] = host.win_id
	host.active_tab = active
	host.set_tabs(members)
	host.size = rect.size
	host.position = rect.position
	host.zoom_mode = keep[0]
	host.restore_rect = keep[1]
	host.visible = vis
	move_child(host, clampi(z, 0, get_child_count() - 1))
	return host


func _refresh_focus_marks() -> void:
	var cur := _win(_focused)
	for w in _hosts():
		w.set_focused(w == cur)


# ---- dragging: snap preview, drop to merge -----------------------------------------------

func _drag_moved(win: ShellWindow, delta: Vector2, pointer: Vector2) -> void:
	if win.zoom_mode != "" and win.restore_rect.size != Vector2.ZERO:
		# Dragging a zoomed window out: back to its old size, under the cursor.
		var old := Rect2(win.position, win.size)
		var frac := clampf((pointer.x - win.position.x) / maxf(1.0, win.size.x), 0.0, 1.0)
		var grab_y := pointer.y - win.position.y
		var r := win.restore_rect
		win.zoom_mode = ""
		win.size = _fit_size(win, Vector2.ZERO, r.size)
		win.position = _clamp_pos(Vector2(pointer.x - frac * win.size.x, pointer.y - grab_y), win.size)
		_anim_rect(win, old)
	else:
		move(win.win_id, win.position + delta)
	_drag_win = win
	_drag_ptr = pointer
	_update_preview(win, pointer)


## The pointer rested on a title bar while dragging: show the merge preview now.
func _on_dwell() -> void:
	if is_instance_valid(_drag_win) and _drag_win.is_dragging():
		_update_preview(_drag_win, _drag_ptr)


func _drag_ended(win: ShellWindow, _pointer: Vector2, commit: bool) -> void:
	var kind := _preview_kind
	var arg := _preview_arg
	_hide_preview()
	_merge_cand = ""
	_drag_win = null
	_dwell_timer.stop()
	if not commit:
		return
	if kind == "snap":
		snap(win.win_id, arg)
	elif kind == "merge" and _windows.has(arg):
		merge(arg, win.active_tab)


func _update_preview(win: ShellWindow, pointer: Vector2) -> void:
	var kind := ""
	var arg := ""
	var rect := Rect2()
	if drag_merge:
		# Moving a window across another one never merges by accident: the pointer has to
		# rest on the other title bar for merge_dwell first.
		var cand := ""
		var hosts := _hosts()
		for i in range(hosts.size() - 1, -1, -1):
			var h := hosts[i]
			if h == win or not h.visible:
				continue
			var tr := Rect2(h.position, Vector2(h.size.x, h.title_height()))
			if tr.has_point(pointer):
				cand = h.active_tab
				rect = tr
				break
		if cand != _merge_cand:
			_merge_cand = cand
			_merge_since = Time.get_ticks_msec()
			_dwell_timer.stop()
			if cand != "" and merge_dwell > 0.0 and is_inside_tree():
				_dwell_timer.start(merge_dwell)
		if cand != "" and (merge_dwell <= 0.0 or Time.get_ticks_msec() - _merge_since >= int(merge_dwell * 1000.0) - 20):
			kind = "merge"
			arg = cand
	if kind == "" and edge_snap and win.resizable and size.x > 0.0:
		var p := pointer.clamp(Vector2.ZERO, size)
		var e := float(Tokens.WIN_SNAP_EDGE)
		if p.y <= top_inset + e:
			arg = "max"
		elif p.x <= e:
			arg = "left"
		elif p.x >= size.x - e:
			arg = "right"
		if arg != "":
			kind = "snap"
			rect = snap_rect(arg)
	if kind == "":
		_hide_preview()
		return
	var changed := kind != _preview_kind or arg != _preview_arg
	_preview_kind = kind
	_preview_arg = arg
	_preview.position = rect.position
	_preview.size = rect.size
	_preview_style.bg_color = Color(win.shown_accent(), 0.16)
	_preview_style.border_color = Color(win.shown_accent(), 0.6)
	move_child(_preview, win.get_index())
	_preview.visible = true
	if changed and _animations_on():
		_preview.modulate.a = 0.0
		var t := _preview.create_tween()
		t.tween_property(_preview, "modulate:a", 1.0, Tokens.ANIM_FAST)
		_tweens.append(t)
	else:
		_preview.modulate.a = 1.0


func _hide_preview() -> void:
	_preview_kind = ""
	_preview_arg = ""
	_preview.visible = false


## What a drop would do now: {kind: "" | "snap" | "merge", arg: mode or target id, rect}.
func drag_preview() -> Dictionary:
	return {"kind": _preview_kind, "arg": _preview_arg, "rect": Rect2(_preview.position, _preview.size)}


func _edge_rect(win: ShellWindow, r: Rect2) -> void:
	var p := r.position
	var e := r.end
	p.x = maxf(p.x, 0.0)
	p.y = maxf(p.y, top_inset)
	if size.x > 0.0:
		e.x = minf(e.x, size.x)
	if size.y > 0.0:
		e.y = minf(e.y, size.y)
	var s := (e - p).max(win.min_size)
	win.zoom_mode = ""
	win.size = s
	win.position = _clamp_pos(p, s)


# ---- animation -------------------------------------------------------------------------

func _animations_on() -> bool:
	return not instant and not Tokens.reduce_motion and is_inside_tree()


## Number of window animations still running (bot `anim`).
func running_animations() -> int:
	var live: Array[Tween] = []
	for t in _tweens:
		if t != null and t.is_valid() and t.is_running():
			live.append(t)
	_tweens = live
	return live.size()


## Jumps every running window animation to its end (tests, bot `anim finish`).
func finish_animations() -> void:
	for t in _tweens.duplicate():
		if t != null and t.is_valid():
			t.custom_step(60.0)
	for w: ShellWindow in _windows.values():
		w.finish_fx()
	running_animations()


func _window_tween(win: ShellWindow, duration_ease: int, trans: int = Tween.TRANS_CUBIC) -> Tween:
	_stop_fx(win)
	var t := win.create_tween()
	t.set_parallel(true).set_trans(trans).set_ease(duration_ease)
	win.fx_tween = t
	_tweens.append(t)
	return t


func _stop_fx(win: ShellWindow) -> void:
	if win.fx_tween != null and win.fx_tween.is_valid():
		win.fx_tween.kill()
	win.fx_tween = null
	_reset_fx(win)


func _reset_fx(win: Control) -> void:
	win.scale = Vector2.ONE
	win.pivot_offset = Vector2.ZERO
	win.modulate.a = 1.0


func _anim_open(win: ShellWindow) -> void:
	if not _animations_on():
		return
	var t := _window_tween(win, Tween.EASE_OUT, Tokens.ANIM_WINDOW_OPEN_TRANS)
	win.pivot_offset = win.size * 0.5
	win.scale = Vector2.ONE * Tokens.WIN_OPEN_SCALE
	win.modulate.a = 0.0
	t.tween_property(win, "scale", Vector2.ONE, Tokens.ANIM_WINDOW_OPEN)
	t.tween_property(win, "modulate:a", 1.0, Tokens.ANIM_WINDOW_OPEN * 0.6)
	t.chain().tween_callback(_reset_fx.bind(win))


## Restore: the minimise genie played backwards on the window itself (taller first, then wider).
func _anim_restore(win: ShellWindow, id: String) -> void:
	if not _animations_on():
		return
	var t := _window_tween(win, Tween.EASE_IN_OUT)
	win.pivot_offset = _min_pivot(win, id)
	_genie_step(1.0, win, null)
	t.tween_method(_genie_step.bind(win, null), 1.0, 0.0, Tokens.ANIM_WINDOW_MIN)
	t.chain().tween_callback(_reset_fx.bind(win))


## Genie progress u (0 = window, 1 = at the dock icon) for a node whose pivot is _min_pivot: the
## width reaches the icon by WIN_GENIE_X_END, the height starts shrinking at WIN_GENIE_Y_START, so
## the window gets narrower first, then shorter, travelling into the icon. Fades out at the end;
## a snapshot ghost (mat) also bends with the curved warp.
func _genie_step(u: float, node: Control, mat: ShaderMaterial) -> void:
	if not is_instance_valid(node):
		return
	var fx := _smooth(clampf(u / Tokens.WIN_GENIE_X_END, 0.0, 1.0))
	var fy := _smooth(clampf((u - Tokens.WIN_GENIE_Y_START) / (1.0 - Tokens.WIN_GENIE_Y_START), 0.0, 1.0))
	var s := Tokens.WIN_MIN_SCALE
	node.scale = Vector2(lerpf(1.0, s, fx), lerpf(1.0, s, fy))
	node.modulate.a = 1.0 - clampf((u - Tokens.WIN_GENIE_FADE) / (1.0 - Tokens.WIN_GENIE_FADE), 0.0, 1.0)
	if mat != null:
		mat.set_shader_parameter("genie", sin(PI * u) * Tokens.WIN_GENIE_WARP)


static func _smooth(t: float) -> float:
	return t * t * (3.0 - 2.0 * t)


## Zoom, snap and detach: the window has its new rect already; it is drawn scaled from the old rect
## (fading in from from_alpha).
func _anim_rect(win: ShellWindow, old: Rect2, duration: float = Tokens.ANIM_WINDOW_ZOOM,
		trans: int = Tokens.ANIM_WINDOW_ZOOM_TRANS, from_alpha: float = 1.0) -> void:
	if not _animations_on() or win.size.x <= 0.0 or win.size.y <= 0.0:
		return
	var s := old.size / win.size
	var pivot := Vector2.ZERO
	for axis in [0, 1]:
		if absf(1.0 - s[axis]) < 0.001:
			s[axis] = 1.0
		else:
			pivot[axis] = (old.position[axis] - win.position[axis]) / (1.0 - s[axis])
	if s == Vector2.ONE:
		return
	var t := _window_tween(win, Tween.EASE_OUT, trans)
	win.pivot_offset = pivot
	win.scale = s
	t.tween_property(win, "scale", Vector2.ONE, duration)
	if from_alpha < 1.0:
		win.modulate.a = from_alpha
		t.tween_property(win, "modulate:a", 1.0, duration * 0.6)
	t.chain().tween_callback(_reset_fx.bind(win))


## A picture of the window (or a plain glass card where nothing is rendered, e.g. headless)
## shrinking into the dock icon ("min") or fading out in place ("close").
func _ghost_out(win: ShellWindow, kind: String, id: String) -> void:
	if not _animations_on() or not win.visible:
		return
	var ghost := _ghost_begin(win)
	var t := ghost.create_tween()
	t.set_parallel(true).set_trans(Tokens.ANIM_WINDOW_CLOSE_TRANS)
	_tweens.append(t)
	if kind == "min":
		ghost.pivot_offset = _min_pivot(win, id)
		var mat := ghost.material as ShaderMaterial
		if mat != null:
			mat.set_shader_parameter("target_x", (_min_target(id).x - win.position.x) / maxf(1.0, win.size.x))
		t.tween_method(_genie_step.bind(ghost, mat), 0.0, 1.0, Tokens.ANIM_WINDOW_MIN)
	else:
		ghost.pivot_offset = win.size * 0.5
		t.set_ease(Tween.EASE_IN)
		t.tween_property(ghost, "scale", Vector2.ONE * Tokens.WIN_CLOSE_SCALE, Tokens.ANIM_WINDOW_CLOSE)
		t.tween_property(ghost, "modulate:a", 0.0, Tokens.ANIM_WINDOW_CLOSE)
	t.chain().tween_callback(ghost.queue_free)


## A ghost of `win` (picture, or glass card when nothing is rendered) placed over it, on top.
func _ghost_begin(win: ShellWindow) -> Control:
	var ghost := _make_ghost(win)
	ghost.position = win.position
	ghost.size = win.size
	add_child(ghost)
	return ghost


## Merge: the ghost of the merged window shrinks into its tab (`to`) and fades, then is freed.
func _ghost_into(ghost: Control, from: Rect2, to: Rect2) -> void:
	if not _animations_on() or from.size.x <= 0.0 or from.size.y <= 0.0:
		ghost.queue_free()
		return
	move_child(ghost, get_child_count() - 1)
	ghost.pivot_offset = Vector2.ZERO
	var t := ghost.create_tween()
	t.set_parallel(true).set_trans(Tokens.ANIM_WINDOW_OPEN_TRANS).set_ease(Tween.EASE_OUT)
	_tweens.append(t)
	t.tween_property(ghost, "position", to.position, Tokens.ANIM_WINDOW_MERGE)
	t.tween_property(ghost, "scale", to.size / from.size, Tokens.ANIM_WINDOW_MERGE)
	t.tween_property(ghost, "modulate:a", 0.0, Tokens.ANIM_WINDOW_MERGE).set_trans(Tween.TRANS_CUBIC) \
		.set_ease(Tween.EASE_IN)
	t.chain().tween_callback(ghost.queue_free)


func _make_ghost(win: ShellWindow) -> Control:
	var tex := _snapshot(win)
	if tex != null:
		var tr := TextureRect.new()
		tr.texture = tex
		tr.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		tr.stretch_mode = TextureRect.STRETCH_SCALE
		var mat := ShaderMaterial.new()
		mat.shader = GHOST_SHADER
		mat.set_shader_parameter("rect_size", win.size)
		mat.set_shader_parameter("corner_radius", float(Tokens.WIN_RADIUS))
		tr.material = mat
		tr.name = "fx_ghost"
		tr.set_meta("fx_ghost", true)
		tr.mouse_filter = Control.MOUSE_FILTER_IGNORE
		return tr
	var p := Panel.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Tokens.glass_tint()
	sb.border_color = Tokens.c("border_strong")
	sb.set_border_width_all(Tokens.BORDER_W)
	sb.set_corner_radius_all(Tokens.WIN_RADIUS)
	p.add_theme_stylebox_override("panel", sb)
	p.name = "fx_ghost"
	p.set_meta("fx_ghost", true)
	p.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return p


func _snapshot(win: ShellWindow) -> Texture2D:
	if DisplayServer.get_name() == "headless" or not is_inside_tree():
		return null
	var vp := get_viewport()
	var vtex := vp.get_texture()
	if vtex == null:
		return null
	var img := vtex.get_image()
	if img == null or img.is_empty():
		return null
	var xf := vp.get_final_transform() * win.get_global_transform_with_canvas()
	var r := Rect2i(Rect2(xf.origin, win.size * xf.get_scale())).intersection(Rect2i(Vector2i.ZERO, img.get_size()))
	if r.size.x <= 0 or r.size.y <= 0:
		return null
	return ImageTexture.create_from_image(img.get_region(r))


## Ghosts still animating stay above every window (focus passing on must not cover them).
func _raise_ghosts() -> void:
	for c in get_children():
		if c.has_meta("fx_ghost") and not c.is_queued_for_deletion():
			move_child(c, get_child_count() - 1)


## The ghost of the last minimise or close still animating (tests), or null.
func last_ghost() -> Control:
	for i in range(get_child_count() - 1, -1, -1):
		var c := get_child(i)
		if c.has_meta("fx_ghost") and not c.is_queued_for_deletion():
			return c
	return null


## Pivot that puts the window's centre on the minimise target at WIN_MIN_SCALE.
func _min_pivot(win: Control, id: String) -> Vector2:
	var s := Tokens.WIN_MIN_SCALE
	return (_min_target(id) - win.position - win.size * 0.5 * s) / (1.0 - s)


func _min_target(id: String) -> Vector2:
	if minimize_target.is_valid():
		var v: Variant = minimize_target.call(id)
		if v is Vector2:
			return v
	return Vector2(size.x * 0.5, size.y)


# ---- bot -------------------------------------------------------------------------------

## list | open <id> [title...] | close <id> | focus <id> | min <id> | restore <id> |
## move <id> <x> <y> | resize <id> <w> <h> | drag <id> <dx> <dy> | cycle | state |
## zoom <id> | snap <id> <left|right|max|restore> | merge <a> <b> | detach <id> | tabs [id] |
## anim [finish] | tab_move <id> <index> | fx <id>
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	if words.is_empty():
		return "error: usage: list|open|close|focus|min|restore|move|resize|drag|cycle|state|zoom|snap|merge|detach|tabs|anim|tab_move|fx"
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
		"close", "focus", "min", "restore", "zoom", "detach":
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
				"zoom":
					if not zoom(id):
						return "error: window '%s' is not resizable" % id
					return _record(id) + "\nzoom=" + _mode_text(id)
				"detach":
					if not detach(id):
						return "error: '%s' is not a tab" % id
			return _record(id)
		"snap":
			if words.size() != 3:
				return "error: usage: snap <id> <left|right|max|restore>"
			var id := words[1]
			if not _windows.has(id):
				return "error: no window '%s'" % id
			if not SNAP_MODES.has(words[2]):
				return "error: bad snap mode '%s' (left|right|max|restore)" % words[2]
			if not snap(id, words[2]):
				return "error: window '%s' is not resizable" % id
			return _record(id) + "\nzoom=" + _mode_text(id)
		"merge":
			if words.size() != 3:
				return "error: usage: merge <a> <b>"
			for id in [words[1], words[2]]:
				if not _windows.has(id):
					return "error: no window '%s'" % id
			if words[1] == words[2]:
				return "error: cannot merge '%s' with itself" % words[1]
			if _win(words[1]) == _win(words[2]):
				return "error: '%s' and '%s' are already tabs of one window" % [words[1], words[2]]
			merge(words[1], words[2])
			return _tabs_line(_win(words[1]))
		"tab_move":
			if words.size() != 3:
				return "error: usage: tab_move <id> <index>"
			if not _windows.has(words[1]):
				return "error: no window '%s'" % words[1]
			if not words[2].is_valid_int():
				return "error: bad number '%s'" % words[2]
			if not tab_move(words[1], words[2].to_int()):
				return "error: '%s' is not a tab" % words[1]
			return _tabs_line(_win(words[1]))
		"fx":
			if words.size() != 2:
				return "error: usage: fx <id>"
			if not _windows.has(words[1]):
				return "error: no window '%s'" % words[1]
			var fw := _win(words[1])
			var pr := fw.tab_pill_rect()
			var pill := "-" if pr.size.x <= 0.0 else "%d,%d,%d,%d" % [roundi(pr.position.x), roundi(pr.position.y),
				roundi(pr.size.x), roundi(pr.size.y)]
			return "focus_mix=%.2f\npill=%s\nscale=%.2f,%.2f\nalpha=%.2f\nrunning=%d" % [fw.focus_mix(), pill,
				fw.scale.x, fw.scale.y, fw.modulate.a, running_animations() + fw.running_fx()]
		"tabs":
			if words.size() > 2:
				return "error: usage: tabs [id]"
			if words.size() == 2:
				if not _windows.has(words[1]):
					return "error: no window '%s'" % words[1]
				return _tabs_line(_win(words[1]))
			var lines := PackedStringArray()
			for w in _hosts():
				if w.tab_ids.size() > 1:
					lines.append(_tabs_line(w))
			return "\n".join(lines)
		"anim":
			if words.size() == 2 and words[1] == "finish":
				finish_animations()
			elif words.size() != 1:
				return "error: usage: anim [finish]"
			return "running=%d" % running_animations()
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
					_win(id).drag_by(v)
			return _record(id)
	return "error: unknown wm command '%s'" % cmd


# ---- helpers ---------------------------------------------------------------------------

## The window showing id (its own, or the window holding it as a tab); null when unknown.
## Keeps floating windows above the others (in their own order), whichever window was raised.
func _raise_floating(raised: ShellWindow) -> void:
	for fid: String in _floating:
		var fw := _win(fid)
		if fw != null and fw != raised and fw.get_parent() == self:
			move_child(fw, get_child_count() - 1)


func is_floating(id: String) -> bool:
	return _floating.has(id)


func _win(id: String) -> ShellWindow:
	if not _windows.has(id):
		return null
	return _windows[_group_of.get(id, id)]


## Top-level windows (not merged into another), bottom to top.
func _hosts() -> Array[ShellWindow]:
	var out: Array[ShellWindow] = []
	for child in get_children():
		var win := child as ShellWindow
		if win != null and not win.is_guest and _windows.get(win.win_id) == win:
			out.append(win)
	return out


func _record(id: String) -> String:
	var w := _win(id)
	return "%s|%s|%s|%d,%d,%d,%d|%s" % [id, int(w.visible), int(id == _focused),
		roundi(w.position.x), roundi(w.position.y), roundi(w.size.x), roundi(w.size.y), _windows[id].get_title()]


func _tabs_line(w: ShellWindow) -> String:
	return "%s|%s|%s" % [w.win_id, ",".join(w.tab_ids), w.active_tab]


func _mode_text(id: String) -> String:
	var m := zoom_mode(id)
	return m if m != "" else "-"


func _visible_count() -> int:
	var n := 0
	for w in _hosts():
		if w.visible:
			n += 1
	return n


func _focus_top_visible() -> void:
	var hosts := _hosts()
	for i in range(hosts.size() - 1, -1, -1):
		if hosts[i].visible:
			focus(hosts[i].active_tab)
			return


func _clamp_pos(pos: Vector2, win_size: Vector2) -> Vector2:
	var p := pos
	if size.x > 0.0:
		p.x = clampf(p.x, 0.0, maxf(0.0, size.x - win_size.x))
	if size.y > 0.0:
		p.y = clampf(p.y, top_inset, maxf(top_inset, size.y - win_size.y))
	return p


## A new window must not open with its bottom under the dock (playtest s2 #14: the Browser's
## status line was hidden): lift it into the work area (zoom_area), shrinking it only when it is
## taller than the area. Dragging a window over the dock later stays allowed, as on macOS.
func _fit_above_dock(win: ShellWindow) -> void:
	if size.y <= 0.0 or bottom_inset <= 0.0:
		return
	var area := zoom_area()
	var bottom := area.end.y
	if win.position.y + win.size.y <= bottom:
		return
	var h := minf(win.size.y, maxf(win.min_size.y, bottom - top_inset))
	win.size = Vector2(win.size.x, h)
	win.position = Vector2(win.position.x, maxf(top_inset, bottom - h))


func _fit_size(win: ShellWindow, at: Vector2, new_size: Vector2) -> Vector2:
	var min_s: Vector2 = win.min_size
	var s := new_size.max(min_s)
	if size.x > 0.0:
		s.x = minf(s.x, maxf(min_s.x, size.x - at.x))
	if size.y > 0.0:
		s.y = minf(s.y, maxf(min_s.y, size.y - at.y))
	return s


func _set_rect(win: ShellWindow, r: Rect2, animate: bool) -> void:
	var old := Rect2(win.position, win.size)
	var p := _clamp_pos(r.position, r.size.max(win.min_size))
	win.size = _fit_size(win, p, r.size)
	win.position = _clamp_pos(p, win.size)
	if animate:
		_anim_rect(win, old)


## Keeps windows below a bar drawn over the top of the manager (the desktop's menu bar), so title
## bars stay clickable. The desktop updates it whenever the menu bar resizes.
func set_top_inset(px: float) -> void:
	top_inset = maxf(0.0, px)
	for w in _hosts():
		w.position = _clamp_pos(w.position, w.size)
	_reapply_zoom()


## Space at the bottom that zoom and snap leave free (the dock). The desktop keeps it current.
func set_bottom_inset(px: float) -> void:
	bottom_inset = maxf(0.0, px)
	_reapply_zoom()


func _reapply_zoom() -> void:
	for w in _hosts():
		if w.zoom_mode != "":
			_set_rect(w, snap_rect(w.zoom_mode), false)


func _accent_from(v: Variant) -> Color:
	if v is Color:
		return v
	var s := str(v)
	if Tokens.ACCENTS.has(s):
		return Tokens.accent(s)
	if Color.html_is_valid(s):
		return Color.html(s)
	return Tokens.ACCENT_DEFAULT
