# ReImagined (Godot shell): settings store, theme options, scaling and window layout
# persistence (docs/reimagined/GODOT_SHELL.md, "Settings"). Runs without the game core.
extends GdUnitTestSuite

const SettingsStore := preload("res://shell/settings/settings_store.gd")
const SettingsPanel := preload("res://shell/settings/settings_panel.gd")
const ShellTheme := preload("res://shell/theme/shell_theme.gd")
const Tokens := preload("res://shell/theme/tokens.gd")
const Desktop := preload("res://shell/desktop.gd")
const DisplayScale := preload("res://shell/settings/display_scale.gd")

const PATH := "user://test_shell_settings/settings.json"
const DESK_PATH := "user://test_shell_settings/desktop.json"

var _desks: Array[Control] = []


func _rm(p: String) -> void:
	for f in [p, p + ".tmp"]:
		if FileAccess.file_exists(f):
			DirAccess.remove_absolute(ProjectSettings.globalize_path(f))


func before_test() -> void:
	_rm(PATH)
	_rm(DESK_PATH)


func after_test() -> void:
	for d in _desks:
		if is_instance_valid(d):
			d.free()
	_desks.clear()
	get_tree().root.content_scale_factor = 1.0
	get_tree().root.snap_2d_vertices_to_pixel = false
	Tokens.reduce_motion = false
	Tokens.set_theme(Tokens.DEFAULT_THEME)
	_rm(PATH)
	_rm(DESK_PATH)


func _desk() -> Control:
	var d: Control = Desktop.new()
	d.settings_path = DESK_PATH
	d.size = Vector2(1440, 900)
	add_child(d)
	_desks.append(d)
	return d


# ---- store -----------------------------------------------------------------------------

func test_defaults() -> void:
	var s := SettingsStore.new()
	assert_float(s.get_value("ui_scale")).is_equal(1.0)
	assert_float(s.get_value("font_scale")).is_equal(1.0)
	assert_str(s.get_value("theme")).is_equal("light")
	assert_bool(s.get_value("reduce_motion")).is_false()
	assert_float(s.get_value("toast_seconds")).is_equal(Tokens.TOAST_SECONDS)
	assert_bool(s.get_value("remember_layout")).is_true()
	assert_bool(s.get_value("dock_magnify")).is_true()
	assert_array(Array(s.keys())).is_equal(["ui_scale", "font_scale", "theme", "reduce_motion",
		"toast_seconds", "remember_layout", "dock_magnify", "ui_scale_auto"])
	assert_bool(s.get_value("ui_scale_auto")).is_true()
	assert_dict(s.layout_for("mail")).is_empty()


func test_validation() -> void:
	var s := SettingsStore.new()
	assert_str(s.set_value("ui_scale", 1.5)).is_empty()
	assert_float(s.get_value("ui_scale")).is_equal(1.5)
	assert_str(s.set_value("ui_scale", 2.5)).contains("between")
	assert_str(s.set_value("ui_scale", 0.5)).contains("between")
	assert_str(s.set_value("ui_scale", "big")).contains("number")
	assert_float(s.get_value("ui_scale")).is_equal(1.5)
	assert_str(s.set_value("font_scale", "1.2")).is_empty()
	assert_float(s.get_value("font_scale")).is_equal(1.2)
	assert_str(s.set_value("font_scale", 1.7)).is_not_empty()
	assert_str(s.set_value("theme", "high_contrast")).is_empty()
	assert_str(s.set_value("theme", "pink")).contains("one of")
	assert_str(s.get_value("theme")).is_equal("high_contrast")
	assert_str(s.set_value("reduce_motion", "on")).is_empty()
	assert_bool(s.get_value("reduce_motion")).is_true()
	assert_str(s.set_value("reduce_motion", "maybe")).is_not_empty()
	assert_str(s.set_value("toast_seconds", 0)).is_empty()
	assert_str(s.set_value("toast_seconds", 31)).is_not_empty()
	assert_str(s.set_value("nope", 1)).contains("unknown setting")


func test_changed_signal_and_reset() -> void:
	var s := SettingsStore.new()
	var seen: Array[String] = []
	s.changed.connect(func(k: String) -> void: seen.append(k))
	s.set_value("ui_scale", 1.25)
	s.set_value("ui_scale", 1.25)      # same value: no signal
	s.set_value("ui_scale", 9.0)       # rejected: no signal
	s.set_value("theme", "high_contrast")
	assert_array(seen).is_equal(["ui_scale", "theme"])
	s.record_window("mail", Rect2(1, 2, 300, 200))
	s.reset()
	assert_array(seen).is_equal(["ui_scale", "theme", "ui_scale", "theme"])
	assert_float(s.get_value("ui_scale")).is_equal(1.0)
	assert_dict(s.layout_for("mail")).is_empty()


func test_atomic_save_and_reload() -> void:
	var s := SettingsStore.new()
	assert_int(s.load(PATH)).is_equal(OK)      # missing file: defaults
	s.set_value("ui_scale", 1.25)
	s.set_value("theme", "high_contrast")
	s.set_value("dock_magnify", false)
	s.record_window("mail", Rect2(40, 50, 600, 400), true)
	assert_int(s.save()).is_equal(OK)
	assert_bool(FileAccess.file_exists(PATH)).is_true()
	assert_bool(FileAccess.file_exists(PATH + ".tmp")).is_false()
	# Saving again replaces the existing file.
	s.set_value("toast_seconds", 12)
	assert_int(s.save()).is_equal(OK)
	var r := SettingsStore.new()
	assert_int(r.load(PATH)).is_equal(OK)
	assert_array(r.errors).is_empty()
	assert_float(r.get_value("ui_scale")).is_equal(1.25)
	assert_str(r.get_value("theme")).is_equal("high_contrast")
	assert_bool(r.get_value("dock_magnify")).is_false()
	assert_float(r.get_value("toast_seconds")).is_equal(12.0)
	var l := r.layout_for("mail")
	assert_vector(l["pos"]).is_equal(Vector2(40, 50))
	assert_vector(l["size"]).is_equal(Vector2(600, 400))
	assert_bool(l["minimized"]).is_true()


func test_bad_values_in_file_fall_back() -> void:
	DirAccess.make_dir_recursive_absolute(PATH.get_base_dir())
	var f := FileAccess.open(PATH, FileAccess.WRITE)
	f.store_string(JSON.stringify({"settings": {"ui_scale": 7, "theme": "high_contrast", "zzz": 1},
		"layout": {"mail": {"pos": [1, 2]}}}))
	f.close()
	var s := SettingsStore.new()
	assert_int(s.load(PATH)).is_equal(OK)
	assert_int(s.errors.size()).is_equal(3)
	assert_float(s.get_value("ui_scale")).is_equal(1.0)
	assert_str(s.get_value("theme")).is_equal("high_contrast")
	# An old file that saved the former default keeps it.
	f = FileAccess.open(PATH, FileAccess.WRITE)
	f.store_string(JSON.stringify({"settings": {"theme": "dark"}}))
	f.close()
	assert_int(s.load(PATH)).is_equal(OK)
	assert_str(s.get_value("theme")).is_equal("dark")
	f = FileAccess.open(PATH, FileAccess.WRITE)
	f.store_string("{not json")
	f.close()
	assert_int(s.load(PATH)).is_equal(ERR_PARSE_ERROR)
	assert_str(s.get_value("theme")).is_equal("light")


func test_layout_round_trip_from_wm() -> void:
	var d := _desk()
	d.wm.open("mail", "Mail", null, {"pos": Vector2(100, 120), "size": Vector2(500, 300)})
	d.wm.open("tools", "Tools", null, {"pos": Vector2(300, 200), "size": Vector2(400, 260)})
	d.wm.minimize("tools")
	var s := SettingsStore.new()
	s.save_layout(d.wm)
	assert_array(Array(s.layout_ids())).is_equal(["mail", "tools"])
	assert_vector(s.layout_for("mail")["pos"]).is_equal(Vector2(100, 120))
	assert_vector(s.layout_for("mail")["size"]).is_equal(Vector2(500, 300))
	assert_bool(s.layout_for("mail")["minimized"]).is_false()
	assert_bool(s.layout_for("tools")["minimized"]).is_true()


# ---- theme -----------------------------------------------------------------------------

func test_build_with_defaults_is_build() -> void:
	var a := ShellTheme.build()
	var b := ShellTheme.build_with({})
	assert_int(b.default_font_size).is_equal(a.default_font_size)
	assert_object(b.get_color("font_color", "Label")).is_equal(a.get_color("font_color", "Label"))
	assert_int(b.get_font_size("font_size", "HeaderLabel")).is_equal(Tokens.FONT_L)


func test_font_scale_scales_every_font() -> void:
	var t := ShellTheme.build_with({"font_scale": 1.5})
	assert_int(t.default_font_size).is_equal(roundi(Tokens.FONT_M * 1.5))
	assert_int(t.get_font_size("font_size", "HeaderLabel")).is_equal(roundi(Tokens.FONT_L * 1.5))
	assert_int(t.get_font_size("font_size", "DimLabel")).is_equal(roundi(Tokens.FONT_S * 1.5))


func test_high_contrast_differs() -> void:
	var dark := ShellTheme.build_with({"theme": "dark"})
	var hc := ShellTheme.build_with({"theme": "high_contrast"})
	assert_object(hc.get_color("font_color", "Label")).is_equal(Tokens.HC_TEXT)
	assert_object(hc.get_color("font_color", "DimLabel")).is_equal(Tokens.HC_TEXT_DIM)
	var panel := hc.get_stylebox("panel", "PanelContainer") as StyleBoxFlat
	assert_float(panel.bg_color.a).is_equal(1.0)
	assert_object(panel.border_color).is_equal(Tokens.HC_BORDER)
	var ring := hc.get_stylebox("focus", "Button") as StyleBoxFlat
	assert_object(ring.border_color).is_equal(Tokens.HC_FOCUS)
	assert_int(ring.border_width_top).is_equal(Tokens.HC_FOCUS_W)
	assert_object((dark.get_stylebox("focus", "Button") as StyleBoxFlat).border_color).is_equal(Tokens.FOCUS_GLOW)
	assert_int(hc.default_font_size).is_equal(dark.default_font_size)


# ---- panel -----------------------------------------------------------------------------

func test_panel_controls_and_slider_updates_store() -> void:
	var s := SettingsStore.new()
	var p: Control = auto_free(SettingsPanel.new(s))
	add_child(p)
	for k in s.keys():
		assert_object(p.find_child("set_" + k, true, false)).override_failure_message("set_" + k).is_not_null()
	var slider := p.find_child("set_ui_scale", true, false) as HSlider
	assert_float(slider.value).is_equal(1.0)
	slider.value = 1.5
	assert_float(s.get_value("ui_scale")).is_equal(1.5)
	var cb := p.find_child("set_reduce_motion", true, false) as CheckButton
	cb.button_pressed = true
	assert_bool(s.get_value("reduce_motion")).is_true()
	var ob := p.find_child("set_theme", true, false) as OptionButton
	ob.select(2)
	ob.item_selected.emit(2)
	assert_str(s.get_value("theme")).is_equal("high_contrast")
	# Store changes show in the form.
	s.set_value("font_scale", 1.3)
	assert_float((p.find_child("set_font_scale", true, false) as HSlider).value).is_equal(1.3)
	assert_str((p.find_child("val_font_scale", true, false) as Label).text).is_equal("1.3")
	assert_str((p.find_child("val_reduce_motion", true, false) as Label).text).is_empty()   # the switch shows it
	(p.find_child("btn_reset", true, false) as Button).pressed.emit()
	assert_float(slider.value).is_equal(1.0)
	assert_str(p.bot("state")).contains("theme=light\n")


# ---- desktop ---------------------------------------------------------------------------

func test_desktop_applies_settings() -> void:
	var d := _desk()
	assert_str(d.settings.path).is_equal(DESK_PATH)
	d.settings.set_value("font_scale", 1.5)
	assert_int(d.theme.default_font_size).is_equal(roundi(Tokens.FONT_M * 1.5))
	d.settings.set_value("theme", "high_contrast")
	assert_object(d.theme.get_color("font_color", "Label")).is_equal(Tokens.HC_TEXT)
	d.settings.set_value("reduce_motion", true)
	assert_bool(Tokens.reduce_motion).is_true()
	d.settings.set_value("toast_seconds", 9)
	var id: int = d.notify.notify("Hi")
	assert_float(d.notify.remaining(id)).is_equal(9.0)
	assert_float(d.notify.find_child("toast_%d" % id, true, false).modulate.a).is_equal(1.0)   # no fade-in
	assert_str(d.bot("theme", "check")).contains("violations=0")


func test_ui_scale_and_clamps() -> void:
	var d := _desk()
	d.settings.set_value("ui_scale_auto", false)
	d.settings.set_value("ui_scale", 2.0)
	assert_float(d.get_window().content_scale_factor).is_equal(2.0)
	d.open_app("mail")
	d.wm.move("mail", Vector2(5000, 5000))
	var w: Control = d.wm.window("mail")
	assert_bool(Rect2(Vector2.ZERO, d.wm.size).encloses(Rect2(w.position, w.size))).is_true()
	d.wm.resize("mail", Vector2(9000, 9000))
	assert_bool(Rect2(Vector2.ZERO, d.wm.size).encloses(Rect2(w.position, w.size))).is_true()


func test_desktop_restores_saved_window_rect() -> void:
	var d := _desk()
	d.open_app("mail")
	d.wm.move("mail", Vector2(321, 210))
	d.wm.resize("mail", Vector2(610, 330))
	d.wm.close("mail")          # close saves the layout
	assert_bool(FileAccess.file_exists(DESK_PATH)).is_true()
	d.free()
	var d2 := _desk()
	var w: Control = d2.open_app("mail")
	assert_vector(w.position).is_equal(Vector2(321, 210))
	assert_vector(w.size).is_equal(Vector2(610, 330))
	# An explicit position wins over the saved rect.
	d2.wm.close("mail")
	w = d2.open_app("mail", {"pos": Vector2(50, 120)})
	assert_vector(w.position).is_equal(Vector2(50, 120))
	# remember_layout off: default placement.
	d2.wm.close("mail")
	d2.settings.set_value("remember_layout", false)
	w = d2.open_app("mail")
	assert_vector(w.size).is_equal(Vector2(d2.apps.get_app("mail")["size"]))


func test_settings_app_from_menu_bar() -> void:
	var d := _desk()
	var btn := d.menu_row.get_node("btn_settings") as Button
	btn.pressed.emit()
	var w: Control = d.wm.window("settings")
	assert_object(w).is_not_null()
	assert_object(w.find_child("set_ui_scale", true, false)).is_not_null()
	assert_object(d.dock.get_button("settings")).is_null()
	assert_str(d.bot("app", "settings state")).contains("ui_scale=1.0\n")


# ---- bot -------------------------------------------------------------------------------

func test_bot_formats_and_errors() -> void:
	var d := _desk()
	assert_str(d.bot("settings", "list")).is_equal(
		"ui_scale=1.0\nfont_scale=1.0\ntheme=light\nreduce_motion=0\ntoast_seconds=5.0\nremember_layout=1\ndock_magnify=1\nui_scale_auto=1\n")
	assert_str(d.bot("settings", "get theme")).is_equal("theme=light\n")
	assert_str(d.bot("settings", "set font_scale 1.25")).is_equal("font_scale=1.25\n")
	assert_str(d.bot("settings", "set dock_magnify off")).is_equal("dock_magnify=0\n")
	assert_bool(d.dock.magnify).is_false()
	assert_str(d.bot("settings", "set theme high_contrast")).is_equal("theme=high_contrast\n")
	assert_str(d.bot("settings", "path")).is_equal("path=%s\nexists=0\n" % DESK_PATH)
	assert_str(d.bot("settings", "save")).is_equal("saved=%s\n" % DESK_PATH)
	assert_str(d.bot("settings", "path")).contains("exists=1")
	assert_str(d.bot("settings", "reset")).contains("theme=light\n")
	assert_str(d.bot("settings", "get nope")).is_equal("error: unknown setting 'nope'\n")
	assert_str(d.bot("settings", "set nope 1")).is_equal("error: unknown setting 'nope'\n")
	assert_str(d.bot("settings", "set ui_scale 3")).starts_with("error: ui_scale must be between")
	assert_str(d.bot("settings", "set reduce_motion maybe")).starts_with("error: ")
	assert_str(d.bot("settings", "set ui_scale")).starts_with("error: usage")
	assert_str(d.bot("settings", "get")).starts_with("error: usage")
	assert_str(d.bot("settings", "frob")).is_equal("error: unknown settings command 'frob'\n")


# ---- panel layout (grouped sections) ------------------------------------------------------

func test_panel_groups_rows_and_padding() -> void:
	var s := SettingsStore.new()
	var p: Control = auto_free(SettingsPanel.new(s))
	p.size = Vector2(500, 600)
	add_child(p)
	await get_tree().process_frame
	for g in ["appearance", "motion", "notifications", "windows"]:
		var box := p.find_child("group_" + g, true, false) as PanelContainer
		assert_object(box).override_failure_message(g).is_not_null()
		assert_str(str(box.theme_type_variation)).is_equal("GroupBox")
	# Every key has a row in some group, flags are switches.
	for k in s.keys():
		assert_object(p.find_child("row_" + k, true, false)).override_failure_message(k).is_not_null()
	assert_object(p.find_child("set_dock_magnify", true, false)).is_instanceof(CheckButton)
	assert_object(p.find_child("set_ui_scale_auto", true, false)).is_instanceof(CheckButton)
	# Content does not hug the edge: the title sits inside the margin.
	var title := p.find_child("title", true, false) as Control
	assert_float(title.global_position.x - p.global_position.x).is_greater_equal(float(Tokens.SPACE_S))
	# Value labels line up: same x and width in every slider row.
	var a := p.find_child("val_ui_scale", true, false) as Label
	var b := p.find_child("val_toast_seconds", true, false) as Label
	assert_float(a.global_position.x).is_equal_approx(b.global_position.x, 0.5)
	assert_float(a.size.x).is_equal_approx(b.size.x, 0.5)
	assert_int(a.horizontal_alignment).is_equal(HORIZONTAL_ALIGNMENT_RIGHT)
	# Switch toggles the store.
	var sw := p.find_child("set_ui_scale_auto", true, false) as CheckButton
	sw.button_pressed = false
	assert_bool(s.get_value("ui_scale_auto")).is_false()
	assert_str(p.bot("state")).contains("ui_scale_auto=0\n")


# ---- display scale (hiDPI) ----------------------------------------------------------------

func test_detect_screen_scale() -> void:
	assert_float(DisplayScale.detect(2.0, 220, Vector2(2880, 1800), "macOS")).is_equal(2.0)
	assert_float(DisplayScale.detect(1.0, 144, Vector2(2560, 1440), "Windows")).is_equal(1.5)
	assert_float(DisplayScale.detect(1.0, 192, Vector2(3840, 2160), "Windows")).is_equal(2.0)
	assert_float(DisplayScale.detect(1.0, 120, Vector2(1920, 1080), "Windows")).is_equal(1.25)
	assert_float(DisplayScale.detect(1.0, 96, Vector2(1920, 1080), "Windows")).is_equal(1.0)
	assert_float(DisplayScale.detect(1.0, 96, Vector2(1920, 1080), "Linux")).is_equal(1.0)
	assert_float(DisplayScale.detect(1.0, 200, Vector2(3840, 2160), "Linux")).is_equal(2.0)
	assert_float(DisplayScale.detect(1.0, 200, Vector2(1366, 768), "Linux")).is_equal(1.0)   # bogus X11 DPI


func test_auto_content_factor() -> void:
	var base := Vector2(1440, 900)
	# Off: ui_scale as before.
	assert_float(DisplayScale.content_factor(Vector2(2880, 1800), base, 2.0, false, 1.25)).is_equal(1.25)
	# Retina window at 2x points: stretch already gives 2, so no extra factor.
	assert_float(DisplayScale.content_factor(Vector2(2880, 1800), base, 2.0, true, 1.0)).is_equal_approx(1.0, 0.001)
	# 4K maximised at 200%: effective 2.0 (1920x1080 logical), not the 2.4 stretch.
	var f := DisplayScale.content_factor(Vector2(3840, 2160), base, 2.0, true, 1.0)
	assert_float(f * DisplayScale.stretch(Vector2(3840, 2160), base)).is_equal_approx(2.0, 0.001)
	# 1440x900 device pixels on a 2x screen: capped so 1024x640 logical still fit.
	var g := DisplayScale.content_factor(Vector2(1440, 900), base, 2.0, true, 1.0)
	assert_float(g).is_equal_approx(1440.0 / 1024.0, 0.001)
	# ui_scale multiplies on top.
	assert_float(DisplayScale.content_factor(Vector2(2880, 1800), base, 2.0, true, 1.5)).is_equal_approx(1.5, 0.001)


func test_desktop_scale_bot_reading() -> void:
	var d := _desk()
	var r: String = d.bot("settings", "scale")
	assert_str(r).contains("auto=1\n")
	assert_str(r).contains("effective=")
	assert_str(r).contains("content_scale_factor=")
	d.settings.set_value("ui_scale_auto", false)
	d.settings.set_value("ui_scale", 1.5)
	r = d.bot("settings", "scale")
	assert_str(r).contains("auto=0\n")
	assert_str(r).contains("content_scale_factor=1.5\n")
	assert_float(d.get_window().content_scale_factor).is_equal(1.5)
	# The theme's fonts follow the effective scale: greyscale and unhinted from FONT_GRAY_AT.
	ShellTheme.set_display_scale(2.0)
	assert_int((ShellTheme.font() as SystemFont).antialiasing).is_equal(TextServer.FONT_ANTIALIASING_GRAY)
	assert_int((ShellTheme.font() as SystemFont).hinting).is_equal(TextServer.HINTING_NONE)
	ShellTheme.set_display_scale(1.0)
	assert_int((ShellTheme.font() as SystemFont).antialiasing).is_equal(TextServer.FONT_ANTIALIASING_LCD)
	assert_int((ShellTheme.font() as SystemFont).hinting).is_equal(TextServer.HINTING_LIGHT)


func test_pixel_snap_between_whole_scales() -> void:
	# 125% / 150% / 175% put glyphs between device pixels (soft, faintly clipped text): snap there.
	for e: float in [1.25, 1.5, 1.75, 2.5]:
		assert_bool(DisplayScale.pixel_snap(e)).override_failure_message("snap at %s" % e).is_true()
	for e: float in [1.0, 2.0, 3.0, 1.005]:
		assert_bool(DisplayScale.pixel_snap(e)).override_failure_message("no snap at %s" % e).is_false()


func test_desktop_snaps_to_pixels_at_fractional_scale() -> void:
	var d := _desk()
	d.settings.set_value("ui_scale_auto", false)
	# ui_scale multiplies the window's stretch: aim at an effective 1.25 from a base-sized window.
	var old_size := get_tree().root.size
	get_tree().root.size = Vector2i(1440, 900)
	var st: float = DisplayScale.info(d.get_window(), d.settings)["stretch"]
	d.settings.set_value("ui_scale", 1.25 / st)
	assert_float(float(DisplayScale.info(d.get_window(), d.settings)["effective"])).is_equal_approx(1.25, 0.001)
	assert_bool(d.get_window().snap_2d_vertices_to_pixel).is_true()
	assert_str(d.bot("settings", "scale")).contains("pixel_snap=1")
	# A popup made afterwards (menus, option lists) snaps too.
	var p := PopupMenu.new()
	d.add_child(p)
	assert_bool(p.snap_2d_vertices_to_pixel).is_true()
	# Back at a whole scale nothing snaps, the existing popup included.
	d.settings.set_value("ui_scale", 2.0 / st)
	assert_bool(d.get_window().snap_2d_vertices_to_pixel).is_false()
	assert_bool(p.snap_2d_vertices_to_pixel).is_false()
	assert_str(d.bot("settings", "scale")).contains("pixel_snap=0")
	get_tree().root.size = old_size
