extends Node
## ReImagined (Godot front end): the game's part of the menu bar, so a player always knows when they
## are being traced and can change the game speed without the Classic gateway.
##
## - Trace alarm: a red pill "Trace 42% · 18 s" while a trace runs (trace.* events, trace.state for
##   the time left); it pulses past 75%. Clicking it raises the Trace Tracker window when the agent
##   owns Trace_Tracker (apps/tracetracker), else the Connection window.
## - Trace Tracker: the window opens by itself, without taking focus, when a trace starts and the
##   agent owns Trace_Tracker, and when Trace_Tracker starts running (tools.list, e.g. Run in Tools);
##   Window > Trace Tracker opens it at any time.
## - Toasts: "You are being traced" when a trace starts; an alarm when the link is cut by a trace
##   ("Traced: <computer> cut the connection") or by the remote host (connection.lost).
##   It pulses with an amber ring past 75% or with 8 s or less left.
## - Game speed: pause / normal / fast / mega fast in the menu bar and in View (game.speed; mega
##   fast only while not connected, where a trace cannot run away with it).
## - Ctrl+D disconnects (connection.disconnect), as in the classic game.
## main.gd creates it after the desktop and the CoreClient; bot: bot(args), reached by "ui status",
## "ui trace" and "ui speed".

const Tokens := preload("res://shell/theme/tokens.gd")
const SpeedControl := preload("res://scripts/speed_control.gd")

const URGENT_PCT := 75          # past this (or with URGENT_SECONDS left) the pill pulses
const URGENT_SECONDS := 8
const POLL_SECONDS := 0.5       # trace.state while a trace runs (time left moves without events)
const TOOLS_POLL_SECONDS := 1.0 # tools.list: a Trace_Tracker started from Tools or elsewhere
const TRACKER := "tracetracker" # the Trace Tracker app id (apps.json)
const SPEED_NAMES: PackedStringArray = ["Paused", "Normal speed", "Fast", "Mega fast"]

var desktop: Control
var client: Node
var pill: Button                 # menu_row/trace_pill
var speed: Control               # menu_row/speed_control (SpeedControl)

var tracing := false
var trace_pct := 0
var trace_left := -1             # seconds, -1 = unknown
var trace_computer := ""
var connected := false
var game_speed := 1
var running := false
var last_toast := ""             # title of the last toast this bar sent (bot)
var _last_toast_id := -1         # the last toast this bar sent (a repeat replaces it)
var _trace_toast := -1           # the "being traced" toast, dismissed when the trace stops
var _poll := 0.0
var _tools_poll := 0.0
var _tracker_pids := {}          # Trace_Tracker tasks already seen running (pid -> true)
var _pulse: Tween


func _init(desk: Control, core_client: Node) -> void:
	name = "game_bar"
	desktop = desk
	client = core_client


func _ready() -> void:
	var row: HBoxContainer = desktop.menu_row
	var spacer: Node = row.get_node("spacer")
	pill = Button.new()
	pill.name = "trace_pill"
	pill.focus_mode = Control.FOCUS_NONE
	pill.tooltip_text = "A trace is running: open the Trace Tracker (or Connection) to watch it; Ctrl+D disconnects"
	pill.visible = false
	pill.pressed.connect(pill_pressed)
	row.add_child(pill)
	row.move_child(pill, spacer.get_index() + 1)
	speed = SpeedControl.new()
	speed.name = "speed_control"
	speed.speed_chosen.connect(set_speed)
	row.add_child(speed)
	row.move_child(speed, pill.get_index() + 1)
	_style_pill()
	desktop.settings.changed.connect(func(key: String) -> void:
		if key == "theme":
			_style_pill())

	var first := true
	for i in SPEED_NAMES.size():
		desktop.add_menu_item("view", SPEED_NAMES[i], "speed_%d" % i, set_speed.bind(i),
			_speed_item_state.bind(i), true, first)
		first = false
	desktop.add_menu_item("window", "Trace Tracker", "tracetracker", func() -> void: open_tracker(true),
		func() -> Dictionary: return {"disabled": not running}, false, true)
	desktop.shortcuts.register("disconnect", ["ctrl+d"], "Disconnect from the remote computer", disconnect_now)
	if client != null:
		client.event.connect(_on_event)
		client.resync.connect(func(_d: int) -> void: refresh())
	refresh()


func _speed_item_state(i: int) -> Dictionary:
	return {"checked": running and game_speed == i, "disabled": not running or (i == 3 and connected)}


## Re-reads everything from commands (start, after missed events).
func refresh() -> void:
	var st: Dictionary = client.result("game.state") if client != null else {}
	running = st.get("running", false)
	var sp: Dictionary = client.result("game.speed") if running else {}
	game_speed = int(sp.get("speed", 1))
	var cs: Dictionary = client.result("connection.state") if running else {}
	connected = cs.get("connected", false)
	trace_computer = str(cs.get("computer", ""))
	var tr: Dictionary = (cs.get("trace", {}) as Dictionary) if running else {}
	tracing = tr.get("active", false)
	if tracing:
		_read_trace()
	_show()


func _read_trace() -> void:
	var t: Dictionary = client.result("trace.state")
	if t.is_empty():
		return
	tracing = t.get("active", false)
	var hops := int(t.get("hops", 0))
	trace_pct = clampi(int(round(float(t.get("progress", 0)) * 100.0 / maxf(1.0, hops - 1))), 0, 100)
	trace_left = int(t.get("remaining_seconds", -1))


func _process(delta: float) -> void:
	if client == null:
		return
	if running:
		_tools_poll += delta
		if _tools_poll >= TOOLS_POLL_SECONDS:
			_tools_poll = 0.0
			_watch_tracker_tasks()
	if not tracing:
		return
	_poll += delta
	if _poll >= POLL_SECONDS:
		_poll = 0.0
		_read_trace()
		_show()


func _on_event(ev: Dictionary) -> void:
	var data: Dictionary = ev.get("data", {})
	match str(ev.get("type", "")):
		"session.started":
			refresh()
		"session.ended":
			running = false
			tracing = false
			connected = false
			_show()
		"game.speed":
			game_speed = int(data.get("speed", game_speed))
			_show()
		"connection.changed":
			connected = data.get("connected", false)
			if connected:
				trace_computer = str(data.get("computer", ""))
			_show()
		"trace.started":
			tracing = true
			trace_pct = 0
			trace_left = -1
			_read_trace()
			_show()
			var watch := "Connection"
			if tracker_version() > 0:
				open_tracker(false)
				watch = "the Trace Tracker"
			var who := trace_computer if trace_computer != "" else "The remote computer"
			_trace_toast = _toast("You are being traced", "%s is tracing your connection back to your gateway. Watch the trace in %s; Ctrl+D disconnects." % [who, watch],
				"warning", 8.0)
		"trace.progress":
			_read_trace()
			_show()
		"trace.ended":
			tracing = false
			if _trace_toast >= 0:
				desktop.notify.dismiss(_trace_toast)
				_trace_toast = -1
			_show()
		"connection.lost":
			var comp := str(data.get("computer", ""))
			if comp == "":
				comp = str(data.get("ip", "the remote computer"))
			if str(data.get("reason", "")) == "traced":
				_toast("Traced: %s cut the connection" % comp,
					"The trace reached your gateway before you disconnected. Expect consequences: a criminal record, a fine or worse.",
					"danger", 20.0)      # not sticky: it stays in the notification list (playtest replay R48)
			else:
				_toast("Disconnected by %s" % comp,
					"The remote computer ended your connection. An administrator may have noticed you.", "danger", 12.0)


func _toast(title: String, body: String, level: String, seconds: float) -> int:
	# the same alarm twice in a row (a second trace on the same computer) replaces the first
	if _last_toast_id >= 0 and last_toast == title:
		desktop.notify.dismiss(_last_toast_id)
	last_toast = title
	_last_toast_id = desktop.notify.notify(title, body, level, {"app": "connection", "seconds": seconds})
	return _last_toast_id


func _show() -> void:
	pill.visible = running and tracing
	if pill.visible:
		var left := "  ·  %d s" % trace_left if trace_left >= 0 else ""
		pill.text = "Trace %d%%%s" % [trace_pct, left]
	_set_urgent(pill.visible and _urgent_now())
	speed.visible = running
	speed.set_state(game_speed, connected)


func _set_urgent(on: bool) -> void:
	if on == (_pulse != null):
		return
	if _pulse != null:
		_pulse.kill()
		_pulse = null
	pill.modulate.a = 1.0
	_style_pill()
	if on and not Tokens.reduce_motion and pill.is_inside_tree():
		_pulse = pill.create_tween().set_loops()
		_pulse.tween_property(pill, "modulate:a", 0.55, 0.45).set_trans(Tween.TRANS_SINE)
		_pulse.tween_property(pill, "modulate:a", 1.0, 0.45).set_trans(Tween.TRANS_SINE)


func _urgent_now() -> bool:
	return trace_pct >= URGENT_PCT or (trace_left >= 0 and trace_left <= URGENT_SECONDS)


func is_urgent() -> bool:
	return pill.visible and _urgent_now()


## White-on-red rounded pill; a ring when urgent.
func _style_pill() -> void:
	var fg := Tokens.c("text") if Tokens.is_dark() else Tokens.c("text_inverse")
	for st in ["normal", "hover", "pressed", "hover_pressed", "focus"]:
		var sb := StyleBoxFlat.new()
		sb.bg_color = Tokens.c("danger")
		if st != "normal":
			sb.bg_color = sb.bg_color.lightened(0.08)
		sb.set_corner_radius_all(Tokens.RADIUS_S + 4)
		sb.corner_detail = 8
		sb.anti_aliasing = true
		sb.content_margin_left = Tokens.SPACE_S + 2
		sb.content_margin_right = Tokens.SPACE_S + 2
		sb.content_margin_top = 0
		sb.content_margin_bottom = 0
		sb.expand_margin_top = -3
		sb.expand_margin_bottom = -3
		if pill.visible and _urgent_now():
			sb.border_color = Tokens.c("warning")
			sb.set_border_width_all(2)
		pill.add_theme_stylebox_override(st, sb)
	for c in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color", "font_focus_color"]:
		pill.add_theme_color_override(c, fg)


## The newest Trace_Tracker on the gateway (software.list), 0 when the agent has none.
func tracker_version() -> int:
	if client == null or not running:
		return 0
	var best := 0.0
	for it: Dictionary in client.result("software.list").get("items", []):
		if str(it.get("title", "")) == "Trace_Tracker" and str(it.get("type", "program")) == "program":
			best = maxf(best, float(it.get("version", 0)))
	return int(best)


## The pill: the Trace Tracker when owned, else the Connection window.
func pill_pressed() -> String:
	if tracker_version() > 0:
		return open_tracker(true)
	return raise_connection()


## Opens (or raises) the Trace Tracker, a floating window in the bottom right corner (above the
## dock, clear of the toasts) the first time.
## With focus false the focused window keeps the keyboard (a trace starting mid-crack).
func open_tracker(focus: bool) -> String:
	var wm: Control = desktop.wm
	var prev: String = wm.focused()
	var opts := {}
	if wm.window(TRACKER) == null and desktop.settings.layout_for(TRACKER).is_empty():
		var app: Dictionary = desktop.apps.get_app(TRACKER)
		var sz := Vector2(app.get("size", Vector2i(340, 300)))
		var area: Rect2 = wm.zoom_area()
		opts = {"size": sz, "pos": Vector2(maxf(0.0, area.end.x - sz.x - Tokens.SPACE_XL),
			maxf(area.position.y, area.end.y - sz.y - Tokens.SPACE_M))}
	var win: Control = desktop.open_app(TRACKER, opts)
	if win == null:
		return "error: no tracetracker app"
	if focus:
		wm.focus(TRACKER)
	elif prev != "" and prev != TRACKER and wm.window(prev) != null:
		wm.focus(prev)
	return "focused=" + str(wm.focused())


## Opens the Trace Tracker when a new Trace_Tracker task appears (Run in Tools, software.run).
func _watch_tracker_tasks() -> void:
	var seen := {}
	for t: Dictionary in client.result("tools.list").get("tasks", []):
		if str(t.get("name", "")).begins_with("Trace_Tracker"):
			seen[int(t.get("pid", 0))] = true
	for pid: int in seen:
		if not _tracker_pids.has(pid):
			open_tracker(true)
			break
	_tracker_pids = seen


func raise_connection() -> String:
	var win: Control = desktop.open_app("connection")
	if win == null:
		return "error: no connection app"
	desktop.wm.focus("connection")
	return "focused=" + str(desktop.wm.focused())


func set_speed(s: int) -> String:
	if client == null:
		return "error: no core"
	if s == 3 and connected:
		return "error: mega fast only while not connected"
	var r: Dictionary = client.run("game.speed", {"speed": s})
	if not r.get("ok", false):
		return "error: " + str(r.get("error", {}).get("message", "refused"))
	game_speed = int(r["result"].get("speed", s))
	_show()
	return "speed=%d" % game_speed


func disconnect_now() -> String:
	if client == null or not connected:
		return "error: not connected"
	var r: Dictionary = client.run("connection.disconnect")
	if not r.get("ok", false):
		return "error: " + str(r.get("error", {}).get("message", "refused"))
	connected = false
	_show()
	return "action=disconnect\nip=" + str(r["result"].get("ip", ""))


## Status lines for "ui status"; "ui trace [click]"; "ui speed [0-3]".
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "status"
	match cmd:
		"status":
			return "trace=%d\ntrace_pct=%d\ntrace_left=%d\ntrace_text=%s\ntrace_urgent=%d\nconnected=%d\nspeed=%d\nspeed_shown=%d\nmegafast_enabled=%d\nlast_toast=%s\n" % [
				int(pill.visible), trace_pct, trace_left, pill.text if pill.visible else "", int(is_urgent()), int(connected),
				game_speed, int(speed.visible), int(speed.enabled(3)), last_toast]
		"click":
			if not pill.visible:
				return "error: no trace pill\n"
			pill.pressed.emit()
			return "clicked=trace_pill\nfocused=%s\n" % desktop.wm.focused()
		"speed":
			if words.size() < 2:
				return "speed=%d\n" % game_speed
			if not speed.enabled(int(words[1])):
				return "error: speed %s is disabled\n" % words[1]
			return speed.press(int(words[1])) + "\n"
	return "error: unknown game bar command '%s'\n" % cmd
