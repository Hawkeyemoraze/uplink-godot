extends "res://scripts/playtests/story.gd"
## ReImagined (Godot front end): the Revelation plot as an agent who joins ARC, through the native
## apps only (story.gd plays it with no side and has the shared act 1 and plot helpers):
##   act 1  as story.gd (news, Agent Hol's warning, poking at ARC's systems);
##   act 2  open ARC's "An offer you can't refuse" in Mail, press Reply, write the answer and Send.
##          ARC answers ("Welcome to ARC"), the plot moves to scene 2.2, with 10000c, Revelation in gateway memory and the Maiden
##          Flight special mission in Missions;
##   Maiden Flight: read the target in Missions (Arunmor Internal Services System), find it on
##          InterNIC in the Browser (filter, add to links, plus bounce servers for a long route), buy
##          Password_Breaker, HUD_ConnectionAnalysis and the level-5 bypassers in the Uplink app, start
##          copying Revelation out of gateway memory in Tools, connect, bypass the monitor, proxy and
##          firewall in the Analyser app, crack the admin login, Upload Revelation onto their file server,
##          run it from Admin > Console ("cd usr", "run revelation"), hand the mission in from Missions.
##          The plot records the infection, ARC pays, playerloyalty -1 and the plot moves to 2.4.
##   acts 3-5: the days pass; ARC's act 4 jobs (Darwin, Save it for the Jury, Shiny Hammer) arrive in
##          Missions and lapse; act 5 brings Grand Tour, the final Revelation and its tracker; the plot runs
##          to its ending (Federal Agents bust ARC 15 game minutes after the launch, or the outbreak runs
##          away first): the game is over and the Godot build is back on the start screen.
## Setup by cheat (RI_CHEATS=1), not under test: `ratingmax` and `skipday` (plot dates), as story.gd,
## and `credits100k` for the tools (the money a run of contracts would earn).
## Progress is read from what the plot records (`plot describe`: act, scene, playerloyalty) and
## checked against what the apps show.
##
## Run: godot --path godot/project -- --playtest=story_arc (tools/ci/godot-linux.sh).

const ARC_MAIL := "internal@ARC.net"


func _init(main_node: Node) -> void:
	super(main_node)
	HANDLE = "storyarc"


func run() -> int:
	await frames(30)
	step = "desktop"
	close_classic()
	if not await register(0):
		return finish("story_arc")
	step = "setup"
	cheat("ratingmax")
	ui("open uplink")
	ui("open mail")
	if await act1() and await join_arc() and await maiden_flight():
		await arc_endgame()
	print("story_arc: scenes run: " + " ".join(scenes))
	return finish("story_arc")


func balance() -> int:
	return int(str(main.client.result("game.state").get("balance", 0)))


func owns(title: String) -> bool:
	for it: Dictionary in main.client.result("software.list").get("items", []):
		if str(it.get("title", "")) == title:
			return true
	return false


## Act 2 scene 1: reply to ARC's offer from the Mail app.
func join_arc() -> bool:
	step = "act 2 join ARC"
	if not check(await days_until(func() -> bool: return reached(2, 1), 15), "the plot reached act 2 scene 1", scene_id()):
		return false
	var rows := {}
	await wait_for(func() -> bool:
		rows["r"] = mail_row("An offer you can't refuse")
		return rows["r"] >= 0, 120)
	var row: int = rows["r"]
	if not check(row >= 0, "ARC's offer is in Mail", ui("mail")):
		return false
	var text := ui("mail open %d" % row)
	check(text.contains(ARC_MAIL), "the offer reads in Mail and names %s" % ARC_MAIL, text)

	var before := balance()
	var st := parse(ui("app mail reply"))
	if not check(st.get("composing", "") == "1" and st.get("to", "").to_lower() == ARC_MAIL.to_lower(), "Reply opens a mail to ARC", str(st)):
		return false
	ui("app mail body I accept your offer.")
	st = parse(ui("app mail send"))
	if not check(st.get("composing", "") == "0" and st.get("code", "x") == "", "Send delivered the reply", str(st)):
		return false
	check(st.get("status", "").contains("in reply"), "the status line says ARC answered", str(st))

	# the side is only sealed (playerloyalty -1) when Maiden Flight is handed in; accepting moves the
	# plot on to scene 2.2 (the test run) at once
	check(reached(2, 2), "the plot moved on to act 2 scene 2 (ARC's test run)", scene_id())
	var welcome := mail_row("Welcome to ARC")
	if check(welcome >= 0, "\"Welcome to ARC\" is in Mail", ui("mail")):
		check(ui("mail open %d" % welcome).contains("Revelation"), "the welcome mail reads in Mail", "")
	check(balance() >= before + 10000, "ARC paid the 10000c expenses (balance %d -> %d)" % [before, balance()])
	check(owns("Revelation"), "Revelation is in gateway memory (Mail's attachment list offers it too)",
			str(main.client.result("software.list").get("items", [])))
	var listed := await wait_for(func() -> bool: return missions_text().to_lower().contains("revelation") or missions_text().to_lower().contains("maiden"), 120)
	return check(listed, "Maiden Flight is in the Missions app", missions_text())


## Maiden Flight as far as the apps go: read the target, find it on InterNIC, connect, reach its login.
func maiden_flight() -> bool:
	step = "maiden flight"
	var listing := missions_text()
	var row := row_with(listing, "revelation", 0)
	if row < 0:
		row = row_with(listing, "maiden", 0)
	var details := ui("missions open %d" % row)
	if not check(details.contains("Arunmor Internal Services System"), "the Missions app names the target", details):
		return false

	# InterNIC lists every public computer: filter for Arunmor and add the target to the links
	ui("app connection refresh")
	var internic := link_ip("InterNIC")
	if not check(internic != "", "InterNIC is in the links", ui("app connection links")):
		return false
	if not await route_to(internic, []):
		return false
	ui("open browser")
	var ok := await wait_for(func() -> bool:
		ui("app browser refresh")
		var bs := parse(ui("app browser state"))
		if bs.get("kind", "") == "message" and bs.get("continue_shown", "") == "1":
			ui("app browser continue")
		elif bs.get("kind", "") == "menu":
			var opt := row_with(ui("app browser rows"), "browse", 0)
			if opt >= 0:
				ui("app browser open %d" % opt)
		return parse(ui("app browser state")).get("kind", "") == "links", 300)
	if not check(ok, "the Browser shows InterNIC's links screen", ui("app browser state") + ui("app browser rows")):
		return false
	# more bounce servers make a longer route: the trace Firewall_Disable sets off takes longer to arrive
	var ipre0 := RegEx.create_from_string("(\\d+\\.\\d+\\.\\d+\\.\\d+)")
	var added := 0
	var known := str(main.client.result("links.list"))
	for line in ui("app browser rows").split("\n", false):
		var m0 := ipre0.search(line)
		if m0 != null and added < 14 and not line.contains("Arunmor") and not known.contains("\"%s\"" % m0.get_string(1)):
			if ui("app browser link " + m0.get_string(1)).find("error") < 0:
				added += 1
	print("info  [maiden flight] added %d bounce servers from InterNIC" % added)
	ui("app browser filter Arunmor")
	var rows := ui("app browser rows")
	# the mission says "System"; the computer is called "Arunmor Internal Services Machine" (as in
	# the classic game)
	var target := ""
	var ipre := RegEx.create_from_string("(\\d+\\.\\d+\\.\\d+\\.\\d+)")
	for line in rows.split("\n", false):
		var m := ipre.search(line)
		if line.contains("Arunmor Internal Services") and m != null:
			target = m.get_string(1)
	if not check(target != "", "InterNIC lists the Arunmor Internal Services Machine", rows):
		return false
	var st := ui("app browser link " + target)
	ui("app connection refresh")
	if not check(link_ip("Arunmor Internal Services") == target, "added it to the links", st):
		return false

	step = "maiden flight: tools"
	# setup, not under test (like ratingmax): the money a run of contracts would have earned, for the
	# quiet way past Arunmor's level-5 security (the HUD analyser and three bypassers)
	cheat("credits100k")
	for want in [["Password_Breaker", ""], ["HUD_ConnectionAnalysis", ""], ["Firewall_Bypass", " 5"], ["Proxy_Bypass", " 5"], ["Monitor_Bypass", " 5"]]:
		if not owns(want[0]):
			ui("open uplink")
			ui("app uplink select software %s%s" % want)
			var bought := parse(ui("app uplink buy"))
			if not check(owns(want[0]) or str(main.client.result("analyser.state").get("installed", false)) == "true",
					"bought %s%s in the Uplink app" % want, str(bought)):
				return false
	# copying Revelation out of gateway memory takes a while and needs no connection: start it now, so
	# only the Upload itself happens on their system
	ui("open tools")
	ui("app tools refresh")
	var up := ui("app tools upload Revelation")
	if not check(up.contains("status=Copying Revelation"), "Tools started copying Revelation out of memory", up):
		return false
	step = "maiden flight"
	if not await route_to(target, [], 16):
		return false
	ui("open browser")
	var at_login := await wait_for(func() -> bool:
		ui("app browser refresh")
		var bs := parse(ui("app browser state"))
		if bs.get("kind", "") == "message" and bs.get("continue_shown", "") == "1":
			ui("app browser continue")
		return bs.get("kind", "") in ["userid", "password", "highsecurity"], 300)
	if not check(at_login, "the Browser shows the target's login", ui("app browser state")):
		return false
	# the quiet way in: the Analyser app shows their security systems; bypass each one (no alarm, and
	# Revelation spreads furthest when nothing runs)
	step = "maiden flight: bypass"
	ui("open analyser")
	ui("app analyser refresh")
	var systems := ui("app analyser systems")
	print("info  [maiden flight] analyser: " + systems.replace("\n", " | "))
	for line in systems.split("\n", false):
		var i := int(line.get_slice("|", 0))
		ui("app analyser select %d" % i)
		var by := parse(ui("app analyser bypass"))
		check(by.get("code", "x") == "", "the Analyser bypassed " + line.get_slice("|", 1), str(by))
	await frames(10)
	var left := 0
	for sys: Dictionary in main.client.result("analyser.state").get("systems", []):
		if sys.get("enabled", false) and not sys.get("bypassed", false):
			left += 1
	if not check(systems != "" and left == 0, "every security system is bypassed", str(main.client.result("analyser.state"))):
		return false

	# break in: Password_Breaker on the admin login (bought from the Uplink app before connecting)
	step = "maiden flight: break in"
	if not await crack_and_log_in("", 6000):
		return false
	var menu := ui("app browser rows")
	print("info  [maiden flight] menu: " + menu.replace("\n", " | "))

	# copy Revelation from gateway memory into their memory banks: file server + Tools' upload
	step = "maiden flight: upload"
	var opt := row_with(menu, "file", 0)
	if not check(opt >= 0, "the menu has a file server", menu):
		return false
	var fs := parse(ui("app browser open %d" % opt))
	if not check(fs.get("kind", "") == "fileserver", "opened the file server", str(fs)):
		return false
	var copied := await wait_for(func() -> bool:
		ui("app tools refresh")
		return parse(ui("app tools state")).get("deliver_enabled", "") == "1", 3000)
	if not check(copied, "the upload is ready to deliver", ui("app tools state") + ui("app tools tasks")):
		return false
	var dl := parse(ui("app tools deliver"))
	if not check(dl.get("code", "x") == "", "delivered Revelation onto their file server", str(dl)):
		return false
	ui("app browser refresh")
	check(ui("app browser rows").contains("Revelation"), "their file server lists Revelation", ui("app browser rows"))

	# run it from their command prompt
	step = "maiden flight: run"
	to_main_menu()
	if not open_admin(ui("app browser rows"), "console"):
		return false
	var out := ""
	for line in ["cd usr", "dir"]:
		ui("app browser type " + line)
		await wait_for(func() -> bool:
			ui("app browser read")
			return parse(ui("app browser state")).get("console_busy", "1") == "0", 600)
	out = ui("app browser output")
	check(out.to_lower().contains("revelation"), "the console lists Revelation in usr", out)
	print("info  [maiden flight] before run: %s %s" % [str(main.client.result("connection.state").get("trace", {})), str(main.client.result("trace.state")).left(300)])
	var uses := int(str(plot().get("numuses_revelation", "0")))
	ui("app browser type run revelation")
	# Revelation takes the target down and drops the connection (the classic game does the same)
	var ran := await wait_for(func() -> bool: return int(str(plot().get("numuses_revelation", "0"))) > uses, 600)
	check(ran, "the console ran Revelation", out + ui("app browser state"))
	print("info  [maiden flight] after run: %s" % str(plot()))
	ui("app connection disconnect")

	# hand it in: Missions app's Complete sends the report to ARC
	step = "maiden flight: hand in"
	row = row_with(missions_text(), "revelation", 0)
	if row < 0:
		row = row_with(missions_text(), "maiden", 0)
	ui("missions open %d" % row)
	var done := parse(ui("app missions complete"))
	print("info  [maiden flight] complete: " + str(done) + " plot: " + scene_id())
	var sealed := await wait_for(func() -> bool: return int(str(plot().get("playerloyalty", 0))) == -1, 300)
	check(sealed, "handing in Maiden Flight sealed the agent's side with ARC (playerloyalty -1)", str(plot()) + " " + str(done))
	var thanked := await wait_for(func() -> bool: return mail_row("Congratulations") >= 0, 300)
	check(thanked, "ARC's \"Congratulations\" is in Mail", ui("mail"))
	return sealed


## Back to the computer's main menu (Back until the menu with an Admin option shows).
func to_main_menu() -> void:
	for i in 4:
		ui("app browser refresh")
		var st := parse(ui("app browser state"))
		if st.get("kind", "") == "menu" and row_with(ui("app browser rows"), "admin", 0) >= 0:
			return
		ui("app browser back")


## From the main menu: Admin, then the option whose caption contains `what` (on the admin menu, or
## Admin itself when it opens that screen). True when the Browser shows that screen.
func open_admin(menu: String, what: String) -> bool:
	var opt := row_with(menu, "admin", 0)
	if not check(opt >= 0, "the menu has Admin", menu):
		return false
	var st := parse(ui("app browser open %d" % opt))
	if st.get("kind", "") == "menu":
		var sub := ui("app browser rows")
		print("info  [%s] admin menu: %s" % [step, sub.replace("\n", " | ")])
		var o := row_with(sub, what, 0)
		if not check(o >= 0, "the admin menu has %s" % what, sub):
			return false
		st = parse(ui("app browser open %d" % o))
	return check(st.get("kind", "") == what or st.get("panel", "") == what, "opened %s" % what, str(st))


## State of the agent's running `title` task in tools.list ("" when none runs).
func _task_state(title: String) -> String:
	for t: Dictionary in main.client.result("tools.list").get("tasks", []):
		if str(t.get("title", t.get("name", ""))) == title:
			return str(t.get("state", ""))
	return ""


## Acts 3-5 as ARC's agent: the days pass (news of the test run, Faith), ARC's act 4 jobs arrive in
## Missions (this agent lets them lapse: the plot has another agent do them), then act 5 brings Grand
## Tour with the final Revelation and its tracker by mail. The agent releases it once more and the plot
## runs to an ending: the uncontrolled outbreak (ARC wins) or Federal Agents busting ARC. Either one ends
## the game, and the Godot build must show it.
func arc_endgame() -> bool:
	step = "acts 3-4 ARC"
	if not check(await days_until(func() -> bool: return reached(4, 1), 40), "the plot reached act 4", scene_id()):
		return false
	var jobs := {}
	var at5 := await days_until(func() -> bool:
		for line in missions_text().split("\n", false):
			if line.get_slice("|", 2) == "ARC":
				jobs[line.get_slice("|", 4)] = true
		return reached(5, 2), 40)
	print("info  [acts 3-4 ARC] ARC's jobs seen in Missions: %s" % str(jobs.keys()))
	check(jobs.size() >= 3, "ARC's act 4 jobs (Darwin, Save it for the Jury, Shiny Hammer) reached the Missions app", str(jobs.keys()))
	if not check(at5, "the plot reached act 5 scene 2 (the launch)", scene_id()):
		return false

	step = "act 5 Grand Tour"
	speed(1)
	var listed := await wait_for(func() -> bool: return missions_text().to_lower().contains("grand") or missions_text().to_lower().contains("revelation"), 300)
	check(listed, "Grand Tour is in the Missions app", missions_text())
	check(mail_row("Revelation Tracker") >= 0, "ARC's \"Revelation Tracker\" mail is in Mail", ui("mail"))
	check(owns("Revelation_Tracker"), "Revelation_Tracker is in gateway memory", str(main.client.result("software.list").get("items", [])).left(400))
	print("info  [act 5] plot at launch: " + str(plot()))

	# the ending: ARC busted 15 game minutes after the launch, or the outbreak runs away first
	step = "ending"
	speed(2)        # not connected: fast is safe (megafast skips days)
	var last := {}
	var over := await wait_for(func() -> bool:
		var p := plot()
		if not p.is_empty():
			last["p"] = p
			last["status"] = ui("status")
			var sid := "%s.%s" % [p.get("act", "?"), p.get("scene", "?")]
			if scenes[-1] != sid:
				scenes.append(sid)
		return p.get("revelation_arcbusted", "0") != "0" or p.get("revelation_releaseuncontrolled", "0") != "0" \
				or ui("start state").contains("shown=1"), 60 * 60 * 25)
	var p: Dictionary = last.get("p", {})
	print("info  [ending] last plot: %s | status: %s | start: %s" % [str(p), str(last.get("status", "")).replace("\n", " "), ui("start state").replace("\n", " | ")])
	print("info  [ending] scenes: " + " ".join(scenes) + " now " + scene_id())
	if not check(over, "the plot reached an ending (ARC busted or uncontrolled release)", str(p)):
		return false
	var shown := await wait_for(func() -> bool: return ui("start state").contains("shown=1"), 600)
	return check(shown, "the game ended and the Godot build shows it (start screen back)", ui("start state") + ui("status"))
