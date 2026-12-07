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
## Environment: UPLINK_GODOT_BOT_DIR=<folder> polls <folder>/cmd.txt and writes reply.txt, like the classic bot.

const DOCK_APPS := ["Monitor", "Network", "Connection", "Tools", "Mail", "Missions", "Browser", "Gateway", "Market"]
const ACCENTS := [Color("#4fc3f7"), Color("#81c784"), Color("#ffb74d"), Color("#ba68c8"), Color("#e57373"),
		Color("#fff176"), Color("#4db6ac"), Color("#90a4ae"), Color("#f06292")]
const GLASS_SHADER := preload("res://shaders/glass.gdshader")
const MODEL_PATH := "res://models/rack.gltf"
const CoreClient := preload("res://scripts/core_client.gd")
const MailApp := preload("res://scripts/apps/mail_app.gd")
const MissionsApp := preload("res://scripts/apps/missions_app.gd")

var core: Node = null
var core_running := false
var client: Node = null       # CoreClient: commands and events (docs/reimagined/COMMANDS.md)
var opts := {}

var game_window: Control
var game_view: TextureRect
var frame_tex: ImageTexture
var model_window: Control
var model_root: Node3D
var model_mesh_count := 0
var mail_window: Control       # native apps on CoreClient only (scripts/apps/)
var mail_app: Control
var missions_window: Control
var missions_app: Control
var dock_box: HBoxContainer
var clock_label: Label
var status_agent: Label
var status_balance: Label
var last_click := ""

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
	client.event.connect(_on_core_event)
	mail_app.setup(client)
	missions_app.setup(client)
	client.resync.connect(func(_dropped: int) -> void: _refresh_status())
	OS.set_environment("UPLINK_HIDDEN_WINDOW", "1")   # Godot shows the frames itself
	core_running = core.start(_game_dir(), PackedStringArray(["-graphics_fullscreen"]))
	if core_running:
		core.set_capture(true)
	else:
		push_error("UplinkCore failed to start from " + _game_dir())


func _process(delta: float) -> void:
	if core_running and not core.is_finished():
		core.step(1)
		client.poll()
		var img: Image = core.get_frame()
		if img != null:
			if frame_tex == null or frame_tex.get_size() != Vector2(img.get_size()):
				frame_tex = ImageTexture.create_from_image(img)
				game_view.texture = frame_tex
			else:
				frame_tex.update(img)
	if model_root != null:
		model_root.rotate_y(delta * 0.4)
	if clock_label != null:
		clock_label.text = Time.get_time_string_from_system().substr(0, 5)
	if bot_dir != "":
		bot_timer += delta
		if bot_timer >= 0.2:
			bot_timer = 0.0
			_poll_bot_folder()


# ---- desktop -------------------------------------------------------------------------

func _build_desktop() -> void:
	var bg := TextureRect.new()
	var grad := Gradient.new()
	grad.set_color(0, Color("#0b1a2e"))
	grad.set_color(1, Color("#1d3b5c"))
	var gtex := GradientTexture2D.new()
	gtex.gradient = grad
	gtex.fill_from = Vector2(0, 0)
	gtex.fill_to = Vector2(1, 1)
	bg.texture = gtex
	bg.stretch_mode = TextureRect.STRETCH_SCALE
	bg.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	bg.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	bg.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(bg)

	_build_menu_bar()

	game_window = _make_window("game_window", "Classic gateway", Vector2(40, 52), Vector2(840, 680), ACCENTS[0])
	game_view = TextureRect.new()
	game_view.name = "game_view"
	game_view.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	game_view.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	game_view.size_flags_vertical = Control.SIZE_EXPAND_FILL
	game_view.focus_mode = Control.FOCUS_ALL
	game_view.mouse_filter = Control.MOUSE_FILTER_STOP
	game_view.gui_input.connect(_on_game_input)
	game_window.get_meta("content").add_child(game_view)

	model_window = _make_window("model_window", "Hardware (3D)", Vector2(910, 52), Vector2(480, 420), ACCENTS[7])
	model_window.get_meta("content").add_child(_build_model_view())

	_build_apps()
	_build_dock()


func _build_menu_bar() -> void:
	var bar := PanelContainer.new()
	bar.name = "menu_bar"
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.03, 0.06, 0.1, 0.75)
	sb.content_margin_left = 14
	sb.content_margin_right = 14
	bar.add_theme_stylebox_override("panel", sb)
	bar.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	bar.offset_bottom = 30
	var row := HBoxContainer.new()
	var logo := Label.new()
	logo.text = "ZephyrOS"
	logo.add_theme_color_override("font_color", Color("#cfe8ff"))
	row.add_child(logo)
	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(spacer)
	status_agent = Label.new()
	status_agent.name = "status_agent"
	status_agent.add_theme_color_override("font_color", Color("#9fd4ff"))
	row.add_child(status_agent)
	status_balance = Label.new()
	status_balance.name = "status_balance"
	status_balance.custom_minimum_size = Vector2(130, 0)
	status_balance.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	status_balance.add_theme_color_override("font_color", Color("#81c784"))
	row.add_child(status_balance)
	clock_label = Label.new()
	clock_label.add_theme_color_override("font_color", Color("#cfe8ff"))
	row.add_child(clock_label)
	bar.add_child(row)
	add_child(bar)


## Menu bar status, kept up to date by the core's events only (no per-frame polling).
func _on_core_event(ev: Dictionary) -> void:
	var data: Dictionary = ev.get("data", {})
	match str(ev.get("type", "")):
		"session.started":
			status_agent.text = str(data.get("handle", ""))
		"session.ended":
			status_agent.text = ""
			status_balance.text = ""
		"agent.balance":
			status_balance.text = "%d c" % int(data.get("balance", 0))


## Re-reads the status after missed events.
func _refresh_status() -> void:
	var st: Dictionary = client.result("game.state")
	var running: bool = st.get("running", false)
	status_agent.text = str(st.get("handle", "")) if running else ""
	status_balance.text = ("%d c" % int(st.get("balance", 0))) if running else ""


## A glass window: blurred backdrop, border with the app's accent, title, content box.
## The content container is stored in the "content" meta.
func _make_window(node_name: String, title: String, pos: Vector2, size: Vector2, accent: Color) -> Control:
	var win := Control.new()
	win.name = node_name
	win.position = pos
	win.size = size
	win.clip_contents = true

	var glass := ColorRect.new()
	var mat := ShaderMaterial.new()
	mat.shader = GLASS_SHADER
	glass.material = mat
	glass.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	glass.mouse_filter = Control.MOUSE_FILTER_IGNORE
	win.add_child(glass)

	var frame := Panel.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(1, 1, 1, 0.03)
	sb.border_color = Color(accent, 0.8)
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(10)
	sb.shadow_color = Color(accent, 0.25)
	sb.shadow_size = 8
	frame.add_theme_stylebox_override("panel", sb)
	frame.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	win.add_child(frame)

	var box := VBoxContainer.new()
	box.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	box.offset_left = 10
	box.offset_right = -10
	box.offset_top = 6
	box.offset_bottom = -10
	var label := Label.new()
	label.text = title
	label.add_theme_color_override("font_color", accent.lightened(0.3))
	box.add_child(label)
	win.add_child(box)
	win.set_meta("content", box)
	add_child(win)
	return win


## The native apps (Mail, Missions): hidden glass windows, toggled from the dock.
func _build_apps() -> void:
	mail_window = _make_window("mail_window", "Mail", Vector2(300, 110), Vector2(760, 560), ACCENTS[4])
	mail_app = MailApp.new()
	mail_window.get_meta("content").add_child(mail_app)
	mail_window.visible = false
	missions_window = _make_window("missions_window", "Missions", Vector2(360, 150), Vector2(760, 560), ACCENTS[5])
	missions_app = MissionsApp.new()
	missions_window.get_meta("content").add_child(missions_app)
	missions_window.visible = false


func _build_model_view() -> Control:
	var container := SubViewportContainer.new()
	container.name = "model_view"
	container.stretch = true
	container.size_flags_vertical = Control.SIZE_EXPAND_FILL
	var vp := SubViewport.new()
	vp.own_world_3d = true
	vp.transparent_bg = true
	container.add_child(vp)

	var cam := Camera3D.new()
	cam.position = Vector3(1.8, 1.6, 2.6)
	vp.add_child(cam)
	cam.look_at_from_position(cam.position, Vector3(0, 0.9, 0))
	var light := DirectionalLight3D.new()
	light.rotation_degrees = Vector3(-40, 30, 0)
	light.light_energy = 1.4
	vp.add_child(light)
	var env := Environment.new()
	env.background_mode = Environment.BG_CLEAR_COLOR
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color("#9fb8d8")
	env.ambient_light_energy = 0.8
	var world_env := WorldEnvironment.new()
	world_env.environment = env
	vp.add_child(world_env)

	model_root = Node3D.new()
	model_root.name = "model_root"
	vp.add_child(model_root)
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	var err := doc.append_from_file(ProjectSettings.globalize_path(MODEL_PATH), state)
	if err == OK:
		var scene: Node = doc.generate_scene(state)
		if scene != null:
			model_root.add_child(scene)
			model_mesh_count = _count_meshes(scene)
	else:
		push_error("could not load %s (%d)" % [MODEL_PATH, err])
	return container


func _count_meshes(n: Node) -> int:
	var c := 1 if n is MeshInstance3D else 0
	for child in n.get_children():
		c += _count_meshes(child)
	return c


func _build_dock() -> void:
	var dock := PanelContainer.new()
	dock.name = "dock"
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.05, 0.09, 0.15, 0.7)
	sb.set_corner_radius_all(14)
	sb.content_margin_left = 10
	sb.content_margin_right = 10
	sb.content_margin_top = 6
	sb.content_margin_bottom = 6
	dock.add_theme_stylebox_override("panel", sb)
	dock_box = HBoxContainer.new()
	dock_box.add_theme_constant_override("separation", 8)
	for i in DOCK_APPS.size():
		_add_dock_button("dock_" + DOCK_APPS[i].to_lower(), DOCK_APPS[i], ACCENTS[i])
	_add_dock_button("dock_classic", "Classic", Color("#cfd8dc"))
	_add_dock_button("dock_3d", "3D", Color("#cfd8dc"))
	dock.add_child(dock_box)
	dock.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, 14)
	dock.grow_horizontal = Control.GROW_DIRECTION_BOTH
	dock.grow_vertical = Control.GROW_DIRECTION_BEGIN
	add_child(dock)


func _add_dock_button(node_name: String, caption: String, accent: Color) -> void:
	var b := Button.new()
	b.name = node_name
	b.text = caption
	b.tooltip_text = caption
	b.custom_minimum_size = Vector2(64, 40)
	b.add_theme_color_override("font_color", accent)
	b.pressed.connect(_on_dock.bind(node_name))
	dock_box.add_child(b)


func _on_dock(node_name: String) -> void:
	last_click = node_name
	match node_name:
		"dock_classic":
			game_window.visible = not game_window.visible
		"dock_3d":
			model_window.visible = not model_window.visible
		"dock_mail", "dock_missions":
			var win := mail_window if node_name == "dock_mail" else missions_window
			win.visible = not win.visible
			if win.visible:
				move_child(win, get_node("dock").get_index() - 1)   # in front of the other windows, under the dock
		_:
			pass   # apps are rebuilt one per PR (docs/reimagined/GODOT.md, phase 5)


# ---- input to the classic game -------------------------------------------------------

func _to_game(p: Vector2) -> Vector2i:
	if frame_tex == null:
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


func _bot_ui(args: String) -> String:
	var parts := args.split(" ", false, 1)
	var cmd := parts[0] if parts.size() > 0 else "state"
	match cmd:
		"list":
			var out := ""
			for c in [game_window, model_window, mail_window, missions_window]:
				out += "%s|%d|%d,%d,%d,%d\n" % [c.name, int(c.visible), c.position.x, c.position.y, c.size.x, c.size.y]
			for b in dock_box.get_children():
				out += "%s|%d|%s\n" % [b.name, int(b.visible), b.text]
			return out
		"click":
			if parts.size() < 2:
				return "error: ui click <name>\n"
			var b := dock_box.get_node_or_null(NodePath(parts[1]))
			if b == null:
				return "error: no button '%s'\n" % parts[1]
			(b as Button).pressed.emit()
			return "ok\n"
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
		"mail", "missions":
			# what the app shows: ui mail | ui mail open <row> (rows as the list orders them)
			var app := mail_app if cmd == "mail" else missions_app
			var sub := parts[1].split(" ", false) if parts.size() > 1 else PackedStringArray()
			if sub.is_empty():
				return app.bot_rows()
			if sub[0] == "open" and sub.size() == 2 and sub[1].is_valid_int():
				return app.bot_open(int(sub[1]))
			return "error: ui %s [open <row>]\n" % cmd
		"status":
			return "agent=%s\nbalance=%s\n" % [status_agent.text, status_balance.text]
		"state":
			var fs := frame_tex.get_size() if frame_tex != null else Vector2.ZERO
			return "core=%d\ngame_window=%d\nmodel_window=%d\nmail_window=%d\nmissions_window=%d\nframe=%dx%d\nmeshes=%d\nlast_click=%s\n" % [
				int(core_running), int(game_window.visible), int(model_window.visible), int(mail_window.visible),
				int(missions_window.visible), fs.x, fs.y, model_mesh_count, last_click]
	return "error: unknown ui command '%s'\n" % cmd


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


## Mail and Missions through the dock: the apps show what the commands return, and open rows.
func _smoke_apps() -> void:
	bot("ui click dock_mail")
	_check(bot("ui state").contains("mail_window=1") and bot("ui list").contains("mail_window|1|"), "dock opens Mail")
	var mails: Array = client.result("messages.list").get("items", [])
	_check(mail_app.rows.size() == mails.size() and bot("ui mail").begins_with("rows=%d " % mails.size()),
			"Mail shows every messages.list row", bot("ui mail"))
	if mails.size() > 0:
		var want := str(client.result("message.read", {"index": int(mails[0]["index"])}).get("body", ""))
		_check(want != "" and bot("ui mail open 0").contains(want), "Mail opens a row and shows its body")
	_check(bot("ui mail open 9999").begins_with("error"), "Mail reports a missing row")
	bot("ui click dock_mail")
	_check(bot("ui state").contains("mail_window=0"), "dock closes Mail")

	if client.result("missions.list").get("items", []).is_empty():
		bot("job take")       # a new agent has no missions yet: take a contract from the board
		await _frames(2)
	bot("ui click dock_missions")
	_check(bot("ui state").contains("missions_window=1"), "dock opens Missions")
	var missions: Array = client.result("missions.list").get("items", [])
	_check(missions.size() > 0 and missions_app.rows.size() == missions.size()
			and bot("ui missions").begins_with("rows=%d " % missions.size()),
			"Missions shows every missions.list row (after mission.added)", bot("ui missions"))
	if missions.size() > 0:
		_check(bot("ui missions open 0").contains(str(missions[0]["description"])), "Missions opens a row and shows its details")
	bot("ui click dock_missions")
	_check(bot("ui state").contains("missions_window=0"), "dock closes Missions")


func _run_bot_smoke() -> void:
	_check(core != null, "extension loaded")
	_check(core_running, "core started", _game_dir())
	if core_running:
		await _frames(30)
		_check(not core.is_finished(), "core running after 30 frames")
		var r := bot("newagent godotbot")
		_check(not r.begins_with("error"), "newagent", r)
		# the new world takes a moment to build; wait up to ~10 s of frames for it
		for i in 300:
			r = bot("state")
			if r.contains("handle=godotbot"):
				break
			await _frames(1)
		_check(r.contains("handle=godotbot"), "core state names the agent", r)
		_check(bot("nosuch").contains("unknown command"), "unknown core command reported")
		# the command layer, through the same Godot client the UI uses
		var gs: Dictionary = client.result("game.state")
		_check(str(gs.get("handle", "")) == "godotbot", "game.state through the client", JSON.stringify(gs))
		await _frames(2)
		var want := "%d c" % int(gs.get("balance", -1))
		_check(status_balance.text == want and status_agent.text == "godotbot",
				"menu bar status follows core events", bot("ui status"))
		_check(bot("ui events session.").contains("\"session.started\""), "Godot received session.started")
		_check(bot("ui cmd no.such").contains("unknown_command"), "unknown command through the client reported")
		_check(bot("ui cmd game.state").contains("\"ok\":true"), "ui cmd reaches the core")
		await _smoke_apps()
		var st := bot("ui state")
		_check(frame_tex != null and frame_tex.get_width() >= 640 and frame_tex.get_height() >= 480,
				"classic frames reach Godot", st.replace("\n", " "))

	var list := bot("ui list")
	var all_apps := true
	for app in DOCK_APPS:
		all_apps = all_apps and list.contains("dock_" + app.to_lower())
	_check(all_apps, "dock has every app")
	_check(model_mesh_count >= 2, "3D model loaded", "%d meshes" % model_mesh_count)
	bot("ui click dock_3d")
	_check(bot("ui state").contains("model_window=0"), "dock toggles the 3D window off")
	bot("ui click dock_3d")
	_check(bot("ui state").contains("model_window=1"), "dock toggles the 3D window on")
	_check(bot("ui click nosuch").begins_with("error"), "unknown ui button reported")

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
