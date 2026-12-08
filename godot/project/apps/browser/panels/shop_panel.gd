extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): Browser panel for Uplink Internal Services' shop and mission board.
##   swsales  software upgrades (shop.list): every title and version with cost and size; Buy (shop.buy)
##   hwsales  hardware upgrades (hardware.list): parts, whether each fits and why not, installs pending;
##            Buy (hardware.buy)
##   bbs      the mission board (bbs.view): the contracts of this board, the selected one's text; Accept
##            (mission.accept) and Contact (bbs.contact, opens the employer conference)
## The software list is A to Z with a filter box, a one-line description per program (the Uplink app's table),
## "owned" only on the versions you have, the newest one you can afford marked, and a second press to confirm
## purchases from 3000 c. The board lists contracts you can take first, locked ones last, and says why
## Accept is disabled. Each screen opens at the top of its list (no scroll carried over from another screen).
## Bot words: buy <row|title [version]> | accept <n> | contact <n> | pick <n> | narrow [text] (the filter box).
## On the board n is the bbs.view row (board order), elsewhere the list row.

const UplinkApp := preload("res://apps/uplink/uplink.gd")
const CONFIRM_FROM := 3000   # software from this price needs a second Buy press

var kind := ""
var filter: LineEdit
var hint: Label              # board: why everything is locked
var why: Label               # why Buy / Accept is disabled
var order: Array = []        # board: list row -> rows index (-1 = header row)
var confirm_key := ""        # software row waiting for the second press

var list: ItemList
var details: Label
var info: Label
var buttons: HBoxContainer
var buy_button: Button
var accept_button: Button
var contact_button: Button
var rows: Array = []        # one dictionary per list row: software {title, version, cost, size, owned}, part, or contract
var board := {}


func _init() -> void:
	super._init()
	name = "ShopPanel"
	info = label("", "DimLabel")
	info.name = "Info"
	add_child(info)
	hint = label("")
	hint.name = "BoardHint"
	hint.visible = false
	add_child(hint)
	filter = LineEdit.new()
	filter.name = "Filter"
	filter.placeholder_text = "Filter programs (name, kind or what it does)"
	filter.clear_button_enabled = true
	filter.text_changed.connect(func(_t: String) -> void:
		if kind == "swsales":
			_show_software())
	add_child(filter)
	list = ItemList.new()
	list.name = "Items"
	list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	list.custom_minimum_size = Vector2(0, 200)
	list.item_selected.connect(func(i: int) -> void: _selected(i))
	list.item_activated.connect(func(_i: int) -> void:
		if kind != "bbs":
			buy())
	add_child(list)
	var scroll := ScrollContainer.new()
	scroll.name = "DetailsScroll"
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.custom_minimum_size = Vector2(0, 110)
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.size_flags_stretch_ratio = 0.5      # list : details = 2 : 1, and the details scroll (s3 F24)
	details = label("")
	details.name = "Details"
	details.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(details)
	add_child(scroll)
	why = label("")
	why.name = "Why"
	why.visible = false
	add_child(why)
	buttons = HBoxContainer.new()
	buttons.add_theme_constant_override("separation", Tokens.SPACE_S)
	buy_button = button("Buy", "Buy the selected item", buy)
	buy_button.theme_type_variation = "AccentButton"
	buttons.add_child(buy_button)
	accept_button = button("Accept", "Accept the selected contract", accept)
	accept_button.theme_type_variation = "AccentButton"
	buttons.add_child(accept_button)
	contact_button = button("Contact", "Talk to the employer about the selected contract", contact)
	buttons.add_child(contact_button)
	add_child(buttons)
	_restyle()


func _notification(what: int) -> void:
	if what == NOTIFICATION_THEME_CHANGED and why != null:
		_restyle()


func _restyle() -> void:
	hint.add_theme_color_override("font_color", Tokens.c("info"))
	why.add_theme_color_override("font_color", Tokens.c("warning"))


func kinds() -> PackedStringArray:
	return PackedStringArray(["swsales", "hwsales", "bbs"])


func show_screen(screen: Dictionary, first: bool) -> void:
	var was := kind
	kind = str(screen.get("kind", ""))
	var keep := list.get_selected_items()
	var scroll := list.get_v_scroll_bar().value
	if kind != was:
		# a new screen opens at the top of its own list (the list control is shared between the screens)
		first = true
		scroll = 0
		filter.text = ""
		confirm_key = ""
	buy_button.visible = kind != "bbs"
	accept_button.visible = kind == "bbs"
	contact_button.visible = kind == "bbs"
	filter.visible = kind == "swsales"
	hint.visible = false
	match kind:
		"swsales":
			_show_software()
		"hwsales":
			_show_hardware()
		"bbs":
			_show_board()
	if not first and keep.size() > 0 and keep[0] < list.item_count and list.is_item_selectable(keep[0]):
		list.select(keep[0])
		_selected(keep[0])
	else:
		list.deselect_all()
		details.text = ""
		_update_buttons()
	list.get_v_scroll_bar().value = scroll


func _balance() -> int:
	return int(run("game.state").get("result", {}).get("balance", 0))


func _show_software() -> void:
	list.tooltip_text = "Uplink software, A to Z; double-click to buy"
	var r := run("shop.list")
	var owned := {}
	for f: Dictionary in run("software.list").get("result", {}).get("items", []):
		owned[str(f.get("title", ""))] = maxf(float(owned.get(str(f.get("title", "")), 0.0)), float(f.get("version", 0)))
	var money := _balance()
	var items: Array = (r["result"].get("items", []) if r.get("ok", false) else []).duplicate()
	items.sort_custom(func(x: Dictionary, y: Dictionary) -> bool: return str(x.get("title", "")).naturalnocasecmp_to(str(y.get("title", ""))) < 0)
	var f := filter.text.strip_edges().to_lower()
	var keep := _selected_row()
	rows = []
	list.clear()
	for it: Dictionary in items:
		var title := str(it.get("title", ""))
		var desc := UplinkApp.software_info(title)
		if f != "" and not (title.to_lower().contains(f) or title.replace("_", " ").to_lower().contains(f)
				or str(it.get("software_type", "")).to_lower().contains(f) or desc.to_lower().contains(f)):
			continue
		var own := float(owned.get(title, 1.0 if it.get("owned", false) else 0.0))
		var best := -1.0      # the newest version better than what you own that you can afford
		for v: Dictionary in it.get("versions", []):
			if float(v.get("version", 0)) > own and int(v.get("cost", 0)) <= money:
				best = float(v.get("version", 0))
		for v: Dictionary in it.get("versions", []):
			var ver := float(v.get("version", 0))
			var row := {"title": title, "version": ver, "cost": int(v.get("cost", 0)), "size": int(v.get("size", 0)),
					"owned": ver <= own, "own": own, "best": ver == best, "type": str(it.get("software_type", "")), "info": desc}
			rows.append(row)
			list.add_item("%s  v%s   %dc   %d Gq%s" % [title.replace("_", " "), _ver(ver), row["cost"], row["size"],
					"   (owned)" if row["owned"] else ("   best you can afford" if row["best"] else "")])
			var i := list.item_count - 1
			list.set_item_tooltip(i, desc if desc != "" else title)
			if row["owned"] or row["cost"] > money:
				list.set_item_custom_fg_color(i, Tokens.c("text_dim"))
			elif row["best"]:
				list.set_item_custom_fg_color(i, Tokens.c("success"))
			if not keep.is_empty() and str(keep.get("title", "")) == title and absf(float(keep.get("version", 0)) - ver) < 0.001:
				list.select(i)
	info.text = "Balance %dc   %d items" % [money, rows.size()]


func _ver(v: float) -> String:
	return ("%.1f" % v) if absf(v - roundf(v)) > 0.001 else "%d.0" % int(v)


func _show_hardware() -> void:
	list.tooltip_text = "Gateway hardware; double-click to buy"
	var r := run("hardware.list")
	rows = []
	list.clear()
	var res: Dictionary = r["result"] if r.get("ok", false) else {}
	for it: Dictionary in res.get("items", []):
		rows.append(it)
		list.add_item("%s   %dc%s" % [str(it.get("title", "")), int(it.get("cost", 0)), "" if it.get("can_buy", false) else "   (%s)" % str(it.get("reason", ""))])
		if not it.get("can_buy", false):
			list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("text_dim"))
	var pending := PackedStringArray()
	for p: Dictionary in res.get("pending", []):
		pending.append("%s (%s)" % [str(p.get("title", "")), str(p.get("due", ""))])
	info.text = "Balance %dc%s" % [_balance(), "   Being installed: " + ", ".join(pending) if pending.size() > 0 else ""]


func _show_board() -> void:
	list.tooltip_text = "Contracts on this board: ones you can take first, locked ones last; select one to read it"
	var r := run("bbs.view")
	board = r["result"] if r.get("ok", false) else {}
	if not r.get("ok", false):
		fail(r)
	rows = board.get("items", [])
	list.clear()
	order = []
	var locked := 0
	var readable := 0
	for i: int in UplinkApp.contract_order(rows):
		var it: Dictionary = rows[i]
		var can_read: bool = it.get("readable", false)
		if not can_read and locked == 0:
			list.add_item("Locked: your Uplink rating is too low to read these")
			list.set_item_selectable(list.item_count - 1, false)
			list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("text_dim"))
			order.append(-1)
		if can_read:
			readable += 1
		else:
			locked += 1
		list.add_item("%s   %s   %dc" % [str(it.get("date", "")), str(it.get("description", "")) if can_read else
				"Encrypted (needs %s)" % str(it.get("min_rating_name", UplinkApp.rating_name(int(it.get("min_rating", 0))))), int(it.get("pay", 0))])
		order.append(i)
		if not can_read:
			list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("text_disabled"))
		elif not it.get("can_accept", false):
			list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("text_dim"))
	info.text = "%s   %d contracts" % [str(board.get("title", "")), rows.size()]
	hint.text = ""
	if readable == 0 and locked > 0:
		var low := 99
		for it: Dictionary in rows:
			low = mini(low, int(it.get("min_rating", 99)))
		hint.text = "Your rating is %s: every contract here needs %s or better. " % [UplinkApp.rating_name(int(board.get("rating", 0))), UplinkApp.rating_name(low)]
		var test := false
		for m: Dictionary in run("missions.list").get("result", {}).get("items", []):
			test = test or str(m.get("description", "")).begins_with("Uplink Test Mission")
		hint.text += "Finish the Uplink Test Mission (Missions app) to raise it." if test else "Complete the missions you have (Missions app) to raise it."
	hint.visible = hint.text != ""


func _selected(i: int) -> void:
	var it := _row_at(i)
	if it.is_empty():
		return
	set_status("", "")       # an earlier Buy's "not enough credits" is not about this row
	confirm_key = ""
	match kind:
		"swsales":
			var lines := PackedStringArray(["%s  v%s   (%s)" % [str(it["title"]).replace("_", " "), _ver(it["version"]), str(it["type"])]])
			if str(it.get("info", "")) != "":
				lines.append(str(it["info"]))
			lines.append("%dc, %d Gq" % [int(it["cost"]), int(it["size"])])
			if float(it.get("own", 0)) > 0:
				lines.append("You own v%s.%s" % [_ver(float(it["own"])), "" if it["owned"] else " This one is newer: it goes into memory beside the old one."])
			details.text = "\n".join(lines)
		"hwsales":
			var title := str(it.get("title", "")).strip_edges()
			var body := Array(str(it.get("details", "")).strip_edges().split("\n"))
			if body.size() > 0 and str(body[0]).replace(" ", "").begins_with(title.replace(" ", "")):
				title = str(body.pop_front()).strip_edges()      # the core's text opens with the title again: once is enough
			details.text = "%s\n%s\n%dc" % [title, "\n".join(PackedStringArray(body)).strip_edges(), int(it.get("cost", 0))]
		"bbs":
			if it.get("readable", false):
				var lines := PackedStringArray([str(it.get("description", "")).strip_edges(), ""])
				lines.append("Employer: %s   Pay: %dc   Difficulty: %d" % [str(it.get("employer", "")), int(it.get("pay", 0)), int(it.get("difficulty", 0))])
				if str(it.get("target", "")) != "":
					lines.append("Target computer: %s" % str(it["target"]))
				lines.append("Rating needed: %s to read, %s to accept" % [str(it.get("min_rating_name", UplinkApp.rating_name(int(it.get("min_rating", 0))))),
						str(it.get("accept_rating_name", "the employer's say"))])
				lines.append("")
				lines.append(str(it.get("details", "")).strip_edges())
				if not it.get("can_accept", false):
					lines.append("")
					lines.append(_why(str(it.get("why", ""))))
				details.text = "\n".join(lines).strip_edges()
			else:
				details.text = "You do not have a sufficient Uplink Rating to view this message. It needs %s." % \
						str(it.get("min_rating_name", UplinkApp.rating_name(int(it.get("min_rating", 0)))))
	(details.get_parent() as ScrollContainer).scroll_vertical = 0
	_update_buttons()


## The rows entry shown in list row i (the board's list has header rows and its own order).
func _row_at(i: int) -> Dictionary:
	if kind == "bbs":
		if i < 0 or i >= order.size() or int(order[i]) < 0:
			return {}
		return rows[int(order[i])]
	return rows[i] if i >= 0 and i < rows.size() else {}


func _why(w: String) -> String:
	match w:
		"contact_employer":
			return "This mission cannot be auto-accepted: contact the employer."
		"rating_too_low":
			return "Your rating is too low to auto-accept it: contact the employer."
		"refused":
			return "The employer does not allow you to accept this mission."
		"hidden":
			return "Your Uplink rating is too low to read it."
	return w


func _update_buttons() -> void:
	var it := _selected_row()
	var reason := ""
	if not it.is_empty():
		match kind:
			"swsales":
				if it.get("owned", false):
					reason = "You already own this version."
				elif int(it.get("cost", 0)) > _balance():
					reason = "Not enough credits: you need %dc more." % (int(it.get("cost", 0)) - _balance())
			"hwsales":
				if not it.get("can_buy", false):
					reason = str(it.get("reason", ""))
			"bbs":
				reason = UplinkApp.accept_reason(it)
	why.text = reason
	why.visible = reason != ""
	buy_button.disabled = it.is_empty() or (kind == "hwsales" and not it.get("can_buy", false)) or \
			(kind == "swsales" and (it.get("owned", false) or int(it.get("cost", 0)) > _balance()))
	buy_button.text = "Buy"
	if not it.is_empty() and kind != "bbs":
		buy_button.text = ("Confirm: pay %dc" if confirm_key == _key(it) else "Buy for %dc") % int(it.get("cost", 0))
	accept_button.disabled = it.is_empty() or not it.get("can_accept", false)
	contact_button.disabled = it.is_empty() or not board.get("can_contact", false) or not it.get("readable", false) or str(it.get("why", "")) == "refused"


func _key(it: Dictionary) -> String:
	return "%s|%s" % [str(it.get("title", "")), str(it.get("version", ""))]


func _selected_row() -> Dictionary:
	var sel := list.get_selected_items()
	return _row_at(sel[0]) if sel.size() > 0 else {}


func buy() -> void:
	var it := _selected_row()
	if it.is_empty():
		return
	var r: Dictionary
	if kind == "swsales" and int(it.get("cost", 0)) >= CONFIRM_FROM and confirm_key != _key(it):
		confirm_key = _key(it)
		set_status("", "%s v%s costs %dc. Press Buy again to confirm." % [str(it["title"]).replace("_", " "), _ver(it["version"]), int(it["cost"])])
		_update_buttons()
		return
	confirm_key = ""
	if kind == "swsales":
		r = run("shop.buy", {"title": str(it["title"]), "version": float(it["version"])})
	elif kind == "hwsales":
		r = run("hardware.buy", {"item": str(it.get("title", ""))})
	else:
		return
	if r.get("ok", false):
		set_status("", "Bought %s for %dc." % [str(r["result"].get("title", "")).replace("_", " "), int(r["result"].get("cost", 0))])
	else:
		fail(r)
	show_screen({"kind": kind}, false)


func accept() -> void:
	var it := _selected_row()
	if it.is_empty():
		return
	var r := run("mission.accept", {"index": int(it.get("index", -1))})
	if r.get("ok", false):
		set_status("", "Accepted: %s (%dc)." % [str(r["result"].get("description", "")), int(r["result"].get("pay", 0))])
		list.deselect_all()
	else:
		fail(r)
	show_screen({"kind": kind}, true)


func contact() -> void:
	var it := _selected_row()
	if it.is_empty():
		return
	var r := run("bbs.contact", {"index": int(it.get("index", -1))})
	if r.get("ok", false):
		set_status("", "Connected to the employer.")
	else:
		fail(r)
	reload()


func state() -> String:
	var it := _selected_row()
	var out := "items=%d\nselected=%d\ninfo=%s\nshop_why=%s\nshop_hint=%s\nshop_buy_text=%s\nshop_rows_shown=%d\n" % [rows.size(), list.get_selected_items()[0] if list.get_selected_items().size() > 0 else -1, info.text, why.text, hint.text, buy_button.text, list.item_count]
	match kind:
		"swsales", "hwsales":
			out += "buy_enabled=%d\nselected_title=%s\n" % [int(not buy_button.disabled), str(it.get("title", ""))]
		"bbs":
			out += "hub=%s\naccept_enabled=%d\ncontact_enabled=%d\nselected_index=%d\n" % [str(board.get("hub", "")), int(not accept_button.disabled),
					int(not contact_button.disabled), int(it.get("index", -1))]
	return out


## Selects row i: on the board i is the bbs.view row (board order), elsewhere the list row.
func _pick(i: int) -> bool:
	if kind == "bbs":
		i = order.find(i) if i >= 0 else -1
	if i < 0 or i >= list.item_count:
		return false
	list.select(i)
	list.item_selected.emit(i)
	return true


func bot(words: PackedStringArray) -> String:
	var cmd := words[0] if words.size() > 0 else ""
	var rest := " ".join(words.slice(1))
	match cmd:
		"narrow":
			if kind != "swsales":
				return "error: narrow is only on the software screen\n"
			filter.text = rest
			filter.text_changed.emit(rest)
			return browser.bot("state")
		"pick":
			if not rest.is_valid_int() or not _pick(int(rest)):
				return "error: pick <row>\n"
			return details.text + "\n"
		"buy":
			if kind != "swsales" and kind != "hwsales":
				return "error: buy is only on a sales screen\n"
			var at := -1
			if rest.is_valid_int():
				at = int(rest)
			else:
				var title := rest
				var version := -1.0
				if words.size() >= 3 and words[words.size() - 1].is_valid_float():
					title = " ".join(words.slice(1, words.size() - 1))
					version = float(words[words.size() - 1])
				for i in rows.size():
					var t := str(rows[i].get("title", ""))
					if (t.to_lower() == title.to_lower() or t.replace("_", " ").to_lower() == title.to_lower()) and \
							(version < 0 or absf(float(rows[i].get("version", 0)) - version) < 0.001) and at < 0:
						at = i
			if not _pick(at):
				return "error: nothing called '%s' for sale\n" % rest
			return press(buy_button, "buy")
		"accept", "contact":
			if kind != "bbs" or not rest.is_valid_int() or not _pick(int(rest)):
				return "error: %s <row> on the mission board\n" % cmd
			return press(accept_button if cmd == "accept" else contact_button, cmd)
	return super.bot(words)
