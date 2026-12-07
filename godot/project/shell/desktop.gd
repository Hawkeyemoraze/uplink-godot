extends Control
## ReImagined (Godot shell): the desktop that puts the shell pieces together
## (docs/reimagined/GODOT_SHELL.md): theme, background, menu bar, window manager, dock,
## notifications, the app list and the asset manifest. It knows nothing about the game core:
## main.gd registers content for the built-in apps, game screens come later through apps.json.

signal app_opened(id: String)

const Tokens := preload("res://shell/theme/tokens.gd")
const ShellTheme := preload("res://shell/theme/shell_theme.gd")
const WindowManager := preload("res://shell/wm/window_manager.gd")
const Dock := preload("res://shell/dock/dock.gd")
const NotificationCenter := preload("res://shell/notify/notification_center.gd")
const AppRegistry := preload("res://shell/apps/app_registry.gd")
const AssetRegistry := preload("res://assets/asset_registry.gd")

var wm: Control
var dock: PanelContainer
var notify: Control
var apps: RefCounted
var assets: RefCounted
var menu_bar: PanelContainer
var menu_row: HBoxContainer      # main.gd adds status labels before the clock
var clock_label: Label
var client: Node = null           # the command-layer CoreClient, set by main.gd (docs/reimagined/COMMANDS.md)
var _providers := {}             # app id -> Callable returning the window's content Control


func _init() -> void:
	name = "desktop"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	theme = ShellTheme.build()
	apps = AppRegistry.new()
	if apps.load() != OK:
		push_error("apps.json: " + ", ".join(apps.errors))
	assets = AssetRegistry.new()
	if assets.load() != OK:
		push_error("assets/manifest.json did not load")

	add_child(_background())
	wm = WindowManager.new()
	wm.name = "wm"
	add_child(wm)
	_build_menu_bar()
	dock = Dock.new()
	add_child(dock)
	dock.setup(apps.apps(), assets.load_icon)
	notify = NotificationCenter.new()
	notify.name = "notify"
	add_child(notify)

	dock.app_pressed.connect(toggle_app)
	wm.window_opened.connect(func(id: String) -> void: dock.set_running(id, true))
	wm.window_closed.connect(func(id: String) -> void:
		dock.set_running(id, false)
		dock.set_focused(wm.focused()))
	wm.window_focused.connect(func(id: String) -> void: dock.set_focused(id))
	wm.window_minimized.connect(func(_id: String) -> void: dock.set_focused(wm.focused()))
	notify.activated.connect(_on_toast_activated)


func _process(_delta: float) -> void:
	clock_label.text = Time.get_time_string_from_system().substr(0, 5)


func _background() -> Control:
	var bg := TextureRect.new()
	bg.name = "background"
	var grad := Gradient.new()
	grad.set_color(0, Tokens.BG_TOP)
	grad.set_color(1, Tokens.BG_BOTTOM)
	var gtex := GradientTexture2D.new()
	gtex.gradient = grad
	gtex.fill_from = Vector2(0, 0)
	gtex.fill_to = Vector2(1, 1)
	bg.texture = gtex
	bg.stretch_mode = TextureRect.STRETCH_SCALE
	bg.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	bg.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	bg.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return bg


func _build_menu_bar() -> void:
	menu_bar = PanelContainer.new()
	menu_bar.name = "menu_bar"
	menu_bar.theme_type_variation = "MenuBarPanel"
	menu_bar.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	menu_bar.offset_bottom = Tokens.MENU_BAR_H
	menu_row = HBoxContainer.new()
	menu_row.name = "menu_row"
	menu_row.add_theme_constant_override("separation", Tokens.SPACE_L)
	var logo := Label.new()
	logo.name = "logo"
	logo.text = "ZephyrOS"
	menu_row.add_child(logo)
	var spacer := Control.new()
	spacer.name = "spacer"
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	menu_row.add_child(spacer)
	var bell := Button.new()
	bell.name = "btn_notifications"
	bell.text = "Notifications"
	bell.flat = true
	bell.pressed.connect(func() -> void: notify.toggle_panel())
	menu_row.add_child(bell)
	clock_label = Label.new()
	clock_label.name = "clock"
	menu_row.add_child(clock_label)
	menu_bar.add_child(menu_row)
	add_child(menu_bar)


## Content for an app window: provider(id) -> Control. Built-in apps use this; others
## instance their apps.json scene, or show a placeholder until their app exists.
func register_content(id: String, provider: Callable) -> void:
	_providers[id] = provider


func open_app(id: String, opts: Dictionary = {}) -> Control:
	if not apps.has(id):
		return null
	var win: Control = wm.window(id)
	if win != null:
		wm.focus(id)
		return win
	var app: Dictionary = apps.get_app(id)
	var content: Control = null
	if _providers.has(id):
		content = _providers[id].call()
	elif str(app.get("scene", "")) != "" and ResourceLoader.exists(str(app["scene"])):
		var packed := load(str(app["scene"])) as PackedScene
		if packed != null:
			content = packed.instantiate() as Control
	if content == null:
		content = apps.placeholder_content(id)
	var o := opts.duplicate()
	if not o.has("size"):
		o["size"] = Vector2(app.get("size", Tokens.WINDOW_MIN * 3))
	win = wm.open(id, str(app.get("title", id)), content, o)
	if content.has_method("shell_ready"):
		content.call("shell_ready", self)
	app_opened.emit(id)
	return win


## What a dock click does: open a closed app, raise a background one, minimise the focused one.
func toggle_app(id: String) -> void:
	var win: Control = wm.window(id)
	if win == null:
		open_app(id)
	elif win.visible and wm.focused() == id:
		wm.minimize(id)
	else:
		wm.focus(id)


func _on_toast_activated(id: int) -> void:
	for h in notify.history():
		if int(h.get("id", -1)) == id and str(h.get("app", "")) != "":
			open_app(str(h["app"]))
			return


## Shell bot commands: ui <wm|dock|notify|apps|assets|theme|open> ...
func bot(component: String, args: String) -> String:
	var r := _bot(component, args)
	return r if r.ends_with("\n") or r == "" else r + "\n"


func _bot(component: String, args: String) -> String:
	match component:
		"wm":
			return wm.bot(args)
		"dock":
			return dock.bot(args)
		"notify":
			return notify.bot(args)
		"apps":
			return apps.bot(args)
		"assets":
			return assets.bot(args)
		"theme":
			return ShellTheme.bot(args, self)
		"app":
			var ap := args.strip_edges().split(" ", false, 1)
			if ap.is_empty():
				return "error: usage: app <id> <args>\n"
			var w: Control = wm.window(ap[0])
			if w == null:
				return "error: app '%s' is not open\n" % ap[0]
			var c: Node = w.call("content").get_child(0) if w.call("content").get_child_count() > 0 else null
			if c == null or not c.has_method("bot"):
				return "error: app '%s' has no bot commands\n" % ap[0]
			return str(c.call("bot", ap[1] if ap.size() > 1 else ""))
		"open":
			var id := args.strip_edges()
			if id == "":
				return "error: usage: open <app id>\n"
			if open_app(id) == null:
				return "error: no app '%s'\n" % id
			return _window_line(id)
	return "error: unknown shell component '%s'\n" % component


func _window_line(id: String) -> String:
	for line in wm.bot("list").split("\n", false):
		if line.begins_with(id + "|"):
			return line + "\n"
	return "error: no window '%s'\n" % id
