extends VBoxContainer
## Mail app (docs/reimagined/GODOT.md): the agent's mail, built only on CoreClient
## (docs/reimagined/COMMANDS.md). A shell app (docs/reimagined/GODOT_SHELL.md, "Adding an app"):
## `mail_app.tscn` is the "scene" of "mail" in shell/apps/apps.json; the shell opens it in window
## `win_mail` and calls shell_ready(desktop), which hands over desktop.client.
## The list comes from `messages.list`, the reading pane from `message.read`. The list is re-read
## when a `message.*` or `session.*` event arrives (or after a resync), never per frame.
## Links a mail carries show as buttons under the body (press one: the Connection app opens with it
## as the target); access codes are listed after the body, as the classic mail view does.
## Bot: `ui app mail [rows | open <row> | links | link <n>]` (bot()), `ui mail [open <row>]` in main.gd.

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null
var rows: Array[Dictionary] = []   # what the list shows, in order: messages.list items
var selected := -1                 # row shown in the reading pane, -1 = none
var body_text := ""                # the body the reading pane shows
var refreshes := 0                 # list re-reads so far (tests check there is no polling)

var tree: Tree
var header: Label
var body: RichTextLabel
var links_bar: HFlowContainer      # "Links:" then one button per link of the open mail
var mail_links: Array[Dictionary] = []   # {ip, name} of the open mail's links, in button order


func _init() -> void:
	name = "mail_app"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	clip_contents = true          # a window resized below the minimums clips instead of spilling out
	var split := VSplitContainer.new()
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
	tree.custom_minimum_size = Vector2(0, 80)
	tree.size_flags_vertical = Control.SIZE_EXPAND_FILL
	tree.item_selected.connect(_on_item_selected)
	split.add_child(tree)

	var pane := VBoxContainer.new()
	pane.name = "pane"
	pane.size_flags_vertical = Control.SIZE_EXPAND_FILL
	header = Label.new()
	header.name = "mail_header"
	header.add_theme_color_override("font_color", Tokens.accent("mail"))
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
	body.custom_minimum_size = Vector2(0, 50)    # room for the links row in a small window
	body.size_flags_vertical = Control.SIZE_EXPAND_FILL
	frame.add_child(body)
	pane.add_child(frame)
	links_bar = HFlowContainer.new()
	links_bar.name = "mail_links"
	links_bar.visible = false
	pane.add_child(links_bar)
	split.add_child(pane)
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
	if t.begins_with("message.") or t.begins_with("session."):
		refresh()


func _on_resync(_dropped: int) -> void:
	refresh()


func _on_item_selected() -> void:
	var it := tree.get_selected()
	if it != null:
		_show(int(it.get_metadata(0)))


## Re-reads messages.list and rebuilds the list; keeps the open row when it still exists.
func refresh() -> void:
	refreshes += 1
	rows.clear()
	if client != null:
		for it in client.result("messages.list").get("items", []):
			rows.append(it)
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
		_show(selected)
	else:
		_clear()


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
	var m: Dictionary = client.result("message.read", {"index": int(rows[row].get("index", row))}) if client != null else {}
	if m.is_empty():
		_clear()
		return
	var h := "From: %s\nSubject: %s\nDate: %s" % [m.get("from", ""), m.get("subject", ""), m.get("date", "")]
	if m.has("attachment"):
		h += "\nAttachment: %s" % m["attachment"]
	header.text = h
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
	body_text = ""
	header.text = "No mail selected" if not rows.is_empty() else "No mail"
	body.text = ""
	_show_links([], {})


# ---- bot ("ui app mail ..." through the shell, "ui mail ..." in main.gd) --------------

## "" / "rows" -> bot_rows(); "open <row>" -> bot_open(row).
func bot(args: String) -> String:
	var sub := args.strip_edges().split(" ", false)
	if sub.is_empty() or (sub.size() == 1 and sub[0] == "rows"):
		return bot_rows()
	if sub[0] == "open" and sub.size() == 2 and sub[1].is_valid_int():
		return bot_open(int(sub[1]))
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
	return "error: usage: mail [rows | open <row> | links | link <n>]\n"


## rows=<n> selected=<row>, then row|index|from|subject|date per row the list shows.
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
