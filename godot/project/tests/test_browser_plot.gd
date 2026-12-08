# ReImagined (Godot front end): the Browser's plot panel (apps/browser/panels/plot_panel.gd) on the screens a test
# can reach in any world: Protovision Game Server's WarGames games list and the Nuclear War map behind it. Faith
# Progress, the radio transmitter and the voice phone need a plot stage, a LAN with a radio or a phone number; the
# core smoke cmdplot forces those open and drives them through the same commands.
extends GdUnitTestSuite

const PROTOVISION_IP := "284.345.42.283"

var desk: Node


func before() -> void:
	desk = load("res://main.tscn").instantiate()
	Engine.get_main_loop().root.add_child(desk)
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.frame_tex != null:
			break
	if not desk.client.result("game.state").get("running", false):
		desk.bot("newagent gdplot")
		for i in 600:
			await Engine.get_main_loop().process_frame
			if desk.client.result("game.state").get("running", false):
				break
	for i in 5:
		await Engine.get_main_loop().process_frame


func after() -> void:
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


func _parse(text: String) -> Dictionary:
	var out := {}
	for line in text.split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _wait_frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame


func _wait_state(key: String, want: String, ms: int) -> Dictionary:
	var until := Time.get_ticks_msec() + ms
	var st := _state()
	while Time.get_ticks_msec() < until and st.get(key, "") != want:
		await _wait_frames(5)
		st = _state()
	return st


func _has_link(ip: String) -> bool:
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["ip"]) == ip:
			return true
	return false


func _connect(ip: String) -> bool:
	if desk.client.result("connection.state").get("connected", false):
		desk.client.run("connection.disconnect")
	return desk.client.run("connection.connect", {"ip": ip, "hops": 0}).get("ok", false)


## Protovision's address from InterNIC, as a player finds it.
func _protovision_link() -> void:
	if _has_link(PROTOVISION_IP):
		return
	# a new agent is still starting up (and is put on the public access server): wait until InterNIC answers
	var connected := false
	var start := Time.get_ticks_msec() + 30000
	while not connected and Time.get_ticks_msec() < start:
		for l: Dictionary in desk.client.result("links.list").get("links", []):
			if str(l["computer"]).contains("InterNIC") and desk.client.result("game.state").get("running", false):
				connected = _connect(str(l["ip"]))
		if not connected:
			await _wait_frames(10)
	assert_bool(connected).override_failure_message("could not connect to InterNIC").is_true()
	# continue through InterNIC's welcome message to its menu (the screens build themselves over a few frames)
	var until := Time.get_ticks_msec() + 15000
	while Time.get_ticks_msec() < until:
		await _wait_frames(10)
		desk.bot("ui app browser refresh")
		var k: String = _state().get("kind", "")
		if k == "menu":
			break
		if k == "message":
			desk.bot("ui app browser continue")
	desk.bot("ui app browser open Browse/Search")
	desk.bot("ui app browser filter Protovision")
	desk.bot("ui app browser link %s" % PROTOVISION_IP)
	desk.client.run("connection.disconnect")


func test_wargames_games_list_close_and_play() -> void:
	desk.bot("ui open browser")
	desk.client.run("game.speed", {"speed": 1})
	await _protovision_link()
	assert_bool(_has_link(PROTOVISION_IP)).override_failure_message("Protovision is not on InterNIC").is_true()
	assert_bool(_connect(PROTOVISION_IP)).is_true()
	await _wait_frames(40)
	desk.bot("ui app browser refresh")
	assert_str(desk.bot("ui app browser login joshua")).contains("kind=menu\n")
	var opened: String = desk.bot("ui app browser open WarGames")
	assert_str(opened).contains("kind=protovision\n")
	assert_str(opened).contains("panel=protovision\n")
	assert_str(opened).contains("plot_kind=protovision\n")
	# the games list types itself in, then the Global Thermonuclear War line
	var st := await _wait_state("war_ready", "1", 12000)
	assert_str(st.get("war_ready", "")).override_failure_message(desk.bot("ui app browser state")).is_equal("1")
	assert_int(int(st["games"])).is_equal(14)
	var view: Dictionary = desk.client.result("plot.view")
	assert_str(str(view.get("war", ""))).is_equal("Global Thermonuclear War")
	assert_int((view.get("games", []) as Array).size()).is_equal(int(st["games"]))
	assert_str(desk.bot("ui app browser attack 0")).starts_with("error:")   # no map on this screen
	# Close: back to the menu (the screen's next page)
	var closed: String = desk.bot("ui app browser close")
	assert_str(closed).contains("kind=menu\n")
	assert_str(closed).contains("panel=\n")
	# Play opens the Nuclear War map
	desk.bot("ui app browser open WarGames")
	var war: String = desk.bot("ui app browser play")
	assert_str(war).contains("kind=nuclearwar\n")
	assert_str(war).contains("panel=nuclearwar\n")
	assert_str(str(desk.client.result("remote.screen")["kind"])).is_equal("nuclearwar")
	desk.client.run("connection.disconnect")


func test_nuclear_war_attack_and_close() -> void:
	desk.bot("ui open browser")
	desk.client.run("game.speed", {"speed": 1})
	await _protovision_link()
	assert_bool(_connect(PROTOVISION_IP)).is_true()
	await _wait_frames(40)
	desk.bot("ui app browser refresh")
	assert_str(desk.bot("ui app browser login joshua")).contains("kind=menu\n")
	desk.bot("ui app browser open WarGames")
	assert_str(desk.bot("ui app browser play")).contains("plot_kind=nuclearwar\n")
	var st := _state()
	var sites: Array = desk.client.result("plot.view").get("sites", [])
	assert_int(int(st["sites"])).is_equal(sites.size())
	assert_int(sites.size()).is_greater(1)
	assert_str(desk.bot("ui app browser attack nowhere at all")).starts_with("error:")
	var before_nukes := int(desk.client.result("plot.view").get("nukes", 0))
	var hit: String = desk.bot("ui app browser attack 0")
	assert_str(hit).contains("code=\n")
	assert_str(hit).contains("status=Simulated an attack on %s.\n" % str(sites[0]["city"]))
	# what the map records: a missile it draws
	assert_int(int(desk.client.result("plot.view").get("nukes", 0))).is_equal(before_nukes + 1)
	var by_city: String = desk.bot("ui app browser attack %s" % str(sites[1]["city"]))
	assert_str(by_city).contains("status=Simulated an attack on %s.\n" % str(sites[1]["city"]))
	assert_int(int(desk.client.result("plot.view").get("nukes", 0))).is_equal(before_nukes + 2)
	# Close ends the game: WarGames is done (news story) and the connection closes
	var closed: String = desk.bot("ui app browser close")
	assert_str(closed).contains("connected=0\n")
	assert_bool(desk.client.result("connection.state").get("connected", true)).is_false()
	var found := false
	for n: Dictionary in desk.client.result("news.list", {"max": 200}).get("items", []):
		if str(n.get("headline", "")) == "Government run Nuclear Defense system compromised":
			found = true
	assert_bool(found).is_true()
	assert_str(desk.bot("ui theme check")).contains("violations=0")
