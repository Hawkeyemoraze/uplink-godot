extends VBoxContainer
## Mail app (docs/reimagined/GODOT.md): the agent's mail, built only on CoreClient
## (docs/reimagined/COMMANDS.md). The list comes from `messages.list`, the reading pane from
## `message.read`. The list is re-read when a `message.*` or `session.*` event arrives (or
## after a resync), never per frame. The bot reads what this app shows (bot_rows, bot_open).

var client: Node = null
var rows: Array[Dictionary] = []   # what the list shows, in order: messages.list items
var selected := -1                 # row shown in the reading pane, -1 = none
var body_text := ""                # the body the reading pane shows
var refreshes := 0                 # list re-reads so far (tests check there is no polling)

var tree: Tree
var header: Label
var body: RichTextLabel


func _init() -> void:
	name = "mail_app"
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	var split := VSplitContainer.new()
	split.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(split)

	tree = Tree.new()
	tree.name = "mail_list"
	tree.columns = 3
	tree.column_titles_visible = true
	tree.set_column_title(0, "From")
	tree.set_column_title(1, "Subject")
	tree.set_column_title(2, "Date")
	tree.set_column_expand_ratio(1, 2)
	tree.hide_root = true
	tree.select_mode = Tree.SELECT_ROW
	tree.custom_minimum_size = Vector2(0, 150)
	tree.size_flags_vertical = Control.SIZE_EXPAND_FILL
	tree.add_theme_stylebox_override("panel", _glass_box())
	tree.item_selected.connect(func() -> void:
		var it := tree.get_selected()
		if it != null:
			_show(int(it.get_metadata(0))))
	split.add_child(tree)

	var pane := VBoxContainer.new()
	pane.size_flags_vertical = Control.SIZE_EXPAND_FILL
	header = Label.new()
	header.name = "mail_header"
	header.add_theme_color_override("font_color", Color("#e57373").lightened(0.3))
	header.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	pane.add_child(header)
	body = RichTextLabel.new()
	body.name = "mail_body"
	body.bbcode_enabled = false
	body.selection_enabled = true
	body.custom_minimum_size = Vector2(0, 120)
	body.size_flags_vertical = Control.SIZE_EXPAND_FILL
	body.add_theme_stylebox_override("normal", _glass_box())
	pane.add_child(body)
	split.add_child(pane)


func _glass_box() -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.02, 0.05, 0.09, 0.55)
	sb.set_corner_radius_all(6)
	sb.set_content_margin_all(6)
	return sb


## Connects to the client's events and reads the list once.
func setup(core_client: Node) -> void:
	client = core_client
	if client == null:
		return
	client.event.connect(_on_event)
	client.resync.connect(func(_dropped: int) -> void: refresh())
	refresh()


func _on_event(ev: Dictionary) -> void:
	var t := str(ev.get("type", ""))
	if t.begins_with("message.") or t.begins_with("session."):
		refresh()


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


# ---- bot ("ui mail" in main.gd) ------------------------------------------------------

## rows=<n>, then row|index|from|subject|date per row the list shows.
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
