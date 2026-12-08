# ReImagined (Godot front end): the high-security gate panels (apps/browser/panels/*) against a stub
# Browser that answers their commands, so screens the shared test world rarely reaches (the voice
# print, a finished cypher, an offline puzzle) are checked too. test_browser_app.gd plays the real gate.
extends GdUnitTestSuite

const Tokens := preload("res://shell/theme/tokens.gd")
const ShellTheme := preload("res://shell/theme/shell_theme.gd")


class StubBrowser extends Control:
	var answers := {}        # command -> result Dictionary (missing = refused)
	var ran: Array = []      # [cmd, args] in order
	var status_code := ""
	var refreshed := 0

	func _run(cmd: String, args: Dictionary = {}) -> Dictionary:
		ran.append([cmd, args])
		if answers.has(cmd):
			return {"ok": true, "result": answers[cmd]}
		return {"ok": false, "error": {"code": "wrong_screen", "message": "no"}}

	func _set_status(code: String, _text: String) -> void:
		status_code = code

	func _fail(r: Dictionary) -> void:
		status_code = str(r.get("error", {}).get("code", "error"))

	func refresh() -> void:
		refreshed += 1

	func _press(b: Button, what: String) -> String:
		if b.disabled or not b.is_visible_in_tree():
			return "error: %s is not available on this screen\n" % what
		b.pressed.emit()
		return "pressed=%s\n" % what

	func bot(_a: String) -> String:
		return "state\n"


var browser: StubBrowser


func _panel(file: String) -> Control:
	browser = StubBrowser.new()
	add_child(browser)
	var p: Control = load("res://apps/browser/panels/" + file).new()
	browser.add_child(p)
	p.setup(browser)
	auto_free(browser)
	return p


func _cmds() -> Array:
	return browser.ran.map(func(x: Array) -> String: return x[0])


func test_voice_print_steps_tools_and_access() -> void:
	var p := _panel("voice_panel.gd")
	browser.answers["voice.view"] = {"screen": "analysis", "status": "none", "samples": [0, 5, 40, 12]}
	browser.answers["tools.list"] = {"tasks": []}
	p.show_screen({}, true)
	assert_str(p.gate_kind()).is_equal("voice")
	var g: String = p.bot(PackedStringArray(["gate"]))
	assert_str(g).contains("gate=voice\n")
	assert_str(g).contains("tools=Run Voice Analyser\n")      # nothing recorded yet: start the analyser
	assert_str(g).contains("proceed=disabled\n")
	assert_str(p.bot(PackedStringArray(["proceed"]))).starts_with("error:")
	# the analyser runs: Play replaces Run, and plays into this screen
	browser.answers["tools.list"] = {"tasks": [{"name": "Voice_Analyser", "pid": 7, "state": "ready"}]}
	p.tick()
	assert_str(p.bot(PackedStringArray(["gate"]))).contains("tools=Play recording\n")
	assert_str(p.state()).contains("voice_tool=ready\n")
	browser.answers["tool.play"] = {"pid": 7, "state": "playing"}
	p.bot(PackedStringArray(["tool", "Play", "recording"]))
	assert_array(browser.ran.filter(func(x: Array) -> bool: return x[0] == "tool.play")).has_size(1)
	assert_int(int(browser.ran.filter(func(x: Array) -> bool: return x[0] == "tool.play")[0][1]["pid"])).is_equal(7)
	# passed: Access goes back to the gate
	browser.answers["voice.view"] = {"screen": "analysis", "status": "passed", "samples": [10, 10]}
	p.tick()
	assert_str(p.bot(PackedStringArray(["gate"]))).contains("proceed=Access\n")
	browser.answers["voice.access"] = {"type": 30}
	assert_str(p.bot(PackedStringArray(["proceed"]))).contains("pressed=")
	assert_array(_cmds()).contains(["voice.access"])
	assert_int(browser.refreshed).is_greater(0)
	assert_int(ShellTheme.violations(p).size()).is_equal(0)


func test_cypher_grid_locks_and_proceed() -> void:
	var p := _panel("cypher_panel.gd")
	browser.answers["cypher.view"] = {"locked": 1, "total": 4, "percent": 25, "width": 2, "height": 2, "rows": ["A1", "B2"], "locks": ["#.", ".."]}
	browser.answers["tools.list"] = {"tasks": []}
	p.show_screen({}, true)
	assert_str(p.bot(PackedStringArray(["cypher"]))).is_equal("#.\n..\n")
	assert_str(p.bot(PackedStringArray(["gate"]))).contains("tools=Run Decypher\n")
	# Decypher running: no second Run button
	browser.answers["tools.list"] = {"tasks": [{"name": "Decypher", "pid": 3}]}
	p.tick()
	assert_str(p.bot(PackedStringArray(["gate"]))).contains("tools=\n")
	browser.answers["cypher.view"] = {"locked": 4, "total": 4, "percent": 100, "width": 2, "height": 2, "rows": ["A1", "B2"], "locks": ["##", "##"]}
	p.tick()
	assert_str(p.bot(PackedStringArray(["gate"]))).contains("proceed=Proceed\n")
	browser.answers["cypher.proceed"] = {"type": 30}
	p.bot(PackedStringArray(["proceed"]))
	assert_array(_cmds()).contains(["cypher.proceed"])


func test_high_security_rows_open_and_proceed() -> void:
	var p := _panel("highsec_panel.gd")
	browser.answers["highsec.systems"] = {"computer": "Vault", "passed": 1, "all_passed": false, "systems": [
			{"index": 0, "name": "Login", "passed": true, "level": 1, "kind": "userid"},
			{"index": 1, "name": "Voice", "passed": false, "level": 10, "kind": "voice"}]}
	p.show_screen({}, true)
	assert_str(p.rows_text()).is_equal("0|Login   Passed\n1|Voice   Locked\n")
	assert_str(p.state()).contains("highsec.1=Voice|voice|0\n")
	assert_str(p.bot(PackedStringArray(["open", "Login"]))).starts_with("error:")   # passed already
	assert_str(p.bot(PackedStringArray(["open", "nope"]))).starts_with("error: no option")
	browser.answers["highsec.open"] = {"type": 27}
	p.bot(PackedStringArray(["open", "1"]))
	var opened: Array = browser.ran.filter(func(x: Array) -> bool: return x[0] == "highsec.open")
	assert_int(int(opened[0][1]["index"])).is_equal(1)
	assert_str(p.bot(PackedStringArray(["gate"]))).contains("proceed=disabled\n")
	assert_int(ShellTheme.violations(p).size()).is_equal(0)


func test_offline_puzzle_proceeds_and_claims_only_puzzles() -> void:
	var p := _panel("puzzle_panel.gd")
	assert_bool(p.claims({})).is_false()                    # a ReImagined screen that is no puzzle
	browser.answers["puzzle.view"] = {"name": "Lattice", "kind": "lightsout", "state": "offline", "software": ["VDPIN_Breaker"],
			"can_cancel": true, "board": {}}
	assert_bool(p.claims({})).is_true()
	p.show_screen({}, true)
	var g: String = p.bot(PackedStringArray(["gate"]))
	assert_str(g).contains("tools=Run VDPIN Breaker\n")
	assert_str(g).contains("proceed=Proceed\n")
	assert_str(g).contains("cancel_shown=1\n")
	assert_str(p.bot(PackedStringArray(["board"]))).is_equal("board=none\n")
	browser.answers["puzzle.proceed"] = {"type": 30}
	p.bot(PackedStringArray(["proceed"]))
	assert_array(_cmds()).contains(["puzzle.proceed"])
