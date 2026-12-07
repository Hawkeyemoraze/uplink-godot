# ReImagined (Godot front end): the native Mail and Missions apps (scripts/apps/), built only on
# CoreClient (docs/reimagined/GODOT.md, COMMANDS.md). Run by tools/ci/godot-linux.sh.
# One shared main.tscn per suite (the core runs once per process).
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
		desk.bot("newagent gdapps")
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


func _frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame


func _items(cmd: String) -> Array:
	return desk.client.result(cmd).get("items", [])


func test_dock_toggles_the_app_windows() -> void:
	for app in ["mail", "missions"]:
		var win: Control = desk.get(app + "_window")
		assert_bool(win.visible).is_false()
		assert_str(desk.bot("ui click dock_" + app)).is_equal("ok\n")
		assert_bool(win.visible).is_true()
		assert_str(desk.bot("ui list")).contains(app + "_window|1|")
		assert_str(desk.bot("ui state")).contains(app + "_window=1")
		desk.bot("ui click dock_" + app)
		assert_bool(win.visible).is_false()
		assert_str(desk.bot("ui list")).contains(app + "_window|0|")


func test_mail_rows_match_messages_list() -> void:
	var items := _items("messages.list")
	assert_int(desk.mail_app.rows.size()).is_equal(items.size())
	for i in items.size():
		assert_str(str(desk.mail_app.rows[i]["subject"])).is_equal(str(items[i]["subject"]))
		assert_str(desk.mail_app.tree.get_root().get_child(i).get_text(0)).is_equal(str(items[i]["from"]))
	assert_str(desk.bot("ui mail")).starts_with("rows=%d " % items.size())


func test_open_mail_shows_its_body() -> void:
	var items := _items("messages.list")
	assert_int(items.size()).is_greater(0)     # a new agent has the welcome mail
	var last := items.size() - 1
	var want := str(desk.client.result("message.read", {"index": int(items[last]["index"])})["body"])
	assert_str(desk.mail_app.open(last)).is_equal(want)
	assert_str(desk.mail_app.body.text).is_equal(want)
	assert_object(desk.mail_app.tree.get_selected()).is_equal(desk.mail_app.tree.get_root().get_child(last))
	assert_str(desk.bot("ui mail open %d" % last)).contains(want)
	assert_str(desk.bot("ui mail open 9999")).starts_with("error")
	assert_str(desk.bot("ui mail open x")).starts_with("error")


func test_lists_are_not_polled() -> void:
	var m: int = desk.mail_app.refreshes
	var k: int = desk.missions_app.refreshes
	await _frames(30)
	assert_int(desk.mail_app.refreshes).is_equal(m)
	assert_int(desk.missions_app.refreshes).is_equal(k)


func test_game_mail_and_mission_show_up_after_their_events() -> void:
	var mails_before: int = desk.mail_app.rows.size()
	var missions_before: int = desk.missions_app.rows.size()
	# take a contract from the board (mission.added) ...
	var taken: String = desk.bot("job take")
	assert_str(taken).starts_with("taken=1")
	await _frames(2)
	assert_int(desk.missions_app.rows.size()).is_equal(missions_before + 1)
	assert_int(desk.missions_app.rows.size()).is_equal(_items("missions.list").size())
	var row: int = desk.missions_app.rows.size() - 1
	var mission: Dictionary = desk.missions_app.rows[row]
	assert_str(desk.missions_app.open(row)).contains(str(mission["description"]))
	assert_str(desk.bot("ui missions")).contains("|%d|%s" % [int(mission["pay"]), mission["description"]])
	assert_str(desk.bot("ui missions open %d" % row)).contains(str(mission["employer"]))
	# ... and report it done without the goods: the employer refuses by mail (message.received)
	var r: Dictionary = desk.client.run("mission.complete", {"index": int(mission["index"])})
	assert_str(str(r.get("error", {}).get("code", ""))).is_equal("not_accepted")
	await _frames(2)
	assert_int(desk.mail_app.rows.size()).is_greater(mails_before)
	assert_int(desk.mail_app.rows.size()).is_equal(_items("messages.list").size())
	var reply: Dictionary = desk.mail_app.rows.back()
	assert_str(str(reply["from"])).is_equal(str(mission["contact"]))
	var got := false
	for ev in desk.client.seen("message.received"):
		if str(ev["data"]["from"]) == str(mission["contact"]):
			got = true
	assert_bool(got).is_true()


func test_removed_and_new_mail_follow_events() -> void:
	OS.set_environment("RI_CHEATS", "1")
	assert_str(desk.bot("cheat clearinbox")).not_contains("error")
	await _frames(2)
	assert_int(desk.mail_app.rows.size()).is_equal(0)       # message.removed
	assert_int(desk.mail_app.selected).is_equal(-1)
	assert_str(desk.bot("ui mail")).starts_with("rows=0 ")
	assert_str(desk.bot("cheat fillinbox")).not_contains("error")
	await _frames(2)
	assert_int(desk.mail_app.rows.size()).is_equal(10)      # message.received x10
	assert_str(desk.mail_app.open(9)).contains("Filler mail 10")
	OS.set_environment("RI_CHEATS", "0")
