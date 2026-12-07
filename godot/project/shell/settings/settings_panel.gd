extends ScrollContainer
## ReImagined (Godot shell): content of the "settings" app window (docs/reimagined/GODOT_SHELL.md,
## "Settings"). A themed form over a settings_store.gd: one control per key, named set_<key>
## (HSlider for numbers, OptionButton for theme, CheckBox for flags), a value label val_<key>,
## and btn_reset / btn_save. Changing a control writes the store; store changes update the form.
##   var panel := SettingsPanel.new(desktop.settings)

const Tokens := preload("res://shell/theme/tokens.gd")
const SettingsStore := preload("res://shell/settings/settings_store.gd")

const LABELS := {
	"ui_scale": "Interface scale", "font_scale": "Text size", "theme": "Theme",
	"reduce_motion": "Reduce motion", "toast_seconds": "Notification seconds",
	"remember_layout": "Remember window layout", "dock_magnify": "Magnify dock icons",
}
const THEME_LABELS := {"light": "Light", "dark": "Dark", "high_contrast": "High contrast"}
const STEPS := {"ui_scale": 0.05, "font_scale": 0.05, "toast_seconds": 1.0}

var store: RefCounted = null
var _controls := {}       # key -> Control
var _refreshing := false


func _init(s: RefCounted = null) -> void:
	name = "settings_panel"
	horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	if s != null:
		bind(s)


## Builds the form for `s` (rebuilds when called again).
func bind(s: RefCounted) -> void:
	if store != null and store.changed.is_connected(_on_store_changed):
		store.changed.disconnect(_on_store_changed)
	for c in get_children():
		remove_child(c)
		c.free()
	_controls.clear()
	store = s
	store.changed.connect(_on_store_changed)
	var form := VBoxContainer.new()
	form.name = "form"
	form.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	form.add_theme_constant_override("separation", Tokens.SPACE_S)
	var head := Label.new()
	head.name = "title"
	head.text = "Settings"
	head.theme_type_variation = "HeaderLabel"
	form.add_child(head)
	var grid := GridContainer.new()
	grid.name = "grid"
	grid.columns = 3
	grid.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	grid.add_theme_constant_override("h_separation", Tokens.SPACE_M)
	grid.add_theme_constant_override("v_separation", Tokens.SPACE_S)
	for key: String in store.keys():
		_add_row(grid, key)
	form.add_child(grid)
	var buttons := HBoxContainer.new()
	buttons.name = "buttons"
	buttons.add_theme_constant_override("separation", Tokens.SPACE_S)
	var reset := Button.new()
	reset.name = "btn_reset"
	reset.text = "Reset to defaults"
	reset.pressed.connect(func() -> void: store.reset())
	buttons.add_child(reset)
	var save := Button.new()
	save.name = "btn_save"
	save.text = "Save"
	save.pressed.connect(func() -> void: store.save())
	buttons.add_child(save)
	form.add_child(buttons)
	add_child(form)
	refresh()


func _add_row(grid: GridContainer, key: String) -> void:
	var spec: Dictionary = SettingsStore.SPEC[key]
	var label := Label.new()
	label.name = "label_" + key
	label.text = str(LABELS.get(key, key))
	grid.add_child(label)
	var ctl: Control
	match int(spec["type"]):
		TYPE_FLOAT:
			var sl := HSlider.new()
			sl.min_value = float(spec["min"])
			sl.max_value = float(spec["max"])
			sl.step = float(STEPS.get(key, SettingsStore.FLOAT_STEP))
			sl.custom_minimum_size.x = Tokens.WINDOW_MIN.x
			sl.value_changed.connect(func(v: float) -> void: _write(key, v))
			ctl = sl
		TYPE_BOOL:
			var cb := CheckBox.new()
			cb.toggled.connect(func(on: bool) -> void: _write(key, on))
			ctl = cb
		_:
			var ob := OptionButton.new()
			var opts: PackedStringArray = spec["options"]
			for i in opts.size():
				ob.add_item(str(THEME_LABELS.get(opts[i], opts[i])), i)
				ob.set_item_metadata(i, opts[i])
			ob.item_selected.connect(func(i: int) -> void: _write(key, ob.get_item_metadata(i)))
			ctl = ob
	ctl.name = "set_" + key
	ctl.tooltip_text = label.text     # accessible name (ui ctl audit)
	ctl.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	grid.add_child(ctl)
	_controls[key] = ctl
	var val := Label.new()
	val.name = "val_" + key
	val.theme_type_variation = "DimLabel"
	grid.add_child(val)


func control(key: String) -> Control:
	return _controls.get(key, null)


func _write(key: String, v: Variant) -> void:
	if _refreshing or store == null:
		return
	store.set_value(key, v)
	_refresh_key(key)


func _on_store_changed(key: String) -> void:
	_refresh_key(key)


## Every control set from the store without emitting its change signal.
func refresh() -> void:
	for key: String in _controls:
		_refresh_key(key)


func _refresh_key(key: String) -> void:
	if store == null or not _controls.has(key) or not is_instance_valid(_controls[key]):
		return
	_refreshing = true
	var v: Variant = store.get_value(key)
	var ctl: Control = _controls[key]
	if ctl is HSlider:
		(ctl as HSlider).set_value_no_signal(float(v))
	elif ctl is CheckBox:
		(ctl as CheckBox).set_pressed_no_signal(bool(v))
	elif ctl is OptionButton:
		var ob := ctl as OptionButton
		for i in ob.item_count:
			if str(ob.get_item_metadata(i)) == str(v):
				ob.select(i)
	var val := ctl.get_parent().get_node_or_null("val_" + key) as Label
	if val != null:
		val.text = SettingsStore.format_value(v) if not v is bool else ("on" if v else "off")
	_refreshing = false


## ui app settings state: one key=value line per control (what the form shows).
func bot(args: String) -> String:
	var cmd := args.strip_edges()
	if cmd == "" or cmd == "state":
		var out := PackedStringArray()
		for key: String in store.keys():
			var ctl: Control = _controls.get(key)
			var shown: Variant = null
			if ctl is HSlider:
				shown = (ctl as HSlider).value
			elif ctl is CheckBox:
				shown = (ctl as CheckBox).button_pressed
			elif ctl is OptionButton:
				shown = (ctl as OptionButton).get_selected_metadata()
			out.append("%s=%s" % [key, SettingsStore.format_value(shown)])
		return "\n".join(out) + "\n"
	return "error: unknown settings panel command '%s'\n" % cmd
