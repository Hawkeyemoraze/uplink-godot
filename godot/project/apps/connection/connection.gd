extends VBoxContainer
## ReImagined (Godot front end): the Connection app (apps.json id "connection"). Build a bounce
## route from your links (links.list), pick a target, connect through the route
## (connection.connect {ip, route}) or through automatic hops, watch the trace (connection.state,
## trace.state: progress, time left, response, which hops are traced) and disconnect. Talks to the
## game only through the CoreClient (docs/reimagined/COMMANDS.md). Bot: "ui app connection <args>".
## The route and target are kept for the session in RouteStore, shared with the Network map (R26/R52).

const Tokens := preload("res://shell/theme/tokens.gd")
const RouteStore := preload("res://apps/connection/route_store.gd")

var client: Node = null
var desktop: Control = null

var header: Label
var trace_bar: ProgressBar
var trace_info: Label
var filter_edit: LineEdit
var links_list: ItemList
var route_list: ItemList
var add_button: Button
var remove_button: Button
var clear_button: Button
var target_label: Label
var hops: SpinBox
var connect_button: Button
var disconnect_button: Button
var status: Label

var links: Array = []       # links.list "links"
var route: PackedStringArray = []   # bounces chosen, in order
var target := ""            # ip to connect to
var conn := {}              # connection.state
var trace := {}             # trace.state
var refreshes := 0


func _init() -> void:
	name = "ConnectionApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	header = Label.new()
	header.name = "Header"
	header.theme_type_variation = "HeaderLabel"
	header.clip_text = true
	add_child(header)
	trace_bar = ProgressBar.new()
	trace_bar.name = "Trace"
	trace_bar.min_value = 0
	trace_bar.max_value = 100
	trace_bar.show_percentage = false     # the percentage is in trace_info: text on a full red bar was unreadable
	add_child(trace_bar)
	trace_info = Label.new()
	trace_info.name = "TraceInfo"
	trace_info.theme_type_variation = "DimLabel"
	trace_info.clip_text = true
	add_child(trace_info)

	var cols := HBoxContainer.new()
	cols.add_theme_constant_override("separation", Tokens.SPACE_M)
	cols.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(cols)

	var left := VBoxContainer.new()
	left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	left.add_theme_constant_override("separation", Tokens.SPACE_XS)
	cols.add_child(left)
	var ll := Label.new()
	ll.text = "Your links"
	ll.theme_type_variation = "DimLabel"
	left.add_child(ll)
	filter_edit = LineEdit.new()
	filter_edit.name = "Filter"
	filter_edit.placeholder_text = "Filter links"
	filter_edit.tooltip_text = "Filter links by name or address"
	filter_edit.text_changed.connect(func(_t: String) -> void: _show_links())
	left.add_child(filter_edit)
	links_list = ItemList.new()
	links_list.name = "Links"
	links_list.tooltip_text = "Known computers; double-click to make one the target"
	links_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	links_list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	links_list.item_activated.connect(func(i: int) -> void: set_target(str(links_list.get_item_metadata(i))))
	left.add_child(links_list)

	var mid := VBoxContainer.new()
	mid.alignment = BoxContainer.ALIGNMENT_CENTER
	mid.add_theme_constant_override("separation", Tokens.SPACE_S)
	cols.add_child(mid)
	add_button = _button("Add", "Add the selected link to the end of the bounce route", func() -> void: add_bounce(_selected_link()))
	mid.add_child(add_button)
	var target_button := _button("Target", "Make the selected link the computer to connect to", func() -> void: set_target(_selected_link()))
	target_button.name = "TargetButton"
	mid.add_child(target_button)
	remove_button = _button("Remove", "Remove the selected bounce from the route", func() -> void: remove_bounce(_selected_bounce()))
	mid.add_child(remove_button)
	clear_button = _button("Clear", "Clear the bounce route", clear_route)
	mid.add_child(clear_button)

	var right := VBoxContainer.new()
	right.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	right.add_theme_constant_override("separation", Tokens.SPACE_XS)
	cols.add_child(right)
	var rl := Label.new()
	rl.text = "Bounce route (gateway first)"
	rl.theme_type_variation = "DimLabel"
	right.add_child(rl)
	route_list = ItemList.new()
	route_list.name = "Route"
	route_list.tooltip_text = "Bounces in order; during a connection, traced hops are marked"
	route_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	route_list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	right.add_child(route_list)
	target_label = Label.new()
	target_label.name = "Target"
	target_label.clip_text = true
	target_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	right.add_child(target_label)

	var bottom := HBoxContainer.new()
	bottom.add_theme_constant_override("separation", Tokens.SPACE_S)
	var hl := Label.new()
	hl.text = "Auto hops"
	hl.theme_type_variation = "DimLabel"
	bottom.add_child(hl)
	hops = SpinBox.new()
	hops.name = "Hops"
	hops.min_value = 0
	hops.max_value = 16
	hops.value = 2
	hops.tooltip_text = "Hops to pick automatically when the route is empty"
	bottom.add_child(hops)
	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bottom.add_child(spacer)
	connect_button = _button("Connect", "Connect to the target through the route", connect_now)
	bottom.add_child(connect_button)
	disconnect_button = _button("Disconnect", "Close the connection", disconnect_now)
	bottom.add_child(disconnect_button)
	add_child(bottom)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.clip_text = true
	add_child(status)
	_set_status("", "")


func _button(text: String, tip: String, fn: Callable) -> Button:
	var b := Button.new()
	b.name = text
	b.text = text
	b.tooltip_text = tip
	b.pressed.connect(fn)
	return b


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


func _load_route() -> void:
	var st := RouteStore.read(client)
	route = PackedStringArray(st["route"])
	target = str(st["target"])


func _save_route() -> void:
	RouteStore.write(client, Array(route), target)


## The map (or another Connection window) changed the shared route.
func _on_route_changed() -> void:
	_load_route()
	_show_route()
	_update_buttons()


func _on_event(ev: Dictionary) -> void:
	var t := str(ev.get("type", ""))
	var data: Dictionary = ev.get("data", {})
	if t == "connection.changed" and not data.get("connected", false) and str(status.get_meta("code", "")) == "":
		_set_status("", "Disconnected")       # never keep "Connected to ..." after the link went down
	elif t == "connection.changed" and data.get("connected", false) and str(status.get_meta("code", "")) in ["traced", "cut"]:
		_set_status("", "")                   # a new link: the last cut is old news
	elif t == "connection.lost":
		var comp := str(data.get("computer", data.get("ip", "")))
		if str(data.get("reason", "")) == "traced":
			_set_status("traced", "Traced: %s traced you back and cut the connection." % comp)
		else:
			_set_status("cut", "%s cut the connection (the remote host disconnected you)." % comp)
	# links arrive with mail, missions, InterNIC and the links screens (no event of their own for every path)
	if t.begins_with("connection.") or t.begins_with("trace.") or t.begins_with("session.") or t.begins_with("links.") \
			or t.begins_with("link.") or t.begins_with("message.") or t.begins_with("mission."):
		refresh()


## A trace moves without events: keep the bar current while connected.
func _process(_delta: float) -> void:
	if client != null and conn.get("connected", false) and Engine.get_process_frames() % 20 == 0:
		_read_connection()
		_show_connection()


func _run(cmd: String, args: Dictionary = {}) -> Dictionary:
	if client == null:
		return {"ok": false, "error": {"code": "no_core", "message": "no core"}}
	return client.run(cmd, args)


func refresh() -> void:
	refreshes += 1
	var r := _run("links.list")
	links = r["result"].get("links", []) if r.get("ok", false) else []
	_show_links()
	_read_connection()
	_show_connection()


func _read_connection() -> void:
	var r := _run("connection.state")
	conn = r["result"] if r.get("ok", false) else {}
	r = _run("trace.state")
	trace = r["result"] if r.get("ok", false) else {}


func _name_of(ip: String) -> String:
	for l: Dictionary in links:
		if str(l.get("ip", "")) == ip:
			return str(l.get("computer", ip))
	return ip


func _show_links() -> void:
	var keep := _selected_link()
	links_list.clear()
	var f := filter_edit.text.strip_edges().to_lower()
	var gw := str(conn.get("gateway", ""))
	for l: Dictionary in links:
		var ip := str(l.get("ip", ""))
		var n := str(l.get("computer", ""))
		if ip == gw:
			continue
		if f != "" and not n.to_lower().contains(f) and not ip.contains(f):
			continue
		links_list.add_item("%s   %s" % [n, ip])
		var i := links_list.item_count - 1
		links_list.set_item_metadata(i, ip)
		if ip == keep:
			links_list.select(i)
	_update_buttons()


func _show_route() -> void:
	route_list.clear()
	var connected: bool = conn.get("connected", false)
	if connected:
		# the live route: gateway first, target last, traced hops marked
		var traced := {}
		for h: Variant in trace.get("route", []):
			if h is Dictionary and h.get("traced", false):
				traced[str(h.get("ip", ""))] = true
		for ip: Variant in conn.get("route", []):
			var s := str(ip)
			route_list.add_item("%s   %s%s" % [_name_of(s), s, "   TRACED" if traced.has(s) else ""])
			route_list.set_item_metadata(route_list.item_count - 1, s)
			if traced.has(s):
				route_list.set_item_custom_fg_color(route_list.item_count - 1, Tokens.c("danger"))
	else:
		for ip: String in route:
			route_list.add_item("%s   %s" % [_name_of(ip), ip])
			route_list.set_item_metadata(route_list.item_count - 1, ip)
	target_label.text = "Target: %s  (%s)" % [_name_of(target), target] if target != "" else "Target: none (select a link and press Target)"


func _show_connection() -> void:
	var connected: bool = conn.get("connected", false)
	if connected:
		header.text = "Connected to %s  (%s), %d hops" % [str(conn.get("computer", "")), str(conn.get("ip", "")), int(conn.get("hops", 0))]
	else:
		header.text = "Not connected"
	var ct: Dictionary = conn.get("trace", {})
	var active: bool = ct.get("active", false)
	trace_bar.value = float(ct.get("percent", 0)) if active else 0.0
	_style_trace_bar(active)
	if active:
		var left := int(trace.get("remaining_seconds", -1))
		var resp := str(trace.get("response", ""))
		trace_info.text = "Trace in progress: %d%%%s%s" % [int(trace_bar.value),
				" · %d s left" % left if left >= 0 else "",
				" · target response: " + resp if resp != "" and resp != "none" else ""]
		trace_info.add_theme_color_override("font_color", Tokens.c("danger"))
	elif connected:
		trace_info.text = "No trace"
		trace_info.add_theme_color_override("font_color", Tokens.c("success"))
	else:
		trace_info.text = ""
	_show_route()
	_update_buttons()


## The bar fills in the danger colour while a trace runs (a fill style, not a modulate that also
## darkened the track).
func _style_trace_bar(active: bool) -> void:
	if not active:
		trace_bar.remove_theme_stylebox_override("fill")
		return
	var base := trace_bar.get_theme_stylebox("fill")
	var sb: StyleBoxFlat = base.duplicate() if base is StyleBoxFlat else StyleBoxFlat.new()
	sb.bg_color = Tokens.c("danger")
	if not base is StyleBoxFlat:
		sb.set_corner_radius_all(Tokens.RADIUS_S)
	trace_bar.add_theme_stylebox_override("fill", sb)


func _selected_link() -> String:
	var sel := links_list.get_selected_items()
	return str(links_list.get_item_metadata(sel[0])) if sel.size() > 0 else ""


func _selected_bounce() -> String:
	var sel := route_list.get_selected_items()
	return str(route_list.get_item_metadata(sel[0])) if sel.size() > 0 else ""


func _update_buttons() -> void:
	var connected: bool = conn.get("connected", false)
	var link := _selected_link()
	add_button.disabled = connected or link == "" or link == target or route.has(link)
	remove_button.disabled = connected or _selected_bounce() == ""
	clear_button.disabled = connected or route.is_empty()
	connect_button.disabled = connected or target == ""
	disconnect_button.disabled = not connected
	hops.editable = route.is_empty() and not connected


func add_bounce(ip: String) -> bool:
	if ip == "" or ip == target or route.has(ip) or conn.get("connected", false):
		return false
	route.append(ip)
	_save_route()
	_show_route()
	_update_buttons()
	return true


func remove_bounce(ip: String) -> bool:
	var i := route.find(ip)
	if i < 0 or conn.get("connected", false):
		return false
	route.remove_at(i)
	_save_route()
	_show_route()
	_update_buttons()
	return true


func clear_route() -> void:
	route.clear()
	_save_route()
	_show_route()
	_update_buttons()


func set_target(ip: String) -> bool:
	if ip == "" or conn.get("connected", false):
		return false
	target = ip
	var i := route.find(ip)
	if i >= 0:
		route.remove_at(i)
	_save_route()
	_show_route()
	_update_buttons()
	return true


func connect_now() -> void:
	if target == "":
		_set_status("no_target", "Pick a target first")
		return
	var args := {"ip": target}
	if route.is_empty():
		args["hops"] = int(hops.value)
	else:
		args["route"] = Array(route)
	var r := _run("connection.connect", args)
	if r.get("ok", false):
		_set_status("", "Connected to %s" % _name_of(target))
	else:
		var err: Dictionary = r.get("error", {})
		_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))
	refresh()


func disconnect_now() -> void:
	var r := _run("connection.disconnect")
	if r.get("ok", false):
		_set_status("", "Disconnected")
	else:
		var err: Dictionary = r.get("error", {})
		_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))
	refresh()


func _set_status(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


func _select_link(ip: String) -> bool:
	for pass_no in 3:
		if pass_no == 2:
			refresh()       # a link added since the list was read (no event for every path)
		for i in links_list.item_count:
			if str(links_list.get_item_metadata(i)) == ip:
				links_list.select(i)
				links_list.item_selected.emit(i)
				return true
		if filter_edit.text != "":
			filter_edit.text = ""
			_show_links()
	return false


func _press(b: Button, what: String) -> String:
	if b.disabled:
		return "error: %s is disabled\n" % what
	b.pressed.emit()
	return ""


## Bot: state | links [filter] | add <ip> | target <ip> | remove <ip> | clear | route | hops <n> |
##      connect | disconnect | refresh. add/target/remove select the row and press the button.
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	var arg := words[1] if words.size() > 1 else ""
	match cmd:
		"state":
			var ct: Dictionary = conn.get("trace", {})
			return "connected=%d\nip=%s\nhops=%d\ntarget=%s\nroute=%s\nlinks=%d\nshown=%d\ntrace_active=%d\ntrace_pct=%d\ncode=%s\nstatus=%s\nconnect_enabled=%d\ndisconnect_enabled=%d\nrefreshes=%d\n" % [
					int(conn.get("connected", false)), str(conn.get("ip", "")), int(conn.get("hops", 0)), target, ",".join(route),
					links.size(), links_list.item_count, int(ct.get("active", false)), int(trace_bar.value),
					str(status.get_meta("code", "")), status.text, int(not connect_button.disabled), int(not disconnect_button.disabled), refreshes]
		"links":
			filter_edit.text = " ".join(words.slice(1))
			_show_links()
			var out := ""
			for i in links_list.item_count:
				out += "%s|%s\n" % [str(links_list.get_item_metadata(i)), links_list.get_item_text(i).get_slice("   ", 0)]
			return out
		"add", "target":
			if arg == "":
				return "error: %s <ip>\n" % cmd
			if not _select_link(arg):
				return "error: no link %s\n" % arg
			var e := _press(add_button if cmd == "add" else find_child("TargetButton", true, false) as Button, cmd)
			return e if e != "" else bot("state")
		"remove":
			for i in route_list.item_count:
				if str(route_list.get_item_metadata(i)) == arg:
					route_list.select(i)
					route_list.item_selected.emit(i)
					var e := _press(remove_button, "remove")
					return e if e != "" else bot("state")
			return "error: %s is not in the route\n" % arg
		"clear":
			var e := _press(clear_button, "clear")
			return e if e != "" else bot("state")
		"route":
			var out := ""
			for i in route_list.item_count:
				out += route_list.get_item_text(i) + "\n"
			return out + target_label.text + "\n"
		"hops":
			hops.value = int(arg)
			return "hops=%d\n" % int(hops.value)
		"connect":
			var e := _press(connect_button, "connect")
			return e if e != "" else bot("state")
		"disconnect":
			var e := _press(disconnect_button, "disconnect")
			return e if e != "" else bot("state")
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
	return "error: unknown connection command '%s' (state|links|add|target|remove|clear|route|hops|connect|disconnect|refresh)\n" % cmd
