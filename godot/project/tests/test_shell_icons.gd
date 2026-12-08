# ReImagined (Godot shell): app icons through the asset registry and the dock
# (docs/reimagined/GODOT_SHELL.md, "Apps and assets" and "Dock").
extends GdUnitTestSuite

const AssetRegistry := preload("res://assets/asset_registry.gd")
const AppRegistry := preload("res://shell/apps/app_registry.gd")
const Dock := preload("res://shell/dock/dock.gd")
const Tokens := preload("res://shell/theme/tokens.gd")
const TEMP_DIR := "user://test_shell_icons"
const ICON_SIZE := 256


func _assets() -> AssetRegistry:
	var reg := AssetRegistry.new()
	reg.load()
	return reg


func _apps() -> Array[Dictionary]:
	var reg := AppRegistry.new()
	reg.load()
	return reg.apps().filter(func(a: Dictionary) -> bool: return bool(a["dock"]))  # settings is not docked


func _dock(icon_for: Callable = Callable()) -> Control:
	var d: Control = auto_free(Dock.new())
	d.setup(_apps(), icon_for)
	return d


func _write(path: String, text: String) -> void:
	DirAccess.make_dir_recursive_absolute(TEMP_DIR)
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


func after_test() -> void:
	var dir := DirAccess.open(TEMP_DIR)
	if dir == null:
		return
	for f in dir.get_files():
		dir.remove(f)
	DirAccess.remove_absolute(ProjectSettings.globalize_path(TEMP_DIR))


func test_every_app_has_an_icon_that_loads_at_256() -> void:
	var assets := _assets()
	for app in _apps():
		var icon_id := String(app["icon"])
		assert_str(icon_id).override_failure_message("%s has no icon" % app["id"]).is_not_empty()
		assert_str(assets.resolve("icons", icon_id)).is_not_empty()
		var tex: Texture2D = assets.load_icon(icon_id)
		assert_object(tex).override_failure_message("icon %s does not load" % icon_id).is_not_null()
		assert_int(tex.get_width()).is_equal(ICON_SIZE)
		assert_int(tex.get_height()).is_equal(ICON_SIZE)
	assert_str(_apps()[11]["icon"]).is_equal("terminal")  # classic


func test_every_app_including_undocked_has_its_icon() -> void:
	var assets := _assets()
	var reg := AppRegistry.new()
	reg.load()
	for app in reg.apps():
		var tex: Texture2D = assets.load_icon(String(app["icon"]))
		assert_object(tex).override_failure_message("%s has no icon" % app["id"]).is_not_null()
		assert_int(tex.get_width()).is_equal(ICON_SIZE)
	assert_str(reg.get_app("settings")["icon"]).is_equal("settings")


func test_icons_are_squircle_tiles_with_transparent_margins() -> void:
	# The mac-style tile leaves a transparent corner (rounded) and a soft shadow under the tile.
	var assets := _assets()
	for id in assets.ids("icons"):
		var img: Image = AssetRegistry.load_image(assets.resolve("icons", id))
		assert_int(img.get_width()).is_equal(ICON_SIZE)
		assert_float(img.get_pixel(2, 2).a).override_failure_message("%s corner" % id).is_less(0.05)
		assert_float(img.get_pixel(ICON_SIZE / 2, ICON_SIZE / 2).a).is_equal(1.0)


func test_manifest_icons_all_load() -> void:
	var assets := _assets()
	var ids: PackedStringArray = assets.ids("icons")
	assert_bool(ids.has("logo")).is_true()
	assert_bool(ids.has("terminal")).is_true()
	for id in ids:
		assert_str(AssetRegistry.check_icon(assets.resolve("icons", id))).is_equal("")
		var image: Image = AssetRegistry.load_image(assets.resolve("icons", id))
		assert_object(image).is_not_null()
		assert_bool(image.detect_alpha() != Image.ALPHA_NONE).is_true()
	assert_object(assets.load_icon("nope")).is_null()
	assert_object(assets.load_icon("")).is_null()


func test_validate_reports_bad_icons() -> void:
	_write(TEMP_DIR + "/garbage.png", "this is not a png at all")
	_write(TEMP_DIR + "/icon.txt", "text")
	_write(TEMP_DIR + "/manifest.json", JSON.stringify({
		"models": {}, "scenes": {},
		"icons": {"mail": "res://assets/icons/mail.png", "ghost": "res://assets/icons/ghost.png",
			"garbage": TEMP_DIR + "/garbage.png", "text": TEMP_DIR + "/icon.txt"}}))
	var reg := AssetRegistry.new()
	assert_int(reg.load(TEMP_DIR + "/manifest.json")).is_equal(OK)
	var problems: PackedStringArray = reg.validate()
	var text := "\n".join(problems)
	assert_int(problems.size()).is_equal(3)
	assert_str(text).contains("icons/ghost: missing file res://assets/icons/ghost.png")
	assert_str(text).contains("icons/garbage: image load failed")
	assert_str(text).contains("icons/text: not a .png/.webp/.jpg file")
	assert_object(reg.load_icon("garbage")).is_null()
	assert_object(reg.load_icon("mail")).is_not_null()


func test_dock_with_resolver_shows_icons() -> void:
	var assets := _assets()
	var d := _dock(assets.load_icon)
	var apps := _apps()
	assert_int(d.state()["icons"]).is_equal(apps.size())
	assert_str(d.bot("state")).is_equal("count=%d\nrunning=\nfocused=\nicons=%d\nmagnify=1\nhover=-\nbouncing=\n"
		% [apps.size(), apps.size()])
	for app in apps:
		var b: Button = d.get_button(app["id"])
		assert_bool(d.has_icon(app["id"])).is_true()
		assert_object(b.icon).is_not_null()
		assert_str(b.text).is_empty()
		assert_str(b.tooltip_text).is_equal(app["title"])
		assert_object(b.custom_minimum_size).is_equal(Tokens.DOCK_TILE_BUTTON)
		var art: TextureRect = b.get_node("art_" + app["id"])
		assert_object(art.texture).is_not_null()
		assert_bool(art.texture.get_image().has_mipmaps()).is_true()
		assert_int(art.texture_filter).is_equal(CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS)
	# The list format does not change with icons.
	var lines: PackedStringArray = d.bot("list").split("\n", false)
	assert_str(lines[0]).is_equal("monitor|0|0|0|Monitor")
	assert_str(lines[12]).is_equal("hardware|0|0|0|Hardware (3D)")


func test_dock_without_resolver_has_text_buttons() -> void:
	var d := _dock()
	assert_int(d.state()["icons"]).is_equal(0)
	assert_str(d.bot("state")).contains("icons=0\n")
	var b: Button = d.get_button("mail")
	assert_object(b.icon).is_null()
	assert_str(b.text).is_equal("Mail")
	assert_bool(d.has_icon("mail")).is_false()


func test_dock_resolver_null_falls_back_to_text() -> void:
	var assets := _assets()
	var only_mail := func(icon_id: String) -> Texture2D:
		return assets.load_icon(icon_id) if icon_id == "mail" else null
	var d := _dock(only_mail)
	assert_int(d.state()["icons"]).is_equal(1)
	assert_bool(d.has_icon("mail")).is_true()
	assert_str(d.get_button("tools").text).is_equal("Tools")
	# Rebuilding without a resolver drops the icons.
	d.setup(_apps())
	assert_int(d.state()["icons"]).is_equal(0)


## hiDPI: the 256 px icons are imported lossless with mipmaps, so linear-mipmap filtering (the
## project's default canvas filter) keeps them sharp when drawn at 44-84 px and at 2x.
func test_icons_import_with_mipmaps() -> void:
	var dir := DirAccess.open("res://assets/icons")
	assert_object(dir).is_not_null()
	var n := 0
	for f in dir.get_files():
		if not f.ends_with(".png"):
			continue
		var cfg := ConfigFile.new()
		assert_int(cfg.load("res://assets/icons/%s.import" % f)).is_equal(OK)
		assert_bool(bool(cfg.get_value("params", "mipmaps/generate", false))).override_failure_message(f).is_true()
		assert_int(int(cfg.get_value("params", "compress/mode", -1))).override_failure_message(f).is_equal(0)
		var tex := load("res://assets/icons/" + f) as Texture2D
		assert_bool(tex.get_image().has_mipmaps()).override_failure_message(f).is_true()
		n += 1
	assert_int(n).is_greater(10)
	assert_int(int(ProjectSettings.get_setting("rendering/textures/canvas_textures/default_texture_filter"))).is_equal(
		Viewport.DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS)
