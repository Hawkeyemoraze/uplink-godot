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
	var core: Dictionary = desk.client.result("map.locations", {"all": true})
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


## R26/R52: the route built on the map outlives the window and is the Connection app's route too.
func test_route_survives_closing_the_window_and_is_shared_with_connection() -> void:
	await _app()
	if _state()["connected"] == "1":
		desk.bot("ui app network disconnect")
	var locs: Array = desk.client.result("map.locations")["locations"]
	assert_int(locs.size()).is_greater(1)
	desk.bot("ui app network clear")
	desk.bot("ui app network click %s" % locs[0]["ip"])
	desk.bot("ui app network bounce %s" % locs[1]["ip"])
	assert_str(_state()["bounces"]).is_equal(str(locs[1]["ip"]))
	desk.desktop.wm.close("network")
	await Engine.get_main_loop().process_frame
	await _app()
	var st := _state()
	assert_str(st["bounces"]).is_equal(str(locs[1]["ip"]))
	assert_str(st["selected"]).is_equal(str(locs[0]["ip"]))
	# the Connection app shows the same route and target, and its changes reach the map
	desk.bot("ui open connection")
	await Engine.get_main_loop().process_frame
	var conn: String = desk.bot("ui app connection state")
	assert_str(conn).contains("route=%s\n" % locs[1]["ip"])
	assert_str(conn).contains("target=%s\n" % locs[0]["ip"])
	desk.bot("ui app connection clear")
	assert_str(_state()["bounces"]).is_equal("")
	desk.bot("ui app network clear")


## R49: a known link the classic map hides (a finished mission's target) stays on the map as a dim
## dot that still answers clicks. R20: name plates never cover a dot, a click on a dot wins over a
## neighbour's name, and the gateway has a name. Runs on a stand-in client, so the layout is fixed.
func test_hidden_links_stay_and_labels_leave_dots_clickable() -> void:
	var fake := Node.new()
	var src := GDScript.new()
	src.source_code = """extends Node
signal event(ev: Dictionary)
var data := {}
func result(cmd_name: String, args: Dictionary = {}) -> Dictionary:
	return data if cmd_name == "map.locations" and args.get("all", false) else {}
func run(cmd_name: String, args: Dictionary = {}) -> Dictionary:
	return {"ok": true, "result": result(cmd_name, args)}
"""
	src.reload()
	fake.set_script(src)
	add_child(fake)
	auto_free(fake)
	fake.data = {"width": 594, "height": 315, "gateway": {"ip": "1.1.1.1", "computer": "Gateway", "x": 300, "y": 60},
		"route": [], "connected": false, "locations": [
			{"ip": "2.2.2.2", "computer": "Central Medical Database", "x": 200, "y": 200, "displayed": true, "colored": false, "in_route": false},
			{"ip": "3.3.3.3", "computer": "InterNIC", "x": 212, "y": 204, "displayed": true, "colored": false, "in_route": false},
			{"ip": "4.4.4.4", "computer": "Broadband Labs", "x": 450, "y": 120, "displayed": false, "colored": false, "in_route": false}]}
	var holder := Control.new()
	holder.size = Vector2(900, 560)
	add_child(holder)
	auto_free(holder)
	var app: Control = (load("res://apps/map/map.tscn") as PackedScene).instantiate()
	holder.add_child(app)
	app.size = holder.size
	app.open(fake)
	for i in 3:
		await get_tree().process_frame
	app.overlay.queue_redraw()
	await get_tree().process_frame
	await get_tree().process_frame
	var list: String = app.bot("list")
	assert_str(list).contains("4.4.4.4|Broadband Labs|")
	assert_str(list).contains("|hidden|")
	# the hidden dot still selects with a real click on it
	assert_str(app.bot("click 4.4.4.4")).contains("selected=4.4.4.4\n")
	# two close dots: each click on a dot picks that dot, whatever name plate is near
	for ip in ["2.2.2.2", "3.3.3.3"]:
		assert_str(app.bot("click " + ip)).contains("selected=%s\n" % ip)
	# no name plate covers any dot, and both close dots got a name
	await get_tree().process_frame
	await get_tree().process_frame
	for ip: String in app.label_boxes:
		for d: Rect2 in app.dot_boxes:
			assert_bool((app.label_boxes[ip] as Rect2).intersects(d)).override_failure_message("%s covers a dot" % ip).is_false()
	assert_bool(app.label_boxes.has("2.2.2.2") and app.label_boxes.has("3.3.3.3")).is_true()
	# a click on a name plate (away from every dot) picks that name's dot
	var plate: Rect2 = app.label_boxes["2.2.2.2"]
	var far := Vector2(-1, -1)
	for fx in [3.0, plate.size.x * 0.5, plate.size.x - 3.0]:
		var at: Vector2 = plate.position + Vector2(fx, plate.size.y * 0.5)
		var clear := true
		for d: Rect2 in app.dot_boxes:
			if d.get_center().distance_to(at) <= app.PICK:
				clear = false
		if clear:
			far = at
	assert_bool(far.x >= 0.0).is_true()
	assert_str(app.pick(far)).is_equal("2.2.2.2")
	# the gateway is named (R12) and the target line is not cut by the buttons
	assert_int(app.labels_drawn).is_greater_equal(3)
	assert_object(app.info.get_parent()).is_same(app)
