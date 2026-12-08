extends Node
## ReImagined (Godot front end): the game's part of the menu bar, so a player always knows when they
## are being traced and can change the game speed without the Classic gateway.
##
## - Trace alarm: a red pill "Trace 42% · 18 s" while a trace runs (trace.* events, trace.state for
##   the time left); it pulses past 75%. Clicking it raises the Connection window.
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
var _trace_toast := -1           # the "being traced" toast, dismissed when the trace stops
var _poll := 0.0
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
	pill.tooltip_text = "A trace is running: open Connection to watch it or disconnect (Ctrl+D)"
	pill.visible = false
	pill.pressed.connect(raise_connection)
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
	if not tracing or client == null:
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
			var who := trace_computer if trace_computer != "" else "The remote computer"
			_trace_toast = _toast("You are being traced", "%s is tracing your connection back to your gateway. Watch the trace in Connection; Ctrl+D disconnects." % who,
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
					"danger", 0.0)
			else:
				_toast("Disconnected by %s" % comp,
					"The remote computer ended your connection. An administrator may have noticed you.", "danger", 12.0)


func _toast(title: String, body: String, level: String, seconds: float) -> int:
	last_toast = title
	return desktop.notify.notify(title, body, level, {"app": "connection", "seconds": seconds})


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
