extends VBoxContainer
## ReImagined (Godot front end): the Market app (apps.json id "market"), the stock exchange.
## The market index and mood (econ.summary), the listed companies (econ.companies), one
## company's details and 30-day price chart (econ.company), a quote for the amount entered
## (stock.quote), Buy and Sell (stock.buy / stock.sell) and the agent's holdings
## (stock.portfolio). Talks to the game only through the CoreClient
## (docs/reimagined/COMMANDS.md). Bot: "ui app market <args>", see bot().

const Tokens := preload("res://shell/theme/tokens.gd")

## Draws a price series as a line, coloured by whether it ended up or down.
class PriceChart extends Control:
	var prices: Array = []

	func _init() -> void:
		name = "Chart"
		custom_minimum_size = Vector2(0, 90)
		size_flags_horizontal = Control.SIZE_EXPAND_FILL
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func set_prices(p: Array) -> void:
		prices = p
		queue_redraw()

	func _draw() -> void:
		draw_rect(Rect2(Vector2.ZERO, size), Tokens.c("surface_pressed"))
		if prices.size() < 2:
			return
		var lo := float(prices[0])
		var hi := lo
		for v: Variant in prices:
			lo = minf(lo, float(v))
			hi = maxf(hi, float(v))
		var span := maxf(hi - lo, 0.0001)
		var pad := float(Tokens.SPACE_XS)
		var pts := PackedVector2Array()
		for i in prices.size():
			var x := pad + (size.x - 2.0 * pad) * float(i) / float(prices.size() - 1)
			var y := size.y - pad - (size.y - 2.0 * pad) * (float(prices[i]) - lo) / span
			pts.append(Vector2(x, y))
		var up := float(prices[prices.size() - 1]) >= float(prices[0])
		draw_polyline(pts, Tokens.c("success") if up else Tokens.c("danger"), 2.0, true)


var client: Node = null
var desktop: Control = null

var summary: Label
var filter_edit: LineEdit
var companies_list: ItemList
var details: Label
var chart: PriceChart
var qty: SpinBox
var quote_label: Label
var buy_button: Button
var sell_button: Button
var portfolio_list: ItemList
var portfolio_total: Label
var status: Label

var econ := {}              # econ.summary
var companies: Array = []   # econ.companies "companies"
var company := {}           # econ.company for the selected one
var quote := {}             # stock.quote for the selected one and qty
var holdings: Array = []    # stock.portfolio "holdings"
var portfolio := {}
var refreshes := 0


func _init() -> void:
	name = "MarketApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	summary = Label.new()
	summary.name = "Summary"
	summary.theme_type_variation = "HeaderLabel"
	summary.clip_text = true
	add_child(summary)

	var split := HSplitContainer.new()
	split.name = "Split"
	split.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(split)

	var left := VBoxContainer.new()
	left.add_theme_constant_override("separation", Tokens.SPACE_XS)
	left.custom_minimum_size = Vector2(260, 0)
	split.add_child(left)
	filter_edit = LineEdit.new()
	filter_edit.name = "Filter"
	filter_edit.placeholder_text = "Filter companies"
	filter_edit.tooltip_text = "Filter companies by name"
	filter_edit.text_changed.connect(func(_t: String) -> void: _show_companies())
	left.add_child(filter_edit)
	companies_list = ItemList.new()
	companies_list.name = "Companies"
	companies_list.tooltip_text = "Listed companies"
	companies_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	companies_list.item_selected.connect(_on_company_selected)
	left.add_child(companies_list)

	var right := VBoxContainer.new()
	right.add_theme_constant_override("separation", Tokens.SPACE_XS)
	right.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	split.add_child(right)
	details = Label.new()
	details.name = "Details"
	details.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	right.add_child(details)
	chart = PriceChart.new()
	right.add_child(chart)
	var trade := HBoxContainer.new()
	trade.add_theme_constant_override("separation", Tokens.SPACE_S)
	var qty_label := Label.new()
	qty_label.text = "Shares"
	qty_label.theme_type_variation = "DimLabel"
	trade.add_child(qty_label)
	qty = SpinBox.new()
	qty.name = "Qty"
	qty.min_value = 1
	qty.max_value = 100000
	qty.value = 10
	qty.tooltip_text = "Number of shares to trade"
	qty.value_changed.connect(func(_v: float) -> void: _quote())
	trade.add_child(qty)
	buy_button = Button.new()
	buy_button.name = "Buy"
	buy_button.text = "Buy"
	buy_button.tooltip_text = "Buy the shares at the quoted price"
	buy_button.pressed.connect(func() -> void: _trade(true))
	trade.add_child(buy_button)
	sell_button = Button.new()
	sell_button.name = "Sell"
	sell_button.text = "Sell"
	sell_button.tooltip_text = "Sell shares you hold"
	sell_button.pressed.connect(func() -> void: _trade(false))
	trade.add_child(sell_button)
	right.add_child(trade)
	quote_label = Label.new()
	quote_label.name = "Quote"
	quote_label.theme_type_variation = "DimLabel"
	quote_label.clip_text = true
	right.add_child(quote_label)
	var pf_label := Label.new()
	pf_label.text = "Your holdings"
	pf_label.theme_type_variation = "DimLabel"
	right.add_child(pf_label)
	portfolio_list = ItemList.new()
	portfolio_list.name = "Portfolio"
	portfolio_list.tooltip_text = "Shares you hold"
	portfolio_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	portfolio_list.custom_minimum_size = Vector2(0, 60)
	portfolio_list.item_selected.connect(_on_holding_selected)
	right.add_child(portfolio_list)
	portfolio_total = Label.new()
	portfolio_total.name = "PortfolioTotal"
	right.add_child(portfolio_total)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.clip_text = true
	add_child(status)
	_set_status("", "")


func shell_ready(desk: Control) -> void:
	desktop = desk
	open(desk.client)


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
	var t := str(ev.get("type", ""))
	if t == "stock.trade" or t == "world.day" or t.begins_with("session.") or t == "world.news":
		refresh()


func _run(cmd: String, args: Dictionary = {}) -> Dictionary:
	if client == null:
		return {"ok": false, "error": {"code": "no_core", "message": "no core"}}
	return client.run(cmd, args)


func refresh() -> void:
	refreshes += 1
	var keep := selected_company()
	var r := _run("econ.summary")
	econ = r["result"] if r.get("ok", false) else {}
	r = _run("econ.companies")
	companies = r["result"].get("companies", []) if r.get("ok", false) else []
	r = _run("stock.portfolio")
	portfolio = r["result"] if r.get("ok", false) else {}
	holdings = portfolio.get("holdings", [])
	_show_summary()
	_show_companies()
	_show_portfolio()
	if keep != "":
		select_company(keep)
	elif companies_list.item_count > 0 and selected_company() == "":
		select_company(str(companies_list.get_item_metadata(0)))
	_update_buttons()


func _show_summary() -> void:
	if econ.is_empty() or not econ.get("seeded", false):
		summary.text = "Market closed"
		summary.add_theme_color_override("font_color", Tokens.c("text_dim"))
		return
	var pct := float(econ.get("day_change_pct", 0))
	summary.text = "Index %s   %+.2f%%   %d of %d companies trading" % [_money(econ.get("index", 0)), pct, int(econ.get("trading", 0)), int(econ.get("companies", 0))]
	summary.add_theme_color_override("font_color", Tokens.c("success") if pct >= 0 else Tokens.c("danger"))


func _show_companies() -> void:
	var keep := selected_company()
	companies_list.clear()
	var f := filter_edit.text.strip_edges().to_lower()
	for c: Dictionary in companies:
		var n := str(c.get("name", ""))
		if f != "" and not n.to_lower().contains(f):
			continue
		var line := "%s   %s  %+.1f%%%s" % [n, _money(c.get("price", 0)), float(c.get("day_change_pct", 0)),
				"   own %d" % int(c.get("owned", 0)) if int(c.get("owned", 0)) > 0 else ""]
		companies_list.add_item(line)
		var i := companies_list.item_count - 1
		companies_list.set_item_metadata(i, n)
		companies_list.set_item_tooltip(i, "%s, %s" % [str(c.get("sector", "")), str(c.get("status", ""))])
		if not c.get("trading", true):
			companies_list.set_item_custom_fg_color(i, Tokens.c("text_disabled"))
		if n == keep:
			companies_list.select(i)


func _show_portfolio() -> void:
	portfolio_list.clear()
	for h: Dictionary in holdings:
		var gain := float(h.get("value", 0)) - float(h.get("paid", 0))
		portfolio_list.add_item("%s   %d shares   %s  (%s%s)" % [str(h.get("company", "")), int(h.get("shares", 0)), _money(h.get("value", 0)),
				"+" if gain >= 0 else "-", _money(absf(gain))])
		portfolio_list.set_item_metadata(portfolio_list.item_count - 1, str(h.get("company", "")))
	portfolio_total.text = "Holdings %s   Balance %s" % [_money(portfolio.get("value", 0)), _money(portfolio.get("balance", 0))] if not portfolio.is_empty() else ""


func selected_company() -> String:
	var sel := companies_list.get_selected_items()
	return str(companies_list.get_item_metadata(sel[0])) if sel.size() > 0 else str(company.get("name", ""))


## Selects a company by name in the list (clearing the filter if it hides it).
func select_company(n: String) -> bool:
	for pass_no in 2:
		for i in companies_list.item_count:
			if str(companies_list.get_item_metadata(i)) == n:
				companies_list.select(i)
				companies_list.ensure_current_is_visible()
				_on_company_selected(i)
				return true
		if filter_edit.text == "":
			break
		filter_edit.text = ""
		_show_companies()
	return false


func _on_company_selected(i: int) -> void:
	var n := str(companies_list.get_item_metadata(i))
	var r := _run("econ.company", {"name": n})
	company = r["result"] if r.get("ok", false) else {}
	if company.is_empty():
		details.text = ""
		chart.set_prices([])
	else:
		details.text = "%s  (%s)\n%s, %s   price %s   high %s   low %s   you own %d" % [n, str(company.get("sector", "")),
				str(company.get("status", "")), str(company.get("stress", "")), _money(company.get("price", 0)),
				_money(company.get("high", 0)), _money(company.get("low", 0)), int(company.get("owned", 0))]
		chart.set_prices(company.get("daily", []))
	_quote()


func _on_holding_selected(i: int) -> void:
	select_company(str(portfolio_list.get_item_metadata(i)))


func _quote() -> void:
	quote = {}
	var n := str(company.get("name", ""))
	if n != "":
		var r := _run("stock.quote", {"company": n, "qty": int(qty.value)})
		if r.get("ok", false):
			quote = r["result"]
	if quote.is_empty():
		quote_label.text = ""
	else:
		quote_label.text = "%d at %s each + fee %s = %s   (you can afford %d)" % [int(quote.get("qty", 0)), _money(quote.get("fill", 0)),
				_money(quote.get("fee", 0)), _money(quote.get("cost", 0)), int(quote.get("max_affordable", 0))]
	_update_buttons()


func _update_buttons() -> void:
	var has := not company.is_empty()
	var trading: bool = company.get("trading", false)
	buy_button.disabled = not (has and trading)
	sell_button.disabled = not (has and trading and int(company.get("owned", 0)) > 0)


func _trade(buy: bool) -> void:
	var n := str(company.get("name", ""))
	if n == "":
		_set_status("no_selection", "Select a company first")
		return
	var r := _run("stock.buy" if buy else "stock.sell", {"company": n, "qty": int(qty.value)})
	if r.get("ok", false):
		var res: Dictionary = r["result"]
		_set_status("", "%s %d %s shares for %s. You now own %d." % ["Bought" if buy else "Sold", absi(int(res.get("qty", 0))), n,
				_money(absf(float(res.get("cost", 0)))), int(res.get("owned", 0))])
	else:
		var err: Dictionary = r.get("error", {})
		_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))
	refresh()


func _set_status(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


func _money(v: Variant) -> String:
	var f := float(v)
	return "%d c" % int(roundf(f)) if absf(f) >= 100.0 else "%.2f c" % f


## Bot: state | list [filter] | select <company> | qty <n> | buy | sell | portfolio | refresh
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	var rest := " ".join(words.slice(1)) if words.size() > 1 else ""
	match cmd:
		"state":
			return "summary=%s\ncompanies=%d\nshown=%d\nselected=%s\nchart=%d\nqty=%d\nquote_cost=%d\nbuy_enabled=%d\nsell_enabled=%d\nholdings=%d\ncode=%s\nstatus=%s\nrefreshes=%d\n" % [
					summary.text, companies.size(), companies_list.item_count, str(company.get("name", "")), chart.prices.size(), int(qty.value),
					int(quote.get("cost", 0)), int(not buy_button.disabled), int(not sell_button.disabled), holdings.size(),
					str(status.get_meta("code", "")), status.text, refreshes]
		"list":
			filter_edit.text = rest
			_show_companies()
			var out := ""
			for i in companies_list.item_count:
				out += companies_list.get_item_text(i) + "\n"
			return out
		"select":
			if rest == "":
				return "error: select <company>\n"
			if not select_company(rest):
				return "error: no company '%s'\n" % rest
			return details.text + "\n" + quote_label.text + "\n"
		"qty":
			if rest == "" or int(rest) < 1:
				return "error: qty <n>\n"
			qty.value = int(rest)
			return quote_label.text + "\n"
		"buy", "sell":
			var b := buy_button if cmd == "buy" else sell_button
			if b.disabled:
				return "error: %s is disabled\n" % cmd
			b.pressed.emit()
			return "code=%s\nstatus=%s\n" % [str(status.get_meta("code", "")), status.text]
		"portfolio":
			var out := ""
			for i in portfolio_list.item_count:
				out += portfolio_list.get_item_text(i) + "\n"
			return out + portfolio_total.text + "\n"
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
	return "error: unknown market command '%s' (state|list|select|qty|buy|sell|portfolio|refresh)\n" % cmd
