extends "res://apps/browser/panels/gate_base.gd"
## ReImagined (Godot front end): the elliptic-curve cypher (remote.screen kind "cypher", one of the
## systems on a high-security gate). Draws the screen's character grid (cypher.view rows / locks):
## characters still cycling are dim, locked ones sit on a blue chip and glow as they lock. Decypher
## (tool.run {title:Decypher, screen:true}) locks them over game time; Proceed (cypher.proceed) once
## all are locked goes back to the gate.
## Bot (ui app browser <word>): gate | tool Decypher | proceed | cypher (the grid, # locked).
## State: cypher_locked=<n>, cypher_total=<n>.

var grid: Control


func _init() -> void:
	super._init()
	name = "CypherPanel"
	grid = Art.new()
	grid.name = "CypherGrid"
	grid.mode = "cypher"
	grid.custom_minimum_size = Vector2(420, 250)
	grid.size_flags_vertical = Control.SIZE_EXPAND_FILL
	grid.mouse_filter = Control.MOUSE_FILTER_IGNORE
	body.add_child(grid)


func kinds() -> PackedStringArray:
	return PackedStringArray(["cypher"])


func gate_kind() -> String:
	return "cypher"


func _glyph() -> String:
	return "cypher"


func _tint() -> String:
	return "app:tools"


func _proceed_cmd() -> String:
	return "cypher.proceed"


func _read() -> void:
	var r := run("cypher.view")
	view = r["result"] if r.get("ok", false) else {}
	var locked := int(view.get("locked", 0))
	var total := int(view.get("total", 0))
	heading.text = "Elliptic-curve cypher"
	blurb.text = "Lock every character of the cypher to pass. Decypher works it out a character at a time."
	info.text = "Elliptic-curve cypher: %d of %d characters locked. Decypher locks them over time." % [locked, total]
	set_progress(float(view.get("percent", 0)))
	var done := total > 0 and locked >= total
	set_pill("Locked" if done else ("%d%%" % int(view.get("percent", 0))), "success" if done else ("warning" if locked > 0 else "text_dim"))
	grid.set_cypher(view.get("rows", []), view.get("locks", []))
	var running := task_pid("Decypher") >= 0
	set_tools([] if done or running else [["Run Decypher", "Decypher", {"title": "Decypher", "screen": true}]])
	if running and not done:
		info.text += " Decypher is running."
	proceed_button.disabled = not done
	proceed_button.tooltip_text = "The cypher is locked: back to the gate" if done else "Lock the whole cypher first"


func state() -> String:
	return "cypher_locked=%d\ncypher_total=%d\n" % [int(view.get("locked", 0)), int(view.get("total", 0))]


func _bot(words: PackedStringArray) -> String:
	if words.size() > 0 and words[0] == "cypher":
		var out := ""
		for l: Variant in view.get("locks", []):
			out += str(l) + "\n"
		return out
	return super._bot(words)
