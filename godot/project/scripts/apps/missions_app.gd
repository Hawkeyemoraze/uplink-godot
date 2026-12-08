extends VBoxContainer
## Missions app (docs/reimagined/GODOT.md): the agent's accepted missions, built only on
## CoreClient (docs/reimagined/COMMANDS.md). A shell app (docs/reimagined/GODOT_SHELL.md):
## `missions_app.tscn` is the "scene" of "missions" in shell/apps/apps.json; shell_ready(desktop)
## hands over desktop.client. The list and the details pane come from `missions.list`, re-read
## when a `mission.*` or `session.*` event arrives (or after a resync), never per frame.
## Complete hands a mission in (mission.complete: mails the contact, with a gateway file attached
## when the job asks for one; the Attach list offers the files in gateway memory, marked "(encrypted)" /
## "(compressed)", and Complete hands in exactly the copy chosen: mission.complete "file", playtest R41).
## Bot: `ui app missions [rows | open <row> | answer <text> | complete [attachment title] | state]` (bot()),
## `ui missions [open <row>]` in main.gd.

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null
var rows: Array[Dictionary] = []   # what the list shows, in order: missions.list items
var selected := -1                 # row shown in the details pane, -1 = none
var _selected_key := ""            # which mission that row was, to follow it when the list changes
var details_text := ""             # the text the details pane shows
var refreshes := 0                 # list re-reads so far (tests check there is no polling)

var tree: Tree
var details: RichTextLabel
var attach: OptionButton
var answer: LineEdit            # text for the mail body (a balance, a name) when the mission asks for one
var complete_button: Button
var status: Label


func _init() -> void:
	name = "missions_app"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	clip_contents = true
	var split := VSplitContainer.new()
	split.name = "split"
	split.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(split)

	tree = Tree.new()
	tree.name = "missions_list"
	tree.tooltip_text = "Missions"
	tree.columns = 3
	tree.column_titles_visible = true
	tree.set_column_title(0, "Employer")
	tree.set_column_title(1, "Pay")
	tree.set_column_title(2, "Description")
	tree.set_column_expand_ratio(2, 3)
	tree.hide_root = true
	tree.select_mode = Tree.SELECT_ROW
	tree.custom_minimum_size = Vector2(0, 90)
	tree.size_flags_vertical = Control.SIZE_EXPAND_FILL
	tree.item_selected.connect(_on_item_selected)
	split.add_child(tree)

	var frame := PanelContainer.new()     # themed panel (SURFACE) around the details
	frame.name = "mission_details_frame"
	frame.size_flags_vertical = Control.SIZE_EXPAND_FILL
	details = RichTextLabel.new()
	details.name = "mission_details"
	details.bbcode_enabled = false
	details.selection_enabled = true
	details.custom_minimum_size = Vector2(0, 60)
	details.size_flags_vertical = Control.SIZE_EXPAND_FILL
	frame.add_child(details)
	split.add_child(frame)

	var bar := HBoxContainer.new()
	bar.name = "mission_actions"
	bar.add_theme_constant_override("separation", Tokens.SPACE_S)
	var al := Label.new()
	al.text = "Attach"
	al.theme_type_variation = "DimLabel"
	bar.add_child(al)
	attach = OptionButton.new()
	attach.name = "mission_attach"
	attach.tooltip_text = "A file from your gateway memory to send with the mission (stolen data, a copy...)"
	attach.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	attach.clip_text = true
	# Re-read gateway memory just before the list opens: a file copied a moment ago is offered
	# even when no event told us (playtest s3 F22: it showed only after reopening the window).
	attach.button_down.connect(func() -> void: _fill_attachments())
	bar.add_child(attach)
	answer = LineEdit.new()
	answer.name = "mission_answer"
	answer.placeholder_text = "Answer (if asked)"
	answer.tooltip_text = "Some missions want an answer in the mail: a balance, a name or a code"
	answer.custom_minimum_size = Vector2(120, 0)
	answer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bar.add_child(answer)
	complete_button = Button.new()
	complete_button.name = "mission_complete"
	complete_button.text = "Complete"
	complete_button.tooltip_text = "Hand the mission in: mails the contact, with the attachment"
	complete_button.theme_type_variation = "AccentButton"
	complete_button.pressed.connect(complete)
	bar.add_child(complete_button)
	add_child(bar)
	status = Label.new()
	status.name = "mission_status"
	status.theme_type_variation = "DimLabel"
	status.clip_text = true
	add_child(status)
	_clear()


## Shell hook: called once after the window opens.
func shell_ready(desk: Control) -> void:
	desktop = desk
	setup(desk.get("client"))


## Connects to the client's events and reads the list once (tests pass a stand-in client).
func setup(core_client: Node) -> void:
	_disconnect()
	client = core_client
	if client != null:
		client.event.connect(_on_event)
		client.resync.connect(_on_resync)
	refresh()


func _exit_tree() -> void:
	_disconnect()


func _disconnect() -> void:
	if client == null or not is_instance_valid(client):
		return
	if client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)
	if client.resync.is_connected(_on_resync):
		client.resync.disconnect(_on_resync)


func _on_event(ev: Dictionary) -> void:
	var t := str(ev.get("type", ""))
	if t.begins_with("mission.") or t.begins_with("session.") or t.begins_with("software.") \
			or t in ["tool.ended", "tool.finished", "shop.bought", "connection.changed"]:
		refresh()


func _on_resync(_dropped: int) -> void:
	refresh()


func _on_item_selected() -> void:
	var it := tree.get_selected()
	if it != null:
		_select(int(it.get_metadata(0)))


## The player picked a row: show it, forget the last mission's result line and attachment
## choice (s3 F28), re-read gateway memory and enable Complete (s3 F22).
func _select(row: int) -> void:
	var changed := row != selected
	_show(row)
	if changed:
		_note("", "")
		answer.text = ""
	_fill_attachments(not changed)


static func _key(r: Dictionary) -> String:
	return "%s|%s|%s|%d" % [r.get("index", -1), r.get("employer", ""), r.get("description", ""), int(r.get("pay", 0))]


static func _same_mission(a: String, b: String) -> bool:
	return a.get_slice("|", 1) == b.get_slice("|", 1) and a.get_slice("|", 2) == b.get_slice("|", 2) and a.get_slice("|", 3) == b.get_slice("|", 3)


## Re-reads missions.list and rebuilds the list; keeps the open row when it still exists.
func refresh() -> void:
	refreshes += 1
	rows.clear()
	if client != null:
		for it in client.result("missions.list").get("items", []):
			rows.append(it)
	tree.clear()
	var root := tree.create_item()
	for i in rows.size():
		var r: Dictionary = rows[i]
		var item := tree.create_item(root)
		item.set_text(0, str(r.get("employer", "")))
		item.set_text(1, "%d c" % int(r.get("pay", 0)))
		item.set_text(2, str(r.get("description", "")))
		item.set_metadata(0, i)
	# follow the mission that was open, not its row number: when another mission leaves the list the
	# rows move up, and the old result line ("Not accepted: ...") must not sit under a different one (R43)
	var follow := -1
	if selected >= 0 and _selected_key != "":
		for i in rows.size():
			if _same_mission(_key(rows[i]), _selected_key):
				follow = i
				break
	if follow >= 0:
		_show(follow)
		tree.set_block_signals(true)
		tree.set_selected(root.get_child(follow), 0)
		tree.set_block_signals(false)
	else:
		if selected >= 0 and str(status.get_meta("code", "")) != "":
			_note("", "")
		_clear()
	_fill_attachments()


## Selects a row and shows its details. Returns the text shown, or "" when there is no such row.
func open(row: int) -> String:
	if row < 0 or row >= rows.size():
		return ""
	var item := tree.get_root().get_child(row)
	tree.set_block_signals(true)
	tree.set_selected(item, 0)
	tree.set_block_signals(false)
	_select(row)
	return details_text


func _show(row: int) -> void:
	selected = row
	var r: Dictionary = rows[row]
	_selected_key = _key(r)
	var t := "%s\nEmployer: %s\nContact: %s\nPay: %d c" % [r.get("description", ""), r.get("employer", ""),
			r.get("contact", ""), int(r.get("pay", 0))]
	if r.has("due"):
		t += "\nDue: %s" % r["due"]
	for key in ["details", "full_details"]:
		var s := str(r.get(key, ""))
		if s != "":
			t += "\n\n" + s
	details_text = t
	details.text = t
	_update_actions()


## Complete needs a selected mission; recomputed whenever the selection or the list changes.
func _update_actions() -> void:
	complete_button.disabled = selected < 0 or selected >= rows.size()


## The gateway files a mission can carry (software.list data files first, programs after, each
## program with its version so two Trace_Trackers can be told apart, an encrypted or compressed copy
## marked so). The item metadata is {title, index}: mission.complete attaches that exact copy. keep: hold the player's current choice when the file is still
## there; otherwise suggest a data file the selected mission names, else "No attachment".
func _fill_attachments(keep_choice: bool = true) -> void:
	var keep_label := _attach_key(attach.selected) if keep_choice else ""
	var keep_title := attach_title() if keep_choice else ""
	attach.clear()
	attach.add_item("No attachment")
	attach.set_item_metadata(0, "")
	var r: Dictionary = client.run("software.list") if client != null else {}
	var items: Array = r["result"].get("items", []) if r.get("ok", false) else []
	items.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		var ad := str(a.get("type", "")) == "data"
		var bd := str(b.get("type", "")) == "data"
		if ad != bd:
			return ad
		var c := str(a.get("title", "")).naturalnocasecmp_to(str(b.get("title", "")))
		if c != 0:
			return c < 0
		var ae := int(a.get("encrypted", 0)) + int(a.get("compressed", 0))
		var be := int(b.get("encrypted", 0)) + int(b.get("compressed", 0))
		return ae < be if ae != be else int(a.get("index", 0)) < int(b.get("index", 0)))
	var by_label := 0
	var by_title := 0
	var suggested := 0
	var hint := _mission_text().to_lower()
	for it: Dictionary in items:
		var title := str(it.get("title", ""))
		var label := title
		if str(it.get("type", "")) != "data" and it.has("version"):
			label = "%s v%s" % [title, String.num(float(it["version"]), 1)]
		if int(it.get("encrypted", 0)) > 0:
			label += " (encrypted)"
		if int(it.get("compressed", 0)) > 0:
			label += " (compressed)"
		attach.add_item(label)
		var i := attach.item_count - 1
		attach.set_item_metadata(i, {"title": title, "index": int(it.get("index", -1))})
		if by_label == 0 and keep_label != "" and label == keep_label:
			by_label = i
		if by_title == 0 and keep_title != "" and title == keep_title:
			by_title = i
		if suggested == 0 and str(it.get("type", "")) == "data" and title != "" and hint.contains(title.to_lower()):
			suggested = i
	if keep_title != "":
		attach.select(by_label if by_label > 0 else by_title)
	else:
		attach.select(suggested)
	_update_actions()


## The file title (what mission.complete attaches) of the chosen Attach entry, "" for none.
func attach_title() -> String:
	return _attach_key(attach.selected, true)


## The gateway data index (software.list "index") of the chosen copy, -1 for none.
func attach_index() -> int:
	if attach.selected <= 0 or attach.selected >= attach.item_count:
		return -1
	return int((attach.get_item_metadata(attach.selected) as Dictionary).get("index", -1))


func _attach_key(i: int, title: bool = false) -> String:
	if i <= 0 or i >= attach.item_count:
		return ""
	return str((attach.get_item_metadata(i) as Dictionary).get("title", "")) if title else attach.get_item_text(i)


func _mission_text() -> String:
	if selected < 0 or selected >= rows.size():
		return ""
	var r: Dictionary = rows[selected]
	return "%s %s %s" % [r.get("description", ""), r.get("details", ""), r.get("full_details", "")]


## Hands the selected mission in (mission.complete) with the chosen attachment.
func complete() -> void:
	if selected < 0 or selected >= rows.size() or client == null:
		return
	var r0: Dictionary = rows[selected]
	var args := {"index": int(r0.get("index", selected))}
	if attach_title() != "":
		args["attach"] = attach_title()
		if attach_index() >= 0:
			args["file"] = attach_index()      # this copy, not the first file with the title (R41)
	if answer.text.strip_edges() != "":
		args["body"] = answer.text.strip_edges()
	var r: Dictionary = client.run("mission.complete", args)
	if r.get("ok", false):
		var res: Dictionary = r["result"]
		if res.get("completed", false):
			selected = -1          # it leaves the list: do not show the next row in its place
			answer.text = ""
			_note("", "Completed for %s. Paid %d c." % [str(res.get("employer", r0.get("employer", ""))), int(res.get("paid", r0.get("pay", 0)))])
		else:
			_note("not_accepted", "Sent. The employer has not accepted it yet: watch your mail.")
	else:
		var err: Dictionary = r.get("error", {})
		var code := str(err.get("code", "error"))
		_note(code, {"not_accepted": "Not accepted: the employer explains why by mail.",
				"not_owned": "That file is no longer in your gateway memory.",
				"no_contact": "This mission has no contact to send it to."}.get(code, str(err.get("message", "refused"))))
	refresh()


func _note(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" and code != "not_accepted" else Tokens.c("text_dim"))


func _clear() -> void:
	selected = -1
	_selected_key = ""
	details_text = ""
	details.text = "No mission selected" if not rows.is_empty() else "No missions"
	_update_actions()


# ---- bot ("ui app missions ..." through the shell, "ui missions ..." in main.gd) ------

## "" / "rows" -> bot_rows(); "open <row>" -> bot_open(row).
func bot(args: String) -> String:
	var sub := args.strip_edges().split(" ", false)
	if sub.is_empty() or (sub.size() == 1 and sub[0] == "rows"):
		return bot_rows()
	if sub[0] == "open" and sub.size() == 2 and sub[1].is_valid_int():
		return bot_open(int(sub[1]))
	if sub[0] == "state":
		return "selected=%d\nattach=%s\nattach_file=%d\nattach_label=%s\nattachments=%d\ncomplete_enabled=%d\ncode=%s\nstatus=%s\n" % [selected,
				attach_title(), attach_index(), _attach_key(attach.selected), attach.item_count - 1,
				int(not complete_button.disabled), str(status.get_meta("code", "")), status.text]
	if sub[0] == "answer":
		answer.text = " ".join(sub.slice(1))      # typed into the Answer box; Complete sends it in the mail body
		return "answer=%s\n" % answer.text
	if sub[0] == "complete":
		var want := " ".join(sub.slice(1))
		_fill_attachments(false)
		attach.select(0)
		if want != "":
			var at := -1
			for i in range(1, attach.item_count):
				# the exact label ("x (encrypted)") picks that copy; a bare title the first (decrypted) one
				if attach.get_item_text(i) == want:
					at = i
					break
				if at < 0 and _attach_key(i, true) == want:
					at = i
			if at < 0:
				return "error: no file '%s' in gateway memory\n" % want
			attach.select(at)
		if complete_button.disabled:
			return "error: select a mission first\n"
		complete_button.pressed.emit()
		return bot("state")
	return "error: usage: missions [rows | open <row> | complete [attachment] | state]\n"


## rows=<n> selected=<row>, then row|index|employer|pay|description per row the list shows.
func bot_rows() -> String:
	var out := "rows=%d selected=%d\n" % [rows.size(), selected]
	for i in rows.size():
		var r: Dictionary = rows[i]
		out += "%d|%d|%s|%d|%s\n" % [i, int(r.get("index", -1)), r.get("employer", ""), int(r.get("pay", 0)), r.get("description", "")]
	return out


## Opens a row; returns the details the pane shows.
func bot_open(row: int) -> String:
	if row < 0 or row >= rows.size():
		return "error: no mission row %d (rows=%d)\n" % [row, rows.size()]
	return open(row) + "\n"
