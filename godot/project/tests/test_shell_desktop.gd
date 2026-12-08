# ReImagined (Godot shell): the desktop composition and the app plug-in contract
# (docs/reimagined/GODOT_SHELL.md, "Adding an app"). Runs without the game core.
extends GdUnitTestSuite

const Desktop := preload("res://shell/desktop.gd")

const APP_SRC := """extends Control
var desk: Control = null
func shell_ready(d: Control) -> void:
	desk = d
func bot(args: String) -> String:
	return "echo=" + args + "\\n"
"""

var desk: Control


func before_test() -> void:
	desk = Desktop.new()
	desk.size = Vector2(1440, 900)
	add_child(desk)


func after_test() -> void:
	desk.free()


func _app_content() -> Control:
	var s := GDScript.new()
	s.source_code = APP_SRC
	s.reload()
	var c := Control.new()
	c.set_script(s)
	return c


func test_every_docked_app_has_a_button() -> void:
	for app in desk.apps.apps():
		if bool(app["dock"]):
			assert_object(desk.dock.get_button(app["id"])).is_not_null()
		else:
			assert_object(desk.dock.get_button(app["id"])).is_null()


func test_unbuilt_app_opens_placeholder() -> void:
	desk.apps.get_app("browser")["scene"] = ""       # every dock app has a scene now: pretend one is not built
	assert_str(desk.bot("open", "browser")).starts_with("browser|1|1|")
	assert_object(desk.wm.window("browser").find_child("placeholder_browser", true, false)).is_not_null()


func test_built_app_opens_its_scene() -> void:
	for id in ["mail", "missions"]:
		assert_str(desk.bot("open", id)).starts_with(id + "|1|1|")
		var content: Node = desk.wm.window(id).content().get_child(0)
		assert_str(String(content.name)).is_equal(id + "_app")
		assert_object(content.get("desktop")).is_same(desk)
		assert_str(desk.bot("app", id + " rows")).starts_with("rows=0 ")


func test_app_gets_shell_ready_and_bot_route() -> void:
	desk.register_content("tools", _app_content)
	desk.open_app("tools")
	var content: Node = desk.wm.window("tools").content().get_child(0)
	assert_object(content.get("desk")).is_same(desk)
	assert_str(desk.bot("app", "tools hello world")).is_equal("echo=hello world\n")


func test_app_route_errors() -> void:
	assert_str(desk.bot("app", "")).starts_with("error:")
	assert_str(desk.bot("app", "tools x")).starts_with("error:")
	desk.apps.get_app("browser")["scene"] = ""       # a placeholder window has no bot commands
	desk.open_app("browser")
	assert_str(desk.bot("app", "browser x")).contains("no bot commands")
	assert_str(desk.bot("frob", "")).starts_with("error:")


func test_dock_click_cycle() -> void:
	desk.toggle_app("monitor")
	assert_str(desk.wm.focused()).is_equal("monitor")
	desk.toggle_app("monitor")                       # frontmost: stays (macOS), not minimised
	assert_bool(desk.wm.window("monitor").visible).is_true()
	assert_str(desk.wm.focused()).is_equal("monitor")
	desk.wm.minimize("monitor")
	desk.toggle_app("monitor")                       # minimised: restored
	assert_bool(desk.wm.window("monitor").visible).is_true()
	assert_bool(desk.dock.is_running("monitor")).is_true()
	desk.wm.close("monitor")
	assert_bool(desk.dock.is_running("monitor")).is_false()


func test_toast_for_app_opens_it() -> void:
	var id: int = desk.notify.notify("New mail", "", "info", {"app": "mail"})
	desk.notify.activate(id)
	assert_object(desk.wm.window("mail")).is_not_null()


func test_theme_check_clean() -> void:
	desk.open_app("mail")
	desk.open_app("missions")
	assert_str(desk.bot("theme", "check")).contains("violations=0")
