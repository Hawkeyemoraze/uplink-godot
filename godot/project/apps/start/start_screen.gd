extends Control
## ReImagined (Godot front end): the native start screen, so a game starts without the classic
## login screen. It covers the desktop while no agent is logged in: continue a saved agent
## (session.load) or register a new one (session.new, with difficulty, background, starting city
## and the guided opening day). It fades out on session.started and back in on session.ended.
## Talks to the game only through the CoreClient (docs/reimagined/COMMANDS.md).
## When the game is lost (game.over: disavowed, gateway seized, a story ending) it first shows a
## sheet with the reason and one "Start a new agent" button, and marks that agent in Continue.
## main.gd adds it over the desktop; bot: "ui start <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")
const LOGO := "res://assets/icons/logo.png"
const FADE := 0.25

var client: Node = null

var card: PanelContainer
var tabs: TabContainer
var agents_list: ItemList
var continue_button: Button
var handle_edit: LineEdit
var password_edit: LineEdit
var confirm_edit: LineEdit
var difficulty: OptionButton
var background: OptionButton
var city: OptionButton
var opening: CheckBox
var start_button: Button
var status: Label
var over_card: PanelContainer     # the game-over sheet (instead of the login card)
var over_title: Label
var over_text: Label
var over_message: Label
var new_agent_button: Button
var game_over := {}               # the last game.over event's data while its sheet is up
var lost := {}                    # handle -> game.over data, for agents lost while the game ran

var choices := {}          # last session.list result
var shown := true          # whether the screen is up (it stays up until a session starts)
var busy := false
var _tween: Tween


func _init() -> void:
	name = "StartScreen"
	set_anchors_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP

	var scrim := ColorRect.new()
	scrim.name = "Scrim"
	scrim.color = Tokens.c("scrim")
	scrim.set_anchors_preset(Control.PRESET_FULL_RECT)
	scrim.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(scrim)

	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(center)

	card = PanelContainer.new()
	card.name = "Card"
	card.custom_minimum_size = Vector2(560, 0)
	center.add_child(card)
	_build_game_over(center)
	_style_card()

	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", Tokens.SPACE_M)
	card.add_child(box)

	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", Tokens.SPACE_M)
	head.alignment = BoxContainer.ALIGNMENT_CENTER
	if ResourceLoader.exists(LOGO):
		var logo := TextureRect.new()
		logo.texture = load(LOGO)
		logo.custom_minimum_size = Vector2(56, 56)
		logo.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		logo.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		head.add_child(logo)
	var titles := VBoxContainer.new()
	var title := Label.new()
	title.text = "Uplink"
	title.theme_type_variation = "HeaderLabel"
	titles.add_child(title)
	var sub := Label.new()
	sub.text = "Log in as an agent, or register a new one"
	sub.theme_type_variation = "DimLabel"
	titles.add_child(sub)
	head.add_child(titles)
	box.add_child(head)

	tabs = TabContainer.new()
	tabs.name = "Tabs"
	# Both tabs size the card, so switching tabs does not resize and re-centre it (s4 #22: jump).
	tabs.use_hidden_tabs_for_min_size = true
	tabs.tab_changed.connect(func(_t: int) -> void: _clear_input_error())
	box.add_child(tabs)

	# ---- continue ----
	var cont := VBoxContainer.new()
	cont.name = "Continue"
	cont.add_theme_constant_override("separation", Tokens.SPACE_S)
	agents_list = ItemList.new()
	agents_list.name = "Agents"
	agents_list.tooltip_text = "Saved agents"
	agents_list.custom_minimum_size = Vector2(0, 180)
	agents_list.size_flags_vertical = Control.SIZE_EXPAND_FILL     # fills the tab (sized by New agent)
	agents_list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	agents_list.item_activated.connect(func(_i: int) -> void: continue_selected())
	cont.add_child(agents_list)
	continue_button = Button.new()
	continue_button.name = "ContinueButton"
	continue_button.text = "Continue"
	continue_button.theme_type_variation = "AccentButton"
	continue_button.tooltip_text = "Log in as the selected agent"
	continue_button.pressed.connect(continue_selected)
	cont.add_child(continue_button)
	tabs.add_child(cont)

	# ---- new agent ----
	var nw := VBoxContainer.new()
	nw.name = "New agent"
	nw.add_theme_constant_override("separation", Tokens.SPACE_S)
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", Tokens.SPACE_M)
	grid.add_theme_constant_override("v_separation", Tokens.SPACE_S)
	handle_edit = _edit(grid, "Handle", "Your agent name (no spaces)")
	password_edit = _edit(grid, "Password", "Your password")
	password_edit.secret = true
	confirm_edit = _edit(grid, "Confirm", "The password again")
	confirm_edit.secret = true
	# A fixed field clears its stale error at once (s2 #2: "must be identical" stayed shown).
	for e: LineEdit in [handle_edit, password_edit, confirm_edit]:
		e.text_changed.connect(func(_t: String) -> void: _clear_input_error())
	difficulty = _option(grid, "Difficulty", "How hard the world pushes back")
	background = _option(grid, "Background", "Your starting background: a tool, some money and a storyline")
	city = _option(grid, "Gateway city", "Where your gateway is")
	nw.add_child(grid)
	opening = CheckBox.new()
	opening.name = "Opening"
	opening.text = "Guided opening day (four first contracts from Uplink)"
	opening.tooltip_text = "Uplink mails you a short chain of training contracts"
	opening.button_pressed = true
	nw.add_child(opening)
	start_button = Button.new()
	start_button.name = "StartButton"
	start_button.text = "Register and start"
	start_button.theme_type_variation = "AccentButton"
	start_button.tooltip_text = "Build a new world and register the agent"
	start_button.pressed.connect(start_new)
	nw.add_child(start_button)
	tabs.add_child(nw)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(status)
	_set_status("", "")


func _build_game_over(center: Control) -> void:
	over_card = PanelContainer.new()
	over_card.name = "GameOver"
	over_card.custom_minimum_size = Vector2(520, 0)
	over_card.visible = false
	center.add_child(over_card)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", Tokens.SPACE_M)
	over_card.add_child(box)
	over_title = Label.new()
	over_title.name = "Title"
	over_title.theme_type_variation = "HeaderLabel"
	over_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(over_title)
	over_text = Label.new()
	over_text.name = "Reason"
	over_text.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	over_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(over_text)
	over_message = Label.new()
	over_message.name = "Message"
	over_message.theme_type_variation = "DimLabel"
	over_message.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(over_message)
	new_agent_button = Button.new()
	new_agent_button.name = "NewAgentButton"
	new_agent_button.text = "Start a new agent"
	new_agent_button.theme_type_variation = "AccentButton"
	new_agent_button.tooltip_text = "Register a new agent in a new world"
	new_agent_button.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	new_agent_button.custom_minimum_size = Vector2(220, 0)
	new_agent_button.pressed.connect(start_new_agent)
	box.add_child(new_agent_button)


## The game is lost: the sheet replaces the login card until "Start a new agent".
func show_game_over(data: Dictionary) -> void:
	game_over = data
	var h := str(data.get("handle", ""))
	if h != "":
		lost[h] = data
	over_title.text = str(data.get("title", "Game over"))
	over_title.add_theme_color_override("font_color", Tokens.c("danger"))
	over_text.text = str(data.get("text", "")).strip_edges()
	over_text.visible = over_text.text != ""
	over_message.text = str(data.get("message", "")).strip_edges()
	over_message.visible = over_message.text != ""
	over_card.visible = true
	card.visible = false
	_style_card()


## "Start a new agent": the login card on its New agent tab.
func start_new_agent() -> void:
	game_over = {}
	over_card.visible = false
	card.visible = true
	tabs.current_tab = 1
	if lost.has(handle_edit.text.strip_edges()):
		handle_edit.text = ""         # that handle is taken by the lost agent
	if handle_edit.is_inside_tree():
		handle_edit.grab_focus()


## The card follows the active palette (light or dark, set in Settings); re-applied each time it shows.
func _style_card() -> void:
	_style_card_of(over_card)
	var sb := StyleBoxFlat.new()
	sb.bg_color = Tokens.window_bg()
	sb.bg_color.a = 1.0      # solid, like a window body: the game behind must not show through
	sb.border_color = Tokens.c("border_strong")
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(Tokens.RADIUS_WINDOW)
	sb.shadow_color = Tokens.shadow()
	sb.shadow_size = 24
	sb.set_content_margin_all(Tokens.SPACE_XL)
	card.add_theme_stylebox_override("panel", sb)


func _style_card_of(c: PanelContainer) -> void:
	if c == null:
		return
	var sb := StyleBoxFlat.new()
	sb.bg_color = Tokens.c("surface_raised")     # nearly opaque: the reason must read over anything
	sb.border_color = Tokens.c("danger")
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(Tokens.RADIUS_WINDOW)
	sb.shadow_color = Tokens.shadow()
	sb.shadow_size = 24
	sb.set_content_margin_all(Tokens.SPACE_XL)
	c.add_theme_stylebox_override("panel", sb)


func _edit(grid: GridContainer, label: String, tip: String) -> LineEdit:
	var l := Label.new()
	l.text = label
	l.theme_type_variation = "DimLabel"
	grid.add_child(l)
	var e := LineEdit.new()
	e.name = label.replace(" ", "")
	e.tooltip_text = tip
	e.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	grid.add_child(e)
	return e


func _option(grid: GridContainer, label: String, tip: String) -> OptionButton:
	var l := Label.new()
	l.text = label
	l.theme_type_variation = "DimLabel"
	grid.add_child(l)
	var o := OptionButton.new()
	o.name = label.replace(" ", "")
	o.tooltip_text = tip
	o.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	grid.add_child(o)
	return o


## Attach to a CoreClient and show or hide by whether a session is running.
func open(core_client: Node) -> void:
	if client != null and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)
	client = core_client
	if client != null:
		client.event.connect(_on_event)
	refresh()
	_set_shown(not bool(choices.get("running", false)), false)


func _exit_tree() -> void:
	if client != null and is_instance_valid(client) and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)


func _on_event(ev: Dictionary) -> void:
	match str(ev.get("type", "")):
		"session.started":
			# the classic first run starts a game for the unregistered "NEWAGENT": not a log in
			refresh()
			if bool(choices.get("running", false)):
				_set_shown(false, true)
				game_over = {}          # a new session: the next time the card shows, it is the login card
				over_card.visible = false
				card.visible = true
		"game.over":
			show_game_over(ev.get("data", {}))
		"session.ended":
			refresh()
			_set_shown(true, true)


## Re-reads the saved agents and the registration choices.
func refresh() -> void:
	choices = client.result("session.list") if client != null else {}
	var keep := _selected_agent()
	agents_list.clear()
	for h: Variant in choices.get("agents", []):
		var d: Dictionary = lost.get(str(h), {})
		var mark := ""
		if not d.is_empty():
			mark = "   (%s%s)" % [str(d.get("reason", "lost")).replace("_", " "),
				", resumes from the last save" if d.get("soft", false) else ""]
		agents_list.add_item(str(h) + mark)
		agents_list.set_item_metadata(agents_list.item_count - 1, str(h))
		if not d.is_empty():
			agents_list.set_item_custom_fg_color(agents_list.item_count - 1, Tokens.c("danger"))
			agents_list.set_item_tooltip(agents_list.item_count - 1, str(d.get("text", "")).strip_edges())
		if str(h) == keep:
			agents_list.select(agents_list.item_count - 1)
	if agents_list.get_selected_items().is_empty() and agents_list.item_count > 0:
		agents_list.select(0)
	if agents_list.item_count == 0:
		tabs.current_tab = 1      # nobody to continue: start on New agent
	_fill(difficulty, choices.get("difficulties", []), "agent")
	_fill(background, ["none"] + Array(choices.get("backgrounds", [])), "none")
	_fill(city, ["default"] + Array(choices.get("cities", [])), "default")
	_update_buttons()


func _fill(o: OptionButton, items: Array, dflt: String) -> void:
	var keep := o.get_item_text(o.selected) if o.selected >= 0 else dflt
	o.clear()
	for it: Variant in items:
		o.add_item(str(it))
		if str(it) == keep:
			o.select(o.item_count - 1)
	if o.selected < 0 and o.item_count > 0:
		o.select(0)


func _selected_agent() -> String:
	var sel := agents_list.get_selected_items()
	return str(agents_list.get_item_metadata(sel[0])) if not sel.is_empty() else ""


func _update_buttons() -> void:
	continue_button.disabled = busy or _selected_agent() == ""
	start_button.disabled = busy


func continue_selected() -> void:
	var h := _selected_agent()
	if h == "" or busy:
		return
	_run("session.load", {"handle": h}, "Loading %s..." % h)


func start_new() -> void:
	if busy:
		return
	if password_edit.text != confirm_edit.text:
		_set_status("mismatch", "The two passwords must be identical")
		return
	var args := {"handle": handle_edit.text.strip_edges(), "password": password_edit.text, "opening": opening.button_pressed}
	if difficulty.selected >= 0:
		args["difficulty"] = difficulty.get_item_text(difficulty.selected)
	if background.selected > 0:
		args["background"] = background.get_item_text(background.selected)
	if city.selected > 0:
		args["city"] = city.get_item_text(city.selected)
	_run("session.new", args, "Building the world for %s..." % args["handle"])


func _run(cmd: String, args: Dictionary, wait_text: String) -> void:
	if client == null:
		_set_status("no_core", "The game is not running")
		return
	busy = true
	_update_buttons()
	_set_status("", wait_text)
	var r: Dictionary = client.run(cmd, args)
	busy = false
	if r.get("ok", false):
		_set_status("", "")
		password_edit.text = ""
		confirm_edit.text = ""
		_set_shown(false, true)
	else:
		var err: Dictionary = r.get("error", {})
		_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))
	_update_buttons()


func _set_shown(on: bool, animate: bool) -> void:
	shown = on
	if _tween != null:
		_tween.kill()
	mouse_filter = Control.MOUSE_FILTER_STOP if on else Control.MOUSE_FILTER_IGNORE
	if on:
		_style_card()
		visible = true
	var c: Control = over_card if over_card.visible else card
	if not animate or not is_inside_tree():
		modulate.a = 1.0 if on else 0.0
		visible = on
		c.scale = Vector2.ONE
		return
	c.pivot_offset = c.size / 2.0
	_tween = create_tween().set_parallel(true).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	_tween.tween_property(self, "modulate:a", 1.0 if on else 0.0, FADE)
	_tween.tween_property(c, "scale", Vector2.ONE if on else Vector2(0.96, 0.96), FADE)
	if not on:
		_tween.chain().tween_callback(func() -> void: visible = false)


## Clears a shown error once the player edits the form or switches tab: it was about the old input.
func _clear_input_error() -> void:
	var code := str(status.get_meta("code", ""))
	if code != "" and code != "no_core":
		_set_status("", "")


func _set_status(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


## Bot: state | agents | choices | select <n> | continue | new <handle> <password>
##      [difficulty=<id>] [background=<id>] [city=<name_with_underscores>] [opening=0|1] | refresh
## "continue" and "new" press the buttons; the outcome is in "state" (shown, code, status).
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			return "shown=%d\nvisible=%d\nagents=%d\nselected=%s\nbusy=%d\ncode=%s\nstatus=%s\ngame_over=%s\nlogin_card=%d\ntab=%s\n" % [
				int(shown), int(visible), agents_list.item_count, _selected_agent(), int(busy),
				str(status.get_meta("code", "")), status.text, str(game_over.get("reason", "")),
				int(card.visible), tabs.get_tab_title(tabs.current_tab)]
		"agents":
			var out := ""
			for i in agents_list.item_count:
				out += agents_list.get_item_text(i) + "\n"
			return out
		"gameover":
			if game_over.is_empty():
				return "error: no game over sheet\n"
			return "reason=%s\ntitle=%s\ntext=%s\nmessage=%s\nbutton=%s\n" % [str(game_over.get("reason", "")),
				over_title.text, over_text.text.replace("\n", " | "), over_message.text.replace("\n", " | "), new_agent_button.text]
		"newagent":
			if not over_card.visible:
				return "error: no game over sheet\n"
			new_agent_button.pressed.emit()
			return bot("state")
		"choices":
			return "difficulties=%s\nbackgrounds=%s\ncities=%d\n" % [",".join(PackedStringArray(choices.get("difficulties", []))),
				",".join(PackedStringArray(choices.get("backgrounds", []))), choices.get("cities", []).size()]
		"select":
			var n := int(words[1]) if words.size() > 1 else 0
			if n < 0 or n >= agents_list.item_count:
				return "error: no agent %d\n" % n
			agents_list.select(n)
			agents_list.item_selected.emit(n)
			return "selected=%s\n" % _selected_agent()
		"continue":
			if continue_button.disabled:
				return "error: continue disabled\n"
			continue_button.pressed.emit()
			return bot("state")
		"new":
			if words.size() < 3:
				return "error: usage new <handle> <password> [difficulty=..] [background=..] [city=..] [opening=0|1]\n"
			handle_edit.text = words[1]
			password_edit.text = words[2]
			confirm_edit.text = words[2]
			for w in words.slice(3):
				var kv := w.split("=", true, 1)
				if kv.size() != 2:
					return "error: bad option '%s'\n" % w
				match kv[0]:
					"difficulty":
						if not _pick(difficulty, kv[1]):
							return "error: unknown difficulty %s\n" % kv[1]
					"background":
						if not _pick(background, kv[1]):
							return "error: unknown background %s\n" % kv[1]
					"city":
						if not _pick(city, kv[1].replace("_", " ")):
							return "error: unknown city %s\n" % kv[1]
					"opening":
						opening.button_pressed = kv[1] == "1"
					_:
						return "error: unknown option %s\n" % kv[0]
			start_button.pressed.emit()
			return bot("state")
		"refresh":
			refresh()
			return bot("state")
	return "error: unknown start command '%s' (state|agents|choices|select|continue|new|refresh|gameover|newagent)\n" % cmd


func _pick(o: OptionButton, text: String) -> bool:
	for i in o.item_count:
		if o.get_item_text(i).to_lower() == text.to_lower():
			o.select(i)
			return true
	return false
