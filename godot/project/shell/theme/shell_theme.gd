extends RefCounted
## ReImagined (Godot shell): the design system. Builds the Godot `Theme` every shell piece and app
## inherits, only from `tokens.gd` values (docs/reimagined/GODOT_SHELL.md, "Theme").
##   var theme: Theme = ShellTheme.build()       # the active palette (Tokens.theme_name)
##   ShellTheme.build_with({"theme": "dark", "font_scale": 1.2})
##   ShellTheme.bot("tokens") / ShellTheme.bot("check", root)
## A modern macOS-like look: translucent glass surfaces, hairline borders, rounded controls with a
## soft shadow, a glowing focus ring, crisp procedurally drawn check boxes, switches and slider
## knobs (rendered at ICON_OVERSAMPLE x and shown at 1x, so they stay sharp on hiDPI screens).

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
	"Toolbar": "PanelContainer", "ToolbarButton": "Button", "AccentButton": "Button",
	"MenuBarButton": "MenuButton", "MenuAppLabel": "Label", "MenuBarLabel": "Label",
}

## Procedural icons are drawn this many times larger and shown at 1x (ImageTexture size override).
const ICON_OVERSAMPLE := 3

static var _fonts := {}       # weight -> SystemFont (shared by every built theme)
static var _icons := {}       # "<theme>/<name>" -> ImageTexture


# ---- styleboxes ------------------------------------------------------------------------

static func _box(bg: Color, border: Color = Color(0, 0, 0, 0), radius: int = Tokens.RADIUS_CONTROL,
		border_w: int = Tokens.BORDER_W, pad_x: int = Tokens.SPACE_S, pad_y: int = Tokens.SPACE_XS) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg
	sb.border_color = border
	sb.set_border_width_all(border_w if border.a > 0.0 else 0)
	sb.set_corner_radius_all(radius)
	sb.corner_detail = 12
	sb.content_margin_left = pad_x
	sb.content_margin_right = pad_x
	sb.content_margin_top = pad_y
	sb.content_margin_bottom = pad_y
	sb.anti_aliasing = true
	sb.anti_aliasing_size = 0.75
	return sb


static func _clear() -> Color:
	return Color(0, 0, 0, 0)


## Focus ring: no fill, a soft focus-coloured glow just outside the control (macOS style).
static func _focus_ring(p: Dictionary, radius: int = Tokens.RADIUS_CONTROL, hc: bool = false) -> StyleBoxFlat:
	var w := Tokens.HC_FOCUS_W if hc else Tokens.FOCUS_W
	var sb := StyleBoxFlat.new()
	sb.draw_center = false
	sb.border_color = p["focus"] if hc else p["focus_glow"]
	sb.set_border_width_all(w)
	sb.set_corner_radius_all(radius + w)
	sb.corner_detail = 12
	sb.set_expand_margin_all(w)
	sb.anti_aliasing = true
	return sb


static func _empty() -> StyleBoxEmpty:
	return StyleBoxEmpty.new()


## Floating glass card: translucent fill, hairline border, a big soft drop shadow.
static func _glass(p: Dictionary, bg: Color, radius: int, pad: int, shadow: int = Tokens.SHADOW) -> StyleBoxFlat:
	var sb := _box(bg, p["border"], radius, Tokens.BORDER_W, pad, pad)
	sb.shadow_color = p["shadow"]
	sb.shadow_size = shadow
	sb.shadow_offset = Vector2(0, Tokens.SHADOW_OFFSET)
	return sb


## A raised control: fill, hairline border and a 1-2 px shadow under it (depth without gradients).
static func _raised(p: Dictionary, bg: Color, radius: int = Tokens.RADIUS_CONTROL,
		pad_x: int = Tokens.SPACE_M, pad_y: int = Tokens.SPACE_XS) -> StyleBoxFlat:
	var sb := _box(bg, p["border"], radius, Tokens.BORDER_W, pad_x, pad_y)
	sb.shadow_color = p["scrim"]
	sb.shadow_size = 2
	sb.shadow_offset = Vector2(0, 1)
	return sb


# ---- fonts -----------------------------------------------------------------------------

## The UI font: a SystemFont over Tokens.FONT_FAMILIES (Inter, SF Pro Text, Segoe UI, ...; falls
## back to Godot's built-in font), grey antialiasing with light hinting and subpixel positioning,
## no mipmaps; Godot oversamples it to the stretched size so text is sharp at 2x.
static func font(weight: int = Tokens.FONT_WEIGHT) -> Font:
	if _fonts.has(weight):
		return _fonts[weight]
	var f := SystemFont.new()
	f.font_names = Tokens.FONT_FAMILIES
	f.font_weight = weight
	f.antialiasing = TextServer.FONT_ANTIALIASING_LCD
	f.hinting = TextServer.HINTING_LIGHT
	f.subpixel_positioning = TextServer.SUBPIXEL_POSITIONING_AUTO
	f.generate_mipmaps = false
	f.allow_system_fallback = true
	f.oversampling = 0.0
	_fonts[weight] = f
	return f


# ---- procedural icons (signed-distance shapes, antialiased) ------------------------------

static func _sd_round_box(pt: Vector2, c: Vector2, half: Vector2, r: float) -> float:
	var q := (pt - c).abs() - (half - Vector2(r, r))
	return Vector2(maxf(q.x, 0.0), maxf(q.y, 0.0)).length() + minf(maxf(q.x, q.y), 0.0) - r


static func _sd_segment(pt: Vector2, a: Vector2, b: Vector2) -> float:
	var pa := pt - a
	var ba := b - a
	var h := clampf(pa.dot(ba) / ba.dot(ba), 0.0, 1.0)
	return (pa - ba * h).length()


static func _over(dst: Color, src: Color, cov: float) -> Color:
	var a := src.a * clampf(cov, 0.0, 1.0)
	if a <= 0.0:
		return dst
	var out_a := a + dst.a * (1.0 - a)
	var rgb := (Color(src.r, src.g, src.b) * a + Color(dst.r, dst.g, dst.b) * dst.a * (1.0 - a)) / out_a
	return Color(rgb.r, rgb.g, rgb.b, out_a)


## Draws `layers` into a w x h (logical px) texture rendered ICON_OVERSAMPLE x larger. Each layer:
## {sd: Callable(pt: Vector2 in logical px) -> distance, color: Color, soft: float (px blur, shadow)}.
static func _paint(w: int, h: int, layers: Array) -> ImageTexture:
	var k := ICON_OVERSAMPLE
	var img := Image.create(w * k, h * k, false, Image.FORMAT_RGBA8)
	for y in h * k:
		for x in w * k:
			var pt := Vector2((x + 0.5) / k, (y + 0.5) / k)
			var col := Color(0, 0, 0, 0)
			for l: Dictionary in layers:
				var d: float = (l["sd"] as Callable).call(pt)
				var soft: float = l.get("soft", 0.0)
				var cov := clampf(0.5 - d * k, 0.0, 1.0) if soft <= 0.0 else clampf(0.5 - d / soft, 0.0, 1.0)
				col = _over(col, l["color"], cov)
			img.set_pixel(x, y, col)
	var tex := ImageTexture.create_from_image(img)
	tex.set_size_override(Vector2i(w, h))
	return tex


static func _icon(theme_name: String, icon_name: String, p: Dictionary) -> ImageTexture:
	var key := theme_name + "/" + icon_name
	if _icons.has(key):
		return _icons[key]
	var tex: ImageTexture
	var s := 16.0
	var c := Vector2(s, s) / 2.0
	var half := Vector2(s, s) / 2.0 - Vector2(1, 1)
	var dis := icon_name.ends_with("_disabled")
	var fill_on: Color = p["text_disabled"] if dis else p["focus"]
	match icon_name.trim_suffix("_disabled"):
		"check_off":
			tex = _paint(16, 16, [
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c + Vector2(0, 0.5), half, 4.0), "color": p["scrim"], "soft": 1.0},
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c, half, 4.0), "color": p["border_strong"]},
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c, half - Vector2(1, 1), 3.0), "color": p["text_disabled"] if dis else p["field"]},
			])
		"check_on":
			tex = _paint(16, 16, [
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c + Vector2(0, 0.5), half, 4.0), "color": p["scrim"], "soft": 1.0},
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c, half, 4.0), "color": fill_on},
				{"sd": func(q: Vector2) -> float: return minf(_sd_segment(q, Vector2(4.4, 8.4), Vector2(7.0, 11.0)),
						_sd_segment(q, Vector2(7.0, 11.0), Vector2(11.8, 5.2))) - 1.0, "color": Tokens.LIGHT_TEXT_INVERSE},
			])
		"radio_off":
			tex = _paint(16, 16, [
				{"sd": func(q: Vector2) -> float: return (q - c - Vector2(0, 0.5)).length() - 7.0, "color": p["scrim"], "soft": 1.0},
				{"sd": func(q: Vector2) -> float: return (q - c).length() - 7.0, "color": p["border_strong"]},
				{"sd": func(q: Vector2) -> float: return (q - c).length() - 6.0, "color": p["text_disabled"] if dis else p["field"]},
			])
		"radio_on":
			tex = _paint(16, 16, [
				{"sd": func(q: Vector2) -> float: return (q - c - Vector2(0, 0.5)).length() - 7.0, "color": p["scrim"], "soft": 1.0},
				{"sd": func(q: Vector2) -> float: return (q - c).length() - 7.0, "color": fill_on},
				{"sd": func(q: Vector2) -> float: return (q - c).length() - 2.6, "color": Tokens.LIGHT_TEXT_INVERSE},
			])
		"switch_off", "switch_on":
			var on := icon_name.begins_with("switch_on")
			var sw := Vector2(34, 20)
			var sc := sw / 2.0
			var kx := sw.x - 10.0 if on else 10.0
			tex = _paint(34, 20, [
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, sc, sc - Vector2(1, 1), 9.0), "color": fill_on if on else p["surface_pressed"]},
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, sc, sc - Vector2(1, 1), 9.0) if not on else 99.0, "color": p["border"]},
				{"sd": func(q: Vector2) -> float: return (q - Vector2(kx, 10.8)).length() - 8.0, "color": p["shadow"], "soft": 1.5},
				{"sd": func(q: Vector2) -> float: return (q - Vector2(kx, 10.0)).length() - 8.0, "color": Tokens.LIGHT_SURFACE_RAISED if not dis else p["surface_hover"]},
			])
		"knob":
			tex = _paint(20, 20, [
				{"sd": func(q: Vector2) -> float: return (q - Vector2(10, 11)).length() - 8.0, "color": p["shadow"], "soft": 1.5},
				{"sd": func(q: Vector2) -> float: return (q - Vector2(10, 10)).length() - 8.0, "color": p["border_strong"]},
				{"sd": func(q: Vector2) -> float: return (q - Vector2(10, 10)).length() - 7.0, "color": Tokens.LIGHT_SURFACE_RAISED},
			])
		"chevrons":
			var col: Color = p["text_dim"]
			tex = _paint(10, 14, [
				{"sd": func(q: Vector2) -> float: return minf(minf(_sd_segment(q, Vector2(2, 5), Vector2(5, 2)), _sd_segment(q, Vector2(5, 2), Vector2(8, 5))),
						minf(_sd_segment(q, Vector2(2, 9), Vector2(5, 12)), _sd_segment(q, Vector2(5, 12), Vector2(8, 9)))) - 0.75, "color": col},
			])
		"chevron_right":
			tex = _paint(8, 12, [
				{"sd": func(q: Vector2) -> float: return minf(_sd_segment(q, Vector2(2.5, 2.5), Vector2(5.5, 6)), _sd_segment(q, Vector2(5.5, 6), Vector2(2.5, 9.5))) - 0.75, "color": p["text_dim"]},
			])
		_:
			tex = _paint(1, 1, [])
	_icons[key] = tex
	return tex


## A white 16x16 glyph for icon buttons (tinted by the button's icon colours): "gear", "bell".
static func glyph(glyph_name: String) -> ImageTexture:
	var key := "glyph/" + glyph_name
	if _icons.has(key):
		return _icons[key]
	var white := Tokens.LIGHT_TEXT_INVERSE
	var c := Vector2(8, 8)
	var tex: ImageTexture
	match glyph_name:
		"gear":
			tex = _paint(16, 16, [{"color": white, "sd": func(q: Vector2) -> float:
				var v := q - c
				var a := atan2(v.y, v.x)
				var teeth := 5.6 + 1.3 * clampf(cos(a * 8.0) * 2.2, -1.0, 1.0)
				return maxf(v.length() - teeth, 2.4 - v.length())}])
		"bell":
			tex = _paint(16, 16, [{"color": white, "sd": func(q: Vector2) -> float:
				var body := maxf(_sd_round_box(q, Vector2(8, 7.6), Vector2(4.6, 5.4), 4.4), q.y - 12.0)
				var rim := _sd_round_box(q, Vector2(8, 11.6), Vector2(6.4, 0.9), 0.9)
				var clap := (q - Vector2(8, 13.8)).length() - 1.6
				var top := (q - Vector2(8, 1.9)).length() - 1.1
				return minf(minf(body, rim), minf(clap, top))}])
		_:
			tex = _paint(16, 16, [])
	_icons[key] = tex
	return tex


# ---- per type --------------------------------------------------------------------------

static func _button_like(t: Theme, type: String, p: Dictionary, hc: bool, radius: int = Tokens.RADIUS_CONTROL) -> void:
	t.set_stylebox("normal", type, _raised(p, p["surface_raised"], radius))
	t.set_stylebox("hover", type, _raised(p, p["surface_hover"], radius))
	t.set_stylebox("pressed", type, _raised(p, p["surface_pressed"], radius))
	t.set_stylebox("hover_pressed", type, _raised(p, p["surface_pressed"], radius))
	t.set_stylebox("disabled", type, _box(p["surface"], p["border"], radius, Tokens.BORDER_W, Tokens.SPACE_M))
	t.set_stylebox("focus", type, _focus_ring(p, radius, hc))
	t.set_color("font_color", type, p["text"])
	t.set_color("font_hover_color", type, p["text"])
	t.set_color("font_pressed_color", type, p["text"])
	t.set_color("font_hover_pressed_color", type, p["text"])
	t.set_color("font_focus_color", type, p["text"])
	t.set_color("font_disabled_color", type, p["text_disabled"])
	t.set_color("font_outline_color", type, p["text_inverse"])
	t.set_color("icon_normal_color", type, p["text"])
	t.set_color("icon_hover_color", type, p["text"])
	t.set_color("icon_pressed_color", type, p["focus"])
	t.set_color("icon_hover_pressed_color", type, p["focus"])
	t.set_color("icon_focus_color", type, p["text"])
	t.set_color("icon_disabled_color", type, p["text_disabled"])
	t.set_constant("h_separation", type, Tokens.SPACE_S)


static func _input_like(t: Theme, type: String, p: Dictionary, hc: bool) -> void:
	var normal := _box(p["field"], p["border_strong"], Tokens.RADIUS_CONTROL, Tokens.BORDER_W, Tokens.SPACE_S, Tokens.SPACE_XS)
	normal.shadow_color = p["scrim"]
	normal.shadow_size = 1
	t.set_stylebox("normal", type, normal)
	t.set_stylebox("focus", type, _focus_ring(p, Tokens.RADIUS_CONTROL, hc))
	t.set_stylebox("read_only", type, _box(p["surface"], p["border"], Tokens.RADIUS_CONTROL, Tokens.BORDER_W, Tokens.SPACE_S, Tokens.SPACE_XS))
	t.set_color("font_color", type, p["text"])
	t.set_color("font_placeholder_color", type, p["text_dim"])
	t.set_color("font_uneditable_color", type, p["text_dim"])
	t.set_color("font_selected_color", type, p["text"])
	t.set_color("font_outline_color", type, p["text_inverse"])
	t.set_color("caret_color", type, p["focus"])
	t.set_color("selection_color", type, p["selection"])
	t.set_color("clear_button_color", type, p["text_dim"])
	t.set_color("clear_button_color_pressed", type, p["focus"])
	t.set_constant("caret_width", type, 2)


static func _list_like(t: Theme, type: String, p: Dictionary, hc: bool) -> void:
	t.set_stylebox("panel", type, _box(p["field"], p["border"], Tokens.RADIUS_M, Tokens.BORDER_W,
			Tokens.SPACE_XS, Tokens.SPACE_XS))
	t.set_stylebox("focus", type, _focus_ring(p, Tokens.RADIUS_M, hc))
	# unfocused selection: the list keeps one selected-text colour (white), so the fill must carry it
	t.set_stylebox("selected", type, _box(p["selection_idle"], _clear(), Tokens.RADIUS_S))
	t.set_stylebox("selected_focus", type, _box(p["focus"], _clear(), Tokens.RADIUS_S))
	t.set_stylebox("hovered", type, _box(p["surface_hover"], _clear(), Tokens.RADIUS_S))
	t.set_stylebox("cursor", type, _box(_clear(), p["focus"], Tokens.RADIUS_S))
	t.set_stylebox("cursor_unfocused", type, _box(_clear(), p["border"], Tokens.RADIUS_S))
	t.set_color("font_color", type, p["text"])
	t.set_color("font_hovered_color", type, p["text"])
	t.set_color("font_selected_color", type, p["text_inverse"] if not hc else p["text"])
	t.set_color("font_outline_color", type, p["text_inverse"])
	t.set_color("guide_color", type, p["border"])
	t.set_constant("v_separation", type, Tokens.SPACE_XS)


static func build() -> Theme:
	return build_with({})


## The theme with settings applied (docs/reimagined/GODOT_SHELL.md, "Settings"):
##   theme ("light" | "dark" | "high_contrast"; default: the active Tokens.theme_name): the
##     palette (Tokens.palette(name)); high contrast also widens focus rings to HC_FOCUS_W;
##   font_scale (float, default 1.0): every font size, the default one included, scaled.
## build_with({}) is build(). Building does not change Tokens.theme_name (the desktop does that).
static func build_with(opts: Dictionary) -> Theme:
	var name := str(opts.get("theme", Tokens.theme_name))
	if not Tokens.THEMES.has(name):
		name = Tokens.DEFAULT_THEME
	var t := _build(name, Tokens.palette(name))
	var fs := float(opts.get("font_scale", 1.0))
	if not is_equal_approx(fs, 1.0) and fs > 0.0:
		_scale_fonts(t, fs)
	return t


static func _scale_fonts(t: Theme, f: float) -> void:
	t.default_font_size = maxi(1, roundi(Tokens.FONT_M * f))
	for type in t.get_type_list():
		for n in t.get_font_size_list(type):
			t.set_font_size(n, type, maxi(1, roundi(t.get_font_size(n, type) * f)))


static func _build(theme_name: String, p: Dictionary) -> Theme:
	var hc := theme_name == "high_contrast"
	var t := Theme.new()
	t.default_font = font()
	t.default_font_size = Tokens.FONT_M

	# Button and its relatives.
	_button_like(t, "Button", p, hc)
	_button_like(t, "OptionButton", p, hc)
	_button_like(t, "MenuButton", p, hc)
	t.set_icon("arrow", "OptionButton", _icon(theme_name, "chevrons", p))
	t.set_constant("arrow_margin", "OptionButton", Tokens.SPACE_S)
	# Primary button (macOS default button): filled with the focus colour, white text.
	t.set_stylebox("normal", "AccentButton", _raised(p, p["focus"]))
	t.set_stylebox("hover", "AccentButton", _raised(p, p["info"]))
	t.set_stylebox("pressed", "AccentButton", _raised(p, p["selection"]))
	t.set_stylebox("hover_pressed", "AccentButton", _raised(p, p["selection"]))
	for n in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color", "font_focus_color"]:
		t.set_color(n, "AccentButton", p["text_inverse"] if not hc else p["surface_pressed"])

	for type in ["CheckBox", "CheckButton"]:
		t.set_color("font_color", type, p["text"])
		t.set_color("font_hover_color", type, p["text"])
		t.set_color("font_pressed_color", type, p["text"])
		t.set_color("font_hover_pressed_color", type, p["text"])
		t.set_color("font_focus_color", type, p["text"])
		t.set_color("font_disabled_color", type, p["text_disabled"])
		for s in ["normal", "pressed", "disabled", "hover_pressed", "hover"]:
			t.set_stylebox(s, type, _box(_clear(), _clear(), Tokens.RADIUS_S, 0, Tokens.SPACE_XS, Tokens.SPACE_XS))
		t.set_stylebox("focus", type, _focus_ring(p, Tokens.RADIUS_S, hc))
		t.set_constant("h_separation", type, Tokens.SPACE_S)
	t.set_icon("checked", "CheckBox", _icon(theme_name, "check_on", p))
	t.set_icon("unchecked", "CheckBox", _icon(theme_name, "check_off", p))
	t.set_icon("checked_disabled", "CheckBox", _icon(theme_name, "check_on_disabled", p))
	t.set_icon("unchecked_disabled", "CheckBox", _icon(theme_name, "check_off_disabled", p))
	t.set_icon("radio_checked", "CheckBox", _icon(theme_name, "radio_on", p))
	t.set_icon("radio_unchecked", "CheckBox", _icon(theme_name, "radio_off", p))
	t.set_icon("radio_checked_disabled", "CheckBox", _icon(theme_name, "radio_on_disabled", p))
	t.set_icon("radio_unchecked_disabled", "CheckBox", _icon(theme_name, "radio_off_disabled", p))
	t.set_icon("checked", "CheckButton", _icon(theme_name, "switch_on", p))
	t.set_icon("unchecked", "CheckButton", _icon(theme_name, "switch_off", p))
	t.set_icon("checked_disabled", "CheckButton", _icon(theme_name, "switch_on_disabled", p))
	t.set_icon("unchecked_disabled", "CheckButton", _icon(theme_name, "switch_off_disabled", p))

	# Sliders: thin rounded track, focus-coloured fill, white round knob with a soft shadow.
	for sl in ["HSlider", "VSlider"]:
		var track := _box(p["surface_pressed"], p["border"], Tokens.RADIUS_PILL, Tokens.BORDER_W, 0, 0)
		var fill := _box(p["focus"], _clear(), Tokens.RADIUS_PILL, 0, 0, 0)
		if sl == "HSlider":
			track.content_margin_top = 2
			track.content_margin_bottom = 2
			fill.content_margin_top = 2
			fill.content_margin_bottom = 2
		else:
			track.content_margin_left = 2
			track.content_margin_right = 2
			fill.content_margin_left = 2
			fill.content_margin_right = 2
		t.set_stylebox("slider", sl, track)
		t.set_stylebox("grabber_area", sl, fill)
		t.set_stylebox("grabber_area_highlight", sl, fill)
		t.set_icon("grabber", sl, _icon(theme_name, "knob", p))
		t.set_icon("grabber_highlight", sl, _icon(theme_name, "knob", p))
		t.set_icon("grabber_disabled", sl, _icon(theme_name, "knob", p))
		t.set_stylebox("focus", sl, _focus_ring(p, Tokens.RADIUS_CONTROL, hc))

	# Text.
	t.set_color("font_color", "Label", p["text"])
	t.set_color("font_shadow_color", "Label", _clear())
	t.set_color("font_outline_color", "Label", p["text_inverse"])
	t.set_stylebox("normal", "Label", _empty())
	t.set_color("font_color", "TooltipLabel", p["text"])
	t.set_font_size("font_size", "TooltipLabel", Tokens.FONT_S)
	t.set_color("default_color", "RichTextLabel", p["text"])
	t.set_color("selection_color", "RichTextLabel", p["selection"])
	t.set_stylebox("normal", "RichTextLabel", _empty())
	t.set_font("bold_font", "RichTextLabel", font(Tokens.FONT_WEIGHT_BOLD))

	# Panels.
	t.set_stylebox("panel", "PanelContainer", _box(p["surface"], p["border"], Tokens.RADIUS_M,
			Tokens.BORDER_W, Tokens.SPACE_M, Tokens.SPACE_M))
	t.set_stylebox("panel", "Panel", _box(p["surface"], p["border"], Tokens.RADIUS_M))
	t.set_stylebox("panel", "TooltipPanel", _glass(p, p["surface_raised"], Tokens.RADIUS_S,
			Tokens.SPACE_S, Tokens.SHADOW / 2))
	(t.get_stylebox("panel", "TooltipPanel") as StyleBoxFlat).content_margin_top = Tokens.SPACE_XS
	(t.get_stylebox("panel", "TooltipPanel") as StyleBoxFlat).content_margin_bottom = Tokens.SPACE_XS
	t.set_stylebox("separator", "HSeparator", _line(p, true))
	t.set_stylebox("separator", "VSeparator", _line(p, false))

	# Inputs.
	_input_like(t, "LineEdit", p, hc)
	_input_like(t, "TextEdit", p, hc)
	t.set_color("current_line_color", "TextEdit", p["surface_hover"])
	t.set_color("background_color", "TextEdit", _clear())

	# Lists.
	_list_like(t, "ItemList", p, hc)
	_list_like(t, "Tree", p, hc)
	t.set_stylebox("title_button_normal", "Tree", _box(p["surface_raised"], p["border"], 0))
	t.set_stylebox("title_button_hover", "Tree", _box(p["surface_hover"], p["border"], 0))
	t.set_stylebox("title_button_pressed", "Tree", _box(p["surface_pressed"], p["border"], 0))
	t.set_color("title_button_color", "Tree", p["text_dim"])
	t.set_color("relationship_line_color", "Tree", p["border"])

	# Scrolling: thin rounded thumbs on a clear track (overlay-style), wider while hovered.
	t.set_stylebox("panel", "ScrollContainer", _empty())
	for bar in ["VScrollBar", "HScrollBar"]:
		var track := _box(_clear(), _clear(), Tokens.RADIUS_PILL, 0, 0, 0)
		var m := Tokens.SCROLLBAR_W / 2.0
		if bar == "VScrollBar":
			track.content_margin_left = m
			track.content_margin_right = m
		else:
			track.content_margin_top = m
			track.content_margin_bottom = m
		t.set_stylebox("scroll", bar, track)
		t.set_stylebox("scroll_focus", bar, track)
		t.set_stylebox("grabber", bar, _thumb(p["border_strong"], bar == "VScrollBar", 2))
		t.set_stylebox("grabber_highlight", bar, _thumb(p["text_dim"], bar == "VScrollBar", 1))
		t.set_stylebox("grabber_pressed", bar, _thumb(p["text_dim"], bar == "VScrollBar", 1))

	# Progress.
	t.set_stylebox("background", "ProgressBar", _box(p["surface_pressed"], p["border"], Tokens.RADIUS_PILL, Tokens.BORDER_W, 0, 3))
	t.set_stylebox("fill", "ProgressBar", _box(p["focus"], _clear(), Tokens.RADIUS_PILL, 0, 0, 3))
	t.set_color("font_color", "ProgressBar", p["text"])
	t.set_color("font_outline_color", "ProgressBar", p["text_inverse"])
	t.set_font_size("font_size", "ProgressBar", Tokens.FONT_S)

	# Popups: rounded glass menus; the hovered row is filled with the focus colour.
	t.set_stylebox("panel", "PopupMenu", _glass(p, p["surface_raised"], Tokens.RADIUS_M, Tokens.SPACE_XS + 1))
	t.set_stylebox("panel", "PopupPanel", _glass(p, p["surface_raised"], Tokens.RADIUS_M, Tokens.SPACE_S))
	var hov := _box(p["focus"], _clear(), Tokens.RADIUS_S, 0, Tokens.SPACE_S, 3)
	t.set_stylebox("hover", "PopupMenu", hov)
	var sep := _line(p, true)
	sep.content_margin_left = Tokens.SPACE_S
	sep.content_margin_right = Tokens.SPACE_S
	t.set_stylebox("separator", "PopupMenu", sep)
	t.set_stylebox("labeled_separator_left", "PopupMenu", sep)
	t.set_stylebox("labeled_separator_right", "PopupMenu", sep)
	t.set_color("font_color", "PopupMenu", p["text"])
	t.set_color("font_hover_color", "PopupMenu", p["text_inverse"] if not hc else p["text"])
	t.set_color("font_disabled_color", "PopupMenu", p["text_disabled"])
	t.set_color("font_separator_color", "PopupMenu", p["text_dim"])
	t.set_color("font_accelerator_color", "PopupMenu", p["text_dim"])
	t.set_color("font_outline_color", "PopupMenu", p["text_inverse"])
	t.set_constant("v_separation", "PopupMenu", Tokens.SPACE_S)
	t.set_constant("h_separation", "PopupMenu", Tokens.SPACE_S)
	t.set_constant("item_start_padding", "PopupMenu", Tokens.SPACE_S)
	t.set_constant("item_end_padding", "PopupMenu", Tokens.SPACE_L)
	t.set_icon("submenu", "PopupMenu", _icon(theme_name, "chevron_right", p))
	t.set_icon("checked", "PopupMenu", _icon(theme_name, "check_on", p))
	t.set_icon("unchecked", "PopupMenu", _icon(theme_name, "check_off", p))
	t.set_font_size("font_size", "PopupMenu", Tokens.FONT_M)

	# Tabs: a segmented control look (pill row, the selected tab raised).
	var tab_pad := Tokens.SPACE_M
	t.set_stylebox("panel", "TabContainer", _box(p["surface"], p["border"], Tokens.RADIUS_M,
			Tokens.BORDER_W, Tokens.SPACE_M, Tokens.SPACE_M))
	t.set_stylebox("tabbar_background", "TabContainer", _box(p["surface_pressed"], _clear(), Tokens.RADIUS_CONTROL, 0, 2, 2))
	for type in ["TabContainer", "TabBar"]:
		t.set_stylebox("tab_selected", type, _raised(p, p["surface_raised"], Tokens.RADIUS_S, tab_pad, 3))
		t.set_stylebox("tab_unselected", type, _box(_clear(), _clear(), Tokens.RADIUS_S, 0, tab_pad, 3))
		t.set_stylebox("tab_hovered", type, _box(p["surface_hover"], _clear(), Tokens.RADIUS_S, 0, tab_pad, 3))
		t.set_stylebox("tab_disabled", type, _box(_clear(), _clear(), Tokens.RADIUS_S, 0, tab_pad, 3))
		t.set_stylebox("tab_focus", type, _focus_ring(p, Tokens.RADIUS_S, hc))
		t.set_color("font_selected_color", type, p["text"])
		t.set_color("font_unselected_color", type, p["text_dim"])
		t.set_color("font_hovered_color", type, p["text"])
		t.set_color("font_disabled_color", type, p["text_disabled"])
		t.set_color("font_outline_color", type, p["text_inverse"])

	_variations(t, p, hc)
	return t


static func _line(p: Dictionary, horizontal: bool) -> StyleBoxLine:
	var sb := StyleBoxLine.new()
	sb.color = p["border"]
	sb.thickness = Tokens.BORDER_W
	sb.vertical = not horizontal
	return sb


static func _thumb(col: Color, vertical: bool, inset: int) -> StyleBoxFlat:
	var sb := _box(col, _clear(), Tokens.RADIUS_PILL, 0, 0, 0)
	if vertical:
		sb.expand_margin_left = -inset
		sb.expand_margin_right = -inset
	else:
		sb.expand_margin_top = -inset
		sb.expand_margin_bottom = -inset
	return sb


static func _variations(t: Theme, p: Dictionary, hc: bool) -> void:
	for v: String in VARIATIONS:
		t.set_type_variation(v, VARIATIONS[v])
	var bold := font(Tokens.FONT_WEIGHT_BOLD)

	# Window title bar: translucent titlebar colour, rounded top corners, bottom hairline.
	var title := _box(p["titlebar"], _clear(), Tokens.RADIUS_WINDOW, 0, Tokens.SPACE_S, Tokens.SPACE_XS)
	title.corner_radius_bottom_left = 0
	title.corner_radius_bottom_right = 0
	title.border_color = p["border"]
	title.border_width_bottom = Tokens.BORDER_W
	t.set_stylebox("panel", "TitleBar", title)

	# Window toolbar (apps): a strip under the title bar for colourful ToolbarButtons.
	var tool := _box(p["toolbar"], _clear(), 0, 0, Tokens.SPACE_S, Tokens.SPACE_XS + 1)
	tool.border_color = p["border"]
	tool.border_width_bottom = Tokens.BORDER_W
	t.set_stylebox("panel", "Toolbar", tool)
	t.set_stylebox("normal", "ToolbarButton", _box(_clear(), _clear(), Tokens.RADIUS_S, 0, Tokens.SPACE_S, Tokens.SPACE_XS))
	t.set_stylebox("hover", "ToolbarButton", _box(p["surface_hover"], _clear(), Tokens.RADIUS_S, 0, Tokens.SPACE_S, Tokens.SPACE_XS))
	t.set_stylebox("pressed", "ToolbarButton", _box(p["surface_pressed"], _clear(), Tokens.RADIUS_S, 0, Tokens.SPACE_S, Tokens.SPACE_XS))
	t.set_stylebox("hover_pressed", "ToolbarButton", _box(p["surface_pressed"], _clear(), Tokens.RADIUS_S, 0, Tokens.SPACE_S, Tokens.SPACE_XS))
	t.set_stylebox("disabled", "ToolbarButton", _box(_clear(), _clear(), Tokens.RADIUS_S, 0, Tokens.SPACE_S, Tokens.SPACE_XS))
	t.set_stylebox("focus", "ToolbarButton", _focus_ring(p, Tokens.RADIUS_S, hc))
	t.set_color("icon_normal_color", "ToolbarButton", p["focus"])
	t.set_color("icon_hover_color", "ToolbarButton", p["focus"])
	t.set_color("font_pressed_color", "ToolbarButton", p["focus"])
	t.set_font_size("font_size", "ToolbarButton", Tokens.FONT_S)

	# Top menu bar: the strip is glass drawn by the desktop; the panel adds the bottom hairline.
	var menu := _box(p["menu_bar"], _clear(), 0, 0, 0, 0)
	menu.border_color = p["border"]
	menu.border_width_bottom = Tokens.BORDER_W
	t.set_stylebox("panel", "MenuBarPanel", menu)
	t.set_font_size("font_size", "MenuBarPanel", Tokens.FONT_M - 1)
	# Menu titles (File, Edit, ...): flat until hovered or open, a rounded highlight then.
	for type in ["MenuBarButton", "MenuBar"]:
		var pad := Tokens.SPACE_S + 2
		t.set_stylebox("normal", type, _box(_clear(), _clear(), Tokens.RADIUS_S, 0, pad, 1))
		t.set_stylebox("hover", type, _box(p["surface_hover"], _clear(), Tokens.RADIUS_S, 0, pad, 1))
		t.set_stylebox("pressed", type, _box(p["surface_pressed"], _clear(), Tokens.RADIUS_S, 0, pad, 1))
		t.set_stylebox("hover_pressed", type, _box(p["surface_pressed"], _clear(), Tokens.RADIUS_S, 0, pad, 1))
		t.set_stylebox("disabled", type, _box(_clear(), _clear(), Tokens.RADIUS_S, 0, pad, 1))
		t.set_stylebox("focus", type, _focus_ring(p, Tokens.RADIUS_S, hc))
		t.set_color("font_color", type, p["text"])
		t.set_color("font_hover_color", type, p["text"])
		t.set_color("font_pressed_color", type, p["text"])
		t.set_color("font_hover_pressed_color", type, p["text"])
		t.set_color("font_focus_color", type, p["text"])
		t.set_color("font_disabled_color", type, p["text_disabled"])
		t.set_font_size("font_size", type, Tokens.FONT_M - 1)
	t.set_font("font", "MenuAppLabel", bold)
	t.set_font_size("font_size", "MenuAppLabel", Tokens.FONT_M - 1)
	t.set_color("font_color", "MenuAppLabel", p["text"])
	t.set_font_size("font_size", "MenuBarLabel", Tokens.FONT_M - 1)
	t.set_color("font_color", "MenuBarLabel", p["text"])

	# Toast: floating glass card with a big soft shadow.
	t.set_stylebox("panel", "Toast", _glass(p, p["surface"], Tokens.RADIUS_M + 4, Tokens.SPACE_M))

	# Dock button: borderless until hovered, accent colour set per app by the dock (a token).
	t.set_stylebox("normal", "DockButton", _box(_clear(), _clear(), Tokens.RADIUS_M))
	t.set_stylebox("hover", "DockButton", _box(p["surface_hover"], _clear(), Tokens.RADIUS_M))
	t.set_stylebox("pressed", "DockButton", _box(p["surface_pressed"], _clear(), Tokens.RADIUS_M))
	t.set_stylebox("hover_pressed", "DockButton", _box(p["surface_pressed"], _clear(), Tokens.RADIUS_M))
	t.set_stylebox("focus", "DockButton", _focus_ring(p, Tokens.RADIUS_M, hc))
	t.set_font_size("font_size", "DockButton", Tokens.FONT_S)

	t.set_font("font", "HeaderLabel", bold)
	t.set_font_size("font_size", "HeaderLabel", Tokens.FONT_L)
	t.set_color("font_color", "HeaderLabel", p["text"])
	t.set_font_size("font_size", "DimLabel", Tokens.FONT_S)
	t.set_color("font_color", "DimLabel", p["text_dim"])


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
