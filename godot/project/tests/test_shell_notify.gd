# ReImagined (Godot shell): notification centre (docs/reimagined/GODOT_SHELL.md).
extends GdUnitTestSuite

const NotificationCenter := preload("res://shell/notify/notification_center.gd")
const Tokens := preload("res://shell/theme/tokens.gd")

var nc: Control


func before_test() -> void:
	nc = NotificationCenter.new()
	nc.auto_advance = false
	Engine.get_main_loop().root.add_child(nc)


func after_test() -> void:
	nc.get_parent().remove_child(nc)
	nc.free()
	await Engine.get_main_loop().process_frame


func _toast(id: int) -> PanelContainer:
	return nc.find_child("toast_%d" % id, true, false) as PanelContainer


func _bot_state() -> Dictionary:
	var d := {}
	for line in nc.bot("state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		d[kv[0]] = kv[1]
	return d


func test_ids_increase_and_signal_fires() -> void:
	var got: Array[int] = []
	nc.notified.connect(func(id: int) -> void: got.append(id))
	var a: int = nc.notify("one")
	var b: int = nc.notify("two", "body", "success")
	assert_int(b).is_greater(a)
	assert_array(got).is_equal([a, b])
	assert_object(_toast(a)).is_not_null()
	assert_object(_toast(b).find_child("toast_body", true, false)).is_not_null()
	assert_object(_toast(a).find_child("toast_body", true, false)).is_null()


func test_newest_on_top_and_four_visible() -> void:
	var ids: Array[int] = []
	for i in 6:
		ids.append(nc.notify("n%d" % i))
	assert_array(Array(nc.visible_ids())).is_equal([ids[5], ids[4], ids[3], ids[2]])
	var stack: Node = nc.get_node("toasts")
	assert_int(stack.get_child_count()).is_equal(4)
	assert_str(stack.get_child(0).name).is_equal("toast_%d" % ids[5])
	assert_object(_toast(ids[0])).is_null()
	assert_int(nc.history().size()).is_equal(6)


func test_toasts_sit_under_menu_bar() -> void:
	var stack: Control = nc.get_node("toasts")
	assert_float(stack.offset_top).is_equal(float(Tokens.MENU_BAR_H + Tokens.SPACE_M))


func test_advance_expires_timed_not_sticky() -> void:
	var gone: Array[int] = []
	nc.dismissed.connect(func(id: int) -> void: gone.append(id))
	var timed: int = nc.notify("timed")
	var sticky: int = nc.notify("sticky", "", "info", {"seconds": 0})
	var short: int = nc.notify("short", "", "info", {"seconds": 1.0})
	nc.advance(0.5)
	assert_array(Array(nc.visible_ids())).contains([timed, sticky, short])
	nc.advance(0.6)
	assert_array(Array(nc.visible_ids())).not_contains([short])
	nc.advance(Tokens.TOAST_SECONDS)
	assert_array(Array(nc.visible_ids())).is_equal([sticky])
	assert_array(gone).is_equal([short, timed])


func test_click_dismisses_and_activates() -> void:
	var act: Array[int] = []
	var gone: Array[int] = []
	nc.activated.connect(func(id: int) -> void: act.append(id))
	nc.dismissed.connect(func(id: int) -> void: gone.append(id))
	var id: int = nc.notify("click me")
	var ev := InputEventMouseButton.new()
	ev.button_index = MOUSE_BUTTON_LEFT
	ev.pressed = true
	_toast(id).gui_input.emit(ev)
	assert_array(act).is_equal([id])
	assert_array(gone).is_equal([id])
	assert_object(_toast(id)).is_null()
	assert_bool(bool(nc.history()[0]["read"])).is_true()


func test_close_button_dismisses_without_activating() -> void:
	var act: Array[int] = []
	nc.activated.connect(func(id: int) -> void: act.append(id))
	var id: int = nc.notify("close me")
	var btn := nc.find_child("toast_close_%d" % id, true, false) as Button
	assert_object(btn).is_not_null()
	btn.pressed.emit()
	assert_object(_toast(id)).is_null()
	assert_array(act).is_empty()
	assert_int(nc.history().size()).is_equal(1)


func test_history_keeps_last_50() -> void:
	for i in 60:
		nc.notify("n%d" % i)
	var h: Array = nc.history()
	assert_int(h.size()).is_equal(50)
	assert_str(str(h[0]["title"])).is_equal("n10")
	assert_str(str(h[49]["title"])).is_equal("n59")
	for k in ["id", "title", "body", "level", "app", "time", "read"]:
		assert_bool(h[0].has(k)).is_true()


func test_unknown_level_falls_back_to_info() -> void:
	var id: int = nc.notify("x", "", "bogus")
	assert_str(str(nc.history()[0]["level"])).is_equal("info")
	var stripe := _toast(id).find_child("toast_stripe", true, false) as ColorRect
	assert_object(stripe.color).is_equal(Tokens.INFO)


func test_app_accent_border() -> void:
	var id: int = nc.notify("mail", "", "danger", {"app": "mail"})
	var sb := _toast(id).get_theme_stylebox("panel") as StyleBoxFlat
	assert_object(sb.border_color).is_equal(Tokens.accent("mail"))
	var stripe := _toast(id).find_child("toast_stripe", true, false) as ColorRect
	assert_object(stripe.color).is_equal(Tokens.DANGER)


func test_bot_formats() -> void:
	assert_str(nc.bot("send warning Disk full|Only 2 GQ left")).is_equal("id=1")
	assert_str(nc.bot("send info Hello there")).is_equal("id=2")
	assert_str(nc.bot("list")).is_equal("2|info|5.0|Hello there\n1|warning|5.0|Disk full")
	assert_str(str(nc.history()[0]["body"])).is_equal("Only 2 GQ left")
	assert_str(nc.bot("advance 1.25")).is_equal("visible=2")
	assert_str(nc.bot("list").split("\n")[0]).is_equal("2|info|3.8|Hello there")
	assert_str(nc.bot("history")).is_equal("1|warning|0|Disk full\n2|info|0|Hello there")
	assert_str(nc.bot("state")).is_equal("visible=2\nhistory=2\nunread=2\nlast=2\npanel=0")
	assert_str(nc.bot("dismiss 1")).is_equal("dismissed=1")
	assert_str(nc.bot("activate 2")).is_equal("activated=2")
	assert_str(nc.bot("list")).is_equal("")
	var st := _bot_state()
	assert_str(st["visible"]).is_equal("0")
	assert_str(st["unread"]).is_equal("1")
	nc.notify("pinned", "", "success", {"seconds": 0})
	assert_str(nc.bot("list")).is_equal("3|success|-|pinned")
	assert_str(nc.bot("clear")).is_equal("cleared=3")
	assert_str(nc.bot("state")).is_equal("visible=0\nhistory=0\nunread=0\nlast=3\npanel=0")


func test_bot_errors() -> void:
	assert_str(nc.bot("")).is_equal("error: unknown notify command ''")
	assert_str(nc.bot("frobnicate")).is_equal("error: unknown notify command 'frobnicate'")
	assert_str(nc.bot("send")).starts_with("error: usage")
	assert_str(nc.bot("send info")).starts_with("error: usage")
	assert_str(nc.bot("send info |only body")).starts_with("error: usage")
	assert_str(nc.bot("send loud Title")).is_equal("error: unknown level 'loud'")
	assert_str(nc.bot("dismiss")).is_equal("error: bad id ''")
	assert_str(nc.bot("dismiss abc")).is_equal("error: bad id 'abc'")
	assert_str(nc.bot("dismiss 99")).is_equal("error: no toast 99")
	assert_str(nc.bot("activate x")).is_equal("error: bad id 'x'")
	assert_str(nc.bot("activate 7")).is_equal("error: no toast 7")
	assert_str(nc.bot("advance")).is_equal("error: bad seconds ''")
	assert_str(nc.bot("advance soon")).is_equal("error: bad seconds 'soon'")
	assert_str(nc.bot("advance -1")).is_equal("error: bad seconds '-1'")
	assert_int(nc.history().size()).is_equal(0)


func test_panel_toggle_marks_read() -> void:
	nc.notify("a")
	nc.notify("b")
	assert_int(nc.unread_count()).is_equal(2)
	var panel := nc.get_node("notify_history") as Control
	assert_bool(panel.visible).is_false()
	assert_str(nc.bot("panel")).is_equal("panel=1")
	assert_bool(panel.visible).is_true()
	assert_int(nc.unread_count()).is_equal(0)
	var list: Node = nc.find_child("notify_history_list", true, false)
	assert_int(list.get_child_count()).is_equal(2)
	nc.notify("c")
	assert_int(nc.unread_count()).is_equal(0)
	assert_int(list.get_child_count()).is_equal(3)
	assert_str(nc.bot("panel")).is_equal("panel=0")
	nc.notify("d")
	assert_int(nc.unread_count()).is_equal(1)
	nc.set_panel_open(true)
	(nc.find_child("notify_clear", true, false) as Button).pressed.emit()
	assert_int(nc.history().size()).is_equal(0)
	assert_int(nc.visible_ids().size()).is_equal(0)


func test_mouse_passes_through_overlay() -> void:
	assert_int(nc.mouse_filter).is_equal(Control.MOUSE_FILTER_IGNORE)
	assert_int((nc.get_node("toasts") as Control).mouse_filter).is_equal(Control.MOUSE_FILTER_IGNORE)
	var id: int = nc.notify("t")
	assert_int(_toast(id).mouse_filter).is_equal(Control.MOUSE_FILTER_STOP)
