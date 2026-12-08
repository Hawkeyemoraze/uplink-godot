# ReImagined (Godot front end): the Browser app (apps/browser) shows the remote screen the core has open
# and logs in, opens menu options and goes back through its own controls.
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
		desk.bot("newagent gdbrowser")
		for i in 600:
			await Engine.get_main_loop().process_frame
			if desk.client.result("game.state").get("running", false):
				break
	for i in 5:
		await Engine.get_main_loop().process_frame


func after() -> void:
	if is_instance_valid(desk):
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _state() -> Dictionary:
	var out := {}
	for line in desk.bot("ui app browser state").split("\n", false):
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


func test_shows_the_core_screen_and_follows_it() -> void:
	assert_str(desk.bot("ui open browser")).starts_with("browser|")
	desk.bot("ui app browser refresh")
	var s: Dictionary = desk.client.result("remote.screen")
	var st := _state()
	assert_str(st["connected"]).is_equal("1" if s.get("connected", false) else "0")
	if s.get("connected", false):
		assert_str(st["kind"]).is_equal(str(s["kind"]))
		assert_str(st["title"]).is_equal(str(s["title"]))
	_connect_to("InterNIC")
	desk.client.run("connection.disconnect")
	await _wait_frames(25)      # the app follows the core without being told
	assert_str(_state()["kind"]).is_equal("not_connected")
	# disconnected: Back leaves the gateway's disconnected screen for your own links
	var back: String = desk.bot("ui app browser back")
	assert_str(back).contains("kind=own_links\n")
	assert_str(back).contains("links_type=player\n")
	assert_str(desk.bot("ui app browser back")).starts_with("error:")
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_log_in_open_an_option_and_go_back() -> void:
	desk.bot("ui open browser")
	var ip := _connect_to("Uplink Internal Services")
	if ip == "":
		return
	await _wait_frames(40)      # the login screen builds its boxes
	desk.bot("ui app browser refresh")
	var st := _state()
	assert_bool(["userid", "password"].has(st["kind"])).override_failure_message("kind " + st["kind"]).is_true()
	assert_str(st["login_shown"]).is_equal("1")
	var handle := str(desk.client.result("game.state")["handle"])
	var bad: String = desk.bot("ui app browser login %s wrong-password" % handle)
	assert_str(bad).contains("code=refused\n")
	var ok: String = desk.bot("ui app browser login %s bot" % handle)
	assert_str(ok).contains("code=\n")
	await _wait_frames(5)
	st = _state()
	assert_str(st["kind"]).is_equal("menu")
	assert_str(st["kind"]).is_equal(str(desk.client.result("remote.screen")["kind"]))
	var options: Array = desk.client.result("remote.options")["options"]
	assert_int(int(st["rows"])).is_equal(options.size())
	var pick := -1
	for i in options.size():
		if options[i]["allowed"]:
			pick = i
			break
	if pick < 0:
		return
	var menu_screen := int(desk.client.result("remote.screen")["screen"])
	var opened: String = desk.bot("ui app browser open %d" % pick)
	assert_str(opened).contains("code=\n")
	assert_int(int(desk.client.result("remote.screen")["screen"])).is_not_equal(menu_screen)
	desk.client.run("connection.disconnect")


func test_crack_fills_the_login_and_logs_in() -> void:
	desk.bot("ui open browser")
	var has := false
	for it: Dictionary in desk.client.result("software.list").get("items", []):
		if str(it.get("title", "")) in ["Password_Breaker", "Dictionary_Hacker"]:
			has = true
	if not has:
		# suites share one game: earlier ones may have spent the starting credits
		OS.set_environment("RI_CHEATS", "1")
		desk.bot("cheat credits10k")
		OS.set_environment("RI_CHEATS", "0")
		var b: Dictionary = desk.client.run("shop.buy", {"title": "Password_Breaker"})
		assert_bool(b.get("ok", false)).override_failure_message(JSON.stringify(b)).is_true()
	# the game's practice target: a slow trace (30) behind a long bounce route, so the cracker
	# finishes first on a slow machine too; admin's password is "rosebud"
	var ip := _connect_to("Uplink Test Machine", 16)
	if ip == "":
		return
	var st := {}
	for i in 30:
		await _wait_frames(10)
		desk.bot("ui app browser refresh")
		st = _state()
		if st["kind"] == "message" and st["continue_shown"] == "1":
			desk.bot("ui app browser continue")
		elif st["kind"] == "userid" or st["kind"] == "password":
			break
	assert_str(st["crack_enabled"]).override_failure_message(str(st)).is_equal("1")
	var r: String = desk.bot("ui app browser crack")
	assert_str(r).contains("code=\n")
	assert_str(r).contains("cracking=1\n")
	# normal speed, real time: fast speeds jump the clock ahead days at a time and the connection
	# does not survive that
	desk.client.run("game.speed", {"speed": 1})
	var until := Time.get_ticks_msec() + 60000
	while Time.get_ticks_msec() < until:
		await Engine.get_main_loop().process_frame
		if _state()["cracking"] == "0":
			break
	st = _state()
	assert_str(st["cracking"]).override_failure_message(desk.bot("ui app browser state")).is_equal("0")
	assert_str(st["code"]).override_failure_message(st["status"]).is_equal("")
	assert_str(st["password"]).is_equal("rosebud")
	var ok: String = desk.bot("ui app browser login")
	if st["kind"] == "userid":
		ok = desk.bot("ui app browser login %s %s" % [st["user"], st["password"]])
	else:
		ok = desk.bot("ui app browser login %s" % st["password"])
	assert_str(ok).contains("code=\n")
	desk.client.run("connection.disconnect")


func test_message_screen_shows_its_text_and_continue() -> void:
	desk.bot("ui open browser")
	var ip := _connect_to("Uplink Public Access")
	if ip == "":
		return
	await _wait_frames(20)
	desk.bot("ui app browser refresh")
	var st := _state()
	assert_str(st["kind"]).is_equal("message")
	assert_str(st["continue_shown"]).is_equal("1")
	assert_str(st["continue_text"]).is_equal("OK")
	assert_str(desk.bot("ui app browser message")).contains("Welcome to the Uplink Public Access Server")
	var r: String = desk.bot("ui app browser continue")
	assert_str(r).contains("kind=menu\n")
	assert_str(r).contains("continue_shown=0\n")
	assert_str(desk.bot("ui app browser continue")).starts_with("error:")
	desk.client.run("connection.disconnect")


func test_bad_commands_are_reported() -> void:
	desk.bot("ui open browser")
	assert_str(desk.bot("ui app browser login")).starts_with("error:")
	assert_str(desk.bot("ui app browser fly")).starts_with("error: unknown browser command")


func _wait_state(key: String, want: String, ms: int) -> Dictionary:
	var until := Time.get_ticks_msec() + ms
	var st := _state()
	while Time.get_ticks_msec() < until and st.get(key, "") != want:
		await _wait_frames(5)
		st = _state()
	return st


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


func _has_link(ip: String) -> bool:
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["ip"]) == ip:
			return true
	return false


func test_links_screen_filters_adds_and_deletes() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	assert_str(_connect_to("InterNIC")).is_not_empty()
	desk.bot("ui app browser refresh")
	if _state()["kind"] == "message":
		desk.bot("ui app browser continue")
	var opened: String = desk.bot("ui app browser open Browse/Search")
	assert_str(opened).contains("kind=links\n")
	assert_str(opened).contains("links_type=all\n")
	assert_str(opened).contains("link_action=Add to my links\n")
	var f: String = desk.bot("ui app browser filter International Academic")
	assert_str(f).contains("rows=1\n")
	var row: String = desk.bot("ui app browser rows")
	assert_str(row).contains("International Academic Database")
	var ip: String = row.split("   ")[1].strip_edges()
	if _has_link(ip):        # an earlier run of the shared game added it: start from scratch
		desk.client.run("connection.disconnect")
		desk.client.run("remote.back")
		desk.client.run("link.delete", {"ip": ip})
		assert_str(_connect_to("InterNIC")).is_not_empty()
		desk.bot("ui app browser refresh")
		if _state()["kind"] == "message":
			desk.bot("ui app browser continue")
		desk.bot("ui app browser open Browse/Search")
		desk.bot("ui app browser filter International Academic")
	assert_bool(_has_link(ip)).is_false()
	var added: String = desk.bot("ui app browser link %s" % ip)
	assert_str(added).contains("code=\n")
	assert_str(added).contains("status=Added International Academic Database to your links.\n")
	assert_bool(_has_link(ip)).is_true()                   # what link.add records: the agent's links
	assert_str(desk.bot("ui app browser rows")).contains("(in your links)")
	assert_str(desk.bot("ui app browser link %s" % ip)).starts_with("error:")   # already known: button off
	# your own links while disconnected: Delete link
	desk.client.run("connection.disconnect")
	await _wait_frames(25)
	var own: String = desk.bot("ui app browser back")
	assert_str(own).contains("kind=own_links\n")
	assert_str(own).contains("link_action=Delete link\n")
	desk.bot("ui app browser filter International Academic")
	var gone: String = desk.bot("ui app browser link %s" % ip)
	assert_str(gone).contains("status=Deleted International Academic Database from your links.\n")
	assert_bool(_has_link(ip)).is_false()
	OS.set_environment("RI_CHEATS", "0")


func test_record_database_search_and_change() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	# the database's address from InterNIC, as a player finds it
	if _connect_to("International Academic Database") == "":
		assert_str(_connect_to("InterNIC")).is_not_empty()
		desk.bot("ui app browser refresh")
		if _state()["kind"] == "message":
			desk.bot("ui app browser continue")
		desk.bot("ui app browser open Browse/Search")
		desk.bot("ui app browser filter International Academic")
		var ip: String = desk.bot("ui app browser rows").split("   ")[1].strip_edges()
		desk.bot("ui app browser link %s" % ip)
		assert_str(_connect_to("International Academic Database")).is_not_empty()
	desk.client.run("game.speed", {"speed": 1})
	assert_bool(await _admin_login()).override_failure_message(desk.bot("ui app browser state")).is_true()
	var dialog: String = desk.bot("ui app browser open Search Records")
	assert_str(dialog).contains("kind=dialog\n")
	assert_str(dialog).contains("search_shown=1\n")
	# a name nobody has: the search steps through the records over game time; note one it passes
	var started: String = desk.bot("ui app browser search Nobody Of That Name")
	assert_str(started).contains("record_shown=1\n")
	assert_str(started).contains("searching=1\n")
	var who := ""
	var until := Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < until and who == "":
		await _wait_frames(5)
		var v: Dictionary = desk.client.result("record.view")
		if v.get("searching", false) and int(v.get("index", -1)) >= 4:
			who = str(v.get("name", ""))
	assert_str(who).is_not_empty()
	assert_str(desk.bot("ui app browser record")).contains("name=Searching...\n")
	# back to the menu and search for that person
	desk.bot("ui app browser back")
	desk.bot("ui app browser open Search Records")
	desk.bot("ui app browser search %s" % who)
	var st := await _wait_state("searching", "0", 60000)
	assert_str(st["searching"]).is_equal("0")
	var rec: String = desk.bot("ui app browser record")
	assert_str(rec).contains("name=%s\n" % who)
	assert_str(rec).not_contains("index=-1\n")
	assert_str(rec).contains("field.Other=")
	# change a field through the screen's Commit; the record itself holds it
	desk.bot("cheat opencomp")          # security re-arms on the computer's update
	var saved: String = desk.bot("ui app browser set Other=Uplink bot certificate")
	assert_str(saved).contains("code=\n")
	var view: Dictionary = desk.client.result("record.view")
	assert_str(str(view.get("fields", {}).get("Other", ""))).contains("Uplink bot certificate")
	assert_str(desk.bot("ui app browser record")).contains("field.Other=Uplink bot certificate\n")
	assert_str(desk.bot("ui app browser set Nonsense=1")).starts_with("error:")
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


## Reaches a computer through InterNIC's listing when it is not in the links yet.
func _connect_via_internic(name_part: String) -> String:
	var ip := _connect_to(name_part)
	if ip != "":
		return ip
	if _connect_to("InterNIC") == "":
		return ""
	desk.bot("ui app browser refresh")
	if _state()["kind"] == "message":
		desk.bot("ui app browser continue")
	desk.bot("ui app browser open Browse/Search")
	desk.bot("ui app browser filter %s" % name_part)
	var rows: String = desk.bot("ui app browser rows")
	if not rows.contains("   "):
		return ""
	desk.bot("ui app browser link %s" % rows.split("   ")[1].strip_edges())
	return _connect_to(name_part)


func test_high_security_gate_login_and_cypher() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	desk.client.run("game.speed", {"speed": 1})
	assert_str(_connect_via_internic("Global Criminal Database")).is_not_empty()
	desk.bot("ui app browser refresh")
	if _state()["kind"] == "message":
		desk.bot("ui app browser continue")
	var st := _state()
	assert_str(st["kind"]).override_failure_message(str(st)).is_equal("highsecurity")
	assert_str(st["gate"]).is_equal("highsecurity")
	assert_str(st["proceed_enabled"]).is_equal("0")             # nothing passed yet
	assert_str(st["panel"]).is_equal("highsecurity")             # drawn by panels/highsec_panel.gd
	assert_int(int(st["highsec_total"])).is_greater(1)
	assert_str(desk.bot("ui app browser state")).contains("|cypher|0\n")   # each system says what it is
	var rows: String = desk.bot("ui app browser rows")
	assert_str(rows).contains("UserID / password verification   Locked")
	assert_str(rows).contains("Cypher   Locked")
	assert_str(desk.bot("ui app browser proceed")).starts_with("error:")
	# the login system: its own user ID screen, then back to the gate on its own
	assert_str(desk.bot("ui app browser open UserID / password verification")).contains("kind=userid\n")
	# the computer changes its codes after a failed or suspicious login: read the password right before using it
	var said: String = desk.bot("cheat opencomp")
	var pw := said.substr(said.find("admin password: ") + "admin password: ".length()).strip_edges()
	var back: String = desk.bot("ui app browser login admin %s" % pw)
	assert_str(back).contains("kind=highsecurity\n")
	assert_str(desk.bot("ui app browser rows")).contains("UserID / password verification   Passed")
	var hs: Dictionary = desk.client.result("highsec.systems")
	assert_bool(hs["systems"][0]["passed"]).is_true()          # what the gate itself records
	# the cypher: Decypher locks it over time; Proceed waits for all of it
	desk.bot("cheat credits10k")
	var owned := false
	for it: Dictionary in desk.client.result("software.list").get("items", []):
		owned = owned or str(it["title"]) == "Decypher"
	if not owned:
		var b: Dictionary = desk.client.run("shop.buy", {"title": "Decypher"})
		assert_bool(b.get("ok", false)).override_failure_message(JSON.stringify(b)).is_true()
	var cy: String = desk.bot("ui app browser open 1")
	assert_str(cy).contains("kind=cypher\n")
	var gate: String = desk.bot("ui app browser gate")
	assert_str(gate).contains("tools=Run Decypher\n")
	assert_str(gate).contains("proceed=disabled\n")
	assert_str(desk.bot("ui app browser tool Decypher")).contains("status=Decypher started.\n")
	var locked0 := int(desk.client.result("cypher.view").get("locked", 0))
	var until := Time.get_ticks_msec() + 20000
	while Time.get_ticks_msec() < until and int(desk.client.result("cypher.view").get("locked", 0)) <= locked0:
		await _wait_frames(5)
	await _wait_frames(25)              # the panel follows the cypher without being told
	assert_int(int(desk.client.result("cypher.view").get("locked", 0))).is_greater(locked0)
	gate = desk.bot("ui app browser gate")
	assert_str(gate).not_contains("cypher: 0 of")      # the panel shows the characters locked so far
	var grid: String = desk.bot("ui app browser cypher")    # the grid the panel draws, # = locked
	assert_int(grid.split("\n", false).size()).is_equal(int(desk.client.result("cypher.view").get("height", 0)))
	assert_str(grid).contains("#")
	assert_str(gate).contains("proceed=disabled\n")
	for t: Dictionary in desk.client.result("tools.list").get("tasks", []):
		if str(t.get("name", "")) == "Decypher":
			desk.client.run("tool.close", {"pid": int(t["pid"])})
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


## Presses that turn a lights-out board dark (Gaussian elimination over GF(2), as the cmdhighsec smoke).
func _lights_out_presses(board: Dictionary) -> Array:
	var n := int(board["size"])
	var N := n * n
	var names := []
	names.resize(N)
	var m := []
	for k in N:
		var r := []
		r.resize(N + 1)
		r.fill(0)
		m.append(r)
	for c: Dictionary in board["cells"]:
		var k := int(c["y"]) * n + int(c["x"])
		names[k] = str(c["control"])
		m[k][N] = 1 if c["lit"] else 0
	for y in n:
		for x in n:
			for d: Vector2i in [Vector2i(0, 0), Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
				var px := x + d.x
				var py := y + d.y
				if px >= 0 and py >= 0 and px < n and py < n:
					m[y * n + x][py * n + px] = 1
	var pivots := []
	var row := 0
	for col in N:
		var r := row
		while r < N and m[r][col] == 0:
			r += 1
		if r == N:
			continue
		var t: Array = m[r]
		m[r] = m[row]
		m[row] = t
		for i in N:
			if i != row and m[i][col] == 1:
				for j in N + 1:
					m[i][j] ^= m[row][j]
		pivots.append(col)
		row += 1
	var out := []
	for i in pivots.size():
		if m[i][N] == 1:
			out.append(names[pivots[i]])
	return out


## Security v2 puzzles on a gate are played on their boards: lights-out cells and progression
## registers/choices are buttons that send their puzzle.press control.
func test_security_v2_puzzle_boards_play_by_hand() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	desk.client.run("game.speed", {"speed": 1})
	assert_str(_connect_via_internic("Global Criminal Database")).is_not_empty()
	desk.bot("cheat opencomp")                                    # no trace while we play
	desk.bot("cheat puzzles")
	desk.bot("ui app browser refresh")
	if _state()["kind"] == "message":
		desk.bot("ui app browser continue")
	assert_str(desk.bot("ui app browser rows")).contains("Vault Door PIN lattice   Locked")
	# lights-out: solve it through the board's own buttons
	assert_str(desk.bot("ui app browser open Vault Door PIN lattice")).contains("gate=puzzle\n")
	var v: Dictionary = desk.client.result("puzzle.view")
	assert_str(str(v["kind"])).is_equal("lightsout")
	var b: String = desk.bot("ui app browser board")
	assert_str(b).contains("board=lightsout\n")
	var n := int(v["board"]["size"])
	assert_int(b.count("control=")).is_equal(n * n)
	assert_str(desk.bot("ui app browser press nope")).starts_with("error: no control")
	for ctl: String in _lights_out_presses(v["board"]):
		assert_str(desk.bot("ui app browser press " + ctl)).not_contains("error")
	var until := Time.get_ticks_msec() + 15000
	while Time.get_ticks_msec() < until and not desk.bot("ui app browser rows").contains("Vault Door PIN lattice   Passed"):
		await _wait_frames(10)
		desk.bot("ui app browser refresh")
	assert_str(desk.bot("ui app browser rows")).contains("Vault Door PIN lattice   Passed")
	# progression: a register and its choices; entering one changes the board (solved or an error)
	assert_str(desk.bot("ui app browser open Progression lock")).contains("gate=puzzle\n")
	v = desk.client.result("puzzle.view")
	assert_str(str(v["kind"])).is_equal("progression")
	b = desk.bot("ui app browser board")
	assert_str(b).contains("board=progression\n")
	assert_str(b).contains("|Register 1\n")
	var choices: Array = v["board"]["choices"]
	assert_bool(choices.is_empty()).is_false()
	var before := JSON.stringify(v["board"])
	assert_str(desk.bot("ui app browser press " + str(choices[0]["control"]))).not_contains("error")
	var after: Dictionary = desk.client.result("puzzle.view")
	assert_str(JSON.stringify(after.get("board", {}))).is_not_equal(before)
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	if desk.bot("ui app browser gate").contains("cancel_shown=1"):
		desk.bot("ui app browser cancel")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")
