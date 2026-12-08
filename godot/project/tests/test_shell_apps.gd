# ReImagined (Godot shell): app registry (docs/reimagined/GODOT_SHELL.md, "Apps and assets").
extends GdUnitTestSuite

const AppRegistry := preload("res://shell/apps/app_registry.gd")
const DOCK_ORDER := ["monitor", "network", "connection", "tools", "mail", "missions", "browser",
	"gateway", "market", "finance", "uplink", "status", "analyser", "irc", "classic", "hardware"]
const ALL_APPS := ["monitor", "network", "connection", "tools", "mail", "missions", "browser",
	"gateway", "market", "finance", "uplink", "status", "analyser", "irc", "classic", "hardware", "tracetracker", "settings"]   # not docked: tracetracker (opens on demand), settings (menu bar)
const BAD_PATH := "user://test_shell_apps_bad.json"


func _write(path: String, text: String) -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


func after_test() -> void:
	if FileAccess.file_exists(BAD_PATH):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(BAD_PATH))


func test_real_file_loads_in_dock_order() -> void:
	var reg := AppRegistry.new()
	assert_int(reg.load()).is_equal(OK)
	assert_int(reg.errors.size()).is_equal(0)
	var ids: Array[String] = []
	for app in reg.apps():
		ids.append(String(app["id"]))
		assert_bool(bool(app["dock"])).is_equal(String(app["id"]) not in ["settings", "tracetracker"])
	assert_array(ids).is_equal(ALL_APPS)


func test_get_app_and_builtins() -> void:
	var reg := AppRegistry.new()
	reg.load()
	assert_bool(reg.has("mail")).is_true()
	assert_bool(reg.has("nope")).is_false()
	assert_dict(reg.get_app("nope")).is_empty()
	assert_str(reg.get_app("classic")["title"]).is_equal("Classic gateway")
	assert_str(reg.get_app("hardware")["title"]).is_equal("Hardware (3D)")
	assert_bool(reg.get_app("classic")["builtin"]).is_true()
	assert_bool(reg.get_app("mail")["builtin"]).is_false()
	assert_bool(reg.get_app("mail")["size"] is Vector2i).is_true()


func test_bad_file_is_rejected() -> void:
	_write(BAD_PATH, JSON.stringify([
		{"id": "a", "title": "A", "icon": "", "scene": "", "size": [100, 100], "dock": true},
		{"id": "a", "title": "A again", "icon": "", "scene": "", "size": [100, 100], "dock": true},
		{"id": "b", "title": "B", "icon": "", "scene": "", "dock": true},
		{"id": "c", "title": "C", "icon": "", "scene": "", "size": [0, 10], "dock": "yes"},
		"not an object",
	]))
	var reg := AppRegistry.new()
	assert_int(reg.load(BAD_PATH)).is_equal(ERR_INVALID_DATA)
	assert_int(reg.errors.size()).is_equal(4)
	var all := "\n".join(reg.errors)
	assert_str(all).contains("duplicate id")
	assert_str(all).contains("missing size")
	assert_int(reg.apps().size()).is_equal(1)
	assert_str(reg.bot("errors")).ends_with("errors=4\n")


func test_unparsable_and_missing_files() -> void:
	_write(BAD_PATH, "[{")
	var reg := AppRegistry.new()
	assert_int(reg.load(BAD_PATH)).is_equal(ERR_PARSE_ERROR)
	assert_int(reg.errors.size()).is_equal(1)
	assert_int(reg.load("user://no_such_apps.json")).is_equal(ERR_FILE_NOT_FOUND)
	assert_int(reg.apps().size()).is_equal(0)


func test_placeholder_content() -> void:
	var reg := AppRegistry.new()
	reg.load()
	var c := reg.placeholder_content("mail")
	assert_str(String(c.name)).is_equal("placeholder_mail")
	assert_bool(c is Label).is_true()
	assert_str((c as Label).text).is_equal("Mail is coming in a later update")
	assert_int((c as Label).horizontal_alignment).is_equal(HORIZONTAL_ALIGNMENT_CENTER)
	c.free()


func test_bot_formats() -> void:
	var reg := AppRegistry.new()
	reg.load()
	var lines := reg.bot("list").split("\n", false)
	assert_int(lines.size()).is_equal(ALL_APPS.size())
	assert_str(lines[0]).is_equal("monitor|Monitor|res://apps/monitor/monitor.tscn|1")
	assert_str(lines[14]).is_equal("classic|Classic gateway||1")
	var show := reg.bot("show hardware")
	assert_str(show).contains("id=hardware\n")
	assert_str(show).contains("title=Hardware (3D)\n")
	assert_str(show).contains("size=480x420\n")
	assert_str(show).contains("builtin=1\n")
	assert_str(reg.bot("errors")).is_equal("errors=0\n")
	assert_str(reg.bot("show")).starts_with("error: ")
	assert_str(reg.bot("show nope")).starts_with("error: no app 'nope'")
	assert_str(reg.bot("frobnicate")).is_equal("error: unknown apps command 'frobnicate'\n")
