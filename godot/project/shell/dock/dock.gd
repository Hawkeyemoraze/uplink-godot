extends PanelContainer
## ReImagined (Godot shell): the dock, a floating frosted-glass shelf at the bottom centre in a
## macOS style: one icon per app, a running dot under it, a red count badge, a label bubble above
## the hovered icon, a thin separator before the built-in apps, hover magnification with a smooth
## falloff, a launch bounce, press darkening and a badge pop. docs/reimagined/GODOT_SHELL.md.
## Bot prefix: `ui dock`.
## Node names: slot_<id> (VBoxContainer) > dock_<id> (Button, with art_<id> TextureRect and
## badge_<id> Label) + run_<id> (ColorRect dot). dock_sep (ColorRect) before the first built-in
## app, dock_label (PanelContainer, top level) > dock_label_text (Label) is the bubble.
## With an icon resolver (setup's icon_for) an app with an icon gets an icon-only button, title as
## the bubble and the accessible name (tooltip_text); without one the button shows its title.
## Animations are visual only (node names and state never depend on them) and run on advance(dt)
## (called from _process unless auto_advance is false); Tokens.reduce_motion makes them instant.

signal app_pressed(id: String)
signal keyboard_left(activated: bool)   # keyboard focus left the dock (true: Enter opened an app)

const Tokens := preload("res://shell/theme/tokens.gd")

const BADGE_MAX := 99
const SEP_NAME := "dock_sep"

## Icon button: the native tooltip is off for icon buttons (the label bubble shows the title), but
## tooltip_text stays the title so the accessible name and the bot see it.
class DockButton extends Button:
	func _get_tooltip(_at: Vector2) -> String:
		return "" if icon != null else tooltip_text


const GLASS_SHADER := """
shader_type canvas_item;
// Frosted glass: where the panel draws its body colour, show the blurred desktop behind it,
// tinted; the rim, shadow and antialiased edges draw as usual. A small two-ring tap blur (the
// Compatibility renderer has no screen mipmaps to blur with).
uniform sampler2D screen_tex : hint_screen_texture, filter_linear;
uniform vec4 body;
uniform float radius = 14.0;
void fragment() {
	vec4 c = COLOR;
	float is_body = step(distance(c, body), 0.02);
	vec3 bg = vec3(0.0);
	if (is_body > 0.5) {
		vec2 px = 1.0 / vec2(textureSize(screen_tex, 0));
		vec3 acc = texture(screen_tex, SCREEN_UV).rgb;
		float n = 1.0;
		for (int ring = 1; ring <= 3; ring++) {
			float r = radius * float(ring) / 3.0;
			for (int k = 0; k < 8; k++) {
				float a = 6.2831853 * (float(k) + 0.5 * float(ring)) / 8.0;
				acc += texture(screen_tex, SCREEN_UV + vec2(cos(a), sin(a)) * r * px).rgb;
				n += 1.0;
			}
		}
		bg = acc / n;
	}
	float l = dot(bg, vec3(0.299, 0.587, 0.114));
	bg = mix(vec3(l), bg, 1.35);   // a little vibrancy
	vec3 glass = mix(bg, body.rgb, body.a + 0.12);
	COLOR = mix(c, vec4(glass, 1.0), is_body);
}
"""

const DOT_SHADER := """
shader_type canvas_item;
void fragment() {
	float d = length(UV - vec2(0.5));
	COLOR.a *= 1.0 - smoothstep(0.38, 0.5, d);
}
"""

static var _glass_shader: Shader
static var _dot_shader: Shader

var magnify := true:              # hover magnification (settings dock_magnify; desktop sets it)
	set(v):
		magnify = v
		_update_targets()
var auto_advance := true          # _process drives advance(delta); tests may turn it off

var _box: HBoxContainer
var _bubble: PanelContainer
var _bubble_text: Label
var _ids := PackedStringArray()
var _titles := {}
var _running := {}
var _badges := {}
var _art := {}                    # id -> TextureRect (icon buttons only)
var _target := {}                 # id -> magnification target (function of the hover x)
var _shown := {}                  # id -> shown scale (follows _target smoothly)
var _bounce := {}                 # id -> seconds into the launch bounce
var _pop := {}                    # id -> seconds into the badge pop
var _builtin_from := -1           # index of the first built-in app (separator before it), -1 none
var _focused := ""
var _icons := 0
var _keyboard := false            # buttons take keyboard focus only between focus_keyboard() and leaving
var _hover_x := NAN               # global x of the pointer over the dock; NAN = not hovering
var _virtual_hover := false       # set_hover_x (bot/tests) owns the hover until clear_hover()


func _init() -> void:
	name = "dock"
	var sb := StyleBoxFlat.new()
	sb.bg_color = Tokens.DOCK_SHELF
	sb.border_color = Tokens.DOCK_SHELF_BORDER
	sb.set_border_width_all(Tokens.BORDER_W)
	sb.set_corner_radius_all(Tokens.DOCK_SHELF_RADIUS)
	sb.corner_detail = 12
	sb.shadow_color = Tokens.DOCK_SHELF_SHADOW
	sb.shadow_size = Tokens.SPACE_XL
	sb.shadow_offset = Vector2(0, Tokens.SPACE_S)
	sb.anti_aliasing = true
	sb.content_margin_left = Tokens.DOCK_SHELF_PAD
	sb.content_margin_right = Tokens.DOCK_SHELF_PAD
	sb.content_margin_top = Tokens.DOCK_SHELF_PAD
	sb.content_margin_bottom = Tokens.BORDER_W * 3
	add_theme_stylebox_override("panel", sb)
	if _glass_shader == null:
		_glass_shader = Shader.new()
		_glass_shader.code = GLASS_SHADER
		_dot_shader = Shader.new()
		_dot_shader.code = DOT_SHADER
	var glass := ShaderMaterial.new()
	glass.shader = _glass_shader
	glass.set_shader_parameter("body", Tokens.DOCK_SHELF)
	material = glass
	_box = HBoxContainer.new()
	_box.name = "dock_box"
	_box.add_theme_constant_override("separation", Tokens.DOCK_GAP)
	_box.alignment = BoxContainer.ALIGNMENT_CENTER
	add_child(_box)
	_bubble = PanelContainer.new()
	_bubble.name = "dock_label"
	_bubble.top_level = true
	_bubble.visible = false
	_bubble.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var bsb := StyleBoxFlat.new()
	bsb.bg_color = Tokens.DOCK_BUBBLE
	bsb.border_color = Tokens.DOCK_SHELF_BORDER
	bsb.set_border_width_all(Tokens.BORDER_W)
	bsb.set_corner_radius_all(Tokens.RADIUS_S + 1)
	bsb.content_margin_left = Tokens.SPACE_M
	bsb.content_margin_right = Tokens.SPACE_M
	bsb.content_margin_top = Tokens.SPACE_XS
	bsb.content_margin_bottom = Tokens.SPACE_XS
	bsb.shadow_color = Tokens.SCRIM
	bsb.shadow_size = Tokens.SPACE_XS
	bsb.shadow_offset = Vector2(0, 2)
	_bubble.add_theme_stylebox_override("panel", bsb)
	_bubble_text = Label.new()
	_bubble_text.name = "dock_label_text"
	_bubble_text.add_theme_color_override("font_color", Tokens.DOCK_BUBBLE_TEXT)
	_bubble_text.add_theme_font_size_override("font_size", Tokens.FONT_S)
	_bubble.add_child(_bubble_text)
	add_child(_bubble)
	set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE,
		Tokens.DOCK_SHELF_BOTTOM)
	grow_horizontal = Control.GROW_DIRECTION_BOTH
	grow_vertical = Control.GROW_DIRECTION_BEGIN


## Builds one button per app with dock == true, in the given order. Replaces any earlier buttons.
## icon_for(icon_id: String) -> Texture2D (null if none), e.g. AssetRegistry.load_icon: apps whose
## "icon" resolves get an icon button; without a resolver every button shows its title.
## A thin separator goes before the first app with builtin == true (if any app precedes it).
func setup(apps: Array[Dictionary], icon_for: Callable = Callable()) -> void:
	for c in _box.get_children():
		_box.remove_child(c)
		c.free()
	_ids = PackedStringArray()
	for d: Dictionary in [_titles, _running, _badges, _art, _target, _shown, _bounce, _pop]:
		d.clear()
	_focused = ""
	_icons = 0
	_builtin_from = -1
	for app in apps:
		if not bool(app.get("dock", true)):
			continue
		var id := String(app.get("id", ""))
		if id.is_empty() or _titles.has(id):
			continue
		if bool(app.get("builtin", false)) and _builtin_from < 0 and not _ids.is_empty():
			_builtin_from = _ids.size()
			_box.add_child(_make_separator())
		_ids.append(id)
		_titles[id] = String(app.get("title", id))
		_running[id] = false
		_badges[id] = 0
		_target[id] = 1.0
		_shown[id] = 1.0
		var tex: Texture2D = null
		var icon_id := String(app.get("icon", ""))
		if icon_for.is_valid() and not icon_id.is_empty():
			tex = icon_for.call(icon_id) as Texture2D
		if tex != null:
			_icons += 1
		_box.add_child(_make_slot(id, _titles[id], tex))
	_link_neighbours()
	_update_targets()
	_apply_visuals()
	reset_size()


func _make_separator() -> Control:
	var sep := ColorRect.new()
	sep.name = SEP_NAME
	sep.color = Tokens.DOCK_SEPARATOR
	sep.mouse_filter = Control.MOUSE_FILTER_IGNORE
	sep.custom_minimum_size = Vector2(Tokens.BORDER_W, Tokens.DOCK_TILE - Tokens.SPACE_M)
	sep.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	return sep


## The icon at full resolution with mipmaps, so it stays smooth when drawn small or magnified.
static func _mipmapped(tex: Texture2D) -> Texture2D:
	var img := tex.get_image()
	if img == null or img.has_mipmaps():
		return tex
	img = img.duplicate() as Image
	if img.is_compressed():
		return tex
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)


func _make_slot(id: String, title: String, icon: Texture2D = null) -> Control:
	var accent := Tokens.accent(id)
	var slot := VBoxContainer.new()
	slot.name = "slot_" + id
	slot.add_theme_constant_override("separation", Tokens.BORDER_W * 3)
	slot.size_flags_vertical = Control.SIZE_SHRINK_END
	slot.mouse_filter = Control.MOUSE_FILTER_PASS
	var b := DockButton.new()
	b.name = "dock_" + id
	b.theme_type_variation = &"DockButton"
	b.tooltip_text = title
	b.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	if icon != null:
		# The Button keeps its icon (has_icon, the bot) but draws it transparent: the art child
		# draws it so it can scale and bounce freely without moving the hit area or the layout.
		b.icon = icon
		b.expand_icon = true
		b.custom_minimum_size = Tokens.DOCK_TILE_BUTTON
		for c in ["icon_normal_color", "icon_hover_color", "icon_pressed_color", "icon_hover_pressed_color",
				"icon_focus_color", "icon_disabled_color"]:
			b.add_theme_color_override(c, Tokens.DOCK_ICON_HIDDEN)
		var empty := StyleBoxEmpty.new()
		for s in ["normal", "hover", "pressed", "hover_pressed", "disabled"]:
			b.add_theme_stylebox_override(s, empty)
		var art := TextureRect.new()
		art.name = "art_" + id
		art.texture = _mipmapped(icon)
		art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		art.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
		art.size = Tokens.DOCK_TILE_BUTTON
		art.pivot_offset = Vector2(Tokens.DOCK_TILE * 0.5, Tokens.DOCK_TILE)
		# PASS: a click on the (possibly magnified) art reaches the Button like a click on it.
		art.mouse_filter = Control.MOUSE_FILTER_PASS
		b.add_child(art)
		_art[id] = art
	else:
		b.text = title
		b.custom_minimum_size = Tokens.DOCK_BUTTON
	b.focus_mode = Control.FOCUS_NONE
	b.add_theme_color_override("font_color", accent)
	b.add_theme_color_override("font_hover_color", accent)
	b.add_theme_color_override("font_pressed_color", accent)
	b.add_theme_font_size_override("font_size", Tokens.FONT_S)
	b.pressed.connect(_on_pressed.bind(id))
	b.gui_input.connect(_on_button_input)
	b.focus_exited.connect(_on_button_focus_exited)
	var badge := Label.new()
	badge.name = "badge_" + id
	badge.visible = false
	badge.mouse_filter = Control.MOUSE_FILTER_IGNORE
	badge.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	badge.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	badge.custom_minimum_size = Vector2(Tokens.DOCK_BADGE_SIZE, Tokens.DOCK_BADGE_SIZE)
	badge.add_theme_font_size_override("font_size", Tokens.FONT_S - 1)
	badge.add_theme_color_override("font_color", Tokens.DOCK_BADGE_TEXT)
	var bsb := StyleBoxFlat.new()
	bsb.bg_color = Tokens.DOCK_BADGE
	bsb.set_corner_radius_all(Tokens.DOCK_BADGE_SIZE / 2)
	bsb.content_margin_left = Tokens.SPACE_XS + 1
	bsb.content_margin_right = Tokens.SPACE_XS + 1
	bsb.shadow_color = Tokens.SCRIM
	bsb.shadow_size = 2
	bsb.shadow_offset = Vector2(0, 1)
	badge.add_theme_stylebox_override("normal", bsb)
	b.add_child(badge)
	slot.add_child(b)
	var run := ColorRect.new()
	run.name = "run_" + id
	run.mouse_filter = Control.MOUSE_FILTER_IGNORE
	run.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	run.custom_minimum_size = Vector2(Tokens.DOCK_DOT_SIZE, Tokens.DOCK_DOT_SIZE)
	var dm := ShaderMaterial.new()
	dm.shader = _dot_shader
	run.material = dm
	slot.add_child(run)
	_style_marker(id, run)
	return slot


func _style_marker(id: String, run: ColorRect) -> void:
	var focused := id == _focused
	run.color = Tokens.DOCK_DOT_FOCUSED if focused else Tokens.DOCK_DOT
	# Keep the slot height fixed: the dot is transparent when the app is not running.
	run.self_modulate.a = 1.0 if (_running[id] or focused) else 0.0


func _on_pressed(id: String) -> void:
	var by_keyboard := _keyboard
	if by_keyboard:
		_set_keyboard(false)
	app_pressed.emit(id)
	if by_keyboard:
		keyboard_left.emit(true)


# ---- magnification, bounce, badge pop --------------------------------------------------
# Magnification is a function of the pointer's global x against the icons' rest positions (the
# layout without magnification), so it is stable while the shelf widens and testable: set_hover_x
# then icon_scale. Scale = 1 + (MAX - 1) * (1 + cos(pi * d / reach)) / 2 for distance d below reach
# (DOCK_MAGNIFY_RANGE icon pitches), else 1: peaks under the pointer, falls off symmetrically.

func _pitch() -> float:
	return float(Tokens.DOCK_TILE + Tokens.DOCK_GAP)


func _slot_rest_width(id: String) -> float:
	return float(Tokens.DOCK_TILE) if _art.has(id) else Tokens.DOCK_BUTTON.x


## Rest centres relative to the shelf centre, in dock order.
func _rest_offsets() -> PackedFloat32Array:
	var xs := PackedFloat32Array()
	var x := 0.0
	for i in _ids.size():
		if i == _builtin_from:
			x += Tokens.BORDER_W + Tokens.DOCK_GAP
		var w := _slot_rest_width(_ids[i])
		xs.append(x + w * 0.5)
		x += w + Tokens.DOCK_GAP
	var total := x - Tokens.DOCK_GAP
	for i in xs.size():
		xs[i] -= total * 0.5
	return xs


func _centre_x() -> float:
	return get_global_rect().get_center().x


## Global x of the app icon's centre at rest (no magnification); NAN for an unknown id.
func rest_center_x(id: String) -> float:
	var i := _ids.find(id)
	if i < 0:
		return NAN
	return _centre_x() + _rest_offsets()[i]


## Hover the dock at global x (the bot and tests use it as a virtual pointer). Holds until
## clear_hover(); the real mouse is ignored meanwhile.
func set_hover_x(x: float) -> void:
	_virtual_hover = true
	_hover_x = x
	_update_targets()


## Hover the app's icon centre (rest position). False for an unknown id.
func hover_app(id: String) -> bool:
	if not has_app(id):
		return false
	set_hover_x(rest_center_x(id))
	return true


func clear_hover() -> void:
	_virtual_hover = false
	_hover_x = NAN
	_update_targets()


func is_hovering() -> bool:
	return not is_nan(_hover_x)


## The app under the hover x (nearest icon within half a pitch), "" if none.
func hovered() -> String:
	if not is_hovering():
		return ""
	var xs := _rest_offsets()
	var rel := _hover_x - _centre_x()
	var best := ""
	var best_d := _pitch() * 0.5
	for i in _ids.size():
		var d := absf(rel - xs[i])
		if d <= best_d:
			best_d = d
			best = _ids[i]
	return best


func _magnification(d: float) -> float:
	var reach := Tokens.DOCK_MAGNIFY_RANGE * _pitch()
	if d >= reach:
		return 1.0
	return 1.0 + (Tokens.DOCK_MAGNIFY_MAX - 1.0) * 0.5 * (1.0 + cos(PI * d / reach))


func _update_targets() -> void:
	var xs := _rest_offsets()
	var rel := _hover_x - _centre_x()
	for i in _ids.size():
		var id := _ids[i]
		var s := 1.0
		if magnify and is_hovering() and _art.has(id):
			s = _magnification(absf(rel - xs[i]))
		_target[id] = s
	if Tokens.reduce_motion:
		for id in _ids:
			_shown[id] = _target[id]
	_apply_visuals()


## The magnification the hover asks for (1.0 at rest, with magnify off, for text buttons and
## unknown ids); the drawn scale eases towards it (shown_scale).
func icon_scale(id: String) -> float:
	return float(_target.get(id, 1.0))


func shown_scale(id: String) -> float:
	return float(_shown.get(id, 1.0))


## Launch bounce (desktop.open_app calls it for a newly opened window). True for a dock app.
## With Tokens.reduce_motion nothing moves.
func bounce(id: String) -> bool:
	if not has_app(id):
		return false
	if not Tokens.reduce_motion:
		_bounce[id] = 0.0
	_apply_visuals()
	return true


func is_bouncing(id: String) -> bool:
	return _bounce.has(id)


## Vertical offset of the bouncing icon (0 or negative = up).
func bounce_offset(id: String) -> float:
	if not _bounce.has(id):
		return 0.0
	var u := clampf(float(_bounce[id]) / Tokens.DOCK_BOUNCE_TIME, 0.0, 1.0)
	return -Tokens.DOCK_BOUNCE_HEIGHT * absf(sin(PI * Tokens.DOCK_BOUNCES * u)) * (1.0 - 0.45 * u)


## Global centre of the app's dock button (e.g. a minimise target); Vector2.ZERO if unknown.
func button_global_center(id: String) -> Vector2:
	var b := get_button(id)
	return b.get_global_rect().get_center() if b != null else Vector2.ZERO


## True when no animation is running (scales at their targets, no bounce, no badge pop).
func is_settled() -> bool:
	if not _bounce.is_empty() or not _pop.is_empty():
		return false
	for id in _ids:
		if not is_equal_approx(float(_shown[id]), float(_target[id])):
			return false
	return true


## Moves every dock animation on by dt seconds (deterministic; _process calls it).
func advance(dt: float) -> void:
	var k := 1.0 if Tokens.reduce_motion else 1.0 - exp(-Tokens.DOCK_MAGNIFY_RATE * dt)
	for id in _ids:
		var s := lerpf(float(_shown[id]), float(_target[id]), k)
		if absf(s - float(_target[id])) < 0.002:
			s = float(_target[id])
		_shown[id] = s
	for d: Dictionary in [_bounce, _pop]:
		var limit := Tokens.DOCK_BOUNCE_TIME if d == _bounce else Tokens.DOCK_BADGE_POP
		for id: String in d.keys():
			d[id] = float(d[id]) + dt
			if Tokens.reduce_motion or float(d[id]) >= limit:
				d.erase(id)
	_apply_visuals()


func _process(delta: float) -> void:
	if not _virtual_hover and is_visible_in_tree():
		_poll_mouse()
	if auto_advance:
		advance(delta)


## Real pointer: hovering while over the shelf, or over the magnified icons above it.
func _poll_mouse() -> void:
	var m := get_global_mouse_position()
	var r := get_global_rect()
	if is_hovering():
		r = r.grow_side(SIDE_TOP, Tokens.DOCK_TILE * (Tokens.DOCK_MAGNIFY_MAX - 1.0) + Tokens.SPACE_S)
	if r.has_point(m):
		if _hover_x != m.x:
			_hover_x = m.x
			_update_targets()
	elif is_hovering():
		_hover_x = NAN
		_update_targets()


func _apply_visuals() -> void:
	var t := float(Tokens.DOCK_TILE)
	for id in _ids:
		var b := get_button(id)
		if b == null:
			continue
		var s := float(_shown[id])
		var lift := bounce_offset(id)
		var art := _art.get(id) as TextureRect
		if art != null:
			art.scale = Vector2(s, s)
			art.position = Vector2(0, lift)
			var mode := b.get_draw_mode()
			var down := mode == BaseButton.DRAW_PRESSED or mode == BaseButton.DRAW_HOVER_PRESSED
			art.modulate = Tokens.DOCK_PRESS_TINT if down else Color.WHITE
			# Neighbours make room: the slot widens with the icon (the shelf grows with it).
			(b.get_parent() as Control).custom_minimum_size.x = t * s
		var badge := _badge(id)
		if badge != null and badge.visible:
			var bs := badge.get_combined_minimum_size()
			badge.size = bs
			badge.pivot_offset = bs * 0.5
			# The art's top-right corner after scaling about its bottom centre.
			var corner := Vector2(t * 0.5 + t * 0.5 * s, t - t * s + lift) if art != null \
				else Vector2(b.custom_minimum_size.x, 0)
			badge.position = corner + Vector2(-bs.x * 0.72, -bs.y * 0.28)
			var p := 1.0
			if _pop.has(id):
				var u := clampf(float(_pop[id]) / Tokens.DOCK_BADGE_POP, 0.0, 1.0)
				p = 1.0 + 0.3 * sin(PI * u) - 0.6 * pow(1.0 - u, 3.0)
			badge.scale = Vector2(p, p)
	_update_bubble()


## The bubble shows the hovered app's title (or the keyboard-focused one's) above its icon.
func _update_bubble() -> void:
	var id := keyboard_focus() if _keyboard else hovered()
	if id == "" or not has_app(id):
		_bubble.visible = false
		return
	_bubble_text.text = _titles[id]
	_bubble.visible = true
	_bubble.reset_size()
	var b := get_button(id)
	if b == null or not b.is_inside_tree():
		return
	var t := float(Tokens.DOCK_TILE)
	var s := float(_shown[id]) if _art.has(id) else 1.0
	var top := b.get_global_rect().position.y + (t - t * s if _art.has(id) else 0.0) + bounce_offset(id)
	var sz := _bubble.get_combined_minimum_size()
	_bubble.size = sz
	_bubble.global_position = Vector2(b.get_global_rect().get_center().x - sz.x * 0.5,
		top - sz.y - Tokens.SPACE_S)


## The label bubble's text while it shows, "" when hidden.
func bubble_text() -> String:
	return _bubble_text.text if _bubble.visible else ""


func has_separator() -> bool:
	return _box.get_node_or_null(SEP_NAME) != null


## Index (in ids()) of the first app after the separator; -1 without one.
func separator_index() -> int:
	return _builtin_from


# ---- keyboard ------------------------------------------------------------------------
# Dock buttons keep FOCUS_NONE for the mouse (a click must not take keyboard focus from the
# focused window, e.g. the classic game view). focus_keyboard() (Ctrl+D) makes them focusable
# and focuses one; Left/Right move (wrapping), Enter/Space open, Esc leaves.

## Focuses the focused app's button (else the first) for keyboard use. Returns its id ("" if none).
func focus_keyboard() -> String:
	if _ids.is_empty():
		return ""
	var id := _focused if has_app(_focused) else _ids[0]
	_set_keyboard(true)
	var b := get_button(id)
	if b.is_inside_tree():
		b.grab_focus()
	_update_bubble()
	return id


func is_keyboard_active() -> bool:
	return _keyboard


## Id of the dock button that has keyboard focus ("" if none).
func keyboard_focus() -> String:
	for id in _ids:
		var b := get_button(id)
		if b != null and b.has_focus():
			return id
	return ""


func leave_keyboard() -> void:
	if _keyboard:
		_set_keyboard(false)
		keyboard_left.emit(false)


func _set_keyboard(on: bool) -> void:
	_keyboard = on
	for id in _ids:
		var b := get_button(id)
		if b != null:
			b.focus_mode = Control.FOCUS_ALL if on else Control.FOCUS_NONE
	_update_bubble()


func _link_neighbours() -> void:
	var n := _ids.size()
	for i in n:
		var b := get_button(_ids[i])
		b.focus_neighbor_left = b.get_path_to(get_button(_ids[(i + n - 1) % n]))
		b.focus_neighbor_right = b.get_path_to(get_button(_ids[(i + 1) % n]))
		b.focus_neighbor_top = NodePath(".")
		b.focus_neighbor_bottom = NodePath(".")
		b.focus_next = b.focus_neighbor_right
		b.focus_previous = b.focus_neighbor_left


func _on_button_input(event: InputEvent) -> void:
	if _keyboard and event.is_action_pressed("ui_cancel"):
		get_viewport().set_input_as_handled()
		leave_keyboard()


func _on_button_focus_exited() -> void:
	if not _keyboard or not is_inside_tree():
		return
	# Moving between dock buttons keeps keyboard mode; focus going anywhere else ends it.
	(func() -> void:
		if _keyboard and keyboard_focus() == "":
			_set_keyboard(false)
			keyboard_left.emit(false)
		else:
			_update_bubble()).call_deferred()


func has_app(id: String) -> bool:
	return _titles.has(id)


func get_button(id: String) -> Button:
	return _box.get_node_or_null(NodePath("slot_%s/dock_%s" % [id, id])) as Button


func _marker(id: String) -> ColorRect:
	return _box.get_node_or_null(NodePath("slot_%s/run_%s" % [id, id])) as ColorRect


func _badge(id: String) -> Label:
	return _box.get_node_or_null(NodePath("slot_%s/dock_%s/badge_%s" % [id, id, id])) as Label


func set_running(id: String, running: bool) -> void:
	if not has_app(id):
		return
	_running[id] = running
	_style_marker(id, _marker(id))


## Marks one app focused (its running dot is brighter); "" clears. Unknown ids clear too.
func set_focused(id: String) -> void:
	var old := _focused
	_focused = id if has_app(id) else ""
	if has_app(old):
		_style_marker(old, _marker(old))
	if _focused != "":
		_style_marker(_focused, _marker(_focused))


## Count badge; hidden at 0 (or below), "99+" above 99. A rising count pops the badge.
func set_badge(id: String, n: int) -> void:
	if not has_app(id):
		return
	n = maxi(n, 0)
	var old := int(_badges[id])
	_badges[id] = n
	var badge := _badge(id)
	badge.visible = n > 0
	badge.text = "%d+" % BADGE_MAX if n > BADGE_MAX else str(n)
	if n > old and not Tokens.reduce_motion:
		_pop[id] = 0.0
	_apply_visuals()


func ids() -> PackedStringArray:
	return _ids.duplicate()


func is_running(id: String) -> bool:
	return bool(_running.get(id, false))


func focused() -> String:
	return _focused


func badge(id: String) -> int:
	return int(_badges.get(id, 0))


## True when the app's button shows an icon.
func has_icon(id: String) -> bool:
	var b := get_button(id)
	return b != null and b.icon != null


## {count, ids, running: PackedStringArray, focused, badges: {id: n}, icons: buttons with an icon,
##  magnify, hover: hovered app or "", bouncing: PackedStringArray}
func state() -> Dictionary:
	var running := PackedStringArray()
	var bouncing := PackedStringArray()
	for id in _ids:
		if _running[id]:
			running.append(id)
		if _bounce.has(id):
			bouncing.append(id)
	return {"count": _ids.size(), "ids": _ids.duplicate(), "running": running,
		"focused": _focused, "badges": _badges.duplicate(), "icons": _icons,
		"magnify": magnify, "hover": hovered(), "bouncing": bouncing}


## Bot: list | click <id> | badge <id> <n> | state | hover <id|x|off> | scales | bounce <id>.
func bot(args: String) -> String:
	var parts := args.strip_edges().split(" ", false)
	var cmd := parts[0] if parts.size() > 0 else "state"
	match cmd:
		"list":
			var out := ""
			for id in _ids:
				out += "%s|%d|%d|%d|%s\n" % [id, int(_running[id]), int(id == _focused), _badges[id], _titles[id]]
			return out
		"click":
			if parts.size() < 2:
				return "error: dock click <id>\n"
			var b := get_button(parts[1])
			if b == null:
				return "error: no dock app '%s'\n" % parts[1]
			b.pressed.emit()
			return "ok\n"
		"badge":
			if parts.size() < 3:
				return "error: dock badge <id> <n>\n"
			if not has_app(parts[1]):
				return "error: no dock app '%s'\n" % parts[1]
			if not parts[2].is_valid_int():
				return "error: badge count '%s' is not a number\n" % parts[2]
			set_badge(parts[1], parts[2].to_int())
			return "ok\n"
		"hover":
			if parts.size() < 2:
				return "error: dock hover <id|x|off>\n"
			var arg := parts[1]
			if arg == "off" or arg == "clear":
				clear_hover()
			elif arg.is_valid_float():
				set_hover_x(arg.to_float())
			elif not hover_app(arg):
				return "error: no dock app '%s'\n" % arg
			_update_bubble()
			return "hover=%s\nx=%s\nlabel=%s\n" % [hovered() if hovered() != "" else "-",
				"%.1f" % _hover_x if is_hovering() else "-", bubble_text()]
		"scales":
			var out := ""
			for id in _ids:
				out += "%s|%.2f\n" % [id, icon_scale(id)]
			return out
		"bounce":
			if parts.size() < 2:
				return "error: dock bounce <id>\n"
			if not bounce(parts[1]):
				return "error: no dock app '%s'\n" % parts[1]
			return "bouncing=%d\n" % int(is_bouncing(parts[1]))
		"state":
			var st := state()
			return "count=%d\nrunning=%s\nfocused=%s\nicons=%d\nmagnify=%d\nhover=%s\nbouncing=%s\n" % [
				st["count"], ",".join(st["running"]), st["focused"], st["icons"], int(st["magnify"]),
				st["hover"] if st["hover"] != "" else "-", ",".join(st["bouncing"])]
	return "error: unknown dock command '%s'\n" % cmd
