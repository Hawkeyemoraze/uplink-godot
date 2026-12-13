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
const DisplayScale := preload("res://shell/settings/display_scale.gd")   # hiDPI (polish-widgets)
const SETTINGS_ENV := "UPLINK_SHELL_SETTINGS"
const LAYOUT_SAVE_DELAY := 0.5    # seconds after the last move/resize before the layout is written
const Scene3DLayer := preload("res://shell/model/scene3d_layer.gd")
const Shortcuts := preload("res://shell/input/shortcuts.gd")
const UiDriver := preload("res://shell/bot/ui_driver.gd")
const GLASS_SHADER := preload("res://shaders/glass.gdshader")
const WALLPAPER_SHADER := preload("res://shaders/wallpaper.gdshader")
const DEFAULT_APP_NAME := "ZephyrOS"   # menu bar name while no window is focused
## Menu bar menus, left to right: [id, title, items]. An item is [text, action, shortcut hint]; a
## "-" text is a separator. `ui menu choose <title> <item>` runs the same action a click does.
const MENUS := [
	["system", "ZephyrOS", [["About ZephyrOS", "about", ""], ["-", "", ""],
		["Settings...", "settings", "Ctrl+,"], ["Notifications", "notifications", "Ctrl+N"]]],
	["file", "File", [["Open Settings", "settings", "Ctrl+,"], ["-", "", ""],
		["Close Window", "close", "Ctrl+W"]]],
	["edit", "Edit", [["Undo", "undo", "Ctrl+Z"], ["-", "", ""], ["Cut", "cut", "Ctrl+X"],
		["Copy", "copy", "Ctrl+C"], ["Paste", "paste", "Ctrl+V"], ["Select All", "select_all", "Ctrl+A"]]],
	["view", "View", [["Show 3D Backdrop", "toggle_scene3d", ""], ["-", "", ""],
		["Light Appearance", "theme_light", ""], ["Dark Appearance", "theme_dark", ""],
		["High Contrast", "theme_high_contrast", ""], ["-", "", ""], ["Reduce Motion", "toggle_motion", ""]]],
	["window", "Window", [["Minimise", "minimise", "Ctrl+M"], ["Zoom", "zoom", ""],
		["Close", "close", "Ctrl+W"], ["-", "", ""], ["Cycle Windows", "cycle", "Ctrl+Tab"]]],
	["help", "Help", [["About ZephyrOS", "about", ""], ["Keyboard Shortcuts", "shortcuts", ""]]],
]
const WEEKDAYS: PackedStringArray = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"]
const MONTHS: PackedStringArray = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep",
	"Oct", "Nov", "Dec"]

var wm: Control
var scene3d: SubViewportContainer   # 3D backdrop between the background and the wm (off by default)
var dock: PanelContainer
var notify: Control
var apps: RefCounted
var assets: RefCounted
var menu_bar: PanelContainer
var menu_row: HBoxContainer      # main.gd adds status labels before the clock
var clock_label: Label
var active_app_label: Label       # bold name of the focused app (menu bar, after the logo)
var menus := {}                   # menu id -> MenuButton (menu_<id>; the logo menu "system" is node "logo")
var last_menu_result := ""        # what the last menu action did (bot reply)
var wallpaper: ColorRect          # the "background" node: shaders/wallpaper.gdshader
var menu_glass: ColorRect         # frosted glass behind the menu bar
var _zoomed := {}                 # window id -> Rect2 before Window > Zoom (fallback zoom)
var _clock_minute := -1
var shortcuts: Node               # keyboard shortcuts (shell/input/shortcuts.gd): ui keys / ui key
var driver: RefCounted            # generic bot UI driver (shell/bot/ui_driver.gd): ui ctl <verb>
var client: Node = null           # the command-layer CoreClient, set by main.gd (docs/reimagined/COMMANDS.md)
var _providers := {}             # app id -> Callable returning the window's content Control
var settings: RefCounted          # shell/settings/settings_store.gd, loaded in _ready
var settings_path := ""           # "" = env UPLINK_SHELL_SETTINGS, else user://shell_settings.json; set before add_child
var _settings_loaded := false
var _save_in := -1.0              # seconds until a pending settings/layout save; < 0 = none
var _extra_menu := {}             # action -> {run: Callable -> String, state: Callable -> {checked, disabled}}
var _effective_scale := 1.0       # last effective display scale (_apply_scale), for new popups
var _extra_menu_ids := 1000       # popup item ids for add_menu_item (above the MENUS indexes)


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
	# ReImagined (polish-dock): toasts show the app's icon; a toast for an app in the background
	# makes its dock icon hop (danger: until the app is focused or clicked).
	notify.icon_for = func(app_id: String) -> Texture2D:
		return assets.load_icon(str(apps.get_app(app_id).get("icon", ""))) if apps.has(app_id) else null
	notify.notified.connect(_on_notified)
	add_child(notify)

	dock.app_pressed.connect(toggle_app)
	wm.window_opened.connect(func(id: String) -> void: dock.set_running(id, true))
	wm.window_closed.connect(func(id: String) -> void:
		dock.set_running(id, false)
		dock.set_focused(wm.focused()))
	wm.window_focused.connect(func(id: String) -> void: dock.set_focused(id))
	wm.window_minimized.connect(func(_id: String) -> void: dock.set_focused(wm.focused()))
	for sig: String in ["window_opened", "window_closed", "window_focused", "window_minimized", "window_restored"]:
		wm.connect(sig, func(_id: String) -> void: _update_active_app())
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
	_apply_palette()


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
	# hiDPI: grow a default-sized window on a Retina / 150-200% screen, follow window resizes.
	if bool(settings.get_value("ui_scale_auto")):
		DisplayScale.fit_window(get_window(), DisplayScale.screen_scale())
	if not get_window().size_changed.is_connected(_apply_scale):
		get_window().size_changed.connect(_apply_scale)
	# Popups (menus, option lists, tooltips) are viewports of their own: snap them like the root.
	if not get_tree().node_added.is_connected(_on_node_added):
		get_tree().node_added.connect(_on_node_added)
	apply_settings()


func _exit_tree() -> void:
	if _save_in >= 0.0:
		_save_now()


## Applies every setting: theme (font_scale, theme), window scale, reduce_motion, toast time,
## dock magnification.
func apply_settings() -> void:
	Tokens.reduce_motion = bool(settings.get_value("reduce_motion"))
	Tokens.set_theme(str(settings.get_value("theme")))
	if is_inside_tree():
		ShellTheme.set_display_scale(DisplayScale.info(get_window(), settings)["effective"])
	theme = ShellTheme.build_with({"font_scale": settings.get_value("font_scale"),
		"theme": Tokens.theme_name})
	_apply_palette()
	notify.default_seconds = float(settings.get_value("toast_seconds"))
	dock.magnify = bool(settings.get_value("dock_magnify"))
	_apply_scale()


## Window content scale from ui_scale and ui_scale_auto (shell/settings/display_scale.gd).
func _apply_scale() -> void:
	if not is_inside_tree():
		return
	var info := DisplayScale.info(get_window(), settings)
	get_window().content_scale_factor = float(info["factor"])
	ShellTheme.set_display_scale(float(info["effective"]))
	# Crisp text at 125% / 150%: snap drawing to device pixels between whole scales.
	_effective_scale = float(info["effective"])
	DisplayScale.apply_pixel_snap(get_window(), _effective_scale)
	for w: Node in get_window().find_children("*", "Window", true, false):
		DisplayScale.apply_pixel_snap(w as Window, _effective_scale)


func _on_node_added(n: Node) -> void:
	if n is Window and is_inside_tree():
		DisplayScale.apply_pixel_snap(n as Window, _effective_scale)


func _on_setting_changed(key: String) -> void:
	if key in ["font_scale", "theme", "reduce_motion", "toast_seconds", "ui_scale", "dock_magnify", "ui_scale_auto"]:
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
	var now := Time.get_datetime_dict_from_system()
	if int(now["minute"]) != _clock_minute:
		_clock_minute = int(now["minute"])
		clock_label.text = clock_text(now)


## The wallpaper: shaders/wallpaper.gdshader on a full-rect ColorRect, coloured from the palette.
func _background() -> Control:
	wallpaper = ColorRect.new()
	wallpaper.name = "background"
	var mat := ShaderMaterial.new()
	mat.shader = WALLPAPER_SHADER
	wallpaper.material = mat
	wallpaper.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	wallpaper.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return wallpaper


## Pushes the active palette into the pieces the Theme cannot reach: wallpaper and glass shader
## uniforms, and colour overrides others put on menu bar labels (old dark constants are adapted).
func _apply_palette() -> void:
	var p := Tokens.palette()
	var dark := Tokens.is_dark()
	var wm_mat := wallpaper.material as ShaderMaterial
	wm_mat.set_shader_parameter("base", p["wall_base"])
	wm_mat.set_shader_parameter("col_a", p["wall_a"])
	wm_mat.set_shader_parameter("col_b", p["wall_b"])
	wm_mat.set_shader_parameter("col_c", p["wall_c"])
	wm_mat.set_shader_parameter("col_d", p["wall_d"])
	wm_mat.set_shader_parameter("dark", 1.0 if dark else 0.0)
	wm_mat.set_shader_parameter("speed", 0.0 if Tokens.reduce_motion else Tokens.WALLPAPER_SPEED)
	var gm := menu_glass.material as ShaderMaterial
	gm.set_shader_parameter("tint", p["menu_bar"])
	gm.set_shader_parameter("radius", Tokens.GLASS_BLUR)
	gm.set_shader_parameter("saturation", 1.4 if dark else 1.7)
	for c in menu_row.get_children():
		var l := c as Label
		if l == null or not l.has_theme_color_override("font_color"):
			continue
		if not l.has_meta("ri_token_color"):
			l.set_meta("ri_token_color", l.get_theme_color("font_color"))
		l.add_theme_color_override("font_color", Tokens.adapt(l.get_meta("ri_token_color")))
	if is_instance_valid(menus.get("system")):
		(menus["system"] as Control).queue_redraw()
	_style_menu_bar()   # ReImagined (polish-dock)


## "Mon 7 Dec 11:30" for a Time datetime dictionary (weekday, day, month, hour, minute).
static func clock_text(dt: Dictionary) -> String:
	return "%s %d %s %02d:%02d" % [WEEKDAYS[int(dt.get("weekday", 0)) % 7], int(dt.get("day", 1)),
		MONTHS[clampi(int(dt.get("month", 1)) - 1, 0, 11)], int(dt.get("hour", 0)), int(dt.get("minute", 0))]


## The top bar: logo menu, the focused app's name, File Edit View Window Help, then (right)
## status labels main.gd inserts, Settings, the notification bell and the clock, on frosted glass.
func _build_menu_bar() -> void:
	menu_bar = PanelContainer.new()
	menu_bar.name = "menu_bar"
	menu_bar.theme_type_variation = "MenuBarPanel"
	menu_bar.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	menu_bar.offset_bottom = Tokens.MENU_BAR_H
	menu_bar.custom_minimum_size.y = Tokens.MENU_BAR_H
	menu_glass = ColorRect.new()
	menu_glass.name = "menu_glass"
	var gm := ShaderMaterial.new()
	gm.shader = GLASS_SHADER
	menu_glass.material = gm
	menu_glass.mouse_filter = Control.MOUSE_FILTER_IGNORE
	menu_bar.add_child(menu_glass)
	var margin := MarginContainer.new()
	margin.name = "menu_margin"
	margin.add_theme_constant_override("margin_left", Tokens.SPACE_M)
	margin.add_theme_constant_override("margin_right", Tokens.SPACE_M)
	menu_bar.add_child(margin)
	menu_row = HBoxContainer.new()
	menu_row.name = "menu_row"
	menu_row.add_theme_constant_override("separation", Tokens.SPACE_XS)
	margin.add_child(menu_row)

	for m: Array in MENUS:
		var mb := _menu_button(m[0], m[1], m[2])
		if m[0] == "system":
			mb.name = "logo"
			mb.text = ""
			mb.tooltip_text = DEFAULT_APP_NAME
			mb.custom_minimum_size = Vector2(Tokens.MENU_BAR_H + Tokens.SPACE_XS, 0)
			mb.draw.connect(_draw_logo.bind(mb))
			menu_row.add_child(mb)
			active_app_label = Label.new()
			active_app_label.name = "active_app"
			active_app_label.theme_type_variation = "MenuAppLabel"
			active_app_label.text = DEFAULT_APP_NAME
			active_app_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
			active_app_label.custom_minimum_size.x = Tokens.SPACE_XL * 3
			menu_row.add_child(active_app_label)
		else:
			menu_row.add_child(mb)

	var spacer := Control.new()
	spacer.name = "spacer"
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	spacer.mouse_filter = Control.MOUSE_FILTER_IGNORE
	menu_row.add_child(spacer)
	var gear := _bar_icon_button("btn_settings", "Settings", "gear")
	gear.pressed.connect(func() -> void: open_app("settings"))
	menu_row.add_child(gear)
	var bell := _bar_icon_button("btn_notifications", "Notifications", "bell")
	bell.pressed.connect(func() -> void: notify.toggle_panel())
	menu_row.add_child(bell)
	clock_label = Label.new()
	clock_label.name = "clock"
	clock_label.theme_type_variation = "MenuBarLabel"
	clock_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	clock_label.text = clock_text(Time.get_datetime_dict_from_system())
	menu_row.add_child(clock_label)
	menu_bar.resized.connect(func() -> void:
		wm.set_top_inset(menu_bar.position.y + menu_bar.size.y)
		(menu_glass.material as ShaderMaterial).set_shader_parameter("rect_size", menu_glass.size))
	add_child(menu_bar)
	_style_menu_bar()


## ReImagined (polish-dock): menu titles and bar buttons get a soft translucent rounded pill on
## hover (a stronger one while their menu is open), like the macOS menu bar; the high-contrast
## theme keeps the Theme's opaque styles. Re-run after every palette switch (_apply_palette).
func _style_menu_bar() -> void:
	var hc := Tokens.theme_name == "high_contrast"
	var dark := Tokens.is_dark()
	var buttons: Array[Control] = []
	for id: String in menus:
		buttons.append(menus[id] as Control)
	for n in ["btn_settings", "btn_notifications"]:
		var b := menu_row.get_node_or_null(n) as Control
		if b != null:
			buttons.append(b)
	var pad := Tokens.SPACE_S + 2
	for b in buttons:
		for st in ["hover", "pressed", "hover_pressed"]:
			if hc:
				b.remove_theme_stylebox_override(st)
				continue
			var open: bool = st != "hover"
			var sb := StyleBoxFlat.new()
			if open:
				sb.bg_color = Tokens.MENU_PILL_OPEN_DARK if dark else Tokens.MENU_PILL_OPEN_LIGHT
			else:
				sb.bg_color = Tokens.MENU_PILL_DARK if dark else Tokens.MENU_PILL_LIGHT
			sb.set_corner_radius_all(Tokens.RADIUS_S)
			sb.corner_detail = 8
			sb.anti_aliasing = true
			sb.content_margin_left = pad
			sb.content_margin_right = pad
			sb.content_margin_top = 1
			sb.content_margin_bottom = 1
			sb.expand_margin_top = -Tokens.BORDER_W * 3
			sb.expand_margin_bottom = -Tokens.BORDER_W * 3
			b.add_theme_stylebox_override(st, sb)


## ReImagined (polish-dock): a popup menu fades in quickly (its internal panel's modulate), skipped
## with Tokens.reduce_motion. menu_fade(id) reads it; finish_menu_fade() jumps to the end.
var _menu_fade: Tween


func _fade_in_popup(id: String) -> void:
	var panel := _popup_panel(id)
	if panel == null:
		return
	if _menu_fade != null and _menu_fade.is_valid():
		_menu_fade.kill()
	if Tokens.reduce_motion or not is_inside_tree():
		panel.modulate.a = 1.0
		return
	panel.modulate.a = 0.0
	_menu_fade = create_tween()
	_menu_fade.tween_property(panel, "modulate:a", 1.0, Tokens.MENU_POPUP_FADE) \
		.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)


func _popup_panel(id: String) -> CanvasItem:
	if not menus.has(id):
		return null
	for c in (menus[id] as MenuButton).get_popup().get_children(true):
		if c is CanvasItem:
			return c as CanvasItem
	return null


## Opacity of the menu's popup panel (1 when fully shown).
func menu_fade(id: String) -> float:
	var panel := _popup_panel(id)
	return panel.modulate.a if panel != null else 1.0


func finish_menu_fade() -> void:
	if _menu_fade != null and _menu_fade.is_valid():
		_menu_fade.custom_step(Tokens.MENU_POPUP_FADE * 2.0)


func _menu_button(id: String, title: String, items: Array) -> MenuButton:
	var mb := MenuButton.new()
	mb.name = "menu_" + id
	mb.text = title
	mb.flat = false
	mb.focus_mode = Control.FOCUS_NONE     # opening a menu must not take keys from the window
	mb.switch_on_hover = true
	mb.theme_type_variation = "MenuBarButton"
	var pop := mb.get_popup()
	pop.name = "popup_" + id
	for i in items.size():
		var it: Array = items[i]
		if it[0] == "-":
			pop.add_separator()
			continue
		if str(it[1]).begins_with("toggle_"):
			pop.add_check_item(it[0], i)
		elif str(it[1]).begins_with("theme_"):
			pop.add_radio_check_item(it[0], i)
		else:
			pop.add_item(it[0], i)
		var idx := pop.get_item_index(i)
		pop.set_item_metadata(idx, it[1])
		if it[2] != "":
			pop.set_item_tooltip(idx, it[2])
	pop.id_pressed.connect(func(item_id: int) -> void: _menu_action(id, item_id))
	pop.about_to_popup.connect(_refresh_menu.bind(id))
	pop.about_to_popup.connect(_fade_in_popup.bind(id))   # ReImagined (polish-dock)
	menus[id] = mb
	return mb


func _bar_icon_button(node_name: String, tip: String, glyph: String) -> Button:
	var b := Button.new()
	b.name = node_name
	b.tooltip_text = tip
	b.flat = false
	b.focus_mode = Control.FOCUS_NONE
	b.theme_type_variation = "MenuBarButton"
	b.icon = ShellTheme.glyph(glyph)
	b.icon_alignment = HORIZONTAL_ALIGNMENT_CENTER
	return b


## The logo: an original mark, three swept "wind" strokes in a rounded tile (accent colours).
func _draw_logo(mb: Control) -> void:
	var s := mb.size
	var h := minf(s.y - Tokens.SPACE_XS * 2, 18.0)
	var o := Vector2((s.x - h) / 2.0, (s.y - h) / 2.0)
	var cols: Array[Color] = [Tokens.accent("monitor"), Tokens.accent("tools"), Tokens.accent("market")]
	for i in 3:
		var y := o.y + h * (0.28 + 0.22 * i)
		var pts := PackedVector2Array()
		for k in 13:
			var f := k / 12.0
			var x := o.x + h * (0.08 + 0.84 * f) - (i - 1) * h * 0.06
			pts.append(Vector2(x, y + sin(f * PI * 1.5 + i * 0.7) * h * 0.08))
		mb.draw_polyline(pts, cols[i], maxf(2.0, h * 0.14), true)


## Adds an item to a menu bar menu for content the shell does not know (main.gd adds the game
## speed to View). run() returns the bot reply; state() returns {checked, disabled} before the
## menu opens. radio makes it a radio item; separator_before starts a new group.
func add_menu_item(menu_id: String, text: String, action: String, run: Callable, state: Callable = Callable(),
		radio := false, separator_before := false) -> void:
	if not menus.has(menu_id):
		return
	var pop := (menus[menu_id] as MenuButton).get_popup()
	if separator_before:
		pop.add_separator()
	if radio:
		pop.add_radio_check_item(text, _extra_menu_ids)
	else:
		pop.add_item(text, _extra_menu_ids)
	pop.set_item_metadata(pop.get_item_index(_extra_menu_ids), action)
	_extra_menu_ids += 1
	_extra_menu[action] = {"run": run, "state": state}


## Enables, checks and labels the items of a menu for the current state (before it opens).
func _refresh_menu(id: String) -> void:
	var pop := (menus[id] as MenuButton).get_popup()
	var has_win: bool = wm.focused() != ""
	for idx in pop.item_count:
		var act := str(pop.get_item_metadata(idx))
		if _extra_menu.has(act):
			var st: Callable = _extra_menu[act]["state"]
			var d: Dictionary = st.call() if st.is_valid() else {}
			pop.set_item_checked(idx, bool(d.get("checked", false)))
			pop.set_item_disabled(idx, bool(d.get("disabled", false)))
			continue
		match act:
			"minimise", "zoom", "close":
				pop.set_item_disabled(idx, not has_win)
			"cycle":
				pop.set_item_disabled(idx, wm.ids().size() < 2)
			"toggle_scene3d":
				pop.set_item_checked(idx, bool(scene3d.state().get("enabled", false)))
			"toggle_motion":
				pop.set_item_checked(idx, bool(settings.get_value("reduce_motion")))
			"settings":
				pop.set_item_disabled(idx, not apps.has("settings"))
		if act.begins_with("theme_"):
			pop.set_item_checked(idx, act.trim_prefix("theme_") == Tokens.theme_name)


func _menu_action(menu_id: String, item_id: int) -> void:
	var pop := (menus[menu_id] as MenuButton).get_popup()
	var idx := pop.get_item_index(item_id)
	if idx < 0:
		return
	last_menu_result = run_menu_action(str(pop.get_item_metadata(idx)))


## Runs one menu action by name; returns a short key=value result (or "error: ...").
func run_menu_action(act: String) -> String:
	var f: String = wm.focused()
	if _extra_menu.has(act):
		var st: Callable = _extra_menu[act]["state"]
		if st.is_valid() and bool((st.call() as Dictionary).get("disabled", false)):
			return "error: '%s' is not available now" % act
		return str((_extra_menu[act]["run"] as Callable).call())
	match act:
		"about":
			notify.notify(DEFAULT_APP_NAME, "A desktop for Uplink. Original art, made with Godot.", "info")
			return "about=1"
		"shortcuts":
			var lines := PackedStringArray()
			for line: String in str(shortcuts.list_text()).split("\n", false):
				var parts: PackedStringArray = line.split("|")
				if parts.size() >= 2:
					lines.append("%s: %s" % [parts[0], parts[1]])
			notify.notify("Keyboard shortcuts", "\n".join(lines), "info", {"seconds": 0.0})
			return "shortcuts=%d" % lines.size()
		"settings":
			return "opened=settings" if open_app("settings") != null else "error: no settings app"
		"notifications":
			return "panel=%d" % int(notify.toggle_panel())
		"close":
			return "closed=" + f if f != "" and wm.close(f) else "error: no focused window"
		"minimise":
			return "minimised=" + f if f != "" and wm.minimize(f) else "error: no focused window"
		"zoom":
			return zoom_window(f)
		"cycle":
			return "focused=" + wm.cycle()
		"toggle_scene3d":
			var on := not bool(scene3d.state().get("enabled", false))
			scene3d.set_enabled(on)
			return "scene3d=%d" % int(on)
		"toggle_motion":
			settings.set_value("reduce_motion", not bool(settings.get_value("reduce_motion")))
			return "reduce_motion=%d" % int(settings.get_value("reduce_motion"))
		"undo", "cut", "copy", "paste", "select_all":
			return _edit_action(act)
	if act.begins_with("theme_"):
		var e: String = settings.set_value("theme", act.trim_prefix("theme_"))
		return "theme=" + str(settings.get_value("theme")) if e == "" else "error: " + e
	return "error: unknown menu action '%s'" % act


## Window > Zoom: the window manager's own zoom when it has one, else fill the desktop above the
## dock and toggle back to the previous rect.
func zoom_window(id: String) -> String:
	if id == "" or wm.window(id) == null:
		return "error: no focused window"
	if wm.has_method("zoom"):
		wm.call("zoom", id)
		return "zoomed=" + id
	var win: Control = wm.window(id)
	if _zoomed.has(id):
		var r: Rect2 = _zoomed[id]
		_zoomed.erase(id)
		wm.move(id, r.position)
		wm.resize(id, r.size)
		return "zoomed=0\nwindow=" + id
	_zoomed[id] = Rect2(win.position, win.size)
	var top := menu_bar.size.y + Tokens.SPACE_S
	var bottom: float = dock.size.y + Tokens.SPACE_L * 2 if dock.visible else Tokens.SPACE_S
	wm.move(id, Vector2(Tokens.SPACE_S, top))
	wm.resize(id, Vector2(wm.size.x - Tokens.SPACE_S * 2, wm.size.y - top - bottom))
	return "zoomed=1\nwindow=" + id


func _edit_action(act: String) -> String:
	var fo: Control = get_viewport().gui_get_focus_owner() if is_inside_tree() else null
	if fo is LineEdit:
		var le := fo as LineEdit
		match act:
			"undo": le.menu_option(LineEdit.MENU_UNDO)
			"cut": le.menu_option(LineEdit.MENU_CUT)
			"copy": le.menu_option(LineEdit.MENU_COPY)
			"paste": le.menu_option(LineEdit.MENU_PASTE)
			"select_all": le.select_all()
		return "edit=" + act
	if fo is TextEdit:
		var te := fo as TextEdit
		match act:
			"undo": te.undo()
			"cut": te.cut()
			"copy": te.copy()
			"paste": te.paste()
			"select_all": te.select_all()
		return "edit=" + act
	return "error: no text field has focus"


## The bold app name after the logo follows the focused window's title.
func _update_active_app() -> void:
	if active_app_label == null:
		return
	var f: String = wm.focused()
	var title := DEFAULT_APP_NAME
	if f != "" and wm.window(f) != null:   # window_closed fires before focus moves on
		var w: Dictionary = wm.state()["windows"].get(f, {})
		title = str(w.get("title", f))
	active_app_label.text = title


func _find_menu(title: String) -> String:
	var t := title.strip_edges().to_lower()
	for m: Array in MENUS:
		if t == m[0] or t == str(m[1]).to_lower() or (m[0] == "system" and t == "logo"):
			return m[0]
	return ""


func _menu_items(id: String) -> PackedStringArray:
	var pop := (menus[id] as MenuButton).get_popup()
	var out := PackedStringArray()
	for idx in pop.item_count:
		if not pop.is_item_separator(idx):
			out.append(pop.get_item_text(idx))
	return out


## ui menu list | open <title> | close | choose <title> <item text>  (titles and items any case;
## the logo menu is "logo" or "system").
func menu_bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false, 2)
	var cmd := "list" if words.is_empty() else words[0]
	match cmd:
		"list":
			var out := PackedStringArray()
			for m: Array in MENUS:
				out.append("%s|%s" % [m[1] if m[0] != "system" else "logo", ",".join(_menu_items(m[0]))])
			out.append("active_app=" + active_app_label.text)
			return "\n".join(out)
		"open":
			if words.size() < 2:
				return "error: usage: menu open <title>"
			var id := _find_menu(" ".join(words.slice(1)))
			if id == "":
				return "error: no menu '%s'" % " ".join(words.slice(1))
			_refresh_menu(id)
			if is_inside_tree():
				(menus[id] as MenuButton).show_popup()
			var lines := PackedStringArray(["open=" + id])
			var pop := (menus[id] as MenuButton).get_popup()
			for idx in pop.item_count:
				if not pop.is_item_separator(idx):
					lines.append("%s|%d|%d" % [pop.get_item_text(idx), int(not pop.is_item_disabled(idx)),
						int(pop.is_item_checked(idx))])
			return "\n".join(lines)
		"close":
			for id: String in menus:
				(menus[id] as MenuButton).get_popup().hide()
			return "closed=1"
		"choose":
			if words.size() < 3:
				return "error: usage: menu choose <title> <item>"
			var id := _find_menu(words[1])
			if id == "":
				return "error: no menu '%s'" % words[1]
			_refresh_menu(id)
			var pop := (menus[id] as MenuButton).get_popup()
			var want := words[2].strip_edges().to_lower().trim_suffix("...")
			for idx in pop.item_count:
				if pop.is_item_separator(idx):
					continue
				var text := pop.get_item_text(idx)
				if text.to_lower().trim_suffix("...") != want:
					continue
				if pop.is_item_disabled(idx):
					return "error: '%s' is disabled" % text
				last_menu_result = ""
				pop.id_pressed.emit(pop.get_item_id(idx))
				pop.hide()
				return "chose=%s/%s\n%s" % [id, text, last_menu_result]
			return "error: no item '%s' in %s" % [words[2], id]
	return "error: unknown menu command '%s'" % cmd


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
	if bool(app.get("floating", false)):
		o["floating"] = true
	win = wm.open(id, str(app.get("title", id)), content, o)
	dock.bounce(id)   # launch bounce (visual only; a no-op for apps not in the dock)
	if content.has_method("shell_ready"):
		content.call("shell_ready", self)
	app_opened.emit(id)
	return win


## What a dock click does (macOS): open a closed app, restore a minimised one, raise a background
## one. Clicking the frontmost app's icon leaves it where it is (playtests s2 #45, s3 F19 found
## minimising it there surprising); Ctrl+M / the yellow light minimise.
func toggle_app(id: String) -> void:
	var win: Control = wm.window(id)
	if win == null:
		open_app(id)
	elif win.visible and wm.focused() == id:
		return
	else:
		wm.focus(id)


func _on_notified(id: int) -> void:
	for h in notify.history():
		if int(h.get("id", -1)) == id:
			var app := str(h.get("app", ""))
			if app != "" and dock.has_app(app) and wm.focused() != app:
				dock.attention(app, true, str(h.get("level", "")) == "danger")
			return


func _on_toast_activated(id: int) -> void:
	for h in notify.history():
		if int(h.get("id", -1)) == id and str(h.get("app", "")) != "":
			open_app(str(h["app"]))
			return


## Shell bot commands: ui <wm|dock|notify|apps|assets|theme|settings|scene3d|open|app|keys|key|ctl|menu> ...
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
			if args.strip_edges() == "scale":   # effective display scale (hiDPI)
				return "\n".join(DisplayScale.lines(DisplayScale.info(get_window(), settings)))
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
		"menu":
			return menu_bot(args)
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
