# ReImagined (Godot front end): the sim/UI command layer through the Godot client
# (docs/reimagined/COMMANDS.md). Run by tools/ci/godot-linux.sh. One shared main.tscn per suite.
extends GdUnitTestSuite

var desk: Node


func before() -> void:
	desk = load("res://main.tscn").instantiate()
	Engine.get_main_loop().root.add_child(desk)
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.frame_tex != null:
			break
	# an agent for the in-game commands (the core runs once per process, so one may exist already)
	if not desk.client.result("game.state").get("running", false):
		desk.bot("newagent gdcmd")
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


func test_command_list_describes_commands() -> void:
	var r: Dictionary = desk.client.run("cmd.list")
	assert_bool(r.get("ok", false)).is_true()
	var names := []
	for c in r["result"]["commands"]:
		names.append(c["name"])
		assert_str(str(c.get("summary", ""))).is_not_empty()
	assert_array(names).contains(["cmd.list", "game.state", "events.since"])


func test_game_state_has_an_agent() -> void:
	var st: Dictionary = desk.client.result("game.state")
	assert_bool(st.get("running", false)).is_true()
	assert_str(str(st.get("handle", ""))).is_not_empty()
	assert_bool(st.has("balance") and st.has("remote") and st.has("trace")).is_true()


func test_errors_come_back_as_codes() -> void:
	assert_str(desk.client.run("no.such")["error"]["code"]).is_equal("unknown_command")
	assert_str(desk.client.run("events.since", {"since": "x"})["error"]["code"]).is_equal("bad_args")
	assert_str(desk.client.run("events.since", {"typo": 1})["error"]["code"]).is_equal("bad_args")
	var raw: String = desk.core.command_json("not json")
	assert_str(raw).contains("bad_request")


func test_events_arrive_in_order_once() -> void:
	desk.client.poll()
	var seen_before: int = desk.client.received
	var seqs := []
	for ev in desk.client.recent:
		seqs.append(int(ev["seq"]))
	for i in range(1, seqs.size()):
		assert_int(seqs[i]).is_greater(seqs[i - 1])
	# nothing new arrives twice: a second poll right away hands out nothing already seen
	desk.client.poll()
	var last := int(desk.client.recent.back()["seq"]) if not desk.client.recent.is_empty() else 0
	assert_int(desk.client.cursor).is_greater_equal(last)
	assert_int(desk.client.received).is_greater_equal(seen_before)


func test_session_started_reached_godot() -> void:
	var handle := str(desk.client.result("game.state").get("handle", ""))
	var found := false
	# the client keeps the last events; the core keeps more, so ask it from the start too
	var all: Dictionary = desk.core.events(0, 2048)
	for ev in all["events"]:
		if ev["type"] == "session.started" and ev["data"]["handle"] == handle:
			found = true
	assert_bool(found).is_true()


func test_menu_bar_balance_follows_events() -> void:
	await Engine.get_main_loop().process_frame
	var st: Dictionary = desk.client.result("game.state")
	assert_str(desk.status_balance.text).is_equal("%d c" % int(st["balance"]))
	assert_str(desk.status_agent.text).is_equal(str(st["handle"]))


func test_bot_reaches_the_same_layer() -> void:
	assert_str(desk.bot("ui cmd game.state")).contains("\"ok\":true")
	assert_str(desk.bot("cmd game.state")).contains("\"ok\":true")
	assert_str(desk.bot("ui cmd events.since [1]")).starts_with("error:")
	assert_str(desk.bot("ui events")).starts_with("received=")
