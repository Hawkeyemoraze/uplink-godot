extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): Browser panel for Uplink Internal Services' shop and mission board.
##   swsales  software upgrades (shop.list): every title and version with cost and size; Buy (shop.buy)
##   hwsales  hardware upgrades (hardware.list): parts, whether each fits and why not, installs pending;
##            Buy (hardware.buy)
##   bbs      the mission board (bbs.view): the contracts of this board, the selected one's text; Accept
##            (mission.accept) and Contact (bbs.contact, opens the employer conference)
## Bot words: buy <row|title [version]> | accept <row> | contact <row> | pick <row>.

var kind := ""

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
	scroll.custom_minimum_size = Vector2(0, 90)
	details = label("")
	details.name = "Details"
	details.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(details)
	add_child(scroll)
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


func kinds() -> PackedStringArray:
	return PackedStringArray(["swsales", "hwsales", "bbs"])


func show_screen(screen: Dictionary, first: bool) -> void:
	kind = str(screen.get("kind", ""))
	var keep := list.get_selected_items()
	buy_button.visible = kind != "bbs"
	accept_button.visible = kind == "bbs"
	contact_button.visible = kind == "bbs"
	match kind:
		"swsales":
			_show_software()
		"hwsales":
			_show_hardware()
		"bbs":
			_show_board()
	if not first and keep.size() > 0 and keep[0] < list.item_count:
		list.select(keep[0])
		_selected(keep[0])
	else:
		details.text = ""
		_update_buttons()


func _balance() -> int:
	return int(run("game.state").get("result", {}).get("balance", 0))


func _show_software() -> void:
	list.tooltip_text = "Uplink software; double-click to buy"
	var r := run("shop.list")
	rows = []
	list.clear()
	for it: Dictionary in (r["result"].get("items", []) if r.get("ok", false) else []):
		for v: Dictionary in it.get("versions", []):
			var row := {"title": str(it.get("title", "")), "version": float(v.get("version", 0)), "cost": int(v.get("cost", 0)),
					"size": int(v.get("size", 0)), "owned": it.get("owned", false), "type": str(it.get("software_type", ""))}
			rows.append(row)
			list.add_item("%s  v%s   %dc   %d Gq" % [str(row["title"]).replace("_", " "), _ver(row["version"]), row["cost"], row["size"]])
			if row["owned"]:
				list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("text_dim"))
				list.set_item_tooltip(list.item_count - 1, "You own a version of this")
	info.text = "Balance %dc   %d items" % [_balance(), rows.size()]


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
	list.tooltip_text = "Contracts on this board; select one to read it"
	var r := run("bbs.view")
	board = r["result"] if r.get("ok", false) else {}
	if not r.get("ok", false):
		fail(r)
	rows = board.get("items", [])
	list.clear()
	for it: Dictionary in rows:
		var readable: bool = it.get("readable", false)
		list.add_item("%s   %s   %dc" % [str(it.get("date", "")), str(it.get("description", "")) if readable else "Encrypted (insufficient Uplink rating)",
				int(it.get("pay", 0))])
		if not readable:
			list.set_item_custom_fg_color(list.item_count - 1, Tokens.c("text_disabled"))
	info.text = "%s   %d contracts" % [str(board.get("title", "")), rows.size()]


func _selected(i: int) -> void:
	if i < 0 or i >= rows.size():
		return
	var it: Dictionary = rows[i]
	match kind:
		"swsales":
			details.text = "%s  v%s   (%s)\n%dc, %d Gq%s" % [str(it["title"]).replace("_", " "), _ver(it["version"]), str(it["type"]), int(it["cost"]),
					int(it["size"]), "\nYou own a version of this." if it["owned"] else ""]
		"hwsales":
			details.text = "%s\n%s%s" % [str(it.get("title", "")), str(it.get("details", "")).strip_edges(),
					"" if it.get("can_buy", false) else "\nCannot buy: %s" % str(it.get("reason", ""))]
		"bbs":
			if it.get("readable", false):
				details.text = "%s\n\nEmployer: %s   Pay: %dc%s" % [str(it.get("details", "")).strip_edges(), str(it.get("employer", "")), int(it.get("pay", 0)),
						"" if it.get("can_accept", false) else "\n" + _why(str(it.get("why", "")))]
			else:
				details.text = "You do not have a sufficient Uplink Rating to view this message."
	_update_buttons()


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
	var sel := list.get_selected_items()
	var it: Dictionary = rows[sel[0]] if sel.size() > 0 and sel[0] < rows.size() else {}
	buy_button.disabled = it.is_empty() or (kind == "hwsales" and not it.get("can_buy", false))
	accept_button.disabled = it.is_empty() or not it.get("can_accept", false)
	contact_button.disabled = it.is_empty() or not board.get("can_contact", false) or not it.get("readable", false) or str(it.get("why", "")) == "refused"


func _selected_row() -> Dictionary:
	var sel := list.get_selected_items()
	return rows[sel[0]] if sel.size() > 0 and sel[0] < rows.size() else {}


func buy() -> void:
	var it := _selected_row()
	if it.is_empty():
		return
	var r: Dictionary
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
	var out := "items=%d\nselected=%d\ninfo=%s\n" % [list.item_count, list.get_selected_items()[0] if list.get_selected_items().size() > 0 else -1, info.text]
	match kind:
		"swsales", "hwsales":
			out += "buy_enabled=%d\nselected_title=%s\n" % [int(not buy_button.disabled), str(it.get("title", ""))]
		"bbs":
			out += "hub=%s\naccept_enabled=%d\ncontact_enabled=%d\nselected_index=%d\n" % [str(board.get("hub", "")), int(not accept_button.disabled),
					int(not contact_button.disabled), int(it.get("index", -1))]
	return out


func _pick(i: int) -> bool:
	if i < 0 or i >= list.item_count:
		return false
	list.select(i)
	list.item_selected.emit(i)
	return true


func bot(words: PackedStringArray) -> String:
	var cmd := words[0] if words.size() > 0 else ""
	var rest := " ".join(words.slice(1))
	match cmd:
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
