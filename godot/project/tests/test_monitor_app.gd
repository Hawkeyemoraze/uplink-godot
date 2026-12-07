# ReImagined (Godot front end): the Monitor app (apps/monitor) shows the core's state and
# follows its events.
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
		desk.bot("newagent gdmonitor")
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
	for line in desk.bot("ui app monitor state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func test_monitor_shows_the_agent_and_connection() -> void:
	assert_str(desk.bot("ui open monitor")).starts_with("monitor|")
	var gs: Dictionary = desk.client.result("game.state")
	var st := _state()
	assert_str(st["agent"]).is_equal(str(gs["handle"]))
	assert_str(st["balance"]).is_equal("%d c" % int(gs["balance"]))
	assert_str(st["date"]).is_not_empty()
	assert_str(st["mail"]).is_equal(str(int(gs["messages"])))
	assert_str(st["missions"]).is_equal(str(int(gs["missions"])))
	if gs["remote"]["connected"]:
		assert_str(st["connection"]).contains(str(gs["remote"]["ip"]))
	else:
		assert_str(st["connection"]).is_equal("Not connected")
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_monitor_follows_balance_events() -> void:
	desk.bot("ui open monitor")
	var before := int(_state()["refreshes"])
	# a purchase changes the balance; the monitor hears it through the event stream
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
	assert_int(int(_state()["refreshes"])).is_greater(before)
	assert_str(_state()["balance"]).is_equal("%d c" % int(desk.client.result("game.state")["balance"]))
