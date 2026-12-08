extends "res://scripts/playtests/base.gd"
## ReImagined (Godot front end): the Revelation plot (acts 1 to 6, data/plot/*.json) as a player of
## the Godot build sees it, through the native apps only, with the classic gateway window closed:
##   act 1  the ARC news in Uplink services (News tab), Agent Hol's "Warning about ARC" in Mail; the
##          link it carries is in the Connection app, and dialling ARC counts as poking around their
##          systems (the central mainframe itself refuses outside connections);
##   act 2  ARC's "An offer you can't refuse" in Mail. Joining a side means replying to it (or later
##          mailing internal@Arunmor.net with Revelation attached), and neither Mail nor any core
##          command can send a mail yet: see BLOCKER below. The agent stays without a side;
##   act 3  the Arunmor outbreak, Faith and the federal findings in the news;
##   act 4  Arunmor's Tracer special mission on the Contracts board, readable but not for the board's
##          Accept (the employer must be contacted by mail); the other agents' special missions in
##          the news;
##   acts 5-6  the Revelation launch, its outcome and the Andromeda epilogue in the news.
## Progress is read from what the plot records (core bot word `plot describe`: act, scene,
## playervisitsplotsites, playerloyalty) and checked against the mail and news the apps show.
##
## Setup by cheat (RI_CHEATS=1), not under test: `ratingmax` (so the act 4 special missions, minimum
## rating 10, are readable on the board) and `skipday` to reach the plot dates (act 6 ends about 115
## game days after the start). Everything else is `ui ...` words that press the apps' own buttons.
## Works in any world: the plot's people and computers are read from the apps, not assumed.
##
## Run: godot --path godot/project -- --playtest=story (tools/ci/godot-linux.sh, GODOT_PLAYTESTS=story).

const MAX_DAYS := 150

## Headlines each scene posts for an agent with no side, in story order (data/plot/act*.json).
## An entry with several headlines needs one of them (the launch either fails or breaks out).
const NEWS := [
	["1.2", ["Unusual hiring practices noticed by analysts"]],
	["1.3", ["High ranking Agent raises doubts over ARC"]],
	["1.4", ["Top Uplink Agent re-assures community"]],
	["1.5", ["Top agent working for ARC found dead"]],
	["1.8", ["Formal warning issued by Uplink Corporation"]],
	["2.2", ["Unknown virus outbreak at Arunmor"]],
	["3.1", ["The Arunmor virus outbreak - a special report"]],
	["3.2", ["Arunmor : we'll retaliate"]],
	["3.2", ["New Uplink service available"]],
	["3.3", ["Arunmor release details on Revelation"]],
	["3.4", ["Federal Agents release findings on ARC"]],
	["4.4", ["ARC Internal Services System attacked"]],
	["4.5", ["CEO of Andromeda Research Corporation arrested"]],
	["4.6", ["ARC Central Mainframe compromised"]],
	["4.10", ["Digital Life research stolen"]],
	["4.11", ["Arunmor Corporation in Financial Fraud"]],
	["4.12", ["Arunmor LAN system suffers crippling blow"]],
	["5.1", ["Revelation Launch due soon?"]],
	["5.3/5.4", ["Revelation Virus Release stopped in its path", "Revelation virus outbreak leaves systems crippled"]],
	["6.1", ["First press release from Andromeda Leader"]],
	["6.2", ["Leader of Andromeda jailed"]],
	["6.3", ["Revelation : A retrospective"]],
]

var seen := {}          # headline -> true once the News tab listed it
var scenes := []        # "A.S" in the order the plot ran them
var news_opened := {}   # act -> true once one of its stories was opened and read


func _init(main_node: Node) -> void:
	super(main_node)
	HANDLE = "story"


func run() -> int:
	await frames(30)
	step = "desktop"
	close_classic()
	if not await register(0):
		return finish("story")
	step = "setup"
	cheat("ratingmax")
	ui("open uplink")
	ui("open mail")

	if await act1() and await act2():
		await acts3to6()
	step = "end"
	for entry in NEWS:
		var found := false
		for h in entry[1]:
			found = found or seen.has(h)
		check(found, "scene %s: the News tab showed \"%s\"" % [entry[0], " / ".join(entry[1])])
	print("story: scenes run: " + " ".join(scenes))
	return finish("story")


# ---- plot state and days -----------------------------------------------------------------------

func plot() -> Dictionary:
	return parse(str(main.bot("plot describe")))


func scene_id() -> String:
	var p := plot()
	return "%s.%s" % [p.get("act", "?"), p.get("scene", "?")]


## One game day passes (setup cheat); then the News tab is read and the scene noted.
func next_day() -> void:
	main.bot("cheat skipday")
	await main.get_tree().create_timer(0.6, true, false, true).timeout
	look()


func look() -> void:
	var s := scene_id()
	if scenes.is_empty() or scenes[-1] != s:
		scenes.append(s)
	read_news()


## Reads the headlines the Uplink services News tab lists (newest 50), noting the plot's.
func read_news() -> void:
	ui("app uplink refresh")
	var listing := ui("app uplink news")
	for entry in NEWS:
		for h: String in entry[1]:
			if seen.has(h):
				continue
			var row := row_with(listing, h, 0)
			if row < 0:
				continue
			seen[h] = true
			var act := str(entry[0]).get_slice(".", 0)
			if not news_opened.has(act):
				# a player opens the story: the reading pane shows the headline and the text
				var text := ui("app uplink news %d" % row)
				news_opened[act] = true
				check(text.begins_with(h) and text.length() > h.length() + 40, "act %s: opened \"%s\" in the News tab" % [act, h], text)


## Skips days until cond() holds (checked after each day), at most max_days. True when it held.
func days_until(cond: Callable, max_days: int) -> bool:
	for i in max_days:
		if cond.call():
			return true
		await next_day()
	return cond.call()


func reached(act: int, scene: int) -> bool:
	var p := plot()
	return int(p.get("act", 0)) > act or (int(p.get("act", 0)) == act and int(p.get("scene", 0)) >= scene)


## Row of the first mail whose subject contains subject, -1 if none.
func mail_row(subject: String) -> int:
	return row_with(ui("mail"), subject, 0)


# ---- acts ---------------------------------------------------------------------------------------

func act1() -> bool:
	step = "act 1"
	look()
	if not check(await days_until(func() -> bool: return reached(1, 7), 40), "the plot reached act 1 scene 7 (the dead agent's mail)", scene_id()):
		return false
	var row := mail_row("Warning about ARC")
	if not check(row >= 0, "Mail lists \"Warning about ARC\"", ui("mail")):
		return false
	var text := ui("mail open %d" % row)
	check(text.contains("ARC cannot be trusted"), "the warning mail reads in Mail", text)

	# the mail carries a link to ARC: the Connection app lists it, and dialling it is enough for ARC
	# to notice the agent (the central mainframe only takes connections from ARC's own systems)
	ui("open connection")
	ui("app connection refresh")
	var arc := link_ip("ARC Central Mainframe")
	if not check(arc != "", "the Connection app lists the ARC computer the mail linked", ui("app connection links")):
		return false
	ui("app connection hops 2")
	ui("app connection target " + arc)
	var st := parse(ui("app connection connect"))
	await frames(5)
	if parse(ui("app connection state")).get("connected", "0") == "1":
		ui("app connection disconnect")
	check(plot().get("playervisitsplotsites", "") == "1", "the plot recorded the agent poking around ARC's systems", str(st))
	return true


func act2() -> bool:
	step = "act 2"
	if not check(await days_until(func() -> bool: return reached(2, 1), 15), "the plot reached act 2 scene 1", scene_id()):
		return false
	var row := -1
	var rows := {}
	await wait_for(func() -> bool:
		rows["r"] = mail_row("An offer you can't refuse")
		return rows["r"] >= 0, 120)
	row = rows["r"]
	if not check(row >= 0, "ARC's offer is in Mail", ui("mail")):
		return false
	var text := ui("mail open %d" % row)
	check(text.contains("internal@ARC.net") and text.to_lower().contains("reply to this email"), "the offer reads in Mail and asks for a reply", text)

	# BLOCKER: accepting is a reply to internal@ARC.net (plot replies.json, act 2 scene 1). Mail only
	# lists and reads; no core command sends a mail either (only mission.complete, for missions).
	var reply := ui("app mail reply %d" % row)
	print("BLOCKER  [act 2] no way to reply to ARC's offer (Mail: \"%s\"); joining ARC or Arunmor needs a mail to internal@ARC.net / internal@Arunmor.net" % reply.strip_edges())
	check(plot().get("playerloyalty", "") == "0", "the agent is still without a side", str(plot()))
	return true


func acts3to6() -> void:
	step = "acts 3-6"
	if not check(await days_until(func() -> bool: return reached(4, 1), 40), "the plot reached act 4 (special missions)", scene_id()):
		return
	await board_has_tracer()
	step = "acts 4-6"
	var done := await days_until(func() -> bool:
		var p := plot()
		return (p.get("act", "") == "6" and p.get("scene", "") == "3") or ui("start state").contains("shown=1"), MAX_DAYS)
	# a day more so the last story is on the board
	await next_day()
	var p := plot()
	check(done and p.get("act", "") == "6" and p.get("scene", "") == "3", "the plot ran to its end (act 6 scene 3)", str(p))
	check(ui("status").contains("agent=" + HANDLE), "the agent is still playing after the plot ended", ui("status") + ui("start state"))


## Act 4 scene 1: Arunmor posts Tracer on the Uplink board for an agent with no side. The board must
## list and show it (it once crashed the game: accept rating 99) without letting Accept take it.
func board_has_tracer() -> bool:
	ui("open uplink")
	ui("app uplink tab contracts")
	var found := await wait_for(func() -> bool:
		ui("app uplink refresh")
		return ui("app uplink contracts").contains("Tracer"), 300)
	var listing := ui("app uplink contracts")
	if not check(found, "Arunmor's Tracer mission is on the Contracts board", listing):
		return false
	var line := row_with(listing, "Tracer", -1)
	var fields := listing.split("\n", false)[line].split("|")
	check(fields[2] == "Arunmor" and fields[5] == "0", "the board lists it for Arunmor, not for Accept", fields[0])
	var shown := ui("app uplink contract %d" % line)
	check(shown.contains("Tracer") and shown.contains("Arunmor"), "the board shows the mission", shown)
	check(parse(ui("app uplink state")).get("accept_enabled", "") == "0", "Accept is disabled for it", ui("app uplink state"))
	return true
