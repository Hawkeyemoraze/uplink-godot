extends VBoxContainer
## ReImagined (Godot front end): the Status app (apps.json id "status"), the classic local
## "AGENT STATUS" screen: the Uplink grade and rating, the unofficial Neuromancer rating, the
## criminal record, the agent's background and the special-mission awards. Talks to the game
## only through the CoreClient (agent.status, events; docs/reimagined/COMMANDS.md).
## Bot: "ui app status <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null

var header: Label
var rows := {}              # key -> value Label
var awards_list: ItemList
var refresh_button: Button
var status := {}            # last agent.status result
var refreshes := 0
const LINE_H := 22          # one value line: labels centre on the first line of their value


func _init() -> void:
	name = "StatusApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var top := HBoxContainer.new()
	header = Label.new()
	header.name = "Header"
	header.text = "Agent status"
	header.theme_type_variation = "HeaderLabel"
	header.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	top.add_child(header)
	refresh_button = Button.new()
	refresh_button.name = "Refresh"
	refresh_button.text = "Refresh"
	refresh_button.tooltip_text = "Read the agent's status again"
	refresh_button.pressed.connect(refresh)
	top.add_child(refresh_button)
	add_child(top)

	var grid := GridContainer.new()
	grid.name = "Grid"
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", Tokens.SPACE_L)
	grid.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
	# Label/value grid: each label sits on the first line of its value (top-aligned), so a
	# multi-line criminal record no longer looks like part of the row above (s4 #17, #24).
	for pair: Array in [["uplink", "Uplink rating"], ["grade", "Uplink grade"], ["neuromancer", "Neuromancer (unofficial)"],
			["credit", "Credit rating"], ["criminal", "Criminal record"], ["background", "Background"]]:
		var k := Label.new()
		k.text = pair[1]
		k.name = "Label_" + pair[0]
		k.theme_type_variation = "DimLabel"
		k.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		k.custom_minimum_size = Vector2(0, LINE_H)
		k.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
		grid.add_child(k)
		var v := Label.new()
		v.name = "Value_" + pair[0]
		v.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		v.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		v.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		grid.add_child(v)
		rows[pair[0]] = v
	add_child(grid)

	var awards_label := Label.new()
	awards_label.text = "Awards"
	awards_label.theme_type_variation = "DimLabel"
	add_child(awards_label)
	awards_list = ItemList.new()
	awards_list.name = "Awards"
	awards_list.tooltip_text = "Special missions you completed"
	awards_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(awards_list)


## Called by the shell once the window is open.
func shell_ready(desk: Control) -> void:
	desktop = desk
	open(desk.client)


## Attach to a CoreClient (also usable without the shell, e.g. in tests).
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
	if t.begins_with("agent.") or t.begins_with("mission.") or t.begins_with("session.") or t.begins_with("record.") or t == "world.day":
		refresh()


func refresh() -> void:
	refreshes += 1
	status = client.result("agent.status") if client != null else {}
	_show()


func _show() -> void:
	awards_list.clear()
	if status.is_empty():
		for key: String in rows:
			rows[key].text = ""
		header.text = "Agent status"
		rows["grade"].text = "No agent logged in"
		return
	header.text = "Agent status: %s" % str(status.get("handle", ""))
	var up: Dictionary = status.get("uplink", {})
	var nm: Dictionary = status.get("neuromancer", {})
	# Grade counts down as the rating rises (a new agent is grade 16): say which way is up.
	rows["grade"].text = "Grade %d (grade 1 is the top)" % int(up.get("grade", 0))
	rows["uplink"].text = str(up.get("name", ""))
	rows["neuromancer"].text = str(nm.get("name", ""))
	rows["credit"].text = str(int(status.get("credit_rating", 0)))
	var crim: Dictionary = status.get("criminal", {})
	# one conviction per line, without the blank lines the classic text puts between them
	var lines := PackedStringArray()
	for l in str(crim.get("convictions", "None")).split("\n"):
		if l.strip_edges() != "":
			lines.append(l.strip_edges())
	var conv := "\n".join(lines)
	rows["criminal"].text = conv
	rows["criminal"].add_theme_color_override("font_color", Tokens.c("text") if conv == "None" or conv == "" else Tokens.c("danger"))
	rows["background"].text = str(status.get("background", ""))
	for a: Dictionary in status.get("awards", []):
		awards_list.add_item(str(a.get("title", "")))
		awards_list.set_item_tooltip(awards_list.item_count - 1, str(a.get("description", "")))
	if awards_list.item_count == 0:
		awards_list.add_item("No awards yet")
		awards_list.set_item_disabled(0, true)


## Bot: state (every row as key=value, awards count, refreshes) | awards | refresh
func bot(args: String) -> String:
	var cmd := args.strip_edges()
	match cmd:
		"", "state":
			var out := "header=%s\n" % header.text
			for key: String in rows:
				out += "%s=%s\n" % [key, rows[key].text.replace("\n", " / ")]
			return out + "awards=%d\nrefreshes=%d\n" % [status.get("awards", []).size(), refreshes]
		"awards":
			var out := ""
			for a: Dictionary in status.get("awards", []):
				out += "%d|%s\n" % [int(a.get("index", -1)), str(a.get("title", ""))]
			return out
		"refresh":
			refresh_button.pressed.emit()
			return "refreshed=%d\n" % refreshes
	return "error: unknown status command '%s' (state|awards|refresh)\n" % cmd
