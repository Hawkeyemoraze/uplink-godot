extends "res://apps/browser/panels/panel_base.gd"
## ReImagined (Godot front end): Browser panel for the information screens.
##   companyinfo  a public access server's company page (companyinfo.view): director and administrator,
##                their add-number buttons (companyinfo.addlink), the industry
##   contact      the employer conference from the BBS's Contact (contact.view): the lines, the questions
##                as buttons (contact.ask); OK, agreed. takes the mission, No thanks. leaves
##   news         the Uplink news server (news.list): stories, the selected story's text
##   ranking      the agent rankings (uplink.rankings): agents by score, the player's rank
## Bot words: addnumber md|admin | ask <index|question text> | read <row>.

var kind := ""

# companyinfo
var company_box: VBoxContainer
var company_name: Label
var md_label: Label
var admin_label: Label
var md_button: Button
var admin_button: Button
var industry_label: Label
var company := {}

# contact
var contact_box: VBoxContainer
var conference: ItemList
var questions_box: GridContainer
var question_buttons: Array[Button] = []
var mission_label: Label
var contact := {}
var _contact_shown := ""
var _contact_tick := 0.0

# news
var news_box: VBoxContainer
var news_list: ItemList
var news_details: Label
var stories: Array = []

# ranking
var ranking_box: VBoxContainer
var ranking_list: ItemList
var player_rank: Label
var rankings := {}


func _init() -> void:
	super._init()
	name = "InfoPanel"
	_build_company()
	_build_contact()
	_build_news()
	_build_ranking()


func kinds() -> PackedStringArray:
	return PackedStringArray(["companyinfo", "contact", "news", "ranking"])


func _build_company() -> void:
	company_box = VBoxContainer.new()
	company_box.name = "Company"
	company_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	company_name = label("", "HeaderLabel")
	company_name.name = "CompanyName"
	company_box.add_child(company_name)
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", Tokens.SPACE_L)
	grid.add_theme_constant_override("v_separation", Tokens.SPACE_S)
	for pair in [["Managing director", "md"], ["Administrator", "admin"]]:
		var col := VBoxContainer.new()
		col.add_theme_constant_override("separation", Tokens.SPACE_XS)
		col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		col.add_child(label(pair[0].to_upper(), "DimLabel"))
		var info := label("")
		info.name = "Person_" + pair[1]
		col.add_child(info)
		var who: String = pair[1]
		var b := button("Add number", "Add this phone number to your links", func() -> void: add_number(who))
		b.name = "AddNumber_" + who
		b.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
		col.add_child(b)
		grid.add_child(col)
		if who == "md":
			md_label = info
			md_button = b
		else:
			admin_label = info
			admin_button = b
	company_box.add_child(grid)
	industry_label = label("")
	industry_label.name = "Industry"
	company_box.add_child(industry_label)
	add_child(company_box)


func _build_contact() -> void:
	contact_box = VBoxContainer.new()
	contact_box.name = "Contact"
	contact_box.size_flags_vertical = Control.SIZE_EXPAND_FILL
	contact_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	mission_label = label("", "DimLabel")
	mission_label.name = "Mission"
	contact_box.add_child(mission_label)
	conference = ItemList.new()
	conference.name = "Conference"
	conference.tooltip_text = "The secure channel to the employer"
	conference.size_flags_vertical = Control.SIZE_EXPAND_FILL
	conference.custom_minimum_size = Vector2(0, 200)
	contact_box.add_child(conference)
	questions_box = GridContainer.new()
	questions_box.name = "Questions"
	questions_box.columns = 2
	questions_box.add_theme_constant_override("h_separation", Tokens.SPACE_S)
	questions_box.add_theme_constant_override("v_separation", Tokens.SPACE_XS)
	contact_box.add_child(questions_box)
	add_child(contact_box)


func _build_news() -> void:
	news_box = VBoxContainer.new()
	news_box.name = "News"
	news_box.size_flags_vertical = Control.SIZE_EXPAND_FILL
	news_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	news_list = ItemList.new()
	news_list.name = "Stories"
	news_list.tooltip_text = "Select a story to read it"
	news_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	news_list.custom_minimum_size = Vector2(0, 160)
	news_list.item_selected.connect(_show_story)
	news_box.add_child(news_list)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.custom_minimum_size = Vector2(0, 120)
	news_details = label("Select a story.")
	news_details.name = "Story"
	news_details.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(news_details)
	news_box.add_child(scroll)
	add_child(news_box)


func _build_ranking() -> void:
	ranking_box = VBoxContainer.new()
	ranking_box.name = "Ranking"
	ranking_box.size_flags_vertical = Control.SIZE_EXPAND_FILL
	ranking_box.add_theme_constant_override("separation", Tokens.SPACE_S)
	ranking_list = ItemList.new()
	ranking_list.name = "Agents"
	ranking_list.tooltip_text = "Uplink agents by score"
	ranking_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	ranking_list.custom_minimum_size = Vector2(0, 200)
	ranking_box.add_child(ranking_list)
	player_rank = label("")
	player_rank.name = "PlayerRank"
	ranking_box.add_child(player_rank)
	add_child(ranking_box)


func show_screen(screen: Dictionary, first: bool) -> void:
	kind = str(screen.get("kind", ""))
	company_box.visible = kind == "companyinfo"
	contact_box.visible = kind == "contact"
	news_box.visible = kind == "news"
	ranking_box.visible = kind == "ranking"
	match kind:
		"companyinfo":
			_show_company()
		"contact":
			if first:
				_contact_shown = ""
			_show_contact()
		"news":
			_show_news(first)
		"ranking":
			_show_ranking()


# ---- company info ----

func _person_text(p: Dictionary) -> String:
	return "%s\n%s\ntel. %s%s" % [str(p.get("name", "")), str(p.get("email", "")), str(p.get("tel", "")),
			"\n(in your links)" if p.get("in_links", false) else ""]


func _show_company() -> void:
	var r := run("companyinfo.view")
	company = r["result"] if r.get("ok", false) else {}
	if not r.get("ok", false):
		fail(r)
	var md: Dictionary = company.get("md", {})
	var admin: Dictionary = company.get("admin", {})
	company_name.text = str(company.get("company", ""))
	md_label.text = _person_text(md)
	admin_label.text = _person_text(admin)
	md_button.visible = md.get("can_add", false)
	admin_button.visible = admin.get("can_add", false)
	var ind := str(company.get("industry_line", ""))
	industry_label.visible = ind != ""
	industry_label.text = ind + ("\n" + str(company.get("industry_about", "")) if str(company.get("industry_about", "")) != "" else "")


func add_number(who: String) -> void:
	var r := run("companyinfo.addlink", {"who": who})
	if r.get("ok", false):
		var p: Dictionary = r["result"].get(who, {})
		set_status("", "Added %s's number (%s) to your links." % [str(p.get("name", "")), str(p.get("tel", ""))])
	else:
		fail(r)
	_show_company()


# ---- contact ----

func _show_contact() -> void:
	var r := run("contact.view")
	contact = r["result"] if r.get("ok", false) else {}
	var lines: Array = []
	for l in contact.get("lines", []):
		lines.append(str(l))
	for l in contact.get("pending", []):
		lines.append(str(l))
	while lines.size() > 0 and str(lines[0]).strip_edges() == "":
		lines.pop_front()
	var key := "\n".join(PackedStringArray(lines))
	if key != _contact_shown:
		_contact_shown = key
		conference.clear()
		for l: String in lines:
			conference.add_item(l if l.strip_edges() != "" else " ", null, false)
			var i := conference.item_count - 1
			if not l.contains(" : "):
				conference.set_item_custom_fg_color(i, Tokens.c("text_dim"))
		if conference.item_count > 0:
			conference.ensure_current_is_visible()
			conference.get_v_scroll_bar().value = conference.get_v_scroll_bar().max_value
	var m: Dictionary = contact.get("mission", {})
	mission_label.text = "%s: %s   %dc" % [str(m.get("employer", "")), str(m.get("description", "")), int(m.get("pay", 0))] if not m.is_empty() \
			else ("The mission is no longer on the board." if contact.get("has_mission", false) else "")
	var qs: Array = contact.get("questions", [])
	var want := PackedStringArray()
	for q: Dictionary in qs:
		want.append("%d|%s" % [int(q.get("index", 0)), str(q.get("text", ""))])
	var have := PackedStringArray()
	for b in question_buttons:
		have.append(str(b.get_meta("q")))
	if want != have:
		for b in question_buttons:
			b.queue_free()
		question_buttons.clear()
		for q: Dictionary in qs:
			var idx := int(q.get("index", 0))
			var b := button(str(q.get("text", "")), "Say this to the employer", func() -> void: ask(idx))
			b.name = "Question%d" % idx
			b.set_meta("q", "%d|%s" % [idx, str(q.get("text", ""))])
			b.set_meta("index", idx)
			b.alignment = HORIZONTAL_ALIGNMENT_LEFT
			b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			if str(q.get("text", "")) == "OK, agreed.":
				b.theme_type_variation = "AccentButton"
			questions_box.add_child(b)
			question_buttons.append(b)


func ask(index: int) -> void:
	var r := run("contact.ask", {"index": index})
	if not r.get("ok", false):
		fail(r)
		return
	var res: Dictionary = r["result"]
	if res.get("accepted", false):
		set_status("", "Mission accepted.")
	else:
		set_status("", "You: %s" % str(res.get("asked", "")))
	if res.get("left", false):
		reload()
	else:
		_show_contact()


func _process(delta: float) -> void:
	if not visible or kind != "contact":
		return
	_contact_tick += delta
	# the conference types its lines in over time
	if _contact_tick >= 0.3 and (contact.get("typing", false) or not contact.get("pending", []).is_empty()):
		_contact_tick = 0.0
		_show_contact()


# ---- news ----

func _show_news(first: bool) -> void:
	var keep := news_list.get_selected_items()
	var r := run("news.list", {"max": 100})
	stories = r["result"].get("items", []) if r.get("ok", false) else []
	news_list.clear()
	for s: Dictionary in stories:
		news_list.add_item("%s   %s" % [str(s.get("date", "")), str(s.get("headline", ""))])
	if not first and keep.size() > 0 and keep[0] < news_list.item_count:
		news_list.select(keep[0])
		_show_story(keep[0])
	else:
		news_details.text = "Select a story." if stories.size() > 0 else "No news."


func _show_story(i: int) -> void:
	if i < 0 or i >= stories.size():
		return
	news_details.text = "%s\n\n%s" % [str(stories[i].get("headline", "")), str(stories[i].get("details", "")).strip_edges()]


# ---- ranking ----

func _show_ranking() -> void:
	var r := run("uplink.rankings", {"max": 20})
	rankings = r["result"] if r.get("ok", false) else {}
	ranking_list.clear()
	for a: Dictionary in rankings.get("items", []):
		var status := str(a.get("status", "active"))
		ranking_list.add_item("%2d.  %s   %s%s" % [int(a.get("rank", 0)), str(a.get("handle", "")), str(a.get("rating_name", "")),
				"" if status == "active" else "   (%s)" % status.replace("_", " ")], null, false)
		var i := ranking_list.item_count - 1
		if a.get("player", false):
			ranking_list.set_item_custom_fg_color(i, Tokens.c("focus"))
		elif status != "active":
			ranking_list.set_item_custom_fg_color(i, Tokens.c("text_dim"))
	var me: Dictionary = rankings.get("player", {})
	player_rank.text = "You: rank %d of %d   %s" % [int(me.get("rank", 0)), int(rankings.get("count", 0)), str(me.get("rating_name", ""))] if not me.is_empty() else ""


# ---- bot ----

func state() -> String:
	match kind:
		"companyinfo":
			var md: Dictionary = company.get("md", {})
			var admin: Dictionary = company.get("admin", {})
			return "company=%s\nmd=%s\nmd_tel=%s\nmd_add=%d\nadmin=%s\nadmin_tel=%s\nadmin_add=%d\nindustry=%s\n" % [company_name.text,
					str(md.get("name", "")), str(md.get("tel", "")), int(md_button.visible), str(admin.get("name", "")),
					str(admin.get("tel", "")), int(admin_button.visible), str(company.get("industry", ""))]
		"contact":
			var out := "lines=%d\nlast_line=%s\nquestions=%d\nmission=%s\ntyping=%d\n" % [conference.item_count,
					conference.get_item_text(conference.item_count - 1) if conference.item_count > 0 else "", question_buttons.size(),
					str(contact.get("mission", {}).get("employer", "")), int(contact.get("typing", false) or not contact.get("pending", []).is_empty())]
			for b in question_buttons:
				out += "question.%d=%s\n" % [int(b.get_meta("index")), b.text]
			return out
		"news":
			var sel := news_list.get_selected_items()
			return "stories=%d\nselected=%d\nheadline=%s\n" % [news_list.item_count, sel[0] if sel.size() > 0 else -1,
					str(stories[sel[0]].get("headline", "")) if sel.size() > 0 and sel[0] < stories.size() else ""]
		"ranking":
			var me: Dictionary = rankings.get("player", {})
			return "agents=%d\nplayer_rank=%d\n" % [ranking_list.item_count, int(me.get("rank", 0))]
	return ""


func bot(words: PackedStringArray) -> String:
	var cmd := words[0] if words.size() > 0 else ""
	var rest := " ".join(words.slice(1))
	match cmd:
		"addnumber":
			if kind != "companyinfo" or (rest != "md" and rest != "admin"):
				return "error: addnumber md|admin on a company info screen\n"
			return press(md_button if rest == "md" else admin_button, "add number")
		"ask":
			if kind != "contact":
				return "error: ask is only on a contact screen\n"
			for b in question_buttons:
				if (rest.is_valid_int() and int(b.get_meta("index")) == int(rest)) or b.text.to_lower() == rest.to_lower():
					return press(b, "ask")
			return "error: no question '%s'\n" % rest
		"read":
			if kind != "news" or not rest.is_valid_int() or int(rest) < 0 or int(rest) >= news_list.item_count:
				return "error: read <row> on the news screen\n"
			news_list.select(int(rest))
			news_list.item_selected.emit(int(rest))
			return news_details.text + "\n"
	return super.bot(words)
