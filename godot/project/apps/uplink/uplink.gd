extends VBoxContainer
## ReImagined (Godot front end): Uplink Internal Services: the contract board (BBS), the news
## board, agent rankings, and the software and hardware shops. Accepted missions are the Missions app.
## Talks to the game only through the CoreClient: missions.available / mission.accept, news.list, uplink.rankings, shop.list /
## shop.buy for software, hardware.list / hardware.buy for gateway parts (docs/reimagined/COMMANDS.md).
## The window is opened by the shell (shell/apps/apps.json id "uplink"); shell_ready() hands us
## the desktop. Bot: "ui app uplink <args>", see bot() below. The bot drives the same controls a
## player clicks (select a row, press Purchase), so a bot test covers the real path.

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null

var tabs: TabContainer
var bbs_list: ItemList
var bbs_details: Label
var bbs_accept: Button
var bbs_contact: Button       # talk to the employer: opens the Browser on Uplink Internal Services' board
var news_list: ItemList
var news_details: Label
var rank_list: ItemList
var rank_player: Label
var sw_list: ItemList
var sw_version: OptionButton
var sw_details: Label
var sw_buy: Button
var hw_list: ItemList
var hw_details: Label
var hw_buy: Button
var pending_label: Label
var status: Label
var balance_label: Label

var software: Array = []      # shop.list items
var hardware: Array = []      # hardware.list items
var pending: Array = []
var news: Array = []          # news.list items
var news_total := 0           # stories on the board (news.list count); the list shows the newest news_shown
var news_page := 50           # stories added per "Show older stories" press
var news_shown := 50
var news_older: Button
var news_count: Label
var contracts: Array = []     # missions.available items
var rankings := {}            # uplink.rankings result
var refreshes := 0


func _init() -> void:
	name = "UplinkApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var top := HBoxContainer.new()
	var title := Label.new()
	title.text = "Uplink Internal Services"
	title.theme_type_variation = "HeaderLabel"
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	top.add_child(title)
	balance_label = Label.new()
	balance_label.name = "Balance"
	balance_label.theme_type_variation = "DimLabel"
	top.add_child(balance_label)
	add_child(top)

	tabs = TabContainer.new()
	tabs.name = "Tabs"
	tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(tabs)

	# ---- contracts (the BBS) ----
	var bb := HBoxContainer.new()
	bb.name = "Contracts"
	bb.add_theme_constant_override("separation", Tokens.SPACE_M)
	bbs_list = ItemList.new()
	bbs_list.name = "ContractList"
	bbs_list.tooltip_text = "Contracts on the Uplink board"
	bbs_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bbs_list.size_flags_stretch_ratio = 1.4
	bbs_list.item_selected.connect(func(_i: int) -> void: _show_contract())
	bb.add_child(bbs_list)
	var bb_side := VBoxContainer.new()
	bb_side.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var bb_scroll := ScrollContainer.new()
	bb_scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	bb_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	bbs_details = Label.new()
	bbs_details.name = "ContractDetails"
	bbs_details.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	bbs_details.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bb_scroll.add_child(bbs_details)
	bb_side.add_child(bb_scroll)
	bbs_accept = Button.new()
	bbs_accept.name = "AcceptContract"
	bbs_accept.text = "Accept"
	bbs_accept.theme_type_variation = "AccentButton"
	bbs_accept.tooltip_text = "Take the selected contract (it moves to the Missions app)"
	bbs_accept.pressed.connect(_accept_contract)
	bb_side.add_child(bbs_accept)
	bbs_contact = Button.new()
	bbs_contact.name = "ContactEmployer"
	bbs_contact.text = "Contact employer"
	bbs_contact.tooltip_text = "Talk to the employer (ask questions, haggle) in the Browser, on Uplink Internal Services"
	bbs_contact.pressed.connect(_contact_contract)
	bb_side.add_child(bbs_contact)
	bb.add_child(bb_side)
	tabs.add_child(bb)

	# ---- news ----
	var nw := HBoxContainer.new()
	nw.name = "News"
	nw.add_theme_constant_override("separation", Tokens.SPACE_M)
	news_list = ItemList.new()
	news_list.name = "NewsList"
	news_list.tooltip_text = "Uplink news headlines, newest first"
	news_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	news_list.item_selected.connect(func(_i: int) -> void: _show_news())
	news_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	var news_side := VBoxContainer.new()
	news_side.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	news_side.add_child(news_list)
	var news_foot := HBoxContainer.new()
	news_count = Label.new()
	news_count.name = "NewsCount"
	news_count.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	news_count.add_theme_color_override("font_color", Tokens.c("text_dim"))
	news_foot.add_child(news_count)
	news_older = Button.new()
	news_older.name = "NewsOlder"
	news_older.text = "Show older stories"
	news_older.tooltip_text = "Older stories stay on the board: plot news from earlier days included"
	news_older.pressed.connect(show_older_news)
	news_foot.add_child(news_older)
	news_side.add_child(news_foot)
	nw.add_child(news_side)
	var news_scroll := ScrollContainer.new()
	news_scroll.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	news_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	news_details = Label.new()
	news_details.name = "NewsDetails"
	news_details.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	news_details.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	news_scroll.add_child(news_details)
	nw.add_child(news_scroll)
	tabs.add_child(nw)

	# ---- rankings ----
	var rk := VBoxContainer.new()
	rk.name = "Rankings"
	rank_list = ItemList.new()
	rank_list.name = "RankList"
	rank_list.tooltip_text = "Top agents by Uplink score"
	rank_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	rank_list.select_mode = ItemList.SELECT_SINGLE
	rk.add_child(rank_list)
	rank_player = Label.new()
	rank_player.name = "PlayerRank"
	rank_player.theme_type_variation = "DimLabel"
	rk.add_child(rank_player)
	tabs.add_child(rk)

	# ---- software ----
	var sw := HBoxContainer.new()
	sw.name = "Software"
	sw.add_theme_constant_override("separation", Tokens.SPACE_M)
	sw_list = ItemList.new()
	sw_list.name = "SoftwareList"
	sw_list.tooltip_text = "Software for sale"
	sw_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	sw_list.size_flags_stretch_ratio = 1.4
	sw_list.item_selected.connect(func(_i: int) -> void: _show_software())
	sw.add_child(sw_list)
	var sw_side := VBoxContainer.new()
	sw_side.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	sw_version = OptionButton.new()
	sw_version.name = "Version"
	sw_version.tooltip_text = "Version to buy"
	sw_version.item_selected.connect(func(_i: int) -> void: _show_software())
	sw_side.add_child(sw_version)
	sw_details = Label.new()
	sw_details.name = "SoftwareDetails"
	sw_details.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	sw_details.size_flags_vertical = Control.SIZE_EXPAND_FILL
	sw_side.add_child(sw_details)
	sw_buy = Button.new()
	sw_buy.name = "BuySoftware"
	sw_buy.text = "Purchase"
	sw_buy.pressed.connect(_buy_software)
	sw_side.add_child(sw_buy)
	sw.add_child(sw_side)
	tabs.add_child(sw)

	# ---- hardware ----
	var hw := HBoxContainer.new()
	hw.name = "Hardware"
	hw.add_theme_constant_override("separation", Tokens.SPACE_M)
	hw_list = ItemList.new()
	hw_list.name = "HardwareList"
	hw_list.tooltip_text = "Gateway hardware for sale"
	hw_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	hw_list.size_flags_stretch_ratio = 1.4
	hw_list.item_selected.connect(func(_i: int) -> void: _show_hardware())
	hw.add_child(hw_list)
	var hw_side := VBoxContainer.new()
	hw_side.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	hw_details = Label.new()
	hw_details.name = "HardwareDetails"
	hw_details.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hw_details.size_flags_vertical = Control.SIZE_EXPAND_FILL
	hw_side.add_child(hw_details)
	pending_label = Label.new()
	pending_label.name = "Pending"
	pending_label.theme_type_variation = "DimLabel"
	pending_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hw_side.add_child(pending_label)
	hw_buy = Button.new()
	hw_buy.name = "BuyHardware"
	hw_buy.text = "Purchase"
	hw_buy.pressed.connect(_buy_hardware)
	hw_side.add_child(hw_buy)
	hw.add_child(hw_side)
	tabs.add_child(hw)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(status)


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


func _exit_tree() -> void:
	if client != null and is_instance_valid(client) and client.event.is_connected(_on_event):
		client.event.disconnect(_on_event)


func _on_event(ev: Dictionary) -> void:
	match str(ev.get("type", "")):
		"shop.bought", "agent.transaction", "session.started", "agent.rating":
			refresh()
		"bbs.changed", "mission.added", "mission.removed", "world.day":
			_fill_contracts()
		"agent.balance":
			_show_balance()
			_show_software()
			_show_hardware()


## Re-reads both lists from the core, keeping the selection by title.
func refresh() -> void:
	refreshes += 1
	var sw_sel := _selected_title(sw_list)
	var hw_sel := _selected_title(hw_list)
	software = []
	hardware = []
	pending = []
	if client != null:
		software = _items(client.result("shop.list"))
		var hw: Dictionary = client.result("hardware.list")
		hardware = hw.get("items", [])
		pending = hw.get("pending", [])
	_fill_contracts()
	_fill_news()
	_fill_rankings()
	sw_list.clear()
	for item: Dictionary in software:
		var text := str(item["title"])
		if item.get("owned", false):
			text += "   (owned v%s)" % _ver(item.get("owned_version", 0)) if float(item.get("owned_version", 0)) > 0 else "   (owned)"
		sw_list.add_item(text)
		sw_list.set_item_metadata(sw_list.item_count - 1, str(item["title"]))
	hw_list.clear()
	for item: Dictionary in hardware:
		hw_list.add_item("%s   %d c" % [item["title"], int(item["cost"])])
		hw_list.set_item_metadata(hw_list.item_count - 1, str(item["title"]))
		if not item.get("can_buy", false):
			hw_list.set_item_custom_fg_color(hw_list.item_count - 1, Tokens.c("text_disabled"))
	_select_title(sw_list, sw_sel)
	_select_title(hw_list, hw_sel)
	var lines := PackedStringArray()
	for p: Dictionary in pending:
		lines.append("Installing %s by %s" % [p["title"], p["due"]])
	pending_label.text = "\n".join(lines)
	_show_balance()
	_fill_versions()
	_show_software()
	_show_hardware()


func _fill_news() -> void:
	var keep := news_list.get_selected_items()
	var r: Dictionary = client.result("news.list", {"max": news_shown}) if client != null else {}
	news = _items(r)
	news_total = int(r.get("count", news.size()))
	news_count.text = "%d of %d stories" % [news.size(), news_total]
	news_older.disabled = news.size() >= news_total
	news_list.clear()
	for n: Dictionary in news:
		news_list.add_item(str(n.get("headline", "")))
		news_list.set_item_tooltip(news_list.item_count - 1, str(n.get("date", "")))
	if keep.size() > 0 and keep[0] < news_list.item_count:
		news_list.select(keep[0])
	elif news_list.item_count > 0:
		news_list.select(0)
	_show_news()


## Loads the next page of older stories (the list keeps the story that was selected).
func show_older_news() -> void:
	news_shown += news_page
	_fill_news()


func _show_news() -> void:
	var sel := news_list.get_selected_items()
	if sel.is_empty() or sel[0] >= news.size():
		news_details.text = "No news."
		return
	var n: Dictionary = news[sel[0]]
	news_details.text = "%s\n%s\n\n%s" % [n.get("headline", ""), n.get("date", ""), str(n.get("details", "")).strip_edges()]


func _fill_contracts() -> void:
	var keep := _contract_key(_selected_contract())
	contracts = _items(client.result("missions.available")) if client != null else []
	bbs_list.clear()
	for m: Dictionary in contracts:
		bbs_list.add_item("%s   %d c" % [_contract_title(m), int(m.get("pay", m.get("payment", 0)))])
		var i := bbs_list.item_count - 1
		if not m.get("can_accept", true):
			bbs_list.set_item_custom_fg_color(i, Tokens.c("text_disabled"))
		if _contract_key(m) == keep:
			bbs_list.select(i)
	if bbs_list.get_selected_items().is_empty() and bbs_list.item_count > 0:
		bbs_list.select(0)
	_show_contract()


## What the board shows as the contract's name; a contract above the agent's rating cannot be read.
func _contract_title(m: Dictionary) -> String:
	var d := str(m.get("description", "")).strip_edges()
	if d != "":
		return d
	return "Contract from %s (rating too low to read)" % str(m.get("employer", "an unknown employer"))


const WHY_TEXT := {
	"hidden": "Your Uplink rating is too low to read this contract.",
	"contact_employer": "This contract can't be accepted from the board: contact the employer.",
	"refused": "The employer won't take you on for this one.",
	"rating_too_low": "Your Uplink rating is too low to accept this contract from the board.",
}


func _contract_key(m: Dictionary) -> String:
	return "" if m.is_empty() else "%s|%s|%s" % [m.get("employer", ""), m.get("description", ""), m.get("pay", m.get("payment", ""))]


func _selected_contract() -> Dictionary:
	if bbs_list == null:
		return {}
	var sel := bbs_list.get_selected_items()
	return contracts[sel[0]] if not sel.is_empty() and sel[0] < contracts.size() else {}


func _show_contract() -> void:
	var m := _selected_contract()
	bbs_accept.disabled = m.is_empty() or not m.get("can_accept", true)
	bbs_contact.disabled = not _can_contact(m)
	if m.is_empty():
		bbs_details.text = "No contracts on the board right now."
		return
	var lines := PackedStringArray()
	lines.append(_contract_title(m))
	lines.append("Employer: %s" % m.get("employer", ""))
	lines.append("Payment: %d c" % int(m.get("pay", m.get("payment", 0))))
	lines.append("Difficulty: %d    Minimum rating: %s" % [int(m.get("difficulty", 0)), str(m.get("min_rating_name", m.get("min_rating", 0)))])
	if str(m.get("due", "")) != "":
		lines.append("Due: %s" % m["due"])
	var more := str(m.get("full_details", m.get("details", ""))).strip_edges()
	if more != "":
		lines.append("")
		lines.append(more)
	if not m.get("can_accept", true) and str(m.get("why", m.get("reason", ""))) != "":
		lines.append("")
		var why := str(m.get("why", m.get("reason", "")))
		lines.append(WHY_TEXT.get(why, why))
	bbs_details.text = "\n".join(lines)


## The board's Contact works for a contract the agent may read, unless the employer refuses them. Only Uplink
## Internal Services' own board is walked to; a black-market contract is talked over on the Underground Exchange.
func _can_contact(m: Dictionary) -> bool:
	return not m.is_empty() and m.get("readable", true) and not str(m.get("why", "")) in ["hidden", "refused"] \
			and str(m.get("hub", "legal")) != "black_market"


## Contact: the conference runs on Uplink Internal Services' mission board, as in the classic game. Connect there
## (unless already connected elsewhere: leaving a computer mid-hack is the player's call), open the Browser and
## let it walk to the board and press Contact once the agent has logged in.
func _contact_contract() -> void:
	var m := _selected_contract()
	if not _can_contact(m) or client == null:
		return
	var conn: Dictionary = client.result("connection.state")
	if conn.get("connected", false) and not str(conn.get("computer", "")).contains("Uplink Internal Services"):
		_say("busy", "You are connected to %s: disconnect first, then contact the employer." % str(conn.get("computer", "")))
		return
	if not conn.get("connected", false):
		var ip := ""
		for l: Dictionary in client.result("links.list").get("links", []):
			if str(l.get("computer", "")).contains("Uplink Internal Services"):
				ip = str(l.get("ip", ""))
				break
		var r: Dictionary = client.run("connection.connect", {"ip": ip, "hops": 0}) if ip != "" else {"ok": false, "error": {"code": "no_link", "message": "Uplink Internal Services is not on your links."}}
		if not r.get("ok", false):
			var err: Dictionary = r.get("error", {})
			_say(str(err.get("code", "error")), str(err.get("message", err.get("code", "error"))))
			return
	var browser: Node = null
	if desktop != null and desktop.has_method("open_app"):
		var win: Control = desktop.open_app("browser")
		browser = win.find_child("BrowserApp", true, false) if win != null else null
	if browser == null or not browser.has_method("contact_contract"):
		_say("no_browser", "Open the Browser to talk to the employer.")
		return
	# the board keeps changing while the agent logs in, so hand over the contract itself, not its row
	browser.call("contact_contract", {"employer": m.get("employer", ""), "description": m.get("description", ""), "pay": m.get("pay", m.get("payment", 0))})
	_say("ok", "Talking to %s in the Browser (log in first if it asks)." % str(m.get("employer", "the employer")))


func _say(code: String, text: String) -> void:
	status.text = text
	status.set_meta("code", code)


func _accept_contract() -> void:
	var m := _selected_contract()
	if m.is_empty() or client == null:
		return
	# The board changes under the list (new contracts go on top), so the cached row index can name another
	# contract: read the board again and accept the one that matches what the player selected.
	var want := _contract_key(m)
	var index := -1
	for now: Dictionary in _items(client.result("missions.available")):
		if _contract_key(now) == want:
			index = int(now.get("index", -1))
			break
	if index < 0:
		status.text = "That contract is no longer on the board."
		status.set_meta("code", "gone")
		_fill_contracts()
		return
	var r: Dictionary = client.run("mission.accept", {"index": index})
	if r.get("ok", false):
		status.text = "Accepted: %s. It is in the Missions app." % str(m.get("description", "")).strip_edges()
		status.set_meta("code", "ok")
		if desktop != null and desktop.get("notify") != null:
			desktop.notify.notify("Contract accepted", str(m.get("description", "")).strip_edges(), "success", {"app": "missions"})
	else:
		var err: Dictionary = r.get("error", {})
		status.text = str(err.get("message", err.get("code", "error")))
		status.set_meta("code", str(err.get("code", "error")))
	_fill_contracts()


func _fill_rankings() -> void:
	rankings = client.result("uplink.rankings", {"max": 10}) if client != null else {}
	rank_list.clear()
	for a: Dictionary in rankings.get("items", []):
		rank_list.add_item("%d.  Agent %s   %s   %s" % [int(a["rank"]), a["handle"], a.get("rating_name", ""),
			"" if a.get("status", "active") == "active" else "(%s)" % str(a["status"]).replace("_", " ")])
		var i := rank_list.item_count - 1
		if a.get("player", false):
			rank_list.set_item_custom_fg_color(i, Tokens.c("focus"))
		elif a.get("status", "active") != "active":
			rank_list.set_item_custom_fg_color(i, Tokens.c("text_disabled"))
	var me: Dictionary = rankings.get("player", {})
	rank_player.text = "Your rank: %d of %d  (%s)" % [int(me.get("rank", 0)), int(rankings.get("count", 0)), me.get("rating_name", "")] if not me.is_empty() else ""


## The item array of a list reply ("items", or the first array member).
func _items(res: Dictionary) -> Array:
	if res.get("items") is Array:
		return res["items"]
	for k: String in res:
		if res[k] is Array:
			return res[k]
	return []


## Software type as a number when the core gives one, else its name.
static func sw_type(item: Dictionary) -> String:
	return str(item.get("software_type", item.get("type", "")))


## A version's display number: its program version when listed, else its position.
static func version_label(v: Dictionary) -> Variant:
	return v.get("data", v.get("version", 1))


func _ver(v: Variant) -> String:
	var f := float(v)
	return str(int(f)) if is_equal_approx(f, round(f)) else "%.1f" % f


func _selected_title(list: ItemList) -> String:
	var sel := list.get_selected_items()
	return str(list.get_item_metadata(sel[0])) if sel.size() > 0 else ""


func _select_title(list: ItemList, title: String) -> bool:
	for i in list.item_count:
		if str(list.get_item_metadata(i)) == title:
			list.select(i)
			list.ensure_current_is_visible()
			return true
	return false


func _find(items: Array, title: String) -> Dictionary:
	for item: Dictionary in items:
		if str(item["title"]) == title:
			return item
	return {}


func _show_balance() -> void:
	var st: Dictionary = client.result("game.state") if client != null else {}
	balance_label.text = "%d c" % int(st.get("balance", 0)) if st.get("running", false) else ""


func _fill_versions() -> void:
	var item := _find(software, _selected_title(sw_list))
	var keep := sw_version.selected
	sw_version.clear()
	for v: Dictionary in item.get("versions", []):
		sw_version.add_item("Version %s  -  %d c" % [_ver(version_label(v)), int(v["cost"])], int(v["version"]))
	if keep >= 0 and keep < sw_version.item_count:
		sw_version.select(keep)


func _show_software() -> void:
	var item := _find(software, _selected_title(sw_list))
	if item.is_empty():
		if sw_version.item_count > 0:
			sw_version.clear()
		sw_details.text = "Select a program."
		sw_buy.disabled = true
		return
	if sw_version.item_count != item.get("versions", []).size():
		_fill_versions()
	var v := _selected_version(item)
	if v.is_empty():
		sw_details.text = str(item["title"])
		sw_buy.disabled = true
		return
	sw_details.text = "%s v%s\n%s\n\nSize: %d Gq\nCost: %d c" % [item["title"], _ver(version_label(v)),
		str(v.get("details", "")).strip_edges(), int(v["size"]), int(v["cost"])]
	sw_buy.disabled = false


func _selected_version(item: Dictionary) -> Dictionary:
	var id := sw_version.get_selected_id()
	for v: Dictionary in item.get("versions", []):
		if int(v["version"]) == id:
			return v
	return {}


func _show_hardware() -> void:
	var item := _find(hardware, _selected_title(hw_list))
	if item.is_empty():
		hw_details.text = "Select a part."
		hw_buy.disabled = true
		return
	var text := "%s\n%s\n\nCost: %d c" % [item["title"], str(item.get("details", "")).strip_edges(), int(item["cost"])]
	if not item.get("can_buy", false):
		text += "\n\n" + str(item.get("reason", ""))
	hw_details.text = text
	hw_buy.disabled = not item.get("can_buy", false)


func _buy_software() -> void:
	var item := _find(software, _selected_title(sw_list))
	var v := _selected_version(item)
	if item.is_empty() or v.is_empty() or client == null:
		return
	_report(client.run("shop.buy", {"title": item["title"], "version": int(v["version"])}), str(item["title"]))


func _buy_hardware() -> void:
	var item := _find(hardware, _selected_title(hw_list))
	if item.is_empty() or client == null:
		return
	_report(client.run("hardware.buy", {"item": item["title"]}), str(item["title"]))


func _report(r: Dictionary, title: String) -> void:
	if r.get("ok", false):
		var res: Dictionary = r["result"]
		status.text = "%s: %s (%d c)" % [title, str(res.get("message", "Item purchased")), int(res.get("cost", 0))]
		if desktop != null and desktop.get("notify") != null:
			desktop.notify.notify("Purchase", status.text, "success", {"app": "uplink"})
	else:
		var err: Dictionary = r.get("error", {})
		status.text = str(err.get("message", err.get("code", "error")))
	status.set_meta("code", "ok" if r.get("ok", false) else str(r.get("error", {}).get("code", "")))
	refresh()


func _tab_name() -> String:
	return String(tabs.get_child(tabs.current_tab).name).to_lower()


func _open_tab(tab_name: String) -> void:
	for i in tabs.get_child_count():
		if String(tabs.get_child(i).name) == tab_name:
			tabs.current_tab = i


## Bot: state | tab contracts|news|rankings|software|hardware | contracts | contract <n> | accept | news [n] | rankings | list software|hardware | select software <title> [version] | select hardware <title> | buy
## "buy" presses the Purchase button of the open tab; the result is in "state" (status, code).
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			return "tab=%s\ncontracts=%d\naccept_enabled=%d\nnews=%d\nagents=%d\nrank=%d\nsoftware=%d\nhardware=%d\npending=%d\nselected=%s\nbuy_enabled=%d\ncode=%s\nstatus=%s\nbalance=%s\n" % [
				_tab_name(), contracts.size(), int(not bbs_accept.disabled), news.size(), rankings.get("items", []).size(), int(rankings.get("player", {}).get("rank", 0)), software.size(), hardware.size(), pending.size(),
				_selected_title(hw_list if _tab_name() == "hardware" else sw_list),
				int(not (hw_buy if _tab_name() == "hardware" else sw_buy).disabled),
				str(status.get_meta("code", "")), status.text, balance_label.text] + "news_total=%d\nolder_enabled=%d\ncontact_enabled=%d\n" % [news_total, int(not news_older.disabled), int(not bbs_contact.disabled)]
		"tab":
			_open_tab((words[1] if words.size() > 1 else "news").capitalize())
			return bot("state")
		"news":
			# headlines, newest first; "news <n>" selects story n and prints it as shown; "news older" pages back
			if words.size() > 1 and words[1] == "older":
				_open_tab("News")
				if news_older.disabled:
					return "error: no older stories\n" + bot("state")
				news_older.pressed.emit()
				return bot("state")
			if words.size() > 1:
				var n := int(words[1])
				if n < 0 or n >= news_list.item_count:
					return "error: no story %d\n" % n
				_open_tab("News")
				news_list.select(n)
				news_list.item_selected.emit(n)
				return news_details.text + "\n"
			var out := ""
			for i in news_list.item_count:
				out += "%d|%s\n" % [i, news_list.get_item_text(i)]
			return out
		"contracts":
			# index|description|employer|pay|difficulty|can_accept, board order
			var out := ""
			for m: Dictionary in contracts:
				out += "%d|%s|%s|%d|%d|%d\n" % [int(m.get("index", 0)), str(m.get("description", "")).strip_edges(), m.get("employer", ""),
					int(m.get("pay", m.get("payment", 0))), int(m.get("difficulty", 0)), int(m.get("can_accept", true))]
			return out
		"contract":
			# selects row n of the board and prints the details as shown
			var n := int(words[1]) if words.size() > 1 else 0
			if n < 0 or n >= bbs_list.item_count:
				return "error: no contract %d\n" % n
			_open_tab("Contracts")
			bbs_list.select(n)
			bbs_list.item_selected.emit(n)
			return bbs_details.text + "\n"
		"accept":
			_open_tab("Contracts")
			if bbs_accept.disabled:
				return "error: Accept is disabled\n" + bot("state")
			bbs_accept.pressed.emit()
			return bot("state")
		"contact":
			_open_tab("Contracts")
			if bbs_contact.disabled:
				return "error: Contact is disabled\n" + bot("state")
			bbs_contact.pressed.emit()
			return bot("state")
		"rankings":
			var out := ""
			for i in rank_list.item_count:
				out += rank_list.get_item_text(i).strip_edges() + "\n"
			return out + rank_player.text + "\n"
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
		"list":
			var hw := words.size() > 1 and words[1] == "hardware"
			var out := ""
			for item: Dictionary in (hardware if hw else software):
				if hw:
					out += "%s|%s|%d|%d\n" % [item["title"], item["type_name"], int(item["cost"]), int(item["can_buy"])]
				else:
					out += "%s|%s|%d|%d\n" % [item["title"], sw_type(item), item.get("versions", []).size(), int(item.get("owned", false))]
			return out
		"select":
			if words.size() < 3:
				return "error: select software|hardware <title> [version]\n"
			var hw := words[1] == "hardware"
			_open_tab("Hardware" if hw else "Software")
			var list := hw_list if hw else sw_list
			# titles may have spaces (hardware); a trailing number is the software version
			var last := words.size()
			var version := -1
			if not hw and words.size() > 3 and words[-1].is_valid_int():
				version = int(words[-1])
				last -= 1
			var title := " ".join(words.slice(2, last))
			if not _select_title(list, title):
				return "error: no item '%s'\n" % title
			list.item_selected.emit(list.get_selected_items()[0])
			if version >= 0:
				var idx := sw_version.get_item_index(version)
				if idx < 0:
					return "error: no version %d\n" % version
				sw_version.select(idx)
				sw_version.item_selected.emit(idx)
			return bot("state")
		"buy":
			var button := hw_buy if _tab_name() == "hardware" else sw_buy
			if button.disabled:
				return "error: Purchase is disabled\n" + bot("state")
			button.pressed.emit()
			return bot("state")
	return "error: unknown shop command '%s'\n" % cmd
