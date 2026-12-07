extends VBoxContainer
## ReImagined (Godot front end): the Uplink software and hardware shop app.
## Talks to the game only through the CoreClient: shop.list / shop.buy for software,
## hardware.list / hardware.buy for gateway parts (docs/reimagined/COMMANDS.md).
## The window is opened by the shell (shell/apps/apps.json id "shop"); shell_ready() hands us
## the desktop. Bot: "ui app shop <args>", see bot() below. The bot drives the same controls a
## player clicks (select a row, press Buy), so a bot test covers the real path.

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null

var tabs: TabContainer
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
var refreshes := 0


func _init() -> void:
	name = "ShopApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var top := HBoxContainer.new()
	var title := Label.new()
	title.text = "Uplink Corporation sales"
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

	# ---- software ----
	var sw := HBoxContainer.new()
	sw.name = "Software"
	sw.add_theme_constant_override("separation", Tokens.SPACE_M)
	sw_list = ItemList.new()
	sw_list.name = "SoftwareList"
	sw_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	sw_list.size_flags_stretch_ratio = 1.4
	sw_list.item_selected.connect(func(_i: int) -> void: _show_software())
	sw.add_child(sw_list)
	var sw_side := VBoxContainer.new()
	sw_side.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	sw_version = OptionButton.new()
	sw_version.name = "Version"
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
		"shop.bought", "agent.transaction", "session.started":
			refresh()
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
			hw_list.set_item_custom_fg_color(hw_list.item_count - 1, Tokens.TEXT_DISABLED)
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
			desktop.notify.notify("Purchase", status.text, "success", {"app": "shop"})
	else:
		var err: Dictionary = r.get("error", {})
		status.text = str(err.get("message", err.get("code", "error")))
	status.set_meta("code", "ok" if r.get("ok", false) else str(r.get("error", {}).get("code", "")))
	refresh()


## Bot: state | list software|hardware | select software <title> [version] | select hardware <title> | buy
## "buy" presses the Purchase button of the open tab; the result is in "state" (status, code).
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			return "tab=%s\nsoftware=%d\nhardware=%d\npending=%d\nselected=%s\nbuy_enabled=%d\ncode=%s\nstatus=%s\nbalance=%s\n" % [
				"software" if tabs.current_tab == 0 else "hardware", software.size(), hardware.size(), pending.size(),
				_selected_title(sw_list if tabs.current_tab == 0 else hw_list),
				int(not (sw_buy if tabs.current_tab == 0 else hw_buy).disabled),
				str(status.get_meta("code", "")), status.text, balance_label.text]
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
			tabs.current_tab = 1 if hw else 0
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
			var button := sw_buy if tabs.current_tab == 0 else hw_buy
			if button.disabled:
				return "error: Purchase is disabled\n" + bot("state")
			button.pressed.emit()
			return bot("state")
	return "error: unknown shop command '%s'\n" % cmd
