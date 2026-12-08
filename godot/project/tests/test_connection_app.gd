# ReImagined (Godot front end): the Connection app (apps/connection) builds a bounce route and connects
# through it with its own buttons, checked against connection.state.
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
		desk.bot("newagent gdconnection")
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
	for line in desk.bot("ui app connection state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _usable() -> Array:
	# running computers in the links, not the gateway
	var gw := str(desk.client.result("connection.state")["gateway"])
	var out := []
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["ip"]) != gw:
			out.append(str(l["ip"]))
	return out


func test_links_match_the_core_and_buttons_follow_the_connection() -> void:
	assert_str(desk.bot("ui open connection")).starts_with("connection|")
	if int(_state()["connected"]) == 1:
		desk.bot("ui app connection disconnect")
	var st := _state()
	assert_str(st["connected"]).is_equal("0")
	assert_int(int(st["links"])).is_equal(desk.client.result("links.list")["links"].size())
	assert_int(int(st["shown"])).is_equal(_usable().size())
	assert_str(st["connect_enabled"]).is_equal("0")     # no target yet
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_connect_through_a_chosen_route_then_disconnect() -> void:
	desk.bot("ui open connection")
	if int(_state()["connected"]) == 1:
		desk.bot("ui app connection disconnect")
	desk.bot("ui app connection clear")
	var ips := _usable()
	if ips.size() < 2:
		return
	var target: String = ips[ips.size() - 1]
	var bounce: String = ips[0]
	assert_str(desk.bot("ui app connection target " + target)).contains("target=%s\n" % target)
	assert_str(desk.bot("ui app connection add " + bounce)).contains("route=%s\n" % bounce)
	# the same link twice is refused by the disabled button
	assert_str(desk.bot("ui app connection add " + bounce)).starts_with("error: add is disabled")
	var st: String = desk.bot("ui app connection connect")
	if not st.contains("connected=1\n"):
		# a target can refuse (offline); that must show as an error code, not silently
		assert_str(st).not_contains("code=\n")
		return
	# what the connection itself records: gateway, bounce, target in that order
	var route: Array = desk.client.result("connection.state")["route"]
	assert_str(str(route[route.size() - 1])).is_equal(target)
	assert_str(str(route[1])).is_equal(bounce)
	assert_int(route.size()).is_equal(3)
	assert_str(desk.bot("ui app connection route")).contains(bounce)
	assert_str(desk.bot("ui app connection disconnect")).contains("connected=0\n")
	assert_bool(desk.client.result("connection.state")["connected"]).is_false()


func test_bad_commands_are_reported() -> void:
	desk.bot("ui open connection")
	assert_str(desk.bot("ui app connection add 1.2.3.4.5")).starts_with("error: no link")
	assert_str(desk.bot("ui app connection remove 1.2.3.4.5")).starts_with("error:")
	assert_str(desk.bot("ui app connection fly")).starts_with("error: unknown connection command")


## A central mainframe only takes connections from its own company's computers: the status line
## says so (internal_only), not just "could not connect". The cheat adds the link behind the app's
## back, so "target" also proves the list catches up without a refresh.
func test_a_closed_computer_says_why_it_refused() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open connection")
	if int(_state()["connected"]) == 1:
		desk.bot("ui app connection disconnect")
	var said: String = desk.bot("cheat mainframe")
	var m := RegEx.create_from_string("\\(([0-9.]+)\\) is on your links").search(said)
	assert_object(m).override_failure_message(said).is_not_null()
	var ip := m.get_string(1)
	desk.bot("ui app connection clear")
	assert_str(desk.bot("ui app connection target " + ip)).contains("target=%s\n" % ip)
	desk.bot("ui app connection hops 0")
	var st: String = desk.bot("ui app connection connect")
	assert_str(st).contains("connected=0\n")
	assert_str(st).contains("code=internal_only\n")
	assert_str(st).contains("Internal Services Machine")
	assert_bool(desk.client.result("connection.state")["connected"]).is_false()
