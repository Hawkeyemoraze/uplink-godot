extends SceneTree
## ReImagined (Godot shell): windowed visual check of window motion (docs/reimagined/GODOT_SHELL.md,
## Window manager): freezes an animation part-way and saves a screenshot. Needs a real renderer:
##   xvfb-run -a -s "-screen 0 1440x900x24" $GODOT_BIN --path godot/project --rendering-driver opengl3 \
##     -s res://tools/motion_shot.gd -- --phase=genie|merge|detach|tabs|focus [--at=0.4] [--theme=dark] \
##     [--out=/tmp/motion.png]

const Desktop := preload("res://shell/desktop.gd")

var _out := "/tmp/motion.png"
var _phase := "genie"
var _at := 0.4
var _theme := "light"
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
			_out = arg.substr(6)
		elif arg.begins_with("--phase="):
			_phase = arg.substr(8)
		elif arg.begins_with("--at="):
			_at = arg.substr(5).to_float()
		elif arg.begins_with("--theme="):
			_theme = arg.substr(8)
	_desk = Desktop.new()
	_desk.settings_path = OS.get_cache_dir().path_join("motion_shot_settings.json")
	DirAccess.remove_absolute(_desk.settings_path)
	root.add_child(_desk)


func _setup() -> void:
	_desk.settings.set_value("theme", _theme)
	_desk.settings.set_value("remember_layout", false)
	var wm: Control = _desk.wm
	wm.open("log", "Activity Log", _label("Background window."), {"pos": Vector2(80, 70), "size": Vector2(460, 300), "accent": "#30d158"})
	wm.open("mail", "Mail", _label("Inbox: 3 new messages."), {"pos": Vector2(520, 160), "size": Vector2(560, 360), "accent": "#0a84ff"})
	if _phase in ["tabs", "detach", "merge"]:
		wm.open("notes", "Notes", _label("Notes page."), {"pos": Vector2(820, 420), "size": Vector2(420, 280), "accent": "#ffd60a"})
		wm.open("term", "Terminal", _label("Terminal page."), {"accent": "#bf5af2"})
		wm.finish_animations()
		if _phase != "merge":
			wm.merge("mail", "notes")
		wm.merge("mail", "term")
		if _phase == "merge":
			wm.focus("notes")     # dropped on the group: the dragged window is on top
	wm.finish_animations()


func _trigger() -> void:
	var wm: Control = _desk.wm
	match _phase:
		"genie":
			wm.minimize("mail")
		"merge":
			wm.merge("mail", "notes")
		"detach":
			wm.detach("notes")
		"tabs":
			wm.focus("notes")
			var tab: Button = wm.window("mail").find_child("tab_term", true, false)
			tab.mouse_entered.emit()
		"focus":
			wm.focus("log")
	var dur := {"genie": 0.46, "merge": 0.3, "detach": 0.32, "tabs": 0.22, "focus": 0.12}
	var dt: float = dur.get(_phase, 0.3) * _at
	for t: Tween in wm._tweens:
		if t.is_valid():
			t.custom_step(dt)
	var hosts: Array[Control] = []
	for id: String in wm.ids():
		if not hosts.has(wm.window(id)):
			hosts.append(wm.window(id))
	for w in hosts:
		for t: Tween in w._tab_tweens:
			if t.is_valid():
				t.custom_step(dt)
		if w._focus_tween != null and w._focus_tween.is_valid():
			w._focus_tween.custom_step(dt)
	# Freeze everything there for the shot.
	for t: Tween in wm._tweens:
		if t.is_valid():
			t.pause()
	for w in hosts:
		for t: Tween in w._tab_tweens:
			if t.is_valid():
				t.pause()
		if w._focus_tween != null and w._focus_tween.is_valid():
			w._focus_tween.pause()


func _process(_delta: float) -> bool:
	_frames += 1
	if _frames == 2:
		_setup()
	if _frames == 30:
		_trigger()
	if _frames < 36:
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
