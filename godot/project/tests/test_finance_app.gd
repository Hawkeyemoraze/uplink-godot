# ReImagined (Godot front end): the Finance app (apps/finance) lists the agent's accounts and
# moves money through bank.transfer, opening a second account with bank.open, only while
# connected to the bank, as the bank's own screens require.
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
		desk.bot("newagent gdfinance")
		for i in 600:
			await Engine.get_main_loop().process_frame
			if desk.client.result("game.state").get("running", false):
				break
	for i in 5:
		await Engine.get_main_loop().process_frame


func after() -> void:
	if is_instance_valid(desk):
		desk.client.run("connection.disconnect")
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _state() -> Dictionary:
	var out := {}
	for line in desk.bot("ui app finance state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _settle() -> void:
	desk.client.poll()
	await Engine.get_main_loop().process_frame
	await Engine.get_main_loop().process_frame


func test_accounts_match_the_core_and_buttons_need_the_bank() -> void:
	desk.client.run("connection.disconnect")
	assert_str(desk.bot("ui open finance")).starts_with("finance|")
	await _settle()
	var acc: Dictionary = desk.client.result("bank.accounts")
	var st := _state()
	assert_int(int(st["accounts"])).is_equal(acc["items"].size())
	assert_int(int(st["accounts"])).is_greater(0)
	assert_str(st["total"]).is_equal("Total %d c" % int(acc["total"]))
	assert_str(st["connected_bank"]).is_equal("")
	assert_str(st["transfer_enabled"]).is_equal("0")
	assert_str(st["open_enabled"]).is_equal("0")
	assert_str(desk.bot("ui app finance transfer")).starts_with("error: transfer disabled")
	var rows: String = desk.bot("ui app finance accounts")
	assert_str(rows).contains(str(acc["items"][0]["account"]))
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_open_an_account_and_transfer_into_it() -> void:
	desk.client.run("connection.disconnect")
	desk.bot("ui open finance")
	var acc: Dictionary = desk.client.result("bank.accounts")
	var first: Dictionary = acc["items"][0]
	var c: Dictionary = desk.client.run("connection.connect", {"ip": first["ip"], "hops": 0})
	assert_bool(c.get("ok", false)).override_failure_message(JSON.stringify(c)).is_true()
	await _settle()
	desk.bot("ui app finance refresh")
	var st := _state()
	assert_str(st["connected_bank"]).is_equal(str(first["ip"]))
	assert_str(st["open_enabled"]).is_equal("1")
	var name := "Gd%d" % (Time.get_ticks_usec() % 100000)
	var r: String = desk.bot("ui app finance open %s pw" % name)
	assert_str(r).contains("code=\n")
	st = _state()
	assert_int(int(st["accounts"])).is_equal(acc["items"].size() + 1)
	# the new account is filled in as the target; send 25c from the first account
	assert_str(desk.bot("ui app finance select 0")).is_equal("selected=0\n")
	desk.bot("ui app finance amount 25")
	var before := int(first["balance"])
	r = desk.bot("ui app finance transfer")
	assert_str(r).contains("code=\n")
	var after: Dictionary = desk.client.result("bank.accounts")
	assert_int(int(after["items"][0]["balance"])).is_equal(before - 25)
	desk.client.poll()
	assert_bool(desk.client.seen("bank.transfer").is_empty()).is_false()
	assert_str(_state()["status"]).contains("%d c left in #%s." % [before - 25, first["account"]])
	# money lands afterwards (a mission pays): the line follows the row instead of the old balance (R5)
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("cheat credits10k")
	OS.set_environment("RI_CHEATS", "0")
	await _settle()
	desk.bot("ui app finance refresh")
	var now := int(desk.client.result("bank.accounts")["items"][0]["balance"])
	if now != before - 25:
		assert_str(_state()["status"]).contains("#%s now holds %d c." % [first["account"], now])
	else:
		assert_str(_state()["status"]).contains("%d c left in #%s." % [now, first["account"]])
	# an overdraft is refused and reported with its code
	desk.bot("ui app finance amount 99999999")
	desk.bot("ui app finance transfer")
	assert_str(_state()["code"]).is_equal("no_money")
	desk.client.run("connection.disconnect")
	await _settle()
	desk.bot("ui app finance refresh")
	assert_str(_state()["transfer_enabled"]).is_equal("0")
	assert_str(desk.bot("ui app finance fly")).starts_with("error: unknown finance command")
