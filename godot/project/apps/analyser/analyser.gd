extends VBoxContainer
## ReImagined (Godot front end): the Analyser app (apps.json id "analyser"), the classic local
## "CONNECTION ANALYSER" screen: localhost, the computer you are connected to and its security
## systems (secure, bypassed or disabled; a red mark while the security monitor watches one).
## Select a system and press Bypass to run the bypasser you own for it, as clicking the system
## on the classic analyser does. Needs the HUD_ConnectionAnalysis upgrade, as the HUD does.
## Talks to the game only through the CoreClient (analyser.state, analyser.bypass, events;
## docs/reimagined/COMMANDS.md). Bot: "ui app analyser <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null

var route_label: Label
var systems_list: ItemList
var bypass_button: Button
var status: Label

var state := {}             # last analyser.state result
var refreshes := 0
var _shown_key := ""        # what the list was built from, to rebuild only on change


func _init() -> void:
	name = "AnalyserApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var top := HBoxContainer.new()
	var title := Label.new()
	title.text = "Connection analyser"
	title.theme_type_variation = "HeaderLabel"
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	top.add_child(title)
	var refresh_button := Button.new()
	refresh_button.name = "Refresh"
	refresh_button.text = "Refresh"
	refresh_button.tooltip_text = "Analyse the connection again"
	refresh_button.pressed.connect(refresh)
	top.add_child(refresh_button)
	add_child(top)

	route_label = Label.new()
	route_label.name = "Route"
	route_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(route_label)

	systems_list = ItemList.new()
	systems_list.name = "Systems"
	systems_list.tooltip_text = "Security systems on the computer you are connected to"
	systems_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	systems_list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	add_child(systems_list)

	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", Tokens.SPACE_S)
	bypass_button = Button.new()
	bypass_button.name = "Bypass"
	bypass_button.text = "Bypass"
	bypass_button.pressed.connect(bypass)
	row.add_child(bypass_button)
	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	status.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(status)
	add_child(row)
	_set_status("", "")


## Called by the shell once the window is open.
func shell_ready(desk: Control) -> void:
	desktop = desk
	open(desk.client)


## Attach to a CoreClient (also usable without the shell, e.g. in tests).
func open(core_client: Node) -> void:
	if client != null and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)
	client = core_client
	if client != null:
		client.event.connect(_on_event)
	refresh()


func _exit_tree() -> void:
	if client != null and is_instance_valid(client) and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)


func _on_event(ev: Dictionary) -> void:
	var t := str(ev.get("type", ""))
	if t.begins_with("connection.") or t.begins_with("session.") or t.begins_with("tool.") or t == "shop.bought":
		refresh()


## Systems change without events (a bypass running, the security monitor moving on).
func _process(_delta: float) -> void:
	if client != null and Engine.get_process_frames() % 30 == 0:
		_read()
		_show()


func refresh() -> void:
	refreshes += 1
	_read()
	_shown_key = ""
	_show()


func _read() -> void:
	state = client.result("analyser.state") if client != null else {}


func _systems() -> Array:
	return state.get("systems", [])


func _show() -> void:
	if state.is_empty():
		route_label.text = "No agent logged in"
	elif not state.get("installed", false):
		route_label.text = "The connection analyser is not installed. Buy the HUD_ConnectionAnalysis upgrade from Uplink."
	elif not state.get("connected", false):
		route_label.text = "Localhost (%s): not connected. Connect to a computer to analyse its security." % str(state.get("localhost", ""))
	else:
		route_label.text = "Localhost  ->  %s (%s)" % [str(state.get("computer", "")), str(state.get("ip", ""))]
	route_label.add_theme_color_override("font_color", Tokens.c("text") if state.get("installed", false) else Tokens.c("warning"))

	var key := JSON.stringify(_systems())
	if key == _shown_key:
		return
	_shown_key = key
	var keep := systems_list.get_selected_items()
	systems_list.clear()
	for s: Dictionary in _systems():
		systems_list.add_item(_row_text(s))
		var i := systems_list.item_count - 1
		systems_list.set_item_metadata(i, int(s.get("index", -1)))
		if s.get("monitored", false):
			systems_list.set_item_custom_fg_color(i, Tokens.c("danger"))
		elif not s.get("secure", false):
			systems_list.set_item_custom_fg_color(i, Tokens.c("success"))
	if state.get("connected", false) and state.get("installed", false) and systems_list.item_count == 0:
		systems_list.add_item("No security systems")
		systems_list.set_item_disabled(0, true)
	if not keep.is_empty() and keep[0] < systems_list.item_count and not systems_list.is_item_disabled(keep[0]):
		systems_list.select(keep[0])
	_update_buttons()


func _row_text(s: Dictionary) -> String:
	var st := "Secure"
	if s.get("bypassed", false):
		st = "Bypassed"
	elif not s.get("enabled", true):
		st = "Disabled"
	var text := "%s   level %d   %s" % [str(s.get("name", "")), int(s.get("level", 0)), st]
	if s.get("monitored", false):
		text += "   (monitored)"
	return text


func _selected() -> Dictionary:
	var sel := systems_list.get_selected_items()
	if sel.is_empty() or systems_list.is_item_disabled(sel[0]):
		return {}
	var idx := int(systems_list.get_item_metadata(sel[0]))
	for s: Dictionary in _systems():
		if int(s.get("index", -1)) == idx:
			return s
	return {}


func _update_buttons() -> void:
	var s := _selected()
	if s.is_empty():
		bypass_button.disabled = true
		bypass_button.tooltip_text = "Select a security system first"
	elif float(s.get("bypasser_version", 0)) <= 0:
		bypass_button.disabled = true
		bypass_button.tooltip_text = "You do not own %s" % str(s.get("bypasser", "a bypasser for it"))
	elif not s.get("secure", false):
		bypass_button.disabled = true
		bypass_button.tooltip_text = "This system is not active"
	else:
		bypass_button.disabled = false
		bypass_button.tooltip_text = "Run %s v%s on this system" % [str(s.get("bypasser", "")), str(s.get("bypasser_version", ""))]


func bypass() -> void:
	var s := _selected()
	if s.is_empty():
		_set_status("no_selection", "Select a security system first")
		return
	var r: Dictionary = client.run("analyser.bypass", {"index": int(s["index"])})
	if r.get("ok", false):
		var res: Dictionary = r["result"]
		if res.get("bypassed", false):
			_set_status("", "%s v%s is bypassing %s." % [res.get("title", ""), str(res.get("version", "")), res.get("system", "")])
		else:
			_set_status("too_weak", "%s v%s is too weak for %s (level %d)." % [res.get("title", ""), str(res.get("version", "")), res.get("system", ""), int(res.get("level", 0))])
	else:
		var err: Dictionary = r.get("error", {})
		_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))
	refresh()


func _set_status(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


## Bot: state | systems | select <n> | bypass | refresh
## "bypass" presses the button; the outcome is in "state" (code, status).
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			var sel := systems_list.get_selected_items()
			return "installed=%d\nconnected=%d\ncomputer=%s\nip=%s\nroute=%s\nsystems=%d\nselected=%d\nbypass_enabled=%d\ncode=%s\nstatus=%s\nrefreshes=%d\n" % [
				int(state.get("installed", false)), int(state.get("connected", false)), str(state.get("computer", "")),
				str(state.get("ip", "")), route_label.text, _systems().size(), sel[0] if not sel.is_empty() else -1,
				int(not bypass_button.disabled), str(status.get_meta("code", "")), status.text, refreshes]
		"systems":
			var out := ""
			for i in systems_list.item_count:
				if not systems_list.is_item_disabled(i):
					out += "%d|%s\n" % [int(systems_list.get_item_metadata(i)), systems_list.get_item_text(i)]
			return out
		"select":
			var n := int(words[1]) if words.size() > 1 else 0
			if n < 0 or n >= systems_list.item_count or systems_list.is_item_disabled(n):
				return "error: no system %d\n" % n
			systems_list.select(n)
			systems_list.item_selected.emit(n)
			return "selected=%d\n" % n
		"bypass":
			if bypass_button.disabled:
				return "error: bypass disabled (%s)\n" % bypass_button.tooltip_text
			bypass_button.pressed.emit()
			return "code=%s\nstatus=%s\n" % [str(status.get_meta("code", "")), status.text]
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
	return "error: unknown analyser command '%s' (state|systems|select|bypass|refresh)\n" % cmd
