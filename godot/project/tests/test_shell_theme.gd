# ReImagined (Godot shell): theme and design system (docs/reimagined/GODOT_SHELL.md, "Theme").
extends GdUnitTestSuite

const Tokens := preload("res://shell/theme/tokens.gd")
const ShellTheme := preload("res://shell/theme/shell_theme.gd")

const STYLEBOXES := {
	"Button": ["normal", "hover", "pressed", "disabled", "focus"],
	"Label": ["normal"],
	"PanelContainer": ["panel"],
	"Panel": ["panel"],
	"LineEdit": ["normal", "focus", "read_only"],
	"TextEdit": ["normal", "focus", "read_only"],
	"ItemList": ["panel", "focus", "selected", "selected_focus", "hovered", "hovered_selected", "hovered_selected_focus", "cursor"],
	"Tree": ["panel", "focus", "selected", "selected_focus", "hovered_selected", "hovered_selected_focus", "cursor"],
	"ScrollContainer": ["panel"],
	"VScrollBar": ["scroll", "grabber", "grabber_highlight", "grabber_pressed"],
	"HScrollBar": ["scroll", "grabber", "grabber_highlight", "grabber_pressed"],
	"ProgressBar": ["background", "fill"],
	"CheckBox": ["normal", "hover", "pressed", "disabled", "focus"],
	"OptionButton": ["normal", "hover", "pressed", "disabled", "focus"],
	"PopupMenu": ["panel", "hover", "separator"],
	"TooltipPanel": ["panel"],
	"TabContainer": ["panel", "tab_selected", "tab_unselected", "tab_hovered", "tab_disabled"],
	"TitleBar": ["panel"],
	"Toast": ["panel"],
	"MenuBarPanel": ["panel"],
	"MenuBar": ["normal", "hover", "pressed"],
	"DockButton": ["normal", "hover", "pressed", "focus"],
	"Toolbar": ["panel"],
	"ToolbarButton": ["normal", "hover", "pressed", "focus"],
	"HSlider": ["slider", "grabber_area", "grabber_area_highlight"],
	"CheckButton": ["normal", "hover", "pressed", "focus"],
	"Segmented": ["panel"],
	"SegmentButton": ["normal", "hover", "pressed", "focus"],
	"GroupBox": ["panel"],
	"TabBar": ["tab_selected", "tab_unselected", "tab_hovered"],
	"AccentButton": ["normal", "hover", "pressed"],
}


func after_test() -> void:
	Tokens.set_theme(Tokens.DEFAULT_THEME)


func test_theme_builds() -> void:
	var t: Theme = ShellTheme.build()
	assert_object(t).is_not_null()
	assert_int(t.default_font_size).is_equal(Tokens.FONT_M)


func test_every_type_has_its_styleboxes() -> void:
	var t: Theme = ShellTheme.build()
	for type: String in STYLEBOXES:
		for sb: String in STYLEBOXES[type]:
			assert_bool(t.has_stylebox(sb, type)).override_failure_message("%s/%s missing" % [type, sb]).is_true()


func test_tooltip_label_and_label_colours() -> void:
	var t: Theme = ShellTheme.build()
	assert_object(t.get_color("font_color", "Label")).is_equal(Tokens.LIGHT_TEXT)
	assert_object(t.get_color("font_color", "TooltipLabel")).is_equal(Tokens.LIGHT_TEXT)
	assert_object(t.get_color("font_color", "DimLabel")).is_equal(Tokens.LIGHT_TEXT_DIM)
	var d: Theme = ShellTheme.build_with({"theme": "dark"})
	assert_object(d.get_color("font_color", "Label")).is_equal(Tokens.TEXT)
	assert_object(d.get_color("font_color", "DimLabel")).is_equal(Tokens.TEXT_DIM)
	assert_int(t.get_font_size("font_size", "HeaderLabel")).is_equal(Tokens.FONT_L)


func test_type_variations_have_the_right_base() -> void:
	var t: Theme = ShellTheme.build()
	var want := {
		"TitleBar": "PanelContainer", "DockButton": "Button", "Toast": "PanelContainer",
		"MenuBarPanel": "PanelContainer", "HeaderLabel": "Label", "DimLabel": "Label",
		"Toolbar": "PanelContainer", "ToolbarButton": "Button",
	}
	for v: String in want:
		var base: String = want[v]
		assert_bool(t.is_type_variation(v, base)).override_failure_message(v).is_true()
		assert_bool(String(t.get_type_variation_base(v)) == base).override_failure_message(v).is_true()


func test_panel_variations_reach_panel_containers() -> void:
	var root: Control = auto_free(Control.new())
	root.theme = ShellTheme.build()
	var bar := PanelContainer.new()
	bar.theme_type_variation = &"MenuBarPanel"
	root.add_child(bar)
	var toast := PanelContainer.new()
	toast.theme_type_variation = &"Toast"
	root.add_child(toast)
	add_child(root)
	assert_object(bar.get_theme_stylebox("panel")).is_same(root.theme.get_stylebox("panel", "MenuBarPanel"))
	assert_object(toast.get_theme_stylebox("panel")).is_same(root.theme.get_stylebox("panel", "Toast"))
	remove_child(root)


func test_button_under_theme_gets_token_colours() -> void:
	var root: Control = auto_free(Control.new())
	root.theme = ShellTheme.build()
	var b := Button.new()
	root.add_child(b)
	add_child(root)
	assert_object(b.get_theme_color("font_color")).is_equal(Tokens.c("text"))
	# A gradient push button (oversampled 9-patch) whose top colour is a token.
	var sb := b.get_theme_stylebox("normal") as StyleBoxTexture
	assert_object(sb).is_not_null()
	assert_object(ShellTheme.fill_of(sb)).is_equal(Tokens.widget("button_top"))
	assert_bool(ShellTheme.is_token_color(ShellTheme.fill_of(sb))).is_true()
	assert_float(sb.texture_margin_left).is_greater_equal(float(Tokens.RADIUS_CONTROL))
	# High contrast keeps flat, opaque buttons.
	var hcsb := ShellTheme.build_with({"theme": "high_contrast"}).get_stylebox("normal", "Button") as StyleBoxFlat
	assert_object(hcsb).is_not_null()
	assert_object(hcsb.bg_color).is_equal(Tokens.palette("high_contrast")["surface_raised"])
	var dock := Button.new()
	dock.theme_type_variation = &"DockButton"
	root.add_child(dock)
	assert_int(dock.get_theme_font_size("font_size")).is_equal(Tokens.FONT_S)
	remove_child(root)


func test_bot_tokens_lists_focus() -> void:
	var out: String = ShellTheme.bot("")
	assert_str(out).contains("FOCUS=#" + Tokens.FOCUS.to_html(true))
	assert_str(out).contains("ACCENTS.mail=#" + Tokens.ACCENTS["mail"].to_html(true))
	assert_str(out).contains("FONT_M=%d" % Tokens.FONT_M)
	assert_str(out).contains("LIGHT.focus=#" + Tokens.LIGHT_FOCUS.to_html(true))
	assert_str(ShellTheme.bot("tokens")).is_equal(out)


func test_bot_check_passes_clean_tree() -> void:
	var root: Control = auto_free(Control.new())
	var l := Label.new()
	l.name = "ok_label"
	l.add_theme_color_override("font_color", Tokens.TEXT_DIM)
	root.add_child(l)
	var b := Button.new()
	b.add_theme_color_override("font_color", Tokens.accent("mail"))
	root.add_child(b)
	assert_str(ShellTheme.bot("check", root)).is_equal("violations=0")


func test_bot_check_finds_planted_colour() -> void:
	var root: Control = auto_free(Control.new())
	var box := VBoxContainer.new()
	box.name = "box"
	root.add_child(box)
	var bad := Label.new()
	bad.name = "bad_label"
	bad.add_theme_color_override("font_color", Color(0.123, 0.456, 0.789))
	box.add_child(bad)
	var out: String = ShellTheme.bot("check", root)
	assert_str(out).contains("box/bad_label|font_color|#")
	assert_str(out).ends_with("violations=1")


func test_bot_check_without_root_errors() -> void:
	assert_str(ShellTheme.bot("check")).starts_with("error: ")


func test_unknown_command_errors() -> void:
	assert_str(ShellTheme.bot("frobnicate now")).is_equal("error: unknown theme command 'frobnicate'")


func test_palettes_differ_and_build() -> void:
	for n: String in Tokens.THEMES:
		var t: Theme = ShellTheme.build_with({"theme": n})
		assert_object(t.get_color("font_color", "Label")).is_equal(Tokens.palette(n)["text"])
	var l: Theme = ShellTheme.build_with({"theme": "light"})
	var d: Theme = ShellTheme.build_with({"theme": "dark"})
	var lp := l.get_stylebox("panel", "TitleBar") as StyleBoxFlat
	var dp := d.get_stylebox("panel", "TitleBar") as StyleBoxFlat
	assert_bool(lp.bg_color.is_equal_approx(dp.bg_color)).is_false()


func test_build_does_not_change_active_theme() -> void:
	Tokens.set_theme("light")
	ShellTheme.build_with({"theme": "dark"})
	assert_str(Tokens.theme_name).is_equal("light")


func test_widgets_are_hidpi_textures_with_mipmaps() -> void:
	for n: String in Tokens.THEMES:
		var t: Theme = ShellTheme.build_with({"theme": n})
		for pair in [["checked", "CheckBox"], ["unchecked", "CheckButton"], ["grabber", "HSlider"], ["arrow", "OptionButton"]]:
			var tex := t.get_icon(pair[0], pair[1]) as ImageTexture
			assert_object(tex).override_failure_message("%s %s %s" % [n, pair[0], pair[1]]).is_not_null()
			var img := tex.get_image()
			assert_bool(img.has_mipmaps()).override_failure_message("%s %s mipmaps" % [n, pair[0]]).is_true()
			assert_int(img.get_width()).is_equal(roundi(tex.get_width() * Tokens.ICON_OVERSAMPLE))
	var sw := ShellTheme.build().get_icon("checked", "CheckButton")
	assert_vector(Vector2(sw.get_size())).is_equal(Tokens.SWITCH_SIZE)
	# The project draws canvas textures with mipmaps, so the oversampled art is smooth at 1x.
	assert_int(int(ProjectSettings.get_setting("rendering/textures/canvas_textures/default_texture_filter"))).is_equal(
		Viewport.DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS)


func test_segmented_control_and_tabs() -> void:
	var t := ShellTheme.build_with({"theme": "light"})
	assert_object(t.get_stylebox("panel", "Segmented")).is_instanceof(StyleBoxFlat)
	assert_object(ShellTheme.fill_of(t.get_stylebox("panel", "Segmented"))).is_equal(Tokens.widget("segment_track", "light"))
	assert_object(ShellTheme.fill_of(t.get_stylebox("pressed", "SegmentButton"))).is_equal(Tokens.widget("segment_selected", "light"))
	assert_float(ShellTheme.fill_of(t.get_stylebox("normal", "SegmentButton")).a).is_equal(0.0)
	# TabContainer: a track behind the tabs, the selected one a raised pill.
	assert_object(ShellTheme.fill_of(t.get_stylebox("tabbar_background", "TabContainer"))).is_equal(Tokens.widget("segment_track", "light"))
	assert_int((t.get_stylebox("tab_selected", "TabContainer") as StyleBoxFlat).shadow_size).is_greater(0)
	# A tinted segment: the accent fill while selected, white text, and still no theme violation.
	var root: Control = auto_free(Control.new())
	root.theme = t
	var b := Button.new()
	b.theme_type_variation = &"SegmentButton"
	b.toggle_mode = true
	b.button_pressed = true
	root.add_child(b)
	add_child(root)
	ShellTheme.tint_segment(b, Tokens.accent("network"))
	assert_object(ShellTheme.fill_of(b.get_theme_stylebox("pressed"))).is_equal(Tokens.accent("network"))
	assert_str(ShellTheme.bot("check", root)).is_equal("violations=0")
	remove_child(root)


func test_scrollbar_thumb_thickens_on_hover() -> void:
	var t := ShellTheme.build()
	var idle := t.get_stylebox("grabber", "VScrollBar") as StyleBoxFlat
	var hot := t.get_stylebox("grabber_highlight", "VScrollBar") as StyleBoxFlat
	var bar_w := Tokens.SCROLL_THUMB_HOVER + 2
	assert_float(bar_w + idle.expand_margin_left + idle.expand_margin_right).is_equal(float(Tokens.SCROLL_THUMB_IDLE))
	assert_bool(-hot.expand_margin_left < -idle.expand_margin_left).is_true()
	assert_object(hot.bg_color).is_equal(Tokens.widget("scroll_thumb_hover"))


# Playtest s2 #6 / s3 F1: a just-clicked row (pointer still on it) drew white text on the
# engine's faint default "hovered_selected" fill, so it looked blank. Every selected state of a
# list must use an opaque accent fill that the selected text colour reads on.
func test_selected_list_rows_are_readable_in_every_state() -> void:
	for n: String in Tokens.THEMES:
		var t: Theme = ShellTheme.build_with({"theme": n})
		for type: String in ["ItemList", "Tree"]:
			for state: String in ["selected", "selected_focus", "hovered_selected", "hovered_selected_focus"]:
				var fill := ShellTheme.fill_of(t.get_stylebox(state, type))
				var fonts := ["font_selected_color", "font_hovered_selected_color"]
				for f: String in fonts:
					var fg := t.get_color(f, type)
					var msg := "%s %s %s on %s" % [n, type, f, state]
					assert_float(fill.a).override_failure_message(msg + " fill not opaque").is_greater(0.9)
					var lum := func(c: Color) -> float: return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b
					assert_float(absf(lum.call(fill) - lum.call(fg))).override_failure_message(msg + " low contrast").is_greater(0.2)
