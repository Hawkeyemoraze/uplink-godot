extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): base for the high-security gate panels (highsec_panel.gd, cypher_panel.gd,
## voice_panel.gd, puzzle_panel.gd). Lays out a header (glyph tile, title, what to do, a status pill),
## the panel's own body, a line of guidance, a progress bar and a footer with the tools that work here,
## Cancel and Proceed. Not a panel itself (the Browser only loads *_panel.gd).
## Bot words every gate panel takes (ui app browser <word>): gate | proceed | cancel | tool <name>;
## state lines gate=<kind>, proceed_enabled=0|1 come from gate_kind() and proceed_ready() (browser.gd).

const Art := preload("res://apps/browser/panels/gate_art.gd")

var glyph: Control
var heading: Label
var blurb: Label
var pill: PanelContainer
var pill_label: Label
var body: VBoxContainer       # the panel's own content
var info: Label               # what the gate needs now (bot: gate info=)
var bar: ProgressBar
var tools: HBoxContainer      # one button per tool that works here
var cancel_button: Button
var proceed_button: Button
var view := {}                # the panel's last *.view / highsec.systems


func _init() -> void:
	super._init()
	add_theme_constant_override("separation", Tokens.SPACE_M)
	var head := HBoxContainer.new()
	head.name = "GateHead"
	head.add_theme_constant_override("separation", Tokens.SPACE_M)
	glyph = Art.make_glyph(_glyph(), _tint(), 44)
	glyph.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	head.add_child(glyph)
	var words := VBoxContainer.new()
	words.add_theme_constant_override("separation", 2)
	words.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	heading = label("", "HeaderLabel")
	heading.name = "GateTitle"
	words.add_child(heading)
	blurb = label("", "DimLabel")
	blurb.name = "GateBlurb"
	words.add_child(blurb)
	head.add_child(words)
	pill = PanelContainer.new()
	pill.name = "GatePill"
	pill.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	pill_label = Label.new()
	pill_label.name = "GatePillText"
	pill.add_child(pill_label)
	head.add_child(pill)
	add_child(head)

	body = VBoxContainer.new()
	body.name = "GateBody"
	body.add_theme_constant_override("separation", Tokens.SPACE_S)
	body.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(body)

	info = label("", "DimLabel")
	info.name = "GateInfo"
	add_child(info)
	bar = ProgressBar.new()
	bar.name = "GateProgress"
	bar.min_value = 0
	bar.max_value = 100
	bar.show_percentage = false
	bar.custom_minimum_size = Vector2(0, 6)
	add_child(bar)

	var foot := HBoxContainer.new()
	foot.name = "GateFoot"
	foot.add_theme_constant_override("separation", Tokens.SPACE_S)
	tools = HBoxContainer.new()
	tools.name = "GateTools"
	tools.add_theme_constant_override("separation", Tokens.SPACE_S)
	foot.add_child(tools)
	var gap := Control.new()
	gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	foot.add_child(gap)
	cancel_button = button("Cancel", "Leave without passing, back to the gate", cancel)
	foot.add_child(cancel_button)
	proceed_button = button("Proceed", "Go on once this is passed", proceed)
	proceed_button.theme_type_variation = "AccentButton"
	foot.add_child(proceed_button)
	add_child(foot)
	cancel_button.visible = false


# ---- what a gate panel overrides ----

func gate_kind() -> String:
	return ""


func _glyph() -> String:
	return "shield"


func _tint() -> String:
	return "focus"


## Read the screen's view and draw it (header text, body, info, bar, tools, buttons).
func _read() -> void:
	pass


## Whether Proceed may be pressed now.
func proceed_ready() -> bool:
	return proceed_button.visible and not proceed_button.disabled


## Proceed's command and arguments.
func _proceed_cmd() -> String:
	return ""


func cancel() -> void:
	pass


# ---- shared ----

func show_screen(_screen: Dictionary, _first: bool) -> void:
	_read()


## Called by the Browser a few times a second while the same screen stays open: tools and timers move it.
func tick() -> void:
	_read()


func proceed() -> void:
	act(_proceed_cmd(), {})


func act(cmd: String, args: Dictionary) -> void:
	if cmd == "":
		return
	var r := run(cmd, args)
	if r.get("ok", false):
		set_status("", "")
	else:
		fail(r)
	reload()


## A status pill: text in the colour of `key` on a light wash of it.
func set_pill(text: String, key: String) -> void:
	pill.visible = text != ""
	pill_label.text = text
	pill_label.add_theme_color_override("font_color", Tokens.c(key))
	var sb := StyleBoxFlat.new()
	var c := Tokens.c(key)
	sb.bg_color = Color(c, 0.14)
	sb.border_color = Color(c, 0.35)
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(Tokens.RADIUS_PILL)
	sb.content_margin_left = Tokens.SPACE_M
	sb.content_margin_right = Tokens.SPACE_M
	sb.content_margin_top = 3
	sb.content_margin_bottom = 3
	sb.anti_aliasing = true
	pill.add_theme_stylebox_override("panel", sb)


func set_progress(percent: float) -> void:
	bar.visible = percent >= 0
	if bar.visible:
		if Tokens.reduce_motion or not is_visible_in_tree() or absf(bar.value - percent) < 0.5:
			bar.value = percent
		else:
			create_tween().tween_property(bar, "value", percent, 0.25).set_trans(Tween.TRANS_QUINT).set_ease(Tween.EASE_OUT)


## Rebuilds the tool buttons: [[text, title, args], ...]. title "" = Voice_Analyser's Play (tool.play).
func set_tools(list: Array) -> void:
	var want := ",".join(PackedStringArray(list.map(func(t: Array) -> String: return str(t[0]) + JSON.stringify(t[2]))))
	if tools.get_meta("key", "") == want:
		return
	tools.set_meta("key", want)
	for c in tools.get_children():
		tools.remove_child(c)
		c.queue_free()
	for t: Array in list:
		var text: String = t[0]
		var title: String = t[1]
		var args: Dictionary = t[2]
		var b := button(text, "Run %s here" % title.replace("_", " ") if title != "" else "Play the recorded voice into this screen",
				func() -> void: _run_tool(text, title, args))
		b.name = "Tool_" + (title if title != "" else "Play")
		tools.add_child(b)


func _run_tool(text: String, title: String, args: Dictionary) -> void:
	var r := run("tool.play" if title == "" else "tool.run", args)
	if r.get("ok", false):
		set_status("", "%s started." % text.trim_prefix("Run "))
	else:
		var err: Dictionary = r.get("error", {})
		set_status(str(err.get("code", "error")), "You do not own %s. Buy it in Uplink services." % title.replace("_", " ")
				if str(err.get("code", "")) == "not_owned" else str(err.get("message", "refused")))
	_read()


## The pid of a running task with this title, -1 when none.
func task_pid(title: String) -> int:
	var r := run("tools.list")
	for t: Dictionary in (r["result"].get("tasks", []) if r.get("ok", false) else []):
		if str(t.get("name", "")) == title:
			return int(t.get("pid", -1))
	return -1


func state() -> String:
	return ""


func gate_text() -> String:
	var names := PackedStringArray()
	for b in tools.get_children():
		if not b.is_queued_for_deletion():
			names.append((b as Button).text)
	return "gate=%s\ninfo=%s\nprogress=%d\ntools=%s\nproceed=%s\ncancel_shown=%d\n" % [gate_kind(), info.text.replace("\n", " / "),
			int(bar.value) if bar.visible else -1, ",".join(names),
			(proceed_button.text if not proceed_button.disabled else "disabled") if proceed_button.visible else "hidden", int(cancel_button.visible)]


func bot(words: PackedStringArray) -> String:
	var cmd := words[0] if words.size() > 0 else ""
	match cmd:
		"gate":
			return gate_text()
		"proceed":
			return press(proceed_button, proceed_button.text)
		"cancel":
			return press(cancel_button, "cancel")
		"tool":
			var want := " ".join(words.slice(1)).replace("_", " ").to_lower()
			for b: Button in tools.get_children():
				if not b.is_queued_for_deletion() and (b.text.to_lower() == want or b.text.to_lower() == "run " + want):
					return press(b, b.text)
			return "error: no tool '%s' on this screen\n" % want
	return _bot(words)


## A gate panel's own words.
func _bot(words: PackedStringArray) -> String:
	return super.bot(words)
