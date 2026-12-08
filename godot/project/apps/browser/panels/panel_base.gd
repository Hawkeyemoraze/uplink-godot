extends VBoxContainer
## ReImagined (Godot front end): base for a Browser screen panel. A file named
## apps/browser/panels/<name>_panel.gd that extends this draws the remote screen kinds its kinds()
## names (remote.screen "kind"); the Browser loads every such file, shows the panel instead of its
## own list while that screen is open, appends state() to "ui app browser state" (after
## panel=<kind>) and passes it any bot word the Browser does not know. See README.md here.

const Tokens := preload("res://shell/theme/tokens.gd")

var browser: Control = null   # the Browser app: run(), set_status(), fail(), reload()


func _init() -> void:
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL


func setup(b: Control) -> void:
	browser = b


## The remote.screen kinds this panel draws.
func kinds() -> PackedStringArray:
	return PackedStringArray()


## The screen was (re)read: draw it. first = the panel was not shown before this refresh.
func show_screen(_screen: Dictionary, _first: bool) -> void:
	pass


## Extra "key=value\n" lines for "ui app browser state".
func state() -> String:
	return ""


## Bot words for this screen (words[0] is the command). Drive the real controls, then return
## the Browser state (browser.bot("state")) or "error: ...\n".
func bot(words: PackedStringArray) -> String:
	return "error: unknown command '%s' on this screen\n" % (words[0] if words.size() > 0 else "")


# ---- helpers ----

func run(cmd: String, args: Dictionary = {}) -> Dictionary:
	return browser._run(cmd, args) if browser != null else {"ok": false, "error": {"code": "no_core", "message": "no core"}}


func set_status(code: String, text: String) -> void:
	if browser != null:
		browser._set_status(code, text)


func fail(r: Dictionary) -> void:
	if browser != null:
		browser._fail(r)


## Read the screen again (after a command that may move to another screen).
func reload() -> void:
	if browser != null:
		browser.refresh()


func press(b: Button, what: String) -> String:
	return browser._press(b, what) if browser != null else "error: no browser\n"


func button(text: String, tip: String, cb: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.name = text.replace(" ", "")
	b.tooltip_text = tip
	b.pressed.connect(cb)
	return b


func label(text: String, variation := "") -> Label:
	var l := Label.new()
	l.text = text
	if variation != "":
		l.theme_type_variation = variation
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	return l
