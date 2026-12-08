extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): the console screen (remote.screen kind "console") in the Browser:
## the console's output (console.read), a command box with the console's prompt and Post
## (console.type). The console prints over game time, so the panel reads it again while it is busy.
## Leave it with the Browser's Back (the console's Close) or by typing exit.
## Bot: type <command> | output | read.

const POLL_FRAMES := 10

var output: TextEdit
var prompt_label: Label
var command_edit: LineEdit
var post_button: Button
var busy_label: Label
var console := {}            # console.read
var reads := 0


func _init() -> void:
	super()
	name = "ConsolePanel"
	var frame := PanelContainer.new()
	frame.name = "ConsoleFrame"
	frame.size_flags_vertical = Control.SIZE_EXPAND_FILL
	var sb := StyleBoxFlat.new()
	sb.bg_color = Tokens.c("field")
	sb.border_color = Tokens.c("border")
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(Tokens.RADIUS_M)
	sb.set_content_margin_all(Tokens.SPACE_S)
	frame.add_theme_stylebox_override("panel", sb)
	output = TextEdit.new()
	output.name = "Output"
	output.editable = false
	output.context_menu_enabled = true
	output.wrap_mode = TextEdit.LINE_WRAPPING_BOUNDARY
	output.tooltip_text = "What the console printed"
	output.size_flags_vertical = Control.SIZE_EXPAND_FILL
	output.custom_minimum_size = Vector2(0, 220)
	var mono := SystemFont.new()
	mono.font_names = PackedStringArray(["SF Mono", "Menlo", "Cascadia Mono", "Consolas", "DejaVu Sans Mono", "Liberation Mono", "monospace"])
	output.add_theme_font_override("font", mono)
	output.add_theme_color_override("font_readonly_color", Tokens.c("text"))
	output.add_theme_color_override("font_color", Tokens.c("text"))
	output.add_theme_stylebox_override("normal", StyleBoxEmpty.new())
	output.add_theme_stylebox_override("read_only", StyleBoxEmpty.new())
	frame.add_child(output)
	add_child(frame)

	var row := HBoxContainer.new()
	row.name = "CommandRow"
	row.add_theme_constant_override("separation", Tokens.SPACE_S)
	prompt_label = Label.new()
	prompt_label.name = "Prompt"
	prompt_label.add_theme_font_override("font", mono)
	prompt_label.add_theme_color_override("font_color", Tokens.c("text_dim"))
	row.add_child(prompt_label)
	command_edit = LineEdit.new()
	command_edit.name = "Command"
	command_edit.placeholder_text = "help"
	command_edit.tooltip_text = "A console command: help, dir, cd <dir>, delete, run <program>, shutdown, disconnect, exit"
	command_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	command_edit.add_theme_font_override("font", mono)
	command_edit.text_submitted.connect(func(_t: String) -> void: post())
	row.add_child(command_edit)
	post_button = button("Post", "Send the command to the console", post)
	post_button.theme_type_variation = "AccentButton"
	row.add_child(post_button)
	add_child(row)

	busy_label = label("", "DimLabel")
	busy_label.name = "ConsoleBusy"
	add_child(busy_label)


func kinds() -> PackedStringArray:
	return PackedStringArray(["console"])


func show_screen(_screen: Dictionary, first: bool) -> void:
	if first:
		command_edit.text = ""
	read()
	if first and is_inside_tree():
		command_edit.grab_focus.call_deferred()


## Reads the console again and draws its lines, prompt and whether it is still printing.
func read() -> void:
	reads += 1
	var r := run("console.read")
	if not r.get("ok", false):
		console = {}
		output.text = ""
		prompt_label.text = ""
		busy_label.text = ""
		post_button.disabled = true
		return
	console = r["result"]
	var lines: Array = console.get("lines", [])
	var text := "\n".join(PackedStringArray(lines.map(func(l: Variant) -> String: return str(l))))
	if output.text != text:
		output.text = text
		output.scroll_vertical = output.get_line_count()
	prompt_label.text = "%s:>" % str(console.get("dir", "/"))
	busy_label.text = "Working..." if console.get("busy", false) else ""
	post_button.disabled = false


func post() -> void:
	var cmd := command_edit.text.strip_edges()
	if cmd == "":
		set_status("bad_args", "Type a command first (help lists them)")
		return
	var r := run("console.type", {"command": cmd})
	if not r.get("ok", false):
		fail(r)
		return
	set_status("", "")
	command_edit.text = ""
	read()


func _process(_delta: float) -> void:
	if not is_visible_in_tree() or browser == null or Engine.get_process_frames() % POLL_FRAMES != 0:
		return
	if console.get("busy", false):
		read()
		if not console.get("busy", true) or console.is_empty():
			reload()        # exit, disconnect and shutdown move to another screen once printed


func state() -> String:
	var lines: Array = console.get("lines", [])
	var last := ""
	for i in range(lines.size() - 1, -1, -1):
		if str(lines[i]).strip_edges() != "":
			last = str(lines[i])
			break
	return "console_dir=%s\nconsole_busy=%d\nconsole_lines=%d\nconsole_last=%s\nconsole_prompt=%s\nconsole_post_enabled=%d\nconsole_reads=%d\n" % [
			str(console.get("dir", "")), int(console.get("busy", false)), lines.size(), last, prompt_label.text,
			int(not post_button.disabled), reads]


func bot(words: PackedStringArray) -> String:
	var cmd := words[0] if words.size() > 0 else ""
	match cmd:
		"type":
			if words.size() < 2:
				return "error: type <command>\n"
			command_edit.text = " ".join(words.slice(1))
			return press(post_button, "post")
		"output":
			return output.text + "\n"
		"read":
			read()
			return browser.bot("state")
	return "error: unknown console command '%s' (type|output|read)\n" % cmd
