# ReImagined (Godot front end): the Analyser app (apps/analyser) shows the classic CONNECTION ANALYSER
# through analyser.state (the target's security systems) and bypasses one through analyser.bypass,
# which clicks the system on the classic analyser so the bypasser the agent owns aims at it.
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
		desk.bot("newagent gdanalyser")
		for i in 600:
			await Engine.get_main_loop().process_frame
			if desk.client.result("game.state").get("running", false):
				break
	for i in 5:
		await Engine.get_main_loop().process_frame


func after() -> void:
	if is_instance_valid(desk):
		desk.client.run("connection.disconnect")
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _state() -> Dictionary:
	var out := {}
	for line in desk.bot("ui app analyser state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _wait_frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame


## Buys a HUD upgrade or tool from the Uplink shop if the agent lacks it (credits from the cheat menu).
func _ensure_owned(title: String) -> void:
	for it: Dictionary in desk.client.result("shop.list").get("items", []):
		if str(it.get("title", "")) == title and not it.get("owned", false):
			OS.set_environment("RI_CHEATS", "1")
			desk.bot("cheat credits100k")
			OS.set_environment("RI_CHEATS", "0")
			var vs: Array = it.get("versions", [])
			var args := {"title": title}
			if not vs.is_empty():
				args["version"] = vs[vs.size() - 1]["version"]      # the best version on sale
			desk.client.run("shop.buy", args)


func test_not_connected_shows_localhost_only() -> void:
	desk.client.run("connection.disconnect")
	_ensure_owned("HUD_ConnectionAnalysis")
	assert_str(desk.bot("ui open analyser")).starts_with("analyser|")
	desk.bot("ui app analyser refresh")
	var st := _state()
	assert_str(st["installed"]).is_equal("1")
	assert_str(st["connected"]).is_equal("0")
	assert_str(st["systems"]).is_equal("0")
	assert_str(st["route"]).contains("not connected")
	assert_str(desk.bot("ui app analyser bypass")).starts_with("error: bypass disabled")
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_bypass_a_system_through_the_analyser() -> void:
	_ensure_owned("HUD_ConnectionAnalysis")
	for t: String in ["Proxy_Bypass", "Firewall_Bypass", "Monitor_Bypass"]:
		_ensure_owned(t)
	desk.bot("ui open analyser")
	# the first linked computer with a security system the agent has a bypasser for
	var target := {}
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		desk.client.run("connection.disconnect")
		if not desk.client.run("connection.connect", {"ip": l["ip"], "hops": 0}).get("ok", false):
			continue
		for s: Dictionary in desk.client.result("analyser.state").get("systems", []):
			if s.get("secure", false) and float(s.get("bypasser_version", 0)) > 0:
				target = s
				break
		if not target.is_empty():
			break
	assert_dict(target).override_failure_message("no linked computer with a system to bypass").is_not_empty()
	desk.bot("ui app analyser refresh")
	var a: Dictionary = desk.client.result("analyser.state")
	var st := _state()
	assert_str(st["connected"]).is_equal("1")
	assert_str(st["computer"]).is_equal(str(a["computer"]))
	assert_int(int(st["systems"])).is_equal(a["systems"].size())
	# pick the target's row and press Bypass
	var row := -1
	var rows: PackedStringArray = desk.bot("ui app analyser systems").split("\n", false)
	for i in rows.size():
		if rows[i].begins_with("%d|" % int(target["index"])):
			row = i
	assert_int(row).is_greater_equal(0)
	assert_str(desk.bot("ui app analyser select %d" % row)).is_equal("selected=%d\n" % row)
	assert_str(_state()["bypass_enabled"]).is_equal("1")
	var out: String = desk.bot("ui app analyser bypass")
	var after: Dictionary = {}
	for s: Dictionary in desk.client.result("analyser.state").get("systems", []):
		if int(s["index"]) == int(target["index"]):
			after = s
	# the analyser records it: the system is bypassed if the bypasser beats its level, else the app says so
	if float(target["bypasser_version"]) >= float(target["level"]):
		assert_str(out).contains("code=\n")
		assert_bool(after.get("bypassed", false)).is_true()
		assert_str(desk.bot("ui app analyser systems")).contains("Bypassed")
	else:
		assert_str(out).contains("code=too_weak\n")
	# the bypasser runs as a task
	var running := false
	for t: Dictionary in desk.client.result("tools.list").get("tasks", []):
		if str(t.get("name", "")).contains(str(target["bypasser"]).split("_")[0]):
			running = true
	assert_bool(running).is_true()
	desk.client.run("connection.disconnect")
	for t: Dictionary in desk.client.result("tools.list").get("tasks", []):
		if str(t.get("name", "")).contains("Bypass"):
			desk.client.run("tool.close", {"pid": int(t["pid"])})
	await _wait_frames(35)
	assert_str(_state()["connected"]).is_equal("0")
