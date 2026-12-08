extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): a bank's View account and Loans screens (remote.screen kinds
## "account" and "loans"), after logging in with an account number and password. Reads bank.account
## (what the classic screen shows, plus the account's statement); Borrow / Repay run bank.loan, which
## presses the screen's own Increase / Decrease loan buttons and its OK (the loan is booked, the bank
## goes back to its account menu). OK leaves the screen as its OK button does.
## Bot words: account | statement | borrow <n> | repay <n> | ok

var info: Dictionary = {}       # the last bank.account result ({} when the screen could not be read)
var code := ""                  # the last bank.account error code ("" = read)

var name_label: Label
var detail_label: Label
var balance_value: Label
var loan_value: Label
var rate_value: Label
var max_title: Label
var max_value: Label
var loan_box: HBoxContainer
var amount_edit: LineEdit
var borrow_button: Button
var repay_button: Button
var statement_title: Label
var statement_list: ItemList
var ok_button: Button


func _init() -> void:
	super._init()
	name = "BankPanel"
	name_label = label("", "HeaderLabel")
	name_label.name = "AccountName"
	add_child(name_label)
	detail_label = label("", "DimLabel")
	detail_label.name = "AccountDetail"
	add_child(detail_label)

	var grid := GridContainer.new()
	grid.name = "Figures"
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", Tokens.SPACE_M)
	grid.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
	grid.add_child(label("Balance", "DimLabel"))
	balance_value = _value("Balance")
	grid.add_child(balance_value)
	grid.add_child(label("Loan", "DimLabel"))
	var loan_row := HBoxContainer.new()
	loan_row.add_theme_constant_override("separation", Tokens.SPACE_S)
	loan_value = _value("Loan")
	loan_row.add_child(loan_value)
	rate_value = label("", "DimLabel")
	rate_value.name = "Rate"
	loan_row.add_child(rate_value)
	grid.add_child(loan_row)
	max_title = label("Credit limit", "DimLabel")
	grid.add_child(max_title)
	max_value = _value("MaxLoan")
	max_value.tooltip_text = "The largest loan your credit rating allows here"
	grid.add_child(max_value)
	add_child(grid)
	# Grid cells shrink to their minimum width, and a word-wrapping label's minimum is one letter:
	# "Balance" rendered one letter per line and pushed Borrow / Repay below the window (s3 F8).
	for c in grid.get_children():
		if c is Label:
			(c as Label).autowrap_mode = TextServer.AUTOWRAP_OFF
	rate_value.autowrap_mode = TextServer.AUTOWRAP_OFF

	loan_box = HBoxContainer.new()
	loan_box.name = "LoanControls"
	loan_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	amount_edit = LineEdit.new()
	amount_edit.name = "Amount"
	amount_edit.text = "100"
	amount_edit.placeholder_text = "Amount (steps of 100c)"
	amount_edit.tooltip_text = "How much to borrow or pay back, in steps of 100 credits"
	amount_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	loan_box.add_child(amount_edit)
	borrow_button = button("Borrow", "Take out a larger loan (Increase loan, then OK)", func() -> void: change_loan(1))
	borrow_button.theme_type_variation = "AccentButton"
	loan_box.add_child(borrow_button)
	repay_button = button("Repay", "Pay off part of the loan from the balance (Decrease loan, then OK)", func() -> void: change_loan(-1))
	loan_box.add_child(repay_button)
	add_child(loan_box)

	statement_title = label("Statement", "DimLabel")
	add_child(statement_title)
	statement_list = ItemList.new()
	statement_list.name = "Statement"
	statement_list.tooltip_text = "Transfers in and out of this account, newest last"
	statement_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	statement_list.custom_minimum_size = Vector2(0, 96)
	add_child(statement_list)

	var bar := HBoxContainer.new()
	var gap := Control.new()
	gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bar.add_child(gap)
	ok_button = button("OK", "Return to the account menu", close_screen)
	bar.add_child(ok_button)
	add_child(bar)


func _value(n: String) -> Label:
	var l := Label.new()
	l.name = n
	l.add_theme_color_override("font_color", Tokens.c("text"))
	return l


func kinds() -> PackedStringArray:
	return PackedStringArray(["account", "loans"])


func show_screen(_screen: Dictionary, _first: bool) -> void:
	var r := run("bank.account")
	info = r["result"] if r.get("ok", false) else {}
	code = "" if r.get("ok", false) else str(r.get("error", {}).get("code", "error"))
	var loans := str(info.get("kind", "")) == "loans"
	if info.is_empty():
		name_label.text = "Account unavailable"
		detail_label.text = str(r.get("error", {}).get("message", ""))
	else:
		name_label.text = str(info.get("name", ""))
		detail_label.text = "Account %s   %s" % [str(info.get("account", "")), str(info.get("computer", ""))]
	balance_value.text = "%dc" % int(info.get("balance", 0)) if not info.is_empty() else "-"
	loan_value.text = "%dc" % int(info.get("loan", 0)) if not info.is_empty() else "-"
	loan_value.add_theme_color_override("font_color", Tokens.c("warning") if int(info.get("loan", 0)) > 0 else Tokens.c("text"))
	rate_value.text = str(info.get("rate", ""))
	max_title.visible = loans
	max_value.visible = loans
	max_value.text = "%dc" % int(info.get("max_loan", 0))
	loan_box.visible = loans
	borrow_button.disabled = not loans or int(info.get("loan", 0)) >= int(info.get("max_loan", 0))
	repay_button.disabled = not loans or int(info.get("loan", 0)) <= 0
	statement_list.clear()
	for row: Dictionary in info.get("statement", []):
		statement_list.add_item("%s   %s" % [str(row.get("date", "")), str(row.get("text", "")).strip_edges().replace("\n", "  ")])
	statement_title.visible = not loans
	statement_list.visible = not loans
	ok_button.disabled = info.is_empty() and code != "no_account"


## sign 1 = borrow, -1 = repay the amount typed.
func change_loan(sign: int) -> void:
	var t := amount_edit.text.strip_edges()
	if not t.is_valid_int() or int(t) <= 0:
		set_status("bad_amount", "Type an amount in steps of 100c")
		return
	var amount := int(t) * sign
	var r := run("bank.loan", {"amount": amount})
	if r.get("ok", false):
		var res: Dictionary = r["result"]
		set_status("", "%s %dc. Loan now %dc, balance %dc." % ["Borrowed" if sign > 0 else "Paid back", abs(amount), int(res.get("loan", 0)), int(res.get("balance", 0))])
	else:
		fail(r)
	reload()


func close_screen() -> void:
	# On the Loans screen OK books what was pressed; bank.loan 0 presses only OK.
	var r := run("bank.loan", {"amount": 0}) if str(info.get("kind", "")) == "loans" else run("remote.back")
	if r.get("ok", false):
		set_status("", "")
	else:
		fail(r)
	reload()


func state() -> String:
	return "bank_kind=%s\nbank_code=%s\nbank_name=%s\nbank_account=%s\nbank_balance=%d\nbank_loan=%d\nbank_rate=%s\nbank_max_loan=%d\nbank_pending=%d\nbank_statement=%d\nborrow_enabled=%d\nrepay_enabled=%d\n" % [
			str(info.get("kind", "")), code, name_label.text, str(info.get("account", "")), int(info.get("balance", 0)), int(info.get("loan", 0)),
			rate_value.text, int(info.get("max_loan", 0)), int(info.get("pending", 0)), statement_list.item_count,
			int(loan_box.visible and not borrow_button.disabled), int(loan_box.visible and not repay_button.disabled)]


func bot(words: PackedStringArray) -> String:
	var cmd := words[0] if words.size() > 0 else ""
	match cmd:
		"account":
			return state()
		"statement":
			var out := ""
			for i in statement_list.item_count:
				out += "%d|%s\n" % [i, statement_list.get_item_text(i)]
			return out
		"borrow", "repay":
			if words.size() < 2:
				return "error: %s <amount>\n" % cmd
			amount_edit.text = words[1]
			return press(borrow_button if cmd == "borrow" else repay_button, cmd)
		"ok":
			return press(ok_button, "ok")
	return "error: unknown command '%s' on this screen (account|statement|borrow|repay|ok)\n" % cmd
