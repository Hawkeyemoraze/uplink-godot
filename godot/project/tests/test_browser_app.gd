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
	desk.client.run("connection.disconnect")
	await _wait_frames(25)      # the app follows the core without being told
	assert_str(_state()["kind"]).is_equal("not_connected")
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
	var ip := _connect_to("Public Access")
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
