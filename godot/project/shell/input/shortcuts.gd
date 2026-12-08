extends Node
## ReImagined (Godot shell): desktop keyboard shortcuts (docs/reimagined/GODOT_SHELL.md,
## "Keyboard and accessibility"). Every combo uses Ctrl or Alt, so ordinary typing (letters,
## Enter, Backspace) still reaches the focused window, the classic game view included.
## Combos are caught in _input (before the focused control eats them); while a TextEdit has
## focus, actions marked "defer_in_text" wait for _shortcut_input so the editor's own binding
## wins. Each action is callable by name: run(action); register() adds actions from outside
## the shell (main.gd: Ctrl+D disconnects, as in the classic game).

signal action_run(action: String, result: String)

## name -> {keys: combos, desc}. Order is the order `ui keys` lists them.
const ACTIONS := [
	{"name": "cycle", "keys": ["ctrl+tab", "alt+quoteleft"], "desc": "Focus the next window"},
	{"name": "close", "keys": ["ctrl+w"], "desc": "Close the focused window"},
	{"name": "minimise", "keys": ["ctrl+m"], "desc": "Minimise the focused window"},
	{"name": "notifications", "keys": ["ctrl+n"], "desc": "Show or hide the notification panel"},
	{"name": "dock", "keys": ["ctrl+f3"], "desc": "Focus the dock (arrows move, Enter opens, Esc leaves)"},
	{"name": "settings", "keys": ["ctrl+comma"], "desc": "Open Settings (when a settings app exists)",
		"defer_in_text": true},
]

const SYMBOLS := {",": "comma", "`": "quoteleft", ".": "period", "/": "slash", ";": "semicolon",
	"-": "minus", "=": "equal", "'": "apostrophe", " ": "space"}

var desktop: Control = null     # the shell desktop (wm, dock, notify, apps, open_app)
var last_action := ""           # the last action run, by key or by name ("" before any)
## Actions the shell does not know, added with register() (main.gd: Ctrl+D disconnects).
var _extra: Array[Dictionary] = []


func _init(desk: Control = null) -> void:
	name = "shortcuts"
	desktop = desk


func _input(event: InputEvent) -> void:
	var k := event as InputEventKey
	if k == null or not k.pressed:
		return
	var action := action_for_event(k)
	if action == "" or (_entry(action).get("defer_in_text", false) and _focus_is_text_edit()):
		return
	if _run_from_key(action):
		get_viewport().set_input_as_handled()


func _shortcut_input(event: InputEvent) -> void:
	var k := event as InputEventKey
	if k == null or not k.pressed:
		return
	var action := action_for_event(k)
	if action != "" and _run_from_key(action):
		get_viewport().set_input_as_handled()


func _run_from_key(action: String) -> bool:
	return not run(action).begins_with("error:")


func _focus_is_text_edit() -> bool:
	if not is_inside_tree():
		return false
	return get_viewport().gui_get_focus_owner() is TextEdit


# ---- table ---------------------------------------------------------------------------

## Adds an action: fn() returns the reply ("error: ..." when it did nothing, so the key passes on).
func register(action: String, keys: Array, desc: String, fn: Callable) -> void:
	_extra = _extra.filter(func(a: Dictionary) -> bool: return a["name"] != action)
	_extra.append({"name": action, "keys": keys, "desc": desc, "fn": fn})


func _all() -> Array:
	return ACTIONS + _extra


func actions() -> PackedStringArray:
	var out := PackedStringArray()
	for a in _all():
		out.append(a["name"])
	return out


func has_action(action: String) -> bool:
	return not _entry(action).is_empty()


func _entry(action: String) -> Dictionary:
	for a in _all():
		if a["name"] == action:
			return a
	return {}


## The action an event triggers ("" if none). Modifiers must match exactly, so Ctrl+Shift+W
## and a plain W do nothing. Auto-repeat counts (holding Ctrl+Tab keeps cycling).
func action_for_event(k: InputEventKey) -> String:
	if not (k.ctrl_pressed or k.alt_pressed):
		return ""
	var code := k.keycode if k.keycode != KEY_NONE else k.physical_keycode
	for a in _all():
		for combo: String in a["keys"]:
			var want := parse_combo(combo)
			if want != null and want.keycode == code and want.ctrl_pressed == k.ctrl_pressed \
					and want.alt_pressed == k.alt_pressed and want.shift_pressed == k.shift_pressed \
					and want.meta_pressed == k.meta_pressed:
				return a["name"]
	return ""


## "ctrl+w", "alt+`", "ctrl+comma", "shift+tab", "enter", "a" -> a pressed InputEventKey, or
## null for an unknown key name. Plain printable keys get a unicode value so text fields and the
## classic game view receive them as typing.
static func parse_combo(combo: String) -> InputEventKey:
	var s := combo.strip_edges().to_lower()
	if s == "":
		return null
	var parts: PackedStringArray
	if s.ends_with("++"):
		parts = s.substr(0, s.length() - 2).split("+", false)
		parts.append("plus")
	else:
		parts = s.split("+", false)
	if parts.is_empty():
		return null
	var ev := InputEventKey.new()
	ev.pressed = true
	for i in parts.size() - 1:
		match parts[i]:
			"ctrl", "control":
				ev.ctrl_pressed = true
			"alt":
				ev.alt_pressed = true
			"shift":
				ev.shift_pressed = true
			"meta", "cmd", "super":
				ev.meta_pressed = true
			_:
				return null
	var key_name: String = parts[parts.size() - 1]
	key_name = SYMBOLS.get(key_name, key_name)
	var code := OS.find_keycode_from_string(key_name)
	if code == KEY_NONE:
		return null
	ev.keycode = code
	ev.physical_keycode = code
	if not (ev.ctrl_pressed or ev.alt_pressed or ev.meta_pressed) and code >= 32 and code < 127:
		var ch := String.chr(code)
		ev.unicode = (ch.to_upper() if ev.shift_pressed else ch.to_lower()).unicode_at(0)
	return ev


## The canonical combo text for an event ("ctrl+w"), for replies.
static func combo_text(k: InputEventKey) -> String:
	var mods := PackedStringArray()
	if k.ctrl_pressed:
		mods.append("ctrl")
	if k.alt_pressed:
		mods.append("alt")
	if k.shift_pressed:
		mods.append("shift")
	if k.meta_pressed:
		mods.append("meta")
	mods.append(OS.get_keycode_string(k.keycode).to_lower())
	return "+".join(mods)


# ---- actions -------------------------------------------------------------------------

## Runs an action by name. Replies "action=<name>" plus what it did, or "error: ...".
func run(action: String) -> String:
	var r := _run(action)
	if not r.begins_with("error:"):
		last_action = action
	action_run.emit(action, r)
	return r


func _run(action: String) -> String:
	if desktop == null:
		return "error: no desktop"
	var wm: Control = desktop.wm
	var extra := _entry(action)
	if extra.has("fn"):
		return str((extra["fn"] as Callable).call())
	match action:
		"cycle":
			var before: String = wm.focused()
			var id: String = wm.cycle()
			if id == "":
				return "error: no visible window"
			return "action=cycle\nfocused=%s\nprevious=%s" % [id, before]
		"close", "minimise":
			var id: String = wm.focused()
			if id == "":
				return "error: no focused window"
			if action == "close":
				wm.close(id)
			else:
				wm.minimize(id)
			return "action=%s\nwindow=%s\nfocused=%s" % [action, id, wm.focused()]
		"notifications":
			var open: bool = desktop.notify.toggle_panel()
			return "action=notifications\npanel=%d" % int(open)
		"dock":
			var id: String = desktop.dock.focus_keyboard()
			if id == "":
				return "error: the dock has no buttons"
			return "action=dock\nfocus=dock_" + id
		"settings":
			if not desktop.apps.has("settings"):
				return "error: no settings app"
			desktop.open_app("settings")
			return "action=settings\nfocused=" + str(wm.focused())
	return "error: unknown action '%s'" % action


# ---- bot -------------------------------------------------------------------------------

## `ui keys`: one action|combos|description line per action.
func list_text() -> String:
	var out := ""
	for a in _all():
		out += "%s|%s|%s\n" % [a["name"], ",".join(a["keys"]), a["desc"]]
	return out


## `ui key <action|combo>`: an action name runs directly; a combo is pushed as a real key press
## and release through the viewport (the same path a keyboard takes).
func key_command(arg: String) -> String:
	var a := arg.strip_edges()
	if a == "":
		return "error: usage: key <action|combo>"
	if has_action(a):
		return run(a)
	return push_key(a)


func push_key(combo: String) -> String:
	var ev := parse_combo(combo)
	if ev == null:
		return "error: unknown key '%s'" % combo
	if not is_inside_tree():
		return "error: shortcuts are not in the scene tree"
	var vp := get_viewport()
	last_action = ""
	vp.push_input(ev, true)
	var up := ev.duplicate() as InputEventKey
	up.pressed = false
	vp.push_input(up, true)
	return "key=%s\naction=%s" % [combo_text(ev), last_action if last_action != "" else "-"]
