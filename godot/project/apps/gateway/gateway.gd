extends VBoxContainer
## ReImagined (Godot front end): the Gateway app (apps.json id "gateway"). Shows the agent's
## gateway as the core reports it through gateway.state: model and pending exchange, CPU, RAM,
## memory, modem, power and cooling, defences, HUD upgrades and every installed part. "Upgrade"
## opens the Uplink services app on its Hardware tab. The Memory tab lists the files in the
## gateway's memory (software.list) and deletes one with File_Deleter (tool.run memory:slot).
## Talks to the game only through the
## CoreClient (docs/reimagined/COMMANDS.md). Bot: "ui app gateway <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")

const LABELS := {"pending": "Being fitted", "cpu": "CPU", "ram": "RAM", "hud": "HUD upgrades", "task_manager": "Task manager"}
const ROWS := ["model", "pending", "cpu", "ram", "memory", "modem", "power", "security", "threat", "hud", "task_manager"]

var client: Node = null
var desktop: Control = null

var rows := {}              # key -> value Label
var memory_bar: ProgressBar
var parts: ItemList
var tabs: TabContainer
var files: ItemList
var delete_button: Button
var memory_files: Array = []    # software.list items, in list order
var deleting_pid := -1
var deleting_title := ""
var deleting_copies := 0       # files with that title when the delete started (memory defragments: slots move)
var file_note := ""             # what the last delete did, kept on the status line until the next one
var status: Label
var refresh_button: Button
var upgrade_button: Button
var gateway := {}           # last gateway.state result
var mem_used := -1.0        # Gq in use and memory size from software.list (-1: not read)
var mem_size := -1.0
var pending_parts: Array = []   # hardware.list "pending": bought parts waiting to be fitted ({title, due})
var refreshes := 0


func _init() -> void:
	name = "GatewayApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var top := HBoxContainer.new()
	top.add_theme_constant_override("separation", Tokens.SPACE_S)
	var title := Label.new()
	title.name = "Title"
	title.text = "Gateway"
	title.theme_type_variation = "HeaderLabel"
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	top.add_child(title)
	refresh_button = Button.new()
	refresh_button.name = "Refresh"
	refresh_button.text = "Refresh"
	refresh_button.tooltip_text = "Read the gateway again"
	refresh_button.pressed.connect(refresh)
	top.add_child(refresh_button)
	upgrade_button = Button.new()
	upgrade_button.name = "Upgrade"
	upgrade_button.text = "Upgrade..."
	upgrade_button.tooltip_text = "Open the hardware shop in Uplink services"
	upgrade_button.pressed.connect(open_shop)
	top.add_child(upgrade_button)
	add_child(top)

	var grid := GridContainer.new()
	grid.name = "Grid"
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", Tokens.SPACE_L)
	grid.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
	for key: String in ROWS:
		var k := Label.new()
		k.text = LABELS.get(key, key.capitalize())
		k.theme_type_variation = "DimLabel"
		grid.add_child(k)
		var v := Label.new()
		v.name = "Value_" + key
		v.clip_text = true
		v.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		grid.add_child(v)
		rows[key] = v
	add_child(grid)

	var mem_label := Label.new()
	mem_label.text = "Memory in use"
	mem_label.theme_type_variation = "DimLabel"
	add_child(mem_label)
	memory_bar = ProgressBar.new()
	memory_bar.name = "MemoryBar"
	memory_bar.min_value = 0
	memory_bar.max_value = 100
	memory_bar.show_percentage = true
	add_child(memory_bar)

	tabs = TabContainer.new()
	tabs.name = "Tabs"
	tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	tabs.custom_minimum_size = Vector2(0, 140)
	parts = ItemList.new()
	parts.name = "Parts"
	parts.tooltip_text = "Installed hardware"
	tabs.add_child(parts)
	tabs.set_tab_title(0, "Hardware")
	var mem_tab := VBoxContainer.new()
	mem_tab.name = "Memory"
	mem_tab.add_theme_constant_override("separation", Tokens.SPACE_S)
	files = ItemList.new()
	files.name = "Files"
	files.tooltip_text = "Programs and data in your gateway's memory"
	files.size_flags_vertical = Control.SIZE_EXPAND_FILL
	files.item_selected.connect(func(_i: int) -> void: _update_buttons())
	mem_tab.add_child(files)
	delete_button = Button.new()
	delete_button.name = "Delete"
	delete_button.text = "Delete file"
	delete_button.tooltip_text = "Delete the selected file from memory with your File_Deleter"
	delete_button.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	delete_button.pressed.connect(delete_selected)
	mem_tab.add_child(delete_button)
	tabs.add_child(mem_tab)
	tabs.set_tab_title(1, "Memory")
	add_child(tabs)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.clip_text = true
	add_child(status)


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
	if t == "tool.ended" and deleting_pid >= 0 and int(_dict(ev.get("data")).get("pid", -1)) == deleting_pid:
		deleting_pid = -1
		file_note = "Deleted %s." % deleting_title
	if t.begins_with("gateway.") or t.begins_with("session.") or t == "shop.bought" or t == "world.day" \
			or t.begins_with("software.") or t.begins_with("tool.") or t == "hardware.installed":
		refresh()


func refresh() -> void:
	refreshes += 1
	gateway = {}
	if client == null:
		_show("no core")
		return
	_show_files()
	# Parts bought in the shop are fitted later; hardware.list lists them (s3 F12: not shown here).
	var hw: Dictionary = client.run("hardware.list")
	pending_parts = hw["result"].get("pending", []) if hw.get("ok", false) else []
	var r: Dictionary = client.run("gateway.state")
	if r.get("ok", false):
		gateway = r["result"]
		_show("")
	else:
		var err: Dictionary = r.get("error", {})
		_show(str(err.get("code", "error")))


func _show(code: String) -> void:
	status.set_meta("code", code)
	parts.clear()
	if gateway.is_empty():
		for key: String in rows:
			rows[key].text = ""
		memory_bar.value = 0
		status.text = "No agent logged in" if code == "no_game" or code == "no_session" else ("Gateway unavailable: " + code if code != "" else "")
		status.add_theme_color_override("font_color", Tokens.c("text_dim"))
		return
	var model: Dictionary = _dict(gateway.get("model"))
	rows["model"].text = str(model.get("name", "?")).strip_edges()
	rows["model"].tooltip_text = str(model.get("description", ""))
	var pending := str(gateway.get("pending_model", "")).strip_edges()
	var waiting := PackedStringArray()
	if pending != "":
		waiting.append("Exchange to %s booked" % pending)
	for p: Variant in pending_parts:
		var d: Dictionary = _dict(p)
		var due := str(d.get("due", "")).strip_edges()
		var title := str(d.get("title", "")).strip_edges().replace("( ", "(").replace(" )", ")")
		waiting.append("%s%s" % [title, ", fitted %s" % due if due != "" else ""])
	rows["pending"].text = "; ".join(waiting) if not waiting.is_empty() else "-"
	rows["pending"].tooltip_text = "\n".join(waiting)
	# CPU: the core's "speed" is a rating (60 for the stock K3), not a clock: say so (s3 F12).
	var cpu: Dictionary = _dict(gateway.get("cpu"))
	var cores := int(cpu.get("cores", 0))
	var threads := int(cpu.get("threads", 0))
	rows["cpu"].text = "Rating %s%s, %d of %d socket(s) used" % [_num(roundf(float(cpu.get("rating", cpu.get("speed", 0))))),
			" (%d cores, %d threads)" % [cores, threads] if cores > 0 else "", int(cpu.get("count", 0)), int(model.get("max_cpus", 0))]
	var ram: Dictionary = _dict(gateway.get("ram"))
	rows["ram"].text = "%s GB in %d sticks" % [_num(ram.get("gb", 0)), int(ram.get("sticks", 0))] if ram.has("gb") else "-"
	var mem: Dictionary = _dict(gateway.get("memory"))
	# Gq in use comes from software.list (file sizes); gateway.state's "used" counts files (s3 F12, F33).
	var size := mem_size if mem_size >= 0.0 else float(mem.get("size", 0))
	var used := mem_used if mem_used >= 0.0 else float(mem.get("used", 0))
	var nfiles := memory_files.size() if mem_used >= 0.0 else int(mem.get("files", 0))
	rows["memory"].text = "%s / %s Gq used  (%d file%s)" % [_num(used), _num(size), nfiles, "" if nfiles == 1 else "s"]
	memory_bar.value = used * 100.0 / size if size > 0 else 0.0
	memory_bar.modulate = Tokens.c("warning") if memory_bar.value >= 90.0 else Color.WHITE
	var modem: Dictionary = _dict(gateway.get("modem"))
	# The engine's name already carries a speed in "Ghz" ("Modem (1 Ghz)"): show the name once and
	# the speed in the shop's unit, Gq/s (s3 F7, F12).
	rows["modem"].text = "%s, %s Gq/s" % [_clean_name(str(modem.get("type", "Modem"))), _num(modem.get("speed", 0))]
	var power: Dictionary = _dict(gateway.get("power"))
	rows["power"].text = "%s W of %s W supply, cooling %s%s" % [_num(power.get("draw", 0)), _num(power.get("supply", 0)), _num(power.get("cooling", 0)),
			"  (throttled to %d%%)" % int(float(power.get("throttle", 1)) * 100) if float(power.get("throttle", 1)) < 1.0 else ""] if power.has("draw") else "-"
	var sec: Dictionary = _dict(gateway.get("security"))
	var devices: Array = sec.get("devices", [])
	rows["security"].text = "%d device(s), firewall tier %d%s" % [devices.size(), int(sec.get("firewall_tier", 0)),
			", intrusion monitor" if sec.get("intrusion_monitor", false) else ""]
	rows["threat"].text = str(sec.get("threat", "-")) + ("  UNDER ATTACK" if sec.get("under_attack", false) else "")
	rows["threat"].add_theme_color_override("font_color", Tokens.c("danger") if sec.get("under_attack", false) else Tokens.c("text"))
	var hud: Array = gateway.get("hud_upgrades", [])
	rows["hud"].text = ", ".join(PackedStringArray(hud.map(func(x: Variant) -> String: return str(x).capitalize()))) if not hud.is_empty() else "none"
	rows["task_manager"].text = "tier %d" % int(gateway.get("task_manager_tier", 0))
	for h: Variant in gateway.get("hardware", []):
		var d: Dictionary = _dict(h)
		parts.add_item("%s   [%s]" % [str(d.get("name", "")), str(d.get("type", ""))])
		parts.set_item_metadata(parts.item_count - 1, str(d.get("name", "")))
	var parts_note := "%d part%s installed" % [parts.item_count, "" if parts.item_count == 1 else "s"]
	if not pending_parts.is_empty():
		parts_note += ", %d waiting to be fitted" % pending_parts.size()
	status.text = "Nuked" if gateway.get("nuked", false) else (file_note if file_note != "" else parts_note)
	status.add_theme_color_override("font_color", Tokens.c("danger") if gateway.get("nuked", false) else Tokens.c("text_dim"))


## File_Deleter finishes by going idle (it stays open for the next file): watch the file instead,
## then close the task, as the Godot desktop has no task manager to close it from.
func _process(_delta: float) -> void:
	if deleting_pid < 0 or client == null or Engine.get_process_frames() % 15 != 0:
		return
	var r: Dictionary = client.run("software.list")
	if not r.get("ok", false):
		return
	var left: int = r["result"].get("items", []).filter(func(f: Dictionary) -> bool: return str(f.get("title", "")) == deleting_title).size()
	if left >= deleting_copies:
		return
	client.run("tool.close", {"pid": deleting_pid})
	deleting_pid = -1
	file_note = "Deleted %s." % deleting_title
	refresh()


## A part name without the engine's trailing padding or its "(1 Ghz)" style suffix.
static func _clean_name(n: String) -> String:
	var t := n.strip_edges()
	var at := t.find(" (")
	if at > 0 and t.ends_with(")"):
		t = t.substr(0, at).strip_edges()
	return t


func _show_files() -> void:
	var keep := ""
	var sel := files.get_selected_items()
	if sel.size() > 0 and sel[0] < memory_files.size():
		keep = "%s|%s" % [str(memory_files[sel[0]].get("title", "")), str(memory_files[sel[0]].get("slot", ""))]
	files.clear()
	memory_files = []
	mem_used = -1.0
	mem_size = -1.0
	var r: Dictionary = client.run("software.list") if client != null else {}
	if r.get("ok", false):
		memory_files = r["result"].get("items", [])
		if r["result"].has("used"):
			mem_used = float(r["result"]["used"])
		if r["result"].has("memory"):
			mem_size = float(r["result"]["memory"])
	for it: Dictionary in memory_files:
		var program := str(it.get("type", "")) == "program"
		files.add_item("%s%s   %s Gq%s" % [str(it.get("title", "")), "  v%s" % _num(it.get("version", 0)) if program else "",
				_num(it.get("size", 0)), "   (encrypted)" if int(it.get("encrypted", 0)) > 0 else ""])
		if "%s|%s" % [str(it.get("title", "")), str(it.get("slot", ""))] == keep:
			files.select(files.item_count - 1)
	tabs.set_tab_title(1, "Memory (%d)" % memory_files.size())
	_update_buttons()


func _update_buttons() -> void:
	delete_button.disabled = files.get_selected_items().is_empty() or deleting_pid >= 0


## Deletes the selected file with File_Deleter (tool.run memory:slot); tool.ended refreshes the list.
func delete_selected() -> void:
	var sel := files.get_selected_items()
	if sel.is_empty() or sel[0] >= memory_files.size():
		return
	var it: Dictionary = memory_files[sel[0]]
	var r: Dictionary = client.run("tool.run", {"title": "File_Deleter", "memory": int(it.get("slot", -1))})
	if r.get("ok", false):
		deleting_pid = int(r["result"].get("pid", -1))
		deleting_title = str(it.get("title", ""))
		deleting_copies = memory_files.filter(func(f: Dictionary) -> bool: return str(f.get("title", "")) == deleting_title).size()
		file_note = "Deleting %s..." % deleting_title
		_note("", file_note)
	else:
		var err: Dictionary = r.get("error", {})
		_note(str(err.get("code", "error")), "File_Deleter is not in memory." if str(err.get("code", "")) == "not_owned" else str(err.get("message", "refused")))
	_update_buttons()


func _note(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


## Opens the Uplink services app on its Hardware tab (if the shell has it).
func open_shop() -> String:
	if desktop == null or not desktop.has_method("open_app"):
		return "error: no desktop"
	var win: Control = desktop.open_app("uplink")
	if win == null:
		return "error: no uplink app"
	var shop := win.find_child("UplinkApp", true, false)
	if shop != null and shop.has_method("bot"):
		shop.call("bot", "tab hardware")
	return "opened=uplink"


func _dict(v: Variant) -> Dictionary:
	return v if v is Dictionary else {}


func _num(v: Variant) -> String:
	var f := float(v)
	return str(int(f)) if is_equal_approx(f, roundf(f)) else "%.1f" % f


## Bot: state | refresh | parts | upgrade | files | delete <title> (selects it on the Memory tab, presses Delete file)
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			var out := ""
			for key: String in ROWS:
				out += "%s=%s\n" % [key, rows[key].text]
			return out + "memory_pct=%d\nparts=%d\nfiles=%d\ndeleting=%d\ncode=%s\nstatus=%s\nrefreshes=%d\n" % [
					int(memory_bar.value), parts.item_count, files.item_count, int(deleting_pid >= 0), str(status.get_meta("code", "")), status.text, refreshes]
		"refresh":
			refresh_button.pressed.emit()
			return "refreshed=%d\n" % refreshes
		"parts":
			var out := ""
			for i in parts.item_count:
				out += parts.get_item_text(i) + "\n"
			return out
		"upgrade":
			return open_shop() + "\n"
		"files":
			var out := ""
			for i in files.item_count:
				out += "%d|%s\n" % [i, files.get_item_text(i)]
			return out
		"delete":
			var want := " ".join(words.slice(1))
			var at := -1
			for i in memory_files.size():
				if str(memory_files[i].get("title", "")) == want and at < 0:
					at = i
			if at < 0:
				return "error: no file '%s' in memory\n" % want
			tabs.current_tab = 1
			files.select(at)
			files.item_selected.emit(at)
			if delete_button.disabled:
				return "error: delete is not available now\n"
			delete_button.pressed.emit()
			return bot("state")
	return "error: unknown gateway command '%s' (state|refresh|parts|upgrade|files|delete)\n" % cmd
