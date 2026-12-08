extends VBoxContainer
## Mail app (docs/reimagined/GODOT.md): the agent's mail, built only on CoreClient
## (docs/reimagined/COMMANDS.md). A shell app (docs/reimagined/GODOT_SHELL.md, "Adding an app"):
## `mail_app.tscn` is the "scene" of "mail" in shell/apps/apps.json; the shell opens it in window
## `win_mail` and calls shell_ready(desktop), which hands over desktop.client.
## The list comes from `messages.list`, newest mail first (row 0 = the newest; each row keeps its
## messages.list `index`, which bot `rows` prints), the reading pane from `message.read`. The list is re-read
## when a `message.*` or `session.*` event arrives (or after a resync), never per frame.
## Links a mail carries show as buttons under the body (press one: the Connection app opens with it
## as the target); access codes are listed after the body, as the classic mail view does.
## New mail / Reply open the compose form (To, Subject, body, a gateway file to attach); Send runs
## message.send (Reply passes the inbox index, so the game fills To and "Re: ...") and the status line
## says whether it was delivered and what came back.
## Bot: `ui app mail [rows | open <row> | links | link <n> | compose | reply | to <addr> | subject <text> |
## body <text> | attach <title> | send | cancel | state]` (bot()), `ui mail [open <row>]` in main.gd.

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null
var rows: Array[Dictionary] = []   # what the list shows, in order (newest first): messages.list items
var selected := -1                 # row shown in the reading pane, -1 = none
var _selected_key := ""            # the mail in that row, to keep it open when new mail moves the rows
var body_text := ""                # the body the reading pane shows
var refreshes := 0                 # list re-reads so far (tests check there is no polling)

var tree: Tree
var header: Label
var body: RichTextLabel
var links_bar: HFlowContainer      # "Links:" then one button per link of the open mail
var mail_links: Array[Dictionary] = []   # {ip, name} of the open mail's links, in button order
var split: VSplitContainer
var new_button: Button
var reply_button: Button
var compose: VBoxContainer         # the compose form, shown in place of the list and reading pane
var to_edit: LineEdit
var subject_edit: LineEdit
var body_edit: TextEdit
var attach: OptionButton
var send_button: Button
var cancel_button: Button
var status: Label
var reply_to := -1                 # inbox index being answered, -1 for a new mail


func _init() -> void:
	name = "mail_app"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	clip_contents = true          # a window resized below the minimums clips instead of spilling out
	var bar := HBoxContainer.new()
	bar.name = "mail_toolbar"
	bar.add_theme_constant_override("separation", Tokens.SPACE_S)
	new_button = _mk_button("mail_new", "New mail", "Write a new mail", start_compose.bind(-1))
	bar.add_child(new_button)
	reply_button = _mk_button("mail_reply", "Reply", "Answer the open mail", func() -> void: start_compose(selected))
	bar.add_child(reply_button)
	status = Label.new()             # the status line shares the toolbar row: the window stays short
	status.name = "mail_status"
	status.clip_text = true
	status.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	status.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	status.add_theme_color_override("font_color", Tokens.c("text_dim"))
	bar.add_child(status)
	add_child(bar)
	split = VSplitContainer.new()
	split.name = "split"
	split.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(split)

	tree = Tree.new()
	tree.name = "mail_list"
	tree.tooltip_text = "Mail"
	tree.columns = 3
	tree.column_titles_visible = true
	tree.set_column_title(0, "From")
	tree.set_column_title(1, "Subject")
	tree.set_column_title(2, "Date")
	tree.set_column_expand_ratio(1, 2)
	tree.hide_root = true
	tree.select_mode = Tree.SELECT_ROW
	tree.custom_minimum_size = Vector2(0, 56)
	tree.size_flags_vertical = Control.SIZE_EXPAND_FILL
	tree.item_selected.connect(_on_item_selected)
	split.add_child(tree)

	var pane := VBoxContainer.new()
	pane.name = "pane"
	pane.size_flags_vertical = Control.SIZE_EXPAND_FILL
	header = Label.new()
	header.name = "mail_header"
	# Plain text colour: the mail accent is red, so From/Subject/Date read as an error (s2 #9, s3 F23).
	header.clip_text = true       # one line each for From, Subject and Date: wrapping grew the pane past the window
	header.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	pane.add_child(header)
	var frame := PanelContainer.new()     # themed panel (SURFACE) around the body
	frame.name = "mail_body_frame"
	frame.size_flags_vertical = Control.SIZE_EXPAND_FILL
	body = RichTextLabel.new()
	body.name = "mail_body"
	body.bbcode_enabled = false
	body.selection_enabled = true
	body.custom_minimum_size = Vector2(0, 40)    # room for the links row in a small window
	body.size_flags_vertical = Control.SIZE_EXPAND_FILL
	frame.add_child(body)
	pane.add_child(frame)
	links_bar = HFlowContainer.new()
	links_bar.name = "mail_links"
	links_bar.visible = false
	pane.add_child(links_bar)
	split.add_child(pane)
	_build_compose()
	_clear()


func _mk_button(nm: String, text: String, tip: String, cb: Callable) -> Button:
	var b := Button.new()
	b.name = nm
	b.text = text
	b.tooltip_text = tip
	b.pressed.connect(cb)
	return b


func _build_compose() -> void:
	compose = VBoxContainer.new()
	compose.name = "mail_compose"
	compose.visible = false
	compose.size_flags_vertical = Control.SIZE_EXPAND_FILL
	compose.add_theme_constant_override("separation", Tokens.SPACE_S)
	to_edit = LineEdit.new()
	to_edit.name = "mail_to"
	to_edit.placeholder_text = "To (e.g. internal@Uplink.net)"
	compose.add_child(to_edit)
	subject_edit = LineEdit.new()
	subject_edit.name = "mail_subject"
	subject_edit.placeholder_text = "Subject"
	compose.add_child(subject_edit)
	body_edit = TextEdit.new()
	body_edit.name = "mail_compose_body"
	body_edit.placeholder_text = "Message"
	body_edit.wrap_mode = TextEdit.LINE_WRAPPING_BOUNDARY
	body_edit.custom_minimum_size = Vector2(0, 60)
	body_edit.size_flags_vertical = Control.SIZE_EXPAND_FILL
	compose.add_child(body_edit)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", Tokens.SPACE_S)
	attach = OptionButton.new()
	attach.name = "mail_attach"
	attach.tooltip_text = "A file from your gateway memory to send with the mail"
	attach.clip_text = true
	attach.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(attach)
	cancel_button = _mk_button("mail_cancel", "Cancel", "Close without sending", cancel_compose)
	row.add_child(cancel_button)
	send_button = _mk_button("mail_send", "Send", "Send the mail", send)
	send_button.theme_type_variation = "AccentButton"
	row.add_child(send_button)
	compose.add_child(row)
	add_child(compose)


## Opens the compose form: a new mail (row -1) or a reply to inbox row `row`.
func start_compose(row: int) -> void:
	reply_to = -1
	to_edit.text = ""
	subject_edit.text = ""
	body_edit.text = ""
	if row >= 0 and row < rows.size():
		reply_to = int(rows[row].get("index", row))
		to_edit.text = str(rows[row].get("from", ""))
		var subj := str(rows[row].get("subject", ""))
		subject_edit.text = subj if subj.begins_with("Re: ") else "Re: " + subj
	_fill_attachments()
	split.visible = false
	compose.visible = true
	reply_button.disabled = true
	new_button.disabled = true
	_note("", "Replying to %s" % to_edit.text if reply_to >= 0 else "New mail")
	(body_edit if reply_to >= 0 else to_edit).grab_focus.call_deferred()


func cancel_compose() -> void:
	compose.visible = false
	split.visible = true
	new_button.disabled = false
	reply_button.disabled = selected < 0
	reply_to = -1


func _fill_attachments() -> void:
	attach.clear()
	attach.add_item("No attachment")
	var items: Array = client.result("software.list").get("items", []) if client != null else []
	items.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return str(a.get("type", "")) == "data" and str(b.get("type", "")) != "data")
	for it: Dictionary in items:
		attach.add_item(str(it.get("title", "")))


## Sends the form with message.send and says what happened.
func send() -> void:
	if client == null:
		return
	var args := {"subject": subject_edit.text, "body": body_edit.text}
	if reply_to >= 0:
		args["reply"] = reply_to
	if to_edit.text.strip_edges() != "" or reply_to < 0:
		args["to"] = to_edit.text.strip_edges()
	if attach.selected > 0:
		args["attach"] = attach.get_item_text(attach.selected)
	var r: Dictionary = client.run("message.send", args)
	if not r.get("ok", false):
		var err: Dictionary = r.get("error", {})
		var code := str(err.get("code", "error"))
		_note(code, {"no_recipient": "Who is it to? Fill in To.", "not_owned": "That file is no longer in your gateway memory."}.get(code, str(err.get("message", "refused"))))
		return
	var res: Dictionary = r["result"]
	var to := str(res.get("to", ""))
	if not res.get("delivered", true):
		_note("bounced", "The mail server bounced it: there is no %s." % to)
	else:
		var said := "Sent to %s." % to
		var replies: Array = res.get("replies", [])
		if int(res.get("paid", 0)) > 0:
			said += " Paid %d c." % int(res.get("paid", 0))
		if not replies.is_empty():
			said += " %d new mail in reply." % replies.size()
		_note("", said)
	cancel_compose()
	refresh()


func _note(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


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
	if t.begins_with("message.") or t.begins_with("session."):
		refresh()


func _on_resync(_dropped: int) -> void:
	refresh()


func _on_item_selected() -> void:
	var it := tree.get_selected()
	if it != null:
		_show(int(it.get_metadata(0)))


static func _key(r: Dictionary) -> String:
	return "%s|%s|%s|%s" % [r.get("index", -1), r.get("from", ""), r.get("subject", ""), r.get("date", "")]


## Re-reads messages.list and rebuilds the list, newest first (playtest R21: the newest mail sat
## off the bottom of an oldest-first list); keeps the open mail open when it still exists.
func refresh() -> void:
	refreshes += 1
	var before := rows.size()
	var keep := _selected_key if selected >= 0 else ""
	rows.clear()
	if client != null:
		var items: Array = client.result("messages.list").get("items", [])
		for k in range(items.size() - 1, -1, -1):
			rows.append(items[k])
	selected = -1
	if keep != "":
		for i in rows.size():
			if _key(rows[i]) == keep:
				selected = i
				break
		if selected < 0:      # mail removed before it moves the indexes: match the mail itself
			var want := keep.substr(keep.find("|"))
			for i in rows.size():
				var k := _key(rows[i])
				if k.substr(k.find("|")) == want:
					selected = i
					break
	tree.clear()
	var root := tree.create_item()
	for i in rows.size():
		var r: Dictionary = rows[i]
		var item := tree.create_item(root)
		item.set_text(0, str(r.get("from", "")))
		item.set_text(1, str(r.get("subject", "")))
		item.set_text(2, str(r.get("date", "")))
		item.set_metadata(0, i)
	if selected >= 0 and selected < rows.size():
		tree.set_block_signals(true)
		tree.set_selected(root.get_child(selected), 0)
		tree.set_block_signals(false)
		_show(selected)
	else:
		_clear()
	# Newest first: the top is the newest mail. Go there when the list first fills or a mail arrives
	# (s2 #9, s3 F23, R21); a selected row stays in view otherwise.
	if rows.size() > 0 and (rows.size() > before or selected < 0):
		_scroll_to_row.call_deferred(0)
	elif selected >= 0 and selected < rows.size():
		_scroll_to_row.call_deferred(selected)


## Scrolls row `row` into view (0: the newest); looked up when it runs, after rebuilds.
func _scroll_to_row(row: int) -> void:
	var root := tree.get_root()
	if root == null or root.get_child_count() == 0:
		return
	var n := root.get_child_count()
	tree.scroll_to_item(root.get_child(clampi(row, 0, n - 1)))


## Selects a row and shows its mail. Returns the body shown, or "" when there is no such row.
func open(row: int) -> String:
	if row < 0 or row >= rows.size():
		return ""
	var item := tree.get_root().get_child(row)
	tree.set_block_signals(true)
	tree.set_selected(item, 0)
	tree.set_block_signals(false)
	_show(row)
	return body_text


func _show(row: int) -> void:
	selected = row
	_selected_key = _key(rows[row])
	var m: Dictionary = client.result("message.read", {"index": int(rows[row].get("index", row))}) if client != null else {}
	if m.is_empty():
		_clear()
		return
	var h := "From: %s\nSubject: %s\nDate: %s" % [m.get("from", ""), m.get("subject", ""), m.get("date", "")]
	if m.has("attachment"):
		h += "\nAttachment: %s" % m["attachment"]
	header.text = h
	header.theme_type_variation = ""
	reply_button.disabled = compose.visible
	body_text = str(m.get("body", ""))
	var names := _link_names()
	var codes: Array = m.get("codes", [])
	if not codes.is_empty():
		body_text += "\n\nCodes included:"
		for c: Dictionary in codes:
			body_text += "\n[%s]\n- %s" % [names.get(str(c.get("ip", "")), str(c.get("ip", ""))), str(c.get("code", ""))]
	body.text = body_text
	_show_links(m.get("links", []), names)


## ip -> computer name for the agent's links (a mail's links are given to the agent with it).
func _link_names() -> Dictionary:
	var out := {}
	if client != null:
		for l: Dictionary in client.result("links.list").get("links", []):
			out[str(l.get("ip", ""))] = str(l.get("computer", ""))
	return out


func _show_links(ips: Array, names: Dictionary) -> void:
	mail_links.clear()
	for c in links_bar.get_children():
		links_bar.remove_child(c)
		c.queue_free()
	links_bar.visible = not ips.is_empty()
	if ips.is_empty():
		return
	var caption := Label.new()
	caption.text = "Links:"
	caption.add_theme_color_override("font_color", Tokens.c("text_dim"))
	links_bar.add_child(caption)
	for i in ips.size():
		var ip := str(ips[i])
		var nm: String = names.get(ip, "")
		mail_links.append({"ip": ip, "name": nm})
		var b := Button.new()
		b.name = "mail_link_%d" % i
		b.text = nm if nm != "" else ip
		b.tooltip_text = "%s  (%s): open in Connection" % [nm, ip] if nm != "" else "%s: open in Connection" % ip
		b.flat = true                 # a row of link chips, not big buttons: keeps the pane short
		b.add_theme_color_override("font_color", Tokens.c("info"))
		b.pressed.connect(open_link.bind(i))
		links_bar.add_child(b)


## Opens the Connection app with link n of the open mail as its target. Returns what happened.
func open_link(n: int) -> String:
	if n < 0 or n >= mail_links.size():
		return "error: no link %d (links=%d)" % [n, mail_links.size()]
	var ip := str(mail_links[n]["ip"])
	if desktop == null or not desktop.has_method("open_app"):
		return "error: no desktop"
	var win: Control = desktop.open_app("connection")
	var conn: Node = win.find_child("ConnectionApp", true, false) if win != null else null
	if conn == null or not conn.has_method("bot"):
		return "error: no connection app"
	if conn.has_method("refresh"):
		conn.call("refresh")
	var said := str(conn.call("bot", "target " + ip))
	return said if said.begins_with("error") else "opened=connection target=%s" % ip


func _clear() -> void:
	selected = -1
	_selected_key = ""
	body_text = ""
	header.text = "No mail selected" if not rows.is_empty() else "No mail"
	header.theme_type_variation = "DimLabel"     # an empty state, not an error
	body.text = ""
	if reply_button != null:
		reply_button.disabled = true
	_show_links([], {})


# ---- bot ("ui app mail ..." through the shell, "ui mail ..." in main.gd) --------------

## "" / "rows" -> bot_rows(); "open <row>" -> bot_open(row).
func bot(args: String) -> String:
	var sub := args.strip_edges().split(" ", false)
	if sub.is_empty() or (sub.size() == 1 and sub[0] == "rows"):
		return bot_rows()
	if sub[0] == "open" and sub.size() == 2 and sub[1].is_valid_int():
		return bot_open(int(sub[1]))
	match sub[0]:
		"compose":
			return _bot_press(new_button, "New mail")
		"reply":
			return _bot_press(reply_button, "Reply")
		"to", "subject", "body":
			if not compose.visible:
				return "error: no mail is being written (compose or reply first)\n"
			var text := args.strip_edges().substr(sub[0].length()).strip_edges().replace("\\n", "\n")
			if sub[0] == "to":
				to_edit.text = text
			elif sub[0] == "subject":
				subject_edit.text = text
			else:
				body_edit.text = text
			return bot("state")
		"attach":
			var want := " ".join(sub.slice(1))
			for i in attach.item_count:
				if attach.get_item_text(i) == want or (want == "" and i == 0):
					attach.select(i)
					return bot("state")
			return "error: no file '%s' in gateway memory\n" % want
		"send":
			return _bot_press(send_button, "Send")
		"cancel":
			return _bot_press(cancel_button, "Cancel")
		"state":
			return "rows=%d\nselected=%d\ncomposing=%d\nreply_to=%d\nto=%s\nsubject=%s\nattach=%s\nreply_enabled=%d\ncode=%s\nstatus=%s\n" % [
					rows.size(), selected, int(compose.visible), reply_to, to_edit.text, subject_edit.text,
					attach.get_item_text(attach.selected) if attach.selected > 0 else "", int(not reply_button.disabled),
					str(status.get_meta("code", "")), status.text]
	if sub[0] == "links":
		var out := "links=%d\n" % mail_links.size()
		for i in mail_links.size():
			out += "%d|%s|%s\n" % [i, mail_links[i]["ip"], mail_links[i]["name"]]
		return out
	if sub[0] == "link" and sub.size() == 2 and sub[1].is_valid_int():
		var n := int(sub[1])
		var b := links_bar.get_node_or_null("mail_link_%d" % n) as Button
		if b == null:
			return "error: no link %d (links=%d)\n" % [n, mail_links.size()]
		return open_link(n) + "\n"        # what the button's pressed signal runs
	return "error: usage: mail [rows | open <row> | links | link <n> | compose | reply | to | subject | body | attach | send | cancel | state]\n"


func _bot_press(b: Button, what: String) -> String:
	if b.disabled or not b.is_visible_in_tree():
		return "error: %s is not available now\n" % what
	b.pressed.emit()
	return bot("state")


## rows=<n> selected=<row>, then row|index|from|subject|date per row the list shows (newest first;
## index is the messages.list / message.read index of that mail).
func bot_rows() -> String:
	var out := "rows=%d selected=%d\n" % [rows.size(), selected]
	for i in rows.size():
		var r: Dictionary = rows[i]
		out += "%d|%d|%s|%s|%s\n" % [i, int(r.get("index", -1)), r.get("from", ""), r.get("subject", ""), r.get("date", "")]
	return out


## Opens a row; returns the header and the body the reading pane shows.
func bot_open(row: int) -> String:
	if row < 0 or row >= rows.size():
		return "error: no mail row %d (rows=%d)\n" % [row, rows.size()]
	open(row)
	return header.text + "\n" + body_text + "\n"
