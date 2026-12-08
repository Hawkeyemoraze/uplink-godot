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

	step = "maiden flight: tools"
	for want in [["Password_Breaker", ""], ["Firewall_Disable", " 5"]]:
		if not owns(want[0]):
			ui("open uplink")
			ui("app uplink select software %s%s" % want)
			var bought := parse(ui("app uplink buy"))
			if not check(owns(want[0]), "bought %s%s in the Uplink app" % want, str(bought)):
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
	print("info  [maiden flight] analyser: " + ui("app analyser state").replace("\n", " | ") + ui("cmd analyser.state").left(600))

	# break in: Password_Breaker on the admin login (bought from the Uplink app before connecting)
	step = "maiden flight: break in"
	if not await crack_and_log_in("", 6000):
		return false
	var menu := ui("app browser rows")
	print("info  [maiden flight] menu: " + menu.replace("\n", " | "))

	# their firewall blocks uploads and their proxy blocks the Security screen's switches (as in the classic
	# game), so take the firewall down with Firewall_Disable from the Tools app (the owner notices: be quick)
	step = "maiden flight: firewall"
	ui("open tools")
	ui("app tools refresh")
	ui("app tools select Firewall_Disable")
	var fw := parse(ui("app tools run"))
	if not check(fw.get("code", "x") == "", "Tools started Firewall_Disable", str(fw)):
		return false
	var down := await wait_for(func() -> bool: return _task_state("Firewall_Disable") in ["finished", "failed", ""], 7200)
	if not check(down and _task_state("Firewall_Disable") != "failed", "Firewall_Disable switched their firewall off", str(main.client.result("tools.list"))):
		return false

	# copy Revelation from gateway memory into their memory banks: file server + Tools' upload
	step = "maiden flight: upload"
	var opt := row_with(menu, "file", 0)
	if not check(opt >= 0, "the menu has a file server", menu):
		return false
	var fs := parse(ui("app browser open %d" % opt))
	if not check(fs.get("kind", "") == "fileserver", "opened the file server", str(fs)):
		return false
	ui("open tools")
	ui("app tools refresh")
	var up := ui("app tools upload Revelation")
	if not check(up.contains("status=Copying Revelation"), "Tools started copying Revelation up", up):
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
	for line in ["cd usr", "dir", "run revelation"]:
		ui("app browser type " + line)
		await wait_for(func() -> bool:
			ui("app browser read")
			return parse(ui("app browser state")).get("console_busy", "1") == "0", 600)
	var out := ui("app browser output")
	check(out.to_lower().contains("revelation"), "the console ran Revelation", out)
	await wait_for(func() -> bool: return false, 120)    # Revelation spreads over a couple of seconds
	print("info  [maiden flight] console: " + out.right(400).replace("\n", " | "))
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
	check(mail_row("Congratulations") >= 0, "ARC's \"Congratulations\" is in Mail", ui("mail"))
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
