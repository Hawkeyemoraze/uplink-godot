extends RefCounted
## ReImagined (Godot shell): the app list (shell/apps/apps.json), in dock order.
## docs/reimagined/GODOT_SHELL.md. `const AppRegistry := preload("res://shell/apps/app_registry.gd")`,
## `var reg := AppRegistry.new(); reg.load()`. Bot prefix: `ui apps`.

const DEFAULT_PATH := "res://shell/apps/apps.json"
const REQUIRED := ["id", "title", "icon", "scene", "size", "dock"]

## Problems found by the last load(), one line each.
var errors := PackedStringArray()

var _apps: Array[Dictionary] = []
var _by_id := {}


## Reads and validates the app list. Valid entries are kept even when others are rejected;
## returns OK only when there were no errors.
func load(path: String = DEFAULT_PATH) -> Error:
	errors = PackedStringArray()
	_apps.clear()
	_by_id.clear()
	if not FileAccess.file_exists(path):
		errors.append("missing file %s" % path)
		return ERR_FILE_NOT_FOUND
	var text := FileAccess.get_file_as_string(path)
	var json := JSON.new()
	if json.parse(text) != OK:
		errors.append("%s:%d: %s" % [path, json.get_error_line(), json.get_error_message()])
		return ERR_PARSE_ERROR
	if typeof(json.data) != TYPE_ARRAY:
		errors.append("%s: top level must be an array" % path)
		return ERR_INVALID_DATA
	var list: Array = json.data
	for i in list.size():
		var entry: Variant = list[i]
		if typeof(entry) != TYPE_DICTIONARY:
			errors.append("entry %d: not an object" % i)
			continue
		var app: Dictionary = entry
		var problem := _check(app)
		if problem != "":
			errors.append("entry %d (%s): %s" % [i, str(app.get("id", "?")), problem])
			continue
		var id: String = app["id"]
		if _by_id.has(id):
			errors.append("entry %d (%s): duplicate id" % [i, id])
			continue
		var clean := app.duplicate(true)
		clean["size"] = Vector2i(int(app["size"][0]), int(app["size"][1]))
		clean["builtin"] = bool(app.get("builtin", false))
		_apps.append(clean)
		_by_id[id] = clean
	return OK if errors.is_empty() else ERR_INVALID_DATA


func _check(app: Dictionary) -> String:
	var missing := PackedStringArray()
	for key: String in REQUIRED:
		if not app.has(key):
			missing.append(key)
	if not missing.is_empty():
		return "missing " + ", ".join(missing)
	if typeof(app["id"]) != TYPE_STRING or String(app["id"]).is_empty():
		return "id must be a non-empty string"
	for key: String in ["title", "icon", "scene"]:
		if typeof(app[key]) != TYPE_STRING:
			return "%s must be a string" % key
	if String(app["title"]).is_empty():
		return "title is empty"
	var size: Variant = app["size"]
	if typeof(size) != TYPE_ARRAY or (size as Array).size() != 2 \
			or typeof(size[0]) not in [TYPE_INT, TYPE_FLOAT] or typeof(size[1]) not in [TYPE_INT, TYPE_FLOAT] \
			or size[0] <= 0 or size[1] <= 0:
		return "size must be [w, h] with positive numbers"
	if typeof(app["dock"]) != TYPE_BOOL:
		return "dock must be true or false"
	if app.has("builtin") and typeof(app["builtin"]) != TYPE_BOOL:
		return "builtin must be true or false"
	return ""


## All valid apps in file (dock) order. Each has id, title, icon, scene, size (Vector2i), dock, builtin.
func apps() -> Array[Dictionary]:
	return _apps.duplicate()


## The app's dictionary, or {} when unknown.
func get_app(id: String) -> Dictionary:
	return _by_id.get(id, {})


func has(id: String) -> bool:
	return _by_id.has(id)


## Window content for an app whose scene is not built yet: a centred label.
func placeholder_content(id: String) -> Control:
	var title: String = get_app(id).get("title", id)
	var label := Label.new()
	label.name = "placeholder_" + id
	label.text = "%s is coming in a later update" % title
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	label.size_flags_vertical = Control.SIZE_EXPAND_FILL
	return label


## Bot: list | show <id> | errors.
func bot(args: String) -> String:
	var parts := args.strip_edges().split(" ", false)
	var cmd := parts[0] if parts.size() > 0 else "list"
	match cmd:
		"list":
			var out := ""
			for app in _apps:
				out += "%s|%s|%s|%d\n" % [app["id"], app["title"], app["scene"], int(app["dock"])]
			return out
		"show":
			if parts.size() < 2:
				return "error: apps show <id>\n"
			if not has(parts[1]):
				return "error: no app '%s'\n" % parts[1]
			var app := get_app(parts[1])
			var size: Vector2i = app["size"]
			return "id=%s\ntitle=%s\nicon=%s\nscene=%s\nsize=%dx%d\ndock=%d\nbuiltin=%d\n" % [
				app["id"], app["title"], app["icon"], app["scene"], size.x, size.y,
				int(app["dock"]), int(app["builtin"])]
		"errors":
			var out := ""
			for e in errors:
				out += e + "\n"
			return out + "errors=%d\n" % errors.size()
	return "error: unknown apps command '%s'\n" % cmd
