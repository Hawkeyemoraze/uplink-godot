# ReImagined (Godot front end): the Browser's security and gateway panels (apps/browser/panels/security_panel.gd,
# gateway_panel.gd): the security screen switches systems through the screen's own buttons, the gateway exchange
# goes as far as its confirm page and cancels (nothing is bought), the local gateway map moves the gateway to the
# city nearest to where it is.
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
	OS.set_environment("RI_CHEATS", "0")
	if is_instance_valid(desk):
		if desk.client.result("connection.state").get("connected", false):
			desk.client.run("connection.disconnect")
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


func _system(type: String) -> Dictionary:
	for s: Dictionary in desk.client.result("security.view").get("systems", []):
		if str(s.get("type", "")) == type:
			return s
	return {}


func test_security_screen_switches_systems() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	desk.client.run("game.speed", {"speed": 1})
	assert_str(_connect_to("Uplink Internal Services")).is_not_empty()
	await _wait_frames(20)
	assert_bool(await _admin_login()).override_failure_message(desk.bot("ui app browser state")).is_true()
	# Admin leads through a cypher screen (another panel's work): the cheat opens the security page behind it
	assert_str(desk.bot("cheat secscreen")).contains("Security screen open")
	desk.bot("ui app browser refresh")
	var opened: String = desk.bot("ui app browser state")
	assert_str(opened).contains("kind=security\n")
	assert_str(opened).contains("panel=security\n")
	var st := _state()
	var view: Dictionary = desk.client.result("security.view")
	assert_int(int(st["security_systems"])).is_equal(view.get("systems", []).size())
	assert_bool(_system("firewall").is_empty()).is_false()
	desk.bot("cheat opencomp")              # everything off and no trace, right before the changes
	desk.bot("ui app browser refresh")
	assert_bool(_system("firewall").get("enabled", true)).is_false()
	# the firewall's row: Enable, then Disable; the computer's system records each
	var on: String = desk.bot("ui app browser toggle firewall")
	assert_str(on).contains("code=\n")
	assert_bool(_system("firewall").get("enabled", false)).is_true()
	assert_str(on).contains("security.%d=Firewall|" % int(_system("firewall")["index"]))
	var off: String = desk.bot("ui app browser toggle Firewall")
	assert_str(off).contains("code=\n")
	assert_bool(_system("firewall").get("enabled", true)).is_false()
	# a running proxy refuses the next change
	assert_str(desk.bot("ui app browser toggle proxy")).contains("security_proxy=1\n")
	var blocked: String = desk.bot("ui app browser toggle firewall")
	assert_str(blocked).contains("code=blocked\n")
	assert_bool(_system("firewall").get("enabled", true)).is_false()
	assert_str(desk.bot("ui app browser toggle radar")).starts_with("error:")
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.bot("cheat opencomp")              # leave it as the other suites expect: open
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


func test_gateway_exchange_confirms_and_cancels() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	desk.client.run("game.speed", {"speed": 1})
	assert_str(_connect_to("Uplink Internal Services")).is_not_empty()
	await _wait_frames(20)
	assert_bool(await _admin_login()).override_failure_message(desk.bot("ui app browser state")).is_true()
	var opened: String = desk.bot("ui app browser open Gateway upgrades")
	assert_str(opened).contains("kind=changegateway\n")
	assert_str(opened).contains("panel=changegateway\n")
	assert_str(opened).contains("gateway_confirming=0\n")
	var list: Dictionary = desk.client.result("changegateway.list")
	var pending_before := str(list.get("pending", {}).get("name", ""))
	assert_int(int(_state()["gateways"])).is_equal(list.get("gateways", []).size())
	assert_str(_state()["gateway_selected"]).is_equal(str(list.get("current", "")).strip_edges())
	# the cheapest other model
	var pick := {}
	for g: Dictionary in list.get("gateways", []):
		if not g.get("current", false) and (pick.is_empty() or int(g["price"]) < int(pick["price"])):
			pick = g
	assert_bool(pick.is_empty()).is_false()
	var shown: String = desk.bot("ui app browser gateway %d" % int(pick["index"]))
	if int(list.get("balance", 0)) < int(pick["price"]):
		# Upgrade is off and the panel says why (s3 F9)
		assert_str(shown).contains("gateway_upgrade_enabled=0\n")
		assert_str(_state()["gateway_why"]).starts_with("Not enough credits: this exchange costs %d c" % int(pick["price"]))
		desk.bot("cheat credits10k")
		desk.bot("ui app browser refresh")
		shown = desk.bot("ui app browser state")
		assert_str(shown).contains("gateway_why=\n")
	assert_str(shown).contains("gateway_selected=%s\n" % str(pick["name"]).strip_edges())
	assert_int(int(desk.client.result("changegateway.list")["selected"])).is_equal(int(pick["index"]))
	assert_str(desk.bot("ui app browser order")).starts_with("error:")       # nothing to confirm yet
	desk.bot("ui app browser refresh")
	var asked: String = desk.bot("ui app browser upgrade")
	assert_str(asked).contains("code=\n")
	assert_str(asked).contains("gateway_confirming=1\n")
	assert_bool(desk.client.result("changegateway.list").get("confirming", false)).is_true()
	# Cancel: back to the list, nothing ordered (the scheduler holds no new exchange)
	var cancelled: String = desk.bot("ui app browser dontorder")
	assert_str(cancelled).contains("gateway_confirming=0\n")
	assert_str(cancelled).contains("status=Exchange cancelled.\n")
	assert_str(str(desk.client.result("changegateway.list").get("pending", {}).get("name", ""))).is_equal(pending_before)
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


func test_local_gateway_map_moves_the_gateway() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	assert_str(_connect_to("Uplink Public Access")).is_not_empty()
	await _wait_frames(10)
	var where: Dictionary = desk.client.result("gateway.location")
	var nearest := str(where.get("nearest", ""))
	assert_str(nearest).is_not_empty()
	assert_str(desk.bot("cheat gatewaymap")).contains("map open")
	desk.bot("ui app browser refresh")
	var st := _state()
	assert_str(st["kind"]).is_equal("nearestgateway")
	assert_str(st["panel"]).is_equal("nearestgateway")
	assert_int(int(st["cities"])).is_equal(desk.client.result("nearestgateway.list").get("cities", []).size())
	assert_str(desk.bot("ui app browser city Atlantis")).starts_with("error:")
	# the city nearest to where the gateway is: the smallest move there is
	var moved: String = desk.bot("ui app browser city %s" % nearest)
	assert_str(moved).contains("code=\n")
	assert_str(moved).contains("status=Your gateway is now in %s.\n" % nearest)
	assert_str(moved).not_contains("kind=nearestgateway\n")          # the screen went on
	assert_str(str(desk.client.result("gateway.location").get("city", ""))).is_equal(nearest)
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


func test_gateway_upgrade_reason_lines() -> void:
	var GatewayPanel := load("res://apps/browser/panels/gateway_panel.gd")
	assert_str(GatewayPanel.upgrade_reason({}, {})).starts_with("Select a gateway")
	assert_str(GatewayPanel.upgrade_reason({"current": true, "affordable": true}, {})).is_equal("This is the gateway you have.")
	assert_str(GatewayPanel.upgrade_reason({"price": 8750, "affordable": false}, {"balance": 3600})).is_equal(
			"Not enough credits: this exchange costs 8750 c and you have 3600 c (5150 c short).")
	assert_str(GatewayPanel.upgrade_reason({"price": 100, "affordable": true}, {"balance": 3600})).is_empty()
