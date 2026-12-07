extends RefCounted
## ReImagined (Godot shell): the design system. Builds the Godot `Theme` every shell piece and app
## inherits, only from `tokens.gd` values (docs/reimagined/GODOT_SHELL.md, "Theme").
##   var theme: Theme = ShellTheme.build()       # main.gd sets it on the root Control
##   ShellTheme.bot("tokens") / ShellTheme.bot("check", root)

const Tokens := preload("res://shell/theme/tokens.gd")

## Colour override names `check` inspects on each Control.
const CHECKED_COLORS: PackedStringArray = [
	"font_color", "font_hover_color", "font_pressed_color", "font_focus_color",
	"font_outline_color", "font_disabled_color", "font_hover_pressed_color",
	"font_selected_color", "font_placeholder_color", "font_uneditable_color",
]

## Type variations: name -> base type. The top menu bar strip is "MenuBarPanel": "MenuBar" is a
## built-in Godot class, and Theme refuses a built-in class name as a variation (a PanelContainer
## with theme_type_variation "MenuBar" would silently get the plain PanelContainer panel). The
## built-in MenuBar control itself is styled under its own type name.
const VARIATIONS := {
	"TitleBar": "PanelContainer", "DockButton": "Button", "Toast": "PanelContainer",
	"MenuBarPanel": "PanelContainer", "HeaderLabel": "Label", "DimLabel": "Label",
}


# ---- styleboxes ------------------------------------------------------------------------

static func _box(bg: Color, border: Color = Color(0, 0, 0, 0), radius: int = Tokens.RADIUS_S,
		border_w: int = Tokens.BORDER_W, pad_x: int = Tokens.SPACE_S, pad_y: int = Tokens.SPACE_XS) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg
	sb.border_color = border
	sb.set_border_width_all(border_w if border.a > 0.0 else 0)
	sb.set_corner_radius_all(radius)
	sb.content_margin_left = pad_x
	sb.content_margin_right = pad_x
	sb.content_margin_top = pad_y
	sb.content_margin_bottom = pad_y
	sb.anti_aliasing = true
	return sb


## Focus ring: no fill, a FOCUS outline drawn just outside the control.
static func _focus_ring(radius: int = Tokens.RADIUS_S) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.draw_center = false
	sb.border_color = Tokens.FOCUS
	sb.set_border_width_all(Tokens.FOCUS_W)
	sb.set_corner_radius_all(radius)
	sb.set_expand_margin_all(Tokens.FOCUS_W)
	sb.anti_aliasing = true
	return sb


static func _empty() -> StyleBoxEmpty:
	return StyleBoxEmpty.new()


static func _glass(bg: Color, radius: int, pad: int) -> StyleBoxFlat:
	var sb := _box(bg, Tokens.BORDER, radius, Tokens.BORDER_W, pad, pad)
	sb.shadow_color = Tokens.SCRIM
	sb.shadow_size = Tokens.SHADOW
	return sb


# ---- per type --------------------------------------------------------------------------

static func _button_like(t: Theme, type: String, radius: int = Tokens.RADIUS_S) -> void:
	t.set_stylebox("normal", type, _box(Tokens.SURFACE_RAISED, Tokens.BORDER, radius))
	t.set_stylebox("hover", type, _box(Tokens.SURFACE_HOVER, Tokens.BORDER, radius))
	t.set_stylebox("pressed", type, _box(Tokens.SURFACE_PRESSED, Tokens.FOCUS, radius))
	t.set_stylebox("hover_pressed", type, _box(Tokens.SURFACE_PRESSED, Tokens.FOCUS, radius))
	t.set_stylebox("disabled", type, _box(Tokens.SURFACE, Tokens.BORDER, radius))
	t.set_stylebox("focus", type, _focus_ring(radius))
	t.set_color("font_color", type, Tokens.TEXT)
	t.set_color("font_hover_color", type, Tokens.TEXT)
	t.set_color("font_pressed_color", type, Tokens.FOCUS)
	t.set_color("font_hover_pressed_color", type, Tokens.FOCUS)
	t.set_color("font_focus_color", type, Tokens.TEXT)
	t.set_color("font_disabled_color", type, Tokens.TEXT_DISABLED)
	t.set_color("font_outline_color", type, Tokens.TEXT_INVERSE)
	t.set_color("icon_normal_color", type, Tokens.TEXT)
	t.set_color("icon_hover_color", type, Tokens.TEXT)
	t.set_color("icon_pressed_color", type, Tokens.FOCUS)
	t.set_color("icon_focus_color", type, Tokens.TEXT)
	t.set_color("icon_disabled_color", type, Tokens.TEXT_DISABLED)
	t.set_constant("h_separation", type, Tokens.SPACE_S)


static func _input_like(t: Theme, type: String) -> void:
	t.set_stylebox("normal", type, _box(Tokens.SURFACE_PRESSED, Tokens.BORDER))
	t.set_stylebox("focus", type, _focus_ring())
	t.set_stylebox("read_only", type, _box(Tokens.SURFACE, Tokens.BORDER))
	t.set_color("font_color", type, Tokens.TEXT)
	t.set_color("font_placeholder_color", type, Tokens.TEXT_DIM)
	t.set_color("font_uneditable_color", type, Tokens.TEXT_DIM)
	t.set_color("font_selected_color", type, Tokens.TEXT)
	t.set_color("font_outline_color", type, Tokens.TEXT_INVERSE)
	t.set_color("caret_color", type, Tokens.FOCUS)
	t.set_color("selection_color", type, Tokens.SELECTION)


static func _list_like(t: Theme, type: String) -> void:
	t.set_stylebox("panel", type, _box(Tokens.SURFACE, Tokens.BORDER, Tokens.RADIUS_S, Tokens.BORDER_W,
			Tokens.SPACE_XS, Tokens.SPACE_XS))
	t.set_stylebox("focus", type, _focus_ring())
	t.set_stylebox("selected", type, _box(Tokens.SELECTION))
	t.set_stylebox("selected_focus", type, _box(Tokens.SELECTION, Tokens.FOCUS))
	t.set_stylebox("hovered", type, _box(Tokens.SURFACE_HOVER))
	t.set_stylebox("cursor", type, _focus_ring())
	t.set_stylebox("cursor_unfocused", type, _box(Color(0, 0, 0, 0), Tokens.BORDER))
	t.set_color("font_color", type, Tokens.TEXT)
	t.set_color("font_hovered_color", type, Tokens.TEXT)
	t.set_color("font_selected_color", type, Tokens.TEXT)
	t.set_color("font_outline_color", type, Tokens.TEXT_INVERSE)
	t.set_color("guide_color", type, Tokens.BORDER)


static func build() -> Theme:
	return build_with({})


## The theme with settings applied (docs/reimagined/GODOT_SHELL.md, "Settings"):
##   font_scale (float, default 1.0): every font size, the default one included, scaled;
##   theme ("dark" default | "high_contrast"): token colours swapped for their HC_ token,
##   focus rings HC_FOCUS_W wide. build_with({}) is build().
static func build_with(opts: Dictionary) -> Theme:
	var t := _build_dark()
	if str(opts.get("theme", "dark")) == "high_contrast":
		_high_contrast(t)
	var fs := float(opts.get("font_scale", 1.0))
	if not is_equal_approx(fs, 1.0) and fs > 0.0:
		_scale_fonts(t, fs)
	return t


## Dark token -> high-contrast token.
static func hc_map() -> Dictionary:
	return {
		Tokens.SURFACE: Tokens.HC_SURFACE, Tokens.SURFACE_RAISED: Tokens.HC_SURFACE_RAISED,
		Tokens.SURFACE_HOVER: Tokens.HC_SURFACE_HOVER, Tokens.SURFACE_PRESSED: Tokens.HC_SURFACE_PRESSED,
		Tokens.GLASS_TINT: Tokens.HC_GLASS_TINT, Tokens.TEXT: Tokens.HC_TEXT,
		Tokens.TEXT_DIM: Tokens.HC_TEXT_DIM, Tokens.TEXT_DISABLED: Tokens.HC_TEXT_DISABLED,
		Tokens.BORDER: Tokens.HC_BORDER, Tokens.FOCUS: Tokens.HC_FOCUS,
		Tokens.SELECTION: Tokens.HC_SELECTION, Tokens.SCRIM: Tokens.HC_SCRIM,
	}


static func _swap(c: Color, map: Dictionary) -> Color:
	for k: Color in map:
		if k.is_equal_approx(c):
			return map[k]
	return c


static func _high_contrast(t: Theme) -> void:
	var map := hc_map()
	var seen := {}
	for type in t.get_type_list():
		for n in t.get_color_list(type):
			t.set_color(n, type, _swap(t.get_color(n, type), map))
		for n in t.get_stylebox_list(type):
			var sb := t.get_stylebox(n, type) as StyleBoxFlat
			if sb == null or seen.has(sb.get_instance_id()):
				continue
			seen[sb.get_instance_id()] = true
			var ring := not sb.draw_center and sb.border_color.is_equal_approx(Tokens.FOCUS)
			sb.bg_color = _swap(sb.bg_color, map)
			sb.border_color = _swap(sb.border_color, map)
			sb.shadow_color = _swap(sb.shadow_color, map)
			if ring:
				sb.set_border_width_all(Tokens.HC_FOCUS_W)
				sb.set_expand_margin_all(Tokens.HC_FOCUS_W)


static func _scale_fonts(t: Theme, f: float) -> void:
	t.default_font_size = maxi(1, roundi(Tokens.FONT_M * f))
	for type in t.get_type_list():
		for n in t.get_font_size_list(type):
			t.set_font_size(n, type, maxi(1, roundi(t.get_font_size(n, type) * f)))


static func _build_dark() -> Theme:
	var t := Theme.new()
	t.default_font_size = Tokens.FONT_M

	# Button and its relatives.
	_button_like(t, "Button")
	_button_like(t, "OptionButton")
	_button_like(t, "MenuButton")
	t.set_color("font_color", "CheckBox", Tokens.TEXT)
	t.set_color("font_hover_color", "CheckBox", Tokens.TEXT)
	t.set_color("font_pressed_color", "CheckBox", Tokens.TEXT)
	t.set_color("font_hover_pressed_color", "CheckBox", Tokens.TEXT)
	t.set_color("font_focus_color", "CheckBox", Tokens.TEXT)
	t.set_color("font_disabled_color", "CheckBox", Tokens.TEXT_DISABLED)
	for s in ["normal", "pressed", "disabled", "hover_pressed"]:
		t.set_stylebox(s, "CheckBox", _box(Color(0, 0, 0, 0)))
	t.set_stylebox("hover", "CheckBox", _box(Tokens.SURFACE_HOVER))
	t.set_stylebox("focus", "CheckBox", _focus_ring())

	# Text.
	t.set_color("font_color", "Label", Tokens.TEXT)
	t.set_color("font_shadow_color", "Label", Color(0, 0, 0, 0))
	t.set_color("font_outline_color", "Label", Tokens.TEXT_INVERSE)
	t.set_stylebox("normal", "Label", _empty())
	t.set_color("font_color", "TooltipLabel", Tokens.TEXT)
	t.set_font_size("font_size", "TooltipLabel", Tokens.FONT_S)

	# Panels.
	t.set_stylebox("panel", "PanelContainer", _box(Tokens.SURFACE, Tokens.BORDER, Tokens.RADIUS_M,
			Tokens.BORDER_W, Tokens.SPACE_M, Tokens.SPACE_M))
	t.set_stylebox("panel", "Panel", _box(Tokens.SURFACE, Tokens.BORDER, Tokens.RADIUS_M))
	t.set_stylebox("panel", "TooltipPanel", _box(Tokens.SURFACE_RAISED, Tokens.BORDER, Tokens.RADIUS_S,
			Tokens.BORDER_W, Tokens.SPACE_S, Tokens.SPACE_XS))

	# Inputs.
	_input_like(t, "LineEdit")
	_input_like(t, "TextEdit")
	t.set_color("current_line_color", "TextEdit", Tokens.SURFACE_HOVER)

	# Lists.
	_list_like(t, "ItemList")
	_list_like(t, "Tree")
	t.set_stylebox("title_button_normal", "Tree", _box(Tokens.SURFACE_RAISED, Tokens.BORDER))
	t.set_stylebox("title_button_hover", "Tree", _box(Tokens.SURFACE_HOVER, Tokens.BORDER))
	t.set_stylebox("title_button_pressed", "Tree", _box(Tokens.SURFACE_PRESSED, Tokens.FOCUS))
	t.set_color("title_button_color", "Tree", Tokens.TEXT_DIM)
	t.set_color("relationship_line_color", "Tree", Tokens.BORDER)

	# Scrolling.
	t.set_stylebox("panel", "ScrollContainer", _empty())
	for bar in ["VScrollBar", "HScrollBar"]:
		var track := _box(Tokens.SURFACE, Color(0, 0, 0, 0), Tokens.RADIUS_S, 0, 0, 0)
		if bar == "VScrollBar":
			track.content_margin_left = Tokens.SCROLLBAR_W / 2.0
			track.content_margin_right = Tokens.SCROLLBAR_W / 2.0
		else:
			track.content_margin_top = Tokens.SCROLLBAR_W / 2.0
			track.content_margin_bottom = Tokens.SCROLLBAR_W / 2.0
		t.set_stylebox("scroll", bar, track)
		t.set_stylebox("scroll_focus", bar, track)
		t.set_stylebox("grabber", bar, _box(Tokens.BORDER, Color(0, 0, 0, 0), Tokens.RADIUS_S, 0, 0, 0))
		t.set_stylebox("grabber_highlight", bar, _box(Tokens.TEXT_DIM, Color(0, 0, 0, 0), Tokens.RADIUS_S, 0, 0, 0))
		t.set_stylebox("grabber_pressed", bar, _box(Tokens.FOCUS, Color(0, 0, 0, 0), Tokens.RADIUS_S, 0, 0, 0))

	# Progress.
	t.set_stylebox("background", "ProgressBar", _box(Tokens.SURFACE_PRESSED, Tokens.BORDER, Tokens.RADIUS_S, Tokens.BORDER_W, 0, 0))
	t.set_stylebox("fill", "ProgressBar", _box(Tokens.FOCUS, Color(0, 0, 0, 0), Tokens.RADIUS_S, 0, 0, 0))
	t.set_color("font_color", "ProgressBar", Tokens.TEXT)
	t.set_color("font_outline_color", "ProgressBar", Tokens.TEXT_INVERSE)

	# Popups.
	t.set_stylebox("panel", "PopupMenu", _glass(Tokens.SURFACE_RAISED, Tokens.RADIUS_S, Tokens.SPACE_XS))
	t.set_stylebox("hover", "PopupMenu", _box(Tokens.SELECTION))
	t.set_stylebox("separator", "PopupMenu", _box(Tokens.BORDER, Color(0, 0, 0, 0), 0, 0, 0, 0))
	t.set_color("font_color", "PopupMenu", Tokens.TEXT)
	t.set_color("font_hover_color", "PopupMenu", Tokens.TEXT)
	t.set_color("font_disabled_color", "PopupMenu", Tokens.TEXT_DISABLED)
	t.set_color("font_separator_color", "PopupMenu", Tokens.TEXT_DIM)
	t.set_color("font_accelerator_color", "PopupMenu", Tokens.TEXT_DIM)
	t.set_color("font_outline_color", "PopupMenu", Tokens.TEXT_INVERSE)

	# Tabs.
	var tab_pad := Tokens.SPACE_M
	t.set_stylebox("panel", "TabContainer", _box(Tokens.SURFACE, Tokens.BORDER, Tokens.RADIUS_M,
			Tokens.BORDER_W, Tokens.SPACE_M, Tokens.SPACE_M))
	t.set_stylebox("tabbar_background", "TabContainer", _empty())
	t.set_stylebox("tab_selected", "TabContainer", _box(Tokens.SURFACE_RAISED, Tokens.FOCUS, Tokens.RADIUS_S, Tokens.BORDER_W, tab_pad))
	t.set_stylebox("tab_unselected", "TabContainer", _box(Tokens.SURFACE, Tokens.BORDER, Tokens.RADIUS_S, Tokens.BORDER_W, tab_pad))
	t.set_stylebox("tab_hovered", "TabContainer", _box(Tokens.SURFACE_HOVER, Tokens.BORDER, Tokens.RADIUS_S, Tokens.BORDER_W, tab_pad))
	t.set_stylebox("tab_disabled", "TabContainer", _box(Tokens.SURFACE, Color(0, 0, 0, 0), Tokens.RADIUS_S, 0, tab_pad))
	t.set_stylebox("tab_focus", "TabContainer", _focus_ring())
	t.set_color("font_selected_color", "TabContainer", Tokens.TEXT)
	t.set_color("font_unselected_color", "TabContainer", Tokens.TEXT_DIM)
	t.set_color("font_hovered_color", "TabContainer", Tokens.TEXT)
	t.set_color("font_disabled_color", "TabContainer", Tokens.TEXT_DISABLED)
	t.set_color("font_outline_color", "TabContainer", Tokens.TEXT_INVERSE)

	_variations(t)
	return t


static func _variations(t: Theme) -> void:
	for v: String in VARIATIONS:
		t.set_type_variation(v, VARIATIONS[v])

	# Window title bar: raised surface, rounded top corners only.
	var title := _box(Tokens.SURFACE_RAISED, Color(0, 0, 0, 0), Tokens.RADIUS_M, 0, Tokens.SPACE_S, Tokens.SPACE_XS)
	title.corner_radius_bottom_left = 0
	title.corner_radius_bottom_right = 0
	title.border_color = Tokens.BORDER
	title.border_width_bottom = Tokens.BORDER_W
	t.set_stylebox("panel", "TitleBar", title)

	# Top menu bar: flat strip of SURFACE with a bottom hairline.
	var menu := _box(Tokens.SURFACE, Color(0, 0, 0, 0), 0, 0, Tokens.SPACE_M, Tokens.SPACE_XS)
	menu.border_color = Tokens.BORDER
	menu.border_width_bottom = Tokens.BORDER_W
	t.set_stylebox("panel", "MenuBarPanel", menu)
	t.set_font_size("font_size", "MenuBarPanel", Tokens.FONT_S)

	# Godot's own MenuBar control (menu titles inside the strip).
	t.set_stylebox("normal", "MenuBar", _box(Color(0, 0, 0, 0)))
	t.set_stylebox("hover", "MenuBar", _box(Tokens.SURFACE_HOVER))
	t.set_stylebox("pressed", "MenuBar", _box(Tokens.SURFACE_PRESSED))
	t.set_stylebox("disabled", "MenuBar", _box(Color(0, 0, 0, 0)))
	t.set_stylebox("focus", "MenuBar", _focus_ring())
	t.set_color("font_color", "MenuBar", Tokens.TEXT)
	t.set_color("font_hover_color", "MenuBar", Tokens.TEXT)
	t.set_color("font_pressed_color", "MenuBar", Tokens.FOCUS)
	t.set_color("font_disabled_color", "MenuBar", Tokens.TEXT_DISABLED)
	t.set_font_size("font_size", "MenuBar", Tokens.FONT_S)

	# Toast: floating glass card with a shadow.
	t.set_stylebox("panel", "Toast", _glass(Tokens.SURFACE, Tokens.RADIUS_M, Tokens.SPACE_M))

	# Dock button: borderless until hovered, accent colour set per app by the dock (a token).
	t.set_stylebox("normal", "DockButton", _box(Color(0, 0, 0, 0), Color(0, 0, 0, 0), Tokens.RADIUS_M))
	t.set_stylebox("hover", "DockButton", _box(Tokens.SURFACE_HOVER, Tokens.BORDER, Tokens.RADIUS_M))
	t.set_stylebox("pressed", "DockButton", _box(Tokens.SURFACE_PRESSED, Tokens.FOCUS, Tokens.RADIUS_M))
	t.set_stylebox("hover_pressed", "DockButton", _box(Tokens.SURFACE_PRESSED, Tokens.FOCUS, Tokens.RADIUS_M))
	t.set_stylebox("focus", "DockButton", _focus_ring(Tokens.RADIUS_M))
	t.set_font_size("font_size", "DockButton", Tokens.FONT_S)

	t.set_font_size("font_size", "HeaderLabel", Tokens.FONT_L)
	t.set_color("font_color", "HeaderLabel", Tokens.TEXT)
	t.set_font_size("font_size", "DimLabel", Tokens.FONT_S)
	t.set_color("font_color", "DimLabel", Tokens.TEXT_DIM)


# ---- bot -------------------------------------------------------------------------------

static func _fmt(v: Variant) -> String:
	if v is Color:
		return "#" + (v as Color).to_html(true)
	return str(v)


## Every token as name=value lines, sorted; dictionaries flattened as NAME.key=value.
static func token_lines() -> PackedStringArray:
	var out := PackedStringArray()
	var consts: Dictionary = (Tokens as Script).get_script_constant_map()
	var names: Array = consts.keys()
	names.sort()
	for n: String in names:
		var v: Variant = consts[n]
		if v is Dictionary:
			var keys: Array = (v as Dictionary).keys()
			keys.sort()
			for k: Variant in keys:
				out.append("%s.%s=%s" % [n, str(k), _fmt(v[k])])
		elif v is Script or v is Object:
			continue
		else:
			out.append("%s=%s" % [n, _fmt(v)])
	return out


## Every colour value in tokens.gd (including dictionary values such as ACCENTS).
static func token_colors() -> Array[Color]:
	var out: Array[Color] = []
	var consts: Dictionary = (Tokens as Script).get_script_constant_map()
	for v: Variant in consts.values():
		if v is Color:
			out.append(v)
		elif v is Dictionary:
			for d: Variant in (v as Dictionary).values():
				if d is Color:
					out.append(d)
	return out


static func is_token_color(c: Color) -> bool:
	for tc: Color in token_colors():
		if tc.is_equal_approx(c):
			return true
	return false


## One "path|override|#hex" line per colour override on `root` or below that is not a token.
static func violations(root: Node) -> PackedStringArray:
	var out := PackedStringArray()
	var colors := token_colors()
	var stack: Array[Node] = [root]
	while not stack.is_empty():
		var n: Node = stack.pop_back()
		if n is Control:
			var c := n as Control
			for prop: String in CHECKED_COLORS:
				if not c.has_theme_color_override(prop):
					continue
				var col: Color = c.get_theme_color(prop)
				var ok := false
				for tc: Color in colors:
					if tc.is_equal_approx(col):
						ok = true
						break
				if not ok:
					var path := "." if n == root else str(root.get_path_to(n))
					out.append("%s|%s|%s" % [path, prop, _fmt(col)])
		var kids := n.get_children()
		kids.reverse()
		stack.append_array(kids)
	return out


## Bot entry (`ui theme <args>`): "" / "tokens" | "check" (needs `root`).
static func bot(args: String, root: Node = null) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := "" if words.is_empty() else words[0]
	match cmd:
		"", "tokens":
			return "\n".join(token_lines())
		"check":
			if root == null:
				return "error: theme check needs a root node"
			var v := violations(root)
			v.append("violations=%d" % (v.size()))
			return "\n".join(v)
		_:
			return "error: unknown theme command '%s'" % cmd
