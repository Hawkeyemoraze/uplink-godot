# ReImagined (Godot shell): the top menu bar (docs/reimagined/GODOT_SHELL.md, "Menu bar").
extends GdUnitTestSuite

const Desktop := preload("res://shell/desktop.gd")
const Tokens := preload("res://shell/theme/tokens.gd")

const PATH := "user://test_shell_menu/settings.json"

var desk: Control


func before_test() -> void:
	desk = Desktop.new()
	desk.settings_path = PATH
	desk.size = Vector2(1440, 900)
	add_child(desk)


func after_test() -> void:
	desk.free()
	Tokens.set_theme(Tokens.DEFAULT_THEME)
	Tokens.reduce_motion = false
	if FileAccess.file_exists(PATH):
		DirAccess.remove_absolute(PATH)


func test_stable_node_names() -> void:
	assert_object(desk.get_node_or_null("menu_bar")).is_not_null()
	for n in ["logo", "active_app", "menu_file", "menu_edit", "menu_view", "menu_window", "menu_help",
			"btn_settings", "btn_notifications", "clock"]:
		assert_object(desk.menu_row.get_node_or_null(n)).override_failure_message(n).is_not_null()
	assert_float(desk.menu_bar.size.y).is_between(26.0, 28.0)


func test_list_shows_menus_and_active_app() -> void:
	var out: String = desk.bot("menu", "list")
	for title in ["logo|", "File|", "Edit|", "View|", "Window|", "Help|"]:
		assert_str(out).contains(title)
	assert_str(out).contains("Minimise,Zoom,Close,Cycle Windows")
	assert_str(out).contains("active_app=" + Desktop.DEFAULT_APP_NAME)


func test_active_app_follows_focus() -> void:
	desk.open_app("mail")
	assert_str(desk.active_app_label.text).is_equal(str(desk.wm.state()["windows"]["mail"]["title"]))
	desk.open_app("settings")
	assert_str(desk.active_app_label.text).is_equal(str(desk.wm.state()["windows"]["settings"]["title"]))
	desk.wm.close("settings")
	desk.wm.close("mail")
	assert_str(desk.active_app_label.text).is_equal(Desktop.DEFAULT_APP_NAME)


func test_window_items_disabled_without_window() -> void:
	var out: String = desk.bot("menu", "open window")
	assert_str(out).contains("open=window")
	assert_str(out).contains("Minimise|0|0")
	assert_str(desk.bot("menu", "choose window close")).starts_with("error: ")
	desk.bot("menu", "close")


func test_window_menu_minimise_close_cycle_zoom() -> void:
	desk.open_app("mail")
	desk.open_app("settings")
	assert_str(desk.bot("menu", "choose Window Cycle Windows")).contains("focused=")
	var f: String = desk.wm.focused()
	var before: Vector2 = desk.wm.window(f).size
	assert_str(desk.bot("menu", "choose window zoom")).contains("zoom")
	assert_bool(desk.wm.window(f).size.x > before.x).is_true()
	desk.bot("menu", "choose window zoom")
	if not desk.wm.has_method("zoom"):
		assert_vector(desk.wm.window(f).size).is_equal(before)
	assert_str(desk.bot("menu", "choose window minimise")).contains("minimised=" + f)
	var g: String = desk.wm.focused()
	assert_str(desk.bot("menu", "choose window close")).contains("closed=" + g)
	assert_object(desk.wm.window(g)).is_null()


func test_view_menu_switches_theme_and_backdrop() -> void:
	assert_str(desk.bot("menu", "choose view dark appearance")).contains("theme=dark")
	assert_str(Tokens.theme_name).is_equal("dark")
	assert_object(desk.theme.get_color("font_color", "Label")).is_equal(Tokens.TEXT)
	var open: String = desk.bot("menu", "open view")
	assert_str(open).contains("Dark Appearance|1|1")
	assert_str(open).contains("Light Appearance|1|0")
	desk.bot("menu", "close")
	assert_str(desk.bot("menu", "choose view light appearance")).contains("theme=light")
	assert_object(desk.theme.get_color("font_color", "Label")).is_equal(Tokens.LIGHT_TEXT)
	assert_str(desk.bot("menu", "choose view show 3d backdrop")).contains("scene3d=")
	assert_str(desk.bot("theme", "check")).contains("violations=0")


func test_reduce_motion_stops_wallpaper() -> void:
	desk.bot("menu", "choose view reduce motion")
	var m := desk.wallpaper.material as ShaderMaterial
	assert_float(float(m.get_shader_parameter("speed"))).is_equal(0.0)
	desk.bot("menu", "choose view reduce motion")
	assert_float(float(m.get_shader_parameter("speed"))).is_equal(Tokens.WALLPAPER_SPEED)


func test_logo_menu_opens_settings() -> void:
	assert_str(desk.bot("menu", "choose logo settings")).contains("opened=settings")
	assert_object(desk.wm.window("settings")).is_not_null()


func test_errors() -> void:
	assert_str(desk.bot("menu", "open nope")).starts_with("error: ")
	assert_str(desk.bot("menu", "choose file nope")).starts_with("error: ")
	assert_str(desk.bot("menu", "frob")).starts_with("error: ")
	assert_str(desk.bot("menu", "choose")).starts_with("error: ")


func test_clock_text_has_date() -> void:
	var t: String = Desktop.clock_text({"weekday": 1, "day": 7, "month": 12, "hour": 9, "minute": 5})
	assert_str(t).is_equal("Mon 7 Dec 09:05")


# ---- menu bar feel, desktop wiring (polish-dock) ---------------------------------------

func _pill(node: String, state: String) -> StyleBoxFlat:
	var b := desk.menu_row.get_node(node) as Control
	return b.get_theme_stylebox(state) as StyleBoxFlat if b.has_theme_stylebox_override(state) else null


func test_menu_titles_get_a_soft_rounded_pill() -> void:
	for n in ["menu_file", "menu_window", "logo", "btn_settings"]:
		var hover := _pill(n, "hover")
		assert_object(hover).override_failure_message(n).is_not_null()
		assert_object(hover.bg_color).is_equal(Tokens.MENU_PILL_LIGHT)
		assert_int(hover.corner_radius_top_left).is_equal(Tokens.RADIUS_S)
		assert_object(_pill(n, "pressed").bg_color).is_equal(Tokens.MENU_PILL_OPEN_LIGHT)
	desk.settings.set_value("theme", "dark")
	assert_object(_pill("menu_file", "hover").bg_color).is_equal(Tokens.MENU_PILL_DARK)
	assert_object(_pill("menu_file", "hover_pressed").bg_color).is_equal(Tokens.MENU_PILL_OPEN_DARK)
	desk.settings.set_value("theme", "high_contrast")      # keeps the Theme's opaque styles
	assert_object(_pill("menu_file", "hover")).is_null()
	assert_str(desk.bot("theme", "check")).contains("violations=0")


func test_popup_menu_fades_in() -> void:
	desk.bot("menu", "open file")
	assert_float(desk.menu_fade("file")).is_less(1.0)
	desk.finish_menu_fade()
	assert_float(desk.menu_fade("file")).is_equal(1.0)
	desk.bot("menu", "close")
	Tokens.reduce_motion = true
	desk.bot("menu", "open edit")
	assert_float(desk.menu_fade("edit")).is_equal(1.0)
	desk.bot("menu", "close")


func test_toast_for_a_background_app_asks_for_attention() -> void:
	desk.open_app("mail")
	desk.open_app("tools")                                  # mail is in the background now
	desk.notify.notify("New mail", "", "info", {"app": "mail"})
	assert_bool(desk.dock.wants_attention("mail")).is_true()  # one hop
	desk.notify.notify("Trace", "", "danger", {"app": "missions"})
	assert_str(desk.bot("dock", "attention")).contains("missions")
	desk.notify.notify("Tools", "", "danger", {"app": "tools"})   # focused: no bounce
	assert_bool(desk.dock.wants_attention("tools")).is_false()
	desk.open_app("missions")
	assert_bool(desk.dock.wants_attention("missions")).is_false()   # focusing answers it
	# Toasts show the app's own icon.
	var id: int = desk.notify.notify("Icon", "", "info", {"app": "mail"})
	var art := desk.notify.find_child("toast_%d" % id, true, false).find_child("toast_icon_art", true, false) as TextureRect
	assert_object(art.texture).is_not_null()
	assert_object(art.texture).is_not_same(desk.notify.ShellTheme.glyph("bell"))
