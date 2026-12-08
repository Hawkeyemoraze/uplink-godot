extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): Browser panel for the stock market's screens.
##   shareslist  the share list (shares.list): companies with price and change, the screen's filter
##               (shares.filter), View opens a company (shares.open)
##   sharesview  one share (share.view): the monthly prices the screen lists as a chart and a list, what you
##               own, Buy 10 / Sell 10 (share.trade, the screen's own buttons)
## Bot words: find <text> | view <company|row> | buy | sell.

const Chart := preload("res://apps/browser/panels/share_chart.gd")

var kind := ""

# shareslist
var list_box: VBoxContainer
var find_row: HBoxContainer
var find_edit: LineEdit
var find_button: Button
var shares_list: ItemList
var view_button: Button
var shares := {}
var rows: Array = []

# sharesview
var view_box: VBoxContainer
var company_label: Label
var price_label: Label
var owned_label: Label
var chart: Control
var history_list: ItemList
var buy_button: Button
var sell_button: Button
var share := {}


func _init() -> void:
	super._init()
	name = "MarketPanel"
	_build_list()
	_build_view()


func kinds() -> PackedStringArray:
	return PackedStringArray(["shareslist", "sharesview"])


func _build_list() -> void:
	list_box = VBoxContainer.new()
	list_box.name = "SharesList"
	list_box.size_flags_vertical = Control.SIZE_EXPAND_FILL
	list_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	find_row = HBoxContainer.new()
	find_row.add_theme_constant_override("separation", Tokens.SPACE_S)
	find_edit = LineEdit.new()
	find_edit.name = "FilterText"
	find_edit.placeholder_text = "Part of a company name"
	find_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	find_edit.text_submitted.connect(func(_t: String) -> void: apply_find())
	find_row.add_child(find_edit)
	find_button = button("Filter", "Show only companies whose name contains the text", apply_find)
	find_row.add_child(find_button)
	list_box.add_child(find_row)
	shares_list = ItemList.new()
	shares_list.name = "Shares"
	shares_list.tooltip_text = "Double-click a company to view its share"
	shares_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	shares_list.custom_minimum_size = Vector2(0, 220)
	shares_list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	shares_list.item_activated.connect(func(i: int) -> void: open_share(i))
	list_box.add_child(shares_list)
	view_button = button("View share", "View the selected company's share", func() -> void:
		var sel := shares_list.get_selected_items()
		if sel.size() > 0:
			open_share(sel[0]))
	view_button.theme_type_variation = "AccentButton"
	view_button.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	list_box.add_child(view_button)
	add_child(list_box)


func _build_view() -> void:
	view_box = VBoxContainer.new()
	view_box.name = "ShareView"
	view_box.size_flags_vertical = Control.SIZE_EXPAND_FILL
	view_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	company_label = label("", "HeaderLabel")
	company_label.name = "Company"
	view_box.add_child(company_label)
	price_label = label("")
	price_label.name = "Price"
	view_box.add_child(price_label)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", Tokens.SPACE_M)
	row.size_flags_vertical = Control.SIZE_EXPAND_FILL
	chart = Chart.new()
	chart.name = "Chart"
	chart.custom_minimum_size = Vector2(240, 160)
	chart.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(chart)
	history_list = ItemList.new()
	history_list.name = "History"
	history_list.tooltip_text = "Share price at the end of each month, newest first"
	history_list.custom_minimum_size = Vector2(200, 160)
	row.add_child(history_list)
	view_box.add_child(row)
	owned_label = label("")
	owned_label.name = "Owned"
	view_box.add_child(owned_label)
	var buttons := HBoxContainer.new()
	buttons.add_theme_constant_override("separation", Tokens.SPACE_S)
	buy_button = button("Buy 10", "Buy 10 shares in this company", func() -> void: trade("buy"))
	buy_button.name = "Buy"
	buttons.add_child(buy_button)
	sell_button = button("Sell 10", "Sell 10 of your shares in this company", func() -> void: trade("sell"))
	sell_button.name = "Sell"
	buttons.add_child(sell_button)
	view_box.add_child(buttons)
	add_child(view_box)


func show_screen(screen: Dictionary, first: bool) -> void:
	kind = str(screen.get("kind", ""))
	list_box.visible = kind == "shareslist"
	view_box.visible = kind == "sharesview"
	if kind == "shareslist":
		_show_list(_run_list(), first)
	elif kind == "sharesview":
		_show_view(run("share.view"))


func _run_list() -> Dictionary:
	return run("shares.list")


func _show_list(r: Dictionary, first: bool) -> void:
	shares = r["result"] if r.get("ok", false) else {}
	rows = shares.get("items", [])
	shares_list.clear()
	for it: Dictionary in rows:
		var status := str(it.get("status", ""))
		var change := int(it.get("change", 0))
		var change_text := status if status != "" else ("%+d%%" % change if change != 0 else "-")
		shares_list.add_item("%s%s   %dc   %s" % ["* " if int(it.get("owned", 0)) > 0 else "", str(it.get("company", "")), int(it.get("price", 0)), change_text])
		var i := shares_list.item_count - 1
		if status != "":
			shares_list.set_item_custom_fg_color(i, Tokens.c("text_dim"))
		elif change < 0:
			shares_list.set_item_custom_fg_color(i, Tokens.c("danger"))
		elif change > 0:
			shares_list.set_item_custom_fg_color(i, Tokens.c("success"))
		if int(it.get("owned", 0)) > 0:
			shares_list.set_item_tooltip(i, "You own %d shares" % int(it.get("owned", 0)))
	find_row.visible = shares.get("can_filter", false)
	if first:
		find_edit.text = str(shares.get("filter", ""))
	_update_buttons()


func _update_buttons() -> void:
	view_button.disabled = shares_list.get_selected_items().size() == 0
	buy_button.disabled = not share.get("can_trade", false)
	sell_button.disabled = not share.get("can_trade", false) or int(share.get("owned", 0)) < int(share.get("lot", 10))


func apply_find() -> void:
	var r := run("shares.filter", {"text": find_edit.text.strip_edges()})
	if r.get("ok", false):
		_show_list(r, false)
		set_status("", "%d compan%s" % [rows.size(), "y" if rows.size() == 1 else "ies"])
	else:
		fail(r)


func open_share(i: int) -> void:
	if i < 0 or i >= rows.size():
		return
	var r := run("shares.open", {"company": str(rows[i].get("company", ""))})
	if r.get("ok", false):
		set_status("", "")
	else:
		fail(r)
	reload()


func _show_view(r: Dictionary) -> void:
	share = r["result"] if r.get("ok", false) else {}
	company_label.text = str(share.get("company", ""))
	var status := str(share.get("status", ""))
	price_label.text = "%dc a share   %s" % [int(share.get("price", 0)), status if status != "" else "%+d%% since last month" % int(share.get("change", 0))]
	var hist: Array = share.get("history", [])
	history_list.clear()
	var prices: Array = []
	for h: Dictionary in hist:
		history_list.add_item("%s   %dc" % [str(h.get("date", "")), int(h.get("price", 0))], null, false)
		prices.push_front(int(h.get("price", 0)))
	chart.set_prices(prices)
	var buttons: bool = share.get("trade_buttons", false)
	buy_button.visible = buttons
	sell_button.visible = buttons
	owned_label.visible = buttons
	owned_label.text = "You own %d shares   paid %dc   value %dc   profit %dc" % [int(share.get("owned", 0)), int(share.get("paid", 0)),
			int(share.get("value", 0)), int(share.get("profit", 0))]
	_update_buttons()


func trade(action: String) -> void:
	var r := run("share.trade", {"action": action})
	if r.get("ok", false):
		var res: Dictionary = r["result"]
		set_status("", "%s %d shares (%dc). You own %d." % ["Bought" if action == "buy" else "Sold", absi(int(res.get("traded", 0))),
				absi(int(res.get("cost", 0))), int(res.get("owned", 0))])
		_show_view(r)
	else:
		fail(r)
		_show_view(run("share.view"))


func state() -> String:
	if kind == "shareslist":
		var sel := shares_list.get_selected_items()
		return "shares=%d\nfilter_shown=%d\nfilter=%s\nselected=%s\n" % [shares_list.item_count, int(find_row.visible), find_edit.text,
				str(rows[sel[0]].get("company", "")) if sel.size() > 0 and sel[0] < rows.size() else ""]
	if kind == "sharesview":
		return "company=%s\nprice=%d\nowned=%d\nhistory=%d\nbuy_enabled=%d\nsell_enabled=%d\n" % [company_label.text, int(share.get("price", 0)),
				int(share.get("owned", 0)), history_list.item_count, int(buy_button.visible and not buy_button.disabled),
				int(sell_button.visible and not sell_button.disabled)]
	return ""


func bot(words: PackedStringArray) -> String:
	var cmd := words[0] if words.size() > 0 else ""
	var rest := " ".join(words.slice(1))
	match cmd:
		"find":
			if kind != "shareslist" or not find_row.visible:
				return "error: find is not available on this screen\n"
			find_edit.text = rest
			return press(find_button, "filter")
		"view":
			if kind != "shareslist":
				return "error: view is only on a share list\n"
			var at := -1
			if rest.is_valid_int():
				at = int(rest)
			else:
				for i in rows.size():
					if str(rows[i].get("company", "")).to_lower() == rest.to_lower():
						at = i
			if at < 0 or at >= shares_list.item_count:
				return "error: no company '%s' on the list\n" % rest
			shares_list.select(at)
			shares_list.item_selected.emit(at)
			return press(view_button, "view share")
		"buy":
			return press(buy_button, "buy") if kind == "sharesview" else "error: buy is only on a share view\n"
		"sell":
			return press(sell_button, "sell") if kind == "sharesview" else "error: sell is only on a share view\n"
	return super.bot(words)
