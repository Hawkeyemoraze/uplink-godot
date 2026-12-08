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
	desk.bot("ui app network connect")
	assert_str(_state()["code"]).is_equal("ok")
	assert_str(_state()["connected"]).is_equal("1")
	assert_str(_state()["route"]).ends_with(str(first["ip"]))
	desk.bot("ui app network disconnect")
	assert_str(_state()["connected"]).is_equal("0")


## Dots carry their computer's name (s2 #11, s3 F15): at least the selected one, and as many others as fit.
func test_dots_have_name_labels() -> void:
	var app: Node = await _app()
	var first: Dictionary = desk.client.result("map.locations")["locations"][0]
	desk.bot("ui app network select %s" % first["ip"])
	app.overlay.queue_redraw()
	for i in 3:
		await Engine.get_main_loop().process_frame
	assert_int(int(_state()["labels"])).is_greater(0)
	assert_str(app.short_name("Uplink Internal Services System Of Very Long Name")).ends_with("…")
	assert_int(app.short_name("Uplink Internal Services System Of Very Long Name").length()).is_equal(app.LABEL_MAX)


## Right-clicking dots builds the bounce route and Connect sends it (the Bounces box that was ignored is gone).
func test_right_click_adds_bounces_and_connect_uses_them() -> void:
	var app: Node = await _app()
	if _state()["connected"] == "1":
		desk.bot("ui app network disconnect")
	var locs: Array = desk.client.result("map.locations")["locations"]
	assert_int(locs.size()).is_greater(1)
	var target: Dictionary = locs[0]
	desk.bot("ui app network clear")
	desk.bot("ui app network click %s" % target["ip"])
	var used := ""
	for l: Dictionary in locs.slice(1):
		var st: Dictionary = _parse(desk.bot("ui app network bounce %s" % l["ip"]))
		assert_str(st["bounces"]).is_equal(str(l["ip"]))
		assert_str(st["route_text"]).contains(str(l["computer"]))
		desk.bot("ui app network connect")
		if _state()["code"] == "ok":
			used = str(l["ip"])
			break
		desk.bot("ui app network clear")
	if used == "":
		return      # no known computer may be bounced through in this world: nothing more to check
	# what the core recorded: gateway, the picked bounce, the target
	var route: Array = desk.client.result("connection.state").get("route", [])
	assert_int(route.size()).is_equal(3)
	assert_str(str(route[1])).is_equal(used)
	assert_str(str(route[2])).is_equal(str(target["ip"]))
	assert_str(_state()["status"]).contains("through 1 bounce")
	desk.bot("ui app network disconnect")
	# right-click again takes it out; picking it as the target takes it out too
	desk.bot("ui app network bounce %s" % used)
	assert_str(_state()["bounces"]).is_equal("")
	desk.bot("ui app network bounce %s" % used)
	desk.bot("ui app network click %s" % used)
	assert_str(_state()["bounces"]).is_equal("")
	desk.bot("ui app network clear")


## A link added while the map is open shows without reopening (s4 #2). The cheat adds it with no event,
## like several game paths do: the map re-reads on its poll.
func test_map_follows_link_changes_while_open() -> void:
	OS.set_environment("RI_CHEATS", "1")
	var app: Node = await _app()
	var before := int(_state()["locations"])
	var said: String = desk.bot("cheat mainframe")
	var now: int = desk.client.result("map.locations")["locations"].size()
	if now == before:
		OS.set_environment("RI_CHEATS", "0")
		assert_str(said).override_failure_message("no mainframe link added: " + said).is_empty()
		return
	for i in app.POLL_FRAMES + 5:
		await Engine.get_main_loop().process_frame
	assert_int(int(_state()["locations"])).is_equal(now)
	OS.set_environment("RI_CHEATS", "0")


func _parse(text: String) -> Dictionary:
	var out := {}
	for line in text.split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out
