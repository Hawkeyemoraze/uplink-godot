extends VBoxContainer
## ReImagined (Godot front end): the world map app (apps.json id "network").
## Draws what map.locations {all} returns (gateway, every known link with its name, the route) over the
## GlassWire world map, and connects with connection.connect / connection.disconnect. Links the classic map
## hides (a finished mission's target, playtest R49) stay as dim dots so a known link never vanishes.
## The picked route and target live in RouteStore for the session, shared with the Connection app. Click a dot to pick the target;
## right-click (or Shift+click) a dot to add it to the bounce route, as the Connection app's Add does; the
## route goes to connection.connect as "route" (empty: the core picks up to two bounces). The map re-reads
## map.locations on link events and every POLL_FRAMES while shown (new links have no event of their own).
## Talks to the game only through the CoreClient (docs/reimagined/COMMANDS.md). Bot: "ui app network <args>".

const Tokens := preload("res://shell/theme/tokens.gd")
const RouteStore := preload("res://apps/connection/route_store.gd")
const HELP := "World map: click a location to pick it as the target, right-click to add it as a bounce, double-click to connect"
const MAP_TEXTURE := "res://assets/maps/worldmap.png"
const DOT := 4.0            # location dot radius
const PICK := 9.0           # click distance for a dot
const LABEL_SIZE := 11      # dot name font size
const LABEL_MAX := 24       # longer names are cut with an ellipsis
const POLL_FRAMES := 120    # re-read the links this often while the map is shown

var client: Node = null
var desktop: Control = null

var map_rect: TextureRect
var overlay: Control
var info: Label
var route_label: Label
var add_button: Button
var clear_button: Button
var connect_button: Button
var disconnect_button: Button
var status: Label

var data := {}              # last map.locations result
var selected := ""          # selected ip
var hovered := ""
var refreshes := 0
var route: Array = []       # bounces picked on the map, in order (not the gateway, not the target)
var labels_drawn := 0       # dot names drawn last frame (bot/tests)
var label_boxes := {}       # ip -> Rect2 of its drawn name plate (a click on a name picks its dot)
var dot_boxes: Array[Rect2] = []   # every dot and the gateway square, kept free of name plates
var _said_connected := false       # the status line says "Connected to ...": clear it when the link goes
var _signature := ""        # the last map.locations read, to redraw only when it changed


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
	overlay.tooltip_text = HELP
	overlay.draw.connect(_draw_overlay)
	overlay.gui_input.connect(_on_map_input)
	map_rect.add_child(overlay)

	# the target on its own line: next to the buttons its name and address were cut (playtest R12)
	info = Label.new()
	info.name = "Info"
	info.clip_text = true
	info.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	add_child(info)

	route_label = Label.new()
	route_label.name = "Route"
	route_label.theme_type_variation = "DimLabel"
	route_label.clip_text = true
	route_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	add_child(route_label)

	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", Tokens.SPACE_S)
	row.alignment = BoxContainer.ALIGNMENT_END
	add_button = Button.new()
	add_button.name = "AddBounce"
	add_button.text = "Add bounce"
	add_button.tooltip_text = "Add the selected computer to your bounce route (or right-click a dot)"
	add_button.pressed.connect(func() -> void: toggle_bounce(selected))
	row.add_child(add_button)
	clear_button = Button.new()
	clear_button.name = "ClearRoute"
	clear_button.text = "Clear route"
	clear_button.tooltip_text = "Forget the bounces picked on the map"
	clear_button.pressed.connect(clear_route)
	row.add_child(clear_button)
	connect_button = Button.new()
	connect_button.name = "Connect"
	connect_button.text = "Connect"
	connect_button.theme_type_variation = "AccentButton"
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
	RouteStore.unlisten(client, _on_route_changed)
	client = core_client
	if client != null:
		client.event.connect(_on_event)
		RouteStore.listen(client, _on_route_changed)
	_load_route()
	refresh()


func _exit_tree() -> void:
	if client != null and is_instance_valid(client) and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)
	RouteStore.unlisten(client, _on_route_changed)


## The route and target picked earlier this session, here or in the Connection app (R26/R52).
func _load_route() -> void:
	var st := RouteStore.read(client)
	route = st["route"]
	selected = str(st["target"])


func _save_route() -> void:
	RouteStore.write(client, route, selected)


func _on_route_changed() -> void:
	_load_route()
	_update_controls()
	overlay.queue_redraw()


func _on_event(ev: Dictionary) -> void:
	var t := str(ev.get("type", ""))
	if t == "connection.lost" and _said_connected:
		var d: Dictionary = ev.get("data", {})
		var comp := str(d.get("computer", d.get("ip", "")))
		status.text = ("Traced: %s cut the connection" if str(d.get("reason", "")) == "traced" else "%s cut the connection") % comp
		status.set_meta("code", "lost")
		_said_connected = false
	# links arrive with mail, missions, InterNIC and the links screens (no event of their own for every path)
	if t.begins_with("connection.") or t.begins_with("session.") or t.begins_with("link") or t.begins_with("message.") \
			or t.begins_with("mission.") or t == "screen.changed":
		refresh()


## New links have no event of their own: re-read while the map is on screen, redraw when it changed.
func _process(_delta: float) -> void:
	if client != null and is_visible_in_tree() and Engine.get_process_frames() % POLL_FRAMES == 0:
		refresh()


func refresh() -> void:
	refreshes += 1
	data = client.result("map.locations", {"all": true}) if client != null else {}
	if data.has("locations"):
		# a link that is really gone (deleted) leaves the target and the route; an empty read keeps them
		var kept: Array = []
		for ip in route:
			if not _find(str(ip)).is_empty():
				kept.append(ip)
		var target := selected if selected == "" or not _find(selected).is_empty() else ""
		if kept != route or target != selected:
			route = kept
			selected = target
			_save_route()
	if _said_connected and not bool(data.get("connected", false)):
		_said_connected = false        # no stale "Connected to ... through N bounces" (R20, R49)
		if str(status.get_meta("code", "")) == "ok":
			status.text = "Disconnected"
	_update_controls()
	var sig := JSON.stringify(data)
	if sig != _signature:
		_signature = sig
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


## The dot under pos: the nearest dot within PICK wins over any name plate; else the dot whose name
## plate was clicked (R20: a label drawn near another dot must not swallow that dot's clicks).
func pick(pos: Vector2) -> String:
	var best := ""
	var best_d := PICK
	for l: Dictionary in locations():
		var d := to_screen(l).distance_to(pos)
		if d <= best_d:
			best_d = d
			best = str(l["ip"])
	if best != "":
		return best
	for ip: String in label_boxes:
		if (label_boxes[ip] as Rect2).has_point(pos) and not _find(ip).is_empty():
			return ip
	return ""


func _on_map_input(ev: InputEvent) -> void:
	if ev is InputEventMouseMotion:
		var h := pick((ev as InputEventMouseMotion).position)
		if h != hovered:
			hovered = h
			var l := _find(h)
			overlay.tooltip_text = "%s\n%s%s" % [l["computer"], l["ip"], "\nIn your bounce route" if route.has(h) else ""] if not l.is_empty() else HELP
			overlay.queue_redraw()
	elif ev is InputEventMouseButton:
		var mb := ev as InputEventMouseButton
		if mb.pressed and (mb.button_index == MOUSE_BUTTON_RIGHT or (mb.button_index == MOUSE_BUTTON_LEFT and mb.shift_pressed)):
			var ip := pick(mb.position)
			if ip != "":
				toggle_bounce(ip)
		elif mb.pressed and mb.button_index == MOUSE_BUTTON_LEFT:
			select(pick(mb.position))
			if mb.double_click and selected != "":
				_connect()


func select(ip: String) -> void:
	selected = ip
	if route.has(ip):
		route.erase(ip)       # the target cannot also be a bounce
	_save_route()
	_update_controls()
	overlay.queue_redraw()


## Adds a computer to the bounce route, or takes it out again. The target is never a bounce.
func toggle_bounce(ip: String) -> bool:
	if ip == "" or _find(ip).is_empty() or bool(data.get("connected", false)):
		return false
	var i := route.find(ip)
	if i >= 0:
		route.remove_at(i)
		status.text = "Removed %s from the route" % _name(ip)
	else:
		route.append(ip)
		if selected == ip:
			selected = ""
		status.text = "Added %s as bounce %d" % [_name(ip), route.size()]
	status.set_meta("code", "route")
	_said_connected = false
	_save_route()
	_update_controls()
	overlay.queue_redraw()
	return true


func clear_route() -> void:
	route = []
	_save_route()
	_update_controls()
	overlay.queue_redraw()


func _name(ip: String) -> String:
	var l := _find(ip)
	return str(l.get("computer", ip)) if not l.is_empty() else ip


func _update_controls() -> void:
	var connected := bool(data.get("connected", false))
	var live: Array = data.get("route", [])
	var l := _find(selected)
	if not l.is_empty():
		info.text = "%s  (%s)" % [l["computer"], l["ip"]]
	elif connected and live.size() > 0:
		var target := _find(str(live.back()))
		info.text = "Connected to %s" % (target.get("computer", live.back()))
	else:
		info.text = "Click a location to pick a target."
	var names := PackedStringArray(["Gateway"])
	if connected:
		for k in range(1, live.size()):
			names.append(_name(str(live[k])))
		route_label.text = "Route: " + "  >  ".join(names)
	else:
		for ip in route:
			names.append(_name(str(ip)))
		names.append(_name(selected) if selected != "" else "(target)")
		route_label.text = "Route: " + "  >  ".join(names) + ("" if not route.is_empty() else "   (no bounces picked: up to 2 known computers are used)")
	connect_button.disabled = l.is_empty() or connected
	disconnect_button.disabled = not connected
	add_button.disabled = l.is_empty() or connected
	clear_button.disabled = route.is_empty() or connected


## A dot's label: the computer name, cut to LABEL_MAX.
static func short_name(n: String) -> String:
	return n if n.length() <= LABEL_MAX else n.left(LABEL_MAX - 1).strip_edges() + "…"


func _draw_overlay() -> void:
	if data.is_empty():
		return
	var accent: Color = Tokens.ACCENTS.get("network", Tokens.ACCENT_DEFAULT)
	# the route: gateway first, target last (the live one; before connecting, the one picked on the map)
	var gw: Dictionary = data.get("gateway", {})
	var live: Array = data.get("route", [])
	if not data.get("connected", false) and not route.is_empty():
		live = [str(gw.get("ip", ""))] + route + ([selected] if selected != "" else [])
	var points := PackedVector2Array()
	for ip in live:
		var l := _find(str(ip))
		if l.is_empty() and str(ip) == str(gw.get("ip", "")):
			l = gw
		if not l.is_empty():
			points.append(to_screen(l))
	if points.size() >= 2:
		overlay.draw_polyline(points, Tokens.WARNING if data.get("connected", false) else Tokens.TEXT_DIM, 2.0, true)   # fixed palette: drawn over the dark world map
	# names first, dots on top: a name plate never hides a dot (R20)
	var font := get_theme_default_font()
	_draw_labels(font)
	for l: Dictionary in locations():
		var p := to_screen(l)
		var shown := bool(l.get("displayed", true)) or bool(l.get("in_route", false))
		var c: Color = Tokens.WARNING if l.get("in_route", false) else (accent if l.get("colored", false) else Tokens.TEXT)   # fixed palette: drawn over the dark world map
		if not shown:
			c = Tokens.TEXT_DIM      # fixed palette: hidden by the classic map (finished job), still known and clickable
		overlay.draw_circle(p, DOT + 1.5, Color(0, 0, 0, 0.6))   # fixed palette: outline so a dot reads over a plate
		overlay.draw_circle(p, DOT if shown else DOT - 1.0, c)
		if str(l["ip"]) == selected:
			overlay.draw_arc(p, DOT + 4.0, 0.0, TAU, 24, Tokens.FOCUS, 2.0, true)   # fixed palette: drawn over the dark world map
		elif str(l["ip"]) == hovered:
			overlay.draw_arc(p, DOT + 3.0, 0.0, TAU, 24, Tokens.TEXT_DIM, 1.0, true)   # fixed palette: drawn over the dark world map
	if not gw.is_empty():
		var g := to_screen(gw)
		overlay.draw_rect(Rect2(g - Vector2(DOT, DOT), Vector2(DOT, DOT) * 2.0), Tokens.SUCCESS)   # fixed palette: drawn over the dark world map
	# the picked bounces, numbered in route order
	for k in route.size():
		var b := _find(str(route[k]))
		if not b.is_empty():
			var p := to_screen(b)
			overlay.draw_arc(p, DOT + 4.0, 0.0, TAU, 24, Tokens.WARNING, 2.0, true)   # fixed palette: drawn over the dark world map
			var at := p + Vector2(-4, -DOT - 7)
			overlay.draw_rect(Rect2(at + Vector2(-2, -LABEL_SIZE + 1), Vector2(LABEL_SIZE, LABEL_SIZE + 2)), Color(0, 0, 0, 0.7))   # fixed palette: number plate
			overlay.draw_string(font, at, str(k + 1), HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, Tokens.WARNING)   # fixed palette


## Names next to the dots. The gateway, selected, hovered and route dots first, then the rest; each
## name tries the right of its dot, then the left, above and below, and takes the first place that covers
## no dot and no name already placed (R20). A dot with no free place shows its name on hover. Dots the
## classic map hides are named only when picked or hovered.
func _draw_labels(font: Font) -> void:
	var order: Array = []
	for ip in [selected, hovered] + route:
		if str(ip) != "" and not order.has(str(ip)):
			order.append(str(ip))
	for l: Dictionary in locations():
		if not order.has(str(l["ip"])):
			order.append(str(l["ip"]))
	dot_boxes.clear()
	var r := Vector2(DOT + 2.0, DOT + 2.0)
	for l: Dictionary in locations():
		dot_boxes.append(Rect2(to_screen(l) - r, r * 2.0))
	var taken: Array[Rect2] = []
	label_boxes.clear()
	labels_drawn = 0
	var gw: Dictionary = data.get("gateway", {})
	if not gw.is_empty():
		var g := to_screen(gw)
		dot_boxes.append(Rect2(g - r, r * 2.0))
		_place_label(font, "", "Gateway", g, true, taken, Tokens.SUCCESS)   # fixed palette: your own computer
	for ip: String in order:
		var l := _find(ip)
		if l.is_empty():
			continue
		var priority := ip == selected or ip == hovered or route.has(ip)
		if not priority and not (bool(l.get("displayed", true)) or bool(l.get("in_route", false))):
			continue
		var col: Color = Tokens.FOCUS if ip == selected else Tokens.TEXT   # fixed palette
		_place_label(font, ip, short_name(str(l.get("computer", ip))), to_screen(l), priority, taken, col)


func _place_label(font: Font, ip: String, text: String, p: Vector2, priority: bool, taken: Array[Rect2], col: Color) -> void:
	var sz := font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE)
	var gap := DOT + 7.0      # clear of the selection ring (DOT + 4)
	var spots := [Vector2(p.x + gap, p.y - sz.y * 0.5), Vector2(p.x - gap - sz.x, p.y - sz.y * 0.5),
			Vector2(p.x - sz.x * 0.5, p.y - gap - sz.y), Vector2(p.x - sz.x * 0.5, p.y + gap)]
	var bounds := Rect2(Vector2.ZERO, overlay.size)
	var own := Rect2(p - Vector2(DOT + 2.0, DOT + 2.0), Vector2(DOT + 2.0, DOT + 2.0) * 2.0)
	var chosen := Rect2()
	var found := false
	for k in spots.size():
		var box := Rect2((spots[k] as Vector2) - Vector2(2, 1), sz + Vector2(4, 2))
		if not bounds.encloses(box):
			continue
		var clash := false
		for t in taken + dot_boxes:
			if t.intersects(box) and t != own:
				clash = true
				break
		if not clash:
			chosen = box
			found = true
			break
	if not found:
		if not priority:
			return
		chosen = Rect2((spots[0] as Vector2) - Vector2(2, 1), sz + Vector2(4, 2))
		if chosen.end.x > bounds.end.x:
			chosen.position = (spots[1] as Vector2) - Vector2(2, 1)
	taken.append(chosen)
	if ip != "":
		label_boxes[ip] = chosen
	overlay.draw_rect(chosen, Color(0, 0, 0, 0.6))   # fixed palette: label plate over the dark world map
	overlay.draw_string(font, chosen.position + Vector2(2, 1 + font.get_ascent(LABEL_SIZE)), text, HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, col)
	labels_drawn += 1


func _connect() -> void:
	if selected == "" or client == null:
		return
	var args := {"ip": selected}
	if not route.is_empty():
		args["route"] = route.duplicate()
	var r: Dictionary = client.run("connection.connect", args)
	var hops := int(r.get("result", {}).get("hops", route.size())) if r.get("ok", false) else 0
	_said_connected = bool(r.get("ok", false))
	_report(r, "Connected to %s through %d bounce%s" % [_name(selected), hops, "" if hops == 1 else "s"])


func _disconnect() -> void:
	if client == null:
		return
	_said_connected = false
	_report(client.run("connection.disconnect"), "Disconnected")


func _report(r: Dictionary, ok_text: String) -> void:
	var ok := bool(r.get("ok", false))
	status.text = ok_text if ok else str(r.get("error", {}).get("message", r.get("error", {}).get("code", "error")))
	status.set_meta("code", "ok" if ok else str(r.get("error", {}).get("code", "")))
	refresh()


## Bot: state | list (ip|computer|x|y|screen x|screen y|shown/hidden|label/nolabel) | select <ip> | click <ip> (clicks the dot on the map) | bounce <ip> (right-clicks the dot) |
## add (Add bounce: the selected dot) | clear | connect | disconnect | refresh
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			return "locations=%d\nselected=%s\nconnected=%d\nroute=%s\nconnect_enabled=%d\ndisconnect_enabled=%d\nbounces=%s\ncode=%s\nstatus=%s\ninfo=%s\nroute_text=%s\nlabels=%d\n" % [
				locations().size(), selected, int(data.get("connected", false)), ",".join(PackedStringArray(data.get("route", []))),
				int(not connect_button.disabled), int(not disconnect_button.disabled), ",".join(PackedStringArray(route)),
				str(status.get_meta("code", "")), status.text, info.text, route_label.text, labels_drawn]
		"list":
			var out := ""
			for l: Dictionary in locations():
				var p := to_screen(l)
				out += "%s|%s|%d|%d|%d|%d|%s|%s\n" % [l["ip"], l["computer"], int(l["x"]), int(l["y"]), int(p.x), int(p.y),
						"shown" if bool(l.get("displayed", true)) or bool(l.get("in_route", false)) else "hidden",
						"label" if label_boxes.has(str(l["ip"])) else "nolabel"]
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
		"bounce":
			var b := _find(words[1] if words.size() > 1 else "")
			if b.is_empty():
				return "error: no location '%s' on the map\n" % (words[1] if words.size() > 1 else "")
			var rc := InputEventMouseButton.new()
			rc.button_index = MOUSE_BUTTON_RIGHT
			rc.pressed = true
			rc.position = to_screen(b)
			_on_map_input(rc)
			return bot("state")
		"add":
			if add_button.disabled:
				return "error: Add bounce is disabled\n" + bot("state")
			add_button.pressed.emit()
			return bot("state")
		"clear":
			clear_button.pressed.emit()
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
