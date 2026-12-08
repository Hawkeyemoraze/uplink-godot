extends "res://apps/browser/panels/gate_base.gd"
## ReImagined (Godot front end): a Security v2 puzzle (remote.screen kind "reimagined" with a puzzle.view:
## a system on a high-security gate, or the puzzle after a login on a mainframe). Draws its board, every
## part the player presses being a button that sends its puzzle.press control: lights-out cells (lit
## ones glow; a press flips the cell and its four neighbours) or progression registers (number chips
## with a ? for the next one) and the choices for the active register. Crackers that beat it
## (puzzle.view software) run from the footer; Cancel (puzzle.cancel) goes back to the gate, Proceed
## (puzzle.proceed) passes a system that is not responding.
## Bot (ui app browser <word>): gate | board (lights-out grid, # lit, control=<name>|<caption> per button) |
## press <control> | tool <cracker> | cancel | proceed.
## State: puzzle_kind=<lightsout|progression>, puzzle_state=<playing|granted|offline|done>.

var board_info: Label
var board_box: VBoxContainer
var board_key := ""


func _init() -> void:
	super._init()
	name = "PuzzlePanel"
	board_info = label("", "DimLabel")
	board_info.name = "BoardInfo"
	body.add_child(board_info)
	board_box = VBoxContainer.new()
	board_box.name = "Board"
	board_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	board_box.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	body.add_child(board_box)
	board_box.visible = false
	board_info.visible = false


func kinds() -> PackedStringArray:
	return PackedStringArray(["reimagined"])


## Only a ReImagined screen that is a puzzle (other ReImagined screens keep the Browser's own view).
func claims(_screen: Dictionary) -> bool:
	return run("puzzle.view").get("ok", false)


func gate_kind() -> String:
	return "puzzle"


func _glyph() -> String:
	return "puzzle"


func _tint() -> String:
	return "app:gateway"


func _proceed_cmd() -> String:
	return "puzzle.proceed"


func cancel() -> void:
	act("puzzle.cancel", {})


func _read() -> void:
	var r := run("puzzle.view")
	view = r["result"] if r.get("ok", false) else {}
	var st := str(view.get("state", ""))
	var kind := str(view.get("kind", ""))
	heading.text = str(view.get("name", "Security system"))
	var help: Array = view.get("help", [])
	blurb.text = " ".join(PackedStringArray(help.map(func(x: Variant) -> String: return str(x)))) if not help.is_empty() \
			else "A Security v2 system: beat it by hand on its board or with a cracker."
	info.text = "%s (%s, %s)%s" % [str(view.get("name", "Security system")), kind, st,
			"\n" + str(view.get("status", "")) if str(view.get("status", "")) != "" else ""]
	set_pill({"playing": "Difficulty %d" % int(view.get("difficulty", 0)), "granted": "Granted", "offline": "Not responding", "done": "Done"}.get(st, st),
			{"playing": "warning", "granted": "success", "offline": "info"}.get(st, "text_dim"))
	set_progress(-1)
	var list := []
	for t: Variant in view.get("software", []):
		list.append(["Run " + str(t).replace("_", " "), str(t), {"title": str(t), "screen": true}])
	set_tools(list)
	cancel_button.visible = view.get("can_cancel", false)
	proceed_button.visible = st == "offline"
	proceed_button.disabled = false
	_show_board(view.get("board", {}) if st == "playing" else {}, kind)


## Draws the board: every part the player presses is a button carrying its puzzle.press control.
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
		var card := PanelContainer.new()
		card.theme_type_variation = "GroupBox"
		var grid := GridContainer.new()
		grid.name = "Cells"
		grid.columns = maxi(n, 1)
		grid.add_theme_constant_override("h_separation", Tokens.SPACE_S)
		grid.add_theme_constant_override("v_separation", Tokens.SPACE_S)
		var cells: Array = board.get("cells", [])
		cells.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
			return int(a.get("y", 0)) * 100 + int(a.get("x", 0)) < int(b.get("y", 0)) * 100 + int(b.get("x", 0)))
		var side := clampi(300 / maxi(n, 1), 30, 52)
		for c: Dictionary in cells:
			var lit: bool = c.get("lit", false)
			var b := _board_button("", str(c.get("control", "")), "Lit: press to flip it and its neighbours" if lit else "Dark: press to flip it and its neighbours")
			b.custom_minimum_size = Vector2(side, side)
			b.set_meta("lit", lit)
			_cell_style(b, lit)
			grid.add_child(b)
		card.add_child(grid)
		board_box.add_child(card)
	elif puzzle_kind == "progression":
		board_info.text = "Pick a register, then the number that continues its sequence. Errors %d of %d." % [
				int(board.get("errors", 0)), int(board.get("max_errors", 0))]
		var card := PanelContainer.new()
		card.theme_type_variation = "GroupBox"
		var regs := VBoxContainer.new()
		regs.add_theme_constant_override("separation", Tokens.SPACE_S)
		for r: Dictionary in board.get("registers", []):
			var line := HBoxContainer.new()
			line.add_theme_constant_override("separation", Tokens.SPACE_S)
			var solved: bool = r.get("solved", false)
			var b := _board_button("Register %d" % (int(r.get("index", 0)) + 1), str(r.get("control", "")),
					"Solved" if solved else "Select this register")
			b.custom_minimum_size = Vector2(110, 0)
			if r.get("active", false):
				b.theme_type_variation = "AccentButton"
			line.add_child(b)
			for v: Variant in r.get("shown", []):
				line.add_child(_chip(_num(v), "text", false))
			line.add_child(_chip(str(r.get("answer", "")) if solved else "?", "success" if solved else "focus", true))
			regs.add_child(line)
		card.add_child(regs)
		board_box.add_child(card)
		var active := int(board.get("active", -1))
		if not board.get("choices", []).is_empty():
			board_box.add_child(label("Next value for register %d:" % (active + 1) if active >= 0 else "Next value:", "DimLabel"))
		var choices := HFlowContainer.new()
		choices.name = "Choices"
		choices.add_theme_constant_override("h_separation", Tokens.SPACE_S)
		choices.add_theme_constant_override("v_separation", Tokens.SPACE_S)
		for c: Dictionary in board.get("choices", []):
			var cb := _board_button(_num(c.get("value", "")), str(c.get("control", "")), "Enter this number")
			cb.custom_minimum_size = Vector2(56, 0)
			choices.add_child(cb)
		board_box.add_child(choices)


func _num(v: Variant) -> String:
	return str(int(v)) if (v is float or v is int) else str(v)


## A number chip: a rounded tag, outlined when it is the one to find.
func _chip(text: String, key: String, outlined: bool) -> PanelContainer:
	var p := PanelContainer.new()
	var sb := StyleBoxFlat.new()
	var c := Tokens.c(key)
	sb.bg_color = Color(c, 0.12) if outlined else Tokens.c("surface_raised")
	sb.border_color = Color(c, 0.55) if outlined else Tokens.c("border")
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(Tokens.RADIUS_S)
	sb.content_margin_left = Tokens.SPACE_S
	sb.content_margin_right = Tokens.SPACE_S
	sb.content_margin_top = 2
	sb.content_margin_bottom = 2
	sb.anti_aliasing = true
	p.add_theme_stylebox_override("panel", sb)
	var l := Label.new()
	l.text = text
	l.custom_minimum_size = Vector2(28, 0)
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_color_override("font_color", c)
	p.add_child(l)
	return p


## Lights-out cells: lit ones are glowing accent tiles, dark ones recessed wells.
func _cell_style(b: Button, lit: bool) -> void:
	for st in ["normal", "hover", "pressed", "focus"]:
		var sb := StyleBoxFlat.new()
		sb.set_corner_radius_all(Tokens.RADIUS_CONTROL)
		sb.anti_aliasing = true
		if lit:
			var c := Tokens.c("focus")
			sb.bg_color = c.lightened(0.12) if st == "hover" else (c.darkened(0.12) if st == "pressed" else c)
			sb.shadow_color = Tokens.c("focus_glow")
			sb.shadow_size = 8 if st != "pressed" else 3
			sb.border_color = Color(1, 1, 1, 0.25)
			sb.border_width_top = 1
		else:
			sb.bg_color = Tokens.c("surface_hover") if st == "hover" else (Tokens.c("surface_pressed") if st == "pressed" else Tokens.c("field"))
			sb.border_color = Tokens.c("border_strong")
			sb.set_border_width_all(1)
		if st == "focus":
			sb.draw_center = false
			sb.border_color = Tokens.c("focus")
			sb.set_border_width_all(2)
		b.add_theme_stylebox_override(st, sb)


func _board_button(text: String, control: String, tip: String) -> Button:
	var b := Button.new()
	b.text = text
	b.tooltip_text = tip
	b.name = "Ctl_" + control.validate_node_name()
	b.set_meta("control", control)
	b.pressed.connect(func() -> void: act("puzzle.press", {"control": control}))
	return b


func board_text() -> String:
	if not board_box.visible:
		return "board=none\n"
	var out := "board=%s\ninfo=%s\n" % [str(view.get("kind", "")), board_info.text]
	var grid := board_box.find_child("Cells", true, false)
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


func state() -> String:
	return "puzzle_kind=%s\npuzzle_state=%s\n" % [str(view.get("kind", "")), str(view.get("state", ""))]


func _bot(words: PackedStringArray) -> String:
	match words[0] if words.size() > 0 else "":
		"board":
			return board_text()
		"press":
			# press <control>: a lights-out cell, a register or a choice on the board
			if words.size() < 2:
				return "error: press <control>\n"
			var ctl := " ".join(words.slice(1))     # control names can hold spaces ("ri_b2_lo 0 1")
			for b in board_box.find_children("Ctl_*", "Button", true, false):
				if str(b.get_meta("control")) == ctl:
					return press(b as Button, ctl)
			return "error: no control '%s' on the board\n" % ctl
	return super._bot(words)
