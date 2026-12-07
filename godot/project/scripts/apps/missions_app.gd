extends VBoxContainer
## Missions app (docs/reimagined/GODOT.md): the agent's accepted missions, built only on
## CoreClient (docs/reimagined/COMMANDS.md). The list and the details pane come from
## `missions.list`, re-read when a `mission.*` or `session.*` event arrives (or after a resync),
## never per frame. The bot reads what this app shows (bot_rows, bot_open).

var client: Node = null
var rows: Array[Dictionary] = []   # what the list shows, in order: missions.list items
var selected := -1                 # row shown in the details pane, -1 = none
var details_text := ""             # the text the details pane shows
var refreshes := 0                 # list re-reads so far (tests check there is no polling)

var tree: Tree
var details: RichTextLabel


func _init() -> void:
	name = "missions_app"
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	var split := VSplitContainer.new()
	split.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(split)

	tree = Tree.new()
	tree.name = "missions_list"
	tree.columns = 3
	tree.column_titles_visible = true
	tree.set_column_title(0, "Employer")
	tree.set_column_title(1, "Pay")
	tree.set_column_title(2, "Description")
	tree.set_column_expand_ratio(2, 3)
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

	details = RichTextLabel.new()
	details.name = "mission_details"
	details.bbcode_enabled = false
	details.selection_enabled = true
	details.custom_minimum_size = Vector2(0, 120)
	details.size_flags_vertical = Control.SIZE_EXPAND_FILL
	details.add_theme_stylebox_override("normal", _glass_box())
	split.add_child(details)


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
	if t.begins_with("mission.") or t.begins_with("session."):
		refresh()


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
	if selected >= 0 and selected < rows.size():
		_show(selected)
	else:
		_clear()


## Selects a row and shows its details. Returns the text shown, or "" when there is no such row.
func open(row: int) -> String:
	if row < 0 or row >= rows.size():
		return ""
	var item := tree.get_root().get_child(row)
	tree.set_block_signals(true)
	tree.set_selected(item, 0)
	tree.set_block_signals(false)
	_show(row)
	return details_text


func _show(row: int) -> void:
	selected = row
	var r: Dictionary = rows[row]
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


func _clear() -> void:
	selected = -1
	details_text = ""
	details.text = "No mission selected" if not rows.is_empty() else "No missions"


# ---- bot ("ui missions" in main.gd) --------------------------------------------------

## rows=<n>, then row|index|employer|pay|description per row the list shows.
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
