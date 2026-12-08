# ReImagined (Godot shell): macOS-like windows: traffic lights, zoom, edge snapping, edge resize,
# window animations and tabs (docs/reimagined/GODOT_SHELL.md, Window manager).
extends GdUnitTestSuite

const Tokens := preload("res://shell/theme/tokens.gd")
const WindowManager := preload("res://shell/wm/window_manager.gd")
const Desktop := preload("res://shell/desktop.gd")

const TOP := 30.0
const BOTTOM := 90.0

var wm: Control


func before_test() -> void:
	Tokens.reduce_motion = false
	wm = WindowManager.new()
	get_tree().root.add_child(wm)
	wm.set_anchors_preset(Control.PRESET_TOP_LEFT)
	wm.position = Vector2.ZERO
	wm.size = Vector2(1440, 900)
	wm.set_top_inset(TOP)
	wm.set_bottom_inset(BOTTOM)


func after_test() -> void:
	Tokens.reduce_motion = false
	wm.get_parent().remove_child(wm)
	wm.free()
	wm = null


func _press(target: Control, pressed: bool, at := Vector2(200, 10), double := false) -> void:
	var ev := InputEventMouseButton.new()
	ev.button_index = MOUSE_BUTTON_LEFT
	ev.pressed = pressed
	ev.position = at
	ev.double_click = double
	if pressed:
		ev.button_mask = MOUSE_BUTTON_MASK_LEFT
	target.gui_input.emit(ev)


func _motion(target: Control, rel: Vector2) -> void:
	var ev := InputEventMouseMotion.new()
	ev.relative = rel
	ev.button_mask = MOUSE_BUTTON_MASK_LEFT
	target.gui_input.emit(ev)


## Press at `at` (local to target), move by each step, release.
func _drag(target: Control, steps: Array[Vector2], at := Vector2(200, 10)) -> void:
	_press(target, true, at)
	for s in steps:
		_motion(target, s)
	_press(target, false, at)


func _rect(id: String) -> Rect2:
	var w: Control = wm.window(id)
	return Rect2(w.position, w.size)


func _zoom_rect() -> Rect2:
	var g := float(Tokens.WIN_SNAP_GAP)
	return Rect2(g, TOP + g, 1440 - g * 2, 900 - TOP - BOTTOM - g * 2)


# ---- look --------------------------------------------------------------------------------

func test_traffic_lights_left_with_names_and_actions() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(500, 300)})
	var bar: Control = a.get_node("title_bar")
	var close: Button = bar.get_node("btn_close")
	var mini: Button = bar.get_node("btn_min")
	var zoom: Button = bar.get_node("btn_zoom")
	assert_float(close.position.x).is_less(mini.position.x)
	assert_float(mini.position.x).is_less(zoom.position.x)
	assert_float(zoom.position.x + zoom.size.x).is_less(a.size.x * 0.25)
	for b: Button in [close, mini, zoom]:
		assert_str(b.tooltip_text).is_not_empty()
		assert_int(b.focus_mode).is_equal(Control.FOCUS_ALL)
	assert_str(close.tooltip_text).is_equal("Close")
	assert_str(zoom.tooltip_text).is_equal("Zoom")
	var title: Label = bar.get_node("title")
	assert_int(title.horizontal_alignment).is_equal(HORIZONTAL_ALIGNMENT_CENTER)
	zoom.pressed.emit()
	assert_bool(wm.is_zoomed("a")).is_true()
	zoom.pressed.emit()
	assert_bool(wm.is_zoomed("a")).is_false()
	assert_object(_rect("a")).is_equal(Rect2(100, 100, 500, 300))
	mini.pressed.emit()
	assert_bool(a.visible).is_false()
	wm.restore("a")
	close.pressed.emit()
	assert_object(wm.window("a")).is_null()


func test_unfocused_window_is_quieter() -> void:
	var a: Control = wm.open("a", "A")
	wm.open("b", "B")
	assert_bool(a.is_focused).is_false()
	var title: Label = a.get_node("title_bar/title")
	assert_object(title.get_theme_color("font_color")).is_equal(Tokens.text_dim())
	wm.focus("a")
	assert_object(title.get_theme_color("font_color")).is_equal(Tokens.text())
	assert_object(a.shown_accent()).is_equal(Tokens.ACCENT_DEFAULT)


func test_hover_shows_glyphs_on_the_whole_group() -> void:
	var a: Control = wm.open("a", "A")
	assert_bool(a.lights_hovered()).is_false()
	(a.get_node("title_bar/btn_min") as Button).mouse_entered.emit()
	assert_bool(a.lights_hovered()).is_true()
	(a.get_node("title_bar/btn_min") as Button).mouse_exited.emit()
	assert_bool(a.lights_hovered()).is_false()


func test_not_resizable_disables_zoom_and_edges() -> void:
	var a: Control = wm.open("a", "A", null, {"resizable": false})
	assert_bool((a.get_node("title_bar/btn_zoom") as Button).disabled).is_true()
	assert_bool(a.get_node("edge_left").visible).is_false()
	assert_bool(wm.zoom("a")).is_false()
	assert_bool(wm.snap("a", "left")).is_false()
	assert_str(wm.bot("zoom a")).is_equal("error: window 'a' is not resizable")


# ---- zoom and snap -------------------------------------------------------------------------

func test_double_click_title_zooms_and_restores() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(300, 200), "size": Vector2(400, 300)})
	var bar: Control = a.get_node("title_bar")
	_press(bar, true, Vector2(200, 10), true)
	_press(bar, false)
	assert_bool(wm.is_zoomed("a")).is_true()
	assert_object(_rect("a")).is_equal(_zoom_rect())
	_press(bar, true, Vector2(200, 10), true)
	_press(bar, false)
	assert_bool(wm.is_zoomed("a")).is_false()
	assert_object(_rect("a")).is_equal(Rect2(300, 200, 400, 300))


func test_snap_left_right_max_restore_api() -> void:
	wm.open("a", "A", null, {"pos": Vector2(300, 200), "size": Vector2(400, 300)})
	var z := _zoom_rect()
	var half := (z.size.x - Tokens.WIN_SNAP_GAP) * 0.5
	assert_bool(wm.snap("a", "left")).is_true()
	assert_object(_rect("a")).is_equal(Rect2(z.position, Vector2(half, z.size.y)))
	assert_str(wm.zoom_mode("a")).is_equal("left")
	assert_bool(wm.snap("a", "right")).is_true()
	assert_object(_rect("a")).is_equal(Rect2(Vector2(z.end.x - half, z.position.y), Vector2(half, z.size.y)))
	assert_bool(wm.snap("a", "max")).is_true()
	assert_object(_rect("a")).is_equal(z)
	assert_bool(wm.snap("a", "restore")).is_true()
	assert_object(_rect("a")).is_equal(Rect2(300, 200, 400, 300))
	assert_bool(wm.snap("a", "restore")).is_true()
	assert_bool(wm.snap("a", "sideways")).is_false()
	assert_bool(wm.snap("zz", "left")).is_false()
	assert_bool(wm.zoom("zz")).is_false()


func test_drag_to_edges_snaps_with_preview() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(300, 200), "size": Vector2(400, 300)})
	var bar: Control = a.get_node("title_bar")
	# Pointer starts at (500, 210): left edge.
	_press(bar, true)
	_motion(bar, Vector2(-600, 0))
	var pv: Dictionary = wm.drag_preview()
	assert_str(pv["kind"]).is_equal("snap")
	assert_str(pv["arg"]).is_equal("left")
	assert_bool(wm.get_node("snap_preview").visible).is_true()
	assert_object(pv["rect"]).is_equal(wm.snap_rect("left"))
	_press(bar, false)
	assert_bool(wm.get_node("snap_preview").visible).is_false()
	assert_str(wm.zoom_mode("a")).is_equal("left")
	assert_object(_rect("a")).is_equal(wm.snap_rect("left"))
	# Dragging a snapped window out restores its size under the cursor.
	_drag(bar, [Vector2(400, 100)], Vector2(100, 10))
	assert_str(wm.zoom_mode("a")).is_equal("")
	assert_vector(a.size).is_equal(Vector2(400, 300))
	# Right edge.
	_drag(bar, [Vector2(2000, 0)])
	assert_str(wm.zoom_mode("a")).is_equal("right")
	wm.snap("a", "restore")
	# Top edge maximises.
	wm.move("a", Vector2(300, 300))
	_drag(bar, [Vector2(0, -400)])
	assert_str(wm.zoom_mode("a")).is_equal("max")
	assert_object(_rect("a")).is_equal(_zoom_rect())
	# A drag away from the edges does not snap.
	wm.snap("a", "restore")
	wm.move("a", Vector2(300, 300))
	_drag(bar, [Vector2(50, 50)])
	assert_str(wm.zoom_mode("a")).is_equal("")
	assert_vector(a.position).is_equal(Vector2(350, 350))


func test_zoom_area_respects_menu_bar_and_dock() -> void:
	var desk: Control = Desktop.new()
	desk.settings_path = "user://test_shell_windows_settings.json"
	desk.size = Vector2(1440, 900)
	add_child(desk)
	await get_tree().process_frame
	desk.wm.instant = true
	desk.open_app("mail")
	assert_bool(desk.wm.zoom("mail")).is_true()
	var r: Rect2 = Rect2(desk.wm.window("mail").position, desk.wm.window("mail").size)
	var menu_bottom: float = desk.menu_bar.position.y + desk.menu_bar.size.y
	assert_float(r.position.y).is_greater_equal(menu_bottom)
	assert_float(r.end.y).is_less_equal(desk.dock.position.y)
	assert_float(desk.dock.position.y - r.end.y).is_less_equal(float(Tokens.WIN_SNAP_GAP) + 0.5)
	# Minimise target: the app's dock button.
	var b: Control = desk.dock.get_button("mail")
	var want: Vector2 = b.get_global_rect().get_center() - desk.wm.get_global_rect().position
	assert_vector(desk.wm._min_target("mail")).is_equal(want)
	assert_vector(desk.wm._min_target("no_such_app")).is_equal(Vector2(desk.wm.size.x * 0.5, desk.wm.size.y))
	desk.free()
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://test_shell_windows_settings.json"))


func test_zoomed_window_follows_inset_changes() -> void:
	wm.open("a", "A")
	wm.zoom("a")
	wm.set_bottom_inset(200)
	assert_float(_rect("a").end.y).is_equal(900.0 - 200.0 - Tokens.WIN_SNAP_GAP)


# ---- resize from every edge ----------------------------------------------------------------

func test_resize_from_left_and_top_edges_and_corners() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(300, 200), "size": Vector2(400, 300)})
	_drag(a.get_node("edge_left"), [Vector2(-50, 0)], Vector2(2, 50))
	assert_object(_rect("a")).is_equal(Rect2(250, 200, 450, 300))
	_drag(a.get_node("edge_top"), [Vector2(0, 40)], Vector2(50, 2))
	assert_object(_rect("a")).is_equal(Rect2(250, 240, 450, 260))
	_drag(a.get_node("edge_right"), [Vector2(30, 0)], Vector2(2, 50))
	_drag(a.get_node("edge_bottom"), [Vector2(0, 20)], Vector2(50, 2))
	assert_object(_rect("a")).is_equal(Rect2(250, 240, 480, 280))
	_drag(a.get_node("corner_tl"), [Vector2(-10, -10)], Vector2(2, 2))
	assert_object(_rect("a")).is_equal(Rect2(240, 230, 490, 290))
	# The right edge stays put when the left edge hits the min size.
	_drag(a.get_node("edge_left"), [Vector2(9999, 0)], Vector2(2, 50))
	assert_float(a.size.x).is_equal(Tokens.WINDOW_MIN.x)
	assert_float(a.position.x + a.size.x).is_equal(730.0)
	# The top edge stops at the menu bar.
	_drag(a.get_node("edge_top"), [Vector2(0, -9999)], Vector2(50, 2))
	assert_float(a.position.y).is_equal(TOP)
	assert_float(a.position.y + a.size.y).is_equal(520.0)
	for n in ["edge_left", "edge_right", "edge_top", "edge_bottom", "corner_tl", "corner_tr", "corner_bl", "grip"]:
		assert_int((a.get_node(n) as Control).mouse_default_cursor_shape).is_not_equal(Control.CURSOR_ARROW)


# ---- animations --------------------------------------------------------------------------

func test_minimise_state_is_immediate_and_ghost_ends_at_target() -> void:
	var target := Vector2(700, 860)
	wm.minimize_target = func(_id: String) -> Variant: return target
	wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(400, 300)})
	wm.finish_animations()
	wm.minimize("a")
	assert_bool(wm.window("a").visible).is_false()
	assert_str(wm.focused()).is_equal("")
	assert_str(wm.bot("list")).starts_with("a|0|0|100,100,400,300|")
	var ghost: Control = wm.last_ghost()
	assert_object(ghost).is_not_null()
	assert_int(wm.running_animations()).is_greater(0)
	wm.finish_animations()
	assert_int(wm.running_animations()).is_equal(0)
	assert_float(ghost.scale.x).is_equal_approx(Tokens.WIN_MIN_SCALE, 0.001)
	assert_float(ghost.modulate.a).is_equal_approx(0.0, 0.001)
	var centre := ghost.get_global_rect().get_center()
	assert_float(centre.distance_to(target)).is_less(400.0 * Tokens.WIN_MIN_SCALE)
	# Restore: visible at once, drawn growing out of the target, ends at full size.
	wm.restore("a")
	assert_bool(wm.window("a").visible).is_true()
	assert_str(wm.focused()).is_equal("a")
	assert_float(wm.window("a").scale.x).is_less(1.0)
	wm.finish_animations()
	assert_vector(wm.window("a").scale).is_equal(Vector2.ONE)
	assert_float(wm.window("a").modulate.a).is_equal(1.0)


func test_open_and_close_animate_but_state_is_immediate() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(400, 300)})
	assert_str(wm.focused()).is_equal("a")
	assert_vector(a.position).is_equal(Vector2(100, 100))
	assert_float(a.scale.x).is_equal_approx(Tokens.WIN_OPEN_SCALE, 0.001)
	assert_str(wm.bot("anim")).is_equal("running=1")
	assert_str(wm.bot("anim finish")).is_equal("running=0")
	assert_vector(a.scale).is_equal(Vector2.ONE)
	wm.close("a")
	assert_object(wm.window("a")).is_null()
	assert_array(Array(wm.ids())).is_empty()
	var ghost: Control = wm.last_ghost()
	assert_object(ghost).is_not_null()
	wm.finish_animations()
	assert_float(ghost.modulate.a).is_equal_approx(0.0, 0.001)
	# Reopening while the ghost fades keeps the stable node name.
	var again: Control = wm.open("a", "A")
	assert_str(String(again.name)).is_equal("win_a")


func test_reduce_motion_and_instant_skip_tweens() -> void:
	Tokens.reduce_motion = true
	var a: Control = wm.open("a", "A")
	assert_vector(a.scale).is_equal(Vector2.ONE)
	wm.minimize("a")
	wm.restore("a")
	wm.zoom("a")
	wm.close("a")
	assert_int(wm.running_animations()).is_equal(0)
	assert_object(wm.last_ghost()).is_null()
	Tokens.reduce_motion = false
	wm.instant = true
	var b: Control = wm.open("b", "B")
	wm.zoom("b")
	wm.minimize("b")
	assert_vector(b.scale).is_equal(Vector2.ONE)
	assert_int(wm.running_animations()).is_equal(0)
	assert_object(wm.last_ghost()).is_null()


func test_zoom_animates_visual_only() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(300, 200), "size": Vector2(400, 300)})
	wm.finish_animations()
	wm.zoom("a")
	assert_object(_rect("a")).is_equal(_zoom_rect())
	# Drawn starting at the old rect.
	var vis := a.get_global_rect()
	assert_float(vis.position.distance_to(Vector2(300, 200))).is_less(1.0)
	assert_float(vis.size.distance_to(Vector2(400, 300))).is_less(1.0)
	wm.finish_animations()
	assert_object(a.get_global_rect()).is_equal(_zoom_rect())


# ---- tabs --------------------------------------------------------------------------------

func _labelled(text: String) -> Label:
	var l := Label.new()
	l.name = "label_" + text
	l.text = text
	return l


func test_merge_switch_focus_and_detach() -> void:
	wm.instant = true
	var a: Control = wm.open("a", "Alpha", _labelled("a"), {"pos": Vector2(100, 100), "size": Vector2(500, 400), "accent": "mail"})
	var b: Control = wm.open("b", "Beta", _labelled("b"), {"pos": Vector2(700, 300), "accent": "network"})
	wm.open("c", "Gamma", _labelled("c"))
	assert_bool(wm.merge("a", "b")).is_true()
	assert_object(wm.window("b")).is_same(a)
	assert_bool(b.visible).is_false()
	assert_str(wm.focused()).is_equal("b")
	assert_array(Array(wm.tabs_of("a"))).is_equal(["a", "b"])
	assert_object(_rect("b")).is_equal(Rect2(100, 100, 500, 400))
	assert_object(a.find_child("tab_a", true, false)).is_not_null()
	assert_object(a.find_child("tab_b", true, false)).is_not_null()
	assert_bool(a.get_node("tab_strip").visible).is_true()
	assert_str(a.shown_title()).is_equal("Beta")
	assert_object(a.shown_accent()).is_equal(Tokens.accent("network"))
	# Pages: b's content shows, a's is hidden; content_of finds each.
	assert_object(wm.content_of("b").get_node("label_b")).is_not_null()
	assert_object(wm.content_of("a").get_node("label_a")).is_not_null()
	assert_bool(wm.content_of("b").is_visible_in_tree()).is_true()
	assert_bool(wm.content_of("a").is_visible_in_tree()).is_false()
	# Order and list: tabs share the window's rect and place.
	assert_array(Array(wm.ids())).is_equal(["c", "a", "b"])
	assert_str(wm.bot("list")).contains("a|1|0|100,100,500,400|Alpha\nb|1|1|100,100,500,400|Beta")
	assert_str(wm.bot("tabs")).is_equal("a|a,b|b")
	# Clicking a tab switches content; focus(id) selects the tab.
	(a.find_child("tab_a", true, false) as Button).pressed.emit()
	assert_str(wm.focused()).is_equal("a")
	assert_bool(wm.content_of("a").is_visible_in_tree()).is_true()
	wm.focus("c")
	wm.focus("b")
	assert_str(wm.focused()).is_equal("b")
	assert_str(a.active_tab).is_equal("b")
	assert_int(a.get_index()).is_equal(wm.get_child_count() - 1)
	# Minimise and restore act on the whole window.
	wm.minimize("a")
	assert_bool(a.visible).is_false()
	assert_str(wm.focused()).is_equal("c")
	wm.restore("b")
	assert_str(wm.focused()).is_equal("b")
	# Detach: b gets its own window back, offset from the group.
	assert_bool(wm.detach("b")).is_true()
	assert_object(wm.window("b")).is_same(b)
	assert_bool(b.visible).is_true()
	assert_str(wm.focused()).is_equal("b")
	assert_array(Array(wm.tabs_of("a"))).is_equal(["a"])
	assert_bool(a.get_node("tab_strip").visible).is_false()
	assert_object(b.get_node("content/label_b")).is_not_null()
	assert_object(a.get_node("content/label_a")).is_not_null()
	assert_str(a.shown_title()).is_equal("Alpha")
	assert_vector(b.position).is_equal(Vector2(100 + Tokens.TITLE_BAR_H, 100 + Tokens.TITLE_BAR_H))
	assert_bool(wm.detach("b")).is_false()
	assert_bool(wm.merge("a", "a")).is_false()
	assert_bool(wm.merge("a", "zz")).is_false()


func test_detach_or_close_the_host_tab_keeps_the_others() -> void:
	wm.instant = true
	var a: Control = wm.open("a", "A", _labelled("a"), {"pos": Vector2(100, 100), "size": Vector2(500, 400)})
	wm.open("b", "B", _labelled("b"))
	wm.open("c", "C", _labelled("c"))
	wm.merge("a", "b")
	wm.merge("a", "c")
	assert_array(Array(wm.tabs_of("c"))).is_equal(["a", "b", "c"])
	assert_bool(wm.detach("a")).is_true()
	var host: Control = wm.window("b")
	assert_object(wm.window("c")).is_same(host)
	assert_object(_rect("b")).is_equal(Rect2(100, 100, 500, 400))
	assert_array(Array(wm.tabs_of("b"))).is_equal(["b", "c"])
	assert_object(wm.window("a")).is_same(a)
	assert_str(wm.focused()).is_equal("a")
	# Closing a tab closes only that app.
	wm.focus("c")
	assert_bool(wm.close("c")).is_true()
	assert_object(wm.window("c")).is_null()
	assert_array(Array(wm.tabs_of("b"))).is_equal(["b"])
	assert_str(wm.focused()).is_equal("b")
	assert_object(host.get_node("content/label_b")).is_not_null()
	# The red button on a tabbed window closes the active tab.
	wm.merge("a", "b")
	(a.get_node("title_bar/btn_close") as Button).pressed.emit()
	assert_object(wm.window("b")).is_null()
	assert_array(Array(wm.ids())).is_equal(["a"])


func test_drag_title_onto_title_merges() -> void:
	wm.instant = true
	# Passing over a title bar does not merge; resting there for merge_dwell does.
	var a0: Control = wm.open("p", "P", null, {"pos": Vector2(900, 100), "size": Vector2(300, 200)})
	var q: Control = wm.open("q", "Q", null, {"pos": Vector2(900, 600), "size": Vector2(300, 200)})
	_drag(q.get_node("title_bar"), [Vector2(0, -495)])
	assert_object(wm.window("q")).is_same(q)
	assert_array(Array(wm.tabs_of("p"))).is_equal(["p"])
	assert_object(a0).is_not_null()
	wm.close("p")
	wm.close("q")
	wm.merge_dwell = 0.0
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(500, 300)})
	var b: Control = wm.open("b", "B", null, {"pos": Vector2(700, 500), "size": Vector2(400, 300)})
	# Pointer from (900, 510) to (300, 115): on a's title bar.
	_press(b.get_node("title_bar"), true)
	_motion(b.get_node("title_bar"), Vector2(-600, -395))
	assert_str(wm.drag_preview()["kind"]).is_equal("merge")
	assert_str(wm.drag_preview()["arg"]).is_equal("a")
	_press(b.get_node("title_bar"), false)
	assert_object(wm.window("b")).is_same(a)
	assert_str(wm.focused()).is_equal("b")
	# Dragging the tab out of the strip detaches it under the pointer.
	var tab: Button = a.find_child("tab_b", true, false)
	_press(tab, true, Vector2(10, 10))
	_motion(tab, Vector2(0, Tokens.WIN_DETACH_DIST + 40))
	assert_object(wm.window("b")).is_same(b)
	assert_array(Array(wm.tabs_of("a"))).is_equal(["a"])


func test_bot_commands_and_errors() -> void:
	wm.instant = true
	wm.open("a", "A", null, {"pos": Vector2(300, 200), "size": Vector2(400, 300)})
	wm.open("b", "B")
	var z := _zoom_rect()
	assert_str(wm.bot("zoom a")).is_equal("a|1|0|%d,%d,%d,%d|A\nzoom=max" % [z.position.x, z.position.y, z.size.x, z.size.y])
	assert_str(wm.bot("zoom a")).is_equal("a|1|0|300,200,400,300|A\nzoom=-")
	assert_str(wm.bot("snap a left")).ends_with("\nzoom=left")
	assert_str(wm.bot("snap a restore")).is_equal("a|1|0|300,200,400,300|A\nzoom=-")
	assert_str(wm.bot("snap a up")).is_equal("error: bad snap mode 'up' (left|right|max|restore)")
	assert_str(wm.bot("snap a")).starts_with("error: usage: ")
	assert_str(wm.bot("snap zz left")).is_equal("error: no window 'zz'")
	assert_str(wm.bot("zoom zz")).is_equal("error: no window 'zz'")
	assert_str(wm.bot("tabs")).is_equal("")
	assert_str(wm.bot("tabs a")).is_equal("a|a|a")
	assert_str(wm.bot("merge a b")).is_equal("a|a,b|b")
	assert_str(wm.bot("merge a b")).is_equal("error: 'a' and 'b' are already tabs of one window")
	assert_str(wm.bot("merge a a")).is_equal("error: cannot merge 'a' with itself")
	assert_str(wm.bot("merge a zz")).is_equal("error: no window 'zz'")
	assert_str(wm.bot("merge a")).starts_with("error: usage: ")
	assert_str(wm.bot("tabs b")).is_equal("a|a,b|b")
	assert_str(wm.bot("tabs")).is_equal("a|a,b|b")
	assert_str(wm.bot("detach b")).starts_with("b|1|1|")
	assert_str(wm.bot("detach b")).is_equal("error: 'b' is not a tab")
	assert_str(wm.bot("detach zz")).is_equal("error: no window 'zz'")
	assert_str(wm.bot("tabs zz")).is_equal("error: no window 'zz'")
	assert_str(wm.bot("anim")).is_equal("running=0")
	assert_str(wm.bot("anim bogus")).starts_with("error: usage: ")
	# Existing replies keep their format.
	assert_str(wm.bot("state")).is_equal("count=2\nfocused=b\norder=a,b")


func test_window_chrome_follows_the_palette() -> void:
	var a: Control = wm.open("a", "A")
	var title: Label = a.get_node("title_bar/title")
	var was := Tokens.theme_name
	for t in ["light", "dark"]:
		Tokens.set_theme(t)
		a.notification(Control.NOTIFICATION_THEME_CHANGED)
		assert_object(title.get_theme_color("font_color")).is_equal(Tokens.text())
	Tokens.set_theme(was)


# ---- motion polish: easing, genie, focus crossfade, shadow, tab pill, reorder ---------------

func _last_tween() -> Tween:
	return wm._tweens.back()


func test_open_eases_out_without_overshoot() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(400, 300)})
	var t: Tween = a.fx_tween
	assert_object(t).is_not_null()
	var prev := a.scale.x
	var steps := 12
	var third_done := 0.0
	for i in steps:
		t.custom_step(Tokens.ANIM_WINDOW_OPEN / steps)
		if not t.is_valid() or not t.is_running():
			break
		assert_float(a.scale.x).is_greater_equal(prev)
		assert_float(a.scale.x).is_less_equal(1.0)
		prev = a.scale.x
		if i == steps / 3 - 1:
			third_done = (a.scale.x - Tokens.WIN_OPEN_SCALE) / (1.0 - Tokens.WIN_OPEN_SCALE)
	# Ease-out quint: most of the way there after a third of the time.
	assert_float(third_done).is_greater(0.7)
	wm.finish_animations()
	assert_vector(a.scale).is_equal(Vector2.ONE)
	# Closing is quicker than opening.
	assert_float(Tokens.ANIM_WINDOW_CLOSE).is_less(Tokens.ANIM_WINDOW_OPEN)


func test_minimise_genie_narrows_first_then_shortens() -> void:
	var target := Vector2(1000, 860)
	wm.minimize_target = func(_id: String) -> Variant: return target
	wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(400, 300)})
	wm.finish_animations()
	wm.minimize("a")
	var ghost: Control = wm.last_ghost()
	var t := _last_tween()
	t.custom_step(Tokens.ANIM_WINDOW_MIN * 0.35)
	# Narrower than it is short, and already moving towards the icon.
	assert_float(ghost.scale.x).is_less(ghost.scale.y)
	assert_float(ghost.scale.y).is_less_equal(1.0)
	assert_float(ghost.get_global_rect().get_center().x).is_greater(300.0)
	wm.finish_animations()
	assert_float(ghost.scale.x).is_equal_approx(Tokens.WIN_MIN_SCALE, 0.001)
	assert_float(ghost.scale.y).is_equal_approx(Tokens.WIN_MIN_SCALE, 0.001)
	assert_float(ghost.get_global_rect().get_center().distance_to(target)).is_less(2.0)
	# Restore plays it backwards: taller first, then wider.
	var a: Control = wm.window("a")
	wm.restore("a")
	assert_vector(a.scale).is_equal(Vector2.ONE * Tokens.WIN_MIN_SCALE)
	a.fx_tween.custom_step(Tokens.ANIM_WINDOW_MIN * 0.5)
	assert_float(a.scale.y).is_greater(a.scale.x)
	wm.finish_animations()
	assert_vector(a.scale).is_equal(Vector2.ONE)
	assert_vector(a.position).is_equal(Vector2(100, 100))


func test_focus_change_crossfades_shadow_tint_and_lights() -> void:
	var a: Control = wm.open("a", "A")
	var b: Control = wm.open("b", "B")
	wm.finish_animations()
	assert_float(b.focus_mix()).is_equal(1.0)
	assert_float(a.focus_mix()).is_equal(0.0)
	wm.focus("a")
	# State and palette colours switch at once; the shadow, tint and lights fade.
	assert_bool(a.is_focused).is_true()
	assert_object((a.get_node("title_bar/title") as Label).get_theme_color("font_color")).is_equal(Tokens.text())
	assert_float(a.focus_mix()).is_less(1.0)
	assert_float(b.focus_mix()).is_greater(0.0)
	assert_str(wm.bot("fx a")).contains("focus_mix=0.00")
	wm.finish_animations()
	assert_float(a.focus_mix()).is_equal(1.0)
	assert_float(b.focus_mix()).is_equal(0.0)
	assert_str(wm.bot("fx a")).starts_with("focus_mix=1.00\npill=-\nscale=1.00,1.00\nalpha=1.00\nrunning=0")
	var mat := (a.get_node("shadow") as ColorRect).material as ShaderMaterial
	assert_float(mat.get_shader_parameter("sigma")).is_equal_approx(Tokens.WIN_SHADOW_SIGMA, 0.001)
	# Reduce motion: no crossfade.
	Tokens.reduce_motion = true
	wm.focus("b")
	assert_float(b.focus_mix()).is_equal(1.0)
	assert_float(a.focus_mix()).is_equal(0.0)
	assert_str(wm.bot("fx zz")).is_equal("error: no window 'zz'")
	assert_str(wm.bot("fx")).starts_with("error: usage: ")


func test_shadow_is_layered_soft_and_lighter_when_inactive() -> void:
	var a: Control = wm.open("a", "A")
	var b: Control = wm.open("b", "B")
	wm.finish_animations()
	var was := Tokens.theme_name
	for th in ["light", "dark"]:
		Tokens.set_theme(th)
		a.notification(Control.NOTIFICATION_THEME_CHANGED)
		b.notification(Control.NOTIFICATION_THEME_CHANGED)
		var on := (b.get_node("shadow") as ColorRect).material as ShaderMaterial
		var off := (a.get_node("shadow") as ColorRect).material as ShaderMaterial
		var on_c: Color = on.get_shader_parameter("shadow_color")
		var off_c: Color = off.get_shader_parameter("shadow_color")
		assert_float(on_c.a).is_greater(off_c.a)
		assert_float(on_c.a).is_less(0.7)     # never a heavy black blob
		assert_float(on.get_shader_parameter("sigma")).is_greater(off.get_shader_parameter("sigma"))
		assert_float(on.get_shader_parameter("contact_sigma")).is_less(on.get_shader_parameter("sigma") * 0.25)
		assert_float(on.get_shader_parameter("contact_alpha")).is_greater(off.get_shader_parameter("contact_alpha"))
	Tokens.set_theme(was)
	# The shadow rect reaches past the blur, so the falloff is never cut off.
	var sh: ColorRect = b.get_node("shadow")
	assert_float(-sh.position.y).is_greater_equal(Tokens.WIN_SHADOW_SIGMA * 3.0 + Tokens.WIN_SHADOW_DROP)
	var frame := (b.get_node("frame") as Panel).get_theme_stylebox("panel") as StyleBoxFlat
	assert_int(frame.shadow_size).is_equal(0)


func test_tabs_equal_width_pill_slides_and_page_fades() -> void:
	var a: Control = wm.open("a", "A", _labelled("a"), {"pos": Vector2(100, 100), "size": Vector2(600, 400)})
	wm.open("b", "B", _labelled("b"))
	wm.open("c", "C", _labelled("c"))
	wm.merge("a", "b")
	wm.merge("a", "c")
	wm.finish_animations()
	# Equal widths that fill the strip.
	var ra: Rect2 = a.tab_slot_rect("a")
	var rc: Rect2 = a.tab_slot_rect("c")
	assert_float(ra.size.x).is_equal_approx(a.tab_slot_rect("b").size.x, 0.01)
	assert_float(rc.end.x).is_equal_approx(600.0 - Tokens.SPACE_S, 0.01)
	assert_float(ra.position.x).is_equal_approx(float(Tokens.SPACE_S), 0.01)
	assert_object(a.tab_pill_rect()).is_equal(rc)
	(a.find_child("tab_a", true, false) as Button).pressed.emit()
	assert_str(wm.focused()).is_equal("a")
	assert_bool(wm.content_of("a").visible).is_true()
	assert_bool(wm.content_of("c").visible).is_false()
	assert_float(wm.content_of("a").modulate.a).is_less(1.0)
	assert_object(a.tab_pill_rect()).is_equal(rc)        # starts where it was, then slides
	assert_int(a.running_fx()).is_greater(0)
	for t: Tween in a._tab_tweens:
		t.custom_step(Tokens.ANIM_WINDOW_TAB * 0.25)
	var mid: float = a.tab_pill_rect().position.x
	assert_float(mid).is_less(rc.position.x)
	assert_float(mid).is_greater(ra.position.x)
	wm.finish_animations()
	assert_object(a.tab_pill_rect()).is_equal(ra)
	assert_float(wm.content_of("a").modulate.a).is_equal(1.0)
	assert_str(wm.bot("fx a")).contains("pill=%d,%d,%d,%d" % [roundi(ra.position.x), roundi(ra.position.y),
		roundi(ra.size.x), roundi(ra.size.y)])


func test_tab_close_button_shows_on_hover() -> void:
	wm.instant = true
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(600, 400)})
	wm.open("b", "B")
	wm.merge("a", "b")
	var tab: Button = a.find_child("tab_b", true, false)
	var x: TextureButton = tab.get_node("close")
	assert_bool(x.visible).is_false()
	tab.mouse_entered.emit()
	assert_bool(x.visible).is_true()
	x.pressed.emit()
	assert_object(wm.window("b")).is_null()
	assert_array(Array(wm.tabs_of("a"))).is_equal(["a"])


func test_tab_move_by_api_bot_and_sideways_drag() -> void:
	wm.instant = true
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(600, 400)})
	wm.open("b", "B")
	wm.open("c", "C")
	wm.merge("a", "b")
	wm.merge("a", "c")
	assert_str(wm.bot("tab_move c 0")).is_equal("a|c,a,b|c")
	assert_array(Array(wm.tabs_of("a"))).is_equal(["c", "a", "b"])
	assert_int(a.get_node("tab_strip/tab_c").get_index()).is_equal(0)
	assert_object(a.tab_pill_rect()).is_equal(a.tab_slot_rect("c"))
	assert_str(wm.bot("tab_move c 9")).is_equal("a|a,b,c|c")
	assert_str(wm.bot("tab_move c x")).is_equal("error: bad number 'x'")
	assert_str(wm.bot("tab_move zz 1")).is_equal("error: no window 'zz'")
	assert_str(wm.bot("tab_move c")).starts_with("error: usage: ")
	wm.open("d", "D")
	assert_str(wm.bot("tab_move d 0")).is_equal("error: 'd' is not a tab")
	assert_bool(wm.tab_move("d", 0)).is_false()
	# Dragging tab a sideways past half a slot swaps it with b; vertical drags still detach.
	var tab: Button = a.find_child("tab_a", true, false)
	var pitch: float = a.tab_slot_rect("a").size.x + Tokens.SPACE_XS
	_press(tab, true, Vector2(10, 10))
	_motion(tab, Vector2(pitch * 0.6, 0))
	assert_array(Array(wm.tabs_of("a"))).is_equal(["b", "a", "c"])
	_motion(tab, Vector2(pitch, 0))
	assert_array(Array(wm.tabs_of("a"))).is_equal(["b", "c", "a"])
	_press(tab, false, Vector2(10, 10))
	# The group still works after a reorder: detaching the first tab keeps the rest together.
	assert_bool(wm.detach("b")).is_true()
	assert_array(Array(wm.tabs_of("c"))).is_equal(["c", "a"])
	assert_object(_rect("c")).is_equal(Rect2(100, 100, 600, 400))


func test_merge_shrinks_into_tab_and_detach_grows_out() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(600, 400)})
	var b: Control = wm.open("b", "B", null, {"pos": Vector2(800, 400), "size": Vector2(400, 300)})
	wm.finish_animations()
	wm.merge("a", "b")
	assert_object(wm.window("b")).is_same(a)        # state at once
	var ghost: Control = wm.last_ghost()
	assert_object(ghost).is_not_null()
	assert_int(wm.running_animations()).is_greater(0)
	wm.finish_animations()
	var slot: Rect2 = a.tab_slot_rect("b")
	var g := ghost.get_global_rect()
	assert_float(g.position.distance_to(a.position + slot.position)).is_less(1.0)
	assert_float(g.size.distance_to(slot.size)).is_less(1.0)
	assert_float(ghost.modulate.a).is_equal_approx(0.0, 0.001)
	# Detach: the window has its rect at once and is drawn growing out of the tab.
	var from := Rect2(a.position + slot.position, slot.size)
	wm.detach("b")
	assert_object(_rect("b")).is_equal(Rect2(100 + Tokens.TITLE_BAR_H, 100 + Tokens.TITLE_BAR_H, 600, 400))
	var vis := b.get_global_rect()
	assert_float(vis.position.distance_to(from.position)).is_less(1.0)
	assert_float(vis.size.distance_to(from.size)).is_less(1.0)
	assert_float(b.modulate.a).is_equal_approx(Tokens.WIN_DETACH_FADE, 0.001)
	wm.finish_animations()
	assert_vector(b.scale).is_equal(Vector2.ONE)
	assert_float(b.modulate.a).is_equal(1.0)
