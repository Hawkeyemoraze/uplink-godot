extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): the LAN view (the classic local LanInterface) as a Browser panel:
## the LAN you are connected to drawn as a node graph from lan.state (systems you know, the links
## between them, your connection through the LAN in the accent colour, where you are, what is
## selected, locks), every system a button (lan.select), and the view's Connect / Back / Reset
## (lan.connect / lan.back / lan.reset) plus your LAN tools (lan.tool).
##
## The LAN is not a remote screen: remote.screen shows the screen of the LAN system you are on.
## kinds() names the pseudo kind "lan", which remote.screen never returns, so the Browser loads this
## panel but does not show it by itself; it is shown when lan.state answers ok (connected to a LAN),
## see wants_screen(). Bot: select <system> | connect | retract | reset | tool <title> [system] | systems.

const POLL_FRAMES := 30
const BOX_MIN := Vector2(44, 26)

## The graph: links and frames drawn behind one Button per system, scaled to fit.
class LanGraph extends Control:
	var panel: Control = null
	var lan := {}
	var buttons := {}          # system index -> Button
	var origin := Vector2.ZERO
	var scale_by := 1.0

	func _init() -> void:
		name = "Graph"
		clip_contents = true
		custom_minimum_size = Vector2(320, 240)
		size_flags_horizontal = Control.SIZE_EXPAND_FILL
		size_flags_vertical = Control.SIZE_EXPAND_FILL
		resized.connect(_layout)

	func set_lan(l: Dictionary) -> void:
		lan = l
		var want := {}
		for s: Dictionary in lan.get("systems", []):
			want[int(s["index"])] = s
		for i: int in buttons.keys():
			if not want.has(i):
				buttons[i].queue_free()
				buttons.erase(i)
		for i: int in want:
			var s: Dictionary = want[i]
			var b: Button = buttons.get(i, null)
			if b == null:
				b = Button.new()
				b.name = "System%d" % i
				b.flat = true
				b.clip_text = true
				b.focus_mode = Control.FOCUS_NONE
				b.pressed.connect(panel.select_system.bind(i))
				add_child(b)
				buttons[i] = b
			b.text = _short(s)
			b.tooltip_text = "%s (system %d)%s%s" % [str(s.get("name", "")), i,
					"\nLocked" if s.get("locked", false) else "", "\nIn your connection" if s.get("in_connection", false) else ""]
			b.add_theme_color_override("font_color", _colour(s))
			b.add_theme_color_override("font_hover_color", Tokens.c("text"))
		_layout()

	func _short(s: Dictionary) -> String:
		var t := str(s.get("type", "unknown"))
		match t:
			"unknown": return "?"
			"mainserver": return "Main"
			"mailserver": return "Mail"
			"fileserver": return "Files"
			"logserver": return "Logs"
			"authentication": return "Auth"
			"isolationbridge": return "Bridge"
			"sessionkeyserver": return "Keys"
			"radiotransmitter": return "Radio Tx"
			"radioreceiver": return "Radio Rx"
			"faxprinter": return "Fax"
		return t.capitalize()

	func _colour(s: Dictionary) -> Color:
		var i := int(s["index"])
		if i == int(lan.get("current", -1)):
			return Tokens.c("success")
		if s.get("locked", false):
			return Tokens.c("danger")
		if str(s.get("visible", "")) == "aware":
			return Tokens.c("text_disabled")
		if s.get("in_connection", false):
			return Tokens.c("focus")
		return Tokens.c("text")

	func _box(s: Dictionary) -> Rect2:
		var p := origin + Vector2(float(s.get("x", 0)), float(s.get("y", 0))) * scale_by
		var sz := Vector2(float(s.get("width", 32)), float(s.get("height", 32))) * scale_by
		sz = sz.max(BOX_MIN)
		return Rect2(p, sz)

	func _layout() -> void:
		var systems: Array = lan.get("systems", [])
		if systems.is_empty() or size.x <= 0.0:
			queue_redraw()
			return
		var lo := Vector2(INF, INF)
		var hi := Vector2(-INF, -INF)
		for s: Dictionary in systems:
			var p := Vector2(float(s.get("x", 0)), float(s.get("y", 0)))
			lo = lo.min(p)
			hi = hi.max(p + Vector2(float(s.get("width", 32)), float(s.get("height", 32))))
		var pad := float(Tokens.SPACE_L)
		var span := (hi - lo).max(Vector2(1, 1))
		var room := (size - Vector2(pad, pad) * 2.0 - BOX_MIN).max(Vector2(1, 1))
		scale_by = minf(1.0, minf(room.x / span.x, room.y / span.y))
		origin = Vector2(pad, pad) - lo * scale_by + (room - span * scale_by).max(Vector2.ZERO) * 0.5
		for s: Dictionary in systems:
			var b: Button = buttons.get(int(s["index"]), null)
			if b != null:
				var r := _box(s)
				b.position = r.position
				b.size = r.size
		queue_redraw()

	func _point(p: Variant) -> Vector2:
		var a: Array = p
		return origin + Vector2(float(a[0]), float(a[1])) * scale_by

	func _draw() -> void:
		draw_rect(Rect2(Vector2.ZERO, size), Tokens.c("surface_pressed"))
		for l: Dictionary in lan.get("links", []):
			var col := Tokens.c("focus") if l.get("in_connection", false) else Tokens.c("border_strong")
			var w := 3.0 if l.get("in_connection", false) else 1.5
			if l.has("from_point") and l.has("to_point"):
				var a := _point(l["from_point"])
				var b := _point(l["to_point"])
				draw_polyline(PackedVector2Array([a, Vector2(b.x, a.y), b]), col, w, true)
			for key in ["from_point", "to_point"]:
				if l.has(key):
					draw_rect(Rect2(_point(l[key]) - Vector2(3, 3), Vector2(6, 6)), col)
		var by := {}
		for s: Dictionary in lan.get("systems", []):
			by[int(s["index"])] = s
			var r := _box(s)
			var fill := Tokens.c("surface_raised") if str(s.get("visible", "")) != "aware" else Tokens.c("surface")
			draw_rect(r, fill)
			draw_rect(r, _colour(s), false, 1.5)
		var sel := int(lan.get("selected", -1))
		if by.has(sel):
			draw_rect(_box(by[sel]).grow(4), Tokens.c("focus"), false, 2.0)
		var tg: int = panel.target if panel != null else -1
		if by.has(tg) and tg != sel:
			draw_rect(_box(by[tg]).grow(4), Tokens.c("info"), false, 1.5)
		var admin := int(lan.get("sysadmin_at", -1))
		if by.has(admin):
			draw_rect(_box(by[admin]).grow(7), Tokens.c("warning"), false, 2.0)


var graph: LanGraph
var info_label: Label
var detail_label: Label
var connect_button: Button
var retract_button: Button
var reset_button: Button
var tool_option: OptionButton
var tool_button: Button
var lan := {}                # lan.state
var target := -1             # the system last clicked: what Run aims a tool at (a click targets even an unknown system)
var _lan_json := ""
var reads := 0


func _init() -> void:
	super()
	name = "LanPanel"
	info_label = label("", "HeaderLabel")
	info_label.name = "LanTitle"
	add_child(info_label)
	graph = LanGraph.new()
	graph.panel = self
	add_child(graph)
	detail_label = label("", "DimLabel")
	detail_label.name = "LanDetail"
	add_child(detail_label)

	var row := HBoxContainer.new()
	row.name = "LanButtons"
	row.add_theme_constant_override("separation", Tokens.SPACE_S)
	connect_button = button("Connect", "Move to the selected system and show its screen", connect_selected)
	connect_button.theme_type_variation = "AccentButton"
	row.add_child(connect_button)
	retract_button = button("Back", "Drop the last system from your connection through the LAN", retract)
	retract_button.name = "LanBack"
	row.add_child(retract_button)
	reset_button = button("Reset", "Start again from where you entered the LAN", reset)
	reset_button.name = "LanReset"
	row.add_child(reset_button)
	var gap := Control.new()
	gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(gap)
	tool_option = OptionButton.new()
	tool_option.name = "LanTool"
	tool_option.tooltip_text = "Your LAN tools"
	row.add_child(tool_option)
	tool_button = button("Run", "Run the LAN tool on the selected system (LAN Scan: on the whole LAN)", run_tool)
	tool_button.name = "RunTool"
	row.add_child(tool_button)
	add_child(row)


func kinds() -> PackedStringArray:
	return PackedStringArray(["lan"])


## Whether the Browser should show this panel now: connected to a LAN (see the header).
func wants_screen(_screen: Dictionary) -> bool:
	return run("lan.state").get("ok", false)


func show_screen(_screen: Dictionary, _first: bool) -> void:
	read()


func read() -> void:
	reads += 1
	var r := run("lan.state")
	if not r.get("ok", false):
		lan = {}
		target = -1
		_lan_json = ""
		info_label.text = "No local area network"
		detail_label.text = str(r.get("error", {}).get("message", ""))
		graph.set_lan({})
		_update_buttons()
		return
	var j := JSON.stringify(r["result"])
	if j == _lan_json:
		return
	_lan_json = j
	lan = r["result"]
	info_label.text = str(lan.get("computer", ""))
	graph.set_lan(lan)
	var sel := _system(int(lan.get("selected", -1)))
	var here := _system(int(lan.get("current", -1)))
	var admin := str(lan.get("sysadmin", "asleep"))
	detail_label.text = "On: %s   Selected: %s%s" % [str(here.get("name", "-")), str(sel.get("name", "-")),
			"" if admin == "asleep" else "   System administrator: %s" % admin]
	detail_label.add_theme_color_override("font_color", Tokens.c("text_dim") if admin == "asleep" else Tokens.c("warning"))
	_fill_tools()
	_update_buttons()


func _system(i: int) -> Dictionary:
	for s: Dictionary in lan.get("systems", []):
		if int(s["index"]) == i:
			return s
	return {}


func _fill_tools() -> void:
	var keep := tool_option.get_item_text(tool_option.selected) if tool_option.selected >= 0 else ""
	tool_option.clear()
	var seen := {}
	for it: Dictionary in run("software.list").get("result", {}).get("items", []):
		var t := str(it.get("title", ""))
		if t.begins_with("LAN_") and not seen.has(t):
			seen[t] = true
			tool_option.add_item(t)
			if t == keep:
				tool_option.select(tool_option.item_count - 1)


func _update_buttons() -> void:
	var has := not lan.is_empty()
	connect_button.disabled = not (has and lan.get("can_connect", false))
	retract_button.disabled = not (has and lan.get("can_back", false))
	reset_button.disabled = retract_button.disabled
	tool_button.disabled = not has or tool_option.item_count == 0


func _after(r: Dictionary) -> bool:
	if not r.get("ok", false):
		fail(r)
		read()
		return false
	set_status("", "")
	_lan_json = ""
	read()
	reload()           # the remote screen may have changed (Connect, Reset)
	return true


func select_system(i: int) -> void:
	target = i
	_after(run("lan.select", {"system": i}))


func connect_selected() -> void:
	_after(run("lan.connect"))


func retract() -> void:
	_after(run("lan.back"))


func reset() -> void:
	_after(run("lan.reset"))


func run_tool() -> void:
	if tool_option.selected < 0:
		set_status("bad_args", "You have no LAN tools")
		return
	var t := tool_option.get_item_text(tool_option.selected)
	var args := {"title": t}
	if t != "LAN_Scan":
		args["system"] = target if target >= 0 else int(lan.get("selected", -1))
	var r := run("lan.tool", args)
	if not r.get("ok", false):
		fail(r)
		return
	set_status("", "%s running" % t)


func _process(_delta: float) -> void:
	if is_visible_in_tree() and browser != null and Engine.get_process_frames() % POLL_FRAMES == 0:
		read()            # tools reveal systems and the system administrator moves over time


func state() -> String:
	var conn := PackedStringArray()
	for c in lan.get("connection", []):
		conn.append(str(int(c)))
	return "lan_ok=%d\nlan_computer=%s\nlan_systems=%d\nlan_links=%d\nlan_buttons=%d\nlan_current=%d\nlan_selected=%d\nlan_target=%d\nlan_connection=%s\nlan_connect_enabled=%d\nlan_back_enabled=%d\nlan_tools=%d\nlan_sysadmin=%s\nlan_reads=%d\n" % [
			int(not lan.is_empty()), str(lan.get("computer", "")), lan.get("systems", []).size(), lan.get("links", []).size(),
			graph.buttons.size(), int(lan.get("current", -1)), int(lan.get("selected", -1)), target, ",".join(conn),
			int(not connect_button.disabled), int(not retract_button.disabled), tool_option.item_count, str(lan.get("sysadmin", "")), reads]


func _do(b: Button, what: String) -> String:
	if b == null or b.disabled or not b.visible:
		return "error: %s is not available\n" % what
	b.pressed.emit()
	var code: String = browser.status.get_meta("code", "") if browser != null and browser.status != null else ""
	return state() + "code=%s\n" % code


func bot(words: PackedStringArray) -> String:
	var cmd := words[0] if words.size() > 0 else ""
	match cmd:
		"select":
			if words.size() < 2 or not words[1].is_valid_int():
				return "error: select <system>\n"
			return _do(graph.buttons.get(int(words[1]), null), "system %s" % words[1])
		"connect":
			return _do(connect_button, "connect")
		"retract":
			return _do(retract_button, "back")
		"reset":
			return _do(reset_button, "reset")
		"tool":
			if words.size() < 2:
				return "error: tool <title> [system]\n"
			var at := -1
			for i in tool_option.item_count:
				if tool_option.get_item_text(i) == words[1]:
					at = i
			if at < 0:
				return "error: you have no %s\n" % words[1]
			tool_option.select(at)
			if words.size() >= 3 and words[2].is_valid_int() and int(words[2]) != target:
				var sel := bot(PackedStringArray(["select", words[2]]))
				if sel.begins_with("error"):
					return sel
			return _do(tool_button, "run")
		"systems":
			var out := ""
			for s: Dictionary in lan.get("systems", []):
				out += "%d|%s|%s|%s|%d|%d\n" % [int(s["index"]), str(s.get("type", "")), str(s.get("visible", "")),
						"locked" if s.get("locked", false) else "", int(s.get("accessible", false)), int(s.get("in_connection", false))]
			return out
	return "error: unknown LAN command '%s' (select|connect|retract|reset|tool|systems)\n" % cmd
