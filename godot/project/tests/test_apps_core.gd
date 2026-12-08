# ReImagined (Godot front end): the native Mail and Missions shell apps against the real core,
# through main.tscn (docs/reimagined/GODOT.md, GODOT_SHELL.md, COMMANDS.md). The core-free
# checks of the same apps are in test_apps.gd. Run by tools/ci/godot-linux.sh.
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


func before_test() -> void:
	# every test starts with both apps open, Mail on top
	desk.bot("ui open missions")
	desk.bot("ui open mail")


func _frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame


func _items(cmd: String) -> Array:
	return desk.client.result(cmd).get("items", [])


func test_dock_toggles_the_app_windows() -> void:
	for app in ["mail", "missions"]:
		desk.bot("ui wm close " + app)
		assert_object(desk.get(app + "_app")).is_null()
		assert_str(desk.bot("ui state")).contains(app + "_window=0")
		assert_str(desk.bot("ui click dock_" + app)).is_equal("ok\n")
		assert_object(desk.get(app + "_app")).is_not_null()
		assert_str(desk.bot("ui wm list")).contains(app + "|1|1|")
		assert_str(desk.bot("ui state")).contains(app + "_window=1")
		assert_str(desk.bot("ui list")).contains("dock_%s|1|1|" % app)
		desk.bot("ui click dock_" + app)           # focused: stays open (macOS)
		assert_str(desk.bot("ui state")).contains(app + "_window=1")
		desk.bot("ui wm min " + app)
		assert_str(desk.bot("ui state")).contains(app + "_window=0")
		assert_str(desk.bot("ui wm list")).contains(app + "|0|")
		desk.bot("ui click dock_" + app)           # restore
		assert_str(desk.bot("ui state")).contains(app + "_window=1")


func test_apps_get_the_core_client() -> void:
	assert_object(desk.desktop.client).is_same(desk.client)
	assert_object(desk.mail_app.client).is_same(desk.client)
	assert_object(desk.missions_app.client).is_same(desk.client)


func test_mail_rows_match_messages_list() -> void:
	var items := _items("messages.list")
	assert_int(desk.mail_app.rows.size()).is_equal(items.size())
	var n := items.size()
	for i in n:      # newest first (R21): row i is messages.list item n-1-i, and says its index
		assert_str(str(desk.mail_app.rows[i]["subject"])).is_equal(str(items[n - 1 - i]["subject"]))
		assert_int(int(desk.mail_app.rows[i]["index"])).is_equal(int(items[n - 1 - i]["index"]))
		assert_str(desk.mail_app.tree.get_root().get_child(i).get_text(0)).is_equal(str(items[n - 1 - i]["from"]))
	assert_str(desk.bot("ui mail")).starts_with("rows=%d " % items.size())
	assert_str(desk.bot("ui app mail rows")).is_equal(desk.bot("ui mail"))


func test_open_mail_shows_its_body() -> void:
	var items := _items("messages.list")
	assert_int(items.size()).is_greater(0)     # a new agent has the welcome mail
	var last := items.size() - 1      # the oldest mail: the list is newest first
	var want := str(desk.client.result("message.read", {"index": int(items[0]["index"])})["body"])
	assert_str(desk.mail_app.open(last)).is_equal(want)
	assert_str(desk.mail_app.body.text).is_equal(want)
	assert_object(desk.mail_app.tree.get_selected()).is_equal(desk.mail_app.tree.get_root().get_child(last))
	assert_str(desk.bot("ui mail open %d" % last)).contains(want)
	assert_str(desk.bot("ui mail open 9999")).starts_with("error")
	assert_str(desk.bot("ui mail open x")).starts_with("error")


func test_ui_words_open_a_closed_app() -> void:
	desk.bot("ui wm close mail")
	desk.bot("ui wm close missions")
	assert_str(desk.bot("ui mail")).starts_with("rows=")
	assert_str(desk.bot("ui state")).contains("mail_window=1")
	assert_str(desk.bot("ui missions")).starts_with("rows=")
	assert_str(desk.bot("ui state")).contains("missions_window=1")
	assert_str(desk.bot("ui mail frob")).starts_with("error")


func test_lists_are_not_polled() -> void:
	# A refresh is only allowed for an event. Other suites share the game and can leave mail or a
	# contract on its way (a plot screen's news, a gateway order): a window in which the game's own
	# lists changed does not count, so try a quiet one (up to 5 times).
	for attempt in 5:
		var m: int = desk.mail_app.refreshes
		var k: int = desk.missions_app.refreshes
		var mails := _items("messages.list").size()
		var missions := _items("missions.list").size()
		await _frames(30)
		if _items("messages.list").size() != mails or _items("missions.list").size() != missions:
			continue
		assert_int(desk.mail_app.refreshes).is_equal(m)
		assert_int(desk.missions_app.refreshes).is_equal(k)
		return
	fail("the game's mail or missions changed in every window")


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
	desk.bot("ui wm focus missions")             # Mail in the background: the new mail is unread
	var unread: int = desk.mail_unread
	var toasts: int = desk.desktop.notify.history().size()
	var r: Dictionary = desk.client.run("mission.complete", {"index": int(mission["index"])})
	assert_str(str(r.get("error", {}).get("code", ""))).is_equal("not_accepted")
	await _frames(2)
	assert_int(desk.mail_app.rows.size()).is_greater(mails_before)
	assert_int(desk.mail_app.rows.size()).is_equal(_items("messages.list").size())
	# the employer's reply is among the new rows (suites share the game: another mail, e.g. from
	# Uplink Corporation after a plot suite, can land in the same frames)
	var replied := false
	for i in desk.mail_app.rows.size() - mails_before:      # newest first: the new mail is on top
		if str(desk.mail_app.rows[i]["from"]) == str(mission["contact"]):
			replied = true
	assert_bool(replied).override_failure_message("no new mail from %s" % str(mission["contact"])).is_true()
	var got := false
	for ev in desk.client.seen("message.received"):
		if str(ev["data"]["from"]) == str(mission["contact"]):
			got = true
	assert_bool(got).is_true()
	# toast and dock badge for the new mail; focusing Mail clears the badge
	assert_int(desk.mail_unread).is_greater(unread)
	assert_int(desk.desktop.dock.badge("mail")).is_equal(desk.mail_unread)
	assert_int(desk.desktop.notify.history().size()).is_greater(toasts)
	assert_str(str(desk.desktop.notify.history().back()["app"])).is_equal("mail")
	desk.bot("ui wm focus mail")
	assert_int(desk.mail_unread).is_equal(0)
	assert_int(desk.desktop.dock.badge("mail")).is_equal(0)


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
	assert_str(desk.mail_app.open(0)).contains("Filler mail 10")       # newest first
	assert_str(desk.mail_app.open(9)).contains("Filler mail 1")
	OS.set_environment("RI_CHEATS", "0")


func test_theme_check_with_apps_open() -> void:
	desk.mail_app.open(0)
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_mail_fits_a_small_window() -> void:
	desk.bot("ui open mail")
	if desk.mail_app.rows.size() > 0:
		desk.mail_app.open(0)
	assert_str(desk.bot("ui wm resize mail 480 360")).starts_with("mail|")
	await _frames(3)
	var app: Control = desk.mail_app
	# everything the app needs fits in the window's content area: nothing spills past the bottom
	assert_float(app.get_combined_minimum_size().y).is_less_equal(app.size.y)
	var win: Control = desk.desktop.wm.window("mail")
	assert_float(app.get_global_rect().end.y).is_less_equal(win.get_global_rect().end.y)
	assert_bool(app.clip_contents).is_true()
	desk.bot("ui wm resize mail 680 480")


func test_complete_button_hands_the_mission_in() -> void:
	desk.bot("ui open missions")
	assert_str(desk.bot("job take")).starts_with("taken=1")
	await _frames(2)
	var row: int = desk.missions_app.rows.size() - 1
	var mission: Dictionary = desk.missions_app.rows[row]
	desk.missions_app.open(row)
	var st: String = desk.bot("ui app missions state")
	assert_str(st).contains("complete_enabled=1\n")
	assert_str(desk.bot("ui app missions complete No_Such_File")).starts_with("error:")
	var mails_before: int = _items("messages.list").size()
	# not done yet: the employer refuses by mail, the mission stays and the status line says why
	st = desk.bot("ui app missions complete")
	assert_str(st).contains("code=not_accepted\n")
	assert_str(st).contains("status=Not accepted: the employer explains why by mail.\n")
	await _frames(2)
	assert_int(_items("messages.list").size()).is_greater(mails_before)   # what mission.complete records: the reply mail
	var still := false
	for m: Dictionary in _items("missions.list"):
		still = still or int(m["index"]) == int(mission["index"])
	assert_bool(still).is_true()
	# the Attach list offers the gateway's files
	assert_int(int(desk.bot("ui app missions state").split("attachments=")[1].split("\n")[0])).is_equal(_items("software.list").size())


## A mail's links show as buttons under the body and its codes after the body; a link button opens
## the Connection app with that computer as the target.
func test_mail_links_open_in_connection() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("cheat clearinbox")
	desk.bot("cheat fillinbox")                 # the first filler mail carries the InterNIC link and a code
	await _frames(2)
	OS.set_environment("RI_CHEATS", "0")
	var first: int = desk.mail_app.rows.size() - 1     # newest first: the first filler is the bottom row
	var read: Dictionary = desk.client.result("message.read", {"index": int(desk.mail_app.rows[first]["index"])})
	assert_array(read.get("links", [])).has_size(1)
	var ip := str(read["links"][0])
	var body: String = desk.bot("ui app mail open %d" % first)
	assert_str(body).contains("Codes included:")
	assert_str(body).contains("[InterNIC")
	assert_str(body).contains("- cheat-code")
	var links: String = desk.bot("ui app mail links")
	assert_str(links).starts_with("links=1\n")
	assert_str(links).contains("0|%s|InterNIC" % ip)
	assert_bool(desk.mail_app.links_bar.visible).is_true()
	assert_str(desk.bot("ui app mail link 3")).starts_with("error: no link 3")
	assert_str(desk.bot("ui app mail link 0")).contains("target=%s" % ip)
	assert_object(desk.desktop.wm.window("connection")).is_not_null()
	assert_str(desk.bot("ui app connection state")).contains("target=%s\n" % ip)
	desk.bot("ui app mail open 0")                 # a mail without links hides the bar
	assert_str(desk.bot("ui app mail links")).starts_with("links=0\n")
	assert_bool(desk.mail_app.links_bar.visible).is_false()
	assert_str(desk.bot("ui theme check")).contains("violations=0")


## New mail and Reply write through the compose form and message.send; the status line says what the
## mail server did with it (an unknown address bounces).
func test_mail_compose_and_reply_send_through_message_send() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("cheat clearinbox")
	desk.bot("cheat fillinbox")
	await _frames(2)
	OS.set_environment("RI_CHEATS", "0")
	desk.bot("ui open mail")
	assert_str(desk.bot("ui app mail send")).starts_with("error:")      # no form open yet
	var st: String
	assert_str(desk.bot("ui app mail compose")).contains("composing=1\n")
	assert_str(desk.bot("ui app mail state")).contains("reply_to=-1\n")
	st = desk.bot("ui app mail send")                           # no address yet
	assert_str(st).contains("code=no_recipient\n")
	assert_str(st).contains("composing=1\n")
	desk.bot("ui app mail to nobody@nowhere-at-all.net")
	desk.bot("ui app mail subject Hello")
	desk.bot("ui app mail body Line one\\nLine two")
	assert_str(desk.mail_app.body_edit.text).is_equal("Line one\nLine two")
	assert_str(desk.bot("ui app mail attach No_Such_File")).starts_with("error:")
	st = desk.bot("ui app mail send")
	assert_str(st).contains("composing=0\n")
	assert_str(st).contains("code=bounced\n")
	assert_str(st).contains("there is no nobody@nowhere-at-all.net")
	# Reply fills To and "Re: ..." from the open mail; Cancel leaves without sending
	var oldest: int = desk.mail_app.rows.size() - 1     # newest first: test mail 1 is the bottom row
	desk.mail_app.open(oldest)
	assert_str(desk.bot("ui app mail state")).contains("reply_enabled=1\n")
	st = desk.bot("ui app mail reply")
	assert_str(st).contains("composing=1\n")
	assert_str(st).contains("to=Cheat Menu\n")
	assert_str(st).contains("subject=Re: Cheat menu test mail 1\n")
	assert_str(st).contains("reply_to=%d\n" % int(desk.mail_app.rows[oldest]["index"]))
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	assert_str(desk.bot("ui app mail cancel")).contains("composing=0\n")
