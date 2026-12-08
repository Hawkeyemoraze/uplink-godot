extends RefCounted
## ReImagined (Godot shell): shell settings and the saved window layout
## (docs/reimagined/GODOT_SHELL.md, "Settings"). Typed keys with defaults and validation, one
## JSON file written atomically (tmp, flush, rename), like reimagined/platform/atomicfile.h.
##   var s := SettingsStore.new(); s.load(); s.set_value("ui_scale", 1.25); s.save()
## get/set are named get_value/set_value: Object.get/set cannot be overridden.

signal changed(key: String)

const Tokens := preload("res://shell/theme/tokens.gd")

const DEFAULT_PATH := "user://shell_settings.json"
const FILE_VERSION := 1
const THEMES: PackedStringArray = ["light", "dark", "high_contrast"]   # Tokens.THEMES

## Key order for list/bot. Each spec: type, default, and min/max (floats) or options (strings).
const KEYS: PackedStringArray = ["ui_scale", "font_scale", "theme", "reduce_motion", "toast_seconds",
	"remember_layout", "dock_magnify", "ui_scale_auto"]
const SPEC := {
	"ui_scale": {"type": TYPE_FLOAT, "default": 1.0, "min": 0.75, "max": 2.0},
	"font_scale": {"type": TYPE_FLOAT, "default": 1.0, "min": 0.8, "max": 1.6},
	"theme": {"type": TYPE_STRING, "default": Tokens.DEFAULT_THEME, "options": THEMES},
	"reduce_motion": {"type": TYPE_BOOL, "default": false},
	"toast_seconds": {"type": TYPE_FLOAT, "default": Tokens.TOAST_SECONDS, "min": 0.0, "max": 30.0},
	"remember_layout": {"type": TYPE_BOOL, "default": true},
	"dock_magnify": {"type": TYPE_BOOL, "default": true},
	# Match the screen's scale (Retina, Windows 150-200%); ui_scale multiplies on top. display_scale.gd
	"ui_scale_auto": {"type": TYPE_BOOL, "default": true},
}
const FLOAT_STEP := 0.01

var path: String = DEFAULT_PATH
## Problems found by the last load() (bad values are dropped back to their default).
var errors: PackedStringArray = []

var _values := {}
var _layout := {}   # window id -> {pos: Vector2, size: Vector2, minimized: bool}


func _init() -> void:
	for k in KEYS:
		_values[k] = SPEC[k]["default"]


# ---- values ----------------------------------------------------------------------------

func keys() -> PackedStringArray:
	return KEYS


func has_key(key: String) -> bool:
	return SPEC.has(key)


func default_of(key: String) -> Variant:
	return SPEC[key]["default"] if SPEC.has(key) else null


func get_value(key: String) -> Variant:
	return _values.get(key, null)


func values() -> Dictionary:
	return _values.duplicate()


## Validates and stores `value` (a typed value or bot text such as "1.5", "true", "on").
## Returns "" on success, else the reason (the value is left unchanged). Emits changed(key)
## when the stored value differs.
func set_value(key: String, value: Variant) -> String:
	var r := _coerce(key, value)
	if r[1] != "":
		return r[1]
	if _values[key] != r[0]:
		_values[key] = r[0]
		changed.emit(key)
	return ""


## Every key back to its default (emitting changed for those that move) and the layout cleared.
func reset() -> void:
	_layout.clear()
	for k in KEYS:
		set_value(k, SPEC[k]["default"])


## [value, error]: the validated value for `key`, or "" error text.
func _coerce(key: String, value: Variant) -> Array:
	if not SPEC.has(key):
		return [null, "unknown setting '%s'" % key]
	var spec: Dictionary = SPEC[key]
	match int(spec["type"]):
		TYPE_FLOAT:
			var f := 0.0
			if value is float or value is int:
				f = float(value)
			elif value is String and (value as String).strip_edges().is_valid_float():
				f = (value as String).strip_edges().to_float()
			else:
				return [null, "%s needs a number, got '%s'" % [key, str(value)]]
			if is_nan(f) or f < float(spec["min"]) - 0.0001 or f > float(spec["max"]) + 0.0001:
				return [null, "%s must be between %s and %s" % [key, str(spec["min"]), str(spec["max"])]]
			return [clampf(snappedf(f, FLOAT_STEP), float(spec["min"]), float(spec["max"])), ""]
		TYPE_BOOL:
			if value is bool:
				return [value, ""]
			var s := str(value).strip_edges().to_lower()
			if s in ["1", "true", "on", "yes"]:
				return [true, ""]
			if s in ["0", "false", "off", "no"]:
				return [false, ""]
			return [null, "%s needs true or false, got '%s'" % [key, str(value)]]
		TYPE_STRING:
			var s := str(value).strip_edges()
			if not (spec["options"] as PackedStringArray).has(s):
				return [null, "%s must be one of %s" % [key, ", ".join(spec["options"])]]
			return [s, ""]
	return [null, "unsupported setting type for '%s'" % key]


## Bot text for a value: floats as numbers, bools as 1/0.
static func format_value(v: Variant) -> String:
	if v is bool:
		return "1" if v else "0"
	return str(v)


func lines() -> PackedStringArray:
	var out := PackedStringArray()
	for k in KEYS:
		out.append("%s=%s" % [k, format_value(_values[k])])
	return out


# ---- window layout ---------------------------------------------------------------------

## Records one window's rect and minimised flag (no file I/O; save() writes it).
func record_window(id: String, rect: Rect2, minimized: bool = false) -> void:
	_layout[id] = {"pos": rect.position, "size": rect.size, "minimized": minimized}


## Records every window the manager has open (rect and minimised state).
func save_layout(wm: Control) -> void:
	for id in wm.ids():
		var w: Control = wm.window(id)
		if w != null:
			record_window(id, Rect2(w.position, w.size), not w.visible)


## {pos: Vector2, size: Vector2, minimized: bool} for a window id, {} when none is saved.
func layout_for(id: String) -> Dictionary:
	return (_layout[id] as Dictionary).duplicate() if _layout.has(id) else {}


func layout_ids() -> PackedStringArray:
	var out := PackedStringArray(_layout.keys())
	out.sort()
	return out


func clear_layout() -> void:
	_layout.clear()


# ---- file ------------------------------------------------------------------------------

## Reads `p` (remembered as `path` for save()). A missing file is OK and leaves the defaults;
## a value that does not validate keeps its default and is listed in `errors`.
func load(p: String = DEFAULT_PATH) -> Error:
	path = p
	errors.clear()
	var before := _values.duplicate()
	for k in KEYS:
		_values[k] = SPEC[k]["default"]
	_layout.clear()
	var err := OK
	if FileAccess.file_exists(p):
		var text := FileAccess.get_file_as_string(p)
		var data: Variant = JSON.parse_string(text)
		if not data is Dictionary:
			errors.append("%s is not a JSON object" % p)
			err = ERR_PARSE_ERROR
		else:
			_read(data as Dictionary)
	for k in KEYS:
		if before[k] != _values[k]:
			changed.emit(k)
	return err


func _read(data: Dictionary) -> void:
	var settings: Variant = data.get("settings", {})
	if settings is Dictionary:
		for k: Variant in (settings as Dictionary):
			var key := str(k)
			var r := _coerce(key, settings[k])
			if r[1] != "":
				errors.append(r[1])
			else:
				_values[key] = r[0]
	var layout: Variant = data.get("layout", {})
	if layout is Dictionary:
		for id: Variant in (layout as Dictionary):
			var e: Variant = layout[id]
			if not e is Dictionary:
				errors.append("layout %s is not an object" % str(id))
				continue
			var pos: Variant = _vec(e.get("pos"))
			var sz: Variant = _vec(e.get("size"))
			if pos == null or sz == null:
				errors.append("layout %s needs pos and size as [x, y]" % str(id))
				continue
			_layout[str(id)] = {"pos": pos, "size": sz, "minimized": bool(e.get("minimized", false))}


static func _vec(v: Variant) -> Variant:
	if v is Array and (v as Array).size() == 2 and (v[0] is float or v[0] is int) and (v[1] is float or v[1] is int):
		return Vector2(float(v[0]), float(v[1]))
	return null


func to_dict() -> Dictionary:
	var s := {}
	for k in KEYS:
		s[k] = _values[k]
	var l := {}
	for id: String in _layout:
		var e: Dictionary = _layout[id]
		l[id] = {"pos": [e["pos"].x, e["pos"].y], "size": [e["size"].x, e["size"].y],
			"minimized": e["minimized"]}
	return {"version": FILE_VERSION, "settings": s, "layout": l}


## Writes `path` atomically: <path>.tmp, flush and close, then rename over the target.
func save() -> Error:
	var dir := path.get_base_dir()
	if dir != "" and not DirAccess.dir_exists_absolute(dir):
		var mk := DirAccess.make_dir_recursive_absolute(dir)
		if mk != OK:
			return mk
	var tmp := path + ".tmp"
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null:
		return FileAccess.get_open_error()
	f.store_string(JSON.stringify(to_dict(), "\t") + "\n")
	f.flush()
	var werr := f.get_error()
	f.close()
	if werr != OK:
		DirAccess.remove_absolute(ProjectSettings.globalize_path(tmp))
		return werr
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(tmp), ProjectSettings.globalize_path(path))


# ---- bot -------------------------------------------------------------------------------

## ui settings list | get <key> | set <key> <value> | reset | save | path
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false, 2)
	var cmd := "list" if words.is_empty() else words[0]
	match cmd:
		"list":
			return "\n".join(lines())
		"get":
			if words.size() != 2:
				return "error: usage: get <key>"
			if not SPEC.has(words[1]):
				return "error: unknown setting '%s'" % words[1]
			return "%s=%s" % [words[1], format_value(_values[words[1]])]
		"set":
			if words.size() != 3:
				return "error: usage: set <key> <value>"
			var e := set_value(words[1], words[2])
			if e != "":
				return "error: " + e
			return "%s=%s" % [words[1], format_value(_values[words[1]])]
		"reset":
			reset()
			return "\n".join(lines())
		"save":
			var err := save()
			if err != OK:
				return "error: save failed (%s)" % error_string(err)
			return "saved=" + path
		"path":
			return "path=%s\nexists=%d" % [path, int(FileAccess.file_exists(path))]
	return "error: unknown settings command '%s'" % cmd
