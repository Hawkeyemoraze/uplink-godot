extends VBoxContainer
## ReImagined (Godot front end): the world map app (apps.json id "network").
## Draws what map.locations returns (gateway, known links, the route) over the GlassWire world
## map, and connects with connection.connect / connection.disconnect. Talks to the game only
## through the CoreClient (docs/reimagined/COMMANDS.md). Bot: "ui app network <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")
const MAP_TEXTURE := "res://assets/maps/worldmap.png"
const DOT := 4.0            # location dot radius
const PICK := 9.0           # click distance for a dot

var client: Node = null
var desktop: Control = null

var map_rect: TextureRect
var overlay: Control
var info: Label
var hops: SpinBox
var connect_button: Button
var disconnect_button: Button
var status: Label

var data := {}              # last map.locations result
var selected := ""          # selected ip
var hovered := ""
var refreshes := 0


func _init() -> void:
	name = "MapApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	map_rect = TextureRect.new()
	map_rect.name = "Map"
	map_rect.texture = load(MAP_TEXTURE) as Texture2D
	map_rect.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	map_rect.stretch_mode = TextureRect.STRETCH_SCALE
	map_rect.size_flags_vertical = Control.SIZE_EXPAND_FILL
	map_rect.custom_minimum_size = Vector2(320, 160)
	map_rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(map_rect)

	overlay = Control.new()
	overlay.name = "Overlay"
	overlay.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	overlay.mouse_filter = Control.MOUSE_FILTER_STOP
	overlay.tooltip_text = "World map: click a location to select it, double-click to connect"
	overlay.draw.connect(_draw_overlay)
	overlay.gui_input.connect(_on_map_input)
	map_rect.add_child(overlay)

	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", Tokens.SPACE_S)
	info = Label.new()
	info.name = "Info"
	info.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	info.clip_text = true
	row.add_child(info)
	var hops_label := Label.new()
	hops_label.text = "Bounces"
	hops_label.theme_type_variation = "DimLabel"
	row.add_child(hops_label)
	hops = SpinBox.new()
	hops.name = "Hops"
	hops.min_value = 0
	hops.max_value = 16
	hops.value = 2
	hops.tooltip_text = "Bounces: how many known computers the route goes through"
	row.add_child(hops)
	connect_button = Button.new()
	connect_button.name = "Connect"
	connect_button.text = "Connect"
	connect_button.pressed.connect(_connect)
	row.add_child(connect_button)
	disconnect_button = Button.new()
	disconnect_button.name = "Disconnect"
	disconnect_button.text = "Disconnect"
	disconnect_button.pressed.connect(_disconnect)
	row.add_child(disconnect_button)
	add_child(row)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.clip_text = true
	add_child(status)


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
	match str(ev.get("type", "")):
		"connection.changed", "session.started", "mission.added", "message.received":
			refresh()


func refresh() -> void:
	refreshes += 1
	data = client.result("map.locations") if client != null else {}
	if selected != "" and _find(selected).is_empty():
		selected = ""
	_update_controls()
	overlay.queue_redraw()


func locations() -> Array:
	return data.get("locations", [])


func _find(ip: String) -> Dictionary:
	for l: Dictionary in locations():
		if str(l["ip"]) == ip:
			return l
	return {}


## Map coordinates (virtual) to overlay pixels.
func to_screen(loc: Dictionary) -> Vector2:
	var w := float(data.get("width", 594))
	var h := float(data.get("height", 315))
	return Vector2(float(loc.get("x", 0)) / w * overlay.size.x, float(loc.get("y", 0)) / h * overlay.size.y)


func pick(pos: Vector2) -> String:
	var best := ""
	var best_d := PICK
	for l: Dictionary in locations():
		var d := to_screen(l).distance_to(pos)
		if d <= best_d:
			best_d = d
			best = str(l["ip"])
	return best


func _on_map_input(ev: InputEvent) -> void:
	if ev is InputEventMouseMotion:
		var h := pick((ev as InputEventMouseMotion).position)
		if h != hovered:
			hovered = h
			var l := _find(h)
			overlay.tooltip_text = "%s\n%s" % [l["computer"], l["ip"]] if not l.is_empty() else "World map: click a location to select it, double-click to connect"
			overlay.queue_redraw()
	elif ev is InputEventMouseButton:
		var mb := ev as InputEventMouseButton
		if mb.pressed and mb.button_index == MOUSE_BUTTON_LEFT:
			select(pick(mb.position))
			if mb.double_click and selected != "":
				_connect()


func select(ip: String) -> void:
	selected = ip
	_update_controls()
	overlay.queue_redraw()


func _update_controls() -> void:
	var connected := bool(data.get("connected", false))
	var route: Array = data.get("route", [])
	var l := _find(selected)
	if not l.is_empty():
		info.text = "%s  (%s)" % [l["computer"], l["ip"]]
	elif connected and route.size() > 0:
		var target := _find(str(route.back()))
		info.text = "Connected to %s" % (target.get("computer", route.back()))
	else:
		info.text = "Click a location to select it."
	connect_button.disabled = l.is_empty() or connected
	disconnect_button.disabled = not connected


func _draw_overlay() -> void:
	if data.is_empty():
		return
	var accent: Color = Tokens.ACCENTS.get("network", Tokens.ACCENT_DEFAULT)
	# the route: gateway first, target last
	var route: Array = data.get("route", [])
	var points := PackedVector2Array()
	var gw: Dictionary = data.get("gateway", {})
	for ip in route:
		var l := _find(str(ip))
		if l.is_empty() and str(ip) == str(gw.get("ip", "")):
			l = gw
		if not l.is_empty():
			points.append(to_screen(l))
	if points.size() >= 2:
		overlay.draw_polyline(points, Tokens.WARNING if data.get("connected", false) else Tokens.TEXT_DIM, 2.0, true)   # fixed palette: drawn over the dark world map
	for l: Dictionary in locations():
		var p := to_screen(l)
		var c: Color = Tokens.WARNING if l.get("in_route", false) else (accent if l.get("colored", false) else Tokens.TEXT)   # fixed palette: drawn over the dark world map
		overlay.draw_circle(p, DOT, c)
		if str(l["ip"]) == selected:
			overlay.draw_arc(p, DOT + 4.0, 0.0, TAU, 24, Tokens.FOCUS, 2.0, true)   # fixed palette: drawn over the dark world map
		elif str(l["ip"]) == hovered:
			overlay.draw_arc(p, DOT + 3.0, 0.0, TAU, 24, Tokens.TEXT_DIM, 1.0, true)   # fixed palette: drawn over the dark world map
	if not gw.is_empty():
		var g := to_screen(gw)
		overlay.draw_rect(Rect2(g - Vector2(DOT, DOT), Vector2(DOT, DOT) * 2.0), Tokens.SUCCESS)   # fixed palette: drawn over the dark world map


func _connect() -> void:
	if selected == "" or client == null:
		return
	_report(client.run("connection.connect", {"ip": selected, "hops": int(hops.value)}), "Connected to %s" % selected)


func _disconnect() -> void:
	if client == null:
		return
	_report(client.run("connection.disconnect"), "Disconnected")


func _report(r: Dictionary, ok_text: String) -> void:
	var ok := bool(r.get("ok", false))
	status.text = ok_text if ok else str(r.get("error", {}).get("message", r.get("error", {}).get("code", "error")))
	status.set_meta("code", "ok" if ok else str(r.get("error", {}).get("code", "")))
	refresh()


## Bot: state | list | select <ip> | click <ip> (clicks the dot on the map) | hops <n> | connect | disconnect | refresh
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			return "locations=%d\nselected=%s\nconnected=%d\nroute=%s\nconnect_enabled=%d\ndisconnect_enabled=%d\nhops=%d\ncode=%s\nstatus=%s\ninfo=%s\n" % [
				locations().size(), selected, int(data.get("connected", false)), ",".join(PackedStringArray(data.get("route", []))),
				int(not connect_button.disabled), int(not disconnect_button.disabled), int(hops.value),
				str(status.get_meta("code", "")), status.text, info.text]
		"list":
			var out := ""
			for l: Dictionary in locations():
				var p := to_screen(l)
				out += "%s|%s|%d|%d|%d|%d\n" % [l["ip"], l["computer"], int(l["x"]), int(l["y"]), int(p.x), int(p.y)]
			return out
		"select":
			if words.size() < 2 or _find(words[1]).is_empty():
				return "error: no location '%s' on the map\n" % (words[1] if words.size() > 1 else "")
			select(words[1])
			return bot("state")
		"click":
			# a real click on the dot, through the same input handler the mouse uses
			var l := _find(words[1] if words.size() > 1 else "")
			if l.is_empty():
				return "error: no location '%s' on the map\n" % (words[1] if words.size() > 1 else "")
			var mb := InputEventMouseButton.new()
			mb.button_index = MOUSE_BUTTON_LEFT
			mb.pressed = true
			mb.position = to_screen(l)
			_on_map_input(mb)
			return bot("state")
		"hops":
			hops.value = int(words[1]) if words.size() > 1 else 2
			return bot("state")
		"connect":
			if connect_button.disabled:
				return "error: Connect is disabled\n" + bot("state")
			connect_button.pressed.emit()
			return bot("state")
		"disconnect":
			if disconnect_button.disabled:
				return "error: Disconnect is disabled\n" + bot("state")
			disconnect_button.pressed.emit()
			return bot("state")
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
	return "error: unknown map command '%s'\n" % cmd
