extends "res://scripts/playtests/base.gd"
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

func _init(main_node: Node) -> void:
	super(main_node)
	HANDLE = "playthrough"


func run() -> int:
	await frames(30)
	step = "desktop"
	close_classic()
	check(parse(ui("start state")).get("shown", "") == "1", "the start screen is up", ui("start state"))

	if await register(1) and await contract_route() and await contract_practice() \
			and await contract_finance() and await contract_real():
		step = "end"
		check(ui("mail").to_lower().contains("day one complete"), "Uplink mailed that day one is complete", ui("mail"))
	speed(1)
	print("GODOT PLAYTHROUGH " + ("PASSED" if fails == 0 else "FAILED"))
	return fails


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
