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
	"ItemList": ["panel", "focus", "selected", "selected_focus", "hovered", "cursor"],
	"Tree": ["panel", "focus", "selected", "selected_focus", "cursor"],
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
}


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
	assert_object(t.get_color("font_color", "Label")).is_equal(Tokens.TEXT)
	assert_object(t.get_color("font_color", "TooltipLabel")).is_equal(Tokens.TEXT)
	assert_object(t.get_color("font_color", "DimLabel")).is_equal(Tokens.TEXT_DIM)
	assert_int(t.get_font_size("font_size", "HeaderLabel")).is_equal(Tokens.FONT_L)


func test_type_variations_have_the_right_base() -> void:
	var t: Theme = ShellTheme.build()
	var want := {
		"TitleBar": "PanelContainer", "DockButton": "Button", "Toast": "PanelContainer",
		"MenuBarPanel": "PanelContainer", "HeaderLabel": "Label", "DimLabel": "Label",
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
	assert_object(b.get_theme_color("font_color")).is_equal(Tokens.TEXT)
	assert_object(b.get_theme_color("font_pressed_color")).is_equal(Tokens.FOCUS)
	var sb := b.get_theme_stylebox("normal") as StyleBoxFlat
	assert_object(sb).is_not_null()
	assert_object(sb.bg_color).is_equal(Tokens.SURFACE_RAISED)
	assert_object(sb.border_color).is_equal(Tokens.BORDER)
	var dock := Button.new()
	dock.theme_type_variation = &"DockButton"
	root.add_child(dock)
	assert_int(dock.get_theme_font_size("font_size")).is_equal(Tokens.FONT_S)
	remove_child(root)


func test_bot_tokens_lists_focus() -> void:
	var out: String = ShellTheme.bot("")
	assert_str(out).contains("FOCUS=#" + Tokens.FOCUS.to_html(true))
	assert_str(out).contains("ACCENTS.mail=#" + Tokens.ACCENTS["mail"].to_html(true))
	assert_str(out).contains("FONT_M=16")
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
