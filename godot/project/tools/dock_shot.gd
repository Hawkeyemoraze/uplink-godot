extends SceneTree
## ReImagined (Godot shell): windowed visual check of the dock (docs/reimagined/GODOT_SHELL.md,
## "Dock"): the desktop with two apps running (one focused), a badge, the pointer hovering an icon
## (virtual hover, magnified, label bubble) and one app mid-bounce. Saves a screenshot and a crop
## of the dock. Needs a real renderer (not --headless):
##   xvfb-run -a -s "-screen 0 1440x900x24" $GODOT_BIN --path godot/project --rendering-driver opengl3 \
##     -s res://tools/dock_shot.gd [-- --out=/tmp/look-dock.png --hover=mail --bounce=0]

const Desktop := preload("res://shell/desktop.gd")

var _out := "/tmp/look-dock.png"
var _hover := "mail"
var _bounce := false
var _frames := 0
var _desk: Control


func _init() -> void:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--out="):
			_out = arg.substr(len("--out="))
		elif arg.begins_with("--hover="):
			_hover = arg.substr(len("--hover="))
		elif arg == "--bounce=1":
			_bounce = true
	_desk = Desktop.new()
	_desk.settings_path = OS.get_temp_dir().path_join("dock_shot_settings.json")
	root.add_child(_desk)
	_desk.open_app("network", {"pos": Vector2(120, 90), "size": Vector2(620, 420)})
	_desk.open_app("tools", {"pos": Vector2(640, 160), "size": Vector2(560, 380)})
	_desk.dock.set_badge("mail", 3)
	_desk.dock.set_badge("missions", 12)


func _process(_delta: float) -> bool:
	_frames += 1
	if _frames == 5:
		if _hover != "" and _hover != "none":
			print(_desk.bot("dock", "hover " + _hover))
		if _bounce:
			_desk.dock.bounce("network")
	if _bounce and _frames > 5 and _desk.dock.auto_advance and _desk.dock.bounce_offset("network") < -15.0:
		_desk.dock.auto_advance = false   # freeze mid-bounce for the picture
		print("bounce offset ", _desk.dock.bounce_offset("network"))
	if _frames < 60:
		return false
	print(_desk.bot("dock", "state"))
	print(_desk.bot("dock", "scales"))
	var img := root.get_texture().get_image()
	if img == null or img.is_empty():
		push_error("no image (headless?)")
		quit(1)
		return true
	img.save_png(_out)
	var r: Rect2 = _desk.dock.get_global_rect().grow_individual(80, 140, 80, 20)
	var scale := Vector2(img.get_size()) / root.get_visible_rect().size
	var crop := img.get_region(Rect2i(Vector2i(r.position * scale), Vector2i(r.size * scale)))
	crop.save_png(_out.get_basename() + "-crop.png")
	print("saved ", _out)
	quit(0)
	return true
