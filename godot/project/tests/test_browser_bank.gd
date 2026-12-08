# ReImagined (Godot front end): the Browser's bank panel (apps/browser/panels/bank_panel.gd). Logs in to
# the agent's own bank account through the Browser, reads the View account screen, then on the Loans
# screen borrows 100c and pays it back through the panel's own buttons, checking what the account records.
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


## The agent's account (ip, account, balance, loan) as bank.accounts reports it.
func _account(ip: String, acc: String) -> Dictionary:
	for it: Dictionary in desk.client.result("bank.accounts").get("items", []):
		if str(it["ip"]) == ip and str(it["account"]) == acc:
			return it
	return {}


func test_panel_takes_the_bank_screens() -> void:
	var b: Control = load("res://apps/browser/browser.gd").new()
	assert_bool(b.panels.has("account")).is_true()
	assert_bool(b.panels.has("loans")).is_true()
	assert_object(b.panels["account"]).is_same(b.panels["loans"])
	b.free()


func test_log_in_view_account_borrow_and_repay() -> void:
	desk.client.run("game.speed", {"speed": 1})
	desk.bot("ui open browser")
	var items: Array = desk.client.result("bank.accounts").get("items", [])
	assert_bool(items.is_empty()).override_failure_message("the agent has no bank account").is_false()
	if items.is_empty():
		return
	var ip := str(items[0]["ip"])
	var acc := str(items[0]["account"])
	if desk.client.result("connection.state").get("connected", false):
		desk.client.run("connection.disconnect")
	var c: Dictionary = desk.client.run("connection.connect", {"ip": ip, "hops": 0})
	assert_bool(c.get("ok", false)).override_failure_message(JSON.stringify(c)).is_true()
	await _wait_frames(20)
	desk.bot("ui app browser refresh")
	assert_str(_state()["kind"]).is_equal("menu")
	assert_str(desk.bot("ui app browser open Manage Existing Account")).contains("kind=userid\n")
	await _wait_frames(40)      # the login screen builds its boxes
	# a bank's login name is the account number; the password is the agent's ("bot" for newagent)
	var login: String = desk.bot("ui app browser login %s bot" % acc)
	assert_str(login).contains("code=\n")
	assert_str(login).override_failure_message(login).contains("kind=menu\n")

	# View account: what the screen shows is the account
	var view := _parse(desk.bot("ui app browser open View Account"))
	assert_str(view["kind"]).is_equal("account")
	assert_str(view["panel"]).is_equal("account")
	var rec := _account(ip, acc)
	assert_str(view["bank_account"]).is_equal(acc)
	assert_int(int(view["bank_balance"])).is_equal(int(rec["balance"]))
	assert_int(int(view["bank_loan"])).is_equal(int(rec["loan"]))
	assert_str(view["bank_rate"]).contains("apr")
	assert_str(view["borrow_enabled"]).is_equal("0")
	assert_int(int(view["bank_statement"])).is_equal(desk.client.result("bank.account").get("statement", []).size())
	assert_str(desk.bot("ui app browser borrow 100")).starts_with("error:")   # not on the account screen
	assert_str(desk.bot("ui app browser ok")).contains("kind=menu\n")

	# Loans: borrow 100, the account records it
	var loans := _parse(desk.bot("ui app browser open Loans"))
	assert_str(loans["kind"]).is_equal("loans")
	assert_str(loans["bank_pending"]).is_equal("0")
	# s3 F8: labels one letter per line pushed Borrow / Repay below the default-size window
	await _wait_frames(3)
	var panel: Control = desk.desktop.wm.content_of("browser").find_child("BankPanel", true, false)
	var win: Control = desk.desktop.wm.window("browser")
	var borrow: Control = panel.find_child("Borrow", true, false)
	assert_bool(win.get_global_rect().encloses(borrow.get_global_rect())).override_failure_message(
			"Borrow %s outside the window %s" % [borrow.get_global_rect(), win.get_global_rect()]).is_true()
	for l: Node in panel.find_child("Figures", true, false).get_children():
		if l is Label and (l as Label).text != "":
			assert_float((l as Control).size.y).override_failure_message((l as Label).text).is_less(40.0)
	var before := _account(ip, acc)
	if int(loans["bank_loan"]) + 100 > int(loans["bank_max_loan"]):
		# earlier suites used the credit up: paying 100 back raises the limit (credit rating +1)
		assert_str(desk.bot("ui app browser repay 100")).contains("code=\n")
		desk.bot("ui app browser open Loans")
		before = _account(ip, acc)
	var borrowed: String = desk.bot("ui app browser borrow 100")
	assert_str(borrowed).override_failure_message(borrowed).contains("code=\n")
	assert_str(borrowed).contains("kind=menu\n")         # OK books it and goes back to the account menu
	var after_borrow := _account(ip, acc)
	assert_int(int(after_borrow["loan"])).is_equal(int(before["loan"]) + 100)
	assert_int(int(after_borrow["balance"])).is_equal(int(before["balance"]) + 100)
	await _wait_frames(3)       # Godot reads the core's events once a frame
	assert_str(desk.bot("ui events bank.loan")).contains("\"change\":100")

	# the Loans screen shows the new loan; pay it back
	var again := _parse(desk.bot("ui app browser open Loans"))
	assert_int(int(again["bank_loan"])).is_equal(int(after_borrow["loan"]))
	assert_str(desk.bot("ui app browser borrow 150")).contains("code=bad_amount\n")
	assert_str(desk.bot("ui app browser borrow abc")).contains("code=bad_amount\n")
	var repaid: String = desk.bot("ui app browser repay 100")
	assert_str(repaid).contains("code=\n")
	var after_repay := _account(ip, acc)
	assert_int(int(after_repay["loan"])).is_equal(int(before["loan"]))
	assert_int(int(after_repay["balance"])).is_equal(int(before["balance"]))

	# back on View account the booked loan shows
	var shown := _parse(desk.bot("ui app browser open View Account"))
	assert_int(int(shown["bank_loan"])).is_equal(int(before["loan"]))
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.client.run("connection.disconnect")
