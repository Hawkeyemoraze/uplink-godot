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
	if before < cost:
		# Purchase says why instead of letting the core refuse
		assert_str(sel).contains("buy_enabled=0")
		assert_str(_state()["buy_why"]).contains("Not enough credits")
		return
	assert_str(sel).contains("buy_enabled=1")
	assert_str(_state()["buy_text"]).is_equal("Buy v1 for %d c" % cost)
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


# ---- playtest follow-up: contracts readable first, why Accept is off, shop rows, versions, confirm ----

func _app() -> Node:
	desk.bot("ui open uplink")
	return desk.desktop.wm.window("uplink").find_child("UplinkApp", true, false)


## Contracts you can take come first, then readable ones, then the locked ones under one header row
## (s2 #8, s3 F14); a locked one says what rating it needs next to the disabled Accept (s3 F24).
func test_contract_list_puts_takeable_first_and_says_why_accept_is_off() -> void:
	var app: Node = await _app()
	desk.bot("ui app uplink tab contracts")
	desk.bot("ui app uplink refresh")
	var items: Array = desk.client.result("missions.available").get("items", [])
	if items.is_empty():
		return
	var seen_locked := false
	var headers := 0
	for row in app.bbs_order.size():
		var i: int = app.bbs_order[row]
		if i < 0:
			headers += 1
			assert_bool(app.bbs_list.is_item_selectable(row)).is_false()
			continue
		var hidden: bool = str(items[i].get("why", "")) == "hidden"
		if seen_locked:
			assert_bool(hidden).override_failure_message("readable contract after the locked block").is_true()
		seen_locked = seen_locked or hidden
	assert_int(headers).is_less_equal(1)
	for i in items.size():
		if items[i].get("can_accept", true):
			continue
		desk.bot("ui app uplink contract %d" % i)
		var st := _state()
		assert_str(st["accept_enabled"]).is_equal("0")
		assert_str(st["accept_why"]).is_not_empty()
		if str(items[i].get("why", "")) == "hidden":
			assert_str(st["accept_why"]).is_equal("Needs %s rating to read" % UplinkApp.rating_name(int(items[i]["min_rating"])))
		elif str(items[i].get("why", "")) == "rating_too_low":
			assert_str(st["accept_why"]).is_equal("Needs %s rating" % str(items[i]["accept_rating_name"]))
		break


## With nothing readable the board says why and points at the Uplink Test Mission when the agent has it.
func test_locked_board_hint_points_at_the_test_mission() -> void:
	var app: Node = await _app()
	var keep: Array = app.contracts
	app.contracts = [{"employer": "X", "min_rating": 2, "why": "hidden", "can_accept": false}]
	var hint: String = app._board_hint({"rating": 1}, 0, 1)
	app.contracts = keep
	assert_str(hint).contains("Your rating is Registered: every contract here needs Beginner or better.")
	var has_test := false
	for m: Dictionary in desk.client.result("missions.list").get("items", []):
		has_test = has_test or str(m.get("description", "")).begins_with("Uplink Test Mission")
	if has_test:
		assert_str(hint).contains("Uplink Test Mission (Missions app)")
	else:
		assert_str(hint).contains("Complete the missions you already have")
	assert_str(app._board_hint({"rating": 1}, 1, 1)).is_empty()


## The details pane shows what the core knows before Accept: employer, ratings, the BBS text and the target.
func test_contract_details_show_text_target_and_ratings() -> void:
	OS.set_environment("RI_CHEATS", "1")
	await _app()
	if int(desk.client.result("missions.available").get("rating", 0)) < 3:
		desk.bot("cheat ratingnext")
		desk.bot("cheat ratingnext")
	desk.bot("cheat missions")
	desk.bot("ui app uplink refresh")
	var items: Array = desk.client.result("missions.available").get("items", [])
	OS.set_environment("RI_CHEATS", "0")
	var pick := -1
	for i in items.size():
		if items[i].get("readable", false):
			pick = i
			break
	assert_int(pick).override_failure_message("no readable contract").is_greater_equal(0)
	if pick < 0:
		return
	var shown: String = desk.bot("ui app uplink contract %d" % pick)
	var m: Dictionary = items[pick]
	assert_str(shown).contains("Employer: %s" % m["employer"])
	assert_str(shown).contains("Rating needed to read: ")
	if str(m.get("details", "")).strip_edges() != "":
		assert_str(shown).contains(str(m["details"]).strip_edges().left(40))
	if str(m.get("target", "")) != "":
		assert_str(shown).contains("Target computer: %s" % m["target"])


## Software: A to Z, one row per program with a price, a filter, a description, and the version picker
## always holding the selected program's prices (s3 F2, s2 #20, #30).
func test_software_rows_sorted_priced_filtered_and_described() -> void:
	var app: Node = await _app()
	desk.bot("ui app uplink filter")
	var rows: PackedStringArray = desk.bot("ui app uplink rows software").split("\n", false)
	assert_int(rows.size()).is_equal(app.software.size())
	var prev := ""
	for r in rows:
		var name := r.split("|")[1].split("   ")[0]
		assert_bool(prev.naturalnocasecmp_to(name) <= 0).override_failure_message("%s before %s" % [prev, name]).is_true()
		prev = name
		assert_bool(r.contains(" c") or r.contains("owned v")).override_failure_message(r).is_true()
	var st := _parse(desk.bot("ui app uplink filter password"))
	assert_int(int(st["shown"])).is_greater(0)
	for r in desk.bot("ui app uplink rows software").split("\n", false):
		var t: String = app.sw_list.get_item_metadata(int(r.split("|")[0]))
		assert_bool(t.to_lower().contains("password") or UplinkApp.software_info(t).to_lower().contains("password")).override_failure_message(r).is_true()
	# select a program hidden by the filter: the filter clears so it can be shown
	assert_str(desk.bot("ui app uplink select software Dictionary_Hacker")).contains("selected=Dictionary_Hacker")
	assert_str(_state()["filter"]).is_equal("")
	assert_str(desk.bot("ui app uplink details")).contains(UplinkApp.software_info("Dictionary_Hacker"))
	desk.bot("ui app uplink select software Password_Breaker")
	var core := {}
	for it: Dictionary in desk.client.result("shop.list")["items"]:
		if it["title"] == "Password_Breaker":
			core = it
	var vs: PackedStringArray = desk.bot("ui app uplink versions").split("\n", false)
	assert_int(vs.size()).is_equal(core["versions"].size())
	for k in vs.size():
		assert_str(vs[k]).contains("%d c" % int(core["versions"][k]["cost"]))


## Owned versions say so, newer ones stay buyable; File_Copier v1 comes with every gateway (s3 F4).
func test_owned_version_marked_and_upgrade_buyable() -> void:
	await _app()
	var own := 0.0
	for f: Dictionary in desk.client.result("software.list")["items"]:
		if f["title"] == "File_Copier":
			own = maxf(own, float(f["version"]))
	if own <= 0.0:
		return
	desk.bot("ui app uplink select software File_Copier")
	var vs: PackedStringArray = desk.bot("ui app uplink versions").split("\n", false)
	assert_str(vs[0]).contains("(owned)")
	if vs.size() > int(own):
		assert_str(vs[int(own)]).not_contains("(owned)")
		# the picker suggests a newer version than the one owned
		var sel := ""
		for v in vs:
			if v.ends_with("|selected"):
				sel = v
		assert_str(sel).not_contains("(owned)")
	desk.bot("ui app uplink select software File_Copier 1")
	var st := _state()
	assert_str(st["buy_enabled"]).is_equal("0")
	assert_str(st["buy_why"]).is_equal("You already own this version.")


## A purchase from 3000 c needs a second press; another selection drops the pending confirm and the old
## status line (s3 F3, F26). Nothing is bought here.
func test_expensive_purchase_asks_to_confirm_and_selection_clears_status() -> void:
	OS.set_environment("RI_CHEATS", "1")
	await _app()
	if _balance() < 3000:
		desk.bot("cheat credits10k")
	OS.set_environment("RI_CHEATS", "0")
	var pick := {}
	for it: Dictionary in desk.client.result("shop.list")["items"]:
		for v: Dictionary in it["versions"]:
			if int(v["cost"]) >= 3000 and int(v["cost"]) <= _balance() and not it["owned"] and pick.is_empty():
				pick = {"title": it["title"], "version": int(v["version"]), "cost": int(v["cost"])}
	assert_bool(pick.is_empty()).is_false()
	if pick.is_empty():
		return
	desk.bot("ui app uplink select software %s %d" % [pick["title"], pick["version"]])
	var before := _balance()
	var st := _parse(desk.bot("ui app uplink press"))
	assert_str(st["code"]).is_equal("confirm")
	assert_str(st["confirm"]).is_equal("1")
	assert_str(st["buy_text"]).is_equal("Confirm: pay %d c" % pick["cost"])
	assert_int(_balance()).is_equal(before)
	st = _parse(desk.bot("ui app uplink select software Trace_Tracker"))
	assert_str(st["confirm"]).is_equal("0")
	assert_str(st["code"]).is_equal("")
	assert_str(st["status"]).is_equal("")


## Hardware details name the part once and give the core's reason when it cannot be bought (s3 F7).
func test_hardware_details_title_once_and_reason() -> void:
	await _app()
	for it: Dictionary in desk.client.result("hardware.list")["items"]:
		desk.bot("ui app uplink select hardware %s" % it["title"])
		var text: String = desk.bot("ui app uplink details")
		var title := str(it["title"]).strip_edges()
		var lines := text.split("\n")
		assert_str(lines[0].replace(" ", "")).starts_with(title.replace(" ", ""))
		assert_bool(lines.size() > 1 and lines[1].replace(" ", "").begins_with(title.replace(" ", ""))).override_failure_message(text).is_false()
		var st := _state()
		if it["can_buy"]:
			assert_str(st["hw_why"]).is_empty()
			assert_str(st["buy_text"]).is_equal("Buy for %d c" % int(it["cost"]))
		else:
			assert_str(st["hw_why"]).is_equal(str(it["reason"]))


## R5: a status line belongs to its tab ("Accepted: ..." from Contracts stayed under Software).
func test_switching_tabs_clears_the_status_line() -> void:
	var app: Node = await _app()
	desk.bot("ui app uplink tab contracts")
	app.status.text = "Accepted: Day one: a quiet connection. It is in the Missions app."
	app.status.set_meta("code", "ok")
	desk.bot("ui app uplink tab software")
	assert_str(_state()["status"]).is_equal("")
	assert_str(_state()["code"]).is_equal("")
