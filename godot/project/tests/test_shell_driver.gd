# ReImagined (Godot shell): the generic bot UI driver, `ui ctl <verb> ...`
# (shell/bot/ui_driver.gd, docs/reimagined/GODOT_SHELL.md "Generic bot driver"). A small test app
# registered with register_content (LineEdit, Button, OptionButton, CheckBox, Label) is driven by
# node path only: it has no bot code of its own. The desktop sits in a 1440x900 SubViewport so the
# real mouse clicks and key presses the driver pushes take the normal GUI path.
extends GdUnitTestSuite

const Desktop := preload("res://shell/desktop.gd")

var vp: SubViewport
var desk: Control
var query: LineEdit
var go: Button
var speed: OptionButton
var logs: CheckBox
var status: Label
var hidden_btn: Button
var presses := 0
var submitted := ""
var changed := ""
var picked := -1
var toggles := 0


func before_test() -> void:
	presses = 0
	submitted = ""
	changed = ""
	picked = -1
	toggles = 0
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
	query = LineEdit.new()
	query.name = "query"
	query.placeholder_text = "Search"
	query.text_changed.connect(func(t: String) -> void: changed = t)
	query.text_submitted.connect(func(t: String) -> void: submitted = t)
	box.add_child(query)
	go = Button.new()
	go.name = "go"
	go.text = "Run scan"
	go.pressed.connect(func() -> void:
		presses += 1
		status.text = "pressed %d" % presses)
	box.add_child(go)
	speed = OptionButton.new()
	speed.name = "speed"
	speed.tooltip_text = "Speed"
	for s in ["Slow", "Normal", "Fast"]:
		speed.add_item(s)
	speed.item_selected.connect(func(i: int) -> void: picked = i)
	box.add_child(speed)
	logs = CheckBox.new()
	logs.name = "logs"
	logs.text = "Keep logs"
	logs.toggled.connect(func(_on: bool) -> void: toggles += 1)
	box.add_child(logs)
	status = Label.new()
	status.name = "status"
	status.text = "idle"
	box.add_child(status)
	hidden_btn = Button.new()
	hidden_btn.name = "secret"
	hidden_btn.text = "Secret"
	hidden_btn.visible = false
	box.add_child(hidden_btn)
	return box


func _ctl(args: String) -> String:
	return desk.bot("ctl", args)


func _open() -> void:
	desk.open_app("tools")
	await get_tree().process_frame


func test_tree_lists_the_app_controls_with_fields() -> void:
	await _open()
	var r := _ctl("tree @tools")
	var lines := r.strip_edges().split("\n")
	assert_str(lines[0]).starts_with("wm/win_tools/")
	assert_str(r).contains("/form/query|LineEdit||1|0|")
	assert_str(r).contains("/form/go|Button|Run scan|1|0|")
	assert_str(r).contains("/form/speed|OptionButton|Slow|1|0|")
	assert_str(r).contains("/form/status|Label|idle|1|0|")
	assert_str(r).not_contains("secret")   # hidden controls are left out
	for line in lines:
		assert_int(line.split("|").size()).is_equal(6)
	var rect := lines[0].split("|")[5].split(",")
	assert_int(rect.size()).is_equal(4)
	assert_int(rect[2].to_int()).is_greater(0)
	# depth 1: the content container and the form only
	assert_int(_ctl("tree @tools 1").strip_edges().split("\n").size()).is_equal(2)
	assert_str(_ctl("tree")).contains("dock/")


func test_find_by_name_and_text() -> void:
	await _open()
	assert_str(_ctl("find go")).ends_with("/form/go\n")
	assert_str(_ctl("find run SCAN")).ends_with("/form/go\n")
	assert_str(_ctl("find Speed")).contains("/form/speed")   # tooltip
	var p := _ctl("find go").strip_edges()
	assert_str(_ctl("text " + p)).is_equal("text=Run scan\n")
	assert_str(_ctl("find secret")).starts_with("error: no control matches")
	assert_str(_ctl("find")).starts_with("error: usage")


func test_press_button_and_checkbox() -> void:
	await _open()
	assert_str(_ctl("press @tools/form/go")).is_equal("pressed=@tools/form/go\n")
	assert_int(presses).is_equal(1)
	assert_str(_ctl("text @tools/form/status")).is_equal("text=pressed 1\n")
	assert_str(_ctl("press @tools/form/logs")).is_equal("pressed=@tools/form/logs\non=1\n")
	assert_bool(logs.button_pressed).is_true()
	assert_int(toggles).is_equal(1)
	assert_str(_ctl("press @tools/form/logs")).contains("on=0")
	go.disabled = true
	assert_str(_ctl("press @tools/form/go")).starts_with("error: '@tools/form/go' is disabled")
	assert_int(presses).is_equal(1)
	assert_str(_ctl("press @tools/form/secret")).starts_with("error: '@tools/form/secret' is hidden")
	assert_str(_ctl("press @tools/form/query")).starts_with("error: '@tools/form/query' is a LineEdit")


func test_type_sets_text_and_submits() -> void:
	await _open()
	assert_str(_ctl("type @tools/form/query hello world")).is_equal("text=hello world\nsubmitted=0\n")
	assert_str(query.text).is_equal("hello world")
	assert_str(changed).is_equal("hello world")
	assert_str(submitted).is_equal("")
	assert_str(_ctl("type @tools/form/query 1.2.3.4\\n")).is_equal("text=1.2.3.4\nsubmitted=1\n")
	assert_str(submitted).is_equal("1.2.3.4")
	assert_str(_ctl("text @tools/form/query")).is_equal("text=1.2.3.4\n")
	assert_str(_ctl("type @tools/form/go x")).starts_with("error: '@tools/form/go' is a Button")
	query.editable = false
	assert_str(_ctl("type @tools/form/query y")).starts_with("error:")
	assert_str(_ctl("type")).starts_with("error: usage")


func test_select_option() -> void:
	await _open()
	assert_str(_ctl("select @tools/form/speed 2")).is_equal("selected=2\ntext=Fast\n")
	assert_int(speed.selected).is_equal(2)
	assert_int(picked).is_equal(2)
	assert_str(_ctl("select @tools/form/speed 3")).starts_with("error: index 3 out of range (0..2)")
	assert_str(_ctl("select @tools/form/speed x")).starts_with("error: bad index")
	assert_str(_ctl("select @tools/form/go 0")).starts_with("error: '@tools/form/go' is a Button")
	assert_str(_ctl("select @tools/form/speed")).starts_with("error: usage")


func test_click_is_a_real_mouse_click() -> void:
	await _open()
	var r := _ctl("click @tools/form/go")
	assert_str(r).contains("clicked=@tools/form/go")
	assert_str(r).contains("/form/go\n")   # hit=<the button's path>
	assert_int(presses).is_equal(1)
	_ctl("click @tools/form/logs")
	assert_bool(logs.button_pressed).is_true()
	# a click on the title bar close button goes through the window manager
	desk.wm.move("tools", Vector2(200, 200))   # clear of the menu bar, which draws above windows
	assert_str(_ctl("click wm/win_tools/title_bar/btn_close")).contains("hit=wm/win_tools/title_bar/btn_close")
	assert_object(desk.wm.window("tools")).is_null()
	assert_str(_ctl("click @tools/form/go")).starts_with("error: no control at")


func test_key_types_into_the_focused_field_and_runs_shortcuts() -> void:
	await _open()
	assert_bool(query.has_focus()).is_true()
	assert_str(_ctl("key a")).is_equal("key=a\naction=-\n")
	assert_str(_ctl("key shift+b")).is_equal("key=shift+b\naction=-\n")
	assert_str(query.text).is_equal("aB")
	assert_str(_ctl("key ctrl+m")).is_equal("key=ctrl+m\naction=minimise\n")
	assert_bool(desk.wm.window("tools").visible).is_false()
	assert_str(_ctl("key")).starts_with("error: usage")
	assert_str(_ctl("key ctrl+nosuchkey")).starts_with("error: unknown key")


func test_describe_lists_windows_in_z_order_and_focus() -> void:
	desk.open_app("mail")
	await _open()
	query.text = "abc"
	var r := _ctl("describe")
	assert_str(r).starts_with("windows=2 focused=tools\n")
	var tools_at := r.find("window tools \"Tools\" (focused)")
	var mail_at := r.find("window mail \"Mail\"")
	assert_int(tools_at).is_greater(-1)
	assert_int(mail_at).is_greater(tools_at)   # top window first
	assert_str(r).contains("LineEdit \"Search\" = \"abc\" focused [query]")
	assert_str(r).contains("Button \"Run scan\" [go]")
	assert_str(r).contains("OptionButton \"Speed\" = \"Slow\" [speed]")
	assert_str(r).contains("CheckBox \"Keep logs\" off [logs]")
	assert_str(r).contains("  idle\n")
	assert_str(r).contains("dock: ")
	assert_str(r).contains("tools(running,focused)")
	assert_str(r).contains("notifications: 0 shown")
	assert_str(r).contains("focus: wm/win_tools/")
	assert_str(r).contains("/form/query LineEdit \"Search\"")
	var sub := _ctl("describe @tools/form")
	assert_str(sub).not_contains("window ")
	assert_str(sub).contains("[go]")
	desk.wm.minimize("mail")
	assert_str(_ctl("describe")).contains("window mail \"Mail\" (minimised)")


func test_audit_finds_unnamed_controls() -> void:
	await _open()
	assert_str(_ctl("audit @tools")).contains("unnamed=0")
	speed.tooltip_text = ""
	var r := _ctl("audit @tools")
	assert_str(r).contains("/form/speed|OptionButton")
	assert_str(r).contains("unnamed=1")


func test_paths_and_errors() -> void:
	await _open()
	assert_str(_ctl("")).starts_with("error: usage")
	assert_str(_ctl("fly @tools")).starts_with("error: unknown ctl verb 'fly'")
	assert_str(_ctl("text @nosuch/form/go")).starts_with("error: no control at '@nosuch/form/go'")
	assert_str(_ctl("text @tools/form/nothing")).starts_with("error: no control at")
	assert_str(_ctl("text /root")).starts_with("error: no control at")
	assert_str(_ctl("text shortcuts")).starts_with("error: 'shortcuts' is not a Control")
	assert_str(_ctl("text @tools/form")).starts_with("error: '@tools/form' is a VBoxContainer and has no text")
	assert_str(_ctl("press")).starts_with("error: missing path")
	assert_str(_ctl("tree @tools x")).starts_with("error: bad depth")
	assert_str(_ctl("tree @nosuch")).starts_with("error: no control at")
	# @id alone is the window's content; a desktop-relative path reaches the same control
	var full := _ctl("find go").strip_edges()
	assert_str(full).starts_with("wm/win_tools/")
	assert_str(_ctl("text " + full)).is_equal(_ctl("text @tools/form/go"))
	assert_str(_ctl("tree @tools 0").strip_edges()).not_contains("\n")
