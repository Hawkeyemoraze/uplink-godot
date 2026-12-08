extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): the Revelation / Faith plot and special computer screens in the Browser:
## Faith Progress (faith), Protovision WarGames (protovision), the Nuclear War map (nuclearwar), a LAN's radio
## transmitter (radiotransmitter) and a voice phone call (voicephone). Reads plot.view and acts through
## plot.close, protovision.play, nuclearwar.attack, radio.tune, radio.connect and connection.disconnect, which
## press the classic screen's own buttons (docs/reimagined/COMMANDS.md).
##
## Bot words: plot (the view as k=v) | close | play | attack <index|city> | tune <up|down|bigup|bigdown|ghz.mhz> |
## uplink | hangup.

var view: Dictionary = {}
var shown_kind := ""

var info_grid: GridContainer
var info_values := {}          # key -> value Label
var text_label: Label
var rows: ItemList
var play_button: Button
var attack_button: Button
var tune_box: HBoxContainer
var step_buttons := {}         # step -> Button
var freq_edit: LineEdit
var tune_button: Button
var uplink_button: Button
var hangup_button: Button
var close_button: Button
var _row_keys: Array = []      # what rows shows, to redraw it only when it changes


func _init() -> void:
	super._init()
	name = "PlotPanel"

	info_grid = GridContainer.new()
	info_grid.name = "Info"
	info_grid.columns = 2
	info_grid.add_theme_constant_override("h_separation", Tokens.SPACE_M)
	info_grid.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
	add_child(info_grid)

	rows = ItemList.new()
	rows.name = "PlotRows"
	rows.size_flags_vertical = Control.SIZE_EXPAND_FILL
	rows.custom_minimum_size = Vector2(0, 120)
	rows.item_selected.connect(func(_i: int) -> void: _update_buttons())
	rows.item_activated.connect(func(_i: int) -> void: attack())
	add_child(rows)

	text_label = label("")
	text_label.name = "PlotText"
	text_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	add_child(text_label)

	tune_box = HBoxContainer.new()
	tune_box.name = "Tuning"
	tune_box.add_theme_constant_override("separation", Tokens.SPACE_XS)
	for st: Array in [["bigdown", "<<", "Scan much lower frequencies"], ["down", "<", "Scan lower frequencies"],
			["up", ">", "Scan higher frequencies"], ["bigup", ">>", "Scan much higher frequencies"]]:
		var step: String = st[0]
		var b := button(st[1], st[2], func() -> void: tune_step(step))
		b.name = "Tune_" + step
		step_buttons[step] = b
		tune_box.add_child(b)
	freq_edit = LineEdit.new()
	freq_edit.name = "Frequency"
	freq_edit.placeholder_text = "151.7"
	freq_edit.tooltip_text = "Frequency in Ghz (140.0 to 180.9)"
	freq_edit.custom_minimum_size = Vector2(90, 0)
	freq_edit.text_submitted.connect(func(_t: String) -> void: tune_to())
	tune_box.add_child(freq_edit)
	tune_button = button("Tune", "Tune the transmitter to the frequency typed", tune_to)
	tune_box.add_child(tune_button)
	add_child(tune_box)

	var actions := HBoxContainer.new()
	actions.name = "PlotActions"
	actions.add_theme_constant_override("separation", Tokens.SPACE_S)
	play_button = button("Global Thermonuclear War", "Play Global Thermonuclear War", play)
	play_button.name = "Play"
	play_button.theme_type_variation = "AccentButton"
	actions.add_child(play_button)
	attack_button = button("Simulate attack", "Simulate an attack on the selected city", attack)
	attack_button.name = "Attack"
	attack_button.theme_type_variation = "AccentButton"
	actions.add_child(attack_button)
	uplink_button = button("Establish uplink", "Establish the radio link on this frequency", uplink)
	uplink_button.name = "Uplink"
	uplink_button.theme_type_variation = "AccentButton"
	actions.add_child(uplink_button)
	hangup_button = button("Hang up", "End the call (disconnect)", hangup)
	hangup_button.name = "HangUp"
	actions.add_child(hangup_button)
	close_button = button("Close", "Close this screen", close)
	actions.add_child(close_button)
	add_child(actions)


func kinds() -> PackedStringArray:
	return PackedStringArray(["faith", "protovision", "nuclearwar", "radiotransmitter", "voicephone"])


func show_screen(screen: Dictionary, first: bool) -> void:
	var k := str(screen.get("kind", ""))
	if first or k != shown_kind:
		shown_kind = k
		_row_keys = []
		rows.clear()
		freq_edit.text = ""
	_read()


## The screens type themselves in over time (games list, phone call, radio status): keep reading while shown.
func _process(_delta: float) -> void:
	if browser == null or not is_visible_in_tree() or Engine.get_process_frames() % 15 != 0:
		return
	_read()


func _read() -> void:
	var r := run("plot.view")
	view = r["result"] if r.get("ok", false) else {}
	_redraw()


func _info(pairs: Array) -> void:
	var keys: Array = []
	for p: Array in pairs:
		keys.append(p[0])
	if keys != info_values.keys():
		for c in info_grid.get_children():
			info_grid.remove_child(c)
			c.queue_free()
		info_values = {}
		for p: Array in pairs:
			var n := Label.new()
			n.text = p[0]
			n.theme_type_variation = "DimLabel"
			info_grid.add_child(n)
			var v := Label.new()
			v.name = "Value_" + str(p[0]).replace(" ", "")
			v.theme_type_variation = "HeaderLabel" if p.size() > 2 and p[2] else ""
			info_grid.add_child(v)
			info_values[p[0]] = v
	for p: Array in pairs:
		info_values[p[0]].text = str(p[1])


func _rows(items: Array) -> void:
	if items == _row_keys:
		return
	var sel := rows.get_selected_items()
	_row_keys = items.duplicate()
	rows.clear()
	for it in items:
		rows.add_item(str(it))
	if sel.size() > 0 and sel[0] < rows.item_count:
		rows.select(sel[0])


func _redraw() -> void:
	var k := str(view.get("kind", shown_kind))
	rows.visible = k == "protovision" or k == "nuclearwar"
	tune_box.visible = k == "radiotransmitter"
	text_label.text = str(view.get("text", view.get("message", ""))).strip_edges()
	text_label.visible = k != "protovision"
	match k:
		"faith":
			_info([["Faith", view.get("faith", ""), true], ["Revelation", view.get("revelation", ""), true]])
			rows.tooltip_text = ""
		"protovision":
			_info([])
			_rows(view.get("games", []))
			rows.tooltip_text = "Protovision's games"
			play_button.text = str(view.get("war", "")) if str(view.get("war", "")) != "" else "..."
		"nuclearwar":
			var names: Array = []
			for s: Dictionary in view.get("sites", []):
				names.append(str(s.get("city", "")))
			_rows(names)
			rows.tooltip_text = "Pick a city, then Simulate attack (or double-click it)"
			var nukes := int(view.get("nukes", 0))
			_info([["Missiles", "%d in flight, %d exploding" % [int(view.get("flying", 0)), int(view.get("blasts", 0))] if nukes > 0 else "none"]])
		"radiotransmitter":
			_info([["Frequency", view.get("frequency", ""), true], ["Status", view.get("status", "")]])
			if info_values.has("Status"):
				info_values["Status"].add_theme_color_override("font_color", Tokens.c("warning") if view.get("connecting", false) else Tokens.c("text_dim"))
		"voicephone":
			var st := str(view.get("status", ""))
			_info([["Calling", view.get("person", ""), true], ["Number", view.get("number", "")], ["Line", st.capitalize()]])
			if info_values.has("Line"):
				info_values["Line"].add_theme_color_override("font_color",
						Tokens.c("success") if st == "talking" or st == "connected" else (Tokens.c("text_dim") if st == "hungup" else Tokens.c("info")))
		_:
			_info([])
	_update_buttons()


func _acts() -> Array:
	return view.get("actions", [])


func _update_buttons() -> void:
	var k := str(view.get("kind", shown_kind))
	var acts := _acts()
	play_button.visible = k == "protovision"
	play_button.disabled = not acts.has("play")
	attack_button.visible = k == "nuclearwar"
	attack_button.disabled = not acts.has("attack") or rows.get_selected_items().size() == 0
	uplink_button.visible = k == "radiotransmitter"
	uplink_button.disabled = not acts.has("connect")
	for b: Button in step_buttons.values():
		b.disabled = not acts.has("tune")
	tune_button.disabled = not acts.has("tune")
	hangup_button.visible = k == "voicephone"
	hangup_button.disabled = not acts.has("hangup")
	close_button.visible = acts.has("close")
	close_button.text = "Close" if k != "nuclearwar" else "Close (end the game)"


# ---- actions (each runs the command the classic button runs) ----

func _done(r: Dictionary, text: String, moves: bool) -> void:
	if not r.get("ok", false):
		fail(r)
		return
	set_status("", text)
	if moves:
		reload()
	else:
		_read()


func close() -> void:
	var was := str(view.get("kind", shown_kind))
	_done(run("plot.close"), "Closed the %s screen." % was, true)


func play() -> void:
	_done(run("protovision.play"), "Shall we play a game?", true)


func attack() -> void:
	var sel := rows.get_selected_items()
	if shown_kind != "nuclearwar" or sel.size() == 0:
		return
	var r := run("nuclearwar.attack", {"index": sel[0]})
	_done(r, "Simulated an attack on %s." % str(r.get("result", {}).get("attacked", "")), false)


func tune_step(step: String) -> void:
	_done(run("radio.tune", {"step": step}), "", false)


func tune_to() -> void:
	var parts := freq_edit.text.strip_edges().replace(" Ghz", "").split(".")
	if parts.size() < 1 or not parts[0].is_valid_int() or (parts.size() > 1 and not parts[1].is_valid_int()):
		set_status("bad_args", "Type a frequency like 151.7")
		return
	var args := {"ghz": int(parts[0]), "mhz": int(parts[1]) if parts.size() > 1 else 0}
	var r := run("radio.tune", args)
	_done(r, "Tuned to %s." % str(r.get("result", {}).get("frequency", "")), false)


func uplink() -> void:
	_done(run("radio.connect"), "Establishing the uplink...", false)


func hangup() -> void:
	_done(run("connection.disconnect"), "Hung up.", true)


# ---- bot ----

func state() -> String:
	var k := str(view.get("kind", shown_kind))
	var out := "plot_kind=%s\nplot_text=%s\nplot_rows=%d\nclose_shown=%d\n" % [k, text_label.text.replace("\n", "\\n"), rows.item_count if rows.visible else 0, int(close_button.visible)]
	match k:
		"faith":
			out += "faith=%s\nrevelation=%s\n" % [str(view.get("faith", "")), str(view.get("revelation", ""))]
		"protovision":
			out += "games=%d\nwar_ready=%d\nplay_enabled=%d\n" % [rows.item_count, int(view.get("war_ready", false)), int(not play_button.disabled)]
		"nuclearwar":
			out += "sites=%d\nnukes=%d\nwargames_completed=%d\n" % [rows.item_count, int(view.get("nukes", 0)), int(view.get("wargames_completed", false))]
		"radiotransmitter":
			out += "frequency=%s\nradio_status=%s\nconnecting=%d\nuplink_enabled=%d\n" % [str(view.get("frequency", "")), str(view.get("status", "")),
					int(view.get("connecting", false)), int(not uplink_button.disabled)]
		"voicephone":
			out += "phone_person=%s\nphone_status=%s\nphone_ended=%d\n" % [str(view.get("person", "")), str(view.get("status", "")), int(view.get("ended", false))]
	return out


func bot(words: PackedStringArray) -> String:
	var cmd := words[0] if words.size() > 0 else ""
	var rest := " ".join(words.slice(1))
	_read()
	match cmd:
		"plot":
			var out := ""
			for key: String in view:
				if typeof(view[key]) != TYPE_ARRAY and typeof(view[key]) != TYPE_DICTIONARY:
					out += "%s=%s\n" % [key, str(view[key]).replace("\n", "\\n")]
			return out
		"close":
			return press(close_button, "close")
		"play":
			if not play_button.visible:
				return "error: play is not available on this screen\n"
			return press(play_button, "play")
		"attack":
			if not attack_button.visible or rest == "":
				return "error: attack <index|city> on the Nuclear War map\n"
			var idx := int(rest) if rest.is_valid_int() else -1
			if idx < 0:
				for i in rows.item_count:
					if rows.get_item_text(i).to_lower() == rest.to_lower():
						idx = i
			if idx < 0 or idx >= rows.item_count:
				return "error: no city '%s' on the map\n" % rest
			rows.select(idx)
			rows.item_selected.emit(idx)
			return press(attack_button, "simulate attack")
		"tune":
			if not tune_box.visible or rest == "":
				return "error: tune <up|down|bigup|bigdown|ghz.mhz> on a radio transmitter\n"
			if step_buttons.has(rest):
				return press(step_buttons[rest], rest)
			freq_edit.text = rest
			return press(tune_button, "tune")
		"uplink":
			if not uplink_button.visible:
				return "error: uplink is not available on this screen\n"
			return press(uplink_button, "establish uplink")
		"hangup":
			if not hangup_button.visible:
				return "error: hangup is not available on this screen\n"
			return press(hangup_button, "hang up")
	return "error: unknown command '%s' on this screen (plot|close|play|attack|tune|uplink|hangup)\n" % cmd
