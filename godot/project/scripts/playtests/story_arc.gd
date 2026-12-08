extends "res://scripts/playtests/story.gd"
## ReImagined (Godot front end): the Revelation plot as an agent who joins ARC, through the native
## apps only (story.gd plays it with no side and has the shared act 1 and plot helpers):
##   act 1  as story.gd (news, Agent Hol's warning, poking at ARC's systems);
##   act 2  open ARC's "An offer you can't refuse" in Mail, press Reply, write the answer and Send.
##          ARC answers ("Welcome to ARC"), the plot moves to scene 2.2, with 10000c, Revelation in gateway memory and the Maiden
##          Flight special mission in Missions;
##   Maiden Flight: read the target in Missions (Arunmor Internal Services System), find it on
##          InterNIC in the Browser (filter, add to links), connect through the Connection app and
##          reach its login screen.
## The rest of Maiden Flight is not playable in the Godot build yet; BLOCKER lines name each gap
## (security bypass, copying Revelation onto the target from the Tools app, the command prompt
## screen that runs it).
##
## Setup by cheat (RI_CHEATS=1), not under test: `ratingmax` and `skipday` (plot dates), as story.gd.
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
	if await act1() and await join_arc():
		await maiden_flight()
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

	if not await route_to(target, [], 16):
		return false
	ui("open browser")
	var at_login := await wait_for(func() -> bool:
		ui("app browser refresh")
		var bs := parse(ui("app browser state"))
		if bs.get("kind", "") == "message" and bs.get("continue_shown", "") == "1":
			ui("app browser continue")
		return bs.get("kind", "") in ["userid", "password", "highsecurity"], 300)
	check(at_login, "the Browser shows the target's login", ui("app browser state"))
	ui("app connection disconnect")
	print("BLOCKER  [maiden flight] the rest is not playable in the Godot build: no app view of the target's security systems to bypass or disable (analyser.*), no Tools control to copy Revelation from gateway memory onto the target (tool.deliver {file} exists), and no command prompt screen (console) to run it")
	return true
