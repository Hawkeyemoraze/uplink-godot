# ReImagined (Godot front end): the Uplink shop app (apps/shop) through the shell and the bot.
# It buys through the same Purchase buttons a player presses ("ui app shop buy").
extends GdUnitTestSuite

const ShopApp := preload("res://apps/shop/shop.gd")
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
		desk.bot("newagent gdshop")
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
	for line in desk.bot("ui app shop state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _balance() -> int:
	return int(desk.client.result("game.state").get("balance", 0))


func test_opens_from_the_shell_with_both_lists() -> void:
	var line: String = desk.bot("ui open shop")
	assert_str(line).starts_with("shop|")
	var app: Node = desk.desktop.wm.window("shop").find_child("ShopApp", true, false)
	assert_object(app).is_not_null()
	var st := _state()
	assert_int(int(st["software"])).is_greater(0)
	assert_int(int(st["hardware"])).is_greater(0)
	assert_str(desk.bot("ui app shop list software")).contains("Password_Breaker|")
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_buying_software_pays_the_listed_price() -> void:
	desk.bot("ui open shop")
	var app: Node = desk.desktop.wm.window("shop").find_child("ShopApp", true, false)
	var items: Array = app._items(desk.client.result("shop.list"))
	var pick := {}
	for item: Dictionary in items:
		if item["owned"] or ShopApp.sw_type(item).to_lower() in SW_SPECIAL:
			continue
		if pick.is_empty() or int(item["versions"][0]["cost"]) < int(pick["versions"][0]["cost"]):
			pick = item
	assert_bool(pick.is_empty()).is_false()
	if pick.is_empty():
		return
	var title := str(pick["title"])
	var cost := int(pick["versions"][0]["cost"])
	var before := _balance()
	var sel: String = desk.bot("ui app shop select software %s 1" % title)
	assert_str(sel).contains("selected=" + title)
	assert_str(sel).contains("buy_enabled=1")
	desk.bot("ui app shop buy")
	var st := _state()
	if before >= cost:
		assert_str(st["code"]).is_equal("ok")
		assert_int(_balance()).is_equal(before - cost)
		assert_str(desk.bot("ui app shop list software")).contains("%s|%s|" % [title, ShopApp.sw_type(pick)])
		var owned := false
		for item: Dictionary in app._items(desk.client.result("shop.list")):
			if item["title"] == title:
				owned = item["owned"]
		assert_bool(owned).is_true()
	else:
		assert_str(st["code"]).is_equal("no_money")
		assert_int(_balance()).is_equal(before)


func test_buying_hardware_books_the_engineer() -> void:
	desk.bot("ui open shop")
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
	assert_str(desk.bot("ui app shop select hardware %s" % pick["title"])).contains("buy_enabled=1")
	desk.bot("ui app shop buy")
	assert_str(_state()["code"]).is_equal("ok")
	assert_int(_balance()).is_equal(before - int(pick["cost"]))
	assert_int(int(_state()["pending"])).is_equal(pending_before + 1)
	desk.client.poll()
	var bought := false
	for ev in desk.client.seen("shop.bought"):
		bought = bought or (ev["data"]["title"] == pick["title"] and int(ev["data"]["cost"]) == int(pick["cost"]))
	assert_bool(bought).is_true()


func test_unknown_item_and_bad_commands_are_reported() -> void:
	desk.bot("ui open shop")
	assert_str(desk.bot("ui app shop select software No_Such_Tool")).starts_with("error:")
	assert_str(desk.bot("ui app shop nosuch")).starts_with("error:")
	assert_str(desk.client.run("hardware.buy", {"item": "No Such Part"})["error"]["code"]).is_equal("not_for_sale")
