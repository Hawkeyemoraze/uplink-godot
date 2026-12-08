extends VBoxContainer
## ReImagined (Godot front end): the Browser app (apps.json id "browser"), the connected
## computer's screens. Shows the screen the core has open (remote.screen) and offers what that
## screen does: log in on user ID and password screens (remote.login), pick a menu option
## (remote.options / remote.menu), list files (remote.files) or access logs (remote.logs), and
## Back for screens with a Close/Continue button (remote.back). Record databases: search
## (record.search), read and change a record (record.view / record.set / record.criminal) and step
## through the records screen (records.list / record.goto). Links screens (InterNIC, a company's
## links, and your own links while disconnected): filter, add to your links, delete your own
## (remote.links / link.add / link.delete). High-security gates (highsec.*): the systems to pass,
## the elliptic-curve cypher (cypher.*, Decypher), the voice print (voice.*, Voice_Analyser) and
## Security v2 puzzles (puzzle.*, crackers). Talks to the game only through the
## CoreClient (docs/reimagined/COMMANDS.md). Bot: "ui app browser <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null

var address: Label
var title_label: Label
var subtitle_label: Label
var back_button: Button
var refresh_button: Button
var message_label: Label      # a message screen's text
var continue_button: Button   # a message screen's own button (Continue, OK, ...), same as Back
var login_box: GridContainer
var user_edit: LineEdit
var password_edit: LineEdit
var login_button: Button
var crack_button: Button
var cracking_pid := -1          # a cracker aimed at this login screen (tool.run login:true), -1 when none
var list: ItemList
var open_button: Button
var status: Label
# record databases
var search_box: HBoxContainer
var search_edit: LineEdit
var search_button: Button
var record_box: VBoxContainer
var record_name: Label
var record_info: Label
var record_grid: GridContainer
var field_edits := {}        # field -> TextEdit (record fields can hold several lines)
var record_buttons: HBoxContainer
var commit_button: Button
var prev_button: Button
var next_button: Button
var criminal_box: HBoxContainer
var conviction_edit: LineEdit
var add_conviction_button: Button
var clear_history_button: Button
var arrest_button: Button
var record := {}             # record.view
# links screens
var links_box: HBoxContainer
var filter_edit: LineEdit
var filter_button: Button
var link_button: Button      # Add to my links / Delete link
var links_type := ""         # remote.links type: all, local, player
# high-security gates
var gate_box: VBoxContainer   # cypher / voice print / puzzle panel
var gate_info: Label
var gate_bar: ProgressBar
var gate_tools: HBoxContainer # one button per tool that works here (Decypher, Voice_Analyser Play, crackers)
var proceed_button: Button    # the gate's or the screen's Proceed / Access
var cancel_button: Button     # a puzzle's Cancel
var gate := {}                # highsec.systems, cypher.view, voice.view or puzzle.view
var gate_kind := ""           # highsecurity, cypher, voice, puzzle
var contact_wanted := {}      # the contract (employer, description, pay) the Uplink app's Contact asked about
var _following := false
var board_box: VBoxContainer  # a Security v2 puzzle's board: lights-out cells or progression registers + choices
var board_info: Label
var board_key := ""           # the board last drawn (rebuilt only when it changes, so a click is never lost)

# screens drawn by panel scripts (apps/browser/panels/*_panel.gd, see panels/README.md)
var panels := {}             # kind -> panel Control
var panel: Control = null    # the panel shown for this screen, null when none
var overlays: Array = []     # panels with wants_screen(): shown above any screen while they want it (the LAN view)
var overlay: Control = null  # the overlay shown now, null when none

var screen := {}            # remote.screen
var rows: Array = []        # menu options, files or logs as listed
var refreshes := 0
var _shown_key := ""
var _cut_code := ""      # "traced" or "cut"
var _cut_text := ""      # why the last link was cut by the remote end (connection.lost), until the next link


func _init() -> void:
	name = "BrowserApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var bar := HBoxContainer.new()
	bar.add_theme_constant_override("separation", Tokens.SPACE_S)
	back_button = _button("Back", "Press the screen's Close or Continue button", go_back)
	bar.add_child(back_button)
	address = Label.new()
	address.name = "Address"
	address.clip_text = true
	address.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bar.add_child(address)
	refresh_button = _button("Refresh", "Read the screen again", refresh)
	bar.add_child(refresh_button)
	add_child(bar)

	title_label = Label.new()
	title_label.name = "ScreenTitle"
	title_label.theme_type_variation = "HeaderLabel"
	title_label.clip_text = true
	add_child(title_label)
	subtitle_label = Label.new()
	subtitle_label.name = "ScreenSubtitle"
	subtitle_label.theme_type_variation = "DimLabel"
	subtitle_label.clip_text = true
	add_child(subtitle_label)

	message_label = Label.new()
	message_label.name = "Message"
	message_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	message_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	add_child(message_label)
	continue_button = _button("Continue", "Go on to the next screen", go_back)
	continue_button.name = "Continue"
	continue_button.theme_type_variation = "AccentButton"
	continue_button.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	add_child(continue_button)

	login_box = GridContainer.new()
	login_box.name = "Login"
	login_box.columns = 2
	login_box.add_theme_constant_override("h_separation", Tokens.SPACE_M)
	login_box.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
	var ul := Label.new()
	ul.text = "Name"
	ul.theme_type_variation = "DimLabel"
	login_box.add_child(ul)
	user_edit = LineEdit.new()
	user_edit.name = "User"
	user_edit.tooltip_text = "User name"
	user_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	login_box.add_child(user_edit)
	var pl := Label.new()
	pl.text = "Password"
	pl.theme_type_variation = "DimLabel"
	login_box.add_child(pl)
	password_edit = LineEdit.new()
	password_edit.name = "Password"
	password_edit.secret = true
	password_edit.tooltip_text = "Password or code"
	password_edit.text_submitted.connect(func(_t: String) -> void: log_in())
	login_box.add_child(password_edit)
	login_box.add_child(Control.new())
	login_button = _button("Log in", "Log in with the name and password", log_in)
	login_button.name = "LogIn"
	var login_row := HBoxContainer.new()
	login_row.add_theme_constant_override("separation", Tokens.SPACE_S)
	login_row.add_child(login_button)
	crack_button = _button("Crack", "Run your Password Breaker (or Dictionary Hacker) on this login", crack)
	crack_button.name = "Crack"
	login_row.add_child(crack_button)
	login_box.add_child(login_row)
	add_child(login_box)

	list = ItemList.new()
	list.name = "Rows"
	list.tooltip_text = "What the screen lists; double-click a menu option to open it"
	list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	list.item_activated.connect(func(i: int) -> void: open_option(i))
	add_child(list)
	open_button = _button("Open", "Open the selected menu option", func() -> void:
		var sel := list.get_selected_items()
		if sel.size() > 0:
			open_option(sel[0]))
	add_child(open_button)

	_build_records()
	_build_links()
	_build_gate()
	_build_panels()
	# the list sits after the search and record panels, the Open / link buttons after it
	move_child(list, get_child_count() - 1)
	move_child(open_button, get_child_count() - 1)
	move_child(link_button, get_child_count() - 1)
	move_child(gate_box, get_child_count() - 1)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.clip_text = true
	add_child(status)
	_set_status("", "")


## Loads every apps/browser/panels/*_panel.gd: each draws the screen kinds its kinds() names.
func _build_panels() -> void:
	var dir := "res://apps/browser/panels/"
	var files := DirAccess.get_files_at(dir)
	files.sort()
	for f in files:
		f = f.trim_suffix(".remap")
		if not f.ends_with("_panel.gd"):
			continue
		var script: GDScript = load(dir + f)
		if script == null:
			continue
		var p: Control = script.new()
		p.visible = false
		p.size_flags_vertical = Control.SIZE_EXPAND_FILL
		add_child(p)
		if p.has_method("setup"):
			p.setup(self)
		if p.has_method("wants_screen"):
			overlays.append(p)
			move_child(p, subtitle_label.get_index() + 1)   # over the system's own screen, as the classic view sits
			continue
		for k: String in p.kinds():
			panels[k] = p


func _build_records() -> void:
	search_box = HBoxContainer.new()
	search_box.name = "Search"
	search_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	search_edit = LineEdit.new()
	search_edit.name = "SearchName"
	search_edit.placeholder_text = "Full name, e.g. Simon Cowell"
	search_edit.tooltip_text = "The name of the person to look up"
	search_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	search_edit.text_submitted.connect(func(_t: String) -> void: search())
	search_box.add_child(search_edit)
	search_button = _button("Search", "Look the name up in this database", search)
	search_button.theme_type_variation = "AccentButton"
	search_box.add_child(search_button)
	add_child(search_box)

	record_box = VBoxContainer.new()
	record_box.name = "Record"
	record_box.add_theme_constant_override("separation", Tokens.SPACE_XS)
	record_name = Label.new()
	record_name.name = "RecordName"
	record_name.theme_type_variation = "HeaderLabel"
	record_name.clip_text = true
	record_box.add_child(record_name)
	record_info = Label.new()
	record_info.name = "RecordInfo"
	record_info.theme_type_variation = "DimLabel"
	record_box.add_child(record_info)
	record_grid = GridContainer.new()
	record_grid.name = "Fields"
	record_grid.columns = 2
	record_grid.add_theme_constant_override("h_separation", Tokens.SPACE_M)
	record_grid.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
	record_box.add_child(record_grid)
	record_buttons = HBoxContainer.new()
	record_buttons.add_theme_constant_override("separation", Tokens.SPACE_S)
	prev_button = _button("Previous", "Show the record before this one", func() -> void: goto_record(int(record.get("index", 0)) - 1))
	record_buttons.add_child(prev_button)
	next_button = _button("Next", "Show the record after this one", func() -> void: goto_record(int(record.get("index", -1)) + 1))
	record_buttons.add_child(next_button)
	var gap := Control.new()
	gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	record_buttons.add_child(gap)
	commit_button = _button("Save changes", "Write the changed fields into the record (as the screen's Commit does)", commit)
	commit_button.name = "Commit"
	commit_button.theme_type_variation = "AccentButton"
	record_buttons.add_child(commit_button)
	record_box.add_child(record_buttons)
	criminal_box = HBoxContainer.new()
	criminal_box.name = "Criminal"
	criminal_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	conviction_edit = LineEdit.new()
	conviction_edit.name = "Conviction"
	conviction_edit.placeholder_text = "New conviction"
	conviction_edit.tooltip_text = "The conviction to add to this criminal record"
	conviction_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	criminal_box.add_child(conviction_edit)
	add_conviction_button = _button("Add conviction", "Add the conviction to the record", func() -> void: criminal("add"))
	criminal_box.add_child(add_conviction_button)
	clear_history_button = _button("Clear history", "Wipe the record's convictions", func() -> void: criminal("clear"))
	criminal_box.add_child(clear_history_button)
	arrest_button = _button("Arrest", "Authorise this person's arrest", func() -> void: criminal("arrest"))
	criminal_box.add_child(arrest_button)
	record_box.add_child(criminal_box)
	add_child(record_box)


func _build_gate() -> void:
	gate_box = VBoxContainer.new()
	gate_box.name = "Gate"
	gate_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	gate_info = Label.new()
	gate_info.name = "GateInfo"
	gate_info.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	gate_box.add_child(gate_info)
	gate_bar = ProgressBar.new()
	gate_bar.name = "GateProgress"
	gate_bar.min_value = 0
	gate_bar.max_value = 100
	gate_box.add_child(gate_bar)
	board_info = Label.new()
	board_info.name = "BoardInfo"
	board_info.add_theme_color_override("font_color", Tokens.c("text_dim"))
	gate_box.add_child(board_info)
	board_box = VBoxContainer.new()
	board_box.name = "Board"
	board_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	gate_box.add_child(board_box)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", Tokens.SPACE_S)
	gate_tools = HBoxContainer.new()
	gate_tools.name = "GateTools"
	gate_tools.add_theme_constant_override("separation", Tokens.SPACE_S)
	row.add_child(gate_tools)
	var gap := Control.new()
	gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(gap)
	cancel_button = _button("Cancel", "Leave without passing, back to the gate", func() -> void: _gate_action("puzzle.cancel", {}))
	row.add_child(cancel_button)
	proceed_button = _button("Proceed", "Go on once this is passed", proceed)
	proceed_button.theme_type_variation = "AccentButton"
	row.add_child(proceed_button)
	gate_box.add_child(row)
	add_child(gate_box)


func _build_links() -> void:
	links_box = HBoxContainer.new()
	links_box.name = "Links"
	links_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	filter_edit = LineEdit.new()
	filter_edit.name = "Filter"
	filter_edit.placeholder_text = "Filter by name"
	filter_edit.tooltip_text = "Show only the links whose name contains this"
	filter_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	filter_edit.text_submitted.connect(func(_t: String) -> void: apply_filter())
	links_box.add_child(filter_edit)
	filter_button = _button("Filter", "Filter the list", apply_filter)
	links_box.add_child(filter_button)
	add_child(links_box)
	link_button = _button("Add to my links", "Add the selected computer to your links", link_action)
	link_button.name = "LinkAction"
	link_button.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	add_child(link_button)


func _button(text: String, tip: String, fn: Callable) -> Button:
	var b := Button.new()
	b.name = text
	b.text = text
	b.tooltip_text = tip
	b.pressed.connect(fn)
	return b


func shell_ready(desk: Control) -> void:
	desktop = desk
	open(desk.client)


func open(core_client: Node) -> void:
	if client != null and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)
	client = core_client
	if client != null:
		client.event.connect(_on_event)
	refresh()


func _exit_tree() -> void:
	if client != null and is_instance_valid(client) and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)


func _on_event(ev: Dictionary) -> void:
	var t := str(ev.get("type", ""))
	var data: Dictionary = ev.get("data", {})
	if t == "connection.lost":
		var comp := str(data.get("computer", data.get("ip", "")))
		if str(data.get("reason", "")) == "traced":
			_cut_code = "traced"
			_cut_text = "Traced: %s traced you back to your gateway and cut the connection." % comp
		else:
			_cut_code = "cut"
			_cut_text = "%s cut the connection: the remote host disconnected you." % comp
		_set_status(_cut_code, _cut_text)
	elif t == "connection.changed" and data.get("connected", false):
		_cut_text = ""
	if t == "tool.ended":
		_cracker_ended(data)
	if t.begins_with("connection.") or t.begins_with("session.") or t.begins_with("tool.") or t == "record.found":
		refresh()


## Screens change without events (the classic view, timers): follow the core's screen.
func _process(_delta: float) -> void:
	if client == null or Engine.get_process_frames() % 20 != 0:
		return
	var r := _run("remote.screen")
	var s: Dictionary = r["result"] if r.get("ok", false) else {}
	if _key(s) != _shown_key:
		refresh()
	elif _is_record(kind()) and record.get("searching", false):
		_show_record()          # a search steps through the records over game time
	elif gate_box.visible:
		_show_gate()            # Decypher, the voice analysis and puzzles move over game time


func _run(cmd: String, args: Dictionary = {}) -> Dictionary:
	if client == null:
		return {"ok": false, "error": {"code": "no_core", "message": "no core"}}
	return client.run(cmd, args)


func _key(s: Dictionary) -> String:
	return "%s|%s|%s" % [str(s.get("ip", "")), str(s.get("screen", "")), str(s.get("connected", ""))]


func kind() -> String:
	if not screen.get("connected", false):
		return "own_links" if str(screen.get("kind", "")) == "links" else "not_connected"
	return str(screen.get("kind", ""))


func _is_record(k: String) -> bool:
	return k == "record" or k == "academic" or k == "criminal" or k == "socsec"


func _is_links(k: String) -> bool:
	return k == "links" or k == "own_links"


func refresh() -> void:
	refreshes += 1
	var r := _run("remote.screen")
	var was_ip := str(screen.get("ip", ""))
	var was_connected: bool = screen.get("connected", false)
	screen = r["result"] if r.get("ok", false) else {}
	if str(screen.get("ip", "")) != was_ip:
		# another computer: a name and password typed (or cracked) for the last one do not belong here
		user_edit.text = ""
		password_edit.text = ""
	if str(screen.get("ip", "")) != was_ip or screen.get("connected", false) != was_connected:
		# nor do the last computer's crack result, errors or "Logged in"; a cut link says why
		if not screen.get("connected", false) and _cut_text != "":
			_set_status(_cut_code, _cut_text)
		else:
			_set_status("", "")
	_shown_key = _key(screen)
	rows = []
	list.clear()
	var k := kind()
	if k == "not_connected":
		address.text = "Not connected"
		title_label.text = "No connection"
		subtitle_label.text = "Connect from the Connection app or the world map"
	elif k == "own_links":
		address.text = "Not connected"
		title_label.text = "Your links"
		subtitle_label.text = "Computers you know about"
	else:
		address.text = "%s   %s" % [str(screen.get("computer", "")), str(screen.get("ip", ""))]
		title_label.text = str(screen.get("title", ""))
		subtitle_label.text = str(screen.get("subtitle", ""))
	match k:
		"menu":
			var o := _run("remote.options")
			if o.get("ok", false):
				rows = o["result"].get("options", [])
			for opt: Dictionary in rows:
				list.add_item(str(opt.get("caption", "")))
				var i := list.item_count - 1
				if not opt.get("allowed", true):
					list.set_item_custom_fg_color(i, Tokens.c("text_disabled"))
					list.set_item_tooltip(i, "Needs security level %d" % int(opt.get("security", 0)))
		"fileserver":
			var f := _run("remote.files")
			if f.get("ok", false):
				for row: Dictionary in f["result"].get("rows", []):
					if row.has("title"):
						rows.append(row)
						list.add_item("%s   %s%s   %d Gq" % [str(row["title"]), "v%s " % str(row.get("version", "")) if str(row.get("type", "")) == "program" else "",
								"(encrypted)" if int(row.get("encrypted", 0)) > 0 else "", int(row.get("size", 0))])
		"log":
			var l := _run("remote.logs")
			if l.get("ok", false):
				rows = l["result"].get("logs", [])
			for log: Dictionary in rows:
				list.add_item("%s   %s   %s" % [str(log.get("date", "")), str(log.get("from_ip", "")), str(log.get("text", ""))])
				if int(log.get("suspicious", 0)) > 0:
					list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("warning"))
		"links", "own_links":
			_show_links(_run("remote.links"))
		"highsecurity":
			var hs := _run("highsec.systems")
			gate = hs["result"] if hs.get("ok", false) else {}
			rows = gate.get("systems", [])
			for sy: Dictionary in rows:
				list.add_item("%s   %s" % [str(sy.get("name", "")), "Passed" if sy.get("passed", false) else "Locked"])
				if sy.get("passed", false):
					list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("success"))
		"record":
			var rl := _run("records.list")
			if rl.get("ok", false):
				rows = rl["result"].get("items", [])
			for it: Dictionary in rows:
				list.add_item(str(it.get("name", "")))
	message_label.visible = k == "message"
	message_label.text = str(screen.get("text", "")).strip_edges()
	continue_button.visible = k == "message" and str(screen.get("button", "")) != ""
	continue_button.text = str(screen.get("button", "")).strip_edges() if continue_button.visible else "Continue"
	login_box.visible = k == "userid" or k == "password"
	user_edit.visible = k == "userid"
	login_box.get_child(0).visible = k == "userid"
	search_box.visible = k == "dialog" and screen.get("search", false)
	if not search_box.visible:
		search_edit.text = ""
	record_box.visible = _is_record(k)
	if record_box.visible:
		_show_record()
	else:
		record = {}
	links_box.visible = _is_links(k)
	link_button.visible = _is_links(k)
	if not links_box.visible:
		filter_edit.text = ""
	gate_kind = "highsecurity" if k == "highsecurity" else ("cypher" if k == "cypher" else ("voice" if k == "voiceanalysis" else ""))
	if gate_kind == "" and k == "reimagined" and _run("puzzle.view").get("ok", false):
		gate_kind = "puzzle"
	gate_box.visible = gate_kind != ""
	if gate_box.visible:
		_show_gate()
	elif k != "highsecurity":
		gate = {}
	var was := panel
	panel = panels.get(k, null)
	for p: Control in panels.values():
		if p != panel:
			p.visible = false
	if panel != null:
		panel.visible = true
		panel.show_screen(screen, panel != was)
	var was_overlay := overlay
	overlay = null
	for o: Control in overlays:
		if overlay == null and k != "not_connected" and o.wants_screen(screen):
			overlay = o
		else:
			o.visible = false
	if overlay != null:
		overlay.visible = true
		overlay.show_screen(screen, overlay != was_overlay)
	list.visible = k == "menu" or k == "fileserver" or k == "log" or k == "record" or _is_links(k) or k == "highsecurity"
	list.tooltip_text = "Double-click a record to show it" if k == "record" else \
			("Computers on this links screen" if _is_links(k) else "What the screen lists; double-click a menu option to open it")
	open_button.visible = k == "menu" or k == "highsecurity"
	_update_buttons()
	_follow_contact()


## The Uplink app's Contact employer: once on Uplink Internal Services (after the agent logs in), open the
## mission list and press the board's Contact on that contract, as a player would.
func contact_contract(want: Dictionary) -> void:
	contact_wanted = want
	_set_status("", "Log in to Uplink Internal Services: the mission board opens the employer's conference.")
	refresh()


func _follow_contact() -> void:
	if contact_wanted.is_empty() or _following or not str(screen.get("computer", "")).contains("Uplink Internal Services"):
		return
	_following = true
	for step in 3:
		var k := kind()
		if k == "bbs":
			var want := contact_wanted
			contact_wanted = {}
			var index := -1
			for it: Dictionary in _run("bbs.view").get("result", {}).get("items", []):
				if str(it.get("employer", "")) == str(want.get("employer", "")) and str(it.get("description", "")) == str(want.get("description", "")) \
						and int(it.get("pay", 0)) == int(want.get("pay", 0)):
					index = int(it.get("index", -1))
			var r := _run("bbs.contact", {"index": index}) if index >= 0 else \
					{"ok": false, "error": {"code": "gone", "message": "That contract is no longer on this board."}}
			if r.get("ok", false):
				_set_status("", "Connected to the employer.")
			else:
				_fail(r)
			refresh()
			break
		if k != "menu":
			break
		var opt := -1
		for i in rows.size():
			if str(rows[i].get("caption", "")).to_lower() == "mission list" and rows[i].get("allowed", true):
				opt = i
		if opt < 0:
			break
		open_option(opt)
	_following = false


## A high-security gate, the cypher, the voice print or a puzzle: what it needs and the tools for it.
func _show_gate() -> void:
	for c in gate_tools.get_children():
		c.queue_free()
	gate_bar.visible = false
	cancel_button.visible = false
	proceed_button.visible = true
	proceed_button.text = "Proceed"
	if gate_kind != "puzzle":
		_show_board({}, "")
	match gate_kind:
		"highsecurity":
			var n := int(gate.get("passed", 0))
			gate_info.text = "Pass every system to get in (%d of %d passed). Select one and press Open." % [n, rows.size()]
			gate_bar.visible = true
			gate_bar.value = 100.0 * n / rows.size() if rows.size() > 0 else 0.0
		"cypher":
			var r := _run("cypher.view")
			gate = r["result"] if r.get("ok", false) else {}
			gate_info.text = "Elliptic-curve cypher: %d of %d characters locked. Decypher locks them over time." % [int(gate.get("locked", 0)), int(gate.get("total", 0))]
			gate_bar.visible = true
			gate_bar.value = float(gate.get("percent", 0))
			_tool_button("Run Decypher", "Decypher", {"title": "Decypher", "screen": true})
		"voice":
			var r := _run("voice.view")
			gate = r["result"] if r.get("ok", false) else {}
			var st := str(gate.get("status", "none"))
			gate_info.text = {"none": "Voice print: play a recording of the administrator's voice (Voice_Analyser).",
					"listening": "Listening...", "analysing": "Analysing the voice...", "passed": "Voice print accepted.",
					"failed": "Voice print rejected: that is not the administrator."}.get(st, "Voice print: " + st)
			proceed_button.text = "Access"
			var pid := _task_pid("Voice_Analyser")
			if pid >= 0:
				_tool_button("Play recording", "", {"pid": pid})
		"puzzle":
			var r := _run("puzzle.view")
			gate = r["result"] if r.get("ok", false) else {}
			var help: Array = gate.get("help", [])
			gate_info.text = "%s (%s, %s)%s%s" % [str(gate.get("name", "Security system")), str(gate.get("kind", "")), str(gate.get("state", "")),
					"\n" + str(gate.get("status", "")) if str(gate.get("status", "")) != "" else "",
					"\n" + " ".join(PackedStringArray(help.map(func(x: Variant) -> String: return str(x)))) if not help.is_empty() else ""]
			for t: Variant in gate.get("software", []):
				_tool_button("Run " + str(t).replace("_", " "), str(t), {"title": str(t), "screen": true})
			cancel_button.visible = gate.get("can_cancel", false)
			proceed_button.visible = str(gate.get("state", "")) == "offline"
			_show_board(gate.get("board", {}) if str(gate.get("state", "")) == "playing" else {}, str(gate.get("kind", "")))
	_update_buttons()


## Draws a puzzle board: every part the player presses is a button carrying its puzzle.press control.
func _show_board(board: Dictionary, puzzle_kind: String) -> void:
	var key := "" if board.is_empty() else puzzle_kind + JSON.stringify(board)
	if key == board_key:
		return
	board_key = key
	for c in board_box.get_children():
		board_box.remove_child(c)
		c.queue_free()
	board_box.visible = not board.is_empty()
	board_info.visible = board_box.visible
	if board.is_empty():
		board_info.text = ""
		return
	if puzzle_kind == "lightsout":
		var n := int(board.get("size", 0))
		board_info.text = "Turn every light off. A press flips that cell and its four neighbours. %d lit, move %d of %d." % [
				int(board.get("lit", 0)), int(board.get("moves", 0)), int(board.get("move_limit", 0))]
		var grid := GridContainer.new()
		grid.name = "Cells"
		grid.columns = maxi(n, 1)
		grid.add_theme_constant_override("h_separation", Tokens.SPACE_XS)
		grid.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
		var cells: Array = board.get("cells", [])
		cells.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
			return int(a.get("y", 0)) * 100 + int(a.get("x", 0)) < int(b.get("y", 0)) * 100 + int(b.get("x", 0)))
		for c: Dictionary in cells:
			var lit: bool = c.get("lit", false)
			var b := _board_button("" , str(c.get("control", "")), "Lit: press to flip it and its neighbours" if lit else "Dark")
			b.custom_minimum_size = Vector2(34, 34)
			if lit:
				b.theme_type_variation = "AccentButton"
			b.set_meta("lit", lit)
			grid.add_child(b)
		board_box.add_child(grid)
	elif puzzle_kind == "progression":
		board_info.text = "Pick a register, then the number that continues its sequence. Errors %d of %d." % [
				int(board.get("errors", 0)), int(board.get("max_errors", 0))]
		for r: Dictionary in board.get("registers", []):
			var line := HBoxContainer.new()
			line.add_theme_constant_override("separation", Tokens.SPACE_S)
			var solved: bool = r.get("solved", false)
			var b := _board_button("Register %d" % (int(r.get("index", 0)) + 1), str(r.get("control", "")),
					"Solved" if solved else "Select this register")
			if r.get("active", false):
				b.theme_type_variation = "AccentButton"
			line.add_child(b)
			var shown := PackedStringArray()
			for v: Variant in r.get("shown", []):
				shown.append(str(int(v)) if (v is float or v is int) else str(v))
			var seq := Label.new()
			seq.text = "  ".join(shown) + ("  %s  (solved)" % str(r.get("answer", "")) if solved else "  ?")
			seq.add_theme_color_override("font_color", Tokens.c("success") if solved else Tokens.c("text"))
			line.add_child(seq)
			board_box.add_child(line)
		var choices := HFlowContainer.new()
		choices.name = "Choices"
		for c: Dictionary in board.get("choices", []):
			var v: Variant = c.get("value", "")
			choices.add_child(_board_button(str(int(v)) if (v is float or v is int) else str(v), str(c.get("control", "")), "Enter this number"))
		board_box.add_child(choices)


func _board_button(text: String, control: String, tip: String) -> Button:
	var b := Button.new()
	b.text = text
	b.tooltip_text = tip
	b.name = "Ctl_" + control.validate_node_name()
	b.set_meta("control", control)
	b.pressed.connect(func() -> void: _gate_action("puzzle.press", {"control": control}))
	return b


func _board_text() -> String:
	if not board_box.visible:
		return "board=none\n"
	var out := "board=%s\ninfo=%s\n" % [str(gate.get("kind", "")), board_info.text]
	var grid := board_box.get_node_or_null("Cells")
	if grid != null:
		var n: int = (grid as GridContainer).columns
		var line := ""
		for i in grid.get_child_count():
			var b: Button = grid.get_child(i)
			line += "#" if b.get_meta("lit", false) else "."
			if (i + 1) % n == 0:
				out += line + "\n"
				line = ""
	for b in board_box.find_children("Ctl_*", "Button", true, false):
		out += "control=%s|%s\n" % [b.get_meta("control"), (b as Button).text]
	return out


func _tool_button(text: String, title: String, args: Dictionary) -> void:
	var b := _button(text, "Run %s here" % title.replace("_", " ") if title != "" else "Play the recorded voice into this screen", func() -> void:
		var r := _run("tool.play" if title == "" else "tool.run", args)
		if r.get("ok", false):
			_set_status("", "%s started." % text.trim_prefix("Run "))
		else:
			var err: Dictionary = r.get("error", {})
			_set_status(str(err.get("code", "error")), "You do not own %s. Buy it in Uplink services." % title.replace("_", " ")
					if str(err.get("code", "")) == "not_owned" else str(err.get("message", "refused")))
		_show_gate())
	b.name = "Tool_" + (title if title != "" else "Play")
	gate_tools.add_child(b)


## The pid of a running task with this title, -1 when none.
func _task_pid(title: String) -> int:
	var r := _run("tools.list")
	for t: Dictionary in (r["result"].get("tasks", []) if r.get("ok", false) else []):
		if str(t.get("name", "")) == title:
			return int(t.get("pid", -1))
	return -1


func proceed() -> void:
	match gate_kind:
		"highsecurity":
			_gate_action("highsec.proceed", {})
		"cypher":
			_gate_action("cypher.proceed", {})
		"voice":
			_gate_action("voice.access", {})
		"puzzle":
			_gate_action("puzzle.proceed", {})


func _gate_action(cmd: String, args: Dictionary) -> void:
	var r := _run(cmd, args)
	if r.get("ok", false):
		_set_status("", "")
	else:
		_fail(r)
	refresh()


func _show_links(r: Dictionary) -> void:
	rows = []
	list.clear()
	links_type = ""
	if not r.get("ok", false):
		return
	var res: Dictionary = r["result"]
	links_type = str(res.get("type", ""))
	rows = res.get("items", [])
	for it: Dictionary in rows:
		var known: bool = it.get("known", false) and links_type != "player"
		list.add_item("%s   %s%s" % [str(it.get("computer", "")), str(it.get("ip", "")), "   (in your links)" if known else ""])
		if known:
			list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("text_dim"))
	link_button.text = "Delete link" if links_type == "player" else "Add to my links"
	link_button.tooltip_text = "Remove the selected computer from your links" if links_type == "player" \
			else "Add the selected computer to your links"


## The record screen shown (record.view): name, search progress, fields as boxes, the screen's actions.
func _show_record() -> void:
	var r := _run("record.view")
	var was := "%s|%s" % [str(record.get("index", "")), str(record.get("searching", ""))]
	record = r["result"] if r.get("ok", false) else {}
	var searching: bool = record.get("searching", false)
	var k := kind()
	var none: bool = not searching and int(record.get("index", -1)) < 0
	record_name.text = "Searching..." if searching else ("Not found" if none else str(record.get("name", "")))
	record_grid.visible = not none
	if searching:
		record_info.text = "Looking through the records (now at %s)" % str(record.get("name", ""))
	elif k == "record":
		record_info.text = "Record %d of %d" % [int(record.get("index", -1)) + 1, int(record.get("count", 0))]
	else:
		record_info.text = "The database has no record under that name." if none else ""
	var now := "%s|%s" % [str(record.get("index", "")), str(record.get("searching", ""))]
	var fields: Dictionary = record.get("fields", {})
	if now != was or field_edits.size() != fields.size():
		for c in record_grid.get_children():
			c.queue_free()
		field_edits = {}
		for f: String in fields:
			var l := Label.new()
			l.text = f
			l.theme_type_variation = "DimLabel"
			record_grid.add_child(l)
			var e := TextEdit.new()
			e.name = "Field_" + f.validate_node_name()
			e.text = str(fields[f]).strip_edges(false, true)
			e.set_meta("was", e.text)
			e.scroll_fit_content_height = true
			e.wrap_mode = TextEdit.LINE_WRAPPING_BOUNDARY
			e.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			e.custom_minimum_size = Vector2(320, 0)
			record_grid.add_child(e)
			field_edits[f] = e
	for f: String in field_edits:
		field_edits[f].editable = record.get("editable", false) and not searching
	var actions: Array = record.get("actions", [])
	commit_button.visible = actions.has("set")
	prev_button.visible = k == "record"
	next_button.visible = k == "record"
	criminal_box.visible = k == "criminal"
	add_conviction_button.visible = actions.has("add")
	conviction_edit.visible = actions.has("add")
	clear_history_button.visible = actions.has("clear")
	arrest_button.visible = actions.has("arrest")
	_update_buttons()


func _update_buttons() -> void:
	var k := kind()
	# disconnected: Back leaves the gateway's disconnected screen for your own links
	var gateway_back: bool = k == "not_connected" and str(screen.get("kind", "")) == "disconnected"
	back_button.disabled = (k == "not_connected" and not gateway_back) or k == "own_links" or k == "menu" or k == "userid" or k == "password"
	login_button.disabled = not (k == "userid" or k == "password")
	crack_button.disabled = login_button.disabled or cracking_pid >= 0
	var sel := list.get_selected_items()
	open_button.disabled = not (k == "menu" and sel.size() > 0 and rows[sel[0]].get("allowed", true))
	search_button.disabled = not (k == "dialog" and screen.get("search", false))
	var ready_record: bool = _is_record(k) and not record.get("searching", false) and int(record.get("index", -1)) >= 0
	commit_button.disabled = not (ready_record and record.get("editable", false))
	add_conviction_button.disabled = not ready_record
	clear_history_button.disabled = not ready_record
	arrest_button.disabled = not ready_record
	prev_button.disabled = not (ready_record and int(record.get("index", 0)) > 0)
	next_button.disabled = not (ready_record and int(record.get("index", 0)) + 1 < int(record.get("count", 0)))
	if k == "highsecurity":
		open_button.disabled = not (sel.size() > 0 and sel[0] < rows.size() and not rows[sel[0]].get("passed", false))
	match gate_kind:
		"highsecurity":
			proceed_button.disabled = not gate.get("all_passed", false)
		"cypher":
			proceed_button.disabled = int(gate.get("total", 0)) == 0 or int(gate.get("locked", 0)) < int(gate.get("total", 0))
		"voice":
			proceed_button.disabled = str(gate.get("status", "")) != "passed"
		_:
			proceed_button.disabled = false
	var link_sel: bool = _is_links(k) and sel.size() > 0 and sel[0] < rows.size()
	link_button.disabled = not link_sel or (links_type != "player" and rows[sel[0]].get("known", false))


func log_in() -> void:
	var args := {"password": password_edit.text}
	if kind() == "userid":
		args["user"] = user_edit.text
	var r := _run("remote.login", args)
	if r.get("ok", false):
		password_edit.text = ""
		_set_status("", "Logged in (security level %d)" % int(r["result"].get("security_level", 10)))
	else:
		_fail(r)
	refresh()


## The cracker the agent owns, best first: Password_Breaker, else Dictionary_Hacker ("" = none).
func cracker() -> Dictionary:
	var r := _run("software.list")
	var best := {}
	for it: Dictionary in (r["result"].get("items", []) if r.get("ok", false) else []):
		var t := str(it.get("title", ""))
		if t == "Password_Breaker" and (best.is_empty() or str(best["title"]) != t or float(it.get("version", 0)) > float(best.get("version", 0))):
			best = it
		elif t == "Dictionary_Hacker" and best.is_empty():
			best = it
	return best


func crack() -> void:
	var k := kind()
	if k != "userid" and k != "password":
		return
	var tool := cracker()
	if tool.is_empty():
		_set_status("not_owned", "You have no password cracker. Buy Password_Breaker in Uplink services.")
		return
	var args := {"title": str(tool["title"]), "version": float(tool.get("version", 0)), "login": true}
	if k == "userid" and user_edit.text.strip_edges() != "":
		args["user"] = user_edit.text.strip_edges()
	var r := _run("tool.run", args)
	if r.get("ok", false):
		cracking_pid = int(r["result"].get("pid", -1))
		_set_status("", "%s is working on the password..." % str(tool["title"]).replace("_", " "))
	else:
		_fail(r)
	_update_buttons()


## A cracker finished: fill in what it found, ready for Log in.
func _cracker_ended(data: Dictionary) -> void:
	if not data.get("login", false):
		return
	if cracking_pid >= 0 and data.has("pid") and int(data["pid"]) != cracking_pid:
		return
	cracking_pid = -1
	if data.get("cracked", false):
		if str(data.get("user", "")) != "":
			user_edit.text = str(data["user"])
		password_edit.text = str(data.get("password", ""))
		_set_status("", "Cracked: %s / %s. Press Log in." % [user_edit.text, password_edit.text])
	elif not client.result("connection.state").get("connected", false):
		# the link went down under the cracker: say why, not that the cracker gave up
		if _cut_text != "":
			_set_status(_cut_code, _cut_text)
		else:
			_set_status("disconnected", "The connection dropped before the cracker found the password.")
	else:
		_set_status("not_cracked", "The cracker stopped before it found the password.")
	_update_buttons()


func search() -> void:
	var who := search_edit.text.strip_edges()
	if who == "":
		_set_status("bad_args", "Type a name to search for.")
		return
	var r := _run("record.search", {"name": who})
	if r.get("ok", false):
		_set_status("", "Searching for %s..." % who)
	else:
		_fail(r)
	refresh()


## Writes the boxes that changed into the record (record.set: the screen's own Commit).
func commit() -> void:
	var changed := {}
	for f: String in field_edits:
		var e: TextEdit = field_edits[f]
		if e.text != str(e.get_meta("was", "")):
			changed[f] = e.text
	if changed.is_empty():
		_set_status("", "Nothing changed.")
		return
	var r := _run("record.set", {"fields": changed})
	if r.get("ok", false):
		var msg := str(r["result"].get("message", "")).strip_edges()
		_set_status("", msg if msg != "" else "Saved %s." % ", ".join(PackedStringArray(changed.keys())))
		record = {}          # rebuild the boxes from what the record holds now
	else:
		_fail(r)
	refresh()


func criminal(action: String) -> void:
	var args := {"action": action}
	if action == "add":
		if conviction_edit.text.strip_edges() == "":
			_set_status("bad_args", "Type the conviction to add.")
			return
		args["conviction"] = conviction_edit.text.strip_edges()
	var r := _run("record.criminal", args)
	if r.get("ok", false):
		conviction_edit.text = ""
		var res: Dictionary = r["result"]
		var msg := ("%s: %s" % [str(res.get("message_title", "")), str(res.get("message", ""))]).strip_edges() if str(res.get("message_title", "")) != "" else ""
		_set_status("", msg if msg != "" else {"add": "Conviction added.", "clear": "History cleared.", "arrest": "Arrest authorised."}[action])
		record = {}
	else:
		_fail(r)
	refresh()


func goto_record(index: int) -> void:
	var r := _run("record.goto", {"index": index})
	if r.get("ok", false):
		_set_status("", "")
	else:
		_fail(r)
	refresh()


func apply_filter() -> void:
	var r := _run("remote.links", {"filter": filter_edit.text.strip_edges()})
	if r.get("ok", false):
		_show_links(r)
		_set_status("", "%d link(s)" % rows.size())
	else:
		_fail(r)
	_update_buttons()


## Adds the selected computer to your links, or deletes it from your own links.
func link_action() -> void:
	var sel := list.get_selected_items()
	if sel.size() == 0 or sel[0] >= rows.size():
		return
	var it: Dictionary = rows[sel[0]]
	var ip := str(it.get("ip", ""))
	var player := links_type == "player"
	var r := _run("link.delete" if player else "link.add", {"ip": ip})
	if r.get("ok", false):
		_set_status("", ("Deleted %s from your links." if player else "Added %s to your links.") % str(it.get("computer", ip)))
	else:
		_fail(r)
	var keep := filter_edit.text
	refresh()
	if keep != "" and _is_links(kind()):
		filter_edit.text = keep
		_show_links(_run("remote.links", {"filter": keep}))
		_update_buttons()


func open_option(i: int) -> void:
	if kind() == "record":
		if i >= 0 and i < rows.size():
			goto_record(int(rows[i].get("index", i)))
		return
	if kind() == "highsecurity":
		if i >= 0 and i < rows.size():
			_gate_action("highsec.open", {"index": int(rows[i].get("index", i))})
		return
	if kind() != "menu" or i < 0 or i >= rows.size():
		return
	var r := _run("remote.menu", {"option": int(rows[i].get("option", i))})
	if r.get("ok", false):
		_set_status("", "Opened %s" % str(rows[i].get("caption", "")))
	else:
		_fail(r)
	refresh()


func go_back() -> void:
	var r := _run("remote.back")
	if r.get("ok", false):
		_set_status("", "")
	else:
		_fail(r)
	refresh()


func _fail(r: Dictionary) -> void:
	var err: Dictionary = r.get("error", {})
	_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))


func _set_status(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


## The kind the shown panel draws ("" when the screen has no panel).
func k_panel() -> String:
	return kind() if panel != null else ""


func _press(b: Button, what: String) -> String:
	if b.disabled or not b.is_visible_in_tree():
		return "error: %s is not available on this screen\n" % what
	b.pressed.emit()
	return bot("state")


## Bot: state | rows | message | login [user] <password> | crack [user] | open <n|caption> | back |
## continue (a message screen's own button) | refresh | search <name> | record (fields as k=v) |
## set <Field>=<value> (types it, \n for a new line, and presses Save changes) | convict <text> | clearhistory | arrest |
## prev | next | goto <row> (records screen) | filter [text] | link <ip> (Add to my links / Delete link) |
## gate (high-security gate, cypher, voice print, puzzle) | proceed | cancel | tool <Decypher|Play recording|cracker> |
## board (a puzzle's board: lights-out grid, # lit, and control=<name>|<caption> per button) | press <control>
## (on a gate, "open <n|system name>" opens a system)
## "crack" presses Crack; when the tool ends the boxes are filled in (state: user, password, cracking).
## A screen drawn by a panel (state: panel=<kind> plus the panel's own lines) takes the panel's words too.
## An overlay panel (state: overlay=<kind>, e.g. lan) takes "<kind> <its words>", e.g. "lan select 3".
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			return "connected=%d\nkind=%s\nscreen=%s\ntitle=%s\nsubtitle=%s\nrows=%d\nback_enabled=%d\nlogin_shown=%d\ncrack_enabled=%d\ncracking=%d\nuser=%s\npassword=%s\ncontinue_shown=%d\ncontinue_text=%s\ncode=%s\nstatus=%s\nrefreshes=%d\n" % [
					int(screen.get("connected", false)), kind(), str(int(screen.get("screen", -1))), title_label.text, subtitle_label.text,
					list.item_count, int(not back_button.disabled), int(login_box.visible), int(not crack_button.disabled),
					int(cracking_pid >= 0), user_edit.text, password_edit.text, int(continue_button.visible), continue_button.text, str(status.get_meta("code", "")), status.text, refreshes] \
					+ "search_shown=%d\nrecord_shown=%d\nsearching=%d\nlinks_type=%s\nlink_action=%s\n" % [int(search_box.visible), int(record_box.visible),
					int(record.get("searching", false)), links_type, link_button.text if link_button.visible else ""] \
					+ "gate=%s\nproceed_enabled=%d\n" % [gate_kind, int(gate_box.visible and proceed_button.visible and not proceed_button.disabled)] \
					+ "contact_wanted=%d\n" % int(not contact_wanted.is_empty()) + "panel=%s\n" % k_panel() + (panel.state() if panel != null else "") \
					+ "overlay=%s\n" % (",".join(overlay.kinds()) if overlay != null else "") + (overlay.state() if overlay != null else "")
		"rows":
			var out := ""
			for i in list.item_count:
				out += "%d|%s\n" % [i, list.get_item_text(i)]
			return out
		"login":
			if words.size() < 2:
				return "error: login [user] <password>\n"
			if words.size() >= 3:
				user_edit.text = words[1]
				password_edit.text = words[2]
			else:
				password_edit.text = words[1]
			return _press(login_button, "login")
		"crack":
			user_edit.text = words[1] if words.size() >= 2 else ""   # no name: admin
			return _press(crack_button, "crack")
		"open":
			if kind() != "menu" and kind() != "highsecurity":
				return "error: open is not available on this screen\n"
			var want := " ".join(words.slice(1))
			var idx := -1
			if want.is_valid_int():
				idx = int(want)
			else:
				for i in rows.size():
					if str(rows[i].get("caption", rows[i].get("name", ""))).to_lower() == want.to_lower():
						idx = i
			if idx < 0 or idx >= list.item_count:
				return "error: no option '%s'\n" % want
			list.select(idx)
			list.item_selected.emit(idx)
			return _press(open_button, "open")
		"back":
			return _press(back_button, "back")
		"continue":
			if not continue_button.visible:
				return "error: continue is not available on this screen\n"
			return _press(continue_button, "continue")
		"message":
			return message_label.text + "\n"
		"refresh":
			refresh_button.pressed.emit()
			return "refreshed=%d\n" % refreshes
		"search":
			if not search_box.visible:
				return "error: search is not available on this screen\n"
			search_edit.text = " ".join(words.slice(1))
			return _press(search_button, "search")
		"record":
			if not record_box.visible:
				return "error: no record screen is shown\n"
			var out := "name=%s\nindex=%d\nsearching=%d\neditable=%d\ninfo=%s\n" % [record_name.text, int(record.get("index", -1)),
					int(record.get("searching", false)), int(record.get("editable", false)), record_info.text]
			for f: String in field_edits:
				out += "field.%s=%s\n" % [f, field_edits[f].text.replace("\n", "\\n")]
			return out
		"set":
			var kv := " ".join(words.slice(1)).split("=", true, 1)
			if kv.size() != 2 or not field_edits.has(kv[0]):
				return "error: set <Field>=<value> (fields: %s)\n" % ", ".join(PackedStringArray(field_edits.keys()))
			if not field_edits[kv[0]].editable:
				return "error: the field is read only here\n"
			field_edits[kv[0]].text = kv[1].replace("\\n", "\n")
			return _press(commit_button, "save changes")
		"convict":
			conviction_edit.text = " ".join(words.slice(1))
			return _press(add_conviction_button, "add conviction")
		"clearhistory":
			return _press(clear_history_button, "clear history")
		"arrest":
			return _press(arrest_button, "arrest")
		"prev":
			return _press(prev_button, "previous")
		"next":
			return _press(next_button, "next")
		"goto":
			if kind() != "record" or words.size() < 2 or not words[1].is_valid_int() or int(words[1]) >= list.item_count:
				return "error: goto <row> on a records screen\n"
			list.select(int(words[1]))
			list.item_activated.emit(int(words[1]))
			return bot("state")
		"gate":
			if not gate_box.visible:
				return "error: no security gate is shown\n"
			var tools := PackedStringArray()
			for b in gate_tools.get_children():
				if not b.is_queued_for_deletion():
					tools.append(b.text)
			return "gate=%s\ninfo=%s\nprogress=%d\ntools=%s\nproceed=%s\ncancel_shown=%d\n" % [gate_kind, gate_info.text.replace("\n", " / "),
					int(gate_bar.value) if gate_bar.visible else -1, ",".join(tools),
					(proceed_button.text if not proceed_button.disabled else "disabled") if proceed_button.visible else "hidden", int(cancel_button.visible)]
		"proceed":
			if not gate_box.visible:
				return "error: proceed is not available on this screen\n"
			return _press(proceed_button, proceed_button.text)
		"cancel":
			return _press(cancel_button, "cancel")
		"board":
			return _board_text()
		"press":
			# press <control>: a lights-out cell, a register or a choice on the puzzle board
			if words.size() < 2:
				return "error: press <control>\n"
			var ctl := " ".join(words.slice(1))     # control names can hold spaces ("ri_b2_lo 0 1")
			for b in board_box.find_children("Ctl_*", "Button", true, false):
				if str(b.get_meta("control")) == ctl:
					return _press(b as Button, ctl)
			return "error: no control '%s' on the board\n" % ctl
		"tool":
			var want := " ".join(words.slice(1)).replace("_", " ").to_lower()
			for b: Button in gate_tools.get_children():
				if not b.is_queued_for_deletion() and (b.text.to_lower() == want or b.text.to_lower() == "run " + want):
					return _press(b, b.text)
			return "error: no tool '%s' on this screen\n" % want
		"filter":
			if not links_box.visible:
				return "error: filter is not available on this screen\n"
			filter_edit.text = " ".join(words.slice(1))
			return _press(filter_button, "filter")
		"link":
			if not link_button.visible or words.size() < 2:
				return "error: link <ip> on a links screen\n"
			var at := -1
			for i in rows.size():
				if str(rows[i].get("ip", "")) == words[1]:
					at = i
			if at < 0:
				return "error: %s is not listed\n" % words[1]
			list.select(at)
			list.item_selected.emit(at)
			return _press(link_button, link_button.text)
	if overlay != null and words.size() > 0 and overlay.kinds().has(cmd):   # "lan <words>": the overlay's own words
		return overlay.bot(words.slice(1))
	if panel != null:   # the shown screen's panel: its own words (see the panel's bot())
		return panel.bot(words)
	return "error: unknown browser command '%s' (state|rows|message|login|crack|open|back|continue|refresh|search|record|set|convict|clearhistory|arrest|prev|next|goto|filter|link|gate|proceed|cancel|tool)\n" % cmd
