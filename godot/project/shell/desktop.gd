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
const SettingsStore := preload("res://shell/settings/settings_store.gd")
const SettingsPanel := preload("res://shell/settings/settings_panel.gd")
const SETTINGS_ENV := "UPLINK_SHELL_SETTINGS"
const LAYOUT_SAVE_DELAY := 0.5    # seconds after the last move/resize before the layout is written
const Scene3DLayer := preload("res://shell/model/scene3d_layer.gd")
const Shortcuts := preload("res://shell/input/shortcuts.gd")
const UiDriver := preload("res://shell/bot/ui_driver.gd")

var wm: Control
var scene3d: SubViewportContainer   # 3D backdrop between the background and the wm (off by default)
var dock: PanelContainer
var notify: Control
var apps: RefCounted
var assets: RefCounted
var menu_bar: PanelContainer
var menu_row: HBoxContainer      # main.gd adds status labels before the clock
var clock_label: Label
var shortcuts: Node               # keyboard shortcuts (shell/input/shortcuts.gd): ui keys / ui key
var driver: RefCounted            # generic bot UI driver (shell/bot/ui_driver.gd): ui ctl <verb>
var client: Node = null           # the command-layer CoreClient, set by main.gd (docs/reimagined/COMMANDS.md)
var _providers := {}             # app id -> Callable returning the window's content Control
var settings: RefCounted          # shell/settings/settings_store.gd, loaded in _ready
var settings_path := ""           # "" = env UPLINK_SHELL_SETTINGS, else user://shell_settings.json; set before add_child
var _settings_loaded := false
var _save_in := -1.0              # seconds until a pending settings/layout save; < 0 = none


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
	scene3d = Scene3DLayer.new()
	scene3d.set_registry(assets)
	add_child(scene3d)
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
	# Windows: minimise flies into the app's dock icon; zoom and snap stop above the dock.
	wm.minimize_target = _dock_target
	dock.item_rect_changed.connect(_update_wm_bottom_inset)
	wm.resized.connect(_update_wm_bottom_inset)
	shortcuts = Shortcuts.new(self)
	add_child(shortcuts)
	driver = UiDriver.new(self)
	# Leaving the dock by keyboard (Esc, or Enter on an app) gives focus back to the focused window.
	dock.keyboard_left.connect(func(_activated: bool) -> void:
		if wm.focused() != "":
			wm.focus_content(wm.focused()))

	settings = SettingsStore.new()
	settings.changed.connect(_on_setting_changed)
	register_content("settings", func() -> Control: return SettingsPanel.new(settings))
	wm.window_opened.connect(_track_window)
	wm.window_closed.connect(func(_id: String) -> void: _save_now())


func _ready() -> void:
	if not _settings_loaded:
		_settings_loaded = true
		var p := settings_path
		if p == "":
			p = OS.get_environment(SETTINGS_ENV)
		if p == "":
			p = SettingsStore.DEFAULT_PATH
		if settings.load(p) != OK or not settings.errors.is_empty():
			push_warning("shell settings %s: %s" % [p, ", ".join(settings.errors)])
	apply_settings()


func _exit_tree() -> void:
	if _save_in >= 0.0:
		_save_now()


## Applies every setting: theme (font_scale, theme), window scale, reduce_motion, toast time.
func apply_settings() -> void:
	theme = ShellTheme.build_with({"font_scale": settings.get_value("font_scale"),
		"theme": settings.get_value("theme")})
	Tokens.reduce_motion = bool(settings.get_value("reduce_motion"))
	notify.default_seconds = float(settings.get_value("toast_seconds"))
	if is_inside_tree():
		get_window().content_scale_factor = float(settings.get_value("ui_scale"))


func _on_setting_changed(key: String) -> void:
	if key in ["font_scale", "theme", "reduce_motion", "toast_seconds", "ui_scale"]:
		apply_settings()
	if _settings_loaded:
		_save_in = LAYOUT_SAVE_DELAY


## Records the window's rect in the settings layout whenever it moves, resizes or minimises.
func _track_window(id: String) -> void:
	var win: Control = wm.window(id)
	if win == null:
		return
	var rec := func() -> void: _record_window(id)
	win.item_rect_changed.connect(rec)
	win.visibility_changed.connect(rec)


func _record_window(id: String) -> void:
	if not bool(settings.get_value("remember_layout")):
		return
	var win: Control = wm.window(id)
	if win == null:
		return
	settings.record_window(id, Rect2(win.position, win.size), not win.visible)
	_save_in = LAYOUT_SAVE_DELAY


## Writes settings and layout now (window close, leaving the tree, debounce expiry).
func _save_now() -> void:
	_save_in = -1.0
	if not _settings_loaded:
		return
	var err: Error = settings.save()
	if err != OK:
		push_warning("shell settings not saved to %s: %s" % [settings.path, error_string(err)])


func _process(delta: float) -> void:
	if _save_in >= 0.0:
		_save_in -= delta
		if _save_in < 0.0:
			_save_now()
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
	var gear := Button.new()
	gear.name = "btn_settings"
	gear.text = "Settings"
	gear.flat = true
	gear.pressed.connect(func() -> void: open_app("settings"))
	menu_row.add_child(gear)
	menu_row.add_child(bell)
	clock_label = Label.new()
	clock_label.name = "clock"
	menu_row.add_child(clock_label)
	menu_bar.add_child(menu_row)
	menu_bar.resized.connect(func() -> void: wm.set_top_inset(menu_bar.position.y + menu_bar.size.y))
	add_child(menu_bar)


## Where window `id` minimises to: its dock button's centre in wm coordinates (null: wm fallback).
func _dock_target(id: String) -> Variant:
	var b: Control = dock.get_button(id) if dock.has_app(id) else null
	if b == null or not b.is_visible_in_tree():
		return null
	return b.get_global_rect().get_center() - wm.get_global_rect().position


## Zoom area bottom = dock top (plus the gap the wm adds itself).
func _update_wm_bottom_inset() -> void:
	if dock.visible:
		wm.set_bottom_inset(maxf(0.0, wm.size.y - dock.position.y))
	else:
		wm.set_bottom_inset(0.0)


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
	# A remembered rect (settings remember_layout) is used unless the caller places the window.
	var saved: Dictionary = settings.layout_for(id) if bool(settings.get_value("remember_layout")) else {}
	if not saved.is_empty() and not o.has("pos") and not o.has("size"):
		o["pos"] = saved["pos"]
		o["size"] = saved["size"]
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


## Shell bot commands: ui <wm|dock|notify|apps|assets|theme|settings|scene3d|open|app|keys|key|ctl> ...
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
		"settings":
			return settings.bot(args)
		"scene3d":
			return scene3d.bot(args)
		"app":
			var ap := args.strip_edges().split(" ", false, 1)
			if ap.is_empty():
				return "error: usage: app <id> <args>\n"
			var w: Control = wm.window(ap[0])
			if w == null:
				return "error: app '%s' is not open\n" % ap[0]
			var holder: Node = wm.content_of(ap[0])
			var c: Node = holder.get_child(0) if holder.get_child_count() > 0 else null
			if c == null or not c.has_method("bot"):
				return "error: app '%s' has no bot commands\n" % ap[0]
			return str(c.call("bot", ap[1] if ap.size() > 1 else ""))
		"keys":
			return shortcuts.list_text()
		"key":
			return shortcuts.key_command(args)
		"ctl":
			return driver.run(args)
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
