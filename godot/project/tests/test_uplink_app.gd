# ReImagined (Godot front end): the Uplink services app (apps/uplink) through the shell and the bot:
# news, rankings, and the shops. It buys through the same Purchase buttons a player presses ("ui app uplink buy").
extends GdUnitTestSuite

const UplinkApp := preload("res://apps/uplink/uplink.gd")
const SW_SPECIAL := ["5", "6", "9", "bypasser", "lantool", "hudupgrade"]    # need other upgrades first

var desk: Node


func before() -> void:
	desk = load("res://main.tscn").instantiate()
	Engine.get_main_loop().root.add_child(desk)
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.frame_tex != null:
			break
	if not desk.client.result("game.state").get("running", false):
		desk.bot("newagent gduplink")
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
	for line in desk.bot("ui app uplink state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _balance() -> int:
	return int(desk.client.result("game.state").get("balance", 0))


func test_opens_from_the_shell_with_both_lists() -> void:
	var line: String = desk.bot("ui open uplink")
	assert_str(line).starts_with("uplink|")
	var app: Node = desk.desktop.wm.window("uplink").find_child("UplinkApp", true, false)
	assert_object(app).is_not_null()
	var st := _state()
	assert_int(int(st["software"])).is_greater(0)
	assert_int(int(st["hardware"])).is_greater(0)
	assert_str(desk.bot("ui app uplink list software")).contains("Password_Breaker|")
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_buying_software_pays_the_listed_price() -> void:
	desk.bot("ui open uplink")
	var app: Node = desk.desktop.wm.window("uplink").find_child("UplinkApp", true, false)
	var items: Array = app._items(desk.client.result("shop.list"))
	var pick := {}
	for item: Dictionary in items:
		if item["owned"] or UplinkApp.sw_type(item).to_lower() in SW_SPECIAL:
			continue
		if pick.is_empty() or int(item["versions"][0]["cost"]) < int(pick["versions"][0]["cost"]):
			pick = item
	assert_bool(pick.is_empty()).is_false()
	if pick.is_empty():
		return
	var title := str(pick["title"])
	var cost := int(pick["versions"][0]["cost"])
	var before := _balance()
	var sel: String = desk.bot("ui app uplink select software %s 1" % title)
	assert_str(sel).contains("selected=" + title)
	assert_str(sel).contains("buy_enabled=1")
	desk.bot("ui app uplink buy")
	var st := _state()
	if before >= cost:
		assert_str(st["code"]).is_equal("ok")
		assert_int(_balance()).is_equal(before - cost)
		assert_str(desk.bot("ui app uplink list software")).contains("%s|%s|" % [title, UplinkApp.sw_type(pick)])
		var owned := false
		for item: Dictionary in app._items(desk.client.result("shop.list")):
			if item["title"] == title:
				owned = item["owned"]
		assert_bool(owned).is_true()
	else:
		assert_str(st["code"]).is_equal("no_money")
		assert_int(_balance()).is_equal(before)


func test_buying_hardware_books_the_engineer() -> void:
	desk.bot("ui open uplink")
	var hw: Dictionary = desk.client.result("hardware.list")
	var pick := {}
	for item: Dictionary in hw["items"]:
		if item["can_buy"] and (pick.is_empty() or int(item["cost"]) < int(pick["cost"])):
			pick = item
	if pick.is_empty():
		# nothing affordable that fits: the button must say so
		return
	var pending_before: int = hw["pending"].size()
	var before := _balance()
	assert_str(desk.bot("ui app uplink select hardware %s" % pick["title"])).contains("buy_enabled=1")
	desk.bot("ui app uplink buy")
	assert_str(_state()["code"]).is_equal("ok")
	assert_int(_balance()).is_equal(before - int(pick["cost"]))
	assert_int(int(_state()["pending"])).is_equal(pending_before + 1)
	desk.client.poll()
	var bought := false
	for ev in desk.client.seen("shop.bought"):
		bought = bought or (ev["data"]["title"] == pick["title"] and int(ev["data"]["cost"]) == int(pick["cost"]))
	assert_bool(bought).is_true()


func test_unknown_item_and_bad_commands_are_reported() -> void:
	desk.bot("ui open uplink")
	assert_str(desk.bot("ui app uplink select software No_Such_Tool")).starts_with("error:")
	assert_str(desk.bot("ui app uplink nosuch")).starts_with("error:")
	assert_str(desk.client.run("hardware.buy", {"item": "No Such Part"})["error"]["code"]).is_equal("not_for_sale")


func test_news_board_shows_the_core_news_newest_first() -> void:
	desk.bot("ui open uplink")
	# a story can arrive before the app has handled its event: read both in the same frame
	desk.bot("ui app uplink refresh")
	var core: Array = desk.client.result("news.list", {"max": 50})["items"]
	assert_int(core.size()).is_greater(0)
	var lines: PackedStringArray = desk.bot("ui app uplink news").split("\n", false)
	assert_int(lines.size()).is_equal(core.size())
	assert_str(lines[0]).is_equal("0|" + str(core[0]["headline"]))
	var story: String = desk.bot("ui app uplink news 0")
	assert_str(story).contains(str(core[0]["headline"]))
	assert_str(story).contains(str(core[0]["date"]))
	assert_str(desk.bot("ui app uplink news 9999")).starts_with("error:")


func test_rankings_list_the_top_agents_and_the_player() -> void:
	desk.bot("ui open uplink")
	var core: Dictionary = desk.client.result("uplink.rankings", {"max": 10})
	var text: String = desk.bot("ui app uplink rankings")
	var lines: PackedStringArray = text.split("\n", false)
	assert_int(lines.size()).is_equal(core["items"].size() + 1)
	assert_str(lines[0]).starts_with("1.  Agent " + str(core["items"][0]["handle"]))
	assert_str(lines[lines.size() - 1]).starts_with("Your rank: %d of %d" % [int(core["player"]["rank"]), int(core["count"])])
	assert_str(desk.bot("ui app uplink tab rankings")).contains("tab=rankings")


func test_contract_board_lists_and_accepts() -> void:
	desk.bot("ui open uplink")
	desk.bot("ui app uplink refresh")
	assert_str(desk.bot("ui app uplink tab contracts")).contains("tab=contracts")
	var avail: Dictionary = desk.client.result("missions.available")
	var items: Array = avail.get("items", [])
	var st := _state()
	assert_int(int(st["contracts"])).is_equal(items.size())
	if items.is_empty():
		assert_str(desk.bot("ui app uplink accept")).starts_with("error: Accept is disabled")
		return
	var rows: PackedStringArray = desk.bot("ui app uplink contracts").split("\n", false)
	assert_int(rows.size()).is_equal(items.size())
	var pick := -1
	for i in items.size():
		if items[i].get("can_accept", true):
			pick = i
			break
	if pick < 0:
		return
	var shown: String = desk.bot("ui app uplink contract %d" % pick)
	assert_str(shown).contains(str(items[pick]["description"]).strip_edges())
	var before: int = desk.client.result("missions.list").get("items", []).size()
	st = _parse(desk.bot("ui app uplink accept"))
	assert_str(st["code"]).is_equal("ok")
	assert_int(desk.client.result("missions.list").get("items", []).size()).is_equal(before + 1)
	assert_int(int(st["contracts"])).is_equal(items.size() - 1)
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func _parse(text: String) -> Dictionary:
	var out := {}
	for line in text.split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func test_accept_takes_the_selected_contract_after_the_board_changes() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open uplink")
	desk.bot("ui app uplink tab contracts")
	if int(desk.client.result("game.state").get("rating", 1)) < 3:
		desk.bot("cheat ratingnext")      # a new agent cannot read the board's contracts yet
		desk.bot("cheat ratingnext")
	desk.bot("cheat missions")
	desk.bot("ui app uplink refresh")
	var items: Array = desk.client.result("missions.available").get("items", [])
	var pick := -1
	for i in range(1, items.size()):
		if items[i].get("can_accept", true) and str(items[i].get("description", "")).strip_edges() != "":
			pick = i
	assert_int(pick).override_failure_message(JSON.stringify(items).left(1500)).is_greater(0)
	if pick < 1:
		OS.set_environment("RI_CHEATS", "0")
		return
	var want: Dictionary = items[pick]
	desk.bot("ui app uplink contract %d" % pick)
	# the board changed since the list was read (new contracts on top; bbs.changed only fires when the count
	# changes): the cached row number now names another contract
	var app: Node = desk.desktop.wm.window("uplink").find_child("UplinkApp", true, false)
	app.contracts[pick]["index"] = int(items[0]["index"])
	var st := _parse(desk.bot("ui app uplink accept"))
	assert_str(st["code"]).is_equal("ok")
	# what mission.accept records: the selected contract is now the agent's
	var mine := false
	for m: Dictionary in desk.client.result("missions.list").get("items", []):
		mine = mine or (str(m.get("description", "")) == str(want["description"]) and str(m.get("employer", "")) == str(want["employer"]))
	assert_bool(mine).override_failure_message("wanted %s" % JSON.stringify(want)).is_true()
	OS.set_environment("RI_CHEATS", "0")


## Contact employer: connects to Uplink Internal Services, opens the Browser, and once the agent logs in the
## Browser walks to the mission board and presses Contact on the selected contract (bbs.contact).
func test_contact_employer_opens_the_conference_in_the_browser() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.client.run("connection.disconnect")
	desk.bot("ui open uplink")
	for i in 2:
		if int(desk.client.result("game.state").get("rating", 1)) < 3:
			desk.bot("cheat ratingnext")
	desk.bot("cheat missions")
	desk.bot("ui app uplink refresh")
	desk.bot("ui app uplink tab contracts")
	var items: Array = desk.client.result("missions.available").get("items", [])
	var pick := -1
	for i in items.size():
		if items[i].get("readable", false) and not str(items[i].get("why", "")) in ["hidden", "refused"] and str(items[i].get("hub", "")) != "black_market":
			pick = i
			break
	assert_int(pick).override_failure_message(JSON.stringify(items).left(1500)).is_greater_equal(0)
	if pick < 0:
		OS.set_environment("RI_CHEATS", "0")
		return
	desk.bot("ui app uplink contract %d" % pick)
	assert_str(_state()["contact_enabled"]).is_equal("1")
	var st := _parse(desk.bot("ui app uplink contact"))
	assert_str(st["code"]).override_failure_message(str(st)).is_equal("ok")
	assert_str(str(desk.client.result("connection.state").get("computer", ""))).contains("Uplink Internal Services")
	var handle := str(desk.client.result("game.state")["handle"])
	var b := {}
	for i in 40:
		for f in 3:
			await Engine.get_main_loop().process_frame
		desk.bot("ui app browser refresh")
		b = _parse(desk.bot("ui app browser state"))
		if b["kind"] == "contact":
			break
		if b["kind"] == "message" and b["continue_shown"] == "1":
			desk.bot("ui app browser continue")
		elif b["kind"] in ["userid", "password"]:
			desk.bot("ui app browser login %s bot" % handle)
	assert_str(b["kind"]).override_failure_message(str(b)).is_equal("contact")
	assert_str(b["contact_wanted"]).is_equal("0")
	# what bbs.contact records: the conference is about the selected contract's employer
	assert_str(str(desk.client.result("contact.view").get("mission", {}).get("employer", ""))).is_equal(str(items[pick]["employer"]))
	# connected elsewhere, Contact refuses instead of dropping that connection
	desk.client.run("connection.disconnect")
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if not str(l["computer"]).contains("Uplink Internal Services") and desk.client.run("connection.connect", {"ip": l["ip"], "hops": 0}).get("ok", false):
			break
	if desk.client.result("connection.state").get("connected", false):
		desk.bot("ui app uplink contract %d" % pick)
		assert_str(_parse(desk.bot("ui app uplink contact"))["code"]).is_equal("busy")
	desk.client.run("connection.disconnect")
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	OS.set_environment("RI_CHEATS", "0")


## Older stories stay reachable: the list shows the newest page and "Show older stories" adds the next
## one (a page of 1 here, so a fresh world's board is enough), until the whole board is shown.
func test_older_news_pages_back_through_the_whole_board() -> void:
	desk.bot("ui open uplink")
	var app: Node = desk.desktop.wm.window("uplink").find_child("UplinkApp", true, false)
	var total := int(desk.client.result("news.list", {"max": 1})["count"])
	assert_int(total).is_greater(1)
	app.news_page = 1
	app.news_shown = 1
	app._fill_news()
	var st := _state()
	assert_str(st["news"]).is_equal("1")
	assert_str(st["news_total"]).is_equal(str(total))
	assert_str(st["older_enabled"]).is_equal("1")
	assert_str(desk.bot("ui app uplink news older")).contains("news=2\n")
	var lines: PackedStringArray = desk.bot("ui app uplink news").split("\n", false)
	var core: Array = desk.client.result("news.list", {"max": 2})["items"]
	assert_str(lines[1]).is_equal("1|" + str(core[1]["headline"]))     # the older story, in board order
	app.news_page = total
	desk.bot("ui app uplink news older")
	st = _state()
	assert_str(st["news"]).is_equal(str(total))
	assert_str(st["older_enabled"]).is_equal("0")
	assert_str(desk.bot("ui app uplink news older")).starts_with("error: no older stories")
	app.news_page = 50
	app.news_shown = 50
	app._fill_news()
