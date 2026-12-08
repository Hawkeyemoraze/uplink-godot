extends ScrollContainer
## ReImagined (Godot shell): content of the "settings" app window (docs/reimagined/GODOT_SHELL.md,
## "Settings"). A themed form over a settings_store.gd: one control per key, named set_<key>
## (HSlider for numbers, OptionButton for theme, CheckButton switches for flags), a value label
## val_<key>, and btn_reset / btn_save, in grouped sections (group_<id>, rows row_<key>). Changing a control writes the store; store changes update the form.
##   var panel := SettingsPanel.new(desktop.settings)

const Tokens := preload("res://shell/theme/tokens.gd")
const SettingsStore := preload("res://shell/settings/settings_store.gd")

const LABELS := {
	"ui_scale": "Interface scale", "font_scale": "Text size", "theme": "Theme",
	"reduce_motion": "Reduce motion", "toast_seconds": "Notification seconds",
	"remember_layout": "Remember window layout", "dock_magnify": "Magnify dock icons",
	"ui_scale_auto": "Match display scale",
}
const THEME_LABELS := {"light": "Light", "dark": "Dark", "high_contrast": "High contrast"}
const STEPS := {"ui_scale": 0.05, "font_scale": 0.05, "toast_seconds": 1.0}

var store: RefCounted = null
var _controls := {}       # key -> Control
var _values := {}         # key -> value Label (val_<key>)
var _refreshing := false


func _init(s: RefCounted = null) -> void:
	name = "settings_panel"
	horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	if s != null:
		bind(s)


## Grouped sections, macOS System Settings style: a SectionLabel over a rounded GroupBox whose rows
## are label | control | right-aligned value, with a hairline between rows.
const GROUPS := [
	["appearance", "Appearance", ["theme", "ui_scale_auto", "ui_scale", "font_scale"]],
	["motion", "Motion and dock", ["reduce_motion", "dock_magnify"]],
	["notifications", "Notifications", ["toast_seconds"]],
	["windows", "Windows", ["remember_layout"]],
]


## Builds the form for `s` (rebuilds when called again).
func bind(s: RefCounted) -> void:
	if store != null and store.changed.is_connected(_on_store_changed):
		store.changed.disconnect(_on_store_changed)
	for c in get_children():
		remove_child(c)
		c.free()
	_controls.clear()
	_values.clear()
	store = s
	store.changed.connect(_on_store_changed)
	var margin := MarginContainer.new()
	margin.name = "margin"
	margin.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	for side in ["left", "right", "top", "bottom"]:
		margin.add_theme_constant_override("margin_" + side, Tokens.SPACE_S)
	var form := VBoxContainer.new()
	form.name = "form"
	form.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	form.add_theme_constant_override("separation", Tokens.SPACE_S)
	var head := Label.new()
	head.name = "title"
	head.text = "Settings"
	head.theme_type_variation = "HeaderLabel"
	form.add_child(head)
	var placed := {}
	for g: Array in GROUPS:
		var keys: Array = []
		for k: String in g[2]:
			if store.has_key(k):
				keys.append(k)
				placed[k] = true
		_add_group(form, g[0], g[1], keys)
	var rest: Array = []
	for k: String in store.keys():
		if not placed.has(k):
			rest.append(k)
	if not rest.is_empty():
		_add_group(form, "other", "Other", rest)
	var buttons := HBoxContainer.new()
	buttons.name = "buttons"
	buttons.alignment = BoxContainer.ALIGNMENT_END
	buttons.add_theme_constant_override("separation", Tokens.SPACE_S)
	var reset := Button.new()
	reset.name = "btn_reset"
	reset.text = "Reset to defaults"
	reset.pressed.connect(func() -> void: store.reset())
	buttons.add_child(reset)
	var save := Button.new()
	save.name = "btn_save"
	save.text = "Save"
	save.theme_type_variation = "AccentButton"
	save.pressed.connect(func() -> void: store.save())
	buttons.add_child(save)
	form.add_child(buttons)
	margin.add_child(form)
	add_child(margin)
	refresh()


func _add_group(form: VBoxContainer, id: String, title: String, keys: Array) -> void:
	if keys.is_empty():
		return
	var cap := Label.new()
	cap.name = "section_" + id
	cap.text = title
	cap.theme_type_variation = "SectionLabel"
	form.add_child(cap)
	var box := PanelContainer.new()
	box.name = "group_" + id
	box.theme_type_variation = "GroupBox"
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var rows := VBoxContainer.new()
	rows.name = "rows"
	rows.add_theme_constant_override("separation", 0)
	for i in keys.size():
		if i > 0:
			var sep := HSeparator.new()
			sep.name = "sep_" + str(keys[i])
			rows.add_child(sep)
		_add_row(rows, keys[i])
	box.add_child(rows)
	form.add_child(box)


func _add_row(rows: VBoxContainer, key: String) -> void:
	var spec: Dictionary = SettingsStore.SPEC[key]
	var row := HBoxContainer.new()
	row.name = "row_" + key
	row.custom_minimum_size.y = Tokens.SETTINGS_ROW_H
	row.add_theme_constant_override("separation", Tokens.SPACE_M)
	var label := Label.new()
	label.name = "label_" + key
	label.text = str(LABELS.get(key, key))
	label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	label.custom_minimum_size.x = Tokens.SETTINGS_LABEL_W
	label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	row.add_child(label)
	var ctl: Control
	var val := Label.new()
	val.name = "val_" + key
	val.theme_type_variation = "ValueLabel"
	val.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	val.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	val.custom_minimum_size.x = Tokens.SETTINGS_VALUE_W
	match int(spec["type"]):
		TYPE_FLOAT:
			var sl := HSlider.new()
			sl.min_value = float(spec["min"])
			sl.max_value = float(spec["max"])
			sl.step = float(STEPS.get(key, SettingsStore.FLOAT_STEP))
			sl.custom_minimum_size.x = Tokens.SETTINGS_CONTROL_W
			sl.value_changed.connect(func(v: float) -> void: _write(key, v))
			ctl = sl
		TYPE_BOOL:
			# A switch, like System Settings; the value column stays for alignment (on/off).
			var cb := CheckButton.new()
			cb.toggled.connect(func(on: bool) -> void: _write(key, on))
			ctl = cb
		_:
			var ob := OptionButton.new()
			var opts: PackedStringArray = spec["options"]
			for i in opts.size():
				ob.add_item(str(THEME_LABELS.get(opts[i], opts[i])), i)
				ob.set_item_metadata(i, opts[i])
			ob.item_selected.connect(func(i: int) -> void: _write(key, ob.get_item_metadata(i)))
			ob.custom_minimum_size.x = Tokens.SETTINGS_CONTROL_W
			ctl = ob
	ctl.name = "set_" + key
	ctl.tooltip_text = label.text     # accessible name (ui ctl audit)
	ctl.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	if ctl is CheckButton:
		# Switches sit at the right end of the control column, like System Settings.
		var holder := HBoxContainer.new()
		holder.name = "hold_" + key
		holder.alignment = BoxContainer.ALIGNMENT_END
		holder.custom_minimum_size.x = Tokens.SETTINGS_CONTROL_W
		holder.add_child(ctl)
		row.add_child(holder)
	else:
		row.add_child(ctl)
	row.add_child(val)
	rows.add_child(row)
	_controls[key] = ctl
	_values[key] = val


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
	elif ctl is CheckButton or ctl is CheckBox:
		(ctl as BaseButton).set_pressed_no_signal(bool(v))
	elif ctl is OptionButton:
		var ob := ctl as OptionButton
		for i in ob.item_count:
			if str(ob.get_item_metadata(i)) == str(v):
				ob.select(i)
	var val := _values.get(key) as Label
	if val != null and is_instance_valid(val):
		# Sliders show their number; switches and the pop-up show their own state.
		val.text = SettingsStore.format_value(v) if ctl is HSlider else ""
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
			elif ctl is CheckButton or ctl is CheckBox:
				shown = (ctl as BaseButton).button_pressed
			elif ctl is OptionButton:
				shown = (ctl as OptionButton).get_selected_metadata()
			out.append("%s=%s" % [key, SettingsStore.format_value(shown)])
		return "\n".join(out) + "\n"
	return "error: unknown settings panel command '%s'\n" % cmd
