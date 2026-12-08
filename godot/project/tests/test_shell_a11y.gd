# ReImagined (Godot shell): keyboard shortcuts, dock keyboard navigation and accessible names
# (docs/reimagined/GODOT_SHELL.md, "Keyboard and accessibility"). Runs without the game core.
# The desktop sits in a 1440x900 SubViewport of its own: key and mouse events are pushed into
# it, so they take the same GUI path as a real keyboard (the headless root has no real size).
extends GdUnitTestSuite

const Desktop := preload("res://shell/desktop.gd")
const Shortcuts := preload("res://shell/input/shortcuts.gd")

var vp: SubViewport
var desk: Control
var field: LineEdit


func before_test() -> void:
	vp = SubViewport.new()
	vp.size = Vector2i(1440, 900)
	vp.handle_input_locally = true
	add_child(vp)
	desk = Desktop.new()
	desk.settings_path = "user://shell_test_%d.json" % Time.get_ticks_usec()   # no layout carried between tests
	desk.size = Vector2(1440, 900)
	vp.add_child(desk)
	desk.register_content("tools", _form)
	await get_tree().process_frame


func after_test() -> void:
	vp.free()


func _form() -> Control:
	var box := VBoxContainer.new()
	box.name = "form"
	field = LineEdit.new()
	field.name = "field"
	field.placeholder_text = "Search"
	box.add_child(field)
	return box


func _key(combo: String) -> void:
	var ev := Shortcuts.parse_combo(combo)
	assert_object(ev).is_not_null()
	vp.push_input(ev, true)
	var up := ev.duplicate() as InputEventKey
	up.pressed = false
	vp.push_input(up, true)


func test_table_lists_every_action_with_a_modifier() -> void:
	var listing: String = desk.bot("keys", "")
	for a in ["cycle", "close", "minimise", "notifications", "dock", "settings"]:
		assert_str(listing).contains(a + "|")
	for a in Shortcuts.ACTIONS:
		for combo: String in a["keys"]:
			var ev := Shortcuts.parse_combo(combo)
			assert_object(ev).is_not_null()
			assert_bool(ev.ctrl_pressed or ev.alt_pressed).is_true()
			assert_str(desk.shortcuts.action_for_event(ev)).is_equal(a["name"])


func test_ctrl_w_closes_focused_window() -> void:
	desk.open_app("mail")
	desk.open_app("missions")
	_key("ctrl+w")
	assert_object(desk.wm.window("missions")).is_null()
	assert_str(desk.wm.focused()).is_equal("mail")
	assert_str(desk.shortcuts.last_action).is_equal("close")


func test_ctrl_m_minimises_focused_window() -> void:
	desk.open_app("mail")
	desk.open_app("missions")
	_key("ctrl+m")
	assert_bool(desk.wm.window("missions").visible).is_false()
	assert_str(desk.wm.focused()).is_equal("mail")


func test_ctrl_tab_and_alt_backtick_cycle_windows() -> void:
	desk.open_app("mail")
	desk.open_app("missions")
	desk.open_app("market")
	_key("ctrl+tab")
	assert_str(desk.wm.focused()).is_equal("mail")
	_key("alt+`")
	assert_str(desk.wm.focused()).is_equal("missions")


func test_ctrl_n_toggles_notification_panel() -> void:
	_key("ctrl+n")
	assert_bool(desk.notify.is_panel_open()).is_true()
	_key("ctrl+n")
	assert_bool(desk.notify.is_panel_open()).is_false()


func test_settings_shortcut_opens_the_settings_app() -> void:
	assert_bool(desk.apps.has("settings")).is_true()
	_key("ctrl+comma")
	assert_object(desk.wm.window("settings")).is_not_null()
	assert_str(desk.wm.focused()).is_equal("settings")


func test_plain_letters_are_typing_not_shortcuts() -> void:
	desk.open_app("mail")
	desk.open_app("tools")
	assert_bool(field.has_focus()).is_true()   # the focused window's content got keyboard focus
	for c in ["w", "m", "n", "d", "shift+w", "tab"]:
		_key(c)
	assert_int(desk.wm.ids().size()).is_equal(2)
	assert_bool(desk.wm.window("tools").visible).is_true()
	assert_bool(desk.notify.is_panel_open()).is_false()
	assert_bool(desk.dock.is_keyboard_active()).is_false()
	assert_str(field.text).is_equal("wmndW")
	assert_str(desk.shortcuts.last_action).is_equal("")
	# a shortcut still works while the text field has focus
	field.grab_focus()
	_key("ctrl+w")
	assert_object(desk.wm.window("tools")).is_null()


func test_ctrl_shift_w_is_not_close() -> void:
	desk.open_app("mail")
	_key("ctrl+shift+w")
	assert_object(desk.wm.window("mail")).is_not_null()


func test_dock_focus_arrows_and_enter_open_an_app() -> void:
	var ids: PackedStringArray = desk.dock.ids()
	_key("ctrl+f3")
	assert_bool(desk.dock.is_keyboard_active()).is_true()
	assert_str(desk.dock.keyboard_focus()).is_equal(ids[0])
	_key("right")
	assert_str(desk.dock.keyboard_focus()).is_equal(ids[1])
	_key("left")
	_key("left")   # wraps to the last button
	assert_str(desk.dock.keyboard_focus()).is_equal(ids[ids.size() - 1])
	_key("right")
	_key("right")
	_key("enter")
	await get_tree().process_frame
	assert_str(desk.wm.focused()).is_equal(ids[1])
	assert_bool(desk.dock.is_keyboard_active()).is_false()
	assert_str(desk.dock.keyboard_focus()).is_equal("")


func test_dock_escape_returns_focus_to_window() -> void:
	desk.open_app("tools")
	_key("ctrl+f3")
	assert_str(desk.dock.keyboard_focus()).is_equal("tools")   # starts on the focused app
	_key("escape")
	await get_tree().process_frame
	assert_bool(desk.dock.is_keyboard_active()).is_false()
	assert_bool(field.has_focus()).is_true()


func test_mouse_click_on_dock_keeps_keyboard_focus() -> void:
	desk.open_app("tools")
	await get_tree().process_frame
	assert_bool(field.has_focus()).is_true()
	assert_str(desk.bot("ctl", "click dock/dock_box/slot_mail/dock_mail")).contains("hit=dock/")
	assert_str(desk.wm.focused()).is_equal("mail")
	assert_bool(desk.dock.get_button("mail").has_focus()).is_false()


func test_focus_returns_to_next_window_content_on_close() -> void:
	desk.open_app("tools")
	desk.open_app("mail")
	desk.bot("ctl", "click wm/win_mail/title_bar/btn_close")
	assert_object(desk.wm.window("mail")).is_null()
	assert_bool(field.has_focus()).is_true()


func test_shell_buttons_take_keyboard_focus_with_a_ring() -> void:
	desk.open_app("mail")
	var win: Control = desk.wm.window("mail")
	for n in ["btn_min", "btn_close"]:
		var b: Button = win.find_child(n, true, false)
		assert_int(b.focus_mode).is_equal(Control.FOCUS_ALL)
		assert_object(b.get_theme_stylebox("focus")).is_not_null()
	_key("ctrl+f3")
	var db: Button = desk.dock.get_button(desk.dock.keyboard_focus())
	assert_int(db.focus_mode).is_equal(Control.FOCUS_ALL)
	assert_bool(db.has_focus()).is_true()
	assert_object(db.get_theme_stylebox("focus")).is_not_null()


func test_every_interactive_shell_control_has_an_accessible_name() -> void:
	for app in desk.apps.apps():
		desk.open_app(app["id"])
	desk.notify.notify("Hello", "world", "info", {"seconds": 0})
	desk.notify.set_panel_open(true)
	await get_tree().process_frame
	var r: String = desk.bot("ctl", "audit")
	assert_str(r).contains("unnamed=0")
	assert_int(int(r.get_slice("checked=", 1).to_int())).is_greater(10)
	for id: String in desk.dock.ids():
		assert_str(desk.dock.get_button(id).tooltip_text).is_not_empty()


func test_bot_key_words() -> void:
	desk.open_app("mail")
	assert_str(desk.bot("key", "minimise")).contains("action=minimise")
	desk.wm.focus("mail")
	assert_str(desk.bot("key", "ctrl+w")).is_equal("key=ctrl+w\naction=close\n")
	assert_str(desk.bot("key", "q")).is_equal("key=q\naction=-\n")
	assert_str(desk.bot("key", "")).starts_with("error:")
	assert_str(desk.bot("key", "ctrl+nosuchkey")).starts_with("error: unknown key")
	assert_str(desk.bot("key", "hyper+w")).starts_with("error: unknown key")
	assert_str(desk.bot("key", "close")).starts_with("error: no focused window")
