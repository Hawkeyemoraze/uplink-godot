extends VBoxContainer
## ReImagined (Godot front end): the Browser app (apps.json id "browser"), the connected
## computer's screens. Shows the screen the core has open (remote.screen) and offers what that
## screen does: log in on user ID and password screens (remote.login), pick a menu option
## (remote.options / remote.menu), list files (remote.files) or access logs (remote.logs), and
## Back for screens with a Close/Continue button (remote.back). Talks to the game only through the
## CoreClient (docs/reimagined/COMMANDS.md). Bot: "ui app browser <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null

var address: Label
var title_label: Label
var subtitle_label: Label
var back_button: Button
var refresh_button: Button
var message_label: Label      # a message screen's text
var continue_button: Button   # a message screen's own button (Continue, OK, ...), same as Back
var login_box: GridContainer
var user_edit: LineEdit
var password_edit: LineEdit
var login_button: Button
var crack_button: Button
var cracking_pid := -1          # a cracker aimed at this login screen (tool.run login:true), -1 when none
var list: ItemList
var open_button: Button
var status: Label

var screen := {}            # remote.screen
var rows: Array = []        # menu options, files or logs as listed
var refreshes := 0
var _shown_key := ""


func _init() -> void:
	name = "BrowserApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var bar := HBoxContainer.new()
	bar.add_theme_constant_override("separation", Tokens.SPACE_S)
	back_button = _button("Back", "Press the screen's Close or Continue button", go_back)
	bar.add_child(back_button)
	address = Label.new()
	address.name = "Address"
	address.clip_text = true
	address.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bar.add_child(address)
	refresh_button = _button("Refresh", "Read the screen again", refresh)
	bar.add_child(refresh_button)
	add_child(bar)

	title_label = Label.new()
	title_label.name = "ScreenTitle"
	title_label.theme_type_variation = "HeaderLabel"
	title_label.clip_text = true
	add_child(title_label)
	subtitle_label = Label.new()
	subtitle_label.name = "ScreenSubtitle"
	subtitle_label.theme_type_variation = "DimLabel"
	subtitle_label.clip_text = true
	add_child(subtitle_label)

	message_label = Label.new()
	message_label.name = "Message"
	message_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	message_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	add_child(message_label)
	continue_button = _button("Continue", "Go on to the next screen", go_back)
	continue_button.name = "Continue"
	continue_button.theme_type_variation = "AccentButton"
	continue_button.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	add_child(continue_button)

	login_box = GridContainer.new()
	login_box.name = "Login"
	login_box.columns = 2
	login_box.add_theme_constant_override("h_separation", Tokens.SPACE_M)
	login_box.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
	var ul := Label.new()
	ul.text = "Name"
	ul.theme_type_variation = "DimLabel"
	login_box.add_child(ul)
	user_edit = LineEdit.new()
	user_edit.name = "User"
	user_edit.tooltip_text = "User name"
	user_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	login_box.add_child(user_edit)
	var pl := Label.new()
	pl.text = "Password"
	pl.theme_type_variation = "DimLabel"
	login_box.add_child(pl)
	password_edit = LineEdit.new()
	password_edit.name = "Password"
	password_edit.secret = true
	password_edit.tooltip_text = "Password or code"
	password_edit.text_submitted.connect(func(_t: String) -> void: log_in())
	login_box.add_child(password_edit)
	login_box.add_child(Control.new())
	login_button = _button("Log in", "Log in with the name and password", log_in)
	login_button.name = "LogIn"
	var login_row := HBoxContainer.new()
	login_row.add_theme_constant_override("separation", Tokens.SPACE_S)
	login_row.add_child(login_button)
	crack_button = _button("Crack", "Run your Password Breaker (or Dictionary Hacker) on this login", crack)
	crack_button.name = "Crack"
	login_row.add_child(crack_button)
	login_box.add_child(login_row)
	add_child(login_box)

	list = ItemList.new()
	list.name = "Rows"
	list.tooltip_text = "What the screen lists; double-click a menu option to open it"
	list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	list.item_activated.connect(func(i: int) -> void: open_option(i))
	add_child(list)
	open_button = _button("Open", "Open the selected menu option", func() -> void:
		var sel := list.get_selected_items()
		if sel.size() > 0:
			open_option(sel[0]))
	add_child(open_button)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.clip_text = true
	add_child(status)
	_set_status("", "")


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
	if t == "tool.ended":
		_cracker_ended(ev.get("data", {}))
	if t.begins_with("connection.") or t.begins_with("session.") or t.begins_with("tool."):
		refresh()


## Screens change without events (the classic view, timers): follow the core's screen.
func _process(_delta: float) -> void:
	if client == null or Engine.get_process_frames() % 20 != 0:
		return
	var r := _run("remote.screen")
	var s: Dictionary = r["result"] if r.get("ok", false) else {}
	if _key(s) != _shown_key:
		refresh()


func _run(cmd: String, args: Dictionary = {}) -> Dictionary:
	if client == null:
		return {"ok": false, "error": {"code": "no_core", "message": "no core"}}
	return client.run(cmd, args)


func _key(s: Dictionary) -> String:
	return "%s|%s|%s" % [str(s.get("ip", "")), str(s.get("screen", "")), str(s.get("connected", ""))]


func kind() -> String:
	return str(screen.get("kind", "")) if screen.get("connected", false) else "not_connected"


func refresh() -> void:
	refreshes += 1
	var r := _run("remote.screen")
	var was_ip := str(screen.get("ip", ""))
	screen = r["result"] if r.get("ok", false) else {}
	if str(screen.get("ip", "")) != was_ip:
		# another computer: a name and password typed (or cracked) for the last one do not belong here
		user_edit.text = ""
		password_edit.text = ""
	_shown_key = _key(screen)
	rows = []
	list.clear()
	var k := kind()
	if k == "not_connected":
		address.text = "Not connected"
		title_label.text = "No connection"
		subtitle_label.text = "Connect from the Connection app or the world map"
	else:
		address.text = "%s   %s" % [str(screen.get("computer", "")), str(screen.get("ip", ""))]
		title_label.text = str(screen.get("title", ""))
		subtitle_label.text = str(screen.get("subtitle", ""))
	match k:
		"menu":
			var o := _run("remote.options")
			if o.get("ok", false):
				rows = o["result"].get("options", [])
			for opt: Dictionary in rows:
				list.add_item(str(opt.get("caption", "")))
				var i := list.item_count - 1
				if not opt.get("allowed", true):
					list.set_item_custom_fg_color(i, Tokens.c("text_disabled"))
					list.set_item_tooltip(i, "Needs security level %d" % int(opt.get("security", 0)))
		"fileserver":
			var f := _run("remote.files")
			if f.get("ok", false):
				for row: Dictionary in f["result"].get("rows", []):
					if row.has("title"):
						rows.append(row)
						list.add_item("%s   %s%s   %d Gq" % [str(row["title"]), "v%s " % str(row.get("version", "")) if str(row.get("type", "")) == "program" else "",
								"(encrypted)" if int(row.get("encrypted", 0)) > 0 else "", int(row.get("size", 0))])
		"log":
			var l := _run("remote.logs")
			if l.get("ok", false):
				rows = l["result"].get("logs", [])
			for log: Dictionary in rows:
				list.add_item("%s   %s   %s" % [str(log.get("date", "")), str(log.get("from_ip", "")), str(log.get("text", ""))])
				if int(log.get("suspicious", 0)) > 0:
					list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("warning"))
	message_label.visible = k == "message"
	message_label.text = str(screen.get("text", "")).strip_edges()
	continue_button.visible = k == "message" and str(screen.get("button", "")) != ""
	continue_button.text = str(screen.get("button", "")).strip_edges() if continue_button.visible else "Continue"
	login_box.visible = k == "userid" or k == "password"
	user_edit.visible = k == "userid"
	login_box.get_child(0).visible = k == "userid"
	list.visible = k == "menu" or k == "fileserver" or k == "log"
	open_button.visible = k == "menu"
	_update_buttons()


func _update_buttons() -> void:
	var k := kind()
	back_button.disabled = k == "not_connected" or k == "menu" or k == "userid" or k == "password"
	login_button.disabled = not (k == "userid" or k == "password")
	crack_button.disabled = login_button.disabled or cracking_pid >= 0
	var sel := list.get_selected_items()
	open_button.disabled = not (k == "menu" and sel.size() > 0 and rows[sel[0]].get("allowed", true))


func log_in() -> void:
	var args := {"password": password_edit.text}
	if kind() == "userid":
		args["user"] = user_edit.text
	var r := _run("remote.login", args)
	if r.get("ok", false):
		password_edit.text = ""
		_set_status("", "Logged in (security level %d)" % int(r["result"].get("security_level", 10)))
	else:
		_fail(r)
	refresh()


## The cracker the agent owns, best first: Password_Breaker, else Dictionary_Hacker ("" = none).
func cracker() -> Dictionary:
	var r := _run("software.list")
	var best := {}
	for it: Dictionary in (r["result"].get("items", []) if r.get("ok", false) else []):
		var t := str(it.get("title", ""))
		if t == "Password_Breaker" and (best.is_empty() or str(best["title"]) != t or float(it.get("version", 0)) > float(best.get("version", 0))):
			best = it
		elif t == "Dictionary_Hacker" and best.is_empty():
			best = it
	return best


func crack() -> void:
	var k := kind()
	if k != "userid" and k != "password":
		return
	var tool := cracker()
	if tool.is_empty():
		_set_status("not_owned", "You have no password cracker. Buy Password_Breaker in Uplink services.")
		return
	var args := {"title": str(tool["title"]), "version": float(tool.get("version", 0)), "login": true}
	if k == "userid" and user_edit.text.strip_edges() != "":
		args["user"] = user_edit.text.strip_edges()
	var r := _run("tool.run", args)
	if r.get("ok", false):
		cracking_pid = int(r["result"].get("pid", -1))
		_set_status("", "%s is working on the password..." % str(tool["title"]).replace("_", " "))
	else:
		_fail(r)
	_update_buttons()


## A cracker finished: fill in what it found, ready for Log in.
func _cracker_ended(data: Dictionary) -> void:
	if not data.get("login", false):
		return
	if cracking_pid >= 0 and data.has("pid") and int(data["pid"]) != cracking_pid:
		return
	cracking_pid = -1
	if data.get("cracked", false):
		if str(data.get("user", "")) != "":
			user_edit.text = str(data["user"])
		password_edit.text = str(data.get("password", ""))
		_set_status("", "Cracked: %s / %s. Press Log in." % [user_edit.text, password_edit.text])
	else:
		_set_status("not_cracked", "The cracker stopped before it found the password.")
	_update_buttons()


func open_option(i: int) -> void:
	if kind() != "menu" or i < 0 or i >= rows.size():
		return
	var r := _run("remote.menu", {"option": int(rows[i].get("option", i))})
	if r.get("ok", false):
		_set_status("", "Opened %s" % str(rows[i].get("caption", "")))
	else:
		_fail(r)
	refresh()


func go_back() -> void:
	var r := _run("remote.back")
	if r.get("ok", false):
		_set_status("", "")
	else:
		_fail(r)
	refresh()


func _fail(r: Dictionary) -> void:
	var err: Dictionary = r.get("error", {})
	_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))


func _set_status(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


func _press(b: Button, what: String) -> String:
	if b.disabled or not b.is_visible_in_tree():
		return "error: %s is not available on this screen\n" % what
	b.pressed.emit()
	return bot("state")


## Bot: state | rows | message | login [user] <password> | crack [user] | open <n|caption> | back |
## continue (a message screen's own button) | refresh
## "crack" presses Crack; when the tool ends the boxes are filled in (state: user, password, cracking).
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			return "connected=%d\nkind=%s\nscreen=%s\ntitle=%s\nsubtitle=%s\nrows=%d\nback_enabled=%d\nlogin_shown=%d\ncrack_enabled=%d\ncracking=%d\nuser=%s\npassword=%s\ncontinue_shown=%d\ncontinue_text=%s\ncode=%s\nstatus=%s\nrefreshes=%d\n" % [
					int(screen.get("connected", false)), kind(), str(int(screen.get("screen", -1))), title_label.text, subtitle_label.text,
					list.item_count, int(not back_button.disabled), int(login_box.visible), int(not crack_button.disabled),
					int(cracking_pid >= 0), user_edit.text, password_edit.text, int(continue_button.visible), continue_button.text, str(status.get_meta("code", "")), status.text, refreshes]
		"rows":
			var out := ""
			for i in list.item_count:
				out += "%d|%s\n" % [i, list.get_item_text(i)]
			return out
		"login":
			if words.size() < 2:
				return "error: login [user] <password>\n"
			if words.size() >= 3:
				user_edit.text = words[1]
				password_edit.text = words[2]
			else:
				password_edit.text = words[1]
			return _press(login_button, "login")
		"crack":
			user_edit.text = words[1] if words.size() >= 2 else ""   # no name: admin
			return _press(crack_button, "crack")
		"open":
			if kind() != "menu":
				return "error: open is not available on this screen\n"
			var want := " ".join(words.slice(1))
			var idx := -1
			if want.is_valid_int():
				idx = int(want)
			else:
				for i in rows.size():
					if str(rows[i].get("caption", "")).to_lower() == want.to_lower():
						idx = i
			if idx < 0 or idx >= list.item_count:
				return "error: no option '%s'\n" % want
			list.select(idx)
			list.item_selected.emit(idx)
			return _press(open_button, "open")
		"back":
			return _press(back_button, "back")
		"continue":
			if not continue_button.visible:
				return "error: continue is not available on this screen\n"
			return _press(continue_button, "continue")
		"message":
			return message_label.text + "\n"
		"refresh":
			refresh_button.pressed.emit()
			return "refreshed=%d\n" % refreshes
	return "error: unknown browser command '%s' (state|rows|message|login|crack|open|back|continue|refresh)\n" % cmd
