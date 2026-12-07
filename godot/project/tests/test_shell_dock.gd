# ReImagined (Godot shell): the dock (docs/reimagined/GODOT_SHELL.md, "Dock").
extends GdUnitTestSuite

const Dock := preload("res://shell/dock/dock.gd")
const AppRegistry := preload("res://shell/apps/app_registry.gd")
const Tokens := preload("res://shell/theme/tokens.gd")

var pressed: Array[String] = []


func before_test() -> void:
	pressed.clear()


func _on_pressed(id: String) -> void:
	pressed.append(id)


func _apps() -> Array[Dictionary]:
	var reg := AppRegistry.new()
	reg.load()
	return reg.apps().filter(func(a: Dictionary) -> bool: return bool(a["dock"]))  # settings is not docked


func _dock() -> Control:
	var d: Control = Dock.new()
	auto_free(d)
	d.setup(_apps())
	d.app_pressed.connect(_on_pressed)
	return d


func test_button_per_app_in_order() -> void:
	var d := _dock()
	var apps := _apps()
	assert_int(d.ids().size()).is_equal(apps.size())
	for i in apps.size():
		var id: String = apps[i]["id"]
		assert_str(d.ids()[i]).is_equal(id)
		var b: Button = d.find_child("dock_" + id, true, false)
		assert_object(b).is_not_null()
		assert_str(b.tooltip_text).is_equal(apps[i]["title"])
		assert_object(b.get_theme_color("font_color")).is_equal(Tokens.accent(id))
		assert_object(d.find_child("run_" + id, true, false)).is_not_null()
		assert_object(d.find_child("badge_" + id, true, false)).is_not_null()


func test_non_dock_apps_are_skipped_and_setup_rebuilds() -> void:
	var d := _dock()
	var list: Array[Dictionary] = [{"id": "mail", "title": "Mail", "dock": true},
		{"id": "hidden", "title": "Hidden", "dock": false}]
	d.setup(list)
	assert_int(d.state()["count"]).is_equal(1)
	assert_object(d.find_child("dock_hidden", true, false)).is_null()
	assert_object(d.find_child("dock_monitor", true, false)).is_null()


func test_bot_click_emits_app_pressed() -> void:
	var d := _dock()
	assert_str(d.bot("click mail")).is_equal("ok\n")
	assert_array(pressed).is_equal(["mail"])


func test_real_mouse_click_emits_app_pressed() -> void:
	# A SubViewport of its own: the headless root window has no real size, so its stretch
	# transform would put the click anywhere. Events take the viewport's normal GUI path.
	var vp := SubViewport.new()
	vp.size = Vector2i(1440, 900)
	vp.handle_input_locally = true
	add_child(vp)
	auto_free(vp)
	var d: Control = Dock.new()
	vp.add_child(d)
	d.setup(_apps())
	d.app_pressed.connect(_on_pressed)
	await get_tree().process_frame
	await get_tree().process_frame
	var b: Button = d.get_button("network")
	var pos := b.get_global_rect().get_center()
	var move := InputEventMouseMotion.new()
	move.position = pos
	move.global_position = pos
	vp.push_input(move, true)
	for is_down: bool in [true, false]:
		var ev := InputEventMouseButton.new()
		ev.button_index = MOUSE_BUTTON_LEFT
		ev.pressed = is_down
		ev.button_mask = MOUSE_BUTTON_MASK_LEFT if is_down else 0
		ev.position = pos
		ev.global_position = pos
		vp.push_input(ev, true)
		await get_tree().process_frame
	assert_array(pressed).is_equal(["network"])
	# A press outside every button does nothing.
	pressed.clear()
	for is_down: bool in [true, false]:
		var miss := InputEventMouseButton.new()
		miss.button_index = MOUSE_BUTTON_LEFT
		miss.pressed = is_down
		miss.position = Vector2(4, 4)
		miss.global_position = Vector2(4, 4)
		vp.push_input(miss, true)
	assert_array(pressed).is_empty()


func test_running_and_focused_markers() -> void:
	var d := _dock()
	var run: ColorRect = d.find_child("run_mail", true, false)
	assert_float(run.self_modulate.a).is_equal(0.0)
	d.set_running("mail", true)
	assert_float(run.self_modulate.a).is_equal(1.0)
	var running_h := run.custom_minimum_size.y
	d.set_focused("mail")
	assert_float(run.custom_minimum_size.y).is_greater(running_h)
	assert_bool(run.color.get_luminance() > Tokens.accent("mail").get_luminance()).is_true()
	d.set_focused("tools")
	assert_float(run.custom_minimum_size.y).is_equal(running_h)
	assert_object(run.color).is_equal(Tokens.accent("mail"))
	d.set_running("mail", false)
	assert_float(run.self_modulate.a).is_equal(0.0)
	d.set_focused("nope")
	assert_str(d.focused()).is_equal("")


func test_badges() -> void:
	var d := _dock()
	var badge: Label = d.find_child("badge_mail", true, false)
	assert_bool(badge.visible).is_false()
	d.set_badge("mail", 3)
	assert_bool(badge.visible).is_true()
	assert_str(badge.text).is_equal("3")
	d.set_badge("mail", 99)
	assert_str(badge.text).is_equal("99")
	d.set_badge("mail", 100)
	assert_str(badge.text).is_equal("99+")
	assert_int(d.badge("mail")).is_equal(100)
	d.set_badge("mail", 0)
	assert_bool(badge.visible).is_false()


func test_state() -> void:
	var d := _dock()
	d.set_running("mail", true)
	d.set_running("tools", true)
	d.set_focused("tools")
	d.set_badge("missions", 2)
	var st: Dictionary = d.state()
	assert_int(st["count"]).is_equal(11)
	assert_array(Array(st["running"])).is_equal(["tools", "mail"])
	assert_str(st["focused"]).is_equal("tools")
	assert_int(st["badges"]["missions"]).is_equal(2)


func test_bot_formats() -> void:
	var d := _dock()
	d.set_running("mail", true)
	d.set_focused("mail")
	assert_str(d.bot("badge mail 120")).is_equal("ok\n")
	var lines: PackedStringArray = d.bot("list").split("\n", false)
	assert_int(lines.size()).is_equal(11)
	assert_str(lines[0]).is_equal("monitor|0|0|0|Monitor")
	assert_str(lines[4]).is_equal("mail|1|1|120|Mail")
	assert_str(lines[10]).is_equal("hardware|0|0|0|Hardware (3D)")
	assert_str(d.bot("state")).is_equal("count=11\nrunning=mail\nfocused=mail\nicons=0\n")
	assert_str((d.find_child("badge_mail", true, false) as Label).text).is_equal("99+")


func test_bot_errors() -> void:
	var d := _dock()
	assert_str(d.bot("click")).starts_with("error: ")
	assert_str(d.bot("click nope")).is_equal("error: no dock app 'nope'\n")
	assert_str(d.bot("badge mail")).starts_with("error: ")
	assert_str(d.bot("badge nope 1")).is_equal("error: no dock app 'nope'\n")
	assert_str(d.bot("badge mail lots")).starts_with("error: ")
	assert_str(d.bot("wobble")).is_equal("error: unknown dock command 'wobble'\n")
	assert_array(pressed).is_empty()
