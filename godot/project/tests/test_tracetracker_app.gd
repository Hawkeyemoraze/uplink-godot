# ReImagined (Godot front end): the Trace Tracker app (apps/tracetracker): what it shows grows with
# the Trace_Tracker version owned (v1 status, v2 progress, v3 time left, v4 route, v5 pursuit),
# it opens by itself when a trace starts or Trace_Tracker runs, and the menu-bar pill raises it.
extends GdUnitTestSuite

const TrackerScene := preload("res://apps/tracetracker/tracetracker.tscn")
const Tokens := preload("res://shell/theme/tokens.gd")
const ShellTheme := preload("res://shell/theme/shell_theme.gd")

var desk: Node


func before() -> void:
	desk = load("res://main.tscn").instantiate()
	Engine.get_main_loop().root.add_child(desk)
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.frame_tex != null:
			break
	if not desk.client.result("game.state").get("running", false):
		desk.bot("newagent gdtracker")
		for i in 600:
			await Engine.get_main_loop().process_frame
			if desk.client.result("game.state").get("running", false):
				break
	for i in 5:
		await Engine.get_main_loop().process_frame


func after() -> void:
	if is_instance_valid(desk):
		desk.bot("trace end")
		desk.client.run("connection.disconnect")
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _kv(text: String) -> Dictionary:
	var out := {}
	for line in text.split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame


## A trace.state as the core gives it: 4 hops (gateway, two bounces, target), the trace one hop in.
func _trace(progress: int, left: int) -> Dictionary:
	var route := []
	for i in 4:
		route.append({"ip": "10.0.0.%d" % (i + 1), "compromised": i == 1, "traced": i >= 4 - progress})
	return {"connected": true, "active": true, "hops": 4, "progress": progress, "remaining_seconds": left,
		"response": "", "route": route}


func test_detail_grows_with_the_version() -> void:
	var app: Control = auto_free(TrackerScene.instantiate())
	add_child(app)
	# none owned: where to buy it
	app.show_info(0, _trace(1, 20), "InterNIC")
	var st := _kv(app.bot("state"))
	assert_str(st["status"]).is_equal("Trace_Tracker not installed")
	assert_str(st["buy_shown"]).is_equal("1")
	assert_str(st["hint"]).contains("Uplink services")
	assert_str(st["progress_shown"]).is_equal("0")
	# v1: only whether a trace runs
	app.show_info(1, _trace(1, 20), "InterNIC")
	st = _kv(app.bot("state"))
	assert_str(st["status"]).is_equal("Trace in progress")
	assert_str(st["active"]).is_equal("1")
	assert_str(st["buy_shown"]).is_equal("0")
	assert_str(st["progress_shown"]).is_equal("0")
	assert_str(st["percent"]).is_equal("-1")
	assert_str(st["time_shown"]).is_equal("0")
	assert_str(st["route_shown"]).is_equal("0")
	assert_str(st["hint"]).contains("v2")
	app.show_info(1, _trace(2, 10), "InterNIC")
	assert_str(_kv(app.bot("state"))["status"]).is_equal("Trace imminent")
	# v2: + percent
	app.show_info(2, _trace(1, 20), "InterNIC")
	st = _kv(app.bot("state"))
	assert_str(st["progress_shown"]).is_equal("1")
	assert_str(st["percent"]).is_equal("33")
	assert_str(st["time_shown"]).is_equal("0")
	assert_str(st["seconds"]).is_equal("-1")
	# v3: + seconds left
	app.show_info(3, _trace(1, 20), "InterNIC")
	st = _kv(app.bot("state"))
	assert_str(st["time_shown"]).is_equal("1")
	assert_str(st["seconds"]).is_equal("20")
	assert_str(st["route_shown"]).is_equal("0")
	# v4: + the route, hop by hop, with the traced hops
	app.show_info(4, _trace(1, 20), "InterNIC")
	st = _kv(app.bot("state"))
	assert_str(st["route_shown"]).is_equal("1")
	assert_str(st["hops"]).is_equal("4")
	assert_str(st["pursuit_shown"]).is_equal("0")
	var rows: PackedStringArray = app.bot("route").split("\n", false)
	assert_int(rows.size()).is_equal(4)
	assert_str(rows[0]).is_equal("10.0.0.1  (you)|")
	assert_str(rows[3]).is_equal("10.0.0.4  (target)|traced")
	assert_str(rows[1]).is_equal("10.0.0.2|")             # compromised is a v5 detail
	# v5: + compromised hops and the target's response
	app.show_info(5, _trace(1, 20), "InterNIC")
	st = _kv(app.bot("state"))
	assert_str(st["pursuit_shown"]).is_equal("1")
	assert_str(app.bot("route").split("\n", false)[1]).is_equal("10.0.0.2|compromised")
	assert_str(st["hint"]).is_equal("")
	# no trace
	app.show_info(5, {"connected": true, "active": false, "hops": 4, "progress": 0, "route": []}, "InterNIC")
	st = _kv(app.bot("state"))
	assert_str(st["status"]).is_equal("No trace")
	assert_str(st["active"]).is_equal("0")
	assert_str(st["percent"]).is_equal("-1")
	assert_array(Array(ShellTheme.violations(app))).is_empty()


func test_alarm_past_75_percent() -> void:
	var app: Control = auto_free(TrackerScene.instantiate())
	add_child(app)
	app.show_info(2, _trace(1, 30))
	assert_str(_kv(app.bot("state"))["urgent"]).is_equal("0")
	app.show_info(2, _trace(3, 30))       # 100%
	var st := _kv(app.bot("state"))
	assert_str(st["urgent"]).is_equal("1")
	assert_str(st["pulsing"]).is_equal("0" if Tokens.reduce_motion else "1")
	app.show_info(3, _trace(1, 5))        # 8 s or less left
	assert_str(_kv(app.bot("state"))["urgent"]).is_equal("1")
	app.show_info(3, {"active": false})
	st = _kv(app.bot("state"))
	assert_str(st["urgent"]).is_equal("0")
	assert_str(st["pulsing"]).is_equal("0")


## Buys a Trace_Tracker version from the Uplink shop (credits from the cheat menu).
func _buy(version: float) -> void:
	OS.set_environment("RI_CHEATS", "1")
	desk.bot("cheat credits100k")
	OS.set_environment("RI_CHEATS", "0")
	desk.client.run("shop.buy", {"title": "Trace_Tracker", "version": version})


func _shop_versions() -> Array:
	for it: Dictionary in desk.client.result("shop.list").get("items", []):
		if str(it.get("title", "")) == "Trace_Tracker":
			return it.get("versions", [])
	return []


## Connects through one bounce to InterNIC (or the first link that takes us).
func _connect() -> String:
	desk.client.run("connection.disconnect")
	var gw := str(desk.client.result("connection.state")["gateway"])
	var links: Array = desk.client.result("links.list").get("links", [])
	links.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return str(a["computer"]).contains("InterNIC") and not str(b["computer"]).contains("InterNIC"))
	for l: Dictionary in links:
		if str(l["ip"]) != gw and desk.client.run("connection.connect", {"ip": l["ip"], "hops": 1}).get("ok", false):
			await _frames(3)
			return str(l["ip"])
	return ""


func test_real_trace_opens_the_tracker_and_shows_the_owned_version() -> void:
	var versions := _shop_versions()
	assert_array(versions).is_not_empty()
	var gb: Node = desk.game_bar
	if gb.tracker_version() == 0:
		_buy(float(versions[0]["version"]))
	var owned: int = gb.tracker_version()
	assert_int(owned).is_greater(0)
	desk.desktop.wm.close("tracetracker")
	desk.desktop.open_app("mail")
	assert_str(await _connect()).is_not_empty()
	assert_str(desk.bot("trace begin")).starts_with("ok")
	await _frames(5)
	# the trace opened the tracker without taking the keyboard from the focused window
	assert_object(desk.desktop.wm.window("tracetracker")).is_not_null()
	assert_bool(desk.desktop.wm.is_floating("tracetracker")).is_true()
	assert_str(desk.desktop.wm.focused()).is_equal("mail")
	var st := _kv(desk.bot("ui app tracetracker state"))
	assert_str(st["version"]).is_equal(str(owned))
	assert_str(st["active"]).is_equal("1")
	assert_str(st["status"]).starts_with("Trace")
	# floating: raising another window keeps the tracker above it
	desk.desktop.wm.focus("mail")
	# the topmost window (an effect node of an animation still running may sit above the windows)
	var top_name := ""
	for i in range(desk.desktop.wm.get_child_count() - 1, -1, -1):
		var n := String(desk.desktop.wm.get_child(i).name)
		if n.begins_with("win_"):
			top_name = n
			break
	assert_str(top_name).is_equal("win_tracetracker")
	# the menu-bar pill raises it
	assert_str(desk.bot("ui trace click")).contains("focused=tracetracker")
	# the best version shows the route, hop by hop
	var best := float(versions[versions.size() - 1]["version"])
	if owned < int(best):
		_buy(best)
	desk.bot("ui app tracetracker refresh")
	st = _kv(desk.bot("ui app tracetracker state"))
	assert_str(st["version"]).is_equal(str(int(best)))
	assert_str(st["progress_shown"]).is_equal("1")
	assert_str(st["time_shown"]).is_equal("1")
	assert_str(st["route_shown"]).is_equal("1")
	assert_int(int(st["hops"])).is_equal(int(desk.client.result("trace.state")["route"].size()))
	assert_int(int(st["hops"])).is_greater_equal(2)
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.bot("trace end")
	await _frames(5)
	assert_str(_kv(desk.bot("ui app tracetracker state"))["status"]).is_equal("No trace")
	desk.client.run("connection.disconnect")


func test_running_trace_tracker_opens_the_window() -> void:
	var gb: Node = desk.game_bar
	if gb.tracker_version() == 0:
		_buy(1.0)
	desk.desktop.wm.close("tracetracker")
	await _frames(2)
	assert_object(desk.desktop.wm.window("tracetracker")).is_null()
	assert_bool(desk.client.run("software.run", {"title": "Trace_Tracker"}).get("ok", false)).is_true()
	await get_tree().create_timer(1.6).timeout
	assert_object(desk.desktop.wm.window("tracetracker")).is_not_null()
	assert_str(desk.desktop.wm.focused()).is_equal("tracetracker")
	# Window > Trace Tracker opens it at any time
	desk.desktop.wm.close("tracetracker")
	assert_str(desk.bot("ui menu choose window Trace Tracker")).not_contains("error")
	assert_object(desk.desktop.wm.window("tracetracker")).is_not_null()
