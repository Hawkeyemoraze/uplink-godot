# ReImagined (Godot front end): the Gateway app (apps/gateway) shows what gateway.state reports
# and follows purchases.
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
		desk.bot("newagent gdgateway")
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
	for line in desk.bot("ui app gateway state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func test_gateway_shows_what_the_core_reports() -> void:
	assert_str(desk.bot("ui open gateway")).starts_with("gateway|")
	var g: Dictionary = desk.client.result("gateway.state")
	var st := _state()
	assert_str(st["code"]).is_equal("")
	assert_str(st["model"]).is_equal(str(g["model"]["name"]).strip_edges())
	# CPU as a rating, not "60 Ghz"; modem name once, speed in the shop's Gq/s (s3 F7, F12)
	assert_str(st["cpu"]).starts_with("Rating %d" % roundi(float(g["cpu"]["rating"])))
	assert_str(st["cpu"]).not_contains("Ghz")
	assert_str(st["modem"]).is_equal("%s, %d Gq/s" % [str(g["modem"]["type"]).get_slice(" (", 0).strip_edges(), int(g["modem"]["speed"])])
	assert_str(st["model"]).is_equal(st["model"].strip_edges())
	assert_int(int(st["parts"])).is_equal(g["hardware"].size())
	# memory in Gq from software.list, not the file count gateway.state calls "used" (s3 F12, F33)
	var sw: Dictionary = desk.client.result("software.list")
	assert_int(int(st["memory_pct"])).is_equal(int(float(sw["used"]) * 100.0 / float(sw["memory"])))
	assert_str(st["memory"]).starts_with("%d / %d Gq used" % [int(sw["used"]), int(sw["memory"])])
	# parts bought but not fitted yet are listed (hardware.list pending)
	var pend: Array = desk.client.result("hardware.list").get("pending", [])
	if pend.is_empty():
		assert_str(st["pending"]).is_equal("-")
	else:
		assert_str(st["pending"]).contains(str(pend[0]["title"]).strip_edges().replace("( ", "(").replace(" )", ")"))
	var listed: String = desk.bot("ui app gateway parts")
	for h: Dictionary in g["hardware"]:
		assert_str(listed).contains(str(h["name"]))
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_refresh_button_and_purchase_event() -> void:
	desk.bot("ui open gateway")
	var before := int(_state()["refreshes"])
	assert_str(desk.bot("ui app gateway refresh")).is_equal("refreshed=%d\n" % (before + 1))
	var hw: Dictionary = desk.client.result("hardware.list")
	var pick := {}
	for item: Dictionary in hw.get("items", []):
		if item["can_buy"] and (pick.is_empty() or int(item["cost"]) < int(pick["cost"])):
			pick = item
	if pick.is_empty():
		return
	desk.client.run("hardware.buy", {"item": pick["title"]})
	desk.client.poll()
	await Engine.get_main_loop().process_frame
	assert_int(int(_state()["refreshes"])).is_greater(before + 1)
	if not desk.client.result("hardware.list").get("pending", []).is_empty():
		assert_str(_state()["pending"]).is_not_equal("-")
		assert_str(_state()["status"]).contains("waiting to be fitted")


func test_upgrade_opens_the_shop_and_bad_command_is_reported() -> void:
	desk.bot("ui open gateway")
	var r: String = desk.bot("ui app gateway upgrade")
	if desk.desktop.apps.get_app("uplink").get("scene", "") != "":
		assert_str(r).is_equal("opened=uplink\n")
		assert_object(desk.desktop.wm.window("uplink")).is_not_null()
		desk.bot("ui wm close uplink")
	assert_str(desk.bot("ui app gateway fly")).starts_with("error: unknown gateway command")


func test_memory_tab_lists_and_deletes_a_file() -> void:
	desk.bot("ui open gateway")
	var items: Array = desk.client.result("software.list").get("items", [])
	if not items.any(func(it: Dictionary) -> bool: return str(it["title"]) == "File_Deleter"):
		desk.client.run("shop.buy", {"title": "File_Deleter"})
	# something to delete: Trace_Tracker from the shop
	var b: Dictionary = desk.client.run("shop.buy", {"title": "Trace_Tracker"})
	if not b.get("ok", false):
		return            # no money or no room in this shared game: nothing to check
	desk.bot("ui app gateway refresh")
	assert_str(desk.bot("ui app gateway files")).contains("Trace_Tracker")
	# another suite may have bought one too: count the copies
	var copies := func() -> int:
		return desk.client.result("software.list").get("items", []).filter(func(it: Dictionary) -> bool: return str(it["title"]) == "Trace_Tracker").size()
	var before: int = copies.call()
	var st: String = desk.bot("ui app gateway delete Trace_Tracker")
	assert_str(st).contains("deleting=1\n")
	assert_str(st).contains("status=Deleting Trace_Tracker...\n")
	# File_Deleter works in game time: normal speed, waited in real time
	desk.client.run("game.speed", {"speed": 1})
	var until := Time.get_ticks_msec() + 60000
	while Time.get_ticks_msec() < until and desk.bot("ui app gateway state").contains("deleting=1"):
		await Engine.get_main_loop().process_frame
	st = desk.bot("ui app gateway state")
	assert_str(st).override_failure_message("still deleting: %s\ntools %s\nspeed %s\nsoftware %s\nremote %s" % [st,
			JSON.stringify(desk.client.result("tools.list")), JSON.stringify(desk.client.result("game.speed")),
			JSON.stringify(desk.client.result("software.list")), JSON.stringify(desk.client.result("remote.screen"))]).contains("deleting=0\n")
	assert_str(st).contains("status=Deleted Trace_Tracker.\n")
	# what File_Deleter records: the file is gone from gateway memory, and its task was closed
	assert_int(copies.call()).is_equal(before - 1)
	assert_int(desk.bot("ui app gateway files").count("Trace_Tracker")).is_equal(before - 1)
	assert_str(desk.bot("ui app gateway delete Nothing_Here")).starts_with("error:")
