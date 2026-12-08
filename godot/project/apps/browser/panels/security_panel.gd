extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): the security screen (remote.screen kind "security", an admin page on
## Uplink Internal Services, the Global Criminal Database and company internal services machines). Lists
## the computer's security systems (proxy, firewall, encryption, monitor) with their level and state
## (security.view); each row's Enable / Disable presses that system's status button on the screen
## (security.toggle): a running proxy refuses every change, a running monitor starts a trace.
## Bot (ui app browser <word>): systems | toggle <index|name|type>.
## State: security_systems, security_proxy, security_monitor, security.<i>=<name>|<level>|<on|off|bypassed>.

var header: Label
var note: Label
var grid: GridContainer
var view := {}               # security.view
var toggles := {}            # system index -> its Enable / Disable button


func _init() -> void:
	super._init()
	name = "SecurityPanel"
	header = label("Security systems", "HeaderLabel")
	header.name = "SecurityHeader"
	add_child(header)
	note = label("", "DimLabel")
	note.name = "SecurityNote"
	add_child(note)
	grid = GridContainer.new()
	grid.name = "SecuritySystems"
	grid.columns = 4
	grid.add_theme_constant_override("h_separation", Tokens.SPACE_L)
	grid.add_theme_constant_override("v_separation", Tokens.SPACE_S)
	add_child(grid)


func kinds() -> PackedStringArray:
	return PackedStringArray(["security"])


func show_screen(_screen: Dictionary, _first: bool) -> void:
	_read()


func _read() -> void:
	var r := run("security.view")
	view = r["result"] if r.get("ok", false) else {}
	for c in grid.get_children():
		grid.remove_child(c)
		c.queue_free()
	toggles = {}
	var systems: Array = view.get("systems", [])
	header.text = "Security systems" if systems.size() > 0 else "No security systems installed"
	for s: Dictionary in systems:
		var i := int(s.get("index", -1))
		var n := label(str(s.get("name", "")))
		n.autowrap_mode = TextServer.AUTOWRAP_OFF
		n.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		grid.add_child(n)
		var lv := label("Level %d" % int(s.get("level", 0)), "DimLabel")
		lv.autowrap_mode = TextServer.AUTOWRAP_OFF
		grid.add_child(lv)
		var st := label(_status_text(s))
		st.name = "Status%d" % i
		st.autowrap_mode = TextServer.AUTOWRAP_OFF
		st.add_theme_color_override("font_color", Tokens.c(_status_colour(s)))
		grid.add_child(st)
		var on: bool = s.get("enabled", false)
		var b := button("Disable" if on else "Enable", "Switch the %s %s (as clicking its status on the screen does)" % [str(s.get("name", "")), "off" if on else "on"],
				func() -> void: toggle(i))
		b.name = "Toggle%d" % i
		b.disabled = not s.get("button", true)
		grid.add_child(b)
		toggles[i] = b
	var notes := PackedStringArray()
	if view.get("proxy_running", false):
		notes.append("The proxy is running: the computer refuses every change here, its own switch included.")
	if view.get("monitor_running", false):
		notes.append("The monitor is running: a change starts a trace.")
	note.text = " ".join(notes)
	note.visible = notes.size() > 0
	note.add_theme_color_override("font_color", Tokens.c("warning"))


func _status_text(s: Dictionary) -> String:
	if s.get("bypassed", false):
		return "Bypassed"
	return "Enabled" if s.get("enabled", false) else "Disabled"


func _status_colour(s: Dictionary) -> String:
	if s.get("bypassed", false):
		return "warning"
	return "success" if s.get("enabled", false) else "text_dim"


func toggle(i: int) -> void:
	var r := run("security.toggle", {"index": i})
	if r.get("ok", false):
		var res: Dictionary = r["result"]
		var what := ""
		for s: Dictionary in res.get("systems", []):
			if int(s.get("index", -1)) == i:
				what = "%s %s." % [str(s.get("name", "")), "enabled" if s.get("enabled", false) else "disabled"]
		if res.get("trace_started", false):
			what += " The monitor noticed: a trace has started."
		set_status("", what)
	else:
		fail(r)
	_read()


## The row for <index|name|type> ("" none).
func _find(want: String) -> int:
	for s: Dictionary in view.get("systems", []):
		if (want.is_valid_int() and int(want) == int(s.get("index", -1))) or str(s.get("name", "")).to_lower() == want.to_lower() \
				or str(s.get("type", "")) == want.to_lower():
			return int(s.get("index", -1))
	return -1


func state() -> String:
	var out := "security_systems=%d\nsecurity_proxy=%d\nsecurity_monitor=%d\n" % [toggles.size(),
			int(view.get("proxy_running", false)), int(view.get("monitor_running", false))]
	for s: Dictionary in view.get("systems", []):
		out += "security.%d=%s|%d|%s\n" % [int(s.get("index", -1)), str(s.get("name", "")), int(s.get("level", 0)),
				"bypassed" if s.get("bypassed", false) else ("on" if s.get("enabled", false) else "off")]
	return out


func bot(words: PackedStringArray) -> String:
	match words[0] if words.size() > 0 else "":
		"systems":
			var out := ""
			for s: Dictionary in view.get("systems", []):
				out += "%d|%s|level %d|%s\n" % [int(s.get("index", -1)), str(s.get("name", "")), int(s.get("level", 0)), _status_text(s)]
			return out
		"toggle":
			var i := _find(" ".join(words.slice(1)))
			if i < 0 or not toggles.has(i):
				return "error: toggle <index|name|type> (see systems)\n"
			return press(toggles[i], "toggle")
	return super.bot(words)
