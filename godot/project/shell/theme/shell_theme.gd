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
	"Segmented": "PanelContainer", "SegmentButton": "Button", "GroupBox": "PanelContainer",
	"SectionLabel": "Label", "ValueLabel": "Label",
}

## Procedural icons are drawn this many times larger and shown at 1x (ImageTexture size override),
## with mipmaps, so they stay sharp at 2x-4x and smooth when shown at 1x (the project's default
## canvas filter is linear with mipmaps).
const ICON_OVERSAMPLE := Tokens.ICON_OVERSAMPLE

static var _fonts := {}       # weight -> SystemFont (shared by every built theme)
static var _icons := {}       # "<theme>/<name>" -> ImageTexture
## Effective display scale (stretch x content scale) the desktop last reported; fonts follow it.
static var display_scale := 1.0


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
## `hug` (text fields): the ring starts on the control's own border, so the field edge turns accent.
static func _focus_ring(p: Dictionary, radius: int = Tokens.RADIUS_CONTROL, hc: bool = false, hug: bool = false) -> StyleBoxFlat:
	var w := Tokens.HC_FOCUS_W if hc else Tokens.FOCUS_W
	var out := w - 1 if hug else w
	var sb := StyleBoxFlat.new()
	sb.draw_center = false
	sb.border_color = p["focus"] if hc else p["focus_glow"]
	sb.set_border_width_all(w)
	sb.set_corner_radius_all(radius + out)
	sb.corner_detail = 12
	sb.set_expand_margin_all(out)
	sb.anti_aliasing = true
	sb.anti_aliasing_size = 1.0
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
	f.subpixel_positioning = TextServer.SUBPIXEL_POSITIONING_AUTO
	f.generate_mipmaps = false
	f.allow_system_fallback = true
	f.oversampling = 0.0
	f.multichannel_signed_distance_field = false   # MSDF is softer than hinted bitmaps at 12-14 px
	_apply_font_quality(f)
	_fonts[weight] = f
	return f


## Tabular (fixed-width) digits, for value columns that must line up: ValueLabel.
static func font_tabular() -> Font:
	var key := -1
	if _fonts.has(key):
		return _fonts[key]
	var f := FontVariation.new()
	f.base_font = font()
	f.opentype_features = {TextServerManager.get_primary_interface().name_to_tag("tnum"): 1}
	_fonts[key] = f
	return f


## Text quality for the current display_scale: at 1x-1.5x LCD subpixel antialiasing with light
## hinting (crisp on Windows / standard monitors); from Tokens.FONT_GRAY_AT (Retina, 4K at 200%)
## greyscale antialiasing and no hinting, like macOS, so glyph shapes stay true. Godot renders
## every glyph at the real pixel size (canvas_items stretch + font oversampling).
static func font_quality(scale: float) -> Dictionary:
	var hi := scale >= Tokens.FONT_GRAY_AT
	return {"antialiasing": TextServer.FONT_ANTIALIASING_GRAY if hi else TextServer.FONT_ANTIALIASING_LCD,
		"hinting": TextServer.HINTING_NONE if hi else TextServer.HINTING_LIGHT}


static func _apply_font_quality(f: SystemFont) -> void:
	var q := font_quality(display_scale)
	if f.antialiasing != q["antialiasing"]:
		f.antialiasing = q["antialiasing"]
	if f.hinting != q["hinting"]:
		f.hinting = q["hinting"]


## The desktop calls this when the effective display scale changes (shell/settings/display_scale.gd).
static func set_display_scale(scale: float) -> void:
	display_scale = scale if scale > 0.0 else 1.0
	for f: Variant in _fonts.values():
		if f is SystemFont:
			_apply_font_quality(f as SystemFont)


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


## Draws `layers` into a w x h (logical px) texture rendered ICON_OVERSAMPLE x larger, with
## mipmaps. Each layer: {sd: Callable(pt: Vector2 in logical px) -> distance, color: Color,
## soft: float (px blur, shadow), grad: [top Color, bottom Color] (optional vertical gradient
## between grad_y0 and grad_y1 in logical px, replacing color)}.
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
				if cov <= 0.0:
					continue
				var lc: Color = l.get("color", Color(0, 0, 0, 0))
				if l.has("grad"):
					var y0: float = l.get("grad_y0", 0.0)
					var y1: float = l.get("grad_y1", float(h))
					var g: Array = l["grad"]
					lc = (g[0] as Color).lerp(g[1], clampf((pt.y - y0) / maxf(y1 - y0, 0.001), 0.0, 1.0))
				col = _over(col, lc, cov)
			img.set_pixel(x, y, col)
	img.generate_mipmaps()
	var tex := ImageTexture.create_from_image(img)
	tex.set_size_override(Vector2i(w, h))
	return tex


## A macOS push-button face as a 9-patch: vertical gradient top..bottom, hairline border, a soft
## shadow below and an optional 1 px inner top rim; painted oversampled, shown at any size.
## Shadow room (pad) is drawn outside the control through expand margins. `fill` (meta) is the
## top colour, for tests and the bot.
static func _gradient_box(key: String, top: Color, bottom: Color, border: Color, shadow: Color,
		rim: Color = Color(0, 0, 0, 0), radius: float = Tokens.RADIUS_CONTROL,
		pad_x: int = Tokens.SPACE_M, pad_y: int = Tokens.SPACE_XS) -> StyleBoxTexture:
	var tex: ImageTexture
	if _icons.has(key):
		tex = _icons[key]
	else:
		var pad := 3.0
		var r := radius
		var w := int(2.0 * (r + pad) + 2.0)
		var h := int(2.0 * (r + pad) + 6.0)
		var c := Vector2(w, h) / 2.0
		var half := Vector2(w, h) / 2.0 - Vector2(pad, pad)
		var sy := Tokens.BUTTON_SHADOW_Y
		var layers: Array = [
			{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c + Vector2(0, sy), half, r), "color": shadow, "soft": Tokens.BUTTON_SHADOW_BLUR},
			{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c, half, r), "color": border},
			{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c, half - Vector2(1, 1), r - 1.0), "grad": [top, bottom],
				"grad_y0": pad, "grad_y1": h - pad},
		]
		if rim.a > 0.0:
			layers.append({"sd": func(q: Vector2) -> float:
				return maxf(_sd_round_box(q, c, half - Vector2(1, 1), r - 1.0), -(_sd_round_box(q, c + Vector2(0, 1), half - Vector2(1, 1), r - 1.0))), "color": rim})
		tex = _paint(w, h, layers)
		tex.set_meta("pad", pad)
		_icons[key] = tex
	var p: float = tex.get_meta("pad")
	var sb := StyleBoxTexture.new()
	sb.texture = tex
	var m := p + radius
	sb.texture_margin_left = m
	sb.texture_margin_right = m
	sb.texture_margin_top = m
	sb.texture_margin_bottom = m
	sb.expand_margin_left = p
	sb.expand_margin_right = p
	sb.expand_margin_top = p
	sb.expand_margin_bottom = p
	sb.content_margin_left = pad_x
	sb.content_margin_right = pad_x
	sb.content_margin_top = pad_y
	sb.content_margin_bottom = pad_y
	sb.set_meta("fill", top)
	return sb


## Colours one SegmentButton: while pressed (selected) it is filled with `col` (an app accent,
## a token) and its text turns white, so a segmented toolbar shows each app's colour.
static func tint_segment(b: Button, col: Color) -> void:
	var base := b.get_theme_stylebox("pressed", "SegmentButton") as StyleBoxFlat
	if base == null:
		return
	var sb := base.duplicate() as StyleBoxFlat
	sb.bg_color = col
	sb.border_color = col.darkened(0.15)
	b.add_theme_stylebox_override("pressed", sb)
	b.add_theme_stylebox_override("hover_pressed", sb)
	b.add_theme_color_override("font_pressed_color", Tokens.LIGHT_TEXT_INVERSE)
	b.add_theme_color_override("font_hover_pressed_color", Tokens.LIGHT_TEXT_INVERSE)


## The main fill colour of a theme stylebox: bg_color of a flat box, the top of a gradient box.
static func fill_of(sb: StyleBox) -> Color:
	if sb is StyleBoxFlat:
		return (sb as StyleBoxFlat).bg_color
	if sb != null and sb.has_meta("fill"):
		return sb.get_meta("fill")
	return Color(0, 0, 0, 0)


static func _icon(theme_name: String, icon_name: String, p: Dictionary) -> ImageTexture:
	var key := theme_name + "/" + icon_name
	if _icons.has(key):
		return _icons[key]
	var wp := Tokens.widget_palette(theme_name)
	var tex: ImageTexture
	var s := float(Tokens.CHECK_SIZE)
	var c := Vector2(s, s) / 2.0
	var half := Vector2(s, s) / 2.0 - Vector2(1, 1)
	var cr := Tokens.CHECK_RADIUS
	var dis := icon_name.ends_with("_disabled")
	var fill_on: Color = p["text_disabled"] if dis else p["focus"]
	var acc_top: Color = p["text_disabled"] if dis else wp["accent_top"]
	var acc_bot: Color = p["text_disabled"] if dis else wp["accent_bottom"]
	var mark: Color = wp["chevron"]
	var sz := Tokens.CHECK_SIZE
	match icon_name.trim_suffix("_disabled"):
		"check_off":
			tex = _paint(sz, sz, [
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c + Vector2(0, 0.5), half, cr), "color": wp["button_shadow"], "soft": 1.0},
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c, half, cr), "color": wp["check_border"]},
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c, half - Vector2(1, 1), cr - 1.0), "color": p["text_disabled"] if dis else wp["check_fill"]},
			])
		"check_on":
			tex = _paint(sz, sz, [
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c + Vector2(0, 0.5), half, cr), "color": wp["button_shadow"], "soft": 1.0},
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, c, half, cr), "grad": [acc_top, acc_bot], "grad_y0": 1.0, "grad_y1": s - 1.0},
				{"sd": func(q: Vector2) -> float: return minf(_sd_segment(q, Vector2(4.5, 8.3), Vector2(7.0, 10.8)),
						_sd_segment(q, Vector2(7.0, 10.8), Vector2(11.6, 5.3))) - 0.95, "color": mark},
			])
		"radio_off":
			tex = _paint(sz, sz, [
				{"sd": func(q: Vector2) -> float: return (q - c - Vector2(0, 0.5)).length() - 7.0, "color": wp["button_shadow"], "soft": 1.0},
				{"sd": func(q: Vector2) -> float: return (q - c).length() - 7.0, "color": wp["check_border"]},
				{"sd": func(q: Vector2) -> float: return (q - c).length() - 6.0, "color": p["text_disabled"] if dis else wp["check_fill"]},
			])
		"radio_on":
			tex = _paint(sz, sz, [
				{"sd": func(q: Vector2) -> float: return (q - c - Vector2(0, 0.5)).length() - 7.0, "color": wp["button_shadow"], "soft": 1.0},
				{"sd": func(q: Vector2) -> float: return (q - c).length() - 7.0, "grad": [acc_top, acc_bot], "grad_y0": 1.0, "grad_y1": s - 1.0},
				{"sd": func(q: Vector2) -> float: return (q - c).length() - 2.8, "color": mark},
			])
		"switch_off", "switch_on":
			var on := icon_name.begins_with("switch_on")
			var sw := Tokens.SWITCH_SIZE
			var sc := sw / 2.0
			var tr := sc - Vector2(1, 1)
			var kr := sc.y - 3.0                     # knob radius, 2 px inside the track
			var kx := sw.x - sc.y if on else sc.y
			tex = _paint(int(sw.x), int(sw.y), [
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, sc, tr, tr.y), "color": fill_on if on else wp["switch_off"]},
				{"sd": func(q: Vector2) -> float: return (q - Vector2(kx, sc.y + 0.8)).length() - kr, "color": wp["knob_shadow"], "soft": 1.6},
				{"sd": func(q: Vector2) -> float: return (q - Vector2(kx, sc.y)).length() - kr, "color": wp["knob_border"]},
				{"sd": func(q: Vector2) -> float: return (q - Vector2(kx, sc.y)).length() - (kr - 0.5), "color": wp["knob"] if not dis else p["surface_hover"]},
			])
		"knob":
			var ks := Tokens.KNOB_SIZE
			var kc := Vector2(ks, ks) / 2.0
			var kr := kc.x - 2.5
			tex = _paint(ks, ks, [
				{"sd": func(q: Vector2) -> float: return (q - kc - Vector2(0, 1.0)).length() - kr, "color": wp["knob_shadow"], "soft": 2.0},
				{"sd": func(q: Vector2) -> float: return (q - kc).length() - kr, "color": wp["knob_border"]},
				{"sd": func(q: Vector2) -> float: return (q - kc).length() - (kr - 0.5), "color": wp["knob"]},
			])
		"chevrons":
			var col: Color = p["text_dim"]
			tex = _paint(10, 14, [
				{"sd": func(q: Vector2) -> float: return minf(minf(_sd_segment(q, Vector2(2, 5), Vector2(5, 2)), _sd_segment(q, Vector2(5, 2), Vector2(8, 5))),
						minf(_sd_segment(q, Vector2(2, 9), Vector2(5, 12)), _sd_segment(q, Vector2(5, 12), Vector2(8, 9)))) - 0.75, "color": col},
			])
		"chevrons_box":
			# macOS pop-up button: white up/down chevrons on an accent rounded square.
			var bc := Vector2(8, 9)
			tex = _paint(16, 18, [
				{"sd": func(q: Vector2) -> float: return _sd_round_box(q, bc, Vector2(8, 8), 4.5), "grad": [acc_top, acc_bot], "grad_y0": 1.0, "grad_y1": 17.0},
				{"sd": func(q: Vector2) -> float: return minf(minf(_sd_segment(q, Vector2(5.2, 7.2), Vector2(8, 4.6)), _sd_segment(q, Vector2(8, 4.6), Vector2(10.8, 7.2))),
						minf(_sd_segment(q, Vector2(5.2, 10.8), Vector2(8, 13.4)), _sd_segment(q, Vector2(8, 13.4), Vector2(10.8, 10.8)))) - 0.8, "color": mark},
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

static func _button_like(t: Theme, type: String, p: Dictionary, hc: bool, radius: int = Tokens.RADIUS_CONTROL,
		theme_name: String = "") -> void:
	if Tokens.WIDGET_GRADIENT and not hc and theme_name != "":
		# macOS push button: soft vertical gradient, hairline border, 1 px soft shadow.
		var wp := Tokens.widget_palette(theme_name)
		var k := theme_name + "/btn"
		t.set_stylebox("normal", type, _gradient_box(k, wp["button_top"], wp["button_bottom"], wp["button_border"], wp["button_shadow"], Color(0, 0, 0, 0), radius))
		t.set_stylebox("hover", type, _gradient_box(k + "_hover", wp["button_hover_top"], wp["button_hover_bottom"], wp["button_border"], wp["button_shadow"], Color(0, 0, 0, 0), radius))
		var pr := _gradient_box(k + "_pressed", wp["button_pressed_top"], wp["button_pressed_bottom"], wp["button_border"], wp["button_shadow"], Color(0, 0, 0, 0), radius)
		t.set_stylebox("pressed", type, pr)
		t.set_stylebox("hover_pressed", type, pr)
	else:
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


static func _input_like(t: Theme, type: String, p: Dictionary, hc: bool, theme_name: String = Tokens.DEFAULT_THEME) -> void:
	var wp := Tokens.widget_palette(theme_name)
	var normal := _box(p["field"], wp["field_border"], Tokens.RADIUS_CONTROL - 2, Tokens.BORDER_W, Tokens.SPACE_S, Tokens.SPACE_XS)
	normal.shadow_color = p["scrim"]
	normal.shadow_size = 1
	t.set_stylebox("normal", type, normal)
	t.set_stylebox("focus", type, _focus_ring(p, Tokens.RADIUS_CONTROL - 2, hc, true))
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
	# Selected rows: an opaque accent fill with light text in every theme (macOS). Unfocused lists
	# use the quieter selection_idle fill. High contrast keeps its dark selection fill when focused
	# too (white text on the yellow focus colour was unreadable) and marks focus with a yellow rim.
	var sel_text: Color = _lighter(p["text"], p["text_inverse"])
	var sel_focus: Color = p["selection_idle"] if hc else p["focus"]
	var rim: Color = p["focus"] if hc else _clear()
	var rim_w := Tokens.BORDER_W * 2 if hc else 0
	t.set_stylebox("selected", type, _box(p["selection_idle"], _clear(), Tokens.RADIUS_S))
	t.set_stylebox("selected_focus", type, _box(sel_focus, rim, Tokens.RADIUS_S, rim_w))
	t.set_stylebox("hovered", type, _box(p["surface_hover"], _clear(), Tokens.RADIUS_S))
	# Godot 4.4 draws these when the pointer rests on the selected row (just clicked). Left
	# unset they fall back to the engine's faint default fill, so the row showed white text on
	# white: the "blank selected row" playtest bug (s2 #6, s3 F1, s4 #33).
	t.set_stylebox("hovered_selected", type, _box(p["selection_idle"], _clear(), Tokens.RADIUS_S))
	t.set_stylebox("hovered_selected_focus", type, _box(sel_focus, rim, Tokens.RADIUS_S, rim_w))
	t.set_stylebox("hovered_dimmed", type, _box(p["surface_hover"], _clear(), Tokens.RADIUS_S))
	t.set_stylebox("cursor", type, _box(_clear(), p["focus"], Tokens.RADIUS_S))
	t.set_stylebox("cursor_unfocused", type, _box(_clear(), p["border"], Tokens.RADIUS_S))
	t.set_color("font_color", type, p["text"])
	t.set_color("font_hovered_color", type, p["text"])
	t.set_color("font_selected_color", type, sel_text)
	t.set_color("font_hovered_selected_color", type, sel_text)
	t.set_color("font_outline_color", type, p["text_inverse"])
	t.set_color("guide_color", type, p["border"])
	t.set_constant("v_separation", type, Tokens.SPACE_XS)


static func _opaque(c: Color) -> Color:
	return Color(c.r, c.g, c.b, 1.0)


static func _lighter(a: Color, b: Color) -> Color:
	return a if a.get_luminance() >= b.get_luminance() else b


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
	_button_like(t, "Button", p, hc, Tokens.RADIUS_CONTROL, theme_name)
	_button_like(t, "OptionButton", p, hc, Tokens.RADIUS_CONTROL, theme_name)
	_button_like(t, "MenuButton", p, hc, Tokens.RADIUS_CONTROL, theme_name)
	# Pop-up button: accent square with up/down chevrons at the right end (plain chevrons in HC).
	t.set_icon("arrow", "OptionButton", _icon(theme_name, "chevrons" if hc else "chevrons_box", p))
	t.set_constant("arrow_margin", "OptionButton", Tokens.SPACE_XS - 1)
	for st in ["normal", "hover", "pressed", "hover_pressed", "disabled"]:
		var ob := t.get_stylebox(st, "OptionButton").duplicate() as StyleBox
		ob.content_margin_left = Tokens.SPACE_M - 2
		t.set_stylebox(st, "OptionButton", ob)
	# Primary button (macOS default button): accent gradient with a light top rim, white text.
	var wpa := Tokens.widget_palette(theme_name)
	if Tokens.WIDGET_GRADIENT and not hc:
		var ka := theme_name + "/accent"
		t.set_stylebox("normal", "AccentButton", _gradient_box(ka, wpa["accent_top"], wpa["accent_bottom"], wpa["accent_border"], wpa["button_shadow"], wpa["accent_rim"]))
		t.set_stylebox("hover", "AccentButton", _gradient_box(ka + "_hover", wpa["accent_hover_top"], wpa["accent_hover_bottom"], wpa["accent_border"], wpa["button_shadow"], wpa["accent_rim"]))
		var apr := _gradient_box(ka + "_pressed", wpa["accent_pressed_top"], wpa["accent_pressed_bottom"], wpa["accent_border"], wpa["button_shadow"])
		t.set_stylebox("pressed", "AccentButton", apr)
		t.set_stylebox("hover_pressed", "AccentButton", apr)
	else:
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
	var wps := Tokens.widget_palette(theme_name)
	var th := Tokens.SLIDER_TRACK_H / 2.0
	for sl in ["HSlider", "VSlider"]:
		var track := _box(wps["slider_track"], _clear(), Tokens.RADIUS_PILL, 0, 0, 0)
		var fill := _box(p["focus"], _clear(), Tokens.RADIUS_PILL, 0, 0, 0)
		if sl == "HSlider":
			track.content_margin_top = th
			track.content_margin_bottom = th
			fill.content_margin_top = th
			fill.content_margin_bottom = th
		else:
			track.content_margin_left = th
			track.content_margin_right = th
			fill.content_margin_left = th
			fill.content_margin_right = th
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
	_input_like(t, "LineEdit", p, hc, theme_name)
	_input_like(t, "TextEdit", p, hc, theme_name)
	t.set_color("current_line_color", "TextEdit", p["surface_hover"])
	t.set_color("background_color", "TextEdit", _clear())

	# Lists.
	_list_like(t, "ItemList", p, hc)
	_list_like(t, "Tree", p, hc)
	# Column titles are opaque: a list scrolled under them showed its rows through (playtest R21).
	t.set_stylebox("title_button_normal", "Tree", _box(_opaque(p["surface_raised"]), p["border"], 0))
	t.set_stylebox("title_button_hover", "Tree", _box(_opaque(p["surface_hover"]), p["border"], 0))
	t.set_stylebox("title_button_pressed", "Tree", _box(_opaque(p["surface_pressed"]), p["border"], 0))
	for st in ["title_button_normal", "title_button_hover", "title_button_pressed"]:
		(t.get_stylebox(st, "Tree") as StyleBoxFlat).expand_margin_bottom = 3   # covers the sliver above the first row
	t.set_color("title_button_color", "Tree", p["text_dim"])
	t.set_color("relationship_line_color", "Tree", p["border"])

	# Scrolling: thin rounded thumbs on a clear track (overlay-style), wider while hovered.
	t.set_stylebox("panel", "ScrollContainer", _empty())
	# Overlay-style pills: a thin thumb at rest that thickens while hovered or dragged.
	var wpb := Tokens.widget_palette(theme_name)
	var bar_w := Tokens.SCROLL_THUMB_HOVER + 2
	for bar in ["VScrollBar", "HScrollBar"]:
		var track := _box(_clear(), _clear(), Tokens.RADIUS_PILL, 0, 0, 0)
		var m := bar_w / 2.0
		if bar == "VScrollBar":
			track.content_margin_left = m
			track.content_margin_right = m
		else:
			track.content_margin_top = m
			track.content_margin_bottom = m
		t.set_stylebox("scroll", bar, track)
		t.set_stylebox("scroll_focus", bar, track)
		var v: bool = bar == "VScrollBar"
		var idle := (bar_w - Tokens.SCROLL_THUMB_IDLE) / 2
		var hot := (bar_w - Tokens.SCROLL_THUMB_HOVER) / 2
		t.set_stylebox("grabber", bar, _thumb(wpb["scroll_thumb"], v, idle))
		t.set_stylebox("grabber_highlight", bar, _thumb(wpb["scroll_thumb_hover"], v, hot))
		t.set_stylebox("grabber_pressed", bar, _thumb(wpb["scroll_thumb_hover"], v, hot))

	# Progress.
	var ph := Tokens.PROGRESS_H / 2
	t.set_stylebox("background", "ProgressBar", _box(wpb["progress_track"], _clear(), Tokens.RADIUS_PILL, 0, 0, ph))
	t.set_stylebox("fill", "ProgressBar", _box(p["focus"], _clear(), Tokens.RADIUS_PILL, 0, 0, ph))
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
	# TabContainer: a segmented control (grey track, the selected segment a raised white pill).
	# TabBar alone: pill tabs (the selected tab a soft filled capsule).
	var tab_pad := Tokens.SPACE_M
	var sp := Tokens.SEGMENT_PAD
	var seg_r := Tokens.RADIUS_CONTROL - sp
	var tab_vpad := (Tokens.SEGMENT_H - 2 * sp - Tokens.FONT_M - 4) / 2
	t.set_stylebox("panel", "TabContainer", _box(p["surface"], p["border"], Tokens.RADIUS_M,
			Tokens.BORDER_W, Tokens.SPACE_M, Tokens.SPACE_M))
	t.set_stylebox("tabbar_background", "TabContainer", _box(wpb["segment_track"], _clear(), Tokens.RADIUS_CONTROL, 0, sp, sp))
	for type in ["TabContainer", "TabBar"]:
		var pill: bool = type == "TabBar"
		var r := Tokens.RADIUS_PILL if pill else seg_r
		var sel := _segment_selected(p, wpb, r, tab_pad, tab_vpad) if not pill else _box(wpb["tab_pill"], _clear(), r, 0, tab_pad, tab_vpad + sp)
		t.set_stylebox("tab_selected", type, sel)
		t.set_stylebox("tab_unselected", type, _box(_clear(), _clear(), r, 0, tab_pad, tab_vpad + (sp if pill else 0)))
		t.set_stylebox("tab_hovered", type, _box(wpb["segment_hover"], _clear(), r, 0, tab_pad, tab_vpad + (sp if pill else 0)))
		t.set_stylebox("tab_disabled", type, _box(_clear(), _clear(), r, 0, tab_pad, tab_vpad + (sp if pill else 0)))
		t.set_stylebox("tab_focus", type, _focus_ring(p, r if not pill else Tokens.RADIUS_CONTROL, hc))
		t.set_color("font_selected_color", type, p["text"])
		t.set_color("font_unselected_color", type, p["text_dim"])
		t.set_color("font_hovered_color", type, p["text"])
		t.set_color("font_disabled_color", type, p["text_disabled"])
		t.set_color("font_outline_color", type, p["text_inverse"])

	_variations(t, p, hc, theme_name)
	return t


static func _line(p: Dictionary, horizontal: bool) -> StyleBoxLine:
	var sb := StyleBoxLine.new()
	sb.color = p["border"]
	sb.thickness = Tokens.BORDER_W
	sb.vertical = not horizontal
	return sb


## The selected segment of a segmented control: a raised pill (fill, hairline, soft 1 px shadow).
static func _segment_selected(p: Dictionary, wp: Dictionary, radius: int, pad_x: int, pad_y: int) -> StyleBoxFlat:
	var sb := _box(wp["segment_selected"], wp["button_border"], radius, Tokens.BORDER_W, pad_x, pad_y)
	sb.shadow_color = wp["button_shadow"]
	sb.shadow_size = 2
	sb.shadow_offset = Vector2(0, 1)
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


static func _variations(t: Theme, p: Dictionary, hc: bool, theme_name: String = Tokens.DEFAULT_THEME) -> void:
	for v: String in VARIATIONS:
		t.set_type_variation(v, VARIATIONS[v])
	var bold := font(Tokens.FONT_WEIGHT_BOLD)
	var wp := Tokens.widget_palette(theme_name)

	# Segmented control: a "Segmented" PanelContainer (the grey track) holding an HBoxContainer of
	# toggle-mode "SegmentButton"s in one ButtonGroup; the pressed one is a raised pill.
	var sp := Tokens.SEGMENT_PAD
	t.set_stylebox("panel", "Segmented", _box(wp["segment_track"], _clear(), Tokens.RADIUS_CONTROL, 0, sp, sp))
	var seg_r := Tokens.RADIUS_CONTROL - sp
	var seg_v := (Tokens.SEGMENT_H - 2 * sp - Tokens.FONT_M - 4) / 2
	t.set_stylebox("normal", "SegmentButton", _box(_clear(), _clear(), seg_r, 0, Tokens.SPACE_M, seg_v))
	t.set_stylebox("hover", "SegmentButton", _box(wp["segment_hover"], _clear(), seg_r, 0, Tokens.SPACE_M, seg_v))
	t.set_stylebox("pressed", "SegmentButton", _segment_selected(p, wp, seg_r, Tokens.SPACE_M, seg_v))
	t.set_stylebox("hover_pressed", "SegmentButton", _segment_selected(p, wp, seg_r, Tokens.SPACE_M, seg_v))
	t.set_stylebox("disabled", "SegmentButton", _box(_clear(), _clear(), seg_r, 0, Tokens.SPACE_M, seg_v))
	t.set_stylebox("focus", "SegmentButton", _focus_ring(p, seg_r, hc))
	for n in ["font_color", "font_hover_color", "font_focus_color"]:
		t.set_color(n, "SegmentButton", p["text_dim"])
	for n in ["font_pressed_color", "font_hover_pressed_color"]:
		t.set_color(n, "SegmentButton", p["text"])
	t.set_font_size("font_size", "SegmentButton", Tokens.FONT_M - 1)

	# Grouped settings section (macOS System Settings): rounded card, hairline, rows inside.
	t.set_stylebox("panel", "GroupBox", _box(wp["group"], wp["group_border"], Tokens.RADIUS_M,
			Tokens.BORDER_W, Tokens.SPACE_M, Tokens.SPACE_XS))
	t.set_font("font", "SectionLabel", bold)
	t.set_font_size("font_size", "SectionLabel", Tokens.FONT_S)
	t.set_color("font_color", "SectionLabel", p["text_dim"])
	t.set_font("font", "ValueLabel", font_tabular())
	t.set_font_size("font_size", "ValueLabel", Tokens.FONT_S)
	t.set_color("font_color", "ValueLabel", p["text_dim"])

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
