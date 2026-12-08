extends VBoxContainer
## Mail app (docs/reimagined/GODOT.md): the agent's mail, built only on CoreClient
## (docs/reimagined/COMMANDS.md). A shell app (docs/reimagined/GODOT_SHELL.md, "Adding an app"):
## `mail_app.tscn` is the "scene" of "mail" in shell/apps/apps.json; the shell opens it in window
## `win_mail` and calls shell_ready(desktop), which hands over desktop.client.
## The list comes from `messages.list`, the reading pane from `message.read`. The list is re-read
## when a `message.*` or `session.*` event arrives (or after a resync), never per frame.
## Bot: `ui app mail [rows | open <row>]` (bot()), `ui mail [open <row>]` in main.gd.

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
	tree.custom_minimum_size = Vector2(0, 90)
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
	body.custom_minimum_size = Vector2(0, 60)
	body.size_flags_vertical = Control.SIZE_EXPAND_FILL
	frame.add_child(body)
	pane.add_child(frame)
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
	body.text = body_text


func _clear() -> void:
	selected = -1
	body_text = ""
	header.text = "No mail selected" if not rows.is_empty() else "No mail"
	body.text = ""


# ---- bot ("ui app mail ..." through the shell, "ui mail ..." in main.gd) --------------

## "" / "rows" -> bot_rows(); "open <row>" -> bot_open(row).
func bot(args: String) -> String:
	var sub := args.strip_edges().split(" ", false)
	if sub.is_empty() or (sub.size() == 1 and sub[0] == "rows"):
		return bot_rows()
	if sub[0] == "open" and sub.size() == 2 and sub[1].is_valid_int():
		return bot_open(int(sub[1]))
	return "error: usage: mail [rows | open <row>]\n"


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
