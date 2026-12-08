extends SceneTree
## ReImagined (Godot shell): windowed visual check of the theme, wallpaper and menu bar
## (docs/reimagined/GODOT_SHELL.md, "Theme"). Builds the desktop with a few windows (a control
## gallery with a colourful Toolbar, Settings, a placeholder app), optionally opens a menu, and
## saves a screenshot. Needs a real renderer (not --headless):
##   xvfb-run -a -s "-screen 0 1440x900x24" $GODOT_BIN --path godot/project --rendering-driver opengl3 \
##     -s res://tools/look_shot.gd -- --theme=light --out=/tmp/look-theme-light.png [--menu=window] [--scale=2]

const Desktop := preload("res://shell/desktop.gd")
const Tokens := preload("res://shell/theme/tokens.gd")
const ShellTheme := preload("res://shell/theme/shell_theme.gd")

var _out := "/tmp/look-theme.png"
var _theme := "light"
var _menu := ""
var _scale := 1.0
var _frames := 0
var _desk: Control


func _init() -> void:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--out="):
			_out = arg.substr(6)
		elif arg.begins_with("--theme="):
			_theme = arg.substr(8)
		elif arg.begins_with("--menu="):
			_menu = arg.substr(7)
		elif arg.begins_with("--scale="):
			_scale = arg.substr(8).to_float()
	if _scale > 1.0:
		# A hiDPI screen: the screen reports _scale (settings ui_scale_auto follows it) and the
		# window has that many device pixels per point. Run with a big enough xvfb screen and
		# --resolution (e.g. 2880x1800 for --scale=2); window_set_size is a fallback.
		OS.set_environment("UPLINK_SCREEN_SCALE", str(_scale))
		var want := Vector2i(roundi(1440 * _scale), roundi(900 * _scale))
		if DisplayServer.window_get_size() != want:
			DisplayServer.window_set_size(want)
	_desk = Desktop.new()
	_desk.settings_path = OS.get_cache_dir().path_join("look_shot_settings.json")
	DirAccess.remove_absolute(_desk.settings_path)
	root.add_child(_desk)


## After the desktop's _ready (which loads settings and would reset values set earlier).
func _setup() -> void:
	_desk.settings.set_value("theme", _theme)
	_desk.settings.set_value("remember_layout", false)
	_desk.wm.open("gallery", "Controls", _gallery(), {"pos": Vector2(60, 70), "size": Vector2(560, 470), "accent": "tools"})
	_desk.open_app("mail", {"pos": Vector2(880, 470), "size": Vector2(480, 300)})
	_desk.open_app("settings", {"pos": Vector2(660, 70), "size": Vector2(500, 640)})
	_desk.wm.focus("gallery")
	_desk.notify.notify("Connection established", "Bounced through 4 servers.", "success", {"seconds": 0.0, "app": "connection"})


## Until the window manager reads the palette itself, dress the windows like it will (glass tinted
## with palette "window", rounded RADIUS_WINDOW corners, a soft shadow) so the shot shows the theme.
func _dress_windows() -> void:
	for id: String in _desk.wm.ids():
		var win: Control = _desk.wm.window(id)
		var glass := win.get_node_or_null("glass") as ColorRect
		if glass != null and glass.material is ShaderMaterial:
			var m := glass.material as ShaderMaterial
			m.set_shader_parameter("tint", Tokens.c("window"))
			m.set_shader_parameter("radius", Tokens.GLASS_BLUR)
			m.set_shader_parameter("saturation", 1.4 if Tokens.is_dark() else 1.7)
			m.set_shader_parameter("rect_size", win.size)
			m.set_shader_parameter("corner_radius", float(Tokens.RADIUS_WINDOW))
		var frame := win.get_node_or_null("frame") as Panel
		if frame != null:
			var sb := frame.get_theme_stylebox("panel") as StyleBoxFlat
			sb.set_corner_radius_all(Tokens.RADIUS_WINDOW)
			sb.border_color = Tokens.c("border_strong")
			sb.set_border_width_all(Tokens.BORDER_W)
			sb.draw_center = false
			sb.shadow_color = Tokens.c("shadow")
			sb.shadow_size = Tokens.SHADOW_WINDOW if id == _desk.wm.focused() else Tokens.SHADOW
			sb.shadow_offset = Vector2(0, Tokens.SHADOW_OFFSET * 2)
			sb.anti_aliasing = true


func _gallery() -> Control:
	var root_box := VBoxContainer.new()
	root_box.name = "gallery"
	root_box.add_theme_constant_override("separation", Tokens.SPACE_M)
	var bar := PanelContainer.new()
	bar.name = "toolbar"
	bar.theme_type_variation = "Toolbar"
	var seg := PanelContainer.new()
	seg.name = "segmented"
	seg.theme_type_variation = "Segmented"
	seg.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 0)
	var group := ButtonGroup.new()
	for id in ["monitor", "network", "mail", "tools", "market"]:
		var b := Button.new()
		b.name = "tb_" + id
		b.text = id.capitalize()
		b.theme_type_variation = "SegmentButton"
		b.toggle_mode = true
		b.button_group = group
		b.button_pressed = id == "network"
		row.add_child(b)
		b.ready.connect(ShellTheme.tint_segment.bind(b, Tokens.accent(id)))
	seg.add_child(row)
	bar.add_child(seg)
	root_box.add_child(bar)
	var h := Label.new()
	h.text = "Gateway controls"
	h.theme_type_variation = "HeaderLabel"
	root_box.add_child(h)
	var d := Label.new()
	d.text = "Secondary text uses the DimLabel variation."
	d.theme_type_variation = "DimLabel"
	root_box.add_child(d)
	var le := LineEdit.new()
	le.placeholder_text = "Search servers"
	root_box.add_child(le)
	var le2 := LineEdit.new()
	le2.text = "InterNIC"
	root_box.add_child(le2)
	var r2 := HBoxContainer.new()
	r2.add_theme_constant_override("separation", Tokens.SPACE_S)
	var b1 := Button.new()
	b1.text = "Cancel"
	r2.add_child(b1)
	var b2 := Button.new()
	b2.text = "Connect"
	b2.theme_type_variation = "AccentButton"
	r2.add_child(b2)
	var ob := OptionButton.new()
	for t in ["Bounce: 4 hops", "Bounce: 8 hops"]:
		ob.add_item(t)
	r2.add_child(ob)
	root_box.add_child(r2)
	var r3 := HBoxContainer.new()
	r3.add_theme_constant_override("separation", Tokens.SPACE_L)
	var cb := CheckBox.new()
	cb.text = "Log trace"
	cb.button_pressed = true
	r3.add_child(cb)
	var cb2 := CheckBox.new()
	cb2.text = "Proxy"
	r3.add_child(cb2)
	var sw := CheckButton.new()
	sw.text = "Firewall"
	sw.button_pressed = true
	r3.add_child(sw)
	root_box.add_child(r3)
	var sl := HSlider.new()
	sl.value = 62
	root_box.add_child(sl)
	var pb := ProgressBar.new()
	pb.value = 40
	root_box.add_child(pb)
	var tabs := TabBar.new()
	for t in ["Overview", "Links", "Logs"]:
		tabs.add_tab(t)
	root_box.add_child(tabs)
	le2.call_deferred("grab_focus")
	return root_box


func _process(_delta: float) -> bool:
	_frames += 1
	if _frames == 2:
		_setup()
	if _frames == 5:
		_dress_windows()
	if _frames == 10 and _menu != "":
		print(_desk.bot("menu", "open " + _menu))
	if _frames < 40:
		return false
	var img := root.get_texture().get_image()
	if img == null or img.is_empty():
		push_error("no image (headless?)")
		quit(1)
		return true
	img.save_png(_out)
	print("saved=", _out, " size=", img.get_size(), " check=", _desk.bot("theme", "check").strip_edges())
	quit(0)
	return true
