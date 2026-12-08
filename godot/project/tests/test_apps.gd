# ReImagined (Godot front end): the native Mail and Missions apps (scripts/apps/) as shell apps
# (docs/reimagined/GODOT_SHELL.md, "Adding an app"), built only on CoreClient (COMMANDS.md).
# Runs without the game core: the scenes are instanced alone or in a bare shell desktop with a
# stand-in client that answers messages.list, message.read and missions.list and emits events.
# The same apps against the real core: test_apps_core.gd.
extends GdUnitTestSuite

const Desktop := preload("res://shell/desktop.gd")
const ShellTheme := preload("res://shell/theme/shell_theme.gd")
const MAIL_SCENE := "res://scripts/apps/mail_app.tscn"
const MISSIONS_SCENE := "res://scripts/apps/missions_app.tscn"

## A CoreClient stand-in: same signals and result() as scripts/core_client.gd.
const FAKE_SRC := """extends Node
signal event(ev: Dictionary)
signal resync(dropped: int)
var mails: Array = []
var missions: Array = []
var files: Array = []
var calls: Array = []
var runs: Array = []
func result(cmd_name: String, args: Dictionary = {}) -> Dictionary:
	calls.append(cmd_name)
	match cmd_name:
		"messages.list":
			var items := []
			for m in mails:
				items.append({"index": m["index"], "from": m["from"], "subject": m["subject"], "date": m["date"]})
			return {"items": items}
		"message.read":
			for m in mails:
				if int(m["index"]) == int(args.get("index", -1)):
					return m
			return {}
		"missions.list":
			return {"items": missions}
		"software.list":
			return {"items": files}
	return {}
func run(cmd_name: String, args: Dictionary = {}) -> Dictionary:
	runs.append([cmd_name, args])
	if cmd_name == "mission.complete":
		return {"ok": false, "error": {"code": "not_accepted", "message": "no"}}
	return {"ok": true, "result": result(cmd_name, args)}
"""

var fake: Node


func before_test() -> void:
	var s := GDScript.new()
	s.source_code = FAKE_SRC
	s.reload()
	fake = Node.new()
	fake.set_script(s)
	add_child(fake)
	fake.mails = [
		{"index": 0, "from": "internal@Uplink.net", "to": "agent", "subject": "Welcome", "date": "24 Mar 2010", "body": "Welcome, agent."},
		{"index": 1, "from": "boss@corp.net", "to": "agent", "subject": "Job", "date": "25 Mar 2010", "body": "Delete the file.", "attachment": "plan.dat"},
	]
	fake.missions = [
		{"index": 0, "employer": "Corp A", "contact": "a@corp.net", "pay": 1200, "description": "Steal a file",
			"details": "Get research.dat", "full_details": "From the main server", "due": "1 Apr 2010"},
	]


func after_test() -> void:
	if is_instance_valid(fake):
		fake.free()


func _scene(path: String) -> Control:
	var c: Control = (load(path) as PackedScene).instantiate()
	add_child(c)
	auto_free(c)
	return c


func test_scenes_are_full_rect_controls() -> void:
	for path in [MAIL_SCENE, MISSIONS_SCENE]:
		var c := _scene(path)
		assert_float(c.anchor_right).is_equal(1.0)
		assert_float(c.anchor_bottom).is_equal(1.0)
		assert_int(c.size_flags_vertical & Control.SIZE_EXPAND).is_equal(Control.SIZE_EXPAND)
		assert_bool(c.has_method("shell_ready")).is_true()
		assert_bool(c.has_method("bot")).is_true()


func test_apps_json_points_at_the_scenes() -> void:
	var d: Control = auto_free(Desktop.new())
	assert_str(str(d.apps.get_app("mail")["scene"])).is_equal(MAIL_SCENE)
	assert_str(str(d.apps.get_app("missions")["scene"])).is_equal(MISSIONS_SCENE)
	assert_str(d.assets.resolve("scenes", "mail")).is_equal(MAIL_SCENE)
	assert_str(d.assets.resolve("scenes", "missions")).is_equal(MISSIONS_SCENE)


func test_mail_lists_and_opens() -> void:
	var m := _scene(MAIL_SCENE)
	m.setup(fake)
	assert_int(m.rows.size()).is_equal(2)
	# newest first (R21): row 0 is the last messages.list item; rows print its index
	assert_str(m.tree.get_root().get_child(0).get_text(1)).is_equal("Job")
	assert_str(m.header.text).is_equal("No mail selected")
	assert_str(m.open(0)).is_equal("Delete the file.")
	assert_str(m.header.text).contains("Attachment: plan.dat")
	assert_str(m.bot("")).starts_with("rows=2 selected=0\n")
	assert_str(m.bot("rows")).contains("0|1|boss@corp.net|Job|25 Mar 2010\n")
	assert_str(m.bot("rows")).contains("1|0|internal@Uplink.net|Welcome|24 Mar 2010\n")
	assert_str(m.bot("open 1")).contains("Welcome, agent.")
	assert_str(m.bot("open 9")).starts_with("error")
	assert_str(m.bot("open x")).starts_with("error")
	assert_str(m.bot("frob")).starts_with("error")


func test_mail_follows_events_not_frames() -> void:
	var m := _scene(MAIL_SCENE)
	m.setup(fake)
	var n: int = m.refreshes
	await get_tree().process_frame
	await get_tree().process_frame
	assert_int(m.refreshes).is_equal(n)
	fake.event.emit({"type": "mission.added", "data": {}})     # not mail: ignored
	assert_int(m.refreshes).is_equal(n)
	fake.mails.append({"index": 2, "from": "x@y.net", "to": "agent", "subject": "New", "date": "26 Mar 2010", "body": "Hi"})
	fake.event.emit({"type": "message.received", "data": {"index": 2}})
	assert_int(m.rows.size()).is_equal(3)
	assert_str(str(m.rows[0]["subject"])).is_equal("New")
	m.open(1)                                   # "Job"
	# another mail arrives: the rows move down, the open mail stays open (followed, not its row number)
	fake.mails.append({"index": 3, "from": "z@y.net", "to": "agent", "subject": "Newer", "date": "27 Mar 2010", "body": "Yo"})
	fake.event.emit({"type": "message.received", "data": {"index": 3}})
	assert_int(m.selected).is_equal(2)
	assert_str(m.body_text).is_equal("Delete the file.")
	assert_object(m.tree.get_selected()).is_equal(m.tree.get_root().get_child(2))
	fake.mails.clear()
	fake.event.emit({"type": "message.removed", "data": {"count": 3}})
	assert_int(m.rows.size()).is_equal(0)
	assert_int(m.selected).is_equal(-1)
	assert_str(m.header.text).is_equal("No mail")
	fake.resync.emit(5)
	assert_int(m.refreshes).is_equal(n + 4)


func test_missions_lists_and_opens() -> void:
	var k := _scene(MISSIONS_SCENE)
	k.setup(fake)
	assert_int(k.rows.size()).is_equal(1)
	assert_str(k.tree.get_root().get_child(0).get_text(1)).is_equal("1200 c")
	var t: String = k.open(0)
	for want in ["Steal a file", "Employer: Corp A", "Contact: a@corp.net", "Due: 1 Apr 2010", "Get research.dat", "From the main server"]:
		assert_str(t).contains(want)
	assert_str(k.bot("")).contains("0|0|Corp A|1200|Steal a file\n")
	assert_str(k.bot("open 0")).contains("Corp A")
	assert_str(k.bot("open 1")).starts_with("error")
	fake.missions = []
	fake.event.emit({"type": "mission.removed", "data": {}})
	assert_str(k.bot("")).starts_with("rows=0 selected=-1")
	assert_str(k.details.text).is_equal("No missions")


func test_freed_app_leaves_the_client() -> void:
	var m: Control = (load(MAIL_SCENE) as PackedScene).instantiate()
	add_child(m)
	m.setup(fake)
	assert_int(fake.event.get_connections().size()).is_equal(1)
	m.free()
	assert_int(fake.event.get_connections().size()).is_equal(0)
	assert_int(fake.resync.get_connections().size()).is_equal(0)
	fake.event.emit({"type": "message.received", "data": {}})   # no error from a dead app


func _desktop_in_viewport() -> Array:
	# A SubViewport of its own: the headless root window has no real size (see test_shell_dock.gd).
	var vp := SubViewport.new()
	vp.size = Vector2i(1440, 900)
	vp.handle_input_locally = true
	add_child(vp)
	auto_free(vp)
	var d: Control = Desktop.new()
	d.client = fake
	vp.add_child(d)
	return [vp, d]


func test_dock_click_opens_mail_in_a_shell_window() -> void:
	var pair := _desktop_in_viewport()
	var vp: SubViewport = pair[0]
	var d: Control = pair[1]
	await get_tree().process_frame
	await get_tree().process_frame
	var pos: Vector2 = d.dock.get_button("mail").get_global_rect().get_center()
	for is_down: bool in [true, false]:
		var ev := InputEventMouseButton.new()
		ev.button_index = MOUSE_BUTTON_LEFT
		ev.pressed = is_down
		ev.button_mask = MOUSE_BUTTON_MASK_LEFT if is_down else 0
		ev.position = pos
		ev.global_position = pos
		vp.push_input(ev, true)
		await get_tree().process_frame
	var win: Control = d.wm.window("mail")
	assert_object(win).is_not_null()
	assert_str(String(win.name)).is_equal("win_mail")
	var app: Node = win.content().get_child(0)
	assert_str(String(app.name)).is_equal("mail_app")
	assert_object(app.get("client")).is_same(fake)          # shell_ready handed over desktop.client
	assert_int(app.get("rows").size()).is_equal(2)
	assert_str(d.bot("app", "mail open 0")).contains("Delete the file.")
	assert_bool(d.dock.is_running("mail")).is_true()
	# the dock badge and toasts are main.gd's; the apps only need the shell API to exist
	d.dock.set_badge("mail", 2)
	assert_int(d.dock.badge("mail")).is_equal(2)


func test_open_apps_pass_the_theme_check() -> void:
	var pair := _desktop_in_viewport()
	var d: Control = pair[1]
	d.open_app("mail")
	d.open_app("missions")
	d.wm.window("mail").content().get_child(0).open(1)
	d.wm.window("missions").content().get_child(0).open(0)
	assert_str(d.bot("theme", "check")).contains("violations=0")
	assert_array(ShellTheme.violations(d)).is_empty()
	d.wm.close("mail")
	assert_object(d.wm.window("mail")).is_null()
	assert_str(d.bot("app", "mail rows")).contains("not open")


# Playtest s3 F22 / F28: Complete stayed disabled after reopening and selecting a mission; a
# file copied a moment ago was missing from Attach; Attach kept an unrelated earlier file;
# programs showed without versions; the last mission's "Completed for ..." line stayed.
func test_missions_select_enables_complete_and_attach_follows_memory() -> void:
	fake.missions.append({"index": 1, "employer": "Corp B", "contact": "b@corp.net", "pay": 900,
			"description": "Delete some files", "details": "Wipe their logs"})
	fake.files = [{"title": "Trace_Tracker", "type": "program", "version": 1.0},
			{"title": "Trace_Tracker", "type": "program", "version": 2.0}]
	var k := _scene(MISSIONS_SCENE)
	k.setup(fake)
	assert_bool(k.complete_button.disabled).is_true()
	# a click on a row (the tree's own signal, as a mouse click sends it)
	k.tree.set_selected(k.tree.get_root().get_child(0), 0)
	assert_int(k.selected).is_equal(0)
	assert_bool(k.complete_button.disabled).is_false()
	assert_str(k.attach.get_item_text(1)).is_equal("Trace_Tracker v1.0")
	assert_str(k.attach.get_item_text(2)).is_equal("Trace_Tracker v2.0")
	# a file arrives with no event: opening the Attach list re-reads memory and offers it
	fake.files.append({"title": "research.dat", "type": "data"})
	k.attach.button_down.emit()
	assert_str(k.attach.get_item_text(1)).is_equal("research.dat")
	# selecting the mission again suggests the file its details name
	k.tree.set_selected(k.tree.get_root().get_child(1), 0)
	k.tree.set_selected(k.tree.get_root().get_child(0), 0)
	assert_str(k.attach_title()).is_equal("research.dat")
	# another mission does not inherit that choice, nor an old result line
	k.status.text = "Completed for Corp Z. Paid 5 c."
	k.tree.set_selected(k.tree.get_root().get_child(1), 0)
	assert_str(k.attach_title()).is_equal("")
	assert_str(k.status.text).is_equal("")
	assert_bool(k.complete_button.disabled).is_false()
	assert_str(k.bot("state")).contains("complete_enabled=1\n")


# Playtests s2 #9, s3 F23, s4 #12: the header and "No mail selected" were drawn in the red mail
# accent (read as an error) and new mail sat off the bottom of the list.
func test_mail_header_is_plain_text_and_newest_mail_is_in_view() -> void:
	for i in range(2, 30):
		fake.mails.append({"index": i, "from": "x%d@y.net" % i, "to": "agent", "subject": "Filler %d" % i, "date": "26 Mar 2010", "body": "Hi"})
	var m := _scene(MAIL_SCENE)
	m.size = Vector2(600, 400)
	m.setup(fake)
	assert_str(m.header.text).is_equal("No mail selected")
	assert_str(String(m.header.theme_type_variation)).is_equal("DimLabel")
	assert_bool(m.header.has_theme_color_override("font_color")).is_false()
	m.open(1)
	assert_str(String(m.header.theme_type_variation)).is_equal("")
	assert_bool(m.header.has_theme_color_override("font_color")).is_false()
	await get_tree().process_frame
	await get_tree().process_frame
	# newest first (R21): the newest mail is row 0, at the top, in view without scrolling
	assert_str(str(m.rows[0]["subject"])).is_equal("Filler 29")
	assert_float(m.tree.get_scroll().y).is_equal(0.0)
	var first_rect: Rect2 = m.tree.get_item_area_rect(m.tree.get_root().get_child(0))
	assert_bool(first_rect.position.y >= 0.0 and first_rect.end.y <= m.tree.size.y).is_true()
	# the column titles are opaque, so a scrolled row never shows through them (R21)
	for st in ["title_button_normal", "title_button_hover", "title_button_pressed"]:
		assert_float((ShellTheme.build().get_stylebox(st, "Tree") as StyleBoxFlat).bg_color.a).is_equal(1.0)


# Playtest R41: an encrypted and a decrypted copy of a file showed as two identical Attach entries, and
# Complete handed in the first (encrypted) one. R43: "Not accepted: ..." stayed under the next mission
# when the list moved.
func test_missions_attach_names_encrypted_copies_and_sends_the_chosen_one() -> void:
	fake.files = [{"index": 3, "title": "research.dat", "type": "data", "encrypted": 2, "compressed": 0},
			{"index": 5, "title": "research.dat", "type": "data", "encrypted": 0, "compressed": 0}]
	var k := _scene(MISSIONS_SCENE)
	k.setup(fake)
	k.open(0)
	# the decrypted copy first and suggested; the encrypted one says so
	assert_str(k.attach.get_item_text(1)).is_equal("research.dat")
	assert_str(k.attach.get_item_text(2)).is_equal("research.dat (encrypted)")
	assert_int(k.attach_index()).is_equal(5)
	k.complete()
	var args: Dictionary = _last_run("mission.complete")
	assert_str(str(args["attach"])).is_equal("research.dat")
	assert_int(int(args["file"])).is_equal(5)
	# picking the encrypted copy by its label sends that copy
	var st: String = k.bot("complete research.dat (encrypted)")
	assert_str(st).contains("attach_file=3\n")
	assert_int(int(_last_run("mission.complete")["file"])).is_equal(3)
	assert_str(str(k.status.get_meta("code"))).is_equal("not_accepted")
	# another mission leaves the list above it: the rows move, the result line stays with its mission
	fake.missions.insert(0, {"index": 0, "employer": "Corp Z", "contact": "z@corp.net", "pay": 10, "description": "Other job"})
	fake.missions[1]["index"] = 1
	fake.event.emit({"type": "mission.added", "data": {}})
	assert_int(k.selected).is_equal(1)
	assert_str(str(k.status.get_meta("code"))).is_equal("not_accepted")
	assert_object(k.tree.get_selected()).is_equal(k.tree.get_root().get_child(1))
	# ... and when its mission is gone, the line goes with it instead of sitting under another one
	fake.missions.remove_at(1)
	fake.event.emit({"type": "mission.removed", "data": {}})
	assert_int(k.selected).is_equal(-1)
	assert_str(k.status.text).is_equal("")


func _last_run(cmd_name: String) -> Dictionary:
	for k in range(fake.runs.size() - 1, -1, -1):
		if str(fake.runs[k][0]) == cmd_name:
			return fake.runs[k][1]
	return {}
