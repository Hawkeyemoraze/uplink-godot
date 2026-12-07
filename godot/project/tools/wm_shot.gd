extends SceneTree
## ReImagined (Godot shell): windowed visual check for the window manager (docs/reimagined/GODOT_SHELL.md,
## Window manager): a focused, an unfocused, a tabbed and a snapped window. Needs a real renderer:
##   xvfb-run -a -s "-screen 0 1440x900x24" $GODOT_BIN --path godot/project --rendering-driver opengl3 \
##     -s res://tools/wm_shot.gd [-- --out=/tmp/look-wm.png]

const Desktop := preload("res://shell/desktop.gd")

var _out := "/tmp/look-wm.png"
var _frames := 0
var _desk: Control


func _label(text: String) -> Control:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD
	return l


func _init() -> void:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--out="):
			_out = arg.substr(len("--out="))
	_desk = Desktop.new()
	root.add_child(_desk)
	var wm: Control = _desk.wm
	wm.instant = true
	wm.open("files", "Files", _label("Snapped to the right half."), {"accent": "#ff9f0a"})
	wm.snap("files", "right")
	wm.open("mail", "Mail", _label("Inbox: 3 new messages."), {"pos": Vector2(60, 470), "size": Vector2(520, 300), "accent": "#0a84ff"})
	wm.open("notes", "Notes", _label("Tabbed with Mail."), {"accent": "#ffd60a"})
	wm.merge("mail", "notes")
	wm.focus("mail")
	wm.open("log", "Activity Log", _label("Unfocused window."), {"pos": Vector2(120, 70), "size": Vector2(460, 300), "accent": "#30d158"})
	wm.open("term", "Terminal", _label("Focused window, hover shows glyphs."), {"pos": Vector2(400, 160), "size": Vector2(460, 280), "accent": "#bf5af2"})
	# Traffic-light glyphs as under the pointer.
	wm.window("term").call("_set_lights_hover", true)


func _process(_delta: float) -> bool:
	_frames += 1
	if _frames < 30:
		return false
	var img := root.get_texture().get_image()
	if img == null or img.is_empty():
		push_error("no image (headless?)")
		quit(1)
		return true
	img.save_png(_out)
	print("saved=", _out)
	print(_desk.wm.bot("list"))
	quit(0)
	return true
