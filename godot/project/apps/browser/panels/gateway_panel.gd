extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): Uplink's gateway screens.
## - "nearestgateway": the local gateway map from registration (Uplink Public Access Server). Lists the
##   cities (nearestgateway.list); Use this city clicks the city on the map (nearestgateway.select): your
##   gateway moves there and the screen goes on.
## - "changegateway": the gateway exchange (Uplink Internal Services, Gateway upgrades). Lists the models
##   with their price after part exchange (changegateway.list); a row shows it (changegateway.select);
##   Upgrade asks to confirm (changegateway.upgrade); Proceed pays and orders it, Cancel goes back
##   (changegateway.confirm).
## When Upgrade is disabled the line above the buttons says why (no gateway picked, it is yours, not enough credits).
## Bot (ui app browser <word>): cities | city <index|name> | gateways | gateway <index|name> | upgrade | order (Proceed) | dontorder (Cancel). Not proceed/cancel: the Browser's high-security gate uses those words.
## State: gateway_mode (nearest|change), cities / gateway_current_city, or gateways, gateway_selected,
## gateway_price, gateway_confirming, gateway_pending.

var mode := ""               # nearest | change
var header: Label
var info: Label
var items: ItemList
var rows: Array = []         # cities or gateways as listed
var details: Label           # the shown gateway's stats and description / the confirm text
var why: Label               # why Upgrade is disabled
var buttons: HBoxContainer
var use_button: Button       # nearest: Use this city
var upgrade_button: Button
var proceed_button: Button
var cancel_button: Button
var data := {}               # nearestgateway.list / changegateway.list
var _filling := false


func _init() -> void:
	super._init()
	name = "GatewayPanel"
	header = label("", "HeaderLabel")
	header.name = "GatewayHeader"
	add_child(header)
	info = label("", "DimLabel")
	info.name = "GatewayInfo"
	add_child(info)
	items = ItemList.new()
	items.name = "GatewayList"
	items.size_flags_vertical = Control.SIZE_EXPAND_FILL
	items.custom_minimum_size = Vector2(0, 160)
	items.item_selected.connect(_on_selected)
	items.item_activated.connect(func(_i: int) -> void:
		if mode == "nearest":
			use_city())
	add_child(items)
	details = label("")
	details.name = "GatewayDetails"
	add_child(details)
	why = label("")
	why.name = "UpgradeWhy"
	why.visible = false
	add_child(why)
	buttons = HBoxContainer.new()
	buttons.add_theme_constant_override("separation", Tokens.SPACE_S)
	use_button = button("Use this city", "Make the selected city your local gateway (as clicking it on the map does)", use_city)
	use_button.name = "UseCity"
	use_button.theme_type_variation = "AccentButton"
	buttons.add_child(use_button)
	upgrade_button = button("Upgrade", "Exchange your gateway for the one shown", upgrade)
	upgrade_button.theme_type_variation = "AccentButton"
	buttons.add_child(upgrade_button)
	proceed_button = button("Proceed", "Pay and have Uplink prepare the new gateway (about a day)", func() -> void: confirm(true))
	proceed_button.theme_type_variation = "AccentButton"
	buttons.add_child(proceed_button)
	cancel_button = button("Cancel", "Keep your gateway", func() -> void: confirm(false))
	buttons.add_child(cancel_button)
	add_child(buttons)
	_restyle()


func _notification(what: int) -> void:
	if what == NOTIFICATION_THEME_CHANGED and why != null:
		_restyle()


func _restyle() -> void:
	why.add_theme_color_override("font_color", Tokens.c("warning"))


func kinds() -> PackedStringArray:
	return PackedStringArray(["nearestgateway", "changegateway"])


func show_screen(screen: Dictionary, _first: bool) -> void:
	mode = "nearest" if str(screen.get("kind", "")) == "nearestgateway" else "change"
	_read()


func _read() -> void:
	_filling = true
	items.clear()
	rows = []
	var r := run("nearestgateway.list" if mode == "nearest" else "changegateway.list")
	data = r["result"] if r.get("ok", false) else {}
	if mode == "nearest":
		header.text = "Choose your local gateway"
		info.text = "Uplink has offices around the world. You dial into this one whenever you use Uplink."
		rows = data.get("cities", [])
		for c: Dictionary in rows:
			var bonus := str(c.get("bonus", ""))
			items.add_item("%s, %s%s" % [str(c.get("city", "")), str(c.get("country", "")), "   (current)" if c.get("current", false) else ""])
			items.set_item_tooltip(items.item_count - 1, bonus if bonus != "" else "No starting bonus")
			if c.get("current", false):
				items.set_item_custom_fg_color(items.item_count - 1, Tokens.c("success"))
		details.text = ""
	else:
		header.text = "Exchange your gateway"
		var confirming: bool = data.get("confirming", false)
		var pending: Dictionary = data.get("pending", {})
		info.text = "Balance %d c. Your gateway: %s.%s" % [int(data.get("balance", 0)), str(data.get("current", "")).strip_edges(),
				("  Exchange for %s under way (ready %s)." % [str(pending.get("name", "")).strip_edges(), str(pending.get("date", ""))]) if not pending.is_empty() else ""]
		rows = data.get("gateways", [])
		for g: Dictionary in rows:
			items.add_item("%s   %d c%s" % [str(g.get("name", "")).strip_edges(), int(g.get("price", 0)), "   (yours)" if g.get("current", false) else ""])
			var i := items.item_count - 1
			if not g.get("affordable", false):
				items.set_item_custom_fg_color(i, Tokens.c("text_disabled"))
				items.set_item_tooltip(i, "You cannot afford this one")
		var sel := int(data.get("selected", -1))
		for i in rows.size():
			if int(rows[i].get("index", -1)) == sel:
				items.select(i)
				items.ensure_current_is_visible()
		items.visible = not confirming
		details.text = _confirm_text() if confirming else _gateway_text(_shown())
	items.visible = mode == "nearest" or not data.get("confirming", false)
	_filling = false
	_update_buttons()


func _shown() -> Dictionary:
	var sel := int(data.get("selected", -1))
	for g: Dictionary in rows:
		if int(g.get("index", -1)) == sel:
			return g
	return {}


func _gateway_text(g: Dictionary) -> String:
	if g.is_empty():
		return ""
	return "%s\nMax CPUs %d   Max memory %d Gq   Max security %d   Bandwidth %d Gqs\n%s" % [str(g.get("name", "")).strip_edges(),
			int(g.get("maxcpus", 0)), int(g.get("maxmemory", 0)), int(g.get("maxsecurity", 0)), int(g.get("bandwidth", 0)), str(g.get("description", ""))]


func _confirm_text() -> String:
	var g := _shown()
	var price := int(data.get("price", 0))
	var money := ("This exchange costs %d credits." % price) if price > 0 else ("You get %d credits back." % -price)
	return "Part-exchange your gateway for a %s? %s Uplink copies your hardware and memory to the new gateway; " % [str(g.get("name", "")).strip_edges(), money] \
			+ "it is ready in about 24 hours, then log off and back on.%s" % (" Downgrading may lose software or hardware." if price < 0 else "")


func _update_buttons() -> void:
	var confirming: bool = mode == "change" and data.get("confirming", false)
	var sel := items.get_selected_items()
	use_button.visible = mode == "nearest"
	use_button.disabled = sel.size() == 0
	upgrade_button.visible = mode == "change" and not confirming
	var g := _shown()
	upgrade_button.disabled = g.is_empty() or not g.get("affordable", false)
	why.text = upgrade_reason(g, data) if upgrade_button.visible and upgrade_button.disabled else ""
	why.visible = why.text != ""
	proceed_button.visible = confirming
	cancel_button.visible = confirming


## Why Upgrade cannot be pressed for gateway g (changegateway.list row) with the list's data.
static func upgrade_reason(g: Dictionary, d: Dictionary) -> String:
	if g.is_empty():
		return "Select a gateway to see its price after part exchange."
	if g.get("current", false):
		return "This is the gateway you have."
	if not g.get("affordable", false):
		var price := int(g.get("price", 0))
		var bal := int(d.get("balance", 0))
		return "Not enough credits: this exchange costs %d c and you have %d c (%d c short)." % [price, bal, maxi(price - bal, 0)]
	return ""


func _on_selected(i: int) -> void:
	if _filling or i < 0 or i >= rows.size():
		return
	if mode == "change":
		var r := run("changegateway.select", {"index": int(rows[i].get("index", i))})
		if not r.get("ok", false):
			fail(r)
		_read()
	else:
		_update_buttons()


func use_city() -> void:
	var sel := items.get_selected_items()
	if mode != "nearest" or sel.size() == 0:
		return
	var c: Dictionary = rows[sel[0]]
	var r := run("nearestgateway.select", {"index": int(c.get("index", -1))})
	if r.get("ok", false):
		set_status("", "Your gateway is now in %s." % str(r["result"].get("selected", "")))
	else:
		fail(r)
	reload()


func upgrade() -> void:
	var r := run("changegateway.upgrade")
	if r.get("ok", false):
		set_status("", "")
	else:
		fail(r)
	_read()


func confirm(proceed: bool) -> void:
	var r := run("changegateway.confirm", {"proceed": proceed})
	if r.get("ok", false):
		set_status("", ("Ordered: Uplink is preparing your new gateway." if r["result"].get("ordered", false) else "Exchange cancelled."))
	else:
		fail(r)
	_read()


func _pick(want: String, key: String) -> int:
	for i in rows.size():
		if (want.is_valid_int() and int(want) == int(rows[i].get("index", -1))) or str(rows[i].get(key, "")).strip_edges().to_lower() == want.to_lower():
			return i
	return -1


func state() -> String:
	var out := "gateway_mode=%s\n" % mode
	if mode == "nearest":
		var cur := ""
		for c: Dictionary in rows:
			if c.get("current", false):
				cur = str(c.get("city", ""))
		var sel := items.get_selected_items()
		return out + "cities=%d\ngateway_current_city=%s\ngateway_city_selected=%s\n" % [rows.size(), cur,
				str(rows[sel[0]].get("city", "")) if sel.size() > 0 else ""]
	var pending: Dictionary = data.get("pending", {})
	return out + "gateways=%d\ngateway_selected=%s\ngateway_price=%d\ngateway_confirming=%d\ngateway_pending=%s\ngateway_upgrade_enabled=%d\ngateway_why=%s\n" % [
			rows.size(), str(_shown().get("name", "")).strip_edges(), int(data.get("price", 0)), int(data.get("confirming", false)),
			str(pending.get("name", "")).strip_edges(), int(upgrade_button.visible and not upgrade_button.disabled), why.text]


func bot(words: PackedStringArray) -> String:
	var arg := " ".join(words.slice(1))
	match words[0] if words.size() > 0 else "":
		"cities", "gateways":
			var out := ""
			for i in items.item_count:
				out += "%d|%s\n" % [int(rows[i].get("index", i)), items.get_item_text(i)]
			return out
		"city":
			var i := _pick(arg, "city") if mode == "nearest" else -1
			if i < 0:
				return "error: city <index|name> on the gateway map (see cities)\n"
			items.select(i)
			items.item_selected.emit(i)
			return press(use_button, "use this city")
		"gateway":
			var i := _pick(arg, "name") if mode == "change" and items.visible else -1
			if i < 0:
				return "error: gateway <index|name> on the exchange list (see gateways)\n"
			items.select(i)
			items.item_selected.emit(i)
			return browser.bot("state")
		"upgrade":
			return press(upgrade_button, "upgrade")
		"order":
			return press(proceed_button, "proceed")
		"dontorder":
			return press(cancel_button, "cancel")
	return super.bot(words)
