extends Control
## Prototype desktop for the Godot front end (docs/reimagined/GODOT.md).
##
## A ZephyrOS-style dock and menu bar, a glass window that shows the classic game (frames
## from the C++ core, with mouse and keyboard passed through), and a window with a 3D model
## inside the 2D desktop. Everything here can be driven by the bot: bot("ui ...") for the
## Godot side, any other line goes to the core's bot commands (docs/reimagined/BOT.md).
##
## User arguments (after "--"):
##   --game-dir=<folder with the .dat archives>   default: $UPLINK_GAME_DIR, else ../../build/linux/bin
##   --bot-smoke                                   run the smoke checks, print the result, quit (0 = pass)
##   --shot=<file.png>                             with --bot-smoke and a real window: save a screenshot
##   --playthrough                                 play the opening through the native apps, quit (0 = pass); scripts/playthrough.gd
##   --playtest=<name>                             run scripts/playtests/<name>.gd the same way (later contracts, tools, story)
##   --classic                                     open the Classic gateway window at start (a player's run starts with it closed)
## Environment: UPLINK_GODOT_BOT_DIR=<folder> polls <folder>/cmd.txt and writes reply.txt, like the classic bot.

const Desktop := preload("res://shell/desktop.gd")
const Tokens := preload("res://shell/theme/tokens.gd")
const ModelViewer := preload("res://shell/model/model_viewer.gd")
const GAME_WINDOW_POS := Vector2(40, 52)
const MODEL_WINDOW_POS := Vector2(910, 52)
const MODEL_ID := "rack"
const CoreClient := preload("res://scripts/core_client.gd")
const StartScreen := preload("res://apps/start/start_screen.gd")
const Playthrough := preload("res://scripts/playthrough.gd")
const GameBar := preload("res://scripts/game_bar.gd")
## Native apps on CoreClient (scripts/apps/, scenes set in shell/apps/apps.json) with the
## `ui <id> [open <row>]` bot words.
const NATIVE_APPS := ["mail", "missions"]

var core: Node = null
var core_running := false
var client: Node = null       # CoreClient: commands and events (docs/reimagined/COMMANDS.md)
var opts := {}

var desktop: Control          # shell/desktop.gd: window manager, dock, notifications, theme
var start_screen: Control     # apps/start: native log in / new agent, over the desktop while no agent is logged in
var game_view: TextureRect
var frame_tex: ImageTexture
var model_view: SubViewportContainer
var status_agent: Label
var status_balance: Label
var game_bar: Node            # scripts/game_bar.gd: trace alarm, speed control, Ctrl+D (menu bar)
var last_click := ""
var mail_unread := 0          # mail received while the Mail window was not focused (dock badge)
## The built-in windows (null once closed; the dock opens them again).
var game_window: Control:
	get: return desktop.wm.window("classic") if desktop != null else null
var model_window: Control:
	get: return desktop.wm.window("hardware") if desktop != null else null
var model_mesh_count: int:
	get: return int(model_view.state()["meshes"]) if is_instance_valid(model_view) else 0
## The native app nodes while their windows are open (null when closed).
var mail_app: Control:
	get: return _app("mail")
var missions_app: Control:
	get: return _app("missions")

var smoke_fails := 0
var bot_dir := ""
var bot_timer := 0.0


func _ready() -> void:
	opts = _parse_args()
	_build_desktop()
	_start_core()
	bot_dir = OS.get_environment("UPLINK_GODOT_BOT_DIR")
	if opts.has("bot-smoke"):
		_run_bot_smoke.call_deferred()
	elif opts.has("playthrough"):
		_run_playthrough.call_deferred()
	elif opts.has("playtest"):
		_run_playtest.call_deferred(str(opts["playtest"]))


func _parse_args() -> Dictionary:
	var d := {}
	for a in OS.get_cmdline_user_args():
		var s: String = a.trim_prefix("--")
		var eq := s.find("=")
		if eq >= 0:
			d[s.substr(0, eq)] = s.substr(eq + 1)
		else:
			d[s] = ""
	return d


# ---- the core ------------------------------------------------------------------------

func _game_dir() -> String:
	if opts.has("game-dir"):
		return str(opts["game-dir"])
	var env := OS.get_environment("UPLINK_GAME_DIR")
	if env != "":
		return env
	return ProjectSettings.globalize_path("res://").path_join("../../build/linux/bin").simplify_path()


func _start_core() -> void:
	if not ClassDB.class_exists("UplinkCore"):
		push_error("UplinkCore extension not loaded (godot/project/bin)")
		return
	core = ClassDB.instantiate("UplinkCore")
	core.name = "UplinkCore"
	add_child(core)
	client = CoreClient.new()
	client.name = "CoreClient"
	add_child(client)
	client.attach(core)
	desktop.client = client      # apps reach the command layer through the desktop
	client.event.connect(_on_core_event)
	client.resync.connect(func(_dropped: int) -> void: _refresh_status())
	OS.set_environment("UPLINK_HIDDEN_WINDOW", "1")   # Godot shows the frames itself
	core_running = core.start(_game_dir(), PackedStringArray(["-graphics_fullscreen"]))
	if core_running:
		core.set_capture(true)
	else:
		push_error("UplinkCore failed to start from " + _game_dir())
	game_bar = GameBar.new(desktop, client)
	add_child(game_bar)
	start_screen = StartScreen.new()
	desktop.add_child(start_screen)      # inside the desktop, so it takes the shell theme (light, dark, high contrast)
	start_screen.open(client)


func _process(delta: float) -> void:
	if core_running and not core.is_finished():
		core.step(1)
		client.poll()
		var img: Image = core.get_frame()
		if img != null:
			if frame_tex == null or frame_tex.get_size() != Vector2(img.get_size()):
				frame_tex = ImageTexture.create_from_image(img)
				if is_instance_valid(game_view):
					game_view.texture = frame_tex
			else:
				frame_tex.update(img)
	if bot_dir != "":
		bot_timer += delta
		if bot_timer >= 0.2:
			bot_timer = 0.0
			_poll_bot_folder()


# ---- desktop -------------------------------------------------------------------------

## The shell desktop (docs/reimagined/GODOT_SHELL.md) with the two built-in windows: the
## classic game's frames and the 3D hardware view. The dock opens and closes them like any app.
func _build_desktop() -> void:
	desktop = Desktop.new()
	add_child(desktop)
	desktop.register_content("classic", _make_game_view)
	desktop.register_content("hardware", _make_model_view)
	desktop.dock.app_pressed.connect(func(id: String) -> void: last_click = "dock_" + id)
	# reading the mail clears the dock badge
	var clear_mail := func(id: String) -> void:
		if id == "mail":
			_set_mail_unread(0)
	desktop.wm.window_focused.connect(clear_mail)
	desktop.app_opened.connect(clear_mail)
	# menu bar status (agent and balance), kept up to date by core events
	var bell: Node = desktop.menu_row.get_node_or_null("btn_settings")
	if bell == null:
		bell = desktop.menu_row.get_node("btn_notifications")
	status_agent = Label.new()
	status_agent.name = "status_agent"
	desktop.menu_row.add_child(status_agent)
	desktop.menu_row.move_child(status_agent, bell.get_index())
	status_balance = Label.new()
	status_balance.name = "status_balance"
	status_balance.custom_minimum_size = Vector2(130, 0)
	status_balance.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	status_balance.add_theme_color_override("font_color", Tokens.SUCCESS)
	desktop.menu_row.add_child(status_balance)
	desktop.menu_row.move_child(status_balance, bell.get_index())
	var classic := classic_at_start(opts, get_tree() != null and get_tree().current_scene == self,
			OS.get_environment("UPLINK_GODOT_BOT_DIR"))
	if classic:
		desktop.open_app("classic", {"pos": GAME_WINDOW_POS})
	desktop.open_app("hardware", {"pos": MODEL_WINDOW_POS})
	if classic:
		desktop.wm.focus("classic")


## Whether the Classic gateway window opens with the desktop. A player's run (main.tscn is the
## running scene, no test option) starts with it closed: every screen has a native app now, and
## the dock opens it again. Tests, smoke and bot runs keep it open, as they check its frames;
## --classic opens it in a player's run too.
static func classic_at_start(args: Dictionary, is_main_scene: bool, bot_folder: String) -> bool:
	if args.has("classic"):
		return true
	if not is_main_scene or bot_folder != "":
		return true
	for a in ["bot-smoke", "playthrough", "playtest"]:
		if args.has(a):
			return true
	return false


func _make_game_view() -> Control:
	game_view = TextureRect.new()
	game_view.name = "game_view"
	game_view.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	game_view.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	game_view.size_flags_vertical = Control.SIZE_EXPAND_FILL
	game_view.focus_mode = Control.FOCUS_ALL
	game_view.mouse_filter = Control.MOUSE_FILTER_STOP
	game_view.gui_input.connect(_on_game_input)
	game_view.texture = frame_tex
	return game_view


func _make_model_view() -> Control:
	model_view = ModelViewer.new()
	model_view.name = "model_view"
	model_view.size_flags_vertical = Control.SIZE_EXPAND_FILL
	model_view.set_registry(desktop.assets)
	if model_view.load_model(MODEL_ID) != OK:
		push_error("could not load model '%s'" % MODEL_ID)
	model_view.set_spin(0.4)
	return model_view


## The content node of an open app window (the app's scene root), or null.
func _app(id: String) -> Control:
	if desktop == null:
		return null
	var win: Control = desktop.wm.window(id)
	if win == null:
		return null
	var box: Node = win.call("content")
	return box.get_child(0) as Control if box.get_child_count() > 0 else null


func _set_mail_unread(n: int) -> void:
	mail_unread = n
	desktop.dock.set_badge("mail", n)


## Menu bar status, mail toast and badge, kept up to date by the core's events only (no per-frame polling).
func _on_core_event(ev: Dictionary) -> void:
	var data: Dictionary = ev.get("data", {})
	match str(ev.get("type", "")):
		"session.started":
			var h := str(data.get("handle", ""))
			status_agent.text = "" if h == "NEWAGENT" else h   # the classic first run, before registration
		"session.ended":
			status_agent.text = ""
			status_balance.text = ""
			_set_mail_unread(0)
		"agent.balance":
			status_balance.text = "%d c" % int(data.get("balance", 0))
		"message.received":
			var win: Control = desktop.wm.window("mail")
			if win == null or not win.visible or desktop.wm.focused() != "mail":
				_set_mail_unread(mail_unread + 1)
				desktop.notify.notify("New mail from %s" % str(data.get("from", "")),
						str(data.get("subject", "")), "info", {"app": "mail"})


## Re-reads the status after missed events.
func _refresh_status() -> void:
	var st: Dictionary = client.result("game.state")
	var running: bool = st.get("running", false)
	status_agent.text = str(st.get("handle", "")) if running else ""
	status_balance.text = ("%d c" % int(st.get("balance", 0))) if running else ""


# ---- input to the classic game -------------------------------------------------------

func _to_game(p: Vector2) -> Vector2i:
	if frame_tex == null or not is_instance_valid(game_view):
		return Vector2i(-1, -1)
	var tex := frame_tex.get_size()
	var s := game_view.size
	var k: float = min(s.x / tex.x, s.y / tex.y)
	var off := (s - tex * k) / 2.0
	var q := (p - off) / k
	return Vector2i(int(q.x), int(q.y))


func _on_game_input(event: InputEvent) -> void:
	if not core_running:
		return
	if event is InputEventMouseButton:
		var mb := event as InputEventMouseButton
		if mb.button_index >= 1 and mb.button_index <= 3:
			var g := _to_game(mb.position)
			core.mouse(mb.button_index, mb.pressed, g.x, g.y)
			game_view.grab_focus()
			game_view.accept_event()
	elif event is InputEventMouseMotion:
		var g2 := _to_game((event as InputEventMouseMotion).position)
		core.mouse_move(g2.x, g2.y)
	elif event is InputEventKey and event.pressed:
		var k := event as InputEventKey
		var code := 0
		match k.keycode:
			KEY_ENTER, KEY_KP_ENTER: code = 13
			KEY_BACKSPACE: code = 8
			KEY_TAB: code = 9
			KEY_ESCAPE: code = 27
			KEY_DELETE: code = 127
		if code != 0:
			core.key(code)
		elif k.unicode >= 32:
			for byte in String.chr(k.unicode).to_utf8_buffer():
				core.key(byte)
		game_view.accept_event()


# ---- bot -----------------------------------------------------------------------------

## One bot command. "ui ..." drives the Godot desktop; anything else goes to the core.
func bot(line: String) -> String:
	var parts := line.strip_edges().split(" ", false, 1)
	if parts.is_empty():
		return "error: empty command\n"
	if parts[0] == "ui":
		return _bot_ui(parts[1] if parts.size() > 1 else "")
	if core == null:
		return "error: core not loaded\n"
	return core.execute(line)


const SHELL_COMMANDS := ["wm", "dock", "notify", "apps", "assets", "theme", "open", "app", "settings", "scene3d", "keys", "key", "ctl", "menu"]


func _bot_ui(args: String) -> String:
	var parts := args.split(" ", false, 1)
	var cmd := parts[0] if parts.size() > 0 else "state"
	var rest := parts[1] if parts.size() > 1 else ""
	if cmd == "shot":
		# ui shot <file.png>: the last drawn frame, for looking at the UI (needs a real window)
		if rest == "":
			return "error: ui shot <file.png>\n"
		if DisplayServer.get_name() == "headless":
			return "error: no screen in headless mode\n"
		var img := get_viewport().get_texture().get_image()
		var err := img.save_png(rest) if img != null else ERR_CANT_CREATE
		return ("shot=%s\nsize=%dx%d\n" % [rest, img.get_width(), img.get_height()]) if err == OK else "error: could not save %s (%d)\n" % [rest, err]
	if cmd in SHELL_COMMANDS:
		return desktop.bot(cmd, rest)
	if cmd in NATIVE_APPS:
		# what the app shows: ui mail | ui mail open <row> (rows as the list orders them).
		# Opens the app's window first when it is closed, like a dock click would.
		var sub := rest.split(" ", false)
		if not (sub.is_empty() or (sub[0] == "open" and sub.size() == 2 and sub[1].is_valid_int())):
			return "error: ui %s [open <row>]\n" % cmd
		if _app(cmd) == null:
			desktop.open_app(cmd)
		var app := _app(cmd)
		if app == null or not app.has_method("bot"):
			return "error: app '%s' did not open\n" % cmd
		return str(app.call("bot", rest))
	match cmd:
		"start":
			return start_screen.bot(rest) if is_instance_valid(start_screen) else "error: no start screen\n"
		"model":
			if not is_instance_valid(model_view):
				return "error: the hardware window is closed (ui open hardware)\n"
			return model_view.bot(rest)
		"list":
			# windows (wm list format) then dock buttons (dock_<id>|running|focused|badge|title)
			var out: String = desktop.wm.bot("list")
			for line in desktop.dock.bot("list").split("\n", false):
				out += "dock_" + line + "\n"
			return out
		"click":
			if rest == "":
				return "error: ui click <dock_id|id>\n"
			return desktop.dock.bot("click " + rest.trim_prefix("dock_"))
		"events":
			# the last events Godot received, one JSON object per line ("ui events agent." filters)
			var out := "received=%d cursor=%d\n" % [client.received, client.cursor]
			for ev in client.seen(parts[1] if parts.size() > 1 else ""):
				out += JSON.stringify(ev) + "\n"
			return out
		"cmd":
			# a command through the same Godot path the UI uses: ui cmd <name> [json args]
			if parts.size() < 2:
				return "error: ui cmd <name> [json args]\n"
			var cp := parts[1].split(" ", false, 1)
			var cmd_args := {}
			if cp.size() > 1:
				var v = JSON.parse_string(cp[1])
				if typeof(v) != TYPE_DICTIONARY:
					return "error: args must be a JSON object\n"
				cmd_args = v
			return JSON.stringify(client.run(cp[0], cmd_args)) + "\n"
		"status":
			var gb: String = game_bar.bot("status") if is_instance_valid(game_bar) else ""
			return "agent=%s\nbalance=%s\n%s" % [status_agent.text, status_balance.text, gb]
		"trace", "speed" when not is_instance_valid(game_bar):
			return "error: no game bar (core not loaded)\n"
		"trace":
			# ui trace [click]: the menu bar trace pill (click raises Connection)
			return game_bar.bot("click" if rest.strip_edges() == "click" else "status")
		"speed":
			# ui speed [0-3]: the menu bar speed control, pressed like a click
			return game_bar.bot(("speed " + rest).strip_edges())
		"state":
			var fs := frame_tex.get_size() if frame_tex != null else Vector2.ZERO
			return "core=%d\ngame_window=%d\nmodel_window=%d\nmail_window=%d\nmissions_window=%d\nframe=%dx%d\nmeshes=%d\nlast_click=%s\nwindows=%d\nfocused=%s\n" % [
				int(core_running), int(_shown(game_window)), int(_shown(model_window)),
				int(_shown(desktop.wm.window("mail"))), int(_shown(desktop.wm.window("missions"))), fs.x, fs.y,
				model_mesh_count, last_click, desktop.wm.ids().size(), desktop.wm.focused()]
	return "error: unknown ui command '%s'\n" % cmd


func _shown(win: Control) -> bool:
	return win != null and win.visible


func _poll_bot_folder() -> void:
	var cmd_path := bot_dir.path_join("cmd.txt")
	if not FileAccess.file_exists(cmd_path):
		return
	var text := FileAccess.get_file_as_string(cmd_path)
	DirAccess.remove_absolute(cmd_path)
	var reply := ""
	for line in text.replace("\r", "").split("\n", false):
		reply += "> " + line + "\n" + bot(line)
	var tmp := bot_dir.path_join("reply.tmp")
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	f.store_string(reply)
	f.close()
	DirAccess.rename_absolute(tmp, bot_dir.path_join("reply.txt"))


# ---- smoke ---------------------------------------------------------------------------

func _check(ok: bool, what: String, detail: String = "") -> void:
	print("%s  %s%s" % ["ok  " if ok else "FAIL", what, (": " + detail.strip_edges().replace("\n", " ")) if detail != "" else ""])
	if not ok:
		smoke_fails += 1


func _frames(n: int) -> void:
	for i in n:
		await get_tree().process_frame


## Mean colour difference between the classic frame and the bottom-left corner of Godot's own
## screen at the same size. Near zero means the core read Godot's framebuffer (shared GL context bug).
func _mirror_difference(frame: Image, screen: Image) -> float:
	if frame == null or screen == null:
		return 255.0
	var fw := frame.get_width()
	var fh := frame.get_height()
	var oy := screen.get_height() - fh
	if fw > screen.get_width() or oy < 0:
		return 255.0
	var total := 0.0
	var n := 0
	for y in range(0, fh, 16):
		for x in range(0, fw, 16):
			var a := frame.get_pixel(x, y)
			var b := screen.get_pixel(x, oy + y)
			total += (absf(a.r - b.r) + absf(a.g - b.g) + absf(a.b - b.b)) * 255.0 / 3.0
			n += 1
	return total / max(n, 1)


## Mail and Missions as shell apps: the dock opens them in shell windows, the apps show what
## the commands return and open rows, and new mail raises a toast and the dock badge.
func _smoke_apps() -> void:
	bot("ui click dock_mail")
	_check(bot("ui state").contains("mail_window=1") and bot("ui wm list").contains("mail|1|1|")
			and mail_app != null and mail_app.name == "mail_app", "dock opens Mail in a shell window", bot("ui wm list"))
	var mails: Array = client.result("messages.list").get("items", [])
	_check(mail_app.rows.size() == mails.size() and bot("ui mail").begins_with("rows=%d " % mails.size())
			and bot("ui app mail rows") == bot("ui mail"), "Mail shows every messages.list row", bot("ui mail"))
	if mails.size() > 0:
		var want := str(client.result("message.read", {"index": int(mails[mails.size() - 1]["index"])}).get("body", ""))   # row 0 = the newest
		_check(want != "" and bot("ui mail open 0").contains(want), "Mail opens a row and shows its body")
	_check(bot("ui mail open 9999").begins_with("error"), "Mail reports a missing row")
	bot("ui click dock_mail")
	_check(bot("ui state").contains("mail_window=1") and bot("ui state").contains("focused=mail"),
			"dock click on the focused Mail window keeps it open (macOS)")
	bot("ui wm close mail")

	if client.result("missions.list").get("items", []).is_empty():
		bot("job take")       # a new agent has no missions yet: take a contract from the board
		await _frames(2)
	bot("ui click dock_missions")
	_check(bot("ui state").contains("missions_window=1") and missions_app != null, "dock opens Missions in a shell window")
	var missions: Array = client.result("missions.list").get("items", [])
	_check(missions.size() > 0 and missions_app.rows.size() == missions.size()
			and bot("ui missions").begins_with("rows=%d " % missions.size()),
			"Missions shows every missions.list row (after mission.added)", bot("ui missions"))
	if missions.size() > 0:
		_check(bot("ui missions open 0").contains(str(missions[0]["description"])), "Missions opens a row and shows its details")
		# reporting it done without the goods: the employer refuses by mail (message.received)
		var badge_before := mail_unread
		var toasts_before: int = desktop.notify.history().size()
		client.run("mission.complete", {"index": int(missions[0]["index"])})
		await _frames(2)
		_check(mail_unread > badge_before and bot("ui dock list").contains("mail|0|0|%d|" % mail_unread)
				and desktop.notify.history().size() > toasts_before,
				"new mail raises a toast and the Mail dock badge", bot("ui dock list"))
		bot("ui mail")        # opens Mail again: focusing it clears the badge
		_check(mail_unread == 0 and bot("ui dock list").contains("mail|1|1|0|"), "opening Mail clears its badge", bot("ui dock list"))
		bot("ui wm close mail")
	bot("ui wm close missions")
	_check(bot("ui state").contains("missions_window=0") and missions_app == null, "Missions window closes")
	_check(bot("ui missions").begins_with("rows="), "ui missions reopens the app")
	bot("ui wm close missions")


func _run_playthrough() -> void:
	var fails := 1
	if core_running:
		fails = await Playthrough.new(self).run()
	else:
		print("FAIL  core did not start\nGODOT PLAYTHROUGH FAILED")
	get_tree().quit(0 if fails == 0 else 1)


## Runs scripts/playtests/<name>.gd (extends playtests/base.gd) and quits with 0 when it passes.
func _run_playtest(name: String) -> void:
	var fails := 1
	var path := "res://scripts/playtests/%s.gd" % name
	if not core_running:
		print("FAIL  core did not start")
	elif name == "" or name == "base" or not ResourceLoader.exists(path):
		print("FAIL  no playtest " + path)
	else:
		fails = await load(path).new(self).run()
	if fails != 0:
		print("GODOT PLAYTEST %s FAILED" % name)
	get_tree().quit(0 if fails == 0 else 1)


func _run_bot_smoke() -> void:
	_check(core != null, "extension loaded")
	_check(core_running, "core started", _game_dir())
	if core_running:
		await _frames(30)
		_check(not core.is_finished(), "core running after 30 frames")
		_check(bot("ui start state").contains("shown=1\n"), "start screen is up before an agent logs in", bot("ui start state"))
		var r := bot("newagent godotbot")
		_check(not r.begins_with("error"), "newagent", r)
		# the new world takes a moment to build; wait up to ~10 s of frames for it
		for i in 300:
			r = bot("state")
			if r.contains("handle=godotbot"):
				break
			await _frames(1)
		_check(r.contains("handle=godotbot"), "core state names the agent", r)
		await _frames(20)
		_check(bot("ui start state").contains("visible=0\n"), "start screen fades out once the agent is logged in", bot("ui start state"))
		_check(bot("nosuch").contains("unknown command"), "unknown core command reported")
		# the command layer, through the same Godot client the UI uses
		var gs: Dictionary = client.result("game.state")
		_check(str(gs.get("handle", "")) == "godotbot", "game.state through the client", JSON.stringify(gs))
		await _frames(2)
		var want := "%d c" % int(gs.get("balance", -1))
		_check(status_balance.text == want and status_agent.text == "godotbot",
				"menu bar status follows core events", bot("ui status"))
		_check(bot("ui events session.").contains("\"session.started\""), "Godot received session.started")
		# the game menu bar (scripts/game_bar.gd): speed control, no trace pill while idle
		var sp := bot("ui speed 2")
		await _frames(2)
		_check(sp.contains("speed=2") and int(client.result("game.speed").get("speed", -1)) == 2
				and bot("ui status").contains("trace=0\n"), "menu bar speed control sets game.speed", sp)
		bot("ui speed 1")
		# the Trace Tracker (apps/tracetracker): Window > Trace Tracker opens it; idle, it says no trace
		# or where to buy Trace_Tracker
		bot("ui menu choose window Trace Tracker")
		var tt := bot("ui app tracetracker state")
		_check(tt.begins_with("version=") and (tt.contains("status=No trace\n") or tt.contains("status=Trace_Tracker not installed\n")),
				"Window > Trace Tracker opens the Trace Tracker", tt)
		bot("ui wm close tracetracker")
		_check(bot("ui cmd no.such").contains("unknown_command"), "unknown command through the client reported")
		_check(bot("ui cmd game.state").contains("\"ok\":true"), "ui cmd reaches the core")
		await _smoke_apps()
		var st := bot("ui state")
		_check(frame_tex != null and frame_tex.get_width() >= 640 and frame_tex.get_height() >= 480,
				"classic frames reach Godot", st.replace("\n", " "))

	# the shell (docs/reimagined/GODOT_SHELL.md), all through bot commands
	var list := bot("ui list")
	var all_apps := true
	for app in desktop.apps.apps():
		all_apps = all_apps and (not bool(app["dock"]) or list.contains("dock_%s|" % app["id"]))
	_check(all_apps, "dock has every app in apps.json")
	_check(model_mesh_count >= 2, "3D model loaded", "%d meshes" % model_mesh_count)
	bot("ui click dock_hardware")
	_check(bot("ui state").contains("focused=hardware"), "dock raises the 3D window", bot("ui wm state"))
	bot("ui click dock_hardware")
	_check(bot("ui state").contains("model_window=1"), "dock click keeps the focused 3D window open")
	bot("ui wm min hardware")
	_check(bot("ui state").contains("model_window=0"), "the 3D window minimises")
	bot("ui click dock_hardware")
	_check(bot("ui state").contains("model_window=1"), "dock restores the 3D window")
	_check(bot("ui click nosuch").begins_with("error"), "unknown ui button reported")
	var before := bot("ui wm list")
	var moved := bot("ui wm drag hardware -40 30")
	_check(not moved.begins_with("error") and moved != before, "window drags", moved)
	bot("ui wm move hardware %d %d" % [MODEL_WINDOW_POS.x, MODEL_WINDOW_POS.y])
	# every dock app has a scene now: pretend the Browser is not built to check the placeholder path
	var browser_scene: String = desktop.apps.get_app("browser").get("scene", "")
	desktop.apps.get_app("browser")["scene"] = ""
	var opened := bot("ui open browser")
	_check(opened.begins_with("browser|1|1|") and desktop.wm.window("browser").find_child("placeholder_browser", true, false) != null,
			"dock app opens a placeholder window", opened)
	_check(bot("ui dock state").contains("running=") and bot("ui dock list").contains("browser|1|1|"),
			"dock marks the open app running and focused", bot("ui dock list"))
	_check(bot("ui wm close browser") == "closed=browser\n", "window closes")
	desktop.apps.get_app("browser")["scene"] = browser_scene
	# the Monitor app (apps/monitor): the agent's state from game.state
	var mon := bot("ui open monitor")
	var mon_state := bot("ui app monitor state")
	_check(mon.begins_with("monitor|") and mon_state.contains("agent=godotbot\n") and not mon_state.contains("date=\n"),
			"Monitor app shows the agent", mon_state)
	bot("ui wm close monitor")
	# the world map app (apps/map, dock "Network"): draws what map.locations lists
	var map_open := bot("ui open network")
	var map_state := bot("ui app network state")
	_check(map_open.begins_with("network|") and not map_state.contains("locations=0\n"), "world map app shows the known links", map_state)
	bot("ui wm close network")
	# the Uplink services app (apps/uplink): news, rankings and both shops through the commands
	var up := bot("ui open uplink")
	var up_state := bot("ui app uplink state")
	_check(up.begins_with("uplink|") and not up_state.contains("news=0\n") and not up_state.contains("agents=0\n")
			and not up_state.contains("hardware=0\n") and bot("ui app uplink list software").contains("Password_Breaker|"),
			"Uplink services app shows news, rankings, software and hardware", up_state)
	bot("ui wm close uplink")
	# the Gateway app (apps/gateway): what gateway.state reports
	var gw_open := bot("ui open gateway")
	var gw_state := bot("ui app gateway state")
	_check(gw_open.begins_with("gateway|") and gw_state.contains("code=\n") and not gw_state.contains("model=\n") and not gw_state.contains("parts=0\n"),
			"Gateway app shows the gateway", gw_state)
	bot("ui wm close gateway")
	# the Market app (apps/market): the exchange through econ.* and stock.*
	var mk_open := bot("ui open market")
	var mk_state := bot("ui app market state")
	_check(mk_open.begins_with("market|") and not mk_state.contains("companies=0\n") and not mk_state.contains("selected=\n") and mk_state.contains("code=\n"),
			"Market app lists the companies", mk_state)
	bot("ui wm close market")
	# the Finance app (apps/finance): the agent's accounts through bank.accounts
	var fn_open := bot("ui open finance")
	var fn_state := bot("ui app finance state")
	_check(fn_open.begins_with("finance|") and not fn_state.contains("accounts=0\n") and fn_state.contains("code=\n"),
			"Finance app lists the agent's accounts", fn_state)
	bot("ui wm close finance")
	# the Status, Analyser and IRC apps (apps/status, apps/analyser, apps/irc): the classic local screens
	var st_open := bot("ui open status")
	var st_state := bot("ui app status state")
	_check(st_open.begins_with("status|") and st_state.contains("grade=Grade ") and not st_state.contains("uplink=\n"),
			"Status app shows the agent's ratings", st_state)
	bot("ui wm close status")
	var an_open := bot("ui open analyser")
	var an_state := bot("ui app analyser state")
	_check(an_open.begins_with("analyser|") and an_state.contains("code=\n") and not an_state.contains("route=\n"),
			"Analyser app shows the connection", an_state)
	bot("ui wm close analyser")
	var irc_open := bot("ui open irc")
	var irc_state := bot("ui app irc state")
	_check(irc_open.begins_with("irc|") and irc_state.contains("connected=0\n") and not irc_state.contains("server=\n"),
			"IRC app shows the connect form", irc_state)
	bot("ui wm close irc")
	# the Connection app (apps/connection): links, route builder, trace
	var cn_open := bot("ui open connection")
	var cn_state := bot("ui app connection state")
	_check(cn_open.begins_with("connection|") and not cn_state.contains("links=0\n") and cn_state.contains("code=\n"),
			"Connection app lists the links", cn_state)
	bot("ui wm close connection")
	# the Browser app (apps/browser): the remote screen the core has open
	var br_open := bot("ui open browser")
	var br_state := bot("ui app browser state")
	_check(br_open.begins_with("browser|") and not br_state.contains("kind=\n") and br_state.contains("code=\n"),
			"Browser app shows the remote screen", br_state)
	bot("ui wm close browser")
	# the Tools app (apps/tools): programs in memory and running tasks
	var tl_open := bot("ui open tools")
	var tl_state := bot("ui app tools state")
	_check(tl_open.begins_with("tools|") and not tl_state.contains("programs=0\n") and tl_state.contains("code=\n"),
			"Tools app lists the programs", tl_state)
	bot("ui wm close tools")
	var nid := bot("ui notify send success Shell ready|smoke check")
	_check(nid.begins_with("id=") and bot("ui notify list").contains("|success|"), "notification shows", nid)
	bot("ui notify advance 60")
	_check(bot("ui notify state").contains("visible=0"), "notification expires")
	var ml := bot("ui model load terminal")
	_check(ml.contains("path=res://models/terminal.gltf") and model_mesh_count >= 1, "model viewer switches models", ml)
	bot("ui model load " + MODEL_ID)
	_check(bot("ui assets validate").contains("problems=0"), "asset manifest valid")
	bot("ui open mail")
	bot("ui open missions")
	_check(bot("ui theme check").contains("violations=0"), "shell and apps use only theme tokens", bot("ui theme check"))
	bot("ui wm close mail")
	bot("ui wm close missions")
	_check(bot("ui settings list").contains("ui_scale=") and bot("ui settings set ui_scale 9").begins_with("error:"),
			"settings list and validation", bot("ui settings list"))
	_check(bot("ui open settings").begins_with("settings|1|1|") and desktop.wm.window("settings").find_child("set_theme", true, false) != null,
			"settings window opens with its form")
	bot("ui wm close settings")
	_check(bot("ui wm focus classic").begins_with("classic|"), "classic window focused again")

	if opts.has("shot") and DisplayServer.get_name() != "headless":
		await _frames(10)
		await RenderingServer.frame_post_draw
		var img := get_viewport().get_texture().get_image()
		if frame_tex != null:
			var d := _mirror_difference(core.get_frame(), img)
			_check(d > 12.0, "classic frame is the game, not a copy of Godot's own screen", "mean difference %.1f" % d)
		var err := img.save_png(str(opts["shot"]))
		_check(err == OK, "screenshot saved", str(opts["shot"]))

	print("GODOT BOT SMOKE " + ("PASSED" if smoke_fails == 0 else "FAILED"))
	get_tree().quit(0 if smoke_fails == 0 else 1)
