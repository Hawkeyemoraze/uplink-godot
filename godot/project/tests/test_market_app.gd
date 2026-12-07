# ReImagined (Godot front end): the Market app (apps/market) lists the exchange through the econ.* and
# stock.* commands and trades through its own Buy and Sell buttons.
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
		desk.bot("newagent gdmarket")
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
	for line in desk.bot("ui app market state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _pick() -> Dictionary:
	# a trading company with the cheapest shares, so a small buy is always affordable
	var pick := {}
	for c: Dictionary in desk.client.result("econ.companies").get("companies", []):
		if c["trading"] and (pick.is_empty() or float(c["price"]) < float(pick["price"])):
			pick = c
	return pick


func test_market_lists_the_companies_and_charts_one() -> void:
	assert_str(desk.bot("ui open market")).starts_with("market|")
	var core: Array = desk.client.result("econ.companies").get("companies", [])
	var st := _state()
	assert_int(int(st["companies"])).is_equal(core.size())
	if core.is_empty():
		return
	var pick := _pick()
	if pick.is_empty():
		return
	var shown: String = desk.bot("ui app market select " + str(pick["name"]))
	assert_str(shown).starts_with(str(pick["name"]))
	st = _state()
	assert_str(st["selected"]).is_equal(str(pick["name"]))
	assert_int(int(st["chart"])).is_equal(desk.client.result("econ.company", {"name": pick["name"]}).get("daily", []).size())
	var filtered: String = desk.bot("ui app market list " + str(pick["name"]))
	assert_str(filtered).contains(str(pick["name"]))
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_buy_then_sell_through_the_buttons() -> void:
	desk.bot("ui open market")
	var pick := _pick()
	if pick.is_empty():
		return
	var n := str(pick["name"])
	desk.bot("ui app market select " + n)
	desk.bot("ui app market qty 2")
	var owned_before := int(desk.client.result("econ.company", {"name": n})["owned"])
	var quoted := int(_state()["quote_cost"])
	assert_int(quoted).is_equal(int(desk.client.result("stock.quote", {"company": n, "qty": 2})["cost"]))
	var r: String = desk.bot("ui app market buy")
	assert_str(r).contains("code=\n")
	# what the trade itself records: the company's owned shares and the portfolio
	assert_int(int(desk.client.result("econ.company", {"name": n})["owned"])).is_equal(owned_before + 2)
	assert_str(desk.bot("ui app market portfolio")).contains(n)
	assert_str(_state()["sell_enabled"]).is_equal("1")
	r = desk.bot("ui app market sell")
	assert_str(r).contains("code=\n")
	assert_int(int(desk.client.result("econ.company", {"name": n})["owned"])).is_equal(owned_before)


func test_bad_commands_are_reported() -> void:
	desk.bot("ui open market")
	assert_str(desk.bot("ui app market select No Such Company Ltd")).starts_with("error: no company")
	assert_str(desk.bot("ui app market qty 0")).starts_with("error:")
	assert_str(desk.bot("ui app market fly")).starts_with("error: unknown market command")
