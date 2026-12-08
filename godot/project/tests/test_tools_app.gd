# ReImagined (Godot front end): the Tools app (apps/tools) lists programs and running tasks
# and starts and closes programs through its own buttons.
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
		desk.bot("newagent gdtools")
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
	for line in desk.bot("ui app tools state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _programs() -> Array:
	var out := []
	for it: Dictionary in desk.client.result("software.list").get("items", []):
		if it["type"] == "program":
			out.append(it)
	return out


func test_programs_and_tasks_match_the_core() -> void:
	assert_str(desk.bot("ui open tools")).starts_with("tools|")
	desk.bot("ui app tools refresh")
	var st := _state()
	assert_int(int(st["programs"])).is_equal(_programs().size())
	assert_int(int(st["tasks"])).is_equal(desk.client.result("tools.list")["tasks"].size())
	assert_str(st["run_enabled"]).is_equal("0")      # nothing selected
	assert_str(desk.bot("ui theme check")).contains("violations=0")


func test_run_a_program_then_close_it() -> void:
	desk.bot("ui open tools")
	desk.bot("ui app tools refresh")
	var pick := ""
	for it: Dictionary in _programs():
		if not ["File_Copier", "File_Deleter", "Log_Deleter"].has(str(it["title"])):
			pick = str(it["title"])
			break
	if pick == "":
		# the starting kit can be file tools only: buy a program that runs without a target
		assert_bool(desk.client.run("shop.buy", {"title": "Trace_Tracker"}).get("ok", false)).is_true()
		desk.bot("ui app tools refresh")
		pick = "Trace_Tracker"
	var before: Array = desk.client.result("tools.list")["tasks"]
	assert_str(desk.bot("ui app tools select " + pick)).contains("run_enabled=1\n")
	var r: String = desk.bot("ui app tools run")
	assert_str(r).contains("code=\n")
	# what the task manager itself records: one more task, with that name
	var after: Array = desk.client.result("tools.list")["tasks"]
	assert_int(after.size()).is_equal(before.size() + 1)
	var pid := -1
	for t: Dictionary in after:
		if str(t["name"]) == pick:
			pid = int(t["pid"])
	assert_int(pid).is_not_equal(-1)
	assert_str(desk.bot("ui app tools task %d" % pid)).contains("close_enabled=1\n")
	assert_str(desk.bot("ui app tools close")).contains("code=\n")
	for t: Dictionary in desk.client.result("tools.list")["tasks"]:
		assert_int(int(t["pid"])).is_not_equal(pid)


func test_file_tools_need_a_file_target() -> void:
	desk.bot("ui open tools")
	desk.client.run("connection.disconnect")
	desk.bot("ui app tools refresh")
	var has_copier := false
	for it: Dictionary in _programs():
		has_copier = has_copier or str(it["title"]) == "File_Copier"
	if not has_copier:
		return
	var st: String = desk.bot("ui app tools select File_Copier")
	assert_str(st).contains("target_kind=\n")
	assert_str(st).contains("run_enabled=0\n")
	assert_str(desk.bot("ui app tools run")).starts_with("error: run is disabled")
	assert_str(desk.bot("ui app tools target 0")).starts_with("error: no target")
	assert_str(desk.bot("ui app tools fly")).starts_with("error: unknown tools command")


func test_a_download_that_finishes_is_selected_for_deliver() -> void:
	desk.bot("ui open tools")
	var app: Control = desk._app("tools")
	assert_object(app).is_not_null()
	var idle := {"pid": 91, "name": "File_Copier", "state": "idle", "percent": 0}
	app._show_tasks([idle, {"pid": 92, "name": "File_Copier", "state": "working", "percent": 50}])
	app.tasks_list.select(0)                    # the player picked the idle copier
	app._update_buttons()
	assert_str(_state()["deliver_enabled"]).is_equal("0")
	var done := {"pid": 92, "name": "File_Copier", "state": "waiting_for_target", "percent": 100}
	app._show_tasks([idle, done])               # 92 has just finished: it is selected, Deliver lights up
	assert_int(app._selected_pid()).is_equal(92)
	assert_str(_state()["deliver_enabled"]).is_equal("1")
	app.tasks_list.select(0)                    # the player goes back to 91: a later refresh keeps that
	app._show_tasks([idle, done])
	assert_int(app._selected_pid()).is_equal(91)
	app._read_tasks(true)                       # back to what the core runs


## Decrypter and Log_UnDeleter work on a file or log the player clicks; started without one
## they sit idle, so Run waits for a target like the other file and log tools.
func test_decrypter_and_log_undeleter_need_a_target() -> void:
	desk.bot("ui open tools")
	var app: Control = desk._app("tools")
	assert_str(app._needs("Decrypter")).is_equal("file")
	assert_str(app._needs("Log_UnDeleter")).is_equal("log")
	desk.client.run("connection.disconnect")
	var owned := false
	for it: Dictionary in _programs():
		owned = owned or str(it["title"]) == "Decrypter"
	if not owned:
		assert_bool(desk.client.run("shop.buy", {"title": "Decrypter"}).get("ok", false)).is_true()
	desk.bot("ui app tools refresh")
	var st: String = desk.bot("ui app tools select Decrypter")
	assert_str(st).contains("target_kind=\n")
	assert_str(st).contains("run_enabled=0\n")


## Two versions of one program are two rows: "select <title> <version>" picks the version.
func test_select_picks_a_version() -> void:
	desk.bot("ui open tools")
	for v in [1, 2]:
		var have := false
		for it: Dictionary in _programs():
			have = have or (str(it["title"]) == "Trace_Tracker" and int(it["version"]) == v)
		if not have:
			assert_bool(desk.client.run("shop.buy", {"title": "Trace_Tracker", "version": v}).get("ok", false)).is_true()
	desk.bot("ui app tools refresh")
	assert_str(desk.bot("ui app tools select Trace_Tracker 2")).contains("selected=Trace_Tracker|2\n")
	assert_str(desk.bot("ui app tools select Trace_Tracker 1")).contains("selected=Trace_Tracker|1\n")
	assert_str(desk.bot("ui app tools select Trace_Tracker 7")).starts_with("error: no program")
