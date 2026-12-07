# ReImagined (Godot shell): design tokens (docs/reimagined/GODOT_SHELL.md).
extends GdUnitTestSuite

const Tokens := preload("res://shell/theme/tokens.gd")


func test_every_dock_app_has_an_accent() -> void:
	for id in ["monitor", "network", "connection", "tools", "mail", "missions", "browser", "gateway", "market"]:
		assert_bool(Tokens.ACCENTS.has(id)).is_true()


func test_unknown_app_uses_default_accent() -> void:
	assert_object(Tokens.accent("no_such_app")).is_equal(Tokens.ACCENT_DEFAULT)
