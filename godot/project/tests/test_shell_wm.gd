# ReImagined (Godot shell): window manager (docs/reimagined/GODOT_SHELL.md).
extends GdUnitTestSuite

const Tokens := preload("res://shell/theme/tokens.gd")
const WindowManager := preload("res://shell/wm/window_manager.gd")

var wm: Control


func before_test() -> void:
	wm = WindowManager.new()
	get_tree().root.add_child(wm)
	wm.set_anchors_preset(Control.PRESET_TOP_LEFT)
	wm.position = Vector2.ZERO
	wm.size = Vector2(1440, 900)


func after_test() -> void:
	wm.get_parent().remove_child(wm)
	wm.free()
	wm = null


func _press(target: Control, pressed: bool, at := Vector2(5, 5)) -> void:
	var ev := InputEventMouseButton.new()
	ev.button_index = MOUSE_BUTTON_LEFT
	ev.pressed = pressed
	ev.position = at
	if pressed:
		ev.button_mask = MOUSE_BUTTON_MASK_LEFT
	target.gui_input.emit(ev)


func _motion(target: Control, rel: Vector2) -> void:
	var ev := InputEventMouseMotion.new()
	ev.relative = rel
	ev.button_mask = MOUSE_BUTTON_MASK_LEFT
	target.gui_input.emit(ev)


func _drag(target: Control, steps: Array[Vector2]) -> void:
	_press(target, true)
	for s in steps:
		_motion(target, s)
	_press(target, false)


func test_open_builds_window_parts() -> void:
	var win: Control = wm.open("mail", "Mail")
	assert_str(String(win.name)).is_equal("win_mail")
	assert_object(wm.window("mail")).is_same(win)
	for part in ["glass", "frame", "title_bar", "content", "grip"]:
		assert_object(win.get_node_or_null(part)).is_not_null()
	for part in ["title", "btn_min", "btn_close"]:
		assert_object(win.find_child(part, true, false)).is_not_null()
	assert_str((win.find_child("title", true, false) as Label).text).is_equal("Mail")
	assert_object(win.content()).is_same(win.get_node("content"))
	assert_bool((win.get_node("glass") as ColorRect).material is ShaderMaterial).is_true()
	assert_str(wm.focused()).is_equal("mail")
	assert_int(wm.mouse_filter).is_equal(Control.MOUSE_FILTER_IGNORE)
	assert_object(wm.window("nope")).is_null()


func test_reopen_returns_same_window_and_focuses() -> void:
	var a: Control = wm.open("a", "A")
	wm.open("b", "B")
	wm.minimize("a")
	var again: Control = wm.open("a", "Other title")
	assert_object(again).is_same(a)
	assert_bool(a.visible).is_true()
	assert_str(wm.focused()).is_equal("a")
	assert_array(Array(wm.ids())).is_equal(["b", "a"])
	assert_int(wm.state()["count"]).is_equal(2)


func test_cascade_default_positions() -> void:
	var a: Control = wm.open("a", "A")
	var b: Control = wm.open("b", "B")
	assert_float(b.position.x - a.position.x).is_equal(float(Tokens.TITLE_BAR_H))
	assert_float(b.position.y - a.position.y).is_equal(float(Tokens.TITLE_BAR_H))


func test_opts_pos_size_accent_min_and_flags() -> void:
	var win: Control = wm.open("x", "X", null, {"pos": Vector2(100, 120), "size": Vector2(500, 300),
		"accent": "mail", "min_size": Vector2(300, 200), "resizable": false, "closable": false})
	assert_vector(win.position).is_equal(Vector2(100, 120))
	assert_vector(win.size).is_equal(Vector2(500, 300))
	assert_object(win.accent).is_equal(Tokens.accent("mail"))
	assert_bool(win.get_node("grip").visible).is_false()
	assert_bool(win.find_child("btn_close", true, false).visible).is_false()
	wm.resize("x", Vector2(10, 10))
	assert_vector(win.size).is_equal(Vector2(300, 200))
	var c: Control = wm.open("y", "Y", null, {"accent": Color.RED})
	assert_object(c.accent).is_equal(Color.RED)


func test_adopts_existing_control_as_content() -> void:
	var holder := Control.new()
	var label := Label.new()
	label.name = "payload"
	holder.add_child(label)
	wm.add_child(holder)
	var win: Control = wm.open("adopt", "Adopt", label)
	assert_object(label.get_parent()).is_same(win.content())
	assert_int(holder.get_child_count()).is_equal(0)
	holder.free()


func test_click_raises_and_focuses() -> void:
	var a: Control = wm.open("a", "A")
	var b: Control = wm.open("b", "B")
	assert_bool(b.is_focused).is_true()
	var focused_ids: Array[String] = []
	wm.window_focused.connect(func(id: String) -> void: focused_ids.append(id))
	_press(a, true)
	_press(a, false)
	assert_str(wm.focused()).is_equal("a")
	assert_array(Array(wm.ids())).is_equal(["b", "a"])
	assert_bool(a.is_focused).is_true()
	assert_bool(b.is_focused).is_false()
	assert_array(focused_ids).is_equal(["a"])
	# The title bar focuses too.
	_press(b.get_node("title_bar"), true)
	_press(b.get_node("title_bar"), false)
	assert_str(wm.focused()).is_equal("b")
	assert_int(b.get_index()).is_equal(wm.get_child_count() - 1)


func test_focus_border_is_a_brighter_hairline() -> void:
	var a: Control = wm.open("a", "A")
	var sb := (a.get_node("frame") as Panel).get_theme_stylebox("panel") as StyleBoxFlat
	assert_object(sb.border_color).is_equal(Tokens.c("border_strong"))
	assert_int(sb.border_width_top).is_equal(Tokens.BORDER_W)
	wm.open("b", "B")
	assert_object(sb.border_color).is_equal(Tokens.border())


func test_minimize_passes_focus_and_restore() -> void:
	wm.open("a", "A")
	wm.open("b", "B")
	wm.open("c", "C")
	var got: Array[String] = []
	wm.window_minimized.connect(func(id: String) -> void: got.append("min:" + id))
	wm.window_restored.connect(func(id: String) -> void: got.append("restore:" + id))
	assert_bool(wm.minimize("c")).is_true()
	assert_bool(wm.window("c").visible).is_false()
	assert_str(wm.focused()).is_equal("b")
	assert_bool(wm.minimize("b")).is_true()
	assert_str(wm.focused()).is_equal("a")
	assert_bool(wm.minimize("a")).is_true()
	assert_str(wm.focused()).is_equal("")
	assert_bool(wm.restore("b")).is_true()
	assert_bool(wm.window("b").visible).is_true()
	assert_str(wm.focused()).is_equal("b")
	assert_array(got).is_equal(["min:c", "min:b", "min:a", "restore:b"])
	assert_bool(wm.minimize("zz")).is_false()
	assert_bool(wm.restore("zz")).is_false()


func test_min_button_and_close_button() -> void:
	var a: Control = wm.open("a", "A")
	(a.find_child("btn_min", true, false) as Button).pressed.emit()
	assert_bool(a.visible).is_false()
	wm.restore("a")
	(a.find_child("btn_close", true, false) as Button).pressed.emit()
	assert_object(wm.window("a")).is_null()


func test_close_emits_and_passes_focus() -> void:
	wm.open("a", "A")
	wm.open("b", "B")
	var closed: Array[String] = []
	wm.window_closed.connect(func(id: String) -> void: closed.append(id))
	assert_bool(wm.close("b")).is_true()
	assert_array(closed).is_equal(["b"])
	assert_object(wm.window("b")).is_null()
	assert_array(Array(wm.ids())).is_equal(["a"])
	assert_str(wm.focused()).is_equal("a")
	assert_bool(wm.close("b")).is_false()
	assert_bool(wm.focus("b")).is_false()


func test_open_signal() -> void:
	var opened: Array[String] = []
	wm.window_opened.connect(func(id: String) -> void: opened.append(id))
	wm.open("a", "A")
	wm.open("a", "A")
	assert_array(opened).is_equal(["a"])


func test_move_and_resize_clamped() -> void:
	var win: Control = wm.open("a", "A", null, {"size": Vector2(400, 300)})
	wm.move("a", Vector2(-50, -80))
	assert_vector(win.position).is_equal(Vector2(0, 0))
	wm.move("a", Vector2(5000, 5000))
	assert_vector(win.position).is_equal(Vector2(1040, 600))
	wm.move("a", Vector2(100, 100))
	wm.resize("a", Vector2(5000, 5000))
	assert_vector(win.size).is_equal(Vector2(1340, 800))
	wm.resize("a", Vector2(1, 1))
	assert_vector(win.size).is_equal(Tokens.WINDOW_MIN)


func test_title_drag_equals_bot_drag() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(200, 200)})
	var b: Control = wm.open("b", "B", null, {"pos": Vector2(200, 200)})
	_drag(a.get_node("title_bar"), [Vector2(30, 10), Vector2(20, 15)])
	assert_vector(a.position).is_equal(Vector2(250, 225))
	assert_str(wm.focused()).is_equal("a")
	wm.bot("drag b 50 25")
	assert_vector(b.position).is_equal(a.position)
	# Motion without the button held does not drag.
	_motion(a.get_node("title_bar"), Vector2(100, 100))
	assert_vector(a.position).is_equal(Vector2(250, 225))
	# Drags are clamped like move (edge snapping off: a drag to the edge would snap instead).
	wm.edge_snap = false
	_drag(a.get_node("title_bar"), [Vector2(-9999, -9999)])
	assert_vector(a.position).is_equal(Vector2.ZERO)


func test_grip_resize() -> void:
	var a: Control = wm.open("a", "A", null, {"pos": Vector2(100, 100), "size": Vector2(400, 300)})
	_drag(a.get_node("grip"), [Vector2(40, 20), Vector2(10, 5)])
	assert_vector(a.size).is_equal(Vector2(450, 325))
	_drag(a.get_node("grip"), [Vector2(-9999, -9999)])
	assert_vector(a.size).is_equal(Tokens.WINDOW_MIN)


func test_cycle() -> void:
	wm.open("a", "A")
	wm.open("b", "B")
	wm.open("c", "C")
	wm.minimize("b")
	assert_str(wm.bot("cycle")).is_equal("focused=a")
	assert_str(wm.bot("cycle")).is_equal("focused=c")
	assert_array(Array(wm.ids())).is_equal(["b", "a", "c"])


func test_bot_list_and_state() -> void:
	assert_str(wm.bot("list")).is_equal("")
	assert_str(wm.bot("state")).is_equal("count=0\nfocused=\norder=")
	assert_str(wm.bot("open mail My Mail")).is_equal("mail|1|1|%d,%d,%d,%d|My Mail" % [
		Tokens.SPACE_XL, Tokens.MENU_BAR_H + Tokens.SPACE_S, Tokens.WINDOW_MIN.x * 3, Tokens.WINDOW_MIN.y * 3])
	wm.bot("open net")
	wm.bot("move mail 10 40")
	wm.bot("resize mail 300 200")
	wm.bot("min net")
	assert_str(wm.bot("list")).is_equal("net|0|0|%d,%d,600,360|net\nmail|1|1|10,40,300,200|My Mail" % [
		Tokens.SPACE_XL + Tokens.TITLE_BAR_H, Tokens.MENU_BAR_H + Tokens.SPACE_S + Tokens.TITLE_BAR_H])
	assert_str(wm.bot("state")).is_equal("count=2\nfocused=mail\norder=net,mail")
	assert_str(wm.bot("restore net")).starts_with("net|1|1|")
	assert_str(wm.bot("focus mail")).starts_with("mail|1|1|")
	assert_str(wm.bot("close net")).is_equal("closed=net")
	assert_str(wm.bot("state")).is_equal("count=1\nfocused=mail\norder=mail")


func test_bot_errors() -> void:
	wm.open("a", "A")
	assert_str(wm.bot("")).starts_with("error: ")
	assert_str(wm.bot("bogus")).is_equal("error: unknown wm command 'bogus'")
	for cmd in ["close", "focus", "min", "restore"]:
		assert_str(wm.bot(cmd + " zz")).is_equal("error: no window 'zz'")
		assert_str(wm.bot(cmd)).starts_with("error: usage: ")
	for cmd in ["move", "resize", "drag"]:
		assert_str(wm.bot(cmd + " zz 1 2")).is_equal("error: no window 'zz'")
		assert_str(wm.bot(cmd + " a 1")).starts_with("error: usage: ")
		assert_str(wm.bot(cmd + " a x 2")).is_equal("error: bad number 'x'")
		assert_str(wm.bot(cmd + " a 1 2y")).is_equal("error: bad number '2y'")
	assert_str(wm.bot("open")).starts_with("error: usage: ")
	wm.minimize("a")
	assert_str(wm.bot("cycle")).is_equal("error: no visible window")


# Playtest s2 #14: a new window opened with its bottom under the dock.
func test_new_window_opens_above_the_dock() -> void:
	wm.set_top_inset(28)
	wm.set_bottom_inset(100)
	var w: Control = wm.open("tall", "Tall", null, {"pos": Vector2(40, 300), "size": Vector2(600, 560)})
	var area: Rect2 = wm.zoom_area()
	assert_float(w.position.y + w.size.y).is_less_equal(area.end.y)
	assert_float(w.size.y).is_equal(560.0)                 # lifted, not shrunk
	var huge: Control = wm.open("huge", "Huge", null, {"pos": Vector2(60, 40), "size": Vector2(600, 2000)})
	assert_float(huge.position.y + huge.size.y).is_less_equal(area.end.y)
	assert_float(huge.position.y).is_greater_equal(28.0)
	# dragging over the dock afterwards stays allowed
	wm.move("tall", Vector2(40, 340))
	assert_float(w.position.y).is_equal(340.0)
