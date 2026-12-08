# ReImagined (Godot front end): the Status app (apps/status) shows the classic AGENT STATUS screen
# through agent.status: ratings, criminal record, background, awards, and follows a rating change.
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
		desk.bot("newagent gdstatus")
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
	for line in desk.bot("ui app status state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _wait_frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame



func test_status_shows_what_agent_status_reports() -> void:
	assert_str(desk.bot("ui open status")).starts_with("status|")
	var s: Dictionary = desk.client.result("agent.status")
	assert_dict(s).is_not_empty()
	var st := _state()
	assert_str(st["header"]).is_equal("Agent status: %s" % str(s["handle"]))
	assert_str(st["grade"]).is_equal("Grade %d Uplink Agent" % int(s["uplink"]["grade"]))
	assert_str(st["uplink"]).is_equal(str(s["uplink"]["name"]))
	assert_str(st["neuromancer"]).is_equal(str(s["neuromancer"]["name"]))
	assert_str(st["criminal"]).is_equal(str(s["criminal"]["convictions"]).strip_edges().replace("\n", " / "))
	assert_str(st["background"]).is_equal(str(s["background"]))
	assert_int(int(st["awards"])).is_equal(s["awards"].size())
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.bot("ui wm close status")


func test_status_follows_a_rating_change() -> void:
	desk.bot("ui open status")
	var before := int(_state()["refreshes"])
	var grade_before: int = int(desk.client.result("agent.status")["uplink"]["grade"])
	OS.set_environment("RI_CHEATS", "1")
	var r: String = desk.bot("cheat ratingnext")
	OS.set_environment("RI_CHEATS", "0")
	assert_str(r).not_contains("error")
	desk.bot("ui app status refresh")           # the Refresh button
	var s: Dictionary = desk.client.result("agent.status")
	var st := _state()
	assert_int(int(st["refreshes"])).is_greater(before)
	assert_str(st["grade"]).is_equal("Grade %d Uplink Agent" % int(s["uplink"]["grade"]))
	assert_str(st["uplink"]).is_equal(str(s["uplink"]["name"]))
	if grade_before > 1:
		assert_int(int(s["uplink"]["grade"])).is_equal(grade_before - 1)     # a better rating is a lower grade
	assert_str(desk.bot("ui app status nope")).starts_with("error:")
	desk.bot("ui wm close status")
