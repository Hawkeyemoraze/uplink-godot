# ReImagined (Godot front end): the game's part of the menu bar (scripts/game_bar.gd): the trace
# alarm pill and its toasts, the game speed control and View items, Ctrl+D, and the game-over sheet
# on the start screen (game.over).
extends GdUnitTestSuite

var desk: Node


func before() -> void:
	desk = load("res://main.tscn").instantiate()
	Engine.get_main_loop().root.add_child(desk)
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.frame_tex != null:
			break
	await _ensure_session("gdgamebar")


func after() -> void:
	OS.set_environment("RI_CHEATS", "0")
	if is_instance_valid(desk):
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _ensure_session(handle: String) -> void:
	if not desk.client.result("game.state").get("running", false):
		desk.bot("newagent " + handle)
		for i in 600:
			await Engine.get_main_loop().process_frame
			if desk.client.result("game.state").get("running", false):
				break
	for i in 5:
		await Engine.get_main_loop().process_frame


func _kv(text: String) -> Dictionary:
	var out := {}
	for line in text.split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _status() -> Dictionary:
	return _kv(desk.bot("ui status"))


func _frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame


## Connects to a running computer in the links with one bounce; "" when none would take us.
func _connect() -> String:
	if desk.client.result("connection.state").get("connected", false):
		desk.client.run("connection.disconnect")
	var gw := str(desk.client.result("connection.state")["gateway"])
	var links: Array = desk.client.result("links.list").get("links", [])
	# InterNIC first: every agent knows it and it traces (trace begin works there)
	links.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return str(a["computer"]).contains("InterNIC") and not str(b["computer"]).contains("InterNIC"))
	for l: Dictionary in links:
		var ip := str(l["ip"])
		if ip == gw:
			continue
		if desk.client.run("connection.connect", {"ip": ip, "hops": 1}).get("ok", false):
			await _frames(3)
			return ip
	return ""


func test_speed_control_sets_and_follows_game_speed() -> void:
	desk.client.run("connection.disconnect")
	await _frames(3)
	var st := _status()
	assert_str(st["speed_shown"]).is_equal("1")
	assert_str(desk.bot("ui speed 2")).contains("speed=2")
	assert_int(int(desk.client.result("game.speed")["speed"])).is_equal(2)
	# a change from elsewhere (the HUD, a script) shows through the game.speed event
	desk.client.run("game.speed", {"speed": 0})
	await _frames(3)
	assert_str(_status()["speed"]).is_equal("0")
	# View menu: the same four speeds as radio items
	var view: String = desk.bot("ui menu open view")
	assert_str(view).contains("Paused|1|1")
	assert_str(view).contains("Mega fast|1|0")
	desk.bot("ui menu close")
	assert_str(desk.bot("ui menu choose view Normal speed")).contains("speed=1")
	assert_int(int(desk.client.result("game.speed")["speed"])).is_equal(1)
	assert_str(_status()["megafast_enabled"]).is_equal("1")


func test_trace_pill_toast_click_and_megafast_while_connected() -> void:
	var ip := await _connect()
	assert_str(ip).is_not_empty()
	assert_str(_status()["megafast_enabled"]).is_equal("0")
	assert_str(desk.bot("ui speed 3")).starts_with("error:")
	assert_str(desk.bot("ui menu open view")).contains("Mega fast|0|0")
	desk.bot("ui menu close")
	assert_str(_status()["trace"]).is_equal("0")
	assert_str(desk.bot("trace begin")).starts_with("ok")
	await _frames(5)
	var st := _status()
	assert_str(st["trace"]).is_equal("1")
	assert_str(st["trace_text"]).starts_with("Trace ")
	assert_str(st["last_toast"]).is_equal("You are being traced")
	assert_str(desk.bot("ui notify list")).contains("You are being traced")
	# the pill raises the Connection window (the Trace Tracker when the agent owns Trace_Tracker)
	var raised := "tracetracker" if desk.game_bar.tracker_version() > 0 else "connection"
	assert_str(desk.bot("ui trace click")).contains("focused=" + raised)
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.bot("trace end")
	await _frames(5)
	assert_str(_status()["trace"]).is_equal("0")
	# Ctrl+D disconnects
	var k: String = desk.bot("ui key ctrl+d")
	assert_str(k).contains("action=disconnect")
	await _frames(3)
	assert_bool(desk.client.result("connection.state").get("connected", true)).is_false()
	assert_str(desk.bot("ui key disconnect")).starts_with("error:")


func test_urgent_pill_past_75_percent() -> void:
	var gb: Node = desk.game_bar
	gb.running = true
	gb.tracing = true
	gb.trace_pct = 80
	gb.trace_left = 4
	gb._show()
	var st := _status()
	assert_str(st["trace_text"]).is_equal("Trace 80%  ·  4 s")
	assert_str(st["trace_urgent"]).is_equal("1")
	gb.tracing = false
	gb._show()
	assert_str(_status()["trace"]).is_equal("0")
	assert_str(_status()["trace_urgent"]).is_equal("0")
	gb.refresh()


func test_traced_cut_alarm_and_connection_and_browser_say_why() -> void:
	desk.bot("ui open connection")
	desk.bot("ui open browser")
	desk.client.run("connection.disconnect")
	await _frames(3)
	# the core sends connection.lost when the remote end cut the link (smoke cmdconnection checks the core)
	desk.client.event.emit({"type": "connection.changed", "data": {"ip": "1.2.3.4", "computer": "", "connected": false, "hops": 0}})
	desk.client.event.emit({"type": "connection.lost", "data": {"ip": "9.9.9.9", "computer": "Test Corp Internal Services Machine", "reason": "traced"}})
	await _frames(2)
	assert_str(_status()["last_toast"]).is_equal("Traced: Test Corp Internal Services Machine cut the connection")
	assert_str(desk.bot("ui notify list")).contains("|danger|")
	var conn: Dictionary = _kv(desk.bot("ui app connection state"))
	assert_str(conn["code"]).is_equal("traced")
	assert_str(conn["status"]).contains("Traced")
	var br: String = desk.bot("ui app browser state")
	assert_str(br).contains("Traced: Test Corp")
	assert_str(br).not_contains("The cracker stopped")
	# a cut by an admin (not a trace) reads differently
	desk.client.event.emit({"type": "connection.lost", "data": {"ip": "9.9.9.9", "computer": "Other Bank", "reason": "remote"}})
	await _frames(2)
	assert_str(_status()["last_toast"]).is_equal("Disconnected by Other Bank")


func test_connection_footer_drops_connected_text_on_disconnect() -> void:
	var ip := await _connect()
	if ip == "":
		return
	desk.bot("ui open connection")
	desk.bot("ui app connection refresh")
	desk.client.run("connection.disconnect")
	await _frames(5)
	var conn: Dictionary = _kv(desk.bot("ui app connection state"))
	assert_str(conn["connected"]).is_equal("0")
	assert_str(conn["status"]).not_contains("Connected to")


func test_game_over_sheet_then_start_a_new_agent() -> void:
	# Game over a throwaway agent, then load the suite's agent back afterwards: later suites share this game
	# and expect the agent (rating, links, missions) the earlier suites built, not a brand-new one.
	var original := str(desk.client.result("game.state").get("handle", ""))
	desk.client.run("session.end")
	await _ensure_session("gdgameover")
	desk.client.run("game.save")          # on file, so Continue lists it (and marks it disavowed)
	OS.set_environment("RI_CHEATS", "1")
	var handle := str(desk.client.result("game.state").get("handle", ""))
	assert_str(desk.bot("gameover hacking into the test suite")).starts_with("ok")
	var st := {}
	for i in 300:
		await Engine.get_main_loop().process_frame
		st = _kv(desk.bot("ui start state"))
		if st.get("game_over", "") != "" and st.get("shown", "") == "1":
			break
	OS.set_environment("RI_CHEATS", "0")
	assert_str(st.get("game_over", "")).is_equal("disavowed")
	assert_str(st["login_card"]).is_equal("0")
	var ev: String = desk.bot("ui events game.over")
	assert_str(ev).contains("\"game.over\"")
	var sheet: String = desk.bot("ui start gameover")
	assert_str(sheet).contains("title=Disavowed by Uplink")
	assert_str(sheet).contains("hacking into the test suite")
	assert_str(sheet).contains("button=Start a new agent")
	# the lost agent is marked in Continue
	assert_str(desk.bot("ui start agents")).contains(handle + "   (disavowed")
	assert_str(desk.bot("ui status")).contains("trace=0")
	st = _kv(desk.bot("ui start newagent"))
	assert_str(st["login_card"]).is_equal("1")
	assert_str(st["tab"]).is_equal("New agent")
	assert_str(st["game_over"]).is_equal("")
	# a new agent from here works (and leaves a session for the suites after this one)
	st = _kv(desk.bot("ui start new gdafterover bot opening=0"))   # as the bot's newagent: later suites log in with "bot"
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.client.result("game.state").get("running", false):
			break
	assert_bool(desk.client.result("game.state").get("running", false)).is_true()
	if original != "":
		desk.client.run("session.end")
		for i in 60:
			await Engine.get_main_loop().process_frame
		var r: Dictionary = desk.client.run("session.load", {"handle": original})
		assert_bool(r.get("ok", false)).override_failure_message("could not load %s back: %s" % [original, r]).is_true()
		for i in 600:
			await Engine.get_main_loop().process_frame
			if desk.client.result("game.state").get("running", false):
				break
	await _ensure_session("gdgamebar2")
