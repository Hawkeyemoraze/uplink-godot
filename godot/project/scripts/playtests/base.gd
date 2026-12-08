extends RefCounted
## ReImagined (Godot front end): shared helpers for the bot playtests in this folder and for
## scripts/playthrough.gd. A playtest drives the game the way a player does, through the native
## apps (`ui ...` bot words that press the same buttons). Setup that is not the point of a test
## (credits, rating, days passing) may use `cheat <id>` (RI_CHEATS=1, docs/reimagined/CHEATS.md)
## or a command; say so in the test's header.
##
## A playtest is godot/project/scripts/playtests/<name>.gd that extends this file and defines
## `func run() -> int` (returns the fail count, prints "GODOT PLAYTEST <name> PASSED|FAILED" via
## finish()). Run: godot --path godot/project -- --playtest=<name>; tools/ci/godot-linux.sh runs
## every file here except base.gd.

var HANDLE := "playtest"
const PASSWORD := "bot"

var main: Node
var fails := 0
var step := ""


func _init(main_node: Node) -> void:
	main = main_node


func ui(line: String) -> String:
	return str(main.bot("ui " + line))


func check(ok: bool, what: String, detail: String = "") -> bool:
	print("%s  [%s] %s%s" % ["ok  " if ok else "FAIL", step, what, (": " + detail.strip_edges().replace("\n", " | ")) if detail != "" and not ok else ""])
	if not ok:
		fails += 1
	return ok


static func parse(text: String) -> Dictionary:
	var out := {}
	for line in text.split("\n", false):
		var kv := line.split("=", true, 1)
		if kv.size() == 2:
			out[kv[0]] = kv[1]
	return out


func frames(n: int) -> void:
	for i in n:
		await main.get_tree().process_frame


## Waits up to max_frames (as real time, 60 per second) for cond() to be true, checking every 1/6 s.
## Real time, not frames: headless frames are unthrottled and the story updates every 2 real seconds.
func wait_for(cond: Callable, max_frames: int) -> bool:
	for i in range(0, max_frames, 10):
		if cond.call():
			return true
		await main.get_tree().create_timer(10.0 / 60.0, true, false, true).timeout
	return cond.call()


func speed(n: int) -> void:
	ui("cmd game.speed {\"speed\":%d}" % n)


## The row of a "row|...|text" style listing whose line contains text, or -1.
static func row_with(listing: String, text: String, field := 0) -> int:
	var lines := listing.split("\n", false)
	for i in lines.size():
		if lines[i].to_lower().contains(text.to_lower()):
			return int(lines[i].get_slice("|", field)) if field >= 0 else i
	return -1


## ip of the first known link whose computer name contains name ("" if none).
func link_ip(name: String) -> String:
	for line in ui("app connection links " + name).split("\n", false):
		if line.contains("|"):
			return line.get_slice("|", 0)
	return ""


## Builds a route in the Connection app (disconnecting first, as the route is locked while
## connected) and connects. True when connected to target.
func route_to(target: String, relays: Array, hops := -1) -> bool:
	if parse(ui("app connection state")).get("connected", "0") == "1":
		ui("app connection disconnect")
		await frames(5)
	ui("app connection clear")
	for ip in relays:
		ui("app connection add " + str(ip))
	if hops >= 0:
		ui("app connection hops %d" % hops)
	ui("app connection target " + target)
	var st := parse(ui("app connection connect"))
	await frames(5)
	st = parse(ui("app connection state"))
	return check(st.get("connected", "") == "1" and st.get("ip", "") == target, "connected to %s (%s hops)" % [target, st.get("hops", "?")], str(st))


## Waits for `title` on the Uplink Contracts board, selects it, presses Accept and checks that
## it is in the Missions app. A story contract that follows on from the last one goes straight to
## Missions instead; then there is nothing to accept. `what` names the wait in the report.
func take_contract(title: String, what: String, max_frames := 900) -> bool:
	ui("open uplink")
	ui("app uplink tab contracts")
	var found := await wait_for(func() -> bool:
		ui("app uplink refresh")
		return ui("app uplink contracts").contains(title) or missions_text().contains(title), max_frames)
	if not check(found, what, ui("app uplink contracts") + " | missions: " + missions_text()):
		return false
	if missions_text().contains(title):
		return true
	var row := row_with(ui("app uplink contracts"), title, -1)
	var shown := ui("app uplink contract %d" % row)
	check(shown.contains(title.get_slice(": ", 1)), "the board shows the contract's description", shown)
	var st := parse(ui("app uplink accept"))
	if not check(st.get("code", "") == "ok", "accepted \"%s\"" % title, str(st)):
		return false
	var listed := await wait_for(func() -> bool: return missions_text().contains(title), 120)
	return check(listed, "\"%s\" is in the Missions app" % title, missions_text())


func missions_text() -> String:
	return ui("missions")



## Registers HANDLE on the start screen (opening=1 for the guided opening day, 0 for a plain start).
func register(opening := 0) -> bool:
	step = "register"
	var st := parse(ui("start new %s %s opening=%d" % [HANDLE, PASSWORD, opening]))
	if not check(st.get("code", "x") == "" and st.get("shown", "") == "0", "registered %s on the start screen" % HANDLE, str(st)):
		return false
	await frames(20)
	check(ui("status").contains("agent=" + HANDLE), "the menu bar shows the agent", ui("status"))
	return true


## Closes the classic and hardware windows, as a player of the Godot build would.
func close_classic() -> void:
	ui("wm close classic")
	ui("wm close hardware")
	check(not ui("wm list").contains("classic|"), "the classic gateway window is closed for the whole run", ui("wm list"))


## Runs a cheat (setup only). Needs RI_CHEATS=1; reports and returns false if refused.
func cheat(id: String) -> bool:
	var r := str(main.bot("cheat " + id))
	return check(not r.to_lower().begins_with("error") and not r.to_lower().contains("refused"), "setup: cheat " + id, r)


## Prints the result line and returns the fail count.
func finish(name: String) -> int:
	speed(1)
	print("GODOT PLAYTEST %s %s" % [name, "PASSED" if fails == 0 else "FAILED"])
	return fails


## Crack the login shown in the Browser (user "" = admin) and log in. Returns true at a menu.
func crack_and_log_in(user: String, max_frames: int) -> bool:
	ui("open browser")
	var on_login := await wait_for(func() -> bool:
		ui("app browser refresh")
		var bs := parse(ui("app browser state"))
		if bs.get("kind", "") == "message" and bs.get("continue_shown", "") == "1":
			check(ui("app browser message").strip_edges() != "", "the Browser shows the welcome message", ui("app browser message"))
			ui("app browser continue")   # a welcome screen before the login: press its Continue
			return false
		return bs.get("kind", "") == "userid" or bs.get("kind", "") == "password", 300)
	if not check(on_login, "the Browser shows the login screen", ui("app browser state")):
		return false
	var st := parse(ui("app browser crack " + user))
	if not check(st.get("cracking", "") == "1", "Crack started Password_Breaker", str(st)):
		return false
	var done := await wait_for(func() -> bool: return parse(ui("app browser state")).get("cracking", "1") == "0", max_frames)
	st = parse(ui("app browser state"))
	if not check(done and st.get("password", "") != "", "Password_Breaker found the password", str(st)):
		return false
	if st.get("kind", "") == "userid":
		st = parse(ui("app browser login %s %s" % [st["user"], st["password"]]))
	else:
		st = parse(ui("app browser login " + st["password"]))
	await frames(5)
	ui("app browser refresh")
	st = parse(ui("app browser state"))
	return check(st.get("kind", "") == "menu", "logged in with the cracked password", str(st))


## From a menu, open the file server and copy `title` home with File_Copier.
func copy_home(title: String) -> bool:
	var rows := ui("app browser rows")
	var opt := row_with(rows, "file", 0)
	if not check(opt >= 0, "the menu has a file server", rows):
		return false
	var st := parse(ui("app browser open %d" % opt))
	if not check(st.get("kind", "") == "fileserver", "opened the file server", str(st)):
		return false
	ui("open tools")
	ui("app tools refresh")
	ui("app tools select File_Copier")
	var targets := ui("app tools targets")
	var row := row_with(targets, title, -1)
	if not check(row >= 0, "%s is on the file server" % title, targets):
		return false
	ui("app tools target %d" % row)
	var before := int(parse(ui("app tools state")).get("delivered", "0"))
	st = parse(ui("app tools run"))
	if not check(st.get("code", "x") == "", "File_Copier started on " + title, str(st)):
		return false
	# normal speed: fast speeds skip the clock ahead to the next scheduled event, days at a time,
	# and the connection does not survive that
	return await tools_delivered(before, "delivered %s into gateway memory" % title)


## Waits for Tools to deliver a finished copy (it does so by itself; press Deliver if it could not).
func tools_delivered(before: int, what: String) -> bool:
	var ready := await wait_for(func() -> bool:
		ui("app tools refresh")
		var s := parse(ui("app tools state"))
		return int(s.get("delivered", "0")) > before or s.get("deliver_enabled", "") == "1", 3000)
	if not check(ready, "the copy finished", ui("app tools state") + ui("app tools tasks") + ui("cmd tools.list") + ui("cmd game.state")):
		return false
	var st := parse(ui("app tools state"))
	if int(st.get("delivered", "0")) <= before:
		st = parse(ui("app tools deliver"))
	return check(int(st.get("delivered", "0")) > before, what, str(st))


