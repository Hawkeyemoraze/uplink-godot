extends SceneTree
## ReImagined (Godot shell): windowed visual check for 2D and 3D compositing
## (docs/reimagined/GODOT_SHELL.md, "2D and 3D"). Builds the desktop with the scene3d backdrop on,
## a model window with markers and a highlighted mesh, and a window with thumbnails, then saves
## a screenshot. Needs a real renderer (not --headless):
##   xvfb-run -a -s "-screen 0 1440x900x24" $GODOT_BIN --path godot/project --rendering-driver opengl3 \
##     -s res://tools/compose_shot.gd [-- --out=/tmp/compose.png]

const Desktop := preload("res://shell/desktop.gd")
const ModelViewer := preload("res://shell/model/model_viewer.gd")
const ModelThumbnail := preload("res://shell/model/model_thumbnail.gd")
const Tokens := preload("res://shell/theme/tokens.gd")

var _out := "/tmp/compose.png"
var _frames := 0
var _desk: Control
var _viewer: SubViewportContainer


func _init() -> void:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--out="):
			_out = arg.substr(len("--out="))
	_desk = Desktop.new()
	root.add_child(_desk)
	print(_desk.bot("scene3d", "on"))

	_viewer = ModelViewer.new()
	_viewer.set_registry(_desk.assets)
	_desk.wm.open("model", "Terminal", _viewer, {"pos": Vector2(80, 90), "size": Vector2(560, 440)})
	_viewer.load_model("terminal")
	_viewer.add_marker("screen", "Display", "Display")
	_viewer.add_marker("keys", "Keyboard", "Keyboard")
	_viewer.highlight("Display")

	var row := HBoxContainer.new()
	row.name = "thumbs"
	row.add_theme_constant_override("separation", Tokens.SPACE_M)
	for id in ["rack", "terminal", "server_room"]:
		var t := ModelThumbnail.new()
		t.name = "thumb_" + id
		t.set_registry(_desk.assets)
		t.setup(id, 128)
		row.add_child(t)
	_desk.wm.open("thumbs", "Hardware", row, {"pos": Vector2(720, 120), "size": Vector2(460, 200)})


func _process(_delta: float) -> bool:
	_frames += 1
	if _frames == 20:
		print(_viewer.bot("markers"))
		print("layer=", _desk.scene3d.size, " vp=", _desk.scene3d.viewport.size, " root=", root.size, " desk=", _desk.size)
		print(_viewer.bot("pick %d %d" % [_viewer.size.x / 2, _viewer.size.y / 2]))
	if _frames < 30:
		return false
	var img := root.get_texture().get_image()
	if img == null or img.is_empty():
		push_error("no image (headless?)")
		quit(1)
		return true
	img.save_png(_out)
	print("saved=", _out)
	quit(0)
	return true
