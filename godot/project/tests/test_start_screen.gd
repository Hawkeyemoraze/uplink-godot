# ReImagined (Godot front end): the native start screen (apps/start) logs in and registers agents
# through session.list / session.new / session.load / session.end, without the classic login screen.
extends GdUnitTestSuite

var desk: Node


func before() -> void:
	desk = load("res://main.tscn").instantiate()
	Engine.get_main_loop().root.add_child(desk)
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.frame_tex != null:
			break


func after() -> void:
	if is_instance_valid(desk):
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _state() -> Dictionary:
	var out := {}
	for line in desk.bot("ui start state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _settle(frames: int = 30) -> void:
	for i in frames:
		await Engine.get_main_loop().process_frame


func _end_session() -> void:
	if desk.client.result("game.state").get("running", false):
		desk.client.run("session.end")
	await _settle()


func test_register_log_out_and_continue() -> void:
	await _end_session()
	var st := _state()
	assert_str(st["shown"]).is_equal("1")
	assert_str(st["visible"]).is_equal("1")
	var ch: String = desk.bot("ui start choices")
	assert_str(ch).contains("difficulties=")
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	# refusals come back as codes and keep the screen up
	desk.bot("ui start new bad.handle pw")
	assert_str(_state()["code"]).is_equal("bad_handle")
	assert_str(desk.bot("ui start new x pw opening=2 flavour=1")).starts_with("error: unknown option")
	# a new agent with the opening day
	var handle := "gdstart%d" % (Time.get_ticks_usec() % 100000)
	desk.bot("ui start new %s bot opening=1" % handle)   # "bot": later suites log in with it
	await _settle()
	st = _state()
	assert_str(st["code"]).is_equal("")
	assert_str(st["shown"]).is_equal("0")
	assert_str(st["visible"]).is_equal("0")
	var gs: Dictionary = desk.client.result("game.state")
	assert_str(str(gs.get("handle", ""))).is_equal(handle)
	assert_str(desk.bot("ui status")).contains("agent=" + handle)
	# log out: the screen comes back with the agent listed; continue loads it
	desk.client.run("session.end")
	await _settle()
	st = _state()
	assert_str(st["shown"]).is_equal("1")
	assert_str(desk.bot("ui start agents")).contains(handle + "\n")
	var rows: PackedStringArray = desk.bot("ui start agents").split("\n", false)
	desk.bot("ui start select %d" % rows.find(handle))
	desk.bot("ui start continue")
	await _settle()
	assert_str(_state()["shown"]).is_equal("0")
	assert_str(str(desk.client.result("game.state").get("handle", ""))).is_equal(handle)
	assert_str(desk.bot("ui start fly")).starts_with("error: unknown start command")


# Playtests s2 #2 (stale "must be identical" after fixing Confirm) and s4 #22 (card jumps when
# switching tabs). A standalone screen: no core needed for the form.
func test_card_keeps_its_size_and_input_errors_clear() -> void:
	var sc: Control = load("res://apps/start/start_screen.gd").new()
	Engine.get_main_loop().root.add_child(sc)
	await _settle(3)
	sc.tabs.current_tab = 0
	await _settle(3)
	var h0: float = sc.card.size.y
	sc.tabs.current_tab = 1
	await _settle(3)
	assert_float(sc.card.size.y).is_equal_approx(h0, 0.5)
	assert_float((sc.card.get_theme_stylebox("panel") as StyleBoxFlat).bg_color.a).is_equal(1.0)
	sc.password_edit.text = "a"
	sc.confirm_edit.text = "b"
	sc.start_new()
	assert_str(str(sc.status.get_meta("code", ""))).is_equal("mismatch")
	sc.confirm_edit.text = "a"
	sc.confirm_edit.text_changed.emit("a")
	assert_str(str(sc.status.get_meta("code", ""))).is_equal("")
	assert_str(sc.status.text).is_equal("")
	sc.queue_free()
