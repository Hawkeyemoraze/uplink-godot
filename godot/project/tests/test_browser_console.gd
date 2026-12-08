# ReImagined (Godot front end): the console screen and the LAN view in the Browser
# (apps/browser/panels/console_panel.gd, lan_panel.gd). The console is typed into through the panel's
# own box and Post; what the console screen records (its directory, its output) is checked through
# console.read. The LAN panel draws lan.state as a graph of buttons; selecting, probing and moving go
# through its own buttons and are checked against LanMonitor's record (lan.state).
extends GdUnitTestSuite

var desk: Node


func before() -> void:
	desk = load("res://main.tscn").instantiate()
	Engine.get_main_loop().root.add_child(desk)
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.frame_tex != null:
			break
	if not desk.client.result("game.state").get("running", false):
		desk.bot("newagent gdconsole")
		for i in 600:
			await Engine.get_main_loop().process_frame
			if desk.client.result("game.state").get("running", false):
				break
	for i in 5:
		await Engine.get_main_loop().process_frame


func after() -> void:
	if is_instance_valid(desk):
		if desk.client.result("connection.state").get("connected", false):
			desk.client.run("connection.disconnect")
		desk.client.run("game.speed", {"speed": 1})
		OS.set_environment("RI_CHEATS", "0")
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _state() -> Dictionary:
	var out := {}
	for line in desk.bot("ui app browser state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _parse(text: String) -> Dictionary:
	var out := {}
	for line in text.split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _connect_to(name_part: String, hops := 0) -> String:
	var c: Dictionary = desk.client.result("connection.state")
	if c.get("connected", false):
		desk.client.run("connection.disconnect")
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["computer"]).contains(name_part):
			var r: Dictionary = desk.client.run("connection.connect", {"ip": l["ip"], "hops": hops})
			if r.get("ok", false):
				return str(l["ip"])
	return ""


func _wait_frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame


func _browser() -> Control:
	desk.bot("ui open browser")
	return desk.find_child("BrowserApp", true, false)


## Continue through message screens up to the login, then log in as admin with the password the
## "opencomp" cheat reports (it also turns the computer's security and trace off).
func _admin_login() -> bool:
	var said: String = desk.bot("cheat opencomp")
	var at := said.find("admin password: ")
	if at < 0:
		return false
	var pw := said.substr(at + "admin password: ".length()).strip_edges()
	for i in 10:
		desk.bot("ui app browser refresh")
		var st := _state()
		if st["kind"] == "message" and st["continue_shown"] == "1":
			desk.bot("ui app browser continue")
		elif st["kind"] == "userid" or st["kind"] == "password":
			break
	return desk.bot("ui app browser login admin %s" % pw).contains("kind=menu\n")


func _console_idle(ms: int) -> Dictionary:
	var until := Time.get_ticks_msec() + ms
	var st := _state()
	while Time.get_ticks_msec() < until and st.get("console_busy", "1") != "0":
		await _wait_frames(5)
		st = _state()
	return st


func test_console_panel_types_and_reads() -> void:
	OS.set_environment("RI_CHEATS", "1")
	assert_object(_browser()).is_not_null()
	desk.client.run("game.speed", {"speed": 1})
	if _connect_to("Uplink Test Machine") == "":
		desk.bot("cheat lanlinks")
		assert_str(_connect_to("Uplink Test Machine")).is_not_empty()
	assert_bool(await _admin_login()).override_failure_message(desk.bot("ui app browser state")).is_true()
	var opened: String = desk.bot("ui app browser open Console")
	assert_str(opened).contains("kind=console\n")
	assert_str(opened).contains("panel=console\n")
	assert_str(opened).contains("console_post_enabled=1\n")
	assert_str(opened).contains("console_prompt=/:>\n")
	# help: the console prints its command list over time
	var typed: String = desk.bot("ui app browser type help")
	assert_str(typed).contains("code=\n")
	var st := await _console_idle(30000)
	assert_str(st["console_busy"]).is_equal("0")
	assert_str(desk.bot("ui app browser output")).contains("Available commands")
	# cd usr, then dir: the console's own directory and listing
	desk.bot("ui app browser type cd usr")
	st = await _console_idle(30000)
	var read: Dictionary = desk.client.result("console.read")
	assert_str(str(read.get("dir", ""))).is_equal("usr")
	assert_str(st["console_dir"]).is_equal("usr")
	assert_str(st["console_prompt"]).is_equal("usr:>")
	desk.bot("ui app browser type dir")
	await _console_idle(30000)
	var out: String = desk.bot("ui app browser output")
	assert_str(out).contains("Directory listing for USR:")
	var lines: Array = desk.client.result("console.read").get("lines", [])
	assert_str(out.strip_edges()).is_equal("\n".join(PackedStringArray(lines.map(func(l: Variant) -> String: return str(l)))).strip_edges())
	assert_str(desk.bot("ui app browser type")).starts_with("error:")
	assert_str(desk.bot("ui app browser fly")).starts_with("error:")
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	# the Browser's Back is the console's Close: its next page (the menu)
	assert_str(desk.bot("ui app browser back")).contains("kind=menu\n")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


## Connects to a LAN (cheat lanlinks makes every LAN known) and opens it with opencomp.
func _connect_lan() -> String:
	desk.bot("cheat lanlinks")
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if not str(l["computer"]).contains("Local Area Network"):
			continue
		var r: Dictionary = desk.client.run("connection.connect", {"ip": l["ip"], "hops": 0})
		if not r.get("ok", false):
			continue
		var s: Dictionary = desk.client.run("lan.state")
		if s.get("ok", false) and int(s["result"].get("current", -1)) >= 0:
			desk.bot("cheat opencomp")
			return str(l["ip"])
		desk.client.run("connection.disconnect")
	return ""


func _owns(title: String) -> bool:
	for it: Dictionary in desk.client.result("software.list").get("items", []):
		if str(it.get("title", "")) == title:
			return true
	return false


func _lan() -> Dictionary:
	return desk.client.result("lan.state")


func test_lan_panel_draws_selects_probes_and_moves() -> void:
	OS.set_environment("RI_CHEATS", "1")
	var browser := _browser()
	assert_object(browser).is_not_null()
	assert_int(browser.overlays.size()).is_greater(0)          # the Browser loaded it as an overlay (wants_screen)
	desk.client.run("game.speed", {"speed": 1})
	desk.bot("cheat credits100k")
	assert_str(_connect_lan()).is_not_empty()
	if not _lan().get("lan_view", false):
		var v: Dictionary = desk.client.run("shop.buy", {"title": "HUD_LANView"})
		if str(v.get("error", {}).get("code", "")) == "no_memory":
			desk.bot("cheat hardware")
			v = desk.client.run("shop.buy", {"title": "HUD_LANView"})
		assert_bool(v.get("ok", false)).override_failure_message(str(v)).is_true()
	if not _owns("LAN_Probe"):
		var b: Dictionary = desk.client.run("shop.buy", {"title": "LAN_Probe"})
		if str(b.get("error", {}).get("code", "")) == "no_memory":
			desk.bot("cheat hardware")          # earlier suites filled this agent's gateway memory
			b = desk.client.run("shop.buy", {"title": "LAN_Probe"})
		assert_bool(b.get("ok", false)).override_failure_message(str(b)).is_true()
	# connected to a LAN, the Browser shows the LAN view above the system's own screen
	desk.bot("ui app browser refresh")
	var bst := _parse(desk.bot("ui app browser state"))
	assert_str(bst["overlay"]).is_equal("lan")
	assert_str(bst["lan_ok"]).is_equal("1")
	var panel: Control = browser.overlay
	assert_bool(panel.is_visible_in_tree()).is_true()
	assert_bool(panel.wants_screen({})).is_true()
	var lan := _lan()
	var router := int(lan["current"])
	var st := _parse(panel.state())
	assert_str(st["lan_ok"]).is_equal("1")
	assert_str(st["lan_current"]).is_equal(str(router))
	assert_int(int(st["lan_systems"])).is_equal(lan["systems"].size())
	assert_int(int(st["lan_buttons"])).is_equal(lan["systems"].size())
	assert_str(st["lan_connect_enabled"]).is_equal("0")       # you are on the selected system
	assert_str(panel.bot(PackedStringArray(["connect"]))).starts_with("error:")
	# a click on the router selects it and opens the classic view behind it
	var sel := _parse(panel.bot(PackedStringArray(["select", str(router)])))
	assert_str(sel["code"]).is_equal("")
	assert_str(sel["lan_selected"]).is_equal(str(router))
	assert_bool(_lan().get("view_open", false)).is_true()
	# probe the router: the probe finds its links (what LAN_Probe records on the LAN)
	var probed := _parse(panel.bot(PackedStringArray(["tool", "LAN_Probe", str(router)])))
	assert_str(probed["code"]).is_equal("")
	var until := Time.get_ticks_msec() + 60000
	while Time.get_ticks_msec() < until and _lan()["links"].size() == 0:
		await _wait_frames(10)
	assert_int(_lan()["links"].size()).is_greater(0)
	await _wait_frames(35)                                   # the panel reads the LAN again on its own
	st = _parse(panel.state())
	assert_int(int(st["lan_links"])).is_equal(_lan()["links"].size())
	assert_int(int(st["lan_buttons"])).is_equal(_lan()["systems"].size())
	# probe a neighbour the router's probe made you aware of; if it can be reached, move there
	var next := -1
	for l: Dictionary in _lan()["links"]:
		var other := int(l["to"]) if int(l["from"]) == router else (int(l["from"]) if int(l["to"]) == router else -1)
		if other >= 0:
			next = other
			break
	if next >= 0:
		var aimed := _parse(panel.bot(PackedStringArray(["tool", "LAN_Probe", str(next)])))
		assert_str(aimed["code"]).is_equal("")
		assert_str(aimed["lan_target"]).is_equal(str(next))     # a click targets even a system you only know exists
		until = Time.get_ticks_msec() + 60000
		var known := false
		while Time.get_ticks_msec() < until and not known:
			await _wait_frames(10)
			for s: Dictionary in _lan()["systems"]:
				if int(s["index"]) == next and str(s["visible"]) in ["type", "full"]:
					known = true
		assert_bool(known).override_failure_message(str(_lan())).is_true()
		panel.read()
		var reach := _parse(panel.bot(PackedStringArray(["select", str(next)])))
		if reach["lan_connect_enabled"] == "1":
			var moved := _parse(panel.bot(PackedStringArray(["connect"])))
			assert_str(moved["code"]).is_equal("")
			assert_str(moved["lan_current"]).is_equal(str(next))
			assert_int(int(_lan()["current"])).is_equal(next)
			var reset := _parse(panel.bot(PackedStringArray(["reset"])))
			assert_str(reset["lan_current"]).is_equal(str(router))
	assert_str(panel.bot(PackedStringArray(["fly"]))).starts_with("error:")
	assert_str(desk.bot("ui app browser lan systems")).not_contains("error")   # the overlay's words through the Browser
	desk.client.run("connection.disconnect")
	desk.bot("ui app browser refresh")
	assert_str(_parse(desk.bot("ui app browser state"))["overlay"]).is_equal("")
	OS.set_environment("RI_CHEATS", "0")
