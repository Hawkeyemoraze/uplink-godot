# ReImagined (Godot front end): app windows follow the active palette (light, dark, high contrast).
# The bare Tokens.TEXT / DANGER / ... constants are the DARK palette: near-white text on a light
# window made the contract board, Finance rows and status lines unreadable. Apps use Tokens.c(key)
# (or Tokens.text() ...) instead; a line that really wants the fixed dark colour says
# "fixed palette" (the world map, drawn over a dark image). Labels are coloured with a font_color
# override, not modulate: modulate multiplies, and dark text times red is still dark.
extends GdUnitTestSuite

const DIRS := ["res://apps", "res://scripts/apps"]
const DARK_CONSTANT := "\\bTokens\\.(TEXT|TEXT_DIM|TEXT_DISABLED|TEXT_INVERSE|DANGER|SUCCESS|WARNING|INFO|FOCUS|FOCUS_GLOW|SURFACE|SURFACE_RAISED|SURFACE_HOVER|SURFACE_PRESSED|SCRIM|SELECTION|BORDER|BORDER_STRONG|HIGHLIGHT|FIELD|WINDOW)\\b"
const LABEL_MODULATE := "\\b(status|summary|header|trace_info)\\.modulate\\s*=\\s*Tokens"


func _scripts(dir: String, out: Array[String]) -> void:
	var d := DirAccess.open(dir)
	if d == null:
		return
	for f in d.get_files():
		if f.ends_with(".gd"):
			out.append(dir.path_join(f))
	for sub in d.get_directories():
		_scripts(dir.path_join(sub), out)


func _hits(pattern: String) -> PackedStringArray:
	var re := RegEx.create_from_string(pattern)
	var files: Array[String] = []
	for d: String in DIRS:
		_scripts(d, files)
	var out := PackedStringArray()
	for f in files:
		var lines := FileAccess.get_file_as_string(f).split("\n")
		for i in lines.size():
			if re.search(lines[i]) != null and not lines[i].contains("fixed palette"):
				out.append("%s:%d: %s" % [f, i + 1, lines[i].strip_edges()])
	return out


func test_apps_use_the_active_palette_not_dark_constants() -> void:
	var hits := _hits(DARK_CONSTANT)
	assert_int(hits.size()).override_failure_message("\n".join(hits)).is_equal(0)


func test_labels_are_not_coloured_with_modulate() -> void:
	var hits := _hits(LABEL_MODULATE)
	assert_int(hits.size()).override_failure_message("\n".join(hits)).is_equal(0)


func test_the_scan_finds_the_app_scripts() -> void:
	var files: Array[String] = []
	for d: String in DIRS:
		_scripts(d, files)
	assert_int(files.size()).is_greater(10)
