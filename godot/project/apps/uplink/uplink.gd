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
var bbs_hint: Label           # why every contract is locked, and what to do about it
var bbs_why: Label            # why Accept is disabled for the selected contract
var bbs_scroll: ScrollContainer
var bbs_order: Array = []     # list row -> index into contracts (-1 = a section header row)
var news_list: ItemList
var news_details: Label
var rank_list: ItemList
var rank_player: Label
var sw_list: ItemList
var sw_version: OptionButton
var sw_details: Label
var sw_buy: Button
var sw_filter: LineEdit
var sw_why: Label             # why Purchase is disabled (owned, not enough credits)
var sw_confirm := ""          # "title|version" waiting for a second press (expensive purchases)
var sw_versions_for := ""     # program whose versions the picker holds
var owned_versions := {}      # title -> newest version on the gateway (software.list)
var hw_list: ItemList
var hw_details: Label
var hw_buy: Button
var hw_why: Label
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
	# the status line belongs to the tab it came from: "Accepted: ..." stayed under Software (R5)
	tabs.tab_changed.connect(func(_t: int) -> void:
		_clear_status()
		_clear_confirm())
	add_child(tabs)

	# ---- contracts (the BBS) ----
	var bb := HBoxContainer.new()
	bb.name = "Contracts"
	bb.add_theme_constant_override("separation", Tokens.SPACE_M)
	var bb_left := VBoxContainer.new()
	bb_left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bb_left.size_flags_stretch_ratio = 1.4
	bbs_hint = Label.new()
	bbs_hint.name = "ContractHint"
	bbs_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	bbs_hint.visible = false
	bb_left.add_child(bbs_hint)
	bbs_list = ItemList.new()
	bbs_list.name = "ContractList"
	bbs_list.tooltip_text = "Contracts on the Uplink board: ones you can take first, locked ones (rating too low) after"
	bbs_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	bbs_list.item_selected.connect(func(_i: int) -> void: _show_contract())
	bb_left.add_child(bbs_list)
	bb.add_child(bb_left)
	var bb_side := VBoxContainer.new()
	bb_side.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bbs_scroll = ScrollContainer.new()
	bbs_scroll.name = "ContractScroll"
	bbs_scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	bbs_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	bbs_details = Label.new()
	bbs_details.name = "ContractDetails"
	bbs_details.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	bbs_details.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bbs_scroll.add_child(bbs_details)
	bb_side.add_child(bbs_scroll)
	bbs_why = Label.new()
	bbs_why.name = "AcceptWhy"
	bbs_why.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	bbs_why.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	bb_side.add_child(bbs_why)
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
	var sw_left := VBoxContainer.new()
	sw_left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	sw_left.size_flags_stretch_ratio = 1.4
	sw_filter = LineEdit.new()
	sw_filter.name = "SoftwareFilter"
	sw_filter.placeholder_text = "Filter programs (name, kind or what it does)"
	sw_filter.clear_button_enabled = true
	sw_filter.text_changed.connect(func(_t: String) -> void: _fill_software())
	sw_left.add_child(sw_filter)
	sw_list = ItemList.new()
	sw_list.name = "SoftwareList"
	sw_list.tooltip_text = "Software for sale, A to Z: one row per program with the price of the version picked for you"
	sw_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	sw_list.item_selected.connect(func(_i: int) -> void: _software_picked())
	sw_left.add_child(sw_list)
	sw.add_child(sw_left)
	var sw_side := VBoxContainer.new()
	sw_side.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	sw_version = OptionButton.new()
	sw_version.name = "Version"
	sw_version.tooltip_text = "Version to buy (newer is faster or stronger)"
	sw_version.fit_to_longest_item = false      # a long version label must not squeeze the list
	sw_version.clip_text = true
	sw_version.item_selected.connect(func(_i: int) -> void:
		_clear_confirm()
		_show_software())
	sw_side.add_child(sw_version)
	var sw_scroll := ScrollContainer.new()
	sw_scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	sw_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	sw_details = Label.new()
	sw_details.name = "SoftwareDetails"
	sw_details.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	sw_details.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	sw_scroll.add_child(sw_details)
	sw_side.add_child(sw_scroll)
	sw_why = Label.new()
	sw_why.name = "SoftwareWhy"
	sw_why.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	sw_side.add_child(sw_why)
	sw_buy = Button.new()
	sw_buy.name = "BuySoftware"
	sw_buy.text = "Purchase"
	sw_buy.theme_type_variation = "AccentButton"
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
	hw_list.item_selected.connect(func(_i: int) -> void:
		_clear_status()
		_show_hardware())
	hw.add_child(hw_list)
	var hw_side := VBoxContainer.new()
	hw_side.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	hw_details = Label.new()
	hw_details.name = "HardwareDetails"
	hw_details.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hw_details.size_flags_vertical = Control.SIZE_EXPAND_FILL
	hw_side.add_child(hw_details)
	hw_why = Label.new()
	hw_why.name = "HardwareWhy"
	hw_why.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hw_side.add_child(hw_why)
	pending_label = Label.new()
	pending_label.name = "Pending"
	pending_label.theme_type_variation = "DimLabel"
	pending_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hw_side.add_child(pending_label)
	hw_buy = Button.new()
	hw_buy.name = "BuyHardware"
	hw_buy.text = "Purchase"
	hw_buy.theme_type_variation = "AccentButton"
	hw_buy.pressed.connect(_buy_hardware)
	hw_side.add_child(hw_buy)
	hw.add_child(hw_side)
	tabs.add_child(hw)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(status)
	_restyle()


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
			_fill_software()
			_show_hardware()


func _notification(what: int) -> void:
	if what == NOTIFICATION_THEME_CHANGED and status != null:
		_restyle()
		if client != null:
			refresh()


## Colour overrides from the active palette (again after a theme switch).
func _restyle() -> void:
	bbs_hint.add_theme_color_override("font_color", Tokens.c("info"))
	bbs_why.add_theme_color_override("font_color", Tokens.c("warning"))
	sw_why.add_theme_color_override("font_color", Tokens.c("warning"))
	hw_why.add_theme_color_override("font_color", Tokens.c("warning"))


## Re-reads every list from the core, keeping the selection by title.
func refresh() -> void:
	refreshes += 1
	var hw_sel := _selected_title(hw_list)
	software = []
	hardware = []
	pending = []
	if client != null:
		software = _items(client.result("shop.list"))
		software.sort_custom(func(x: Dictionary, y: Dictionary) -> bool: return str(x["title"]).naturalnocasecmp_to(str(y["title"])) < 0)
		var hw: Dictionary = client.result("hardware.list")
		hardware = hw.get("items", [])
		pending = hw.get("pending", [])
	_read_owned()
	_fill_contracts()
	_fill_news()
	_fill_rankings()
	sw_versions_for = ""
	_fill_software()
	var hw_scroll := hw_list.get_v_scroll_bar().value
	hw_list.clear()
	for item: Dictionary in hardware:
		hw_list.add_item("%s   %d c" % [item["title"], int(item["cost"])])
		hw_list.set_item_metadata(hw_list.item_count - 1, str(item["title"]))
		if not item.get("can_buy", false):
			hw_list.set_item_custom_fg_color(hw_list.item_count - 1, Tokens.c("text_dim"))
			hw_list.set_item_tooltip(hw_list.item_count - 1, str(item.get("reason", "")))
	_select_title(hw_list, hw_sel, false)
	hw_list.get_v_scroll_bar().value = hw_scroll
	var lines := PackedStringArray()
	for p: Dictionary in pending:
		lines.append("Installing %s by %s" % [p["title"], p["due"]])
	pending_label.text = "\n".join(lines)
	_show_balance()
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


## Uplink ratings by number (the core's UPLINKRATING table), for "needs <name>" lines.
const RATING_NAMES := ["Unregistered", "Registered", "Beginner", "Novice", "Confident", "Intermediate", "Skilled",
	"Experienced", "Knowledgeable", "Uber-Skilled", "Professional", "Elite", "Mage", "Expert", "Veteren", "Techno-mage", "TERMINAL"]


static func rating_name(r: int) -> String:
	return RATING_NAMES[r] if r >= 0 and r < RATING_NAMES.size() else "rating %d" % r


## Board order for the list: contracts you can take first, then readable ones you cannot accept yet,
## then the locked ones (rating too low to read), easiest first. Returns indices into contracts.
static func contract_order(items: Array) -> Array:
	var rank := func(m: Dictionary) -> int:
		if m.get("can_accept", true):
			return 0
		return 1 if str(m.get("why", "")) != "hidden" else 2
	var order: Array = range(items.size())
	order.sort_custom(func(x: int, y: int) -> bool:
		var rx: int = rank.call(items[x])
		var ry: int = rank.call(items[y])
		if rx != ry:
			return rx < ry
		if rx == 2 and int(items[x].get("min_rating", 0)) != int(items[y].get("min_rating", 0)):
			return int(items[x].get("min_rating", 0)) < int(items[y].get("min_rating", 0))
		return x < y)
	return order


func _fill_contracts() -> void:
	var keep := _contract_key(_selected_contract())
	var avail: Dictionary = client.result("missions.available") if client != null else {}
	contracts = _items(avail)
	var scroll := bbs_list.get_v_scroll_bar().value
	bbs_list.clear()
	bbs_order = []
	var locked := 0
	var readable := 0
	for i: int in contract_order(contracts):
		var m: Dictionary = contracts[i]
		var hidden := str(m.get("why", "")) == "hidden"
		if hidden and locked == 0:
			# one header row before the locked block, so they read as a separate group
			bbs_list.add_item("Locked: your Uplink rating is too low to read these")
			bbs_list.set_item_selectable(bbs_list.item_count - 1, false)
			bbs_list.set_item_custom_fg_color(bbs_list.item_count - 1, Tokens.c("text_dim"))
			bbs_order.append(-1)
		if hidden:
			locked += 1
		else:
			readable += 1
		var pay := int(m.get("pay", m.get("payment", 0)))
		if hidden:
			bbs_list.add_item("%s   %d c   (needs %s)" % [str(m.get("employer", "Unknown employer")), pay, rating_name(int(m.get("min_rating", 0)))])
		else:
			bbs_list.add_item("%d c   %s" % [pay, _contract_title(m)])     # pay first: long titles are cut at the end
		var row := bbs_list.item_count - 1
		bbs_order.append(i)
		bbs_list.set_item_tooltip(row, _contract_title(m))
		if not m.get("can_accept", true):
			bbs_list.set_item_custom_fg_color(row, Tokens.c("text_disabled") if hidden else Tokens.c("text_dim"))
		if _contract_key(m) == keep:
			bbs_list.select(row)
	if bbs_list.get_selected_items().is_empty():
		for row in bbs_order.size():
			if bbs_order[row] >= 0:
				bbs_list.select(row)
				break
	bbs_list.get_v_scroll_bar().value = scroll
	bbs_hint.text = _board_hint(avail, readable, locked)
	bbs_hint.visible = bbs_hint.text != ""
	_show_contract()


## A line above the board when the agent can read none of it: what raises the rating.
func _board_hint(avail: Dictionary, readable: int, locked: int) -> String:
	if readable > 0 or locked == 0:
		return ""
	var r := int(avail.get("rating", 0))
	var low := 99
	for m: Dictionary in contracts:
		low = mini(low, int(m.get("min_rating", 99)))
	var text := "Your rating is %s: every contract here needs %s or better." % [rating_name(r), rating_name(low)]
	for m: Dictionary in (_items(client.result("missions.list")) if client != null else []):
		if str(m.get("description", "")).begins_with("Uplink Test Mission"):
			return text + " Finish the Uplink Test Mission (Missions app) to raise it."
	return text + " Complete the missions you already have (Missions app) to raise it."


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
	"locked": "This board is not open to you yet.",
}


func _accept_why(m: Dictionary) -> String:
	return accept_reason(m)


## The short reason under a disabled Accept button (also the Browser's board panel).
static func accept_reason(m: Dictionary) -> String:
	if m.is_empty() or m.get("can_accept", true):
		return ""
	match str(m.get("why", "")):
		"hidden":
			return "Needs %s rating to read" % str(m.get("min_rating_name", rating_name(int(m.get("min_rating", 0)))))
		"rating_too_low":
			return "Needs %s rating" % str(m.get("accept_rating_name", rating_name(int(m.get("accept_rating", 0)))))
		"contact_employer":
			return "Contact the employer (Browser, Uplink BBS)"
		"refused":
			return "The employer refuses you"
		"locked":
			return "Board not open to you yet"
	return str(m.get("why", ""))


func _contract_key(m: Dictionary) -> String:
	return "" if m.is_empty() else "%s|%s|%s" % [m.get("employer", ""), m.get("description", ""), m.get("pay", m.get("payment", ""))]


func _selected_contract() -> Dictionary:
	if bbs_list == null:
		return {}
	var sel := bbs_list.get_selected_items()
	if sel.is_empty() or sel[0] >= bbs_order.size():
		return {}
	var i: int = bbs_order[sel[0]]
	return contracts[i] if i >= 0 and i < contracts.size() else {}


func _show_contract() -> void:
	var m := _selected_contract()
	bbs_accept.disabled = m.is_empty() or not m.get("can_accept", true)
	bbs_contact.disabled = not _can_contact(m)
	bbs_why.text = _accept_why(m)
	bbs_why.visible = bbs_why.text != ""
	bbs_scroll.scroll_vertical = 0
	if m.is_empty():
		bbs_details.text = "No contracts on the board right now."
		return
	var lines := PackedStringArray()
	lines.append(_contract_title(m))
	lines.append("")
	lines.append("Employer: %s" % m.get("employer", ""))
	if str(m.get("target", "")) != "":
		lines.append("Target computer: %s" % m["target"])
	lines.append("Payment: %d c" % int(m.get("pay", m.get("payment", 0))))
	lines.append("Difficulty: %d" % int(m.get("difficulty", 0)))
	var need := PackedStringArray()
	need.append("read: %s" % str(m.get("min_rating_name", rating_name(int(m.get("min_rating", 0))))))
	if m.has("accept_rating_name"):
		need.append("accept: %s" % str(m["accept_rating_name"]))
	lines.append("Rating needed to %s" % ", ".join(need))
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


func _select_title(list: ItemList, title: String, scroll := true) -> bool:
	for i in list.item_count:
		if str(list.get_item_metadata(i)) == title:
			list.select(i)
			if scroll:
				list.ensure_current_is_visible()
			return true
	return false


func _find(items: Array, title: String) -> Dictionary:
	for item: Dictionary in items:
		if str(item["title"]) == title:
			return item
	return {}


func _balance() -> int:
	var st: Dictionary = client.result("game.state") if client != null else {}
	return int(st.get("balance", 0))


func _show_balance() -> void:
	var st: Dictionary = client.result("game.state") if client != null else {}
	balance_label.text = "%d c" % int(st.get("balance", 0)) if st.get("running", false) else ""


## What each program does, one line (the core's shop.list has no descriptions). Keyed by shop title.
const SOFTWARE_INFO := {
	"Botnet_Controller": "Runs the machines you have implanted as a botnet.",
	"Counter_Trace": "Run while your gateway is attacked: learns who the attacker is (higher versions: name, then address).",
	"Cred_Stuffer": "Tries leaked username and password pairs from stolen user databases against a login.",
	"Crypto_Tumbler": "Launders hot money so transfers are harder to follow back to you.",
	"Decrypter": "Decrypts encrypted files so you can read or use them. Higher versions break stronger encryption.",
	"Decypher": "Cracks elliptic-curve cypher locks on high-security systems.",
	"Defrag": "Defragments your gateway memory so free space is in one block.",
	"Device_Tracker": "Finds a person's phone from telecom call records while connected to them.",
	"Dictionary_Hacker": "Guesses passwords from a word list: fast on weak passwords, useless on strong ones.",
	"DNS_Lookup": "Finds the computer behind a name and adds its address to your links.",
	"Dump_Analyser": "Helps you search memory dumps for the key a dump puzzle hides.",
	"File_Copier": "Copies a file from a remote computer into your gateway memory.",
	"File_Deleter": "Deletes files on the computer you are connected to.",
	"Firewall_Bypass": "Gets you past a firewall without disabling it (no alert).",
	"Firewall_Disable": "Turns a firewall off while you work (the admin may notice).",
	"Gateway_Scan": "Finds corrupted programs and planted files on your gateway and removes them.",
	"HUD_ConnectionAnalysis": "Shows the security systems along your connection and lets you bypass them.",
	"HUD_IRC-Client": "Adds an IRC client to your gateway for talking to other agents.",
	"HUD_LANView": "Shows a company LAN as a map you can move around in.",
	"HUD_MapShowTrace": "Shows an active trace moving along your route on the map.",
	"IP_Lookup": "Finds the computer at an IP address and adds it to your links.",
	"IP_Probe": "Lists the security systems a computer runs before you connect.",
	"LAN_Force": "Forces open a locked LAN system.",
	"LAN_Probe": "Probes a LAN system for its security and connections.",
	"LAN_Scan": "Scans a LAN to reveal its systems.",
	"LAN_Spoof": "Spoofs your address to get through a LAN system that checks it.",
	"Log_Deleter": "Deletes log entries that show your connection: cover your tracks after a hack.",
	"Log_Modifier": "Changes log entries so they point at someone else.",
	"Log_UnDeleter": "Recovers log entries someone else deleted.",
	"Monitor_Bypass": "Stops a monitor from starting a trace on you.",
	"Password_Breaker": "Breaks the password on a login screen, character by character. The first tool every agent needs.",
	"Proxy_Bypass": "Gets you past a proxy server without disabling it (no alert).",
	"Proxy_Disable": "Turns a proxy server off while you work (the admin may notice).",
	"Ransomware": "Encrypts a target's files and demands payment to unlock them.",
	"Route_Tap": "Mirrors the traffic through a bounce server on your route to capture what passes.",
	"Script_Daemon": "Runs your own scripts on your gateway to automate jobs.",
	"Sequence_Analyser": "Solves the number-sequence locks on Security v2 systems.",
	"Social_Engineer": "Phishing mails and pretext calls against a company's staff, instead of cracking.",
	"Trace_Tracker": "Shows how far a trace on you has got and how long you have left. Buy it early.",
	"Traffic_Filter": "While it runs, a flood attack on your gateway costs you less bandwidth.",
	"Update_Implant": "Plants a hidden update on a target so it runs your code later.",
	"VDPIN_Breaker": "Opens the VDPIN locks on Security v2 systems.",
	"Voice_Analyser": "Records and replays a voice to pass a voice-print check.",
}


static func software_info(title: String) -> String:
	return SOFTWARE_INFO.get(title, "")


## Newest version of each program on the gateway (software.list), so the shop can say "owned v2".
func _read_owned() -> void:
	owned_versions = {}
	if client == null:
		return
	for f: Dictionary in _items(client.result("software.list")):
		var t := str(f.get("title", ""))
		owned_versions[t] = maxf(float(owned_versions.get(t, 0.0)), float(f.get("version", 0)))


func _owned(item: Dictionary) -> float:
	var t := str(item.get("title", ""))
	if owned_versions.has(t):
		return float(owned_versions[t])
	return float(item.get("owned_version", 1.0 if item.get("owned", false) else 0.0))


## The version the picker starts on: the next one up from what you own (the cheapest upgrade), else the newest.
func _default_version(item: Dictionary) -> Dictionary:
	var vs: Array = item.get("versions", [])
	if vs.is_empty():
		return {}
	var own := _owned(item)
	for v: Dictionary in vs:
		if float(v["version"]) > own:
			return v
	return vs.back()


## The newest version better than what you own that the balance covers ({} if none).
func _best_affordable(item: Dictionary) -> Dictionary:
	var own := _owned(item)
	var money := _balance()
	var best := {}
	for v: Dictionary in item.get("versions", []):
		if float(v["version"]) > own and int(v["cost"]) <= money:
			best = v
	return best


func _matches(item: Dictionary, f: String) -> bool:
	if f == "":
		return true
	var t := str(item["title"]).to_lower()
	return t.contains(f) or t.replace("_", " ").contains(f) or sw_type(item).to_lower().contains(f) \
			or software_info(str(item["title"])).to_lower().contains(f)


## The software list: A to Z, filtered, one row per program with the suggested version's price.
func _fill_software() -> void:
	var keep := _selected_title(sw_list)
	var scroll := sw_list.get_v_scroll_bar().value
	var f := sw_filter.text.strip_edges().to_lower()
	var money := _balance()
	sw_list.clear()
	for item: Dictionary in software:
		if not _matches(item, f):
			continue
		var own := _owned(item)
		var v := _default_version(item)
		var top := float(item.get("versions", [{}]).back().get("version", 0)) if item.get("versions", []).size() > 0 else 0.0
		var text := str(item["title"]).replace("_", " ")
		var more := 0      # versions above the one shown
		for w: Dictionary in item.get("versions", []):
			if not v.is_empty() and float(w["version"]) > float(v["version"]):
				more += 1
		if own > 0 and own >= top:
			text += "   owned v%s" % _ver(own)
		elif not v.is_empty():
			text += "   %s%d c" % ["from " if more > 0 else "", int(v["cost"])]
			if own > 0:
				text += "   (owned v%s)" % _ver(own)
		sw_list.add_item(text)
		var row := sw_list.item_count - 1
		sw_list.set_item_metadata(row, str(item["title"]))
		var info := software_info(str(item["title"]))
		sw_list.set_item_tooltip(row, info if info != "" else str(item["title"]))
		if (own > 0 and own >= top) or (not v.is_empty() and int(v["cost"]) > money):
			sw_list.set_item_custom_fg_color(row, Tokens.c("text_dim"))
	_select_title(sw_list, keep, false)
	sw_list.get_v_scroll_bar().value = scroll
	_show_software()


func _software_picked() -> void:
	_clear_status()
	_clear_confirm()
	_show_software()


func _fill_versions(item: Dictionary) -> void:
	sw_versions_for = str(item.get("title", ""))
	sw_version.clear()
	var own := _owned(item)
	var best := _best_affordable(item)
	for v: Dictionary in item.get("versions", []):
		var note := ""
		if float(v["version"]) <= own:
			note = "  (owned)"
		elif not best.is_empty() and int(v["version"]) == int(best["version"]):
			note = "  (best you can afford)"
		sw_version.add_item("Version %s  -  %d c%s" % [_ver(version_label(v)), int(v["cost"]), note], int(v["version"]))
	var want := _default_version(item)
	if not want.is_empty():
		sw_version.select(sw_version.get_item_index(int(want["version"])))


func _show_software() -> void:
	var item := _find(software, _selected_title(sw_list))
	sw_why.text = ""
	sw_why.visible = false
	if item.is_empty():
		if sw_version.item_count > 0:
			sw_version.clear()
		sw_versions_for = ""
		sw_details.text = "Select a program." if sw_list.item_count > 0 else "No program matches the filter."
		sw_buy.text = "Purchase"
		sw_buy.disabled = true
		return
	# the picker always holds the selected program's versions and prices (never the previous program's)
	if sw_versions_for != str(item["title"]):
		_fill_versions(item)
	var v := _selected_version(item)
	if v.is_empty():
		sw_details.text = str(item["title"])
		sw_buy.disabled = true
		return
	var own := _owned(item)
	var cost := int(v["cost"])
	var lines := PackedStringArray()
	lines.append("%s  v%s" % [str(item["title"]).replace("_", " "), _ver(version_label(v))])
	var info := software_info(str(item["title"]))
	if info != "":
		lines.append(info)
	lines.append("")
	lines.append("Kind: %s    Size: %d Gq" % [sw_type(item), int(v["size"])])
	lines.append("Cost: %d c" % cost)
	if own > 0:
		lines.append("You own v%s.%s" % [_ver(own), " This version is newer: it goes into memory beside the old one." if float(v["version"]) > own else ""])
	sw_details.text = "\n".join(lines)
	var why := ""
	if float(v["version"]) <= own:
		why = "You already own this version."
	elif cost > _balance():
		why = "Not enough credits: you need %d c more." % (cost - _balance())
	sw_why.text = why
	sw_why.visible = why != ""
	sw_buy.disabled = why != ""
	var key := "%s|%d" % [item["title"], int(v["version"])]
	if sw_confirm == key:
		sw_buy.text = "Confirm: pay %d c" % cost
	else:
		sw_buy.text = "Buy v%s for %d c" % [_ver(version_label(v)), cost]


func _selected_version(item: Dictionary) -> Dictionary:
	var id := sw_version.get_selected_id()
	for v: Dictionary in item.get("versions", []):
		if int(v["version"]) == id:
			return v
	return {}


func _clear_confirm() -> void:
	sw_confirm = ""


## A new selection drops the last purchase's message (an old "not enough credits" would read as this item's).
func _clear_status() -> void:
	status.text = ""
	status.set_meta("code", "")


## Hardware details: the core's text starts with the title again, so it is shown once.
func _show_hardware() -> void:
	var item := _find(hardware, _selected_title(hw_list))
	if item.is_empty():
		hw_details.text = "Select a part."
		hw_why.visible = false
		hw_buy.disabled = true
		hw_buy.text = "Purchase"
		return
	var title := str(item["title"]).strip_edges()
	var body := Array(str(item.get("details", "")).strip_edges().split("\n"))
	# the core's text often opens with the title again ("Memory ( 8 Gq )", "... Scheduler (Tier 1)"): show it once
	if body.size() > 0 and str(body[0]).replace(" ", "").begins_with(title.replace(" ", "")):
		title = str(body.pop_front()).strip_edges()
	hw_details.text = "%s\n%s\n\nCost: %d c" % [title, "\n".join(PackedStringArray(body)).strip_edges(), int(item["cost"])]
	hw_why.text = "" if item.get("can_buy", false) else str(item.get("reason", ""))
	hw_why.visible = hw_why.text != ""
	hw_buy.disabled = not item.get("can_buy", false)
	hw_buy.text = "Buy for %d c" % int(item["cost"])


## Purchases from this price up need a second press (the button says what it will charge).
const CONFIRM_FROM := 3000


func _buy_software() -> void:
	var item := _find(software, _selected_title(sw_list))
	var v := _selected_version(item)
	if item.is_empty() or v.is_empty() or client == null:
		return
	var key := "%s|%d" % [item["title"], int(v["version"])]
	if int(v["cost"]) >= CONFIRM_FROM and sw_confirm != key:
		sw_confirm = key
		status.text = "%s v%s costs %d c. Press again to buy it." % [str(item["title"]).replace("_", " "), _ver(version_label(v)), int(v["cost"])]
		status.set_meta("code", "confirm")
		_show_software()
		return
	sw_confirm = ""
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


## Bot: state | tab contracts|news|rankings|software|hardware | contracts | contract <n> | accept | news [n] | rankings
##   | list software|hardware | rows software|contracts (the list as shown) | filter [text] | versions
##   | select software <title> [version] | select hardware <title> | buy | details
## "contract <n>" selects contract n in board order (as "contracts" prints them; the list itself shows
## takeable ones first). "buy" presses the Purchase button of the open tab, twice when software from 3000 c
## asks for confirmation; "press" presses it once (code=confirm until the second press). The result is in "state" (status, code).
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			return "tab=%s\ncontracts=%d\naccept_enabled=%d\nnews=%d\nagents=%d\nrank=%d\nsoftware=%d\nhardware=%d\npending=%d\nselected=%s\nbuy_enabled=%d\ncode=%s\nstatus=%s\nbalance=%s\n" % [
				_tab_name(), contracts.size(), int(not bbs_accept.disabled), news.size(), rankings.get("items", []).size(), int(rankings.get("player", {}).get("rank", 0)), software.size(), hardware.size(), pending.size(),
				_selected_title(hw_list if _tab_name() == "hardware" else sw_list),
				int(not (hw_buy if _tab_name() == "hardware" else sw_buy).disabled),
				str(status.get_meta("code", "")), status.text, balance_label.text] + "news_total=%d\nolder_enabled=%d\ncontact_enabled=%d\n" % [news_total, int(not news_older.disabled), int(not bbs_contact.disabled)] \
				+ "accept_why=%s\nhint=%s\nversion=%s\nbuy_text=%s\nbuy_why=%s\nconfirm=%d\nfilter=%s\nshown=%d\nhw_why=%s\n" % [
				bbs_why.text, bbs_hint.text, sw_version.get_item_text(sw_version.selected) if sw_version.selected >= 0 else "",
				(hw_buy if _tab_name() == "hardware" else sw_buy).text, sw_why.text, int(sw_confirm != ""), sw_filter.text, sw_list.item_count, hw_why.text]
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
			var row := bbs_order.find(n)
			if n < 0 or row < 0:
				return "error: no contract %d\n" % n
			_open_tab("Contracts")
			bbs_list.select(row)
			bbs_list.item_selected.emit(row)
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
			if not hw and sw_filter.text != "" and _find(software, title).size() > 0:
				sw_filter.text = ""        # a hidden program: show the whole list again, as a player would
				_fill_software()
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
		"rows":
			# the list as the player sees it, top to bottom
			var l := bbs_list if words.size() > 1 and words[1] == "contracts" else sw_list
			var out := ""
			for i in l.item_count:
				out += "%d|%s\n" % [i, l.get_item_text(i)]
			return out
		"filter":
			_open_tab("Software")
			sw_filter.text = " ".join(words.slice(1))
			sw_filter.text_changed.emit(sw_filter.text)
			return bot("state")
		"versions":
			var out := ""
			for i in sw_version.item_count:
				out += "%d|%s%s\n" % [sw_version.get_item_id(i), sw_version.get_item_text(i), "|selected" if i == sw_version.selected else ""]
			return out
		"details":
			match _tab_name():
				"contracts":
					return bbs_details.text + "\n"
				"hardware":
					return hw_details.text + "\n"
			return sw_details.text + "\n"
		"buy", "press":
			var button := hw_buy if _tab_name() == "hardware" else sw_buy
			if button.disabled:
				return "error: Purchase is disabled\n" + bot("state")
			button.pressed.emit()
			# "buy" means the player's whole purchase: answer the confirm step too; "press" is one press
			if cmd == "buy" and str(status.get_meta("code", "")) == "confirm" and not button.disabled:
				button.pressed.emit()
			return bot("state")
	return "error: unknown shop command '%s'\n" % cmd
