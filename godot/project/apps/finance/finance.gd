extends VBoxContainer
## ReImagined (Godot front end): the Finance app (apps.json id "finance"). The agent's bank
## accounts with balances and loans, money transfers and opening an account, through the
## CoreClient only: bank.accounts, bank.transfer, bank.open (docs/reimagined/COMMANDS.md).
## As on the bank's own screens, a transfer or a new account needs a connection to that bank
## (the Connection app); the buttons say so while there is none.
## Bot: "ui app finance <args>", see bot(). The bot fills the same fields and presses the same
## buttons a player does.

const Tokens := preload("res://shell/theme/tokens.gd")

var client: Node = null
var desktop: Control = null

var total_label: Label
var accounts_list: ItemList
var bank_label: Label
var to_ip: LineEdit
var to_account: LineEdit
var amount: SpinBox
var transfer_button: Button
var open_name: LineEdit
var open_password: LineEdit
var open_button: Button
var status: Label
var _sent := {}     # the last transfer the status line reports: text, key, account, left (balance after)

var accounts: Array = []        # bank.accounts items
var connected_bank := ""        # ip of the bank connected to, "" when none
var refreshes := 0
var _shown_bank := "-"


func _init() -> void:
	name = "FinanceApp"
	add_theme_constant_override("separation", Tokens.SPACE_S)
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL

	var top := HBoxContainer.new()
	var title := Label.new()
	title.text = "Finance"
	title.theme_type_variation = "HeaderLabel"
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	top.add_child(title)
	total_label = Label.new()
	total_label.name = "Total"
	total_label.theme_type_variation = "DimLabel"
	top.add_child(total_label)
	var refresh_button := Button.new()
	refresh_button.name = "Refresh"
	refresh_button.text = "Refresh"
	refresh_button.tooltip_text = "Read the accounts again"
	refresh_button.pressed.connect(refresh)
	top.add_child(refresh_button)
	add_child(top)

	accounts_list = ItemList.new()
	accounts_list.name = "Accounts"
	accounts_list.tooltip_text = "Your bank accounts; select one to move money out of it"
	accounts_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	accounts_list.item_selected.connect(func(_i: int) -> void: _update_buttons())
	add_child(accounts_list)

	bank_label = Label.new()
	bank_label.name = "Bank"
	bank_label.theme_type_variation = "DimLabel"
	bank_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(bank_label)

	var tr := HBoxContainer.new()
	tr.name = "TransferRow"
	tr.add_theme_constant_override("separation", Tokens.SPACE_S)
	to_ip = _field("ToIp", "Bank IP", "IP of the bank that holds the target account")
	to_account = _field("ToAccount", "Account", "Target account number")
	tr.add_child(to_ip)
	tr.add_child(to_account)
	amount = SpinBox.new()
	amount.name = "Amount"
	amount.min_value = 1
	amount.max_value = 100000000
	amount.value = 100
	amount.suffix = "c"
	amount.tooltip_text = "Amount to move"
	tr.add_child(amount)
	transfer_button = Button.new()
	transfer_button.name = "Transfer"
	transfer_button.text = "Transfer"
	transfer_button.tooltip_text = "Move the money out of the selected account"
	transfer_button.pressed.connect(transfer)
	tr.add_child(transfer_button)
	add_child(tr)

	var op := HBoxContainer.new()
	op.name = "OpenRow"
	op.add_theme_constant_override("separation", Tokens.SPACE_S)
	open_name = _field("OpenName", "New account name", "Name for a new account at the bank you are connected to")
	open_password = _field("OpenPassword", "Password", "Password for the new account")
	open_password.secret = true
	op.add_child(open_name)
	op.add_child(open_password)
	open_button = Button.new()
	open_button.name = "OpenAccount"
	open_button.text = "Open account"
	open_button.tooltip_text = "Open an account at the bank you are connected to"
	open_button.pressed.connect(open_account)
	op.add_child(open_button)
	add_child(op)

	status = Label.new()
	status.name = "Status"
	status.theme_type_variation = "DimLabel"
	status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(status)
	_set_status("", "")


func _field(node_name: String, hint: String, tip: String) -> LineEdit:
	var e := LineEdit.new()
	e.name = node_name
	e.placeholder_text = hint
	e.tooltip_text = tip
	e.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	return e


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
		"bank.transfer", "bank.opened", "agent.balance", "agent.transaction", "connection.changed", "session.started":
			refresh()


func _process(_delta: float) -> void:
	# the bank connection can change without an event this app hears (e.g. a trace)
	if client != null and Engine.get_process_frames() % 30 == 0:
		var r: Dictionary = client.result("bank.accounts")
		if str(r.get("connected_bank", "")) != _shown_bank:
			refresh()


## Re-reads the accounts, keeping the selection by account.
func refresh() -> void:
	refreshes += 1
	var keep := _selected_key()
	var r: Dictionary = client.result("bank.accounts") if client != null else {}
	accounts = r.get("items", [])
	connected_bank = str(r.get("connected_bank", ""))
	_shown_bank = connected_bank
	accounts_list.clear()
	for a: Dictionary in accounts:
		var text := "%s   #%s   %s" % [a.get("bank", ""), a.get("account", ""), _money(a.get("balance", 0))]
		if int(a.get("loan", 0)) > 0:
			text += "   (loan %s)" % _money(a.get("loan", 0))
		accounts_list.add_item(text)
		accounts_list.set_item_metadata(accounts_list.item_count - 1, _key(a))
	for i in accounts_list.item_count:
		if str(accounts_list.get_item_metadata(i)) == keep:
			accounts_list.select(i)
	if accounts_list.get_selected_items().is_empty() and accounts_list.item_count > 0:
		accounts_list.select(0)
	total_label.text = "Total %s" % _money(r.get("total", 0))
	if connected_bank == "":
		bank_label.text = "Not connected to a bank. Connect to one to move money or open an account."
	else:
		var bank_name := connected_bank
		for a: Dictionary in accounts:
			if str(a.get("ip", "")) == connected_bank:
				bank_name = str(a.get("bank", connected_bank))
		bank_label.text = "Connected to %s (%s)" % [bank_name, connected_bank]
		if to_ip.text == "":
			to_ip.text = connected_bank
	_follow_sent()
	_update_buttons()


func _key(a: Dictionary) -> String:
	return "%s %s" % [a.get("ip", ""), a.get("account", "")]


func _selected() -> Dictionary:
	var sel := accounts_list.get_selected_items()
	return accounts[sel[0]] if not sel.is_empty() and sel[0] < accounts.size() else {}


func _selected_key() -> String:
	var a := _selected()
	return _key(a) if not a.is_empty() else ""


func _update_buttons() -> void:
	var a := _selected()
	var at_bank := not a.is_empty() and str(a.get("ip", "")) == connected_bank
	transfer_button.disabled = not at_bank
	transfer_button.tooltip_text = "Move the money out of the selected account" if at_bank \
			else "Connect to the bank that holds the selected account first"
	open_button.disabled = connected_bank == ""


func transfer() -> void:
	var a := _selected()
	if a.is_empty():
		_set_status("no_selection", "Select an account first")
		return
	var r: Dictionary = client.run("bank.transfer", {"from_ip": str(a["ip"]), "from_account": str(a["account"]),
			"to_ip": to_ip.text.strip_edges(), "to_account": to_account.text.strip_edges(), "amount": int(amount.value)})
	if r.get("ok", false):
		_sent = {"text": "Sent %s to %s." % [_money(int(amount.value)), to_account.text.strip_edges()],
				"key": _key(a), "account": str(a["account"]), "left": int(r["result"].get("balance", 0))}
		_set_status("", _sent_text(int(_sent["left"])))
	else:
		_report(r)
	refresh()


## The last transfer's line, with the balance the account row shows now: "Sent 100 c to X. 2100 c left
## in #Y." right after; once more money lands (a mission pays), "#Y now holds 2600 c." (R5: the line
## kept the old balance while the row moved on).
func _sent_text(balance: int) -> String:
	var t := str(_sent.get("text", ""))
	if balance == int(_sent.get("left", 0)):
		return "%s %s left in #%s." % [t, _money(balance), _sent.get("account", "")]
	return "%s #%s now holds %s." % [t, _sent.get("account", ""), _money(balance)]


func _follow_sent() -> void:
	if _sent.is_empty() or str(status.get_meta("code", "")) != "" or not status.text.begins_with(str(_sent["text"])):
		_sent = {}
		return
	for a: Dictionary in accounts:
		if _key(a) == str(_sent["key"]):
			status.text = _sent_text(int(a.get("balance", 0)))
			return


func open_account() -> void:
	var r: Dictionary = client.run("bank.open", {"name": open_name.text.strip_edges(), "password": open_password.text})
	if r.get("ok", false):
		var res: Dictionary = r["result"]
		_set_status("", "Opened account #%s at %s." % [res.get("account", ""), res.get("bank", "")])
		to_account.text = str(res.get("account", ""))
		to_ip.text = str(res.get("ip", ""))
		open_password.text = ""
	else:
		_report(r)
	refresh()


func _report(r: Dictionary) -> void:
	var err: Dictionary = r.get("error", {})
	_set_status(str(err.get("code", "error")), str(err.get("message", "refused")))


func _set_status(code: String, text: String) -> void:
	status.set_meta("code", code)
	status.text = text
	status.add_theme_color_override("font_color", Tokens.c("danger") if code != "" else Tokens.c("text_dim"))


func _money(v: Variant) -> String:
	return "%d c" % int(v)


## Bot: state | accounts | select <n> | to <ip> <account> | amount <n> | transfer
##      | open <name> <password> | refresh
## "transfer" and "open" press the buttons; the outcome is in "state" (code, status).
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			var sel := accounts_list.get_selected_items()
			return "accounts=%d\nselected=%d\nconnected_bank=%s\ntotal=%s\ntransfer_enabled=%d\nopen_enabled=%d\nto=%s %s\namount=%d\ncode=%s\nstatus=%s\nrefreshes=%d\n" % [
				accounts.size(), sel[0] if not sel.is_empty() else -1, connected_bank, total_label.text,
				int(not transfer_button.disabled), int(not open_button.disabled), to_ip.text, to_account.text,
				int(amount.value), str(status.get_meta("code", "")), status.text, refreshes]
		"accounts":
			var out := ""
			for a: Dictionary in accounts:
				out += "%s|%s|%s|%d|%d\n" % [a.get("ip", ""), a.get("account", ""), a.get("bank", ""), int(a.get("balance", 0)), int(a.get("loan", 0))]
			return out
		"select":
			var n := int(words[1]) if words.size() > 1 else 0
			if n < 0 or n >= accounts_list.item_count:
				return "error: no account %d\n" % n
			accounts_list.select(n)
			accounts_list.item_selected.emit(n)
			return "selected=%d\n" % n
		"to":
			if words.size() < 3:
				return "error: usage to <ip> <account>\n"
			to_ip.text = words[1]
			to_account.text = words[2]
			return "to=%s %s\n" % [to_ip.text, to_account.text]
		"amount":
			amount.value = int(words[1]) if words.size() > 1 else 0
			return "amount=%d\n" % int(amount.value)
		"transfer":
			if transfer_button.disabled:
				return "error: transfer disabled (%s)\n" % transfer_button.tooltip_text
			transfer_button.pressed.emit()
			return "code=%s\nstatus=%s\n" % [str(status.get_meta("code", "")), status.text]
		"open":
			if words.size() < 3:
				return "error: usage open <name> <password>\n"
			if open_button.disabled:
				return "error: open disabled (not connected to a bank)\n"
			open_name.text = words[1]
			open_password.text = words[2]
			open_button.pressed.emit()
			return "code=%s\nstatus=%s\n" % [str(status.get_meta("code", "")), status.text]
		"refresh":
			refresh()
			return "refreshed=%d\n" % refreshes
	return "error: unknown finance command '%s' (state|accounts|select|to|amount|transfer|open|refresh)\n" % cmd
