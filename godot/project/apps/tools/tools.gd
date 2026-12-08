extends VBoxContainer
## ReImagined (Godot front end): the Tools app (apps.json id "tools"), the task manager.
## Lists the programs in gateway memory (software.list). File_Copier, File_Deleter and Decrypter
## aim at a row of the remote file server screen, Log_Deleter and Log_UnDeleter at an access log
## (remote.files / remote.logs, which the Browser app opens); they start with tool.run. Other programs start with software.run.
## Running tasks show their state and progress (tools.list); a finished download goes into memory
## with Deliver (tool.deliver) and any task can be closed (tool.close). Talks to the game only
## through the CoreClient (docs/reimagined/COMMANDS.md). Bot: "ui app tools <args>", see bot().
## Upload: pick a file in gateway memory and press Copy from memory (File_Copier aimed at that memory
## slot, tool.run {memory}); once copied, Deliver puts it on a free row of the file server the Browser
## shows (tool.deliver {file}).

const CRACKERS := ["Password_Breaker", "Dictionary_Hacker"]           # aimed at the login screen shown
const GO_TOOLS := ["Proxy_Disable", "Firewall_Disable", "Defrag"]   # tools whose window has only a Go button
const Tokens := preload("res://shell/theme/tokens.gd")

const AIMED := ["File_Deleter", "Log_Deleter", "Log_UnDeleter", "Decrypter"]   # idle again once they are done
const FILE_TOOLS := ["File_Copier", "File_Deleter", "Decrypter"]
const LOG_TOOLS := ["Log_Deleter", "Log_UnDeleter"]

var client: Node = null
var desktop: Control = null

var programs_list: ItemList
var targets_label: Label
var targets_list: ItemList
var run_button: Button
var tasks_list: ItemList
var deliver_button: Button
var close_button: Button
var status: Label
var upload_pick: OptionButton    # files in gateway memory (software.list, with their slot)
var upload_button: Button
var memory_files: Array = []     # software.list items in upload_pick order
var free_rows: Array = []        # remote.files rows of free space on the file server shown
var upload_pids := {}            # File_Copier tasks copying from gateway memory: Deliver uploads them

var programs: Array = []    # software.list items of type program
var targets: Array = []     # remote.files rows with a file, or remote.logs entries
var target_kind := ""       # "file", "log" or ""
var tasks: Array = []       # tools.list "tasks"
var _aimed_busy := {}         # pid -> true while a deleter works on its target
var _aimed_done := {}         # pid -> true once it has finished one
var refreshes := 0
var _tasks_key := ""


func _init() -> void:
	name = "ToolsApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var cols := HBoxContainer.new()
	cols.add_theme_constant_override("separation", Tokens.SPACE_M)
	cols.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(cols)
	var left := VBoxContainer.new()
	left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	cols.add_child(left)
	left.add_child(_caption("Programs"))
	programs_list = ItemList.new()
	programs_list.name = "Programs"
	programs_list.tooltip_text = "Programs in your gateway's memory"
	programs_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	programs_list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	left.add_child(programs_list)
	var right := VBoxContainer.new()
	right.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	cols.add_child(right)
	targets_label = _caption("Target")
	right.add_child(targets_label)
	targets_list = ItemList.new()
	targets_list.name = "Targets"
	targets_list.tooltip_text = "Files or logs on the screen the Browser shows"
	targets_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	targets_list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	right.add_child(targets_list)

	run_button = _button("Run", "Start the selected program (on the selected target if it needs one)", run_selected)
	add_child(run_button)

	var up := HBoxContainer.new()
	up.add_theme_constant_override("separation", Tokens.SPACE_S)
	up.add_child(_caption("Upload"))
	upload_pick = OptionButton.new()
	upload_pick.name = "UploadFile"
	upload_pick.tooltip_text = "A file in your gateway memory to put on the file server the Browser shows"
	upload_pick.clip_text = true
	upload_pick.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	upload_pick.item_selected.connect(func(_i: int) -> void: _update_buttons())
	up.add_child(upload_pick)
	upload_button = _button("Copy from memory", "File_Copier copies the file out of your memory; then Deliver puts it on the server", upload_selected)
	upload_button.name = "UploadButton"
	up.add_child(upload_button)
	add_child(up)

	add_child(_caption("Running"))
	tasks_list = ItemList.new()
	tasks_list.name = "Tasks"
	tasks_list.tooltip_text = "Programs running now"
	tasks_list.custom_minimum_size = Vector2(0, 90)
	tasks_list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	add_child(tasks_list)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", Tokens.SPACE_S)
	deliver_button = _button("Deliver", "Put the finished download into your memory", deliver_selected)
	row.add_child(deliver_button)
	close_button = _button("Close", "Stop the selected program", close_selected)
	row.add_child(close_button)
	add_child(row)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.clip_text = true
	add_child(status)
	_set_status("", "")


func _caption(text: String) -> Label:
	var l := Label.new()
	l.text = text
	l.theme_type_variation = "DimLabel"
	return l


func _button(text: String, tip: String, fn: Callable) -> Button:
	var b := Button.new()
	b.name = text
	b.text = text
	b.tooltip_text = tip
	b.pressed.connect(fn)
	return b


func shell_ready(desk: Control) -> void:
	desktop = desk
	open(desk.client)


func open(core_client: Node) -> void:
	if client != null and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)
	client = core_client
	if client != null:
		client.event.connect(_on_event)
	refresh()


func _exit_tree() -> void:
	if client != null and is_instance_valid(client) and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)


func _on_event(ev: Dictionary) -> void:
	var t := str(ev.get("type", ""))
	if t.begins_with("tool.") or t.begins_with("software.") or t.begins_with("connection.") or t.begins_with("session.") or t == "shop.bought":
		refresh()


## Progress moves without events: keep the task list current, and the targets when the screen changes.
func _process(_delta: float) -> void:
	if client == null or Engine.get_process_frames() % 20 != 0:
		return
	_read_tasks()
	_read_targets()


func _run(cmd: String, args: Dictionary = {}) -> Dictionary:
	if client == null:
		return {"ok": false, "error": {"code": "no_core", "message": "no core"}}
	return client.run(cmd, args)


func refresh() -> void:
	refreshes += 1
	var keep := _selected_program()
	programs = []
	var r := _run("software.list")
	if r.get("ok", false):
		for it: Dictionary in r["result"].get("items", []):
			if str(it.get("type", "")) == "program":
				programs.append(it)
	var keep_up := upload_pick.get_item_text(upload_pick.selected) if upload_pick.selected >= 0 else ""
	memory_files = r["result"].get("items", []) if r.get("ok", false) else []
	memory_files = memory_files.filter(func(it: Dictionary) -> bool: return it.has("slot"))
	upload_pick.clear()
	for it: Dictionary in memory_files:
		upload_pick.add_item(str(it.get("title", "")))
		if str(it.get("title", "")) == keep_up:
			upload_pick.select(upload_pick.item_count - 1)
	programs_list.clear()
	for it: Dictionary in programs:
		programs_list.add_item("%s   v%s" % [str(it.get("title", "")), _num(it.get("version", 0))])
		var i := programs_list.item_count - 1
		programs_list.set_item_metadata(i, i)
		if _program_key(it) == keep:
			programs_list.select(i)
	_read_targets(true)
	_read_tasks(true)


func _program_key(it: Dictionary) -> String:
	return "%s|%s" % [str(it.get("title", "")), _num(it.get("version", 0))]


func _read_targets(force: bool = false) -> void:
	var s := _run("remote.screen")
	var kind := ""
	if s.get("ok", false) and s["result"].get("connected", false):
		var k := str(s["result"].get("kind", ""))
		kind = "file" if k == "fileserver" else ("log" if k == "log" else "")
	var fresh: Array = []
	free_rows = []
	if kind == "file":
		var f := _run("remote.files")
		if f.get("ok", false):
			for row: Dictionary in f["result"].get("rows", []):
				if row.has("title"):
					fresh.append(row)
				elif row.get("free", false):
					free_rows.append(row)
	elif kind == "log":
		var l := _run("remote.logs")
		if l.get("ok", false):
			fresh = l["result"].get("logs", [])
	if not force and kind == target_kind and fresh.size() == targets.size():
		return
	var keep := targets_list.get_selected_items()
	target_kind = kind
	targets = fresh
	targets_list.clear()
	for t: Dictionary in targets:
		if kind == "file":
			targets_list.add_item("%s   %d Gq" % [str(t.get("title", "")), int(t.get("size", 0))])
		else:
			targets_list.add_item("%s   %s   %s" % [str(t.get("date", "")), str(t.get("from_ip", "")), str(t.get("text", ""))])
	if keep.size() > 0 and keep[0] < targets_list.item_count:
		targets_list.select(keep[0])
	targets_label.text = "Target: files on this server" if kind == "file" else ("Target: access logs" if kind == "log" else "Target: open a file server or log screen in the Browser")
	_update_buttons()


func _read_tasks(force: bool = false) -> void:
	var r := _run("tools.list")
	var fresh: Array = r["result"].get("tasks", []) if r.get("ok", false) else []
	var key := JSON.stringify(fresh)
	if not force and key == _tasks_key:
		return
	_tasks_key = key
	_show_tasks(fresh)


## Lists `fresh` (tools.list tasks), keeping the selection, or moving it to a download that has
## just finished.
func _show_tasks(fresh: Array) -> void:
	var keep := _selected_pid()
	var was_waiting := {}
	for t: Dictionary in tasks:
		if str(t.get("state", "")) == "waiting_for_target":
			was_waiting[int(t.get("pid", 0))] = true
	# a download that has just finished is what the player wants next: select it
	for t: Dictionary in fresh:
		if str(t.get("state", "")) == "waiting_for_target" and not was_waiting.has(int(t.get("pid", 0))):
			keep = int(t.get("pid", 0))
	# a deleter that went back to idle has done its job: the file or log list changed under the Browser
	# (the core reports these as "idle" throughout; needed > 0 while one works on its target)
	var finished := false
	for t: Dictionary in fresh:
		if not AIMED.has(str(t.get("name", ""))):
			continue
		var pid := int(t.get("pid", -1))
		if int(t.get("needed", 0)) > 0:
			_aimed_busy[pid] = true
		elif _aimed_busy.get(pid, false):
			_aimed_busy[pid] = false
			_aimed_done[pid] = true
			finished = true
			_set_status("", "%s finished" % str(t.get("name", "")).replace("_", " "))
	tasks = fresh
	if finished:
		_read_targets(true)
		_refresh_browser()
	tasks_list.clear()
	for t: Dictionary in tasks:
		var line := "%d   %s" % [int(t.get("pid", 0)), str(t.get("name", ""))]
		if t.has("state"):
			if _aimed_done.get(int(t.get("pid", 0)), false) and int(t.get("needed", 0)) == 0:
				line += "   done (Run again for the next target)"
			elif AIMED.has(str(t.get("name", ""))) and int(t.get("needed", 0)) > 0:
				line += "   working %d%%" % int(t.get("percent", 0))
			else:
				line += "   %s %d%%" % [str(t["state"]).replace("_", " "), int(t.get("percent", 0))]
		tasks_list.add_item(line)
		var i := tasks_list.item_count - 1
		tasks_list.set_item_metadata(i, int(t.get("pid", 0)))
		if str(t.get("state", "")) == "waiting_for_target":
			tasks_list.set_item_custom_fg_color(i, Tokens.c("success"))
		if int(t.get("pid", 0)) == keep:
			tasks_list.select(i)
	# nothing chosen: pick the first finished download, so Deliver is one press away
	if tasks_list.get_selected_items().is_empty():
		for i in tasks.size():
			if str(tasks[i].get("state", "")) == "waiting_for_target":
				tasks_list.select(i)
				break
	_update_buttons()


func _selected_program() -> String:
	var sel := programs_list.get_selected_items()
	return _program_key(programs[sel[0]]) if sel.size() > 0 and sel[0] < programs.size() else ""


func _selected_pid() -> int:
	var sel := tasks_list.get_selected_items()
	return int(tasks_list.get_item_metadata(sel[0])) if sel.size() > 0 else -1


func _task(pid: int) -> Dictionary:
	for t: Dictionary in tasks:
		if int(t.get("pid", -1)) == pid:
			return t
	return {}


func _needs(title: String) -> String:
	if FILE_TOOLS.has(title):
		return "file"
	if LOG_TOOLS.has(title):
		return "log"
	return ""


func _update_buttons() -> void:
	var sel := programs_list.get_selected_items()
	if sel.size() == 0 or sel[0] >= programs.size():
		run_button.disabled = true
	else:
		var need := _needs(str(programs[sel[0]].get("title", "")))
		run_button.disabled = need != "" and (need != target_kind or targets_list.get_selected_items().is_empty())
	var pid := _selected_pid()
	close_button.disabled = pid < 0
	deliver_button.disabled = str(_task(pid).get("state", "")) != "waiting_for_target" or (upload_pids.has(pid) and target_kind != "file")
	deliver_button.text = "Upload" if upload_pids.has(pid) else "Deliver"
	deliver_button.tooltip_text = "Put the copied file on a free row of this file server" if upload_pids.has(pid) else "Put the finished download into your memory"
	upload_button.disabled = upload_pick.selected < 0 or _copier() == {}


func run_selected() -> void:
	var sel := programs_list.get_selected_items()
	if sel.size() == 0:
		_set_status("no_selection", "Select a program first")
		return
	var it: Dictionary = programs[sel[0]]
	var title := str(it.get("title", ""))
	var need := _needs(title)
	var r: Dictionary
	if CRACKERS.has(title):
		# a cracker works on the login screen the Browser shows: aim it there (as Crack does), instead of
		# leaving an idle copy that nothing can point at a password box
		r = _run("tool.run", {"title": title, "version": float(it.get("version", 0)), "login": true})
		if not r.get("ok", false) and str(r.get("error", {}).get("code", "")) in ["not_connected", "not_ready", "wrong_screen"]:
			r = {"ok": false, "error": {"code": "no_login", "message": "Open a login screen in the Browser, then run %s" % title}}
	elif GO_TOOLS.has(title):
		# Proxy_Disable / Firewall_Disable / Defrag: start it and press its Go, as the player does in its window
		r = _run("tool.go", {"title": title, "version": float(it.get("version", 0))})
	elif need == "":
		r = _run("software.run", {"title": title, "version": float(it.get("version", 0))})
	else:
		var ts := targets_list.get_selected_items()
		if ts.is_empty():
			_set_status("no_target", "Select a target first")
			return
		var t: Dictionary = targets[ts[0]]
		# a deleter that has finished sits idle until it is closed (as in the classic task manager);
		# close those before starting the next, or they pile up until the task manager refuses more
		for old: Dictionary in tasks:
			if str(old.get("name", "")) == title and int(old.get("needed", 0)) == 0:
				_run("tool.close", {"pid": int(old.get("pid", -1))})
		var args := {"title": title, "version": float(it.get("version", 0))}
		if need == "file":
			args["file"] = int(t.get("row", 0))
		else:
			args["log"] = int(t.get("index", 0))
		r = _run("tool.run", args)
	if r.get("ok", false):
		_set_status("", "Started %s" % title)
	else:
		_fail(r)
	refresh()


## The best File_Copier the agent owns, {} when none.
func _copier() -> Dictionary:
	var best := {}
	for it: Dictionary in programs:
		if str(it.get("title", "")) == "File_Copier" and float(it.get("version", 0)) >= float(best.get("version", -1)):
			best = it
	return best


## Starts File_Copier on the chosen gateway memory file (the first half of an upload).
func upload_selected() -> void:
	if upload_pick.selected < 0 or upload_pick.selected >= memory_files.size():
		_set_status("no_selection", "Pick a file in your memory first")
		return
	var it: Dictionary = memory_files[upload_pick.selected]
	var cp := _copier()
	if cp.is_empty():
		_set_status("not_owned", "You need File_Copier to upload. Buy it in Uplink services.")
		return
	var r := _run("tool.run", {"title": "File_Copier", "version": float(cp.get("version", 1)), "memory": int(it.get("slot", 0))})
	if r.get("ok", false):
		var pid := int(r["result"].get("pid", -1))
		upload_pids[pid] = str(it.get("title", ""))
		_set_status("", "Copying %s out of memory; press Upload on a file server when it is ready" % str(it.get("title", "")))
	else:
		_fail(r)
	refresh()
	for i in tasks_list.item_count:
		if upload_pids.has(int(tasks_list.get_item_metadata(i))):
			tasks_list.select(i)
	_update_buttons()


func deliver_selected() -> void:
	var pid := _selected_pid()
	if upload_pids.has(pid):
		var title := str(upload_pids[pid])
		var size := 0
		for it: Dictionary in memory_files:
			if str(it.get("title", "")) == title:
				size = int(it.get("size", 0))
		var row := -1
		for f: Dictionary in free_rows:
			if int(f.get("size", 0)) >= size:
				row = int(f.get("row", -1))
				break
		if row < 0:
			_set_status("no_memory", "No free space on this file server for %s" % title)
			return
		var u := _run("tool.deliver", {"pid": pid, "file": row})
		if u.get("ok", false):
			upload_pids.erase(pid)
			_set_status("", "Uploaded %s to %s" % [title, str(u["result"].get("ip", ""))])
		else:
			var err: Dictionary = u.get("error", {})
			_set_status(str(err.get("code", "error")), "The firewall blocks uploads. Disable it first." if str(err.get("code", "")) == "blocked" else str(err.get("message", "refused")))
		refresh()
		return
	var r := _run("tool.deliver", {"pid": pid})
	if r.get("ok", false):
		_set_status("", "Download saved to memory")
	else:
		_fail(r)
	refresh()


func close_selected() -> void:
	var pid := _selected_pid()
	var r := _run("tool.close", {"pid": pid})
	if r.get("ok", false):
		_set_status("", "Closed %d" % pid)
	else:
		_fail(r)
	refresh()


## The Browser draws the remote screen from the core: ask it to read again after a tool changed it.
func _refresh_browser() -> void:
	if desktop == null or desktop.get("wm") == null:
		return
	var win: Control = desktop.wm.window("browser") if desktop.wm.has_method("window") else null
	var b: Node = win.find_child("BrowserApp", true, false) if win != null else null
	if b != null and b.has_method("refresh"):
		b.call("refresh")


func _fail(r: Dictionary) -> void:
	var err: Dictionary = r.get("error", {})
	_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))


func _set_status(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


func _num(v: Variant) -> String:
	var f := float(v)
	return str(int(f)) if is_equal_approx(f, roundf(f)) else "%.1f" % f


func _press(b: Button, what: String) -> String:
	if b.disabled:
		return "error: %s is disabled\n" % what
	b.pressed.emit()
	return bot("state")


## Bot: state | programs | targets | tasks | select <title> [version] | target <n> | run | task <pid> |
##      deliver | close | refresh. select/target/task pick rows; run/deliver/close press buttons.
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	var arg := " ".join(words.slice(1)) if words.size() > 1 else ""
	match cmd:
		"state":
			return "programs=%d\nselected=%s\ntarget_kind=%s\ntargets=%d\ntasks=%d\nrun_enabled=%d\ndeliver_enabled=%d\nclose_enabled=%d\ncode=%s\nstatus=%s\nrefreshes=%d\ndeliver_text=%s\nfree_rows=%d\nupload_enabled=%d\n" % [
					programs.size(), _selected_program(), target_kind, targets.size(), tasks.size(), int(not run_button.disabled),
					int(not deliver_button.disabled), int(not close_button.disabled), str(status.get_meta("code", "")), status.text, refreshes,
					deliver_button.text, free_rows.size(), int(not upload_button.disabled)]
		"programs", "targets", "tasks":
			var l: ItemList = programs_list if cmd == "programs" else (targets_list if cmd == "targets" else tasks_list)
			var out := ""
			for i in l.item_count:
				out += l.get_item_text(i) + "\n"
			return out
		"select":
			# a trailing number picks that version when the agent owns several
			var title := arg
			var version := ""
			if words.size() > 2 and words[-1].is_valid_float():
				title = " ".join(words.slice(1, words.size() - 1))
				version = _num(words[-1])
			for i in programs.size():
				if str(programs[i].get("title", "")) == title and (version == "" or _num(programs[i].get("version", 0)) == version):
					programs_list.select(i)
					programs_list.item_selected.emit(i)
					return bot("state")
			return "error: no program '%s'\n" % arg
		"target":
			if not arg.is_valid_int() or int(arg) < 0 or int(arg) >= targets_list.item_count:
				return "error: no target %s\n" % arg
			targets_list.select(int(arg))
			targets_list.item_selected.emit(int(arg))
			return bot("state")
		"task":
			for i in tasks_list.item_count:
				if str(tasks_list.get_item_metadata(i)) == arg:
					tasks_list.select(i)
					tasks_list.item_selected.emit(i)
					return bot("state")
			return "error: no task %s\n" % arg
		"run":
			return _press(run_button, "run")
		"deliver", "upload_send":
			return _press(deliver_button, "deliver")
		"upload":
			# upload <title>: pick the gateway file and press Copy from memory
			for i in upload_pick.item_count:
				if upload_pick.get_item_text(i) == arg:
					upload_pick.select(i)
					upload_pick.item_selected.emit(i)
					return _press(upload_button, "upload")
			return "error: no file '%s' in gateway memory\n" % arg
		"close":
			return _press(close_button, "close")
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
	return "error: unknown tools command '%s' (state|programs|targets|tasks|select|target|task|run|deliver|upload <title>|close|refresh)\n" % cmd
