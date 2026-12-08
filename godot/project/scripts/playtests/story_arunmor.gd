extends "res://scripts/playtests/story_arc.gd"
## ReImagined (Godot front end): the Revelation plot as an agent who takes ARC's job and then
## defects to Arunmor, through the native apps only (story_arc.gd has the ARC half):
##   act 1  as story.gd (news, Agent Hol's warning, poking at ARC's systems);
##   act 2  reply to ARC's offer from Mail (story_arc.gd: Revelation lands in gateway memory);
##          Arunmor's "Counter offer from a friend" arrives a few game minutes later. Open it in
##          Mail, press Reply, pick Revelation in the attachment list and Send: Arunmor answers
##          ("Your recent submission") with the 15000c reward and the agent now works for them
##          (playerloyalty 1, scene 2.4);
##   act 3  ARC's "Warning" mail and the "Arunmor Security scare" news (the betrayal branch);
##          Maiden Flight leaves the Missions app;
##   act 4  Arunmor's special missions (Tracer, Take me to your leader, ARC Infiltration) are given
##          to this agent directly and show in the Missions app, not on the Contracts board.
##
## Setup by cheat (RI_CHEATS=1), not under test: `ratingmax` and `skipday` (plot dates), as story.gd.
## Progress is read from what the plot records (`plot describe`: act, scene, playerloyalty) and
## checked against what the apps show.
##
## Run: godot --path godot/project -- --playtest=story_arunmor (tools/ci/godot-linux.sh).

const ARUNMOR_MAIL := "internal@Arunmor.net"
const BACKFIRE_REWARD := 15000   # PAYMENT_SPECIALMISSION_BACKFIRE, named in the counter offer


func _init(main_node: Node) -> void:
	super(main_node)
	HANDLE = "storyarunmor"


func run() -> int:
	await frames(30)
	step = "desktop"
	close_classic()
	if not await register(0):
		return finish("story_arunmor")
	step = "setup"
	cheat("ratingmax")
	ui("open uplink")
	ui("open mail")
	if await act1() and await join_arc() and await defect():
		if await betrayal_known():
			await arunmor_missions()
	print("story_arunmor: scenes run: " + " ".join(scenes))
	return finish("story_arunmor")


func loyalty() -> String:
	return str(plot().get("playerloyalty", ""))


## Act 2 scene 3: answer Arunmor's counter offer from Mail with Revelation attached.
func defect() -> bool:
	step = "act 2 defect to Arunmor"
	# scene 2.3 runs two game minutes after ARC's welcome; a fast clock jumps to it
	speed(3)
	var rows := {}
	await wait_for(func() -> bool:
		rows["r"] = mail_row("Counter offer from a friend")
		return rows["r"] >= 0, 1200)
	speed(1)
	var row: int = rows["r"]
	if not check(row >= 0, "Arunmor's \"Counter offer from a friend\" is in Mail", ui("mail")):
		return false
	var text := ui("mail open %d" % row)
	check(text.contains(ARUNMOR_MAIL) and text.contains("ARC data attached"), "the counter offer reads in Mail and asks for the ARC data", text)

	var before := balance()
	var st := parse(ui("app mail reply"))
	if not check(st.get("composing", "") == "1" and st.get("to", "").to_lower() == ARUNMOR_MAIL.to_lower()
			and st.get("subject", "").begins_with("Re: "), "Reply opens a mail to Arunmor", str(st)):
		return false
	ui("app mail body Here is what ARC sent me.")
	# the attachment list offers the agent's gateway files; Revelation is the one ARC sent
	st = parse(ui("app mail attach Revelation"))
	if not check(st.get("attach", "") == "Revelation", "Revelation is picked in the attachment list", str(st)):
		return false
	st = parse(ui("app mail send"))
	if not check(st.get("composing", "") == "0" and st.get("code", "x") == "", "Send delivered the reply with Revelation", str(st)):
		return false
	check(st.get("status", "").contains("in reply"), "the status line says Arunmor answered", str(st))

	check(loyalty() == "1", "the agent now works for Arunmor (playerloyalty 1)", str(plot()))
	check(reached(2, 4), "the plot moved on to act 2 scene 4", scene_id())
	var thanks := mail_row("Your recent submission")
	if check(thanks >= 0, "\"Your recent submission\" from Arunmor is in Mail", ui("mail")):
		var reply := ui("mail open %d" % thanks)
		check(reply.contains(ARUNMOR_MAIL) and reply.contains("work for us"), "Arunmor's answer reads in Mail", reply)
	check(balance() >= before + BACKFIRE_REWARD, "Arunmor paid the %dc reward (balance %d -> %d)" % [BACKFIRE_REWARD, before, balance()])
	return true


## Act 3 scene 1, betrayal branch: ARC's warning, the security scare, Maiden Flight withdrawn.
func betrayal_known() -> bool:
	step = "act 3 betrayal"
	if not check(await days_until(func() -> bool: return reached(3, 1), 5), "the plot reached act 3 scene 1", scene_id()):
		return false
	# rows read "row|index|from|subject|date"; story.gd's agent also has Hol's "Warning about ARC"
	var warned := {}
	await wait_for(func() -> bool:
		warned["r"] = row_with(ui("mail"), "|internal@ARC.net|Warning|", 0)
		return warned["r"] >= 0, 120)
	var row: int = warned["r"]
	if check(row >= 0, "ARC's \"Warning\" is in Mail", ui("mail")):
		check(ui("mail open %d" % row).contains("our new enemy"), "ARC's warning reads in Mail", "")
	# the betrayal branch's story is not in story.gd's NEWS list (that agent has no side): read the
	# News tab's listing for it directly
	var news := {}
	await days_until(func() -> bool:
		ui("app uplink refresh")
		news["t"] = ui("app uplink news")
		return str(news["t"]).contains("Arunmor Security scare"), 3)
	var row_news := row_with(str(news["t"]), "Arunmor Security scare", 0)
	if check(row_news >= 0, "the News tab lists \"Arunmor Security scare - a special report\"", str(news["t"])):
		check(ui("app uplink news %d" % row_news).contains("inside information"), "the security scare story reads in the News tab", "")
	check(not str(news["t"]).contains("The Arunmor virus outbreak"), "no virus outbreak story: Revelation never ran at Arunmor", str(news["t"]))
	var missions := missions_text().to_lower()
	check(not missions.contains("maiden") and not missions.contains("revelation"), "Maiden Flight left the Missions app", missions)
	return true


## Act 4 scenes 1-3: Arunmor hands this agent its special missions; the Missions app lists them.
func arunmor_missions() -> bool:
	step = "act 4 Arunmor missions"
	# Arunmor hands them out at scenes 4.1, 4.2 and 4.3, four days or more apart (4.7 and 4.8 run in
	# between, so the scene number alone does not say how far act 4 is)
	var want := ["covert installation of a Tracer", "CEO of a major company into custody", "amazing opportunity"]
	var all_listed := func() -> bool:
		var t := missions_text()
		for w: String in want:
			if not t.contains(w):
				return false
		return true
	if not check(await days_until(func() -> bool: return reached(4, 1), 40), "the plot reached act 4", scene_id()):
		return false
	var listed := await days_until(all_listed, 20)
	var listing := missions_text()
	check(listed, "Tracer, Take me to your leader and ARC Infiltration are in the Missions app", listing)
	var row := row_with(listing, "Tracer", 0)
	if row >= 0:
		var details := ui("missions open %d" % row)
		check(details.contains("Arunmor"), "the Missions app shows Tracer as Arunmor's", details)
	ui("app uplink refresh")
	check(not ui("app uplink contracts").contains("Tracer"), "Tracer is not on the Contracts board for an Arunmor agent", ui("app uplink contracts"))
	return true
