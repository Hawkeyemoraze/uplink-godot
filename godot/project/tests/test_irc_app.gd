# ReImagined (Godot front end): the IRC app (apps/irc) is the classic INTERNET RELAY CHAT screen through
# irc.state / irc.connect / irc.send / irc.disconnect. A tiny IRC server on 127.0.0.1 (a TCPServer here)
# stands in for the long-gone irc.uplinkcorp.net: it welcomes the agent, lists the channel's users,
# says hello and records what the client sends.
extends GdUnitTestSuite

const CHANNEL := "#gdirc"
const NICK := "gdircagent"

var server: TCPServer
var peer: StreamPeerTCP
var port := 0
var got: PackedStringArray = []
var _buf := ""

var desk: Node


func before() -> void:
	desk = load("res://main.tscn").instantiate()
	Engine.get_main_loop().root.add_child(desk)
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.frame_tex != null:
			break
	if not desk.client.result("game.state").get("running", false):
		desk.bot("newagent gdirc")
		for i in 600:
			await Engine.get_main_loop().process_frame
			if desk.client.result("game.state").get("running", false):
				break
	for i in 5:
		await Engine.get_main_loop().process_frame


func after() -> void:
	if is_instance_valid(desk):
		desk.client.run("irc.disconnect")
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _state() -> Dictionary:
	var out := {}
	for line in desk.bot("ui app irc state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func _wait_frames(n: int) -> void:
	for i in n:
		await Engine.get_main_loop().process_frame


## Buys a HUD upgrade or tool from the Uplink shop if the agent lacks it (credits from the cheat menu).
func _ensure_owned(title: String) -> void:
	for it: Dictionary in desk.client.result("shop.list").get("items", []):
		if str(it.get("title", "")) == title and not it.get("owned", false):
			OS.set_environment("RI_CHEATS", "1")
			desk.bot("cheat credits100k")
			OS.set_environment("RI_CHEATS", "0")
			var vs: Array = it.get("versions", [])
			var args := {"title": title}
			if not vs.is_empty():
				args["version"] = vs[vs.size() - 1]["version"]      # the best version on sale
			desk.client.run("shop.buy", args)


func after_test() -> void:
	desk.client.run("irc.disconnect")
	if peer != null:
		peer.disconnect_from_host()
		peer = null
	if server != null:
		server.stop()
		server = null


func _listen() -> void:
	server = TCPServer.new()
	for p in range(47667, 47767):
		if server.listen(p, "127.0.0.1") == OK:
			port = p
			return


func _send(line: String) -> void:
	peer.put_data((line + "\r\n").to_utf8_buffer())


## Accepts the client and answers it as an IRC server would; call every frame.
func _serve() -> void:
	if peer == null and server != null and server.is_connection_available():
		peer = server.take_connection()
	if peer == null:
		return
	peer.poll()
	var n := peer.get_available_bytes()
	if n <= 0:
		return
	_buf += peer.get_utf8_string(n)
	while _buf.contains("\n"):
		var i := _buf.find("\n")
		var line := _buf.substr(0, i).strip_edges()
		_buf = _buf.substr(i + 1)
		var cmd := line.get_slice(" ", 0).to_upper()
		var rest := line.substr(cmd.length()).strip_edges()
		got.append(cmd + " " + rest)
		match cmd:
			"USER":
				_send(":gd.smoke 001 %s :Welcome" % NICK)
			"JOIN":
				var chan := rest.trim_prefix(":")
				_send(":%s!agent@gd JOIN :%s" % [NICK, chan])
				_send(":gd.smoke 353 %s = %s :%s @gdop gdalice" % [NICK, chan, NICK])
				_send(":gd.smoke 366 %s %s :End of /NAMES list." % [NICK, chan])
				_send(":gdalice!alice@gd PRIVMSG %s :hello from the test server" % chan)


func _got(prefix: String) -> bool:
	for l in got:
		if l.begins_with(prefix):
			return true
	return false


## Serves and refreshes until cond() holds or about 10 s pass.
func _until(cond: Callable) -> bool:
	for i in 300:
		_serve()
		await Engine.get_main_loop().process_frame
		if i % 10 == 0:
			desk.bot("ui app irc refresh")
		if cond.call():
			return true
	return false


func test_connect_form_needs_the_upgrade_and_starts_as_the_classic_screen() -> void:
	_ensure_owned("HUD_IRC-Client")
	assert_str(desk.bot("ui open irc")).starts_with("irc|")
	desk.bot("ui app irc refresh")
	var s: Dictionary = desk.client.result("irc.state")
	var st := _state()
	assert_str(st["installed"]).is_equal("1")
	assert_str(st["connected"]).is_equal("0")
	assert_str(st["button"]).is_equal("Connect")
	assert_str(st["post_enabled"]).is_equal("0")
	assert_str(st["nick"]).is_equal(str(s["nick"]))
	assert_str(desk.bot("ui app irc say hi")).starts_with("error: post disabled")
	assert_str(desk.bot("ui theme check")).contains("violations=0")
	desk.bot("ui wm close irc")


func test_chat_through_a_loopback_server() -> void:
	_ensure_owned("HUD_IRC-Client")
	_listen()
	assert_int(port).is_greater(0)
	desk.bot("ui open irc")
	desk.bot("ui app irc server 127.0.0.1")
	desk.bot("ui app irc port %d" % port)
	desk.bot("ui app irc channel %s" % CHANNEL)
	desk.bot("ui app irc nick %s" % NICK)
	var c: String = desk.bot("ui app irc connect")
	assert_str(c).contains("code=\n")
	assert_str(_state()["connected"]).is_equal("1")
	assert_str(_state()["button"]).is_equal("Disconnect")
	# the server's names list and greeting reach the app's lists
	var joined: bool = await _until(func() -> bool:
		return desk.bot("ui app irc users").contains("@gdop") and desk.bot("ui app irc lines").contains("<gdalice> hello from the test server"))
	assert_bool(joined).override_failure_message("users: %s lines: %s got: %s" % [desk.bot("ui app irc users"), desk.bot("ui app irc lines"), got]).is_true()
	assert_bool(_got("NICK " + NICK)).is_true()
	# Post: the line goes to the server as a PRIVMSG to the channel
	assert_str(desk.bot("ui app irc say hello from the agent")).contains("code=\n")
	var sent: bool = await _until(func() -> bool: return _got("PRIVMSG %s :hello from the agent" % CHANNEL))
	assert_bool(sent).override_failure_message(str(got)).is_true()
	assert_str(desk.bot("ui app irc server elsewhere")).starts_with("error: disconnect first")
	# Disconnect sends QUIT
	assert_str(desk.bot("ui app irc disconnect")).contains("code=\n")
	var quit: bool = await _until(func() -> bool: return _got("QUIT"))
	assert_bool(quit).is_true()
	assert_str(_state()["connected"]).is_equal("0")
	assert_str(_state()["users"]).is_equal("0")
	desk.bot("ui wm close irc")
