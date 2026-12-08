extends VBoxContainer
## ReImagined (Godot front end): the Monitor app (apps.json id "monitor"), the HUD at a glance:
## game date, agent, balance and rating, the connection, an active trace, mail and missions,
## and the gateway when the core offers gateway.state. Talks to the game only through the
## CoreClient (game.state, gateway.state, events; docs/reimagined/COMMANDS.md).
## Bot: "ui app monitor <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null

var rows := {}              # key -> value Label
var trace_bar: ProgressBar
var state := {}             # last game.state result
var gateway := {}           # last gateway.state result ({} when the command is not there)
var refreshes := 0


func _init() -> void:
	name = "MonitorApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	var grid := GridContainer.new()
	grid.name = "Grid"
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", Tokens.SPACE_L)
	grid.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
	for key: String in ["date", "agent", "balance", "rating", "connection", "route", "mail", "missions", "gateway", "cpu", "memory", "modem"]:
		var k := Label.new()
		k.text = key.capitalize()
		k.theme_type_variation = "DimLabel"
		grid.add_child(k)
		var v := Label.new()
		v.name = "Value_" + key
		v.clip_text = true
		v.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		grid.add_child(v)
		rows[key] = v
	add_child(grid)
	var trace_label := Label.new()
	trace_label.text = "Trace"
	trace_label.theme_type_variation = "DimLabel"
	add_child(trace_label)
	trace_bar = ProgressBar.new()
	trace_bar.name = "Trace"
	trace_bar.min_value = 0
	trace_bar.max_value = 100
	trace_bar.show_percentage = true
	add_child(trace_bar)


func shell_ready(desk: Control) -> void:
	desktop = desk
	open(desk.client)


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
	if t.begins_with("agent.") or t.begins_with("connection.") or t.begins_with("trace.") or t.begins_with("message.") \
			or t.begins_with("mission.") or t.begins_with("session.") or t == "world.day" or t.begins_with("gateway.") or t == "shop.bought":
		refresh()


## The clock moves without events; the shell's frame loop keeps the date current.
func _process(_delta: float) -> void:
	if client != null and Engine.get_process_frames() % 30 == 0:
		_read_state()
		_show()


func refresh() -> void:
	refreshes += 1
	_read_state()
	gateway = {}
	if client != null:
		var g: Dictionary = client.run("gateway.state")
		if g.get("ok", false):
			gateway = g["result"]
	_show()


func _read_state() -> void:
	state = client.result("game.state") if client != null else {}


func _show() -> void:
	if not state.get("running", false):
		for key: String in rows:
			rows[key].text = ""
		rows["agent"].text = "No agent logged in"
		trace_bar.value = 0
		return
	rows["date"].text = str(state.get("date", ""))
	rows["agent"].text = str(state.get("handle", ""))
	rows["balance"].text = "%d c" % int(state.get("balance", 0))
	rows["rating"].text = str(state.get("rating_name", state.get("rating", "")))
	var remote: Dictionary = state.get("remote", {})
	if remote.get("connected", false):
		rows["connection"].text = "%s  (%s)" % [remote.get("computer", ""), remote.get("ip", "")]
	else:
		rows["connection"].text = "Not connected"
	var trace: Dictionary = state.get("trace", {})
	rows["route"].text = "%d hops" % int(trace.get("hops", 0)) if remote.get("connected", false) else ""
	rows["mail"].text = str(int(state.get("messages", 0)))
	rows["missions"].text = str(int(state.get("missions", 0)))
	trace_bar.value = float(trace.get("progress", 0)) * 100.0 / max(1.0, float(trace.get("hops", 1))) if trace.get("active", false) else 0.0
	trace_bar.modulate = Tokens.c("danger") if trace.get("active", false) else Color.WHITE
	if gateway.is_empty():
		for key: String in ["gateway", "cpu", "memory", "modem"]:
			rows[key].text = "-"
	else:
		# gateway.state (command layer): model {name, ...}, cpu {speed, count, ...},
		# memory {size, used, ...}, modem {type, speed, ...}; anything else is shown as given
		var model: Variant = gateway.get("model", "")
		rows["gateway"].text = str(model.get("name", "")) if model is Dictionary else str(model)
		var cpu: Variant = gateway.get("cpu", "")
		rows["cpu"].text = "%d x %s" % [int(cpu.get("count", 1)), str(cpu.get("speed", ""))] if cpu is Dictionary and cpu.has("speed") else _join(cpu)
		var mem: Variant = gateway.get("memory", "")
		rows["memory"].text = "%s / %s Gq" % [str(mem.get("used", 0)), str(mem.get("size", 0))] if mem is Dictionary and mem.has("size") else _join(mem)
		var modem: Variant = gateway.get("modem", "")
		rows["modem"].text = "%s (%s)" % [str(modem.get("type", "")), str(modem.get("speed", ""))] if modem is Dictionary and modem.has("type") else _join(modem)


func _join(v: Variant) -> String:
	if v is Dictionary:
		var parts := PackedStringArray()
		for k: String in v:
			parts.append("%s %s" % [k, str(v[k])])
		return ", ".join(parts)
	if v is Array:
		return ", ".join(PackedStringArray(v.map(func(x: Variant) -> String: return str(x))))
	return str(v)


## Bot: state (every row as key=value, plus trace and refreshes) | refresh
func bot(args: String) -> String:
	var cmd := args.strip_edges()
	match cmd:
		"", "state":
			var out := ""
			for key: String in rows:
				out += "%s=%s\n" % [key, rows[key].text]
			return out + "trace=%d\ngateway_state=%d\nrefreshes=%d\n" % [int(trace_bar.value), int(not gateway.is_empty()), refreshes]
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
	return "error: unknown monitor command '%s'\n" % cmd
