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


## Proxy_Disable / Firewall_Disable have only a Go button in their window: Run starts the tool and
## presses it, so it starts working on the connected computer instead of sitting idle.
func test_run_presses_go_on_the_disable_tools() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.client.run("game.speed", {"speed": 1})
	if desk.client.result("connection.state").get("connected", false):
		desk.client.run("connection.disconnect")
	var owned := false
	for it: Dictionary in _programs():
		owned = owned or str(it["title"]) == "Firewall_Disable"
	if not owned:
		desk.bot("cheat credits10k")
		assert_bool(desk.client.run("shop.buy", {"title": "Firewall_Disable", "version": 1}).get("ok", false)).is_true()
	var ip := ""
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["computer"]).contains("Uplink Test Machine"):
			ip = str(l["ip"])
	assert_bool(desk.client.run("connection.connect", {"ip": ip, "hops": 0}).get("ok", false)).is_true()
	desk.bot("ui open tools")
	desk.bot("ui app tools refresh")
	assert_str(desk.bot("ui app tools select Firewall_Disable")).contains("run_enabled=1\n")
	assert_str(desk.bot("ui app tools run")).contains("code=\n")
	# what the task records: it has left idle (analysing, disabling, failed or finished)
	var state := ""
	for t: Dictionary in desk.client.result("tools.list")["tasks"]:
		if str(t["name"]) == "Firewall_Disable":
			state = str(t.get("state", ""))
			desk.client.run("tool.close", {"pid": int(t["pid"])})
	assert_str(state).is_not_empty()
	assert_str(state).is_not_equal("idle")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


## A cracker's Run aims it at the login screen the Browser shows; with none it says so and starts
## nothing (it used to leave an idle Password_Breaker nothing could aim).
func test_cracker_run_needs_a_login_screen() -> void:
	if desk.client.result("connection.state").get("connected", false):
		desk.client.run("connection.disconnect")
	var owned := false
	for it: Dictionary in _programs():
		owned = owned or str(it["title"]) == "Password_Breaker"
	if not owned:
		OS.set_environment("RI_CHEATS", "1")
		desk.bot("cheat credits10k")
		OS.set_environment("RI_CHEATS", "0")
		assert_bool(desk.client.run("shop.buy", {"title": "Password_Breaker"}).get("ok", false)).is_true()
	desk.bot("ui open tools")
	desk.bot("ui app tools refresh")
	var before: int = desk.client.result("tools.list")["tasks"].size()
	desk.bot("ui app tools select Password_Breaker")
	var st := _state()
	desk.bot("ui app tools run")
	st = _state()
	assert_str(st["code"]).is_equal("no_login")
	assert_int(desk.client.result("tools.list")["tasks"].size()).is_equal(before)


## Log_Deleter on a selected log: the log is wiped, the task line says done (it stays resident, as in
## the classic task manager), and running it again closes the idle copy instead of piling them up.
func test_log_deleter_wipes_the_log_and_does_not_pile_up() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.client.run("game.speed", {"speed": 1})
	if desk.client.result("connection.state").get("connected", false):
		desk.client.run("connection.disconnect")
	var owned := false
	for it: Dictionary in _programs():
		owned = owned or str(it["title"]) == "Log_Deleter"
	if not owned:
		desk.bot("cheat credits10k")
		assert_bool(desk.client.run("shop.buy", {"title": "Log_Deleter", "version": 1}).get("ok", false)).is_true()
	var ip := ""
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["computer"]).contains("Uplink Test Machine"):
			ip = str(l["ip"])
	assert_bool(desk.client.run("connection.connect", {"ip": ip, "hops": 0}).get("ok", false)).is_true()
	for i in 4:
		if str(desk.client.result("remote.screen").get("kind", "")) in ["userid", "password"]:
			break
		desk.client.run("remote.back")
	var said: String = desk.bot("cheat opencomp")
	var pw := said.substr(said.find("admin password: ") + "admin password: ".length()).strip_edges()
	assert_bool(desk.client.run("remote.login", {"user": "admin", "password": pw}).get("ok", false)).is_true()
	var options: Array = desk.client.result("remote.options").get("options", [])
	for i in options.size():
		if str(options[i].get("caption", "")).to_lower().contains("log"):
			desk.client.run("remote.menu", {"option": int(options[i].get("option", i))})
	assert_str(str(desk.client.result("remote.screen")["kind"])).is_equal("log")
	desk.bot("ui open tools")
	desk.bot("ui app tools refresh")
	assert_str(_state()["target_kind"]).is_equal("log")
	desk.bot("ui app tools select Log_Deleter")
	desk.bot("ui app tools target 0")
	assert_str(desk.bot("ui app tools run")).contains("code=\n")
	var until := Time.get_ticks_msec() + 20000
	while Time.get_ticks_msec() < until and not desk.bot("ui app tools tasks").contains("done"):
		await Engine.get_main_loop().process_frame
	assert_str(desk.bot("ui app tools tasks")).contains("Log_Deleter")
	assert_str(desk.bot("ui app tools tasks")).contains("done")
	# what the log bank records: the top row (the newest log) is wiped
	var logs: Array = desk.client.result("remote.logs").get("logs", [])
	assert_str(str(logs[-1].get("text", ""))).contains("Deleted")
	# again on the next log: still one Log_Deleter
	desk.bot("ui app tools refresh")
	desk.bot("ui app tools select Log_Deleter")
	desk.bot("ui app tools target 1")
	desk.bot("ui app tools run")
	var count := 0
	for t: Dictionary in desk.client.result("tools.list")["tasks"]:
		if str(t["name"]) == "Log_Deleter":
			count += 1
			desk.client.run("tool.close", {"pid": int(t["pid"])})
	assert_int(count).is_equal(1)
	# Delete my logs: every line from the route goes, one Log_Deleter after another
	desk.bot("ui app tools refresh")
	assert_str(desk.bot("ui app tools targets")).contains("● ")
	assert_str(desk.bot("ui app tools mylogs")).contains("code=\n")
	until = Time.get_ticks_msec() + 60000
	while Time.get_ticks_msec() < until and desk.bot("ui app tools targets").contains("● "):
		await Engine.get_main_loop().process_frame
	assert_str(desk.bot("ui app tools targets")).not_contains("● ")
	var route: Array = desk.client.result("connection.state").get("route", [])
	for l: Dictionary in desk.client.result("remote.logs").get("logs", []):
		if route.has(str(l.get("from_ip", ""))):
			assert_str(str(l.get("text", ""))).contains("Deleted")
	for t: Dictionary in desk.client.result("tools.list")["tasks"]:
		if str(t["name"]) == "Log_Deleter":
			desk.client.run("tool.close", {"pid": int(t["pid"])})
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


## R24: after File_Deleter removes a file, the selection must not slide onto the next file (a second
## Run would delete an innocent one).
func test_file_deleter_does_not_move_the_selection_to_the_next_file() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.client.run("game.speed", {"speed": 1})
	if desk.client.result("connection.state").get("connected", false):
		desk.client.run("connection.disconnect")
	var owned := false
	for it: Dictionary in _programs():
		owned = owned or str(it["title"]) == "File_Deleter"
	if not owned:
		desk.bot("cheat credits10k")
		assert_bool(desk.client.run("shop.buy", {"title": "File_Deleter"}).get("ok", false)).is_true()
	var ip := ""
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["computer"]).contains("Uplink Test Machine"):
			ip = str(l["ip"])
	assert_bool(desk.client.run("connection.connect", {"ip": ip, "hops": 0}).get("ok", false)).is_true()
	for i in 4:
		if str(desk.client.result("remote.screen").get("kind", "")) in ["userid", "password"]:
			break
		desk.client.run("remote.back")
	var said: String = desk.bot("cheat opencomp")
	var pw := said.substr(said.find("admin password: ") + "admin password: ".length()).strip_edges()
	assert_bool(desk.client.run("remote.login", {"user": "admin", "password": pw}).get("ok", false)).is_true()
	var options: Array = desk.client.result("remote.options").get("options", [])
	for i in options.size():
		if str(options[i].get("caption", "")).to_lower().contains("file"):
			desk.client.run("remote.menu", {"option": int(options[i].get("option", i))})
			break
	assert_str(str(desk.client.result("remote.screen")["kind"])).is_equal("fileserver")
	desk.bot("ui open tools")
	desk.bot("ui app tools refresh")
	var before := int(_state()["targets"])
	assert_int(before).override_failure_message("the test machine needs two files").is_greater(1)
	desk.bot("ui app tools select File_Deleter")
	desk.bot("ui app tools target 0")
	assert_str(desk.bot("ui app tools run")).contains("code=\n")
	var until := Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < until and int(_state()["targets"]) >= before:
		desk.bot("ui app tools refresh")
		await Engine.get_main_loop().process_frame
	assert_int(int(_state()["targets"])).is_less(before)
	assert_str(_state()["target_selected"]).is_equal("-1")
	assert_str(_state()["run_enabled"]).is_equal("0")
	for t: Dictionary in desk.client.result("tools.list")["tasks"]:
		if str(t["name"]) == "File_Deleter":
			desk.client.run("tool.close", {"pid": int(t["pid"])})
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")


## R15/R19: a finished download goes into gateway memory with no Deliver press, and the spent
## File_Copier leaves the Running list.
func test_a_finished_download_lands_in_memory_by_itself() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.client.run("game.speed", {"speed": 1})
	if desk.client.result("connection.state").get("connected", false):
		desk.client.run("connection.disconnect")
	var owned := false
	for it: Dictionary in _programs():
		owned = owned or str(it["title"]) == "File_Copier"
	if not owned:
		desk.bot("cheat credits10k")
		assert_bool(desk.client.run("shop.buy", {"title": "File_Copier"}).get("ok", false)).is_true()
	for t: Dictionary in desk.client.result("tools.list")["tasks"]:
		desk.client.run("tool.close", {"pid": int(t["pid"])})
	var ip := ""
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["computer"]).contains("Uplink Test Machine"):
			ip = str(l["ip"])
	assert_bool(desk.client.run("connection.connect", {"ip": ip, "hops": 0}).get("ok", false)).is_true()
	for i in 4:
		if str(desk.client.result("remote.screen").get("kind", "")) in ["userid", "password"]:
			break
		desk.client.run("remote.back")
	var said: String = desk.bot("cheat opencomp")
	var pw := said.substr(said.find("admin password: ") + "admin password: ".length()).strip_edges()
	assert_bool(desk.client.run("remote.login", {"user": "admin", "password": pw}).get("ok", false)).is_true()
	var options: Array = desk.client.result("remote.options").get("options", [])
	for i in options.size():
		if str(options[i].get("caption", "")).to_lower().contains("file"):
			desk.client.run("remote.menu", {"option": int(options[i].get("option", i))})
			break
	assert_str(str(desk.client.result("remote.screen")["kind"])).is_equal("fileserver")
	# a file on the server that gateway memory does not hold yet
	var mine := JSON.stringify(desk.client.result("software.list"))
	var pick := ""
	for row: Dictionary in desk.client.result("remote.files").get("rows", []):
		if row.has("title") and not mine.contains("\"%s\"" % str(row["title"])):
			pick = str(row["title"])
	assert_str(pick).override_failure_message("no file to copy").is_not_empty()
	desk.bot("ui open tools")
	desk.bot("ui app tools auto 1")
	desk.bot("ui app tools refresh")
	var before := int(_state()["delivered"])
	desk.bot("ui app tools select File_Copier")
	var n := -1
	var lines: PackedStringArray = desk.bot("ui app tools targets").split("\n", false)
	for i in lines.size():
		if lines[i].begins_with(pick + "   "):
			n = i
	assert_int(n).is_greater_equal(0)
	desk.bot("ui app tools target %d" % n)
	assert_str(desk.bot("ui app tools run")).contains("code=\n")
	var until := Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < until and int(_state()["delivered"]) == before:
		await Engine.get_main_loop().process_frame
	assert_int(int(_state()["delivered"])).is_equal(before + 1)
	# what gateway memory records, and the copier is gone
	assert_str(JSON.stringify(desk.client.result("software.list"))).contains("\"%s\"" % pick)
	assert_str(JSON.stringify(desk.client.result("tools.list"))).not_contains("File_Copier")
	# R40: a program aimed at the copy in gateway memory (In memory: Run on it)
	desk.client.run("connection.disconnect")
	owned = false
	for it: Dictionary in _programs():
		owned = owned or str(it["title"]) == "File_Deleter"
	if not owned:
		desk.bot("cheat credits10k")
		assert_bool(desk.client.run("shop.buy", {"title": "File_Deleter"}).get("ok", false)).is_true()
	desk.bot("ui app tools refresh")
	desk.bot("ui app tools select File_Deleter")
	assert_str(desk.bot("ui app tools memrun " + pick)).contains("status=Started File_Deleter on %s" % pick)
	until = Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < until and JSON.stringify(desk.client.result("software.list")).contains("\"%s\"" % pick):
		await Engine.get_main_loop().process_frame
	assert_str(JSON.stringify(desk.client.result("software.list"))).not_contains("\"%s\"" % pick)
	for t: Dictionary in desk.client.result("tools.list")["tasks"]:
		desk.client.run("tool.close", {"pid": int(t["pid"])})
	OS.set_environment("RI_CHEATS", "0")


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
	app.auto_deliver = false                    # these pids are made up: don't hand them to the core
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
	app.auto_deliver = true
	app._read_tasks(true)                       # back to what the core runs


## Decrypter and Log_UnDeleter work on a file or log the player clicks; started without one
## they sit idle, so Run waits for a target like the other file and log tools.
func test_decrypter_and_log_undeleter_need_a_target() -> void:
	desk.bot("ui open tools")
	var app: Control = desk._app("tools")
	assert_str(app._needs("Decrypter")).is_equal("file")
	assert_str(app._needs("Log_UnDeleter")).is_equal("log")
	# Not bought and run here: every suite shares one game and its credits, and the Browser
	# suite still has to buy Password_Breaker.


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


## Upload: Copy from memory runs File_Copier on a gateway memory file, then Upload puts the copy on a
## free row of the file server shown (what the server's own data bank then holds).
func test_upload_a_gateway_file_to_the_file_server() -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.client.run("game.speed", {"speed": 1})
	if desk.client.result("connection.state").get("connected", false):
		desk.client.run("connection.disconnect")
	var owned := false
	for it: Dictionary in _programs():
		owned = owned or str(it["title"]) == "File_Copier"
	if not owned:
		desk.bot("cheat credits10k")
		assert_bool(desk.client.run("shop.buy", {"title": "File_Copier"}).get("ok", false)).is_true()
	var ip := ""
	for l: Dictionary in desk.client.result("links.list").get("links", []):
		if str(l["computer"]).contains("Uplink Test Machine"):
			ip = str(l["ip"])
	assert_str(ip).is_not_empty()
	assert_bool(desk.client.run("connection.connect", {"ip": ip, "hops": 0}).get("ok", false)).is_true()
	desk.bot("cheat opencomp")                  # no trace, no firewall while we upload
	desk.bot("ui open browser")
	for i in 10:
		desk.bot("ui app browser refresh")
		var kind := str(desk.client.result("remote.screen").get("kind", ""))
		if kind == "userid" or kind == "password":
			break
		desk.bot("ui app browser continue")                 # past the welcome message
		await Engine.get_main_loop().process_frame
	var said: String = desk.bot("cheat opencomp")
	var pw := said.substr(said.find("admin password: ") + "admin password: ".length()).strip_edges()
	var li: Dictionary = desk.client.run("remote.login", {"user": "admin", "password": pw})
	assert_bool(li.get("ok", false)).override_failure_message(JSON.stringify(li) + JSON.stringify(desk.client.result("remote.screen")) + said).is_true()
	var options: Array = desk.client.result("remote.options").get("options", [])
	var fs := -1
	for i in options.size():
		if str(options[i].get("caption", "")).to_lower().contains("file"):
			fs = i
	assert_int(fs).override_failure_message(str(options)).is_greater_equal(0)
	desk.client.run("remote.menu", {"option": fs})
	assert_str(str(desk.client.result("remote.screen")["kind"])).is_equal("fileserver")
	# a small gateway file the server does not hold yet
	var files_there := JSON.stringify(desk.client.result("remote.files"))
	var pick := ""
	for it: Dictionary in desk.client.result("software.list").get("items", []):
		if it.has("slot") and not files_there.contains("\"%s\"" % str(it["title"])) and (pick == "" or int(it["size"]) < 3):
			pick = str(it["title"])
	assert_str(pick).is_not_empty()
	desk.bot("ui open tools")
	desk.bot("ui app tools refresh")
	var st := _state()
	assert_str(st["target_kind"]).is_equal("file")
	assert_int(int(st["free_rows"])).is_greater(0)
	assert_str(desk.bot("ui app tools upload No_Such_File")).starts_with("error:")
	desk.bot("ui app tools auto 0")             # press Upload by hand here (auto: see the download test)
	st = {}
	var up: String = desk.bot("ui app tools upload " + pick)
	assert_str(up).contains("status=Copying %s" % pick)
	var until := Time.get_ticks_msec() + 20000
	while Time.get_ticks_msec() < until and not desk.bot("ui app tools state").contains("deliver_enabled=1"):
		await Engine.get_main_loop().process_frame
	st = _state()
	assert_str(st["deliver_text"]).is_equal("Upload")
	assert_str(st["deliver_enabled"]).is_equal("1")
	desk.bot("cheat opencomp")                  # security re-arms on the computer's update
	var done: String = desk.bot("ui app tools deliver")
	assert_str(done).contains("status=Uploaded %s to %s" % [pick, ip])
	assert_str(JSON.stringify(desk.client.result("remote.files"))).contains("\"%s\"" % pick)   # the server's data bank
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.bot("ui app tools auto 1")
	desk.client.run("connection.disconnect")
	OS.set_environment("RI_CHEATS", "0")
