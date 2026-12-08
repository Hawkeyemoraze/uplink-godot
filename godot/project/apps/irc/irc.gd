extends VBoxContainer
## ReImagined (Godot front end): the IRC app (apps.json id "irc"), the classic local "INTERNET
## RELAY CHAT" screen: fill in the server, port, channel and nickname, Connect, read the channel
## and its users, type a line and Post ("/action ..." and "/nick ..." as on the classic screen).
## Needs the HUD_IRC-Client upgrade, as the HUD does. Talks to the game only through the
## CoreClient (irc.state, irc.connect, irc.disconnect, irc.send; docs/reimagined/COMMANDS.md).
## Bot: "ui app irc <args>", see bot(). The bot fills the same boxes and presses the same buttons.

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null

var server_edit: LineEdit
var port_edit: SpinBox
var channel_edit: LineEdit
var nick_edit: LineEdit
var connect_button: Button
var chat_list: ItemList
var users_list: ItemList
var input_edit: LineEdit
var post_button: Button
var status: Label

var state := {}             # last irc.state result
var refreshes := 0
var _shown_lines := -1      # line count / connection the views were built from
var _shown_key := ""


func _init() -> void:
	name = "IrcApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var form := HBoxContainer.new()
	form.name = "Form"
	form.add_theme_constant_override("separation", Tokens.SPACE_S)
	server_edit = _field("Server", "Server", "The location of the server to connect to")
	form.add_child(server_edit)
	port_edit = SpinBox.new()
	port_edit.name = "Port"
	port_edit.min_value = 1
	port_edit.max_value = 65535
	port_edit.value = 6667
	port_edit.tooltip_text = "The port to connect on"
	form.add_child(port_edit)
	channel_edit = _field("Channel", "Channel", "The name of the channel to join")
	form.add_child(channel_edit)
	nick_edit = _field("Nickname", "Nickname", "Your nickname")
	form.add_child(nick_edit)
	connect_button = Button.new()
	connect_button.name = "Connect"
	connect_button.text = "Connect"
	connect_button.pressed.connect(_on_connect_pressed)
	form.add_child(connect_button)
	add_child(form)

	var split := HSplitContainer.new()
	split.size_flags_vertical = Control.SIZE_EXPAND_FILL
	chat_list = ItemList.new()
	chat_list.name = "Chat"
	chat_list.tooltip_text = "The channel"
	chat_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	chat_list.size_flags_stretch_ratio = 3.0
	split.add_child(chat_list)
	users_list = ItemList.new()
	users_list.name = "Users"
	users_list.tooltip_text = "Users in the channel (@ = channel operator)"
	users_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	users_list.custom_minimum_size = Vector2(140, 0)
	split.add_child(users_list)
	add_child(split)

	var say := HBoxContainer.new()
	say.add_theme_constant_override("separation", Tokens.SPACE_S)
	input_edit = _field("Input", "Enter your text here", "Enter your text here")
	input_edit.text_submitted.connect(func(_t: String) -> void: post())
	say.add_child(input_edit)
	post_button = Button.new()
	post_button.name = "Post"
	post_button.text = "Post"
	post_button.tooltip_text = "Post your message"
	post_button.pressed.connect(post)
	say.add_child(post_button)
	add_child(say)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(status)
	_set_status("", "")


func _field(node_name: String, hint: String, tip: String) -> LineEdit:
	var e := LineEdit.new()
	e.name = node_name
	e.placeholder_text = hint
	e.tooltip_text = tip
	e.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	return e


## Called by the shell once the window is open.
func shell_ready(desk: Control) -> void:
	desktop = desk
	open(desk.client)


## Attach to a CoreClient (also usable without the shell, e.g. in tests).
func open(core_client: Node) -> void:
	if client != null and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)
	client = core_client
	if client != null:
		client.event.connect(_on_event)
	refresh()
	# the boxes start as the classic screen's do (or as the live session has them)
	server_edit.text = str(state.get("server", ""))
	port_edit.value = int(state.get("port", 6667))
	channel_edit.text = str(state.get("channel", ""))
	nick_edit.text = str(state.get("nick", ""))


func _exit_tree() -> void:
	if client != null and is_instance_valid(client) and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)


func _on_event(ev: Dictionary) -> void:
	var t := str(ev.get("type", ""))
	if t.begins_with("session.") or t == "shop.bought":
		refresh()


## Chat lines arrive without events: keep reading while connected.
func _process(_delta: float) -> void:
	if client != null and state.get("connected", false) and Engine.get_process_frames() % 20 == 0:
		_read()
		_show()


func refresh() -> void:
	refreshes += 1
	_read()
	_shown_lines = -1
	_show()


func _read() -> void:
	state = client.result("irc.state") if client != null else {}


func _show() -> void:
	var connected: bool = state.get("connected", false)
	var installed: bool = state.get("installed", false)
	connect_button.text = "Disconnect" if connected else "Connect"
	connect_button.disabled = not installed
	connect_button.tooltip_text = "Leave the channel" if connected else ("Connect to the server and join the channel" if installed \
			else "The IRC client is not installed. Buy the HUD_IRC-Client upgrade from Uplink.")
	for e: Control in [server_edit, port_edit, channel_edit, nick_edit]:
		if e is LineEdit:
			(e as LineEdit).editable = not connected
		else:
			(e as SpinBox).editable = not connected
	post_button.disabled = not connected
	input_edit.editable = connected
	if state.is_empty():
		_set_status("", "No agent logged in")
	elif not installed:
		_set_status("not_installed", "The IRC client is not installed. Buy the HUD_IRC-Client upgrade from Uplink.")
	elif str(status.get_meta("code", "")) == "not_installed":
		_set_status("", "")

	var lines: Array = state.get("lines", [])
	var users: Array = state.get("users", [])
	var key := "%d|%s" % [int(connected), JSON.stringify(users)]
	if lines.size() == _shown_lines and key == _shown_key:
		return
	var at_end := chat_list.item_count == 0 or chat_list.get_v_scroll_bar().value + chat_list.get_v_scroll_bar().page >= chat_list.get_v_scroll_bar().max_value - 1
	_shown_lines = lines.size()
	_shown_key = key
	chat_list.clear()
	for l: Dictionary in lines:
		var user := str(l.get("user", ""))
		chat_list.add_item(("<%s> %s" % [user, l.get("text", "")]) if user != "" else str(l.get("text", "")))
		if str(l.get("kind", "text")) != "text":
			chat_list.set_item_custom_fg_color(chat_list.item_count - 1, Tokens.c("text_dim"))
	if at_end and chat_list.item_count > 0:
		chat_list.ensure_current_is_visible()
		chat_list.get_v_scroll_bar().value = chat_list.get_v_scroll_bar().max_value
	users_list.clear()
	for u: Dictionary in users:
		users_list.add_item(("@" if u.get("op", false) else "") + str(u.get("name", "")))


func _on_connect_pressed() -> void:
	if state.get("connected", false):
		disconnect_chat()
	else:
		connect_chat()


func connect_chat() -> void:
	_set_status("", "Connecting to %s..." % server_edit.text.strip_edges())
	var r: Dictionary = client.run("irc.connect", {"server": server_edit.text.strip_edges(), "port": int(port_edit.value),
			"channel": channel_edit.text.strip_edges(), "nick": nick_edit.text.strip_edges()})
	if r.get("ok", false):
		_set_status("", "Connected to %s:%d" % [r["result"].get("server", ""), int(r["result"].get("port", 0))])
	else:
		_report(r)
	refresh()


func disconnect_chat() -> void:
	var r: Dictionary = client.run("irc.disconnect")
	if r.get("ok", false):
		_set_status("", "Disconnected")
	else:
		_report(r)
	refresh()


func post() -> void:
	var text := input_edit.text.strip_edges()
	if text == "" or post_button.disabled:
		return
	var r: Dictionary = client.run("irc.send", {"text": text})
	if r.get("ok", false):
		input_edit.text = ""
		_set_status("", "")
	else:
		_report(r)
	refresh()


func _report(r: Dictionary) -> void:
	var err: Dictionary = r.get("error", {})
	_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))


func _set_status(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


## Bot: state | lines | users | server <host> | port <n> | channel <#name> | nick <name>
##      | connect | disconnect | say <text> | refresh
## connect / disconnect / say press the buttons; the outcome is in "state" (code, status).
func bot(args: String) -> String:
	var a := args.strip_edges()
	var words := a.split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	var rest := a.substr(cmd.length()).strip_edges()
	match cmd:
		"state":
			return "installed=%d\nconnected=%d\nserver=%s\nport=%d\nchannel=%s\nnick=%s\nbutton=%s\nbutton_enabled=%d\npost_enabled=%d\nlines=%d\nusers=%d\ncode=%s\nstatus=%s\nrefreshes=%d\n" % [
				int(state.get("installed", false)), int(state.get("connected", false)), server_edit.text, int(port_edit.value),
				channel_edit.text, nick_edit.text, connect_button.text, int(not connect_button.disabled), int(not post_button.disabled),
				chat_list.item_count, users_list.item_count, str(status.get_meta("code", "")), status.text, refreshes]
		"lines":
			var out := ""
			for i in chat_list.item_count:
				out += chat_list.get_item_text(i) + "\n"
			return out
		"users":
			var out := ""
			for i in users_list.item_count:
				out += users_list.get_item_text(i) + "\n"
			return out
		"server", "channel", "nick":
			if rest == "":
				return "error: usage %s <value>\n" % cmd
			var e: LineEdit = {"server": server_edit, "channel": channel_edit, "nick": nick_edit}[cmd]
			if not e.editable:
				return "error: disconnect first\n"
			e.text = rest
			return "%s=%s\n" % [cmd, e.text]
		"port":
			if not port_edit.editable:
				return "error: disconnect first\n"
			port_edit.value = int(rest)
			return "port=%d\n" % int(port_edit.value)
		"connect", "disconnect":
			if connect_button.disabled:
				return "error: connect disabled (%s)\n" % connect_button.tooltip_text
			if (cmd == "connect") == bool(state.get("connected", false)):
				return "error: already %s\n" % ("connected" if cmd == "connect" else "disconnected")
			connect_button.pressed.emit()
			return "code=%s\nstatus=%s\n" % [str(status.get_meta("code", "")), status.text]
		"say":
			if post_button.disabled:
				return "error: post disabled (not connected)\n"
			if rest == "":
				return "error: usage say <text>\n"
			input_edit.text = rest
			post_button.pressed.emit()
			return "code=%s\nstatus=%s\n" % [str(status.get_meta("code", "")), status.text]
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
	return "error: unknown irc command '%s' (state|lines|users|server|port|channel|nick|connect|disconnect|say|refresh)\n" % cmd
