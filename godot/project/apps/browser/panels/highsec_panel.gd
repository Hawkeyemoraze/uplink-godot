extends "res://apps/browser/panels/gate_base.gd"
## ReImagined (Godot front end): the high-security gate ("Authorisation required", remote.screen kind
## "highsecurity", in front of the Global Criminal Database, central mainframes and the like). One card
## row per security system (highsec.systems): what passing it takes, Locked / Passed, and Open, which
## goes to that system's screen (highsec.open: a login, the cypher, the voice print or a Security v2
## puzzle); passing it comes back here. Proceed (highsec.proceed) once every system is passed.
## Bot (ui app browser <word>): open <n|system name> | rows (n|name   Locked/Passed) | gate | proceed.
## State: highsec_passed=<n>, highsec_total=<n>, highsec.<i>=<name>|<kind>|<passed 0/1>.

const KINDS := {
	"userid": ["key", "info", "User ID and password"],
	"password": ["key", "info", "Password"],
	"cypher": ["cypher", "app:tools", "Elliptic-curve cypher"],
	"voice": ["voice", "app:mail", "Voice print identification"],
	"puzzle": ["puzzle", "app:gateway", "Security v2 system"],
}

var list_box: VBoxContainer
var open_buttons := {}       # system index -> its Open button


func _init() -> void:
	super._init()
	name = "HighSecurityPanel"
	var card := PanelContainer.new()
	card.name = "Systems"
	card.theme_type_variation = "GroupBox"
	list_box = VBoxContainer.new()
	list_box.name = "SystemRows"
	list_box.add_theme_constant_override("separation", 0)
	card.add_child(list_box)
	body.add_child(card)


func kinds() -> PackedStringArray:
	return PackedStringArray(["highsecurity"])


func gate_kind() -> String:
	return "highsecurity"


func _glyph() -> String:
	return "shield"


func _tint() -> String:
	return "danger"


func _proceed_cmd() -> String:
	return "highsec.proceed"


func systems() -> Array:
	return view.get("systems", [])


func _read() -> void:
	var r := run("highsec.systems")
	var was := JSON.stringify(view)
	view = r["result"] if r.get("ok", false) else {}
	var all := systems()
	var n := int(view.get("passed", 0))
	heading.text = "Security systems"
	blurb.text = "%s is protected by %d security system%s. Pass each one to get in." % [
			str(view.get("computer", "This computer")), all.size(), "" if all.size() == 1 else "s"]
	info.text = "Pass every system to get in (%d of %d passed). Choose a system and press Open." % [n, all.size()]
	set_progress(100.0 * n / all.size() if all.size() > 0 else 0.0)
	if view.get("all_passed", false):
		set_pill("Unlocked", "success")
	else:
		set_pill("%d of %d" % [n, all.size()], "warning" if n > 0 else "danger")
	proceed_button.disabled = not view.get("all_passed", false)
	proceed_button.tooltip_text = "Every system is passed: go on to the computer" if not proceed_button.disabled \
			else "Pass every system first"
	if JSON.stringify(view) != was:
		_rows()


func _rows() -> void:
	for c in list_box.get_children():
		list_box.remove_child(c)
		c.queue_free()
	open_buttons = {}
	var all := systems()
	for i in all.size():
		var s: Dictionary = all[i]
		var idx := int(s.get("index", i))
		var passed: bool = s.get("passed", false)
		var k: Array = KINDS.get(str(s.get("kind", "")), ["lock", "warning", "Security system"])
		if i > 0:
			var sep := HSeparator.new()
			sep.add_theme_constant_override("separation", 1)
			list_box.add_child(sep)
		var row := HBoxContainer.new()
		row.name = "System%d" % idx
		row.add_theme_constant_override("separation", Tokens.SPACE_M)
		var margin := MarginContainer.new()
		for side in ["left", "right", "top", "bottom"]:
			margin.add_theme_constant_override("margin_" + side, Tokens.SPACE_S if side in ["top", "bottom"] else Tokens.SPACE_M)
		margin.add_child(row)
		row.add_child(Art.make_glyph("check" if passed else str(k[0]), "success" if passed else str(k[1]), 30))
		var words := VBoxContainer.new()
		words.add_theme_constant_override("separation", 0)
		words.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var nm := label(str(s.get("name", "")))
		nm.autowrap_mode = TextServer.AUTOWRAP_OFF
		nm.clip_text = true
		words.add_child(nm)
		var sub := label(str(k[2]) + ("   Passed at level %d" % int(s.get("level", 0)) if passed else ""), "DimLabel")
		sub.autowrap_mode = TextServer.AUTOWRAP_OFF
		words.add_child(sub)
		row.add_child(words)
		var st := label("Passed" if passed else "Locked")
		st.name = "State%d" % idx
		st.autowrap_mode = TextServer.AUTOWRAP_OFF
		st.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		st.add_theme_color_override("font_color", Tokens.c("success") if passed else Tokens.c("danger"))
		row.add_child(st)
		var b := button("Open", "Go to this system's screen" if not passed else "Already passed",
				func() -> void: act("highsec.open", {"index": idx}))
		b.name = "Open%d" % idx
		b.disabled = passed
		b.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		row.add_child(b)
		open_buttons[idx] = b
		list_box.add_child(margin)


func rows_text() -> String:
	var out := ""
	var all := systems()
	for i in all.size():
		out += "%d|%s   %s\n" % [i, str(all[i].get("name", "")), "Passed" if all[i].get("passed", false) else "Locked"]
	return out


func row_count() -> int:
	return systems().size()


func state() -> String:
	var out := "highsec_passed=%d\nhighsec_total=%d\n" % [int(view.get("passed", 0)), systems().size()]
	for s: Dictionary in systems():
		out += "highsec.%d=%s|%s|%d\n" % [int(s.get("index", 0)), str(s.get("name", "")), str(s.get("kind", "")), int(s.get("passed", false))]
	return out


func _bot(words: PackedStringArray) -> String:
	if words.size() > 0 and words[0] == "open":
		var want := " ".join(words.slice(1))
		var all := systems()
		var at := -1
		if want.is_valid_int() and int(want) >= 0 and int(want) < all.size():
			at = int(want)
		else:
			for i in all.size():
				if str(all[i].get("name", "")).to_lower() == want.to_lower():
					at = i
		if at < 0:
			return "error: no option '%s'\n" % want
		var idx := int(all[at].get("index", at))
		if not open_buttons.has(idx):
			return "error: no option '%s'\n" % want
		var b: Button = open_buttons[idx]
		return press(b, "open")
	return super._bot(words)
