# ReImagined (Godot shell): design tokens (docs/reimagined/GODOT_SHELL.md).
extends GdUnitTestSuite

const Tokens := preload("res://shell/theme/tokens.gd")


func test_every_dock_app_has_an_accent() -> void:
	for id in ["monitor", "network", "connection", "tools", "mail", "missions", "browser", "gateway", "market", "finance", "status", "analyser", "irc"]:
		assert_bool(Tokens.ACCENTS.has(id)).is_true()


func test_unknown_app_uses_default_accent() -> void:
	assert_object(Tokens.accent("no_such_app")).is_equal(Tokens.ACCENT_DEFAULT)


func after_test() -> void:
	Tokens.set_theme(Tokens.DEFAULT_THEME)


func test_every_palette_has_every_key() -> void:
	for n: String in Tokens.THEMES:
		var p: Dictionary = Tokens.palette(n)
		for k: String in Tokens.PALETTE_KEYS:
			assert_bool(p.has(k) and p[k] is Color).override_failure_message("%s.%s" % [n, k]).is_true()


func test_default_is_light_and_set_theme_switches() -> void:
	assert_str(Tokens.DEFAULT_THEME).is_equal("light")
	assert_str(Tokens.set_theme("dark")).is_equal("dark")
	assert_bool(Tokens.is_dark()).is_true()
	assert_object(Tokens.text()).is_equal(Tokens.TEXT)
	assert_object(Tokens.c("surface")).is_equal(Tokens.SURFACE)
	assert_str(Tokens.set_theme("nope")).is_equal("light")
	assert_object(Tokens.text()).is_equal(Tokens.LIGHT_TEXT)
	assert_object(Tokens.palette("high_contrast")["focus"]).is_equal(Tokens.HC_FOCUS)


func test_adapt_maps_dark_constants_to_active_palette() -> void:
	Tokens.set_theme("light")
	assert_object(Tokens.adapt(Tokens.TEXT)).is_equal(Tokens.LIGHT_TEXT)
	assert_object(Tokens.adapt(Tokens.accent("mail"))).is_equal(Tokens.accent("mail"))


func test_widget_palettes_share_keys() -> void:
	var keys := Tokens.WIDGET_LIGHT.keys()
	keys.sort()
	for d: Dictionary in [Tokens.WIDGET_DARK, Tokens.WIDGET_HC]:
		var k := d.keys()
		k.sort()
		assert_array(k).is_equal(keys)
	Tokens.set_theme("dark")
	assert_object(Tokens.widget("knob")).is_equal(Tokens.WIDGET_DARK["knob"])
	assert_object(Tokens.widget("knob", "light")).is_equal(Tokens.WIDGET_LIGHT["knob"])
	Tokens.set_theme("light")
	assert_object(Tokens.widget("nope")).is_equal(Tokens.ACCENT_DEFAULT)
