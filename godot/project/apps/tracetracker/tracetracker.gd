extends VBoxContainer
## ReImagined (Godot front end): the Trace Tracker app (apps.json id "tracetracker"), the desktop
## window of the classic Trace_Tracker program (interface/taskmanager/tracetracker.cpp). What it
## shows grows with the newest Trace_Tracker version on the gateway (software.list), as in the game:
##   v1  whether a trace runs ("No trace", "Trace begun", "Trace in progress", "Trace imminent", "Traced")
##   v2  + the trace's progress (percent and a bar)
##   v3  + the estimated seconds left
##   v4  + the route, hop by hop, with the hops the trace has already reached
##   v5  + compromised hops and the target's response (ReImagined V5, docs/reimagined/SOFTWARE.md)
## Without Trace_Tracker it says where to buy it. A small floating window (apps.json "floating"):
## the shell opens it when Trace_Tracker runs or a trace starts, and the menu-bar trace pill raises
## it (scripts/game_bar.gd). Reads trace.state, connection.state and software.list only; live on
## trace.* / connection.* events plus a poll while it is visible.
## Bot: "ui app tracetracker <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")

const MAX_VERSION := 5
const URGENT_PCT := 75
const POLL_SECONDS := 0.5
const READOUT := {
	1: "whether it is close",
	2: "how far it has got",
	3: "how far it has got and the seconds left",
	4: "progress, seconds left and the route hop by hop",
	5: "progress, seconds left, the route, compromised hops and the target's response",
}
const NEXT_FEATURE := {
	1: "Trace_Tracker v2 shows how far the trace has got.",
	2: "Trace_Tracker v3 estimates the seconds left.",
	3: "Trace_Tracker v4 shows the route, hop by hop.",
	4: "Trace_Tracker v5 marks compromised hops and the target's response.",
}

var client: Node = null
var desktop: Control = null

var version := 0              # newest Trace_Tracker owned (0 = none)
var trace := {}               # last trace.state result
var computer := ""            # connected computer (connection.state)
var traced := false           # the last trace completed and cut the link (until the next connection)
var status := ""              # the status line shown
var percent := -1             # shown percent (-1 = not shown)
var seconds := -1             # shown seconds (-1 = not shown)
var refreshes := 0

var dot: Panel
var status_label: Label
var version_chip: Label
var sub_label: Label
var progress_row: HBoxContainer
var bar: ProgressBar
var pct_label: Label
var time_label: Label
var route_title: Label
var route_box: VBoxContainer
var extra_label: Label
var hint_label: Label
var spacer: Control           # takes the slack when there is no route (the route list takes it otherwise)
var buy_button: Button
var _poll := 0.0
var _pulse: Tween
var _fitted := ""             # the layout the window height was last fitted to (version, hops)


func _init() -> void:
	name = "TraceTrackerApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var head := HBoxContainer.new()
	head.name = "Head"
	head.add_theme_constant_override("separation", Tokens.SPACE_S)
	dot = Panel.new()
	dot.name = "Dot"
	dot.custom_minimum_size = Vector2(12, 12)
	dot.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	dot.mouse_filter = Control.MOUSE_FILTER_IGNORE
	head.add_child(dot)
	status_label = Label.new()
	status_label.name = "Status"
	status_label.theme_type_variation = "HeaderLabel"
	status_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	status_label.clip_text = true
	head.add_child(status_label)
	version_chip = Label.new()
	version_chip.name = "Version"
	version_chip.theme_type_variation = "ValueLabel"
	version_chip.tooltip_text = "The Trace_Tracker version on your gateway"
	version_chip.mouse_filter = Control.MOUSE_FILTER_PASS
	head.add_child(version_chip)
	add_child(head)

	sub_label = Label.new()
	sub_label.name = "Subtitle"
	sub_label.theme_type_variation = "DimLabel"
	sub_label.clip_text = true
	sub_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	add_child(sub_label)

	progress_row = HBoxContainer.new()
	progress_row.name = "ProgressRow"
	progress_row.add_theme_constant_override("separation", Tokens.SPACE_S)
	bar = ProgressBar.new()
	bar.name = "Progress"
	bar.min_value = 0
	bar.max_value = 100
	bar.show_percentage = false
	bar.custom_minimum_size = Vector2(0, 10)
	bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	bar.tooltip_text = "How far the trace has got back along your route"
	progress_row.add_child(bar)
	pct_label = Label.new()
	pct_label.name = "Percent"
	pct_label.theme_type_variation = "ValueLabel"
	pct_label.custom_minimum_size = Vector2(44, 0)
	pct_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	progress_row.add_child(pct_label)
	add_child(progress_row)

	time_label = Label.new()
	time_label.name = "TimeLeft"
	time_label.add_theme_font_size_override("font_size", Tokens.FONT_XL)
	add_child(time_label)

	route_title = Label.new()
	route_title.name = "RouteTitle"
	route_title.theme_type_variation = "SectionLabel"
	route_title.text = "ROUTE"
	add_child(route_title)
	var scroll := ScrollContainer.new()
	scroll.name = "RouteScroll"
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	route_box = VBoxContainer.new()
	route_box.name = "Route"
	route_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	route_box.add_theme_constant_override("separation", 2)
	scroll.add_child(route_box)
	add_child(scroll)

	extra_label = Label.new()
	extra_label.name = "Pursuit"
	extra_label.theme_type_variation = "DimLabel"
	extra_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(extra_label)

	spacer = Control.new()
	spacer.name = "Spacer"
	spacer.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(spacer)

	hint_label = Label.new()
	hint_label.name = "Hint"
	hint_label.theme_type_variation = "DimLabel"
	hint_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(hint_label)
	buy_button = Button.new()
	buy_button.name = "Buy"
	buy_button.text = "Open Uplink services"
	buy_button.theme_type_variation = "AccentButton"
	buy_button.tooltip_text = "Buy Trace_Tracker in the Software tab of Uplink services"
	buy_button.pressed.connect(open_shop)
	add_child(buy_button)
	_restyle()
	_show()


func shell_ready(desk: Control) -> void:
	desktop = desk
	open(desk.client)


func open(core_client: Node) -> void:
	if client != null and is_instance_valid(client) and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)
	client = core_client
	if client != null:
		client.event.connect(_on_event)
	refresh()


func _exit_tree() -> void:
	if client != null and is_instance_valid(client) and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)
	if _pulse != null:
		_pulse.kill()
		_pulse = null


func _notification(what: int) -> void:
	if what == NOTIFICATION_THEME_CHANGED and dot != null:
		_restyle()


func _on_event(ev: Dictionary) -> void:
	var t := str(ev.get("type", ""))
	var data: Dictionary = ev.get("data", {})
	if t == "trace.ended" and data.get("traced", false):
		traced = true
	elif t == "connection.lost" and str(data.get("reason", "")) == "traced":
		traced = true
	elif t == "connection.changed" and data.get("connected", false):
		traced = false
	elif t == "session.started" or t == "session.ended":
		traced = false
	if t.begins_with("trace.") or t.begins_with("connection.") or t.begins_with("session.") or t == "shop.bought":
		refresh()


func _process(delta: float) -> void:
	if client == null or not is_visible_in_tree():
		return
	_poll += delta
	if _poll >= POLL_SECONDS:
		_poll = 0.0
		refresh()
		_fit_window()


## Re-reads the owned version, the trace and the connection, and shows them.
func refresh() -> void:
	refreshes += 1
	if client == null:
		_show()
		return
	var running: bool = client.result("game.state").get("running", false)
	var v := 0
	var t := {}
	var comp := ""
	if running:
		v = owned_version(client)
		t = client.result("trace.state")
		var cs: Dictionary = client.result("connection.state")
		if cs.get("connected", false):
			comp = str(cs.get("computer", ""))
	show_info(v, t, comp)


## The newest Trace_Tracker program on the gateway (software.list), 0 when there is none.
static func owned_version(core_client: Node) -> int:
	var best := 0.0
	for it: Dictionary in core_client.result("software.list").get("items", []):
		if str(it.get("title", "")) == "Trace_Tracker" and str(it.get("type", "program")) == "program":
			best = maxf(best, float(it.get("version", 0)))
	return int(best)


## Shows `t` (a trace.state result) the way Trace_Tracker version `v` would. Tests call it directly.
func show_info(v: int, t: Dictionary, comp: String = "") -> void:
	version = clampi(v, 0, MAX_VERSION)
	trace = t
	computer = comp
	_show()


func _hops() -> int:
	return int(trace.get("hops", 0))


func _progress() -> int:
	return int(trace.get("progress", 0))


func is_active() -> bool:
	return trace.get("active", false)


func trace_percent() -> int:
	return clampi(int(round(float(_progress()) * 100.0 / maxf(1.0, _hops() - 1))), 0, 100)


func _status_text() -> String:
	if traced and not is_active():
		return "Traced"
	if not is_active():
		return "No trace"
	if _progress() <= 0:
		return "Trace begun"
	if version == 1 and _progress() >= _hops() - 2:
		return "Trace imminent"
	return "Trace in progress"


func is_urgent() -> bool:
	if not is_active() or version <= 0:
		return false
	if version == 1:
		return status == "Trace imminent"
	var left := int(trace.get("remaining_seconds", -1))
	return trace_percent() >= URGENT_PCT or (version >= 3 and left >= 0 and left <= 8)


func _show() -> void:
	if status_label == null:
		return
	var owned := version > 0
	status = _status_text() if owned else "Trace_Tracker not installed"
	status_label.text = status
	version_chip.text = "v%d" % version if owned else ""
	version_chip.visible = owned
	var connected := computer != "" or bool(trace.get("connected", false))
	if not owned:
		sub_label.text = "You need Trace_Tracker to watch traces."
	elif connected:
		sub_label.text = "Watching your link to %s" % (computer if computer != "" else "the remote computer")
	elif traced:
		sub_label.text = "The trace reached your gateway."
	else:
		sub_label.text = "Not connected"
	sub_label.visible = true

	var active := owned and is_active()
	percent = trace_percent() if active and version >= 2 else -1
	progress_row.visible = active and version >= 2
	bar.value = float(percent if percent >= 0 else 0)
	pct_label.text = "%d%%" % percent if percent >= 0 else "–"

	seconds = int(trace.get("remaining_seconds", -1)) if active and version >= 3 else -1
	time_label.visible = active and version >= 3
	if seconds >= 0:
		time_label.text = "%d s left" % seconds
	elif active and version >= 3:
		time_label.text = "Estimating…"
	else:
		time_label.text = "– s"

	var route: Array = trace.get("route", []) if active and version >= 4 else []
	route_title.visible = active and version >= 4
	route_box.get_parent().visible = route_title.visible
	spacer.visible = not route_title.visible
	if route_title.visible:
		var n_traced := 0
		for h: Dictionary in route:
			if h.get("traced", false):
				n_traced += 1
		route_title.text = "ROUTE  ·  %d OF %d HOPS TRACED" % [n_traced, route.size()] if is_active() else "ROUTE"
	_fill_route(route)

	extra_label.visible = active and version >= 5
	if extra_label.visible:
		var comp_n := 0
		for h: Dictionary in route:
			if h.get("compromised", false):
				comp_n += 1
		var resp := str(trace.get("response", ""))
		extra_label.text = "Compromised hops: %d   ·   Target response: %s" % [comp_n, resp if resp != "" else "none yet"]

	if not owned:
		hint_label.text = "Buy Trace_Tracker in Uplink services (Software). Each version shows more: progress, time left, then the route."
	elif not active:
		hint_label.text = ("When a trace starts: %s. " % READOUT[version]) + NEXT_FEATURE.get(version, "")
	else:
		hint_label.text = NEXT_FEATURE.get(version, "")
	hint_label.visible = hint_label.text != ""
	buy_button.visible = not owned
	_restyle()
	_set_pulse(is_urgent())
	_fit_window.call_deferred()


## Compact: the window is as tall as what this version shows (the route up to 8 hops, then it
## scrolls). Refitted when the version or the hop count changes, so a size the player drags
## otherwise stays.
func _fit_window() -> void:
	if desktop == null or not is_inside_tree():
		return
	var rows := mini(route_box.get_child_count(), 8) if route_title.visible else 0
	var win: Control = desktop.wm.window("tracetracker")
	if win == null or desktop.wm.content_of("tracetracker") == null or not desktop.wm.content_of("tracetracker").is_ancestor_of(self):
		return
	if size.x < 100.0:
		return      # not laid out yet: wrapped labels would count a line per word
	# the height of what is shown: wrapped labels by their laid-out lines, the route by its rows
	var want := 0.0
	var shown := 0
	for c: Node in get_children():
		var ctl := c as Control
		if ctl == null or not ctl.visible:
			continue
		shown += 1
		var h := ctl.get_combined_minimum_size().y
		if ctl is Label and (ctl as Label).autowrap_mode != TextServer.AUTOWRAP_OFF:
			# measured at the app's width, not the label's (it may not be laid out yet)
			var l := ctl as Label
			var font := l.get_theme_font("font")
			var fs := l.get_theme_font_size("font_size")
			h = font.get_multiline_string_size(l.text, HORIZONTAL_ALIGNMENT_LEFT, size.x, fs).y if l.text != "" else 0.0
		elif ctl.name == "RouteScroll":
			h = rows * (route_box.get_child(0) as Control).get_combined_minimum_size().y + maxi(rows - 1, 0) * 2 if rows > 0 else 24.0
		want += h
	want += maxi(shown - 1, 0) * get_theme_constant("separation")
	var key := "%d|%d" % [version, roundi(want)]
	if key == _fitted:
		return
	_fitted = key
	var holder: Control = desktop.wm.content_of("tracetracker")
	var chrome: float = win.chrome_height() + holder.get_theme_constant("margin_top") + holder.get_theme_constant("margin_bottom")
	# a window docked at the bottom of the screen (where the shell first puts it) keeps its bottom edge
	var bottom: float = win.position.y + win.size.y
	var area: Rect2 = desktop.wm.zoom_area()
	var at_bottom := bottom >= area.end.y - Tokens.SPACE_XL
	desktop.wm.resize("tracetracker", Vector2(win.size.x, ceilf(want + chrome)))
	if at_bottom:
		desktop.wm.move("tracetracker", Vector2(win.position.x, minf(bottom, area.end.y) - win.size.y))


func _fill_route(route: Array) -> void:
	# rows are rebuilt only when the hop count changes; their texts and colours update in place
	if route_box.get_child_count() != route.size():
		for c in route_box.get_children():
			route_box.remove_child(c)
			c.queue_free()
		for i in route.size():
			var row := HBoxContainer.new()
			row.name = "Hop%d" % i
			row.add_theme_constant_override("separation", Tokens.SPACE_S)
			var d := Panel.new()
			d.name = "Dot"
			d.custom_minimum_size = Vector2(8, 8)
			d.size_flags_vertical = Control.SIZE_SHRINK_CENTER
			d.mouse_filter = Control.MOUSE_FILTER_IGNORE
			row.add_child(d)
			var ip := Label.new()
			ip.name = "Ip"
			ip.theme_type_variation = "ValueLabel"
			ip.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			ip.clip_text = true
			row.add_child(ip)
			var st := Label.new()
			st.name = "State"
			st.theme_type_variation = "DimLabel"
			row.add_child(st)
			route_box.add_child(row)
	var last := route.size() - 1
	for i in route.size():
		var h: Dictionary = route[i]
		var row: Node = route_box.get_child(i)
		var role := "  (you)" if i == 0 else ("  (target)" if i == last else "")
		(row.get_node("Ip") as Label).text = str(h.get("ip", "?")) + role
		var words := PackedStringArray()
		if h.get("traced", false):
			words.append("traced")
		if version >= 5 and h.get("compromised", false):
			words.append("compromised")
		(row.get_node("State") as Label).text = ", ".join(words)
		var key := "danger" if h.get("traced", false) else ("warning" if version >= 5 and h.get("compromised", false) else "text_disabled")
		(row.get_node("Dot") as Panel).add_theme_stylebox_override("panel", _round(Tokens.c(key)))
		var st_label := row.get_node("State") as Label
		if h.get("traced", false):
			st_label.add_theme_color_override("font_color", Tokens.c("danger"))
		else:
			st_label.remove_theme_color_override("font_color")


func _round(col: Color) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = col
	sb.set_corner_radius_all(Tokens.RADIUS_PILL)
	sb.anti_aliasing = true
	return sb


func _restyle() -> void:
	if dot == null:
		return
	var active := version > 0 and is_active()
	var key := "text_disabled"
	if version > 0:
		key = "danger" if active or (traced and not is_active()) else "success"
	dot.add_theme_stylebox_override("panel", _round(Tokens.c(key)))
	if active or (traced and not is_active() and version > 0):
		status_label.add_theme_color_override("font_color", Tokens.c("danger"))
	else:
		status_label.remove_theme_color_override("font_color")
	if active and version >= 3:
		time_label.add_theme_color_override("font_color", Tokens.c("danger") if is_urgent() else Tokens.c("text"))
	else:
		time_label.add_theme_color_override("font_color", Tokens.c("text_dim"))
	var bg := StyleBoxFlat.new()
	bg.bg_color = Tokens.c("surface_pressed")
	bg.set_corner_radius_all(Tokens.RADIUS_PILL)
	bg.border_color = Tokens.c("border")
	bg.set_border_width_all(1)
	bar.add_theme_stylebox_override("background", bg)
	var fill := StyleBoxFlat.new()
	fill.bg_color = Tokens.c("danger") if trace_percent() >= 50 or is_urgent() else Tokens.c("warning")
	fill.set_corner_radius_all(Tokens.RADIUS_PILL)
	fill.anti_aliasing = true
	bar.add_theme_stylebox_override("fill", fill)


## Past 75% (or with 8 s or less left) the status dot, line and bar pulse (not with reduce_motion).
func _set_pulse(on: bool) -> void:
	if on == (_pulse != null):
		return
	if _pulse != null:
		_pulse.kill()
		_pulse = null
	for n: CanvasItem in [dot, status_label, progress_row]:
		n.modulate.a = 1.0
	if on and not Tokens.reduce_motion and is_inside_tree():
		_pulse = create_tween().set_loops()
		_pulse.tween_method(_pulse_alpha, 1.0, 0.45, 0.45).set_trans(Tween.TRANS_SINE)
		_pulse.tween_method(_pulse_alpha, 0.45, 1.0, 0.45).set_trans(Tween.TRANS_SINE)


func _pulse_alpha(a: float) -> void:
	for n: CanvasItem in [dot, status_label, progress_row]:
		n.modulate.a = a


func pulsing() -> bool:
	return _pulse != null


## Opens Uplink services on its Software tab, filtered to Trace_Tracker.
func open_shop() -> String:
	if desktop == null:
		return "error: no desktop"
	desktop.open_app("uplink")
	var holder: Node = desktop.wm.content_of("uplink")
	var shop: Node = holder.get_child(0) if holder != null and holder.get_child_count() > 0 else null
	if shop != null and shop.get("tabs") is TabContainer:
		var tabs: TabContainer = shop.get("tabs")
		var sw := tabs.get_node_or_null("Software")
		if sw != null:
			tabs.current_tab = sw.get_index()
		var f: Variant = shop.get("sw_filter")
		if f is LineEdit:
			(f as LineEdit).text = "Trace_Tracker"
			(f as LineEdit).text_changed.emit("Trace_Tracker")
		var l: Variant = shop.get("sw_list")
		if l is ItemList and (l as ItemList).item_count > 0:
			(l as ItemList).select(0)
			(l as ItemList).item_selected.emit(0)
	return "focused=" + str(desktop.wm.focused())


## Bot: "state" (default) | "refresh" | "route" (one "ip|traced|compromised" line per hop shown)
## | "buy" (Open Uplink services).
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
		"state":
			return "version=%d\nactive=%d\nstatus=%s\npercent=%d\nseconds=%d\nhops=%d\nroute_shown=%d\nprogress_shown=%d\ntime_shown=%d\npursuit_shown=%d\nurgent=%d\npulsing=%d\ncomputer=%s\nhint=%s\nbuy_shown=%d\n" % [
				version, int(version > 0 and is_active()), status, percent, seconds, route_box.get_child_count(),
				int(route_title.visible), int(progress_row.visible), int(time_label.visible), int(extra_label.visible),
				int(is_urgent()), int(pulsing()), computer, hint_label.text, int(buy_button.visible)]
		"route":
			var out := ""
			for row in route_box.get_children():
				out += "%s|%s\n" % [(row.get_node("Ip") as Label).text, (row.get_node("State") as Label).text]
			return out
		"buy":
			return open_shop() + "\n"
	return "error: unknown tracetracker command '%s'\n" % cmd
