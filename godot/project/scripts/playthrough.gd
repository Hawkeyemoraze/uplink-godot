extends RefCounted
## ReImagined (Godot front end): the bot playthrough. It plays the start of the game the way a
## player does in the Godot build, through the native apps only, with the classic gateway window
## closed: register on the start screen with the guided opening day, then the four C6 opening
## contracts (docs/reimagined/OPENING.md):
##   1. read and accept "Day one: a quiet connection" on the Contracts board (Uplink services),
##      then connect through Relay Alpha and Relay Beta to the Training Range Gate (Connection app);
##   2. crack the gate's login with Password_Breaker (Browser: Crack, bought in Uplink services),
##      log in, open the file server and copy "Training note" home (Tools: File_Copier, Deliver);
##   3. open a second account at the bank and move money into it (Finance app);
##   4. the real job: read the target in the Missions app, connect through bounces, crack, copy
##      "Day one client list" home. Buying Password_Breaker in step 2 is the required upgrade.
## Every step goes through `ui ...` bot words, which press the same buttons a player does. Only the
## game speed is set by command (to compress game time). Mail and Missions are checked on the way.
##
## Run: godot --path godot/project -- --playthrough   (tools/ci/godot-linux.sh runs it in CI).
## Prints "ok"/"FAIL" lines and "GODOT PLAYTHROUGH PASSED|FAILED"; main.gd quits with 0 or 1.

const HANDLE := "playthrough"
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


func run() -> int:
	await frames(30)
	step = "desktop"
	ui("wm close classic")
	ui("wm close hardware")
	check(not ui("wm list").contains("classic|"), "the classic gateway window is closed for the whole run", ui("wm list"))
	check(parse(ui("start state")).get("shown", "") == "1", "the start screen is up", ui("start state"))

	if await register() and await contract_route() and await contract_practice() \
			and await contract_finance() and await contract_real():
		step = "end"
		check(ui("mail").to_lower().contains("day one complete"), "Uplink mailed that day one is complete", ui("mail"))
	speed(1)
	print("GODOT PLAYTHROUGH " + ("PASSED" if fails == 0 else "FAILED"))
	return fails


func register() -> bool:
	step = "register"
	var st := parse(ui("start new %s %s opening=1" % [HANDLE, PASSWORD]))
	if not check(st.get("code", "x") == "" and st.get("shown", "") == "0", "registered %s on the start screen" % HANDLE, str(st)):
		return false
	await frames(20)
	check(ui("status").contains("agent=" + HANDLE), "the menu bar shows the agent", ui("status"))
	return true


func contract_route() -> bool:
	step = "1 route"
	speed(3)
	var ok := await take_contract("Day one: a quiet connection", "the first opening contract is on the Contracts board", 3000)
	speed(1)
	if not ok:
		return false
	check(ui("mail").contains("Your first day"), "the welcome mail is in Mail", ui("mail"))

	ui("open connection")
	var ips := {}   # a lambda captures locals by value, so it fills a dictionary
	await wait_for(func() -> bool:
		ui("app connection refresh")
		ips["alpha"] = link_ip("Relay Alpha")
		ips["beta"] = link_ip("Relay Beta")
		ips["gate"] = link_ip("Training Range Gate")
		return ips["alpha"] != "" and ips["beta"] != "" and ips["gate"] != "", 600)
	var alpha: String = ips["alpha"]
	var beta: String = ips["beta"]
	var gate: String = ips["gate"]
	if not check(alpha != "" and beta != "" and gate != "", "the training systems are in the links", "%s %s %s" % [alpha, beta, gate]):
		return false
	if not await route_to(gate, [alpha, beta]):
		return false
	return await take_contract("Day one: keys and copies", "the route contract finished and the next one is on the board")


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
	st = parse(ui("app tools run"))
	if not check(st.get("code", "x") == "", "File_Copier started on " + title, str(st)):
		return false
	# normal speed: fast speeds skip the clock ahead to the next scheduled event, days at a time,
	# and the connection does not survive that
	var ready := await wait_for(func() -> bool:
		ui("app tools refresh")
		return parse(ui("app tools state")).get("deliver_enabled", "") == "1", 3000)
	if not check(ready, "the download finished", ui("app tools state") + ui("app tools tasks") + ui("cmd tools.list") + ui("cmd game.state")):
		return false
	st = parse(ui("app tools deliver"))
	return check(st.get("code", "x") == "", "delivered %s into gateway memory" % title, str(st))


func contract_practice() -> bool:
	step = "2 practice"
	# the cracker: bought in Uplink services (also the "first upgrade" the last contract asks for)
	ui("open uplink")
	var st := parse(ui("app uplink select software Password_Breaker"))
	if st.get("buy_enabled", "") == "1":
		st = parse(ui("app uplink buy"))
		check(st.get("code", "") == "ok", "bought Password_Breaker in Uplink services", str(st))
	if not await crack_and_log_in("trainee", 3000):
		return false
	if not await copy_home("Training note"):
		return false
	return await take_contract("Day one: moving money", "the practice contract finished and the finance one is on the board")


func contract_finance() -> bool:
	step = "3 finance"
	ui("app connection refresh")
	var bank := link_ip("Uplink International Bank")
	if not check(bank != "", "the bank is in the links"):
		return false
	if not await route_to(bank, []):
		return false
	var st: Dictionary
	ui("open finance")
	ui("app finance refresh")
	var accounts := ui("app finance accounts")
	var mine := row_with(accounts, bank, -1)
	if not check(mine >= 0, "the agent has an account at the bank", accounts):
		return false
	st = parse(ui("app finance open Savings " + PASSWORD))
	if not check(st.get("code", "x") == "", "opened a second account", str(st)):
		return false
	ui("app finance select %d" % mine)
	ui("app finance amount 100")
	st = parse(ui("app finance transfer"))
	if not check(st.get("code", "x") == "", "moved 100c into it", str(st)):
		return false
	return await take_contract("Day one: your first real job", "the finance contract finished and the real job is on the board")


func contract_real() -> bool:
	step = "4 real job"
	var row := row_with(missions_text(), "first real job", 0)
	var details := ui("missions open %d" % row)
	var re := RegEx.create_from_string("\\((\\d+\\.\\d+\\.\\d+\\.\\d+)\\)")
	var m := re.search(details)
	if not check(m != null, "the Missions app names the target's address", details):
		return false
	var ip := m.get_string(1)
	ui("app connection refresh")
	if not await route_to(ip, [], 16):   # every link as a bounce: the trace has a long way to go
		return false
	if not await crack_and_log_in("", 6000):
		return false
	if not await copy_home("Day one client list"):
		return false
	ui("app connection disconnect")
	var done := await wait_for(func() -> bool: return not missions_text().contains("first real job"), 600)
	return check(done, "the real job finished", missions_text())
