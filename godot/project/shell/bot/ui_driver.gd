extends RefCounted
## ReImagined (Godot shell): generic bot UI driver (docs/reimagined/GODOT_SHELL.md, "Generic bot
## driver"). Drives any Control under the desktop by node path, so an app needs no bot code of its
## own to be driven: name its controls. Bot words: `ui ctl <verb> ...` (see run()).
##
## Paths are node-name paths relative to the desktop ("wm/win_mail/content/mail/send"). A path that
## starts with "@<id>" starts inside window win_<id>'s content ("@mail/send"; "@mail" alone is the
## content container). Replies follow the shell rules: lines, "|" fields, "error: ..." on failure.

const VERBS := ["tree", "find", "press", "type", "select", "text", "click", "key", "describe", "audit"]
const MAX_DEPTH := 64

var root: Control          # the desktop: has wm (window manager), dock, notify, shortcuts


func _init(desktop: Control) -> void:
	root = desktop


## `ctl <verb> <args>`: tree [path] [depth] | find <name-or-text> | press <path> |
## type <path> <text> | select <path> <index> | text <path> | click <path> | key <combo> |
## describe [path] | audit [path].
func run(args: String) -> String:
	var parts := args.strip_edges().split(" ", false, 1)
	if parts.is_empty():
		return "error: usage: ctl %s ..." % "|".join(VERBS)
	var verb := parts[0]
	var rest := parts[1] if parts.size() > 1 else ""
	match verb:
		"tree":
			var w := rest.split(" ", false)
			var depth := MAX_DEPTH
			var path := ""
			if w.size() >= 1:
				if w.size() == 1 and w[0].is_valid_int():
					depth = w[0].to_int()
				else:
					path = w[0]
			if w.size() >= 2:
				if not w[1].is_valid_int():
					return "error: bad depth '%s'" % w[1]
				depth = w[1].to_int()
			return tree(path, depth)
		"find":
			return find(rest.strip_edges())
		"press":
			return press(rest.strip_edges())
		"type":
			var tp := rest.split(" ", false, 1)
			if tp.is_empty():
				return "error: usage: type <path> <text>"
			return type_text(tp[0], tp[1] if tp.size() > 1 else "")
		"select":
			var sp := rest.split(" ", false)
			if sp.size() != 2:
				return "error: usage: select <path> <index>"
			if not sp[1].is_valid_int():
				return "error: bad index '%s'" % sp[1]
			return select(sp[0], sp[1].to_int())
		"text":
			return text(rest.strip_edges())
		"click":
			return click(rest.strip_edges())
		"key":
			if root.get("shortcuts") == null:
				return "error: no shortcut handler"
			if rest.strip_edges() == "":
				return "error: usage: key <combo>"
			return root.shortcuts.push_key(rest.strip_edges())
		"describe":
			return describe(rest.strip_edges())
		"audit":
			return audit(rest.strip_edges())
	return "error: unknown ctl verb '%s'" % verb


# ---- paths -----------------------------------------------------------------------------

## The node for a path ("" = the desktop), or null.
func resolve(path: String) -> Node:
	var p := path.strip_edges()
	if p == "" or p == ".":
		return root
	if p.begins_with("@"):
		var slash := p.find("/")
		var id := p.substr(1, slash - 1 if slash >= 0 else -1)
		var win: Control = root.wm.window(id) if root.get("wm") != null else null
		if win == null:
			return null
		var base: Node = root.wm.content_of(id) if root.wm.has_method("content_of") else win.call("content")
		var tail := p.substr(slash + 1) if slash >= 0 else ""
		return base if tail == "" else base.get_node_or_null(NodePath(tail))
	if p.begins_with("/"):
		return null
	return root.get_node_or_null(NodePath(p))


## The desktop-relative path of a node.
func path_of(n: Node) -> String:
	return "." if n == root else str(root.get_path_to(n))


func _control(path: String) -> Variant:
	if path == "":
		return "error: missing path"
	var n := resolve(path)
	if n == null:
		return "error: no control at '%s'" % path
	if not (n is Control):
		return "error: '%s' is not a Control" % path
	return n


## Rect in viewport coordinates (what a mouse event at that viewport uses).
func rect_of(c: Control) -> Rect2:
	var xf := c.get_global_transform_with_canvas()
	return Rect2(xf.origin, c.size * xf.get_scale())


## The visible text of a control ("" when it has none).
static func text_of(c: Node) -> String:
	if c is RichTextLabel:
		return (c as RichTextLabel).get_parsed_text()
	if c is OptionButton:
		var ob := c as OptionButton
		return ob.get_item_text(ob.selected) if ob.selected >= 0 else ""
	if c is Button or c is Label or c is LineEdit or c is TextEdit or c is LinkButton:
		return str(c.get("text"))
	return ""


static func _clean(s: String) -> String:
	return s.replace("\r", "").replace("\n", "\\n").replace("|", "/")


static func _is_interactive(c: Control) -> bool:
	return c is BaseButton or c is LineEdit or c is TextEdit or c is ItemList or c is Tree \
		or c is TabBar or c is Slider or c is SpinBox


## What a screen reader would call a control: its text, else tooltip, else placeholder.
## Single-symbol text ("x", "_", "×") does not count as a name: it needs a tooltip.
static func accessible_name(c: Control) -> String:
	var t := text_of(c).strip_edges()
	if c is OptionButton or c is LineEdit or c is TextEdit:
		t = ""   # their text is the value, not the name
	if t.length() > 1:
		return t
	if c.tooltip_text.strip_edges() != "":
		return c.tooltip_text.strip_edges()
	var ph := str(c.get("placeholder_text")) if "placeholder_text" in c else ""
	return ph.strip_edges()


# ---- verbs -----------------------------------------------------------------------------

## path|class|text|visible|disabled|x,y,w,h per visible Control, depth-first.
func tree(path := "", depth := MAX_DEPTH) -> String:
	var start := resolve(path)
	if start == null:
		return "error: no control at '%s'" % path
	var lines := PackedStringArray()
	_tree(start, depth, lines)
	if lines.is_empty():
		return "error: nothing visible at '%s'" % path
	return "\n".join(lines)


func _tree(n: Node, depth: int, lines: PackedStringArray) -> void:
	var c := n as Control
	if c != null:
		if not c.is_visible_in_tree():
			return
		lines.append(_line(c))
	if depth <= 0:
		return
	for child in n.get_children():
		_tree(child, depth - 1, lines)


func _line(c: Control) -> String:
	var r := rect_of(c)
	var disabled := (c is BaseButton and (c as BaseButton).disabled) \
		or (c is LineEdit and not (c as LineEdit).editable) or (c is TextEdit and not (c as TextEdit).editable)
	return "%s|%s|%s|%d|%d|%d,%d,%d,%d" % [path_of(c), c.get_class(), _clean(text_of(c)),
		int(c.is_visible_in_tree()), int(disabled), roundi(r.position.x), roundi(r.position.y),
		roundi(r.size.x), roundi(r.size.y)]


## Paths of visible controls whose name is q, or whose text or tooltip contains q (any case).
func find(q: String) -> String:
	if q == "":
		return "error: usage: find <name-or-text>"
	var out := PackedStringArray()
	_find(root, q.to_lower(), out)
	if out.is_empty():
		return "error: no control matches '%s'" % q
	return "\n".join(out)


func _find(n: Node, q: String, out: PackedStringArray) -> void:
	var c := n as Control
	if c != null:
		if not c.is_visible_in_tree():
			return
		if String(c.name).to_lower() == q or text_of(c).to_lower().contains(q) \
				or c.tooltip_text.to_lower().contains(q):
			out.append(path_of(c))
	for child in n.get_children():
		_find(child, q, out)


func press(path: String) -> String:
	var v: Variant = _control(path)
	if v is String:
		return v
	var b := v as BaseButton
	if b == null:
		return "error: '%s' is a %s, not a button" % [path, (v as Control).get_class()]
	if not b.is_visible_in_tree():
		return "error: '%s' is hidden" % path
	if b.disabled:
		return "error: '%s' is disabled" % path
	if b.toggle_mode and not (b is OptionButton):   # OptionButton toggles only to show its popup
		b.button_pressed = not b.button_pressed   # emits toggled
		b.pressed.emit()
		return "pressed=%s\non=%d" % [path, int(b.button_pressed)]
	b.pressed.emit()
	return "pressed=" + path


## LineEdit: sets the text and emits text_changed; a trailing "\n" (typed as the two characters
## or a real newline) also emits text_submitted. TextEdit: "\n" becomes a newline.
func type_text(path: String, t: String) -> String:
	var v: Variant = _control(path)
	if v is String:
		return v
	var s := t.replace("\\n", "\n")
	if v is LineEdit:
		var le := v as LineEdit
		if not le.editable:
			return "error: '%s' is not editable" % path
		var submit := s.ends_with("\n")
		le.text = s.strip_edges(false, true) if submit else s
		le.caret_column = le.text.length()
		le.text_changed.emit(le.text)
		if submit:
			le.text_submitted.emit(le.text)
		return "text=%s\nsubmitted=%d" % [_clean(le.text), int(submit)]
	if v is TextEdit:
		var te := v as TextEdit
		if not te.editable:
			return "error: '%s' is not editable" % path
		te.text = s
		te.text_changed.emit()
		return "text=" + _clean(te.text)
	if v is SpinBox:
		if not s.is_valid_float():
			return "error: bad number '%s'" % t
		(v as SpinBox).value = s.to_float()
		return "value=%s" % (v as SpinBox).value
	return "error: '%s' is a %s, not a text field" % [path, (v as Control).get_class()]


func select(path: String, index: int) -> String:
	var v: Variant = _control(path)
	if v is String:
		return v
	var count := -1
	if v is OptionButton:
		count = (v as OptionButton).item_count
	elif v is ItemList:
		count = (v as ItemList).item_count
	elif v is TabContainer:
		count = (v as TabContainer).get_tab_count()
	elif v is TabBar:
		count = (v as TabBar).tab_count
	else:
		return "error: '%s' is a %s, not a list" % [path, (v as Control).get_class()]
	if index < 0 or index >= count:
		return "error: index %d out of range (0..%d)" % [index, count - 1]
	if v is OptionButton:
		var ob := v as OptionButton
		ob.select(index)
		ob.item_selected.emit(index)
		return "selected=%d\ntext=%s" % [index, _clean(ob.get_item_text(index))]
	if v is ItemList:
		var il := v as ItemList
		il.select(index)
		il.item_selected.emit(index)
		return "selected=%d\ntext=%s" % [index, _clean(il.get_item_text(index))]
	if v is TabContainer:
		(v as TabContainer).current_tab = index   # emits tab_changed
	else:
		(v as TabBar).current_tab = index
	return "selected=%d" % index


func text(path: String) -> String:
	var v: Variant = _control(path)
	if v is String:
		return v
	var c := v as Control
	if not (c is Label or c is BaseButton or c is LineEdit or c is TextEdit or c is RichTextLabel):
		return "error: '%s' is a %s and has no text" % [path, c.get_class()]
	return "text=" + _clean(text_of(c))


## A real left click (motion, press, release) at the control's centre, pushed into its viewport in
## viewport coordinates, so it takes the same GUI path as a mouse. Replies what was under it.
func click(path: String) -> String:
	var v: Variant = _control(path)
	if v is String:
		return v
	var c := v as Control
	if not c.is_inside_tree() or not c.is_visible_in_tree():
		return "error: '%s' is not on screen" % path
	var vp := c.get_viewport()
	var pos := rect_of(c).get_center()
	var move := InputEventMouseMotion.new()
	move.position = pos
	move.global_position = pos
	vp.push_input(move, true)
	var hit: Control = vp.gui_get_hovered_control()
	# The path now: the click may close the window and free the control under it.
	var hit_path := path_of(hit) if hit != null and (hit == root or root.is_ancestor_of(hit)) else "-"
	for down: bool in [true, false]:
		var ev := InputEventMouseButton.new()
		ev.button_index = MOUSE_BUTTON_LEFT
		ev.pressed = down
		ev.button_mask = MOUSE_BUTTON_MASK_LEFT if down else 0
		ev.position = pos
		ev.global_position = pos
		vp.push_input(ev, true)
	return "clicked=%s\nat=%d,%d\nhit=%s" % [path, roundi(pos.x), roundi(pos.y), hit_path]


## An accessibility-style dump: windows top to bottom with their visible text, then the dock,
## notifications and the control with keyboard focus. With a path: that subtree only.
func describe(path := "") -> String:
	var lines := PackedStringArray()
	if path != "":
		var n := resolve(path)
		if n == null:
			return "error: no control at '%s'" % path
		_describe_content(n, "", lines)
		return "\n".join(lines) if not lines.is_empty() else "(nothing visible)"
	var wm: Control = root.get("wm")
	var order: PackedStringArray = wm.ids() if wm != null else PackedStringArray()
	lines.append("windows=%d focused=%s" % [order.size(), wm.focused() if wm != null else ""])
	for i in range(order.size() - 1, -1, -1):
		var win: Control = wm.window(order[i])
		var flags := ""
		if order[i] == wm.focused():
			flags = " (focused)"
		elif not win.visible:
			flags = " (minimised)"
		var title: String = wm.state()["windows"][order[i]]["title"] if wm.has_method("state") else win.call("get_title")
		lines.append("window %s \"%s\"%s" % [order[i], title, flags])
		if win.visible:
			_describe_content(wm.content_of(order[i]) if wm.has_method("content_of") else win.call("content"), "  ", lines)
	var dock: Control = root.get("dock")
	if dock != null:
		var apps := PackedStringArray()
		for id: String in dock.ids():
			var marks := PackedStringArray()
			if dock.is_running(id):
				marks.append("running")
			if dock.focused() == id:
				marks.append("focused")
			if dock.badge(id) > 0:
				marks.append("badge %d" % dock.badge(id))
			apps.append(id + ("(" + ",".join(marks) + ")" if not marks.is_empty() else ""))
		lines.append("dock: " + " ".join(apps))
	var notify: Control = root.get("notify")
	if notify != null:
		lines.append("notifications: %d shown, %d unread, panel %s" % [notify.visible_ids().size(),
			notify.unread_count(), "open" if notify.is_panel_open() else "closed"])
	var f: Control = root.get_viewport().gui_get_focus_owner() if root.is_inside_tree() else null
	if f != null and (f == root or root.is_ancestor_of(f)):
		lines.append("focus: %s %s \"%s\"" % [path_of(f), f.get_class(), _clean(accessible_name(f))])
	else:
		lines.append("focus: -")
	return "\n".join(lines)


func _describe_content(n: Node, indent: String, lines: PackedStringArray) -> void:
	var c := n as Control
	if c != null and not c.is_visible_in_tree():
		return
	if c != null:
		var t := _clean(text_of(c).strip_edges())
		if _is_interactive(c):
			var state := ""
			if c is BaseButton and (c as BaseButton).disabled:
				state += " disabled"
			if c is BaseButton and (c as BaseButton).toggle_mode and not (c is OptionButton):
				state += " on" if (c as BaseButton).button_pressed else " off"
			if c.has_focus():
				state += " focused"
			var nm := _clean(accessible_name(c))
			var val := " = \"%s\"" % t if (c is LineEdit or c is TextEdit or c is OptionButton) else ""
			lines.append("%s%s \"%s\"%s%s [%s]" % [indent, c.get_class(), nm, val, state, c.name])
		elif t != "":
			lines.append("%s%s" % [indent, t])
	for child in n.get_children():
		_describe_content(child, indent, lines)


## Visible interactive controls without an accessible name (path|class), then unnamed=N.
func audit(path := "") -> String:
	var start := resolve(path)
	if start == null:
		return "error: no control at '%s'" % path
	var out := PackedStringArray()
	var count := [0]
	_audit(start, out, count)
	out.append("checked=%d" % count[0])
	out.append("unnamed=%d" % (out.size() - 1))
	return "\n".join(out)


func _audit(n: Node, out: PackedStringArray, count: Array) -> void:
	var c := n as Control
	if c != null:
		if not c.is_visible_in_tree():
			return
		if _is_interactive(c):
			count[0] += 1
			if accessible_name(c) == "":
				out.append("%s|%s" % [path_of(c), c.get_class()])
	for child in n.get_children():
		_audit(child, out, count)
