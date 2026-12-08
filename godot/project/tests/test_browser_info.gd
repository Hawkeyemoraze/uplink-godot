# ReImagined (Godot front end): the Browser's info, market and shop panels (apps/browser/panels/info_panel.gd,
# market_panel.gd, shop_panel.gd) on the screens that were classic-only: news, rankings, software and hardware
# sales, the mission board and the employer conference (Uplink Internal Services), the stock market's share
# list and share view, and a public access server's company page.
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
		desk.bot("newagent gdbrowser")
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
		desk.client.run("game.speed", {"speed": 1})
		OS.set_environment("RI_CHEATS", "0")
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _state() -> Dictionary:
	return _parse(desk.bot("ui app browser state"))


func _parse(text: String) -> Dictionary:
	var out := {}
	for line in text.split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _connect_to(name_part: String, hops := 0) -> String:
	var c: Dictionary = desk.client.result("connection.state")
	if c.get("connected", false):
		desk.client.run("connection.disconnect")
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["computer"]).contains(name_part):
			var r: Dictionary = desk.client.run("connection.connect", {"ip": l["ip"], "hops": hops})
			if r.get("ok", false):
				return str(l["ip"])
	return ""


func _wait_frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame


## Past message screens to a login (or a menu), the way a player clicks Continue.
func _to_login() -> Dictionary:
	var st := {}
	for i in 20:
		await _wait_frames(3)
		desk.bot("ui app browser refresh")
		st = _state()
		if st["kind"] == "message" and st["continue_shown"] == "1":
			desk.bot("ui app browser continue")
		elif st["kind"] in ["userid", "password", "menu", "companyinfo"]:
			break
	return st


## Uplink Internal Services as the agent (password "bot" from newagent), on the main menu.
func _uplink_services() -> bool:
	if _connect_to("Uplink Internal Services") == "":
		return false
	var st := await _to_login()
	if st["kind"] == "menu":
		return true
	var handle := str(desk.client.result("game.state")["handle"])
	return desk.bot("ui app browser login %s bot" % handle).contains("kind=menu\n")


func _open(option: String, kind: String) -> Dictionary:
	var s: String = desk.bot("ui app browser open %s" % option)
	assert_str(s).override_failure_message(s).contains("kind=%s\n" % kind)
	assert_str(s).contains("panel=%s\n" % kind)
	return _parse(s)


func _back_to_menu() -> void:
	for i in 3:
		if _state()["kind"] == "menu":
			return
		desk.bot("ui app browser back")


func test_news_and_rankings() -> void:
	desk.bot("ui open browser")
	desk.client.run("game.speed", {"speed": 1})
	assert_bool(await _uplink_services()).override_failure_message(desk.bot("ui app browser state")).is_true()
	var st := _open("News Server", "news")
	var news: Dictionary = desk.client.result("news.list", {"max": 100})
	assert_int(int(st["stories"])).is_equal(news["items"].size())
	if int(st["stories"]) > 0:
		var story: String = desk.bot("ui app browser read 0")
		assert_str(story).contains(str(news["items"][0]["headline"]))
		assert_str(_state()["headline"]).is_equal(str(news["items"][0]["headline"]))
	assert_str(desk.bot("ui app browser read 100000")).starts_with("error:")
	_back_to_menu()
	st = _open("Rankings", "ranking")
	var rk: Dictionary = desk.client.result("uplink.rankings", {"max": 20})
	assert_int(int(st["player_rank"])).is_equal(int(rk["player"]["rank"]))
	assert_int(int(st["agents"])).is_equal(rk["items"].size())
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.client.run("connection.disconnect")


func test_software_and_hardware_sales() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	desk.bot("cheat credits10k")
	assert_bool(await _uplink_services()).is_true()
	var st := _open("Software upgrades", "swsales")
	assert_int(int(st["items"])).is_greater(0)
	# the cheapest program the agent does not own yet, bought through the panel's Buy
	var pick := {}
	# (not the tools other suites buy and delete themselves)
	var others := ["Trace_Tracker", "File_Deleter", "File_Copier", "Password_Breaker", "Dictionary_Hacker", "Log_Deleter"]
	for it: Dictionary in desk.client.result("shop.list").get("items", []):
		if it.get("owned", false) or str(it["title"]) in others:
			continue
		for v: Dictionary in it.get("versions", []):
			if pick.is_empty() or int(v["cost"]) < int(pick["cost"]):
				pick = {"title": str(it["title"]), "version": float(v["version"]), "cost": int(v["cost"])}
	if not pick.is_empty():
		var bought: String = desk.bot("ui app browser buy %s %s" % [pick["title"], str(pick["version"])])
		assert_str(bought).override_failure_message(bought).contains("code=\n")
		var owned := false
		for s: Dictionary in desk.client.result("software.list").get("items", []):
			owned = owned or str(s.get("title", "")) == pick["title"]
		assert_bool(owned).override_failure_message("%s not in memory" % pick["title"]).is_true()
	assert_str(desk.bot("ui app browser buy No Such Program")).starts_with("error:")
	_back_to_menu()
	st = _open("Hardware upgrades", "hwsales")
	var hw: Dictionary = desk.client.result("hardware.list")
	assert_int(int(st["items"])).is_equal(hw["items"].size())
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


func test_mission_board_contact_and_accept() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	desk.client.run("game.speed", {"speed": 1})
	desk.bot("cheat missions")
	assert_bool(await _uplink_services()).is_true()
	var st := _open("Mission list", "bbs")
	var board: Dictionary = desk.client.result("bbs.view")
	var items: Array = board.get("items", [])
	assert_int(int(st["items"])).is_equal(items.size())
	# talk to the employer of a contract the agent may read
	var row := -1
	for tries in 6:      # a new agent can read few contracts: raise the rating until one is readable
		for i in items.size():
			if items[i].get("readable", false) and str(items[i].get("why", "")) != "refused":
				row = i
				break
		if row >= 0:
			break
		desk.bot("cheat ratingnext")
		desk.bot("ui app browser refresh")
		board = desk.client.result("bbs.view")
		items = board.get("items", [])
	assert_int(row).override_failure_message("no readable contract").is_greater_equal(0)
	if row >= 0 and board.get("can_contact", false):
		var c: String = desk.bot("ui app browser contact %d" % row)
		assert_str(c).override_failure_message(c).contains("kind=contact\n")
		assert_str(c).contains("panel=contact\n")
		var cs := _parse(c)
		assert_str(cs["mission"]).is_equal(str(items[row]["employer"]))
		assert_int(int(cs["questions"])).is_greater(0)
		if cs.get("question.0", "") == "Why so much money?":
			assert_str(desk.bot("ui app browser ask Why so much money?")).contains("code=\n")
			var until := Time.get_ticks_msec() + 20000
			# typing is only in the state while the contact panel shows; a missing key means "not done yet"
			while Time.get_ticks_msec() < until and _state().get("typing", "1") != "0":
				await _wait_frames(5)
			var after := _state()
			assert_str(after.get("typing", "")).override_failure_message("contact reply never finished: %s" % after).is_equal("0")
			var lines: Array = desk.client.result("contact.view").get("lines", [])
			assert_str(" ".join(PackedStringArray(lines))).contains("Why so much money?")
			var left: String = desk.bot("ui app browser ask No thanks.")
			assert_str(left).contains("kind=bbs\n")
		else:
			desk.bot("ui app browser ask OK, Fine")
		assert_str(_state()["kind"]).is_equal("bbs")
	# accept one the agent may take: it moves to the agent's missions
	board = desk.client.result("bbs.view")
	items = board.get("items", [])
	var take := -1
	for i in items.size():
		if items[i].get("can_accept", false):
			take = i
			break
	if take >= 0:
		var before := int(desk.client.result("missions.list").get("items", []).size())
		var a: String = desk.bot("ui app browser accept %d" % take)
		assert_str(a).override_failure_message(a).contains("code=\n")
		assert_int(desk.client.result("missions.list").get("items", []).size()).is_equal(before + 1)
	assert_str(desk.bot("ui app browser accept 100000")).starts_with("error:")
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


func _admin_login() -> bool:
	var said: String = desk.bot("cheat opencomp")
	var at := said.find("admin password: ")
	if at < 0:
		push_error("opencomp: " + said)
		return false
	var pw := said.substr(at + "admin password: ".length()).strip_edges()
	var st := await _to_login()
	if st["kind"] == "menu":       # the stock market's main menu: Log in first
		st = _parse(desk.bot("ui app browser open Log in"))
	if st["kind"] != "userid" and st["kind"] != "password":
		return false
	return desk.bot("ui app browser login admin %s" % pw).contains("kind=menu\n")


func test_stock_market_list_view_and_trade() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	desk.client.run("game.speed", {"speed": 1})
	desk.bot("cheat credits100k")
	if _connect_to("International Stock Market") == "":
		# its address from InterNIC, as a player finds it
		assert_str(_connect_to("InterNIC")).is_not_empty()
		await _to_login()
		desk.bot("ui app browser open Browse/Search")
		desk.bot("ui app browser filter International Stock Market")
		var rows: String = desk.bot("ui app browser rows")
		assert_str(rows).contains("International Stock Market")
		desk.bot("ui app browser link %s" % rows.split("   ")[1].strip_edges())
		assert_str(_connect_to("International Stock Market")).is_not_empty()
	assert_bool(await _admin_login()).override_failure_message(desk.bot("ui app browser state")).is_true()
	var st := _open("Browse shares", "shareslist")
	var listed: Dictionary = desk.client.result("shares.list")
	assert_int(int(st["shares"])).is_equal(int(listed["count"]))
	# a company that trades, priced so 10 shares are affordable
	var balance := int(desk.client.result("game.state")["balance"])
	var pick := ""
	for it: Dictionary in listed["items"]:
		if str(it.get("status", "")) == "" and int(it["price"]) > 0 and int(it["price"]) * 10 < balance:
			pick = str(it["company"])
			break
	assert_str(pick).is_not_empty()
	if st["filter_shown"] == "1":
		var found: String = desk.bot("ui app browser find %s" % pick.substr(0, 6))
		assert_str(found).contains("code=\n")
		assert_int(int(_state()["shares"])).is_less_equal(int(listed["count"]))
	var view: String = desk.bot("ui app browser view %s" % pick)
	assert_str(view).override_failure_message(view).contains("kind=sharesview\n")
	var vs := _parse(view)
	assert_str(vs["company"]).is_equal(pick)
	assert_str(vs["history"]).is_equal("12")
	var owned := int(desk.client.result("share.view")["owned"])
	assert_str(desk.bot("ui app browser buy")).contains("code=\n")
	assert_int(int(desk.client.result("share.view")["owned"])).is_equal(owned + 10)
	assert_str(_state()["owned"]).is_equal(str(owned + 10))
	assert_str(desk.bot("ui app browser sell")).contains("code=\n")
	assert_int(int(desk.client.result("share.view")["owned"])).is_equal(owned)
	assert_str(desk.bot("ui app browser back")).contains("kind=shareslist\n")
	assert_str(desk.bot("ui app browser back")).contains("kind=menu\n")
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


func test_company_info_adds_a_number() -> void:
	desk.bot("ui open browser")
	# a company's public access server from InterNIC, as a player finds it (its link is removed again at
	# the end: other suites look for "Public Access Server" in the links and expect Uplink's)
	assert_str(_connect_to("InterNIC")).is_not_empty()
	await _to_login()
	desk.bot("ui app browser open Browse/Search")
	desk.bot("ui app browser filter Public Access Server")
	var ip := ""
	for line in desk.bot("ui app browser rows").split("\n", false):
		if not line.contains("Uplink") and not line.contains("in your links"):
			ip = line.split("   ")[1].strip_edges()
			break
	assert_str(ip).is_not_empty()
	desk.bot("ui app browser link %s" % ip)
	desk.client.run("connection.disconnect")
	var r: Dictionary = desk.client.run("connection.connect", {"ip": ip, "hops": 0})
	assert_bool(r.get("ok", false)).override_failure_message(JSON.stringify(r)).is_true()
	var st := await _to_login()
	assert_str(st["kind"]).is_equal("companyinfo")
	assert_str(st["panel"]).is_equal("companyinfo")
	var view: Dictionary = desk.client.result("companyinfo.view")
	assert_str(st["company"]).is_equal(str(view["company"]))
	assert_str(st["md"]).is_equal(str(view["md"]["name"]))
	if st["md_add"] == "1":
		var added: String = desk.bot("ui app browser addnumber md")
		assert_str(added).contains("code=\n")
		assert_str(added).contains("md_add=0\n")
		assert_bool(desk.client.result("companyinfo.view")["md"]["in_links"]).is_true()
	assert_str(desk.bot("ui app browser addnumber ceo")).starts_with("error:")
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.client.run("connection.disconnect")
	desk.client.run("remote.back")
	desk.client.run("link.delete", {"ip": ip})
	var known := false
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		known = known or str(l["ip"]) == ip
	assert_bool(known).is_false()


## Software upgrades screen: A to Z, a filter box, a description per program, "owned" only on owned versions,
## a second press for purchases from 3000c, and the list opens at the top (s3 F2, F3, F4, F6, F26). Buys nothing.
func test_software_screen_sorted_filtered_and_confirms() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("ui open browser")
	desk.bot("cheat credits10k")
	assert_bool(await _uplink_services()).is_true()
	var st := _open("Software upgrades", "swsales")
	var panel: Node = desk.desktop.wm.window("browser").find_child("ShopPanel", true, false)
	assert_float(panel.list.get_v_scroll_bar().value).is_equal(0.0)
	var prev := ""
	for r: Dictionary in panel.rows:
		assert_bool(prev.naturalnocasecmp_to(str(r["title"])) <= 0).override_failure_message("%s before %s" % [prev, r["title"]]).is_true()
		prev = str(r["title"])
	# File_Copier v1 is on every gateway: owned there, newer versions are not
	for i in panel.rows.size():
		var r: Dictionary = panel.rows[i]
		if r["title"] == "File_Copier":
			assert_bool(r["owned"]).is_equal(float(r["version"]) <= float(r["own"]))
			if not r["owned"]:
				assert_str(panel.list.get_item_text(i)).not_contains("(owned)")
	st = _parse(desk.bot("ui app browser narrow log"))
	assert_int(int(st["items"])).is_greater(0)
	for r: Dictionary in panel.rows:
		var t := str(r["title"]).to_lower()
		assert_bool(t.contains("log") or str(r["info"]).to_lower().contains("log") or str(r["type"]).contains("log")).override_failure_message(str(r)).is_true()
	desk.bot("ui app browser narrow")
	# a program from 3000c asks for a second press, and another row drops it and the status line
	var at := -1
	for i in panel.rows.size():
		if int(panel.rows[i]["cost"]) >= 3000 and int(panel.rows[i]["cost"]) <= int(desk.client.result("game.state")["balance"]) and not panel.rows[i]["owned"]:
			at = i
			break
	assert_int(at).is_greater_equal(0)
	if at >= 0:
		var before := int(desk.client.result("game.state")["balance"])
		var asked := _parse(desk.bot("ui app browser buy %d" % at))
		assert_str(asked["shop_buy_text"]).is_equal("Confirm: pay %dc" % int(panel.rows[at]["cost"]))
		assert_str(asked["status"]).contains("Press Buy again")
		assert_int(int(desk.client.result("game.state")["balance"])).is_equal(before)
		desk.bot("ui app browser pick %d" % (0 if at != 0 else 1))
		st = _state()
		assert_str(st["status"]).is_equal("")
		assert_str(st["shop_buy_text"]).not_contains("Confirm")
	# Hardware opens at the top too, not where the software list was scrolled
	panel.list.get_v_scroll_bar().value = panel.list.get_v_scroll_bar().max_value
	_back_to_menu()
	_open("Hardware upgrades", "hwsales")
	assert_float(panel.list.get_v_scroll_bar().value).is_equal(0.0)
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


## Mission list: contracts the agent can read come first, locked ones after one header row (s3 F14), and
## a selected contract says why Accept is off (s3 F24).
func test_mission_board_readable_first_with_reasons() -> void:
	desk.bot("ui open browser")
	assert_bool(await _uplink_services()).is_true()
	# Earlier suites can leave the remote host about to cut a connection (an admin noticing an old break-in);
	# log in again once if the menu went away under us.
	if not desk.bot("ui app browser open Mission list").contains("panel=bbs\n"):
		assert_bool(await _uplink_services()).is_true()
	var st := _open("Mission list", "bbs") if _state().get("panel", "") != "bbs" else _state()
	var panel: Node = desk.desktop.wm.window("browser").find_child("ShopPanel", true, false)
	var items: Array = desk.client.result("bbs.view").get("items", [])
	assert_int(int(st["items"])).is_equal(items.size())
	var locked_seen := false
	var readable := 0
	for row in panel.order.size():
		var i: int = panel.order[row]
		if i < 0:
			continue
		var can_read: bool = items[i].get("readable", false)
		readable += int(can_read)
		if locked_seen:
			assert_bool(can_read).override_failure_message("readable contract below the locked ones").is_false()
		locked_seen = locked_seen or not can_read
	if readable == 0 and items.size() > 0:
		assert_str(st["shop_hint"]).contains("every contract here needs")
	for i in items.size():
		if not items[i].get("can_accept", false):
			desk.bot("ui app browser pick %d" % i)
			assert_str(_state()["shop_why"]).is_not_empty()
			break
	desk.client.run("connection.disconnect")
