# ReImagined (Godot front end): the world map app (apps/map, dock "Network") through the shell
# and the bot. Clicks go through the same input handler the mouse uses.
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
		desk.bot("newagent gdmap")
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


func _app() -> Node:
	desk.bot("ui open network")
	await Engine.get_main_loop().process_frame
	return desk.desktop.wm.window("network").find_child("MapApp", true, false)


func _state() -> Dictionary:
	var out := {}
	for line in desk.bot("ui app network state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func test_map_shows_every_location_the_core_lists() -> void:
	var app: Node = await _app()
	assert_object(app).is_not_null()
	var core: Dictionary = desk.client.result("map.locations")
	assert_int(int(_state()["locations"])).is_equal(core["locations"].size())
	assert_int(core["locations"].size()).is_greater(0)
	assert_object(app.map_rect.texture).is_not_null()
	# every dot is drawn inside the map, where the core's coordinates say
	var w: float = app.overlay.size.x
	var h: float = app.overlay.size.y
	assert_float(w).is_greater(0.0)
	for line in desk.bot("ui app network list").split("\n", false):
		var f: PackedStringArray = line.split("|")
		assert_int(int(f[4])).is_between(0, int(w))
		assert_int(int(f[5])).is_between(0, int(h))
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_clicking_a_dot_selects_it() -> void:
	await _app()
	var first: Dictionary = desk.client.result("map.locations")["locations"][0]
	var st: String = desk.bot("ui app network click %s" % first["ip"])
	assert_str(st).contains("selected=%s\n" % first["ip"])
	assert_str(st).contains("info=%s" % first["computer"])
	assert_str(desk.bot("ui app network click 1.2.3.4")).starts_with("error:")


func test_connect_goes_through_the_command_layer() -> void:
	var app: Node = await _app()
	var has_connect: bool = desk.client.run("cmd.list", {"prefix": "connection."}).get("result", {}).get("commands", []).size() > 0
	if not has_connect:
		# connection.* is not in this core yet: the app reports the code and nothing breaks
		app._report(desk.client.run("connection.connect", {"ip": "1.2.3.4"}), "connected")
		assert_str(str(app.status.get_meta("code"))).is_equal("unknown_command")
		return
	if _state()["connected"] == "1":
		desk.bot("ui app network disconnect")
	assert_str(_state()["connected"]).is_equal("0")
	var first: Dictionary = desk.client.result("map.locations")["locations"][0]
	desk.bot("ui app network select %s" % first["ip"])
	desk.bot("ui app network hops 1")
	desk.bot("ui app network connect")
	assert_str(_state()["code"]).is_equal("ok")
	assert_str(_state()["connected"]).is_equal("1")
	assert_str(_state()["route"]).ends_with(str(first["ip"]))
	desk.bot("ui app network disconnect")
	assert_str(_state()["connected"]).is_equal("0")
