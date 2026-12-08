extends Control
## ReImagined (Godot shell): one window (docs/reimagined/GODOT_SHELL.md, Window manager).
## macOS-like chrome: traffic lights on the left (close, minimise, zoom), centred title, a unified
## title bar tinted with the app accent, rounded frosted glass, hairline border and a soft shadow
## that grows when the window is focused. Resizable from every edge and corner.
## Mouse handlers and the bot share drag_by / resize_by / resize_edge_by, so a real drag and
## `ui wm drag` match. Without a window manager connected, the window moves and resizes itself.
## A window can host other windows' content as tabs (tab strip `tab_strip`, buttons `tab_<id>`);
## the window manager decides which; the window only shows pages and reports clicks and drags.
## Motion: focus changes crossfade the shadow, title tint and traffic lights (ANIM_WINDOW_FOCUS); a
## tab switch slides the selected pill (`tab_pill`) and fades the page in; tabs are equal width,
## show a close "x" on hover and reorder by dragging sideways. `anim_gate` (set by the manager)
## says whether to animate; finish_fx() jumps every running window-level animation to its end.

signal focus_requested
signal close_requested
signal minimize_requested
signal zoom_requested
signal move_requested(pos: Vector2)
signal resize_requested(new_size: Vector2)
signal rect_requested(rect: Rect2)                    # edge or corner resize
signal drag_started(pointer: Vector2)                 # title-bar drag; pointer in parent coords
signal drag_moved(delta: Vector2, pointer: Vector2)
signal drag_ended(pointer: Vector2, commit: bool)
signal tab_selected(id: String)
signal tab_detach_requested(id: String, pointer: Vector2)
signal tab_close_requested(id: String)
signal tab_move_requested(id: String, index: int)

const Tokens := preload("res://shell/theme/tokens.gd")
const GLASS_SHADER := preload("res://shaders/window_glass.gdshader")
const SHADOW_SHADER := preload("res://shaders/window_shadow.gdshader")

## name -> [sides (x: -1 left, 1 right; y: -1 top, 1 bottom), cursor]
const EDGES := {
	"edge_left": [Vector2i(-1, 0), Control.CURSOR_HSIZE],
	"edge_right": [Vector2i(1, 0), Control.CURSOR_HSIZE],
	"edge_top": [Vector2i(0, -1), Control.CURSOR_VSIZE],
	"edge_bottom": [Vector2i(0, 1), Control.CURSOR_VSIZE],
	"corner_tl": [Vector2i(-1, -1), Control.CURSOR_FDIAGSIZE],
	"corner_tr": [Vector2i(1, -1), Control.CURSOR_BDIAGSIZE],
	"corner_bl": [Vector2i(-1, 1), Control.CURSOR_BDIAGSIZE],
}

var win_id: String = ""
var accent: Color = Tokens.ACCENT_DEFAULT
var min_size: Vector2 = Tokens.WINDOW_MIN
var resizable: bool = true
var closable: bool = true
var is_focused: bool = false
var tab_ids := PackedStringArray()   # tabs shown, in order (just [win_id] when alone)
var active_tab: String = ""
var is_guest: bool = false           # merged into another window: hidden, content lives in the host
var zoom_mode: String = ""           # "" (normal), "max", "left", "right"; set by the manager
var restore_rect := Rect2()          # rect before zoom or snap
var fx_tween: Tween = null           # the running visual animation on this window, if any
var anim_gate: Callable = Callable() # -> bool: animate now? (manager: not instant / reduce_motion)

var _own_title := ""
var _shown_accent: Color = Tokens.ACCENT_DEFAULT
var _pages := {}                     # tab id -> content container shown for it
var _tab_titles := {}
var _tab_accents := {}
var _shadow: ColorRect
var _shadow_mat: ShaderMaterial
var _backbuffer: BackBufferCopy
var _glass_mat: ShaderMaterial
var _frame_style: StyleBoxFlat
var _title_label: Label
var _title_bar: Control
var _tab_strip: HBoxContainer
var _content: MarginContainer
var _grip: Control
var _edges := {}
var _btn_close: Button
var _btn_min: Button
var _btn_zoom: Button
var _lights_hover := false
var _dragging := false
var _drag_pointer := Vector2.ZERO
var _resizing := false
var _edge_sides := Vector2i.ZERO
var _tab_drag := ""
var _tab_drag_from := Vector2.ZERO
var _tab_drag_acc := Vector2.ZERO
var _focus_k := 0.0                  # 0 = inactive look, 1 = focused look (crossfades)
var _focus_tween: Tween = null
var _tab_tweens: Array[Tween] = []   # pill slide and page fade
var _tab_pill: Panel
var _tab_pill_style: StyleBoxFlat


func _init() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	_build()


## `resized` only fires inside the tree: a window sized before it was added lays out on entry.
func _notification(what: int) -> void:
	if what == NOTIFICATION_ENTER_TREE:
		_layout()
	elif what == NOTIFICATION_THEME_CHANGED:
		_apply_style()      # the desktop switched light / dark / high contrast


func _build() -> void:
	_shadow = ColorRect.new()
	_shadow.name = "shadow"
	_shadow_mat = ShaderMaterial.new()
	_shadow_mat.shader = SHADOW_SHADER
	_shadow.material = _shadow_mat
	_shadow.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_shadow)

	# Each window copies what is already drawn below it, so its glass blurs the windows under it
	# (one shared screen copy would only show the desktop).
	_backbuffer = BackBufferCopy.new()
	_backbuffer.name = "backbuffer"
	# Whole viewport: on the compatibility renderer a rect copy lands at the wrong place for a
	# moved window (its glass then reads black or stale pixels).
	_backbuffer.copy_mode = BackBufferCopy.COPY_MODE_VIEWPORT
	add_child(_backbuffer)

	var glass := ColorRect.new()
	glass.name = "glass"
	_glass_mat = ShaderMaterial.new()
	_glass_mat.shader = GLASS_SHADER
	_glass_mat.set_shader_parameter("tint", Tokens.window_bg())
	_glass_mat.set_shader_parameter("corner_radius", float(Tokens.WIN_RADIUS))
	_glass_mat.set_shader_parameter("blur", Tokens.WIN_BLUR)
	_glass_mat.set_shader_parameter("bar_line", Tokens.border())
	_glass_mat.set_shader_parameter("highlight", Tokens.c("highlight"))
	glass.material = _glass_mat
	glass.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	glass.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(glass)

	var frame := Panel.new()
	frame.name = "frame"
	_frame_style = StyleBoxFlat.new()
	_frame_style.draw_center = false
	_frame_style.bg_color = Color(Tokens.surface(), 0.0)
	_frame_style.set_corner_radius_all(Tokens.WIN_RADIUS)
	_frame_style.set_border_width_all(Tokens.BORDER_W)
	_frame_style.anti_aliasing = true
	_frame_style.corner_detail = Tokens.WIN_RADIUS
	frame.add_theme_stylebox_override("panel", _frame_style)
	frame.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(frame)

	_title_bar = Control.new()
	_title_bar.name = "title_bar"
	_title_bar.mouse_filter = Control.MOUSE_FILTER_STOP
	_title_bar.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	_title_bar.offset_bottom = Tokens.WIN_TITLE_H
	_title_bar.gui_input.connect(_on_title_input)
	add_child(_title_bar)

	var lights_w := _lights_width()
	_title_label = Label.new()
	_title_label.name = "title"
	_title_label.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_title_label.offset_left = lights_w
	_title_label.offset_right = -lights_w
	_title_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_title_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_title_label.clip_text = true
	_title_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_title_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_title_label.add_theme_font_size_override("font_size", Tokens.FONT_S)
	_title_bar.add_child(_title_label)

	_btn_close = _light("btn_close", 0, "Close", Tokens.WIN_TRAFFIC_RED)
	_btn_close.pressed.connect(func() -> void: close_requested.emit())
	_btn_min = _light("btn_min", 1, "Minimise", Tokens.WIN_TRAFFIC_YELLOW)
	_btn_min.pressed.connect(func() -> void: minimize_requested.emit())
	_btn_zoom = _light("btn_zoom", 2, "Zoom", Tokens.WIN_TRAFFIC_GREEN)
	_btn_zoom.pressed.connect(func() -> void: zoom_requested.emit())

	# The selected tab's pill sits under the (transparent) tab buttons and slides between them.
	_tab_pill = Panel.new()
	_tab_pill.name = "tab_pill"
	_tab_pill.visible = false
	_tab_pill.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_tab_pill_style = StyleBoxFlat.new()
	_tab_pill_style.set_corner_radius_all(Tokens.RADIUS_S)
	_tab_pill_style.anti_aliasing = true
	_tab_pill.add_theme_stylebox_override("panel", _tab_pill_style)
	add_child(_tab_pill)

	_tab_strip = HBoxContainer.new()
	_tab_strip.name = "tab_strip"
	_tab_strip.visible = false
	_tab_strip.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	_tab_strip.offset_left = Tokens.SPACE_S
	_tab_strip.offset_right = -Tokens.SPACE_S
	_tab_strip.offset_top = Tokens.WIN_TITLE_H - Tokens.SPACE_XS
	_tab_strip.offset_bottom = Tokens.WIN_TITLE_H + Tokens.WIN_TAB_H - Tokens.SPACE_XS
	_tab_strip.add_theme_constant_override("separation", Tokens.SPACE_XS)
	_tab_strip.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_tab_strip)

	_content = MarginContainer.new()
	_content.name = "content"
	_setup_page(_content)
	add_child(_content)

	for edge_name: String in EDGES:
		var e := Control.new()
		e.name = edge_name
		e.mouse_filter = Control.MOUSE_FILTER_STOP
		e.mouse_default_cursor_shape = EDGES[edge_name][1]
		e.gui_input.connect(_on_edge_input.bind(EDGES[edge_name][0], e))
		_edges[edge_name] = e
		add_child(e)

	_grip = Control.new()
	_grip.name = "grip"
	_grip.mouse_filter = Control.MOUSE_FILTER_STOP
	_grip.mouse_default_cursor_shape = Control.CURSOR_FDIAGSIZE
	_grip.gui_input.connect(_on_grip_input)
	add_child(_grip)

	gui_input.connect(_on_window_input)
	resized.connect(_layout)
	_layout()
	_apply_style()


func _setup_page(page: MarginContainer) -> void:
	page.clip_contents = true
	page.mouse_filter = Control.MOUSE_FILTER_PASS
	page.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	# macOS-like breathing room around app content (Tokens.WIN_CONTENT_PAD)
	for side in ["margin_left", "margin_right", "margin_bottom"]:
		page.add_theme_constant_override(side, Tokens.WIN_CONTENT_PAD)
	page.add_theme_constant_override("margin_top", Tokens.SPACE_S)


func _lights_width() -> float:
	return float(Tokens.WIN_LIGHT_LEFT * 2 + Tokens.WIN_LIGHT_D * 3 + Tokens.WIN_LIGHT_GAP * 2)


func _light_centre(slot: int) -> Vector2:
	var d := float(Tokens.WIN_LIGHT_D)
	return Vector2(Tokens.WIN_LIGHT_LEFT + d * 0.5 + slot * (d + Tokens.WIN_LIGHT_GAP), Tokens.WIN_TITLE_H * 0.5)


## One traffic-light button: a flat Button whose circle and glyph are drawn by hand (crisp at any
## scale). Tooltip = accessible name. Keyboard-reachable (Tab, theme focus ring).
func _light(node_name: String, slot: int, tip: String, colour: Color) -> Button:
	var b := Button.new()
	b.name = node_name
	b.tooltip_text = tip
	b.flat = true
	b.focus_mode = Control.FOCUS_ALL
	b.mouse_default_cursor_shape = Control.CURSOR_ARROW
	var hit := float(Tokens.WIN_LIGHT_HIT)
	b.custom_minimum_size = Vector2(hit, hit)
	b.size = Vector2(hit, hit)
	b.position = _light_centre(slot) - Vector2(hit, hit) * 0.5
	b.set_meta("light_colour", colour)
	b.set_meta("slot", slot)
	b.draw.connect(_draw_light.bind(b))
	b.mouse_entered.connect(_set_lights_hover.bind(true))
	b.mouse_exited.connect(_set_lights_hover.bind(false))
	b.focus_entered.connect(_redraw_lights)
	b.focus_exited.connect(_redraw_lights)
	b.button_down.connect(_redraw_lights)
	b.button_up.connect(_redraw_lights)
	_title_bar.add_child(b)
	return b


func _set_lights_hover(on: bool) -> void:
	_lights_hover = on
	_redraw_lights()


func _redraw_lights() -> void:
	for b in [_btn_close, _btn_min, _btn_zoom]:
		if b != null:
			b.queue_redraw()


func lights_hovered() -> bool:
	return _lights_hover


func _draw_light(b: Button) -> void:
	var c := b.size * 0.5
	var r := Tokens.WIN_LIGHT_D * 0.5
	# Colour crossfades with focus (_focus_k); hovering the group lights them at once.
	var lit := 0.0 if b.disabled else (1.0 if _lights_hover else _focus_k)
	var col: Color = Tokens.WIN_TRAFFIC_IDLE.lerp(b.get_meta("light_colour"), lit)
	if b.button_pressed or (b.is_hovered() and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT)):
		col = col.darkened(0.25)
	b.draw_circle(c, r, col, true, -1.0, true)
	b.draw_circle(c, r - 0.5, Color(Tokens.WIN_GLYPH, 0.18), false, 1.0, true)
	if not (_lights_hover or b.has_focus()) or b.disabled:
		return
	var g := Tokens.WIN_GLYPH
	var k := r * 0.45
	match int(b.get_meta("slot")):
		0:
			b.draw_line(c - Vector2(k, k), c + Vector2(k, k), g, 1.4, true)
			b.draw_line(c + Vector2(-k, k), c + Vector2(k, -k), g, 1.4, true)
		1:
			b.draw_line(c - Vector2(k * 1.15, 0), c + Vector2(k * 1.15, 0), g, 1.6, true)
		2:
			# Two small corner triangles pointing outwards (expand).
			var s := r * 0.55
			b.draw_colored_polygon(PackedVector2Array([c + Vector2(-s, -s), c + Vector2(s * 0.45, -s),
				c + Vector2(-s, s * 0.45)]), g)
			b.draw_colored_polygon(PackedVector2Array([c + Vector2(s, s), c + Vector2(-s * 0.45, s),
				c + Vector2(s, -s * 0.45)]), g)


# ---- public ----------------------------------------------------------------------------

## Sets the window's own id (the manager calls it once, before adding the window).
func set_id(id: String) -> void:
	win_id = id
	tab_ids = PackedStringArray([id])
	active_tab = id
	_pages = {id: _content}
	_tab_titles = {id: _own_title}
	_tab_accents = {id: accent}


## The container apps put their UI into (this window's own content, also while it is a tab
## somewhere else; the window manager's content_of(id) finds any tab's page).
func content() -> Container:
	return _content


## The page shown for tab `id` (null when this window does not hold that tab).
func page(id: String) -> Container:
	return _pages.get(id, null)


func set_title(text: String) -> void:
	_own_title = text
	_tab_titles[win_id] = text
	if active_tab == win_id or active_tab == "":
		_title_label.text = text
	_refresh_tab_buttons()


## The window's own title (not the active tab's, which title_bar/title shows).
func get_title() -> String:
	return _own_title


func shown_title() -> String:
	return _title_label.text


func set_accent(c: Color) -> void:
	accent = c
	_tab_accents[win_id] = c
	if active_tab == win_id or active_tab == "":
		_shown_accent = c
	_apply_style()


## The border and title text switch at once (palette colours); the shadow, title tint and traffic
## lights crossfade over ANIM_WINDOW_FOCUS when animations are on.
func set_focused(on: bool) -> void:
	is_focused = on
	var target := 1.0 if on else 0.0
	if _focus_tween != null and _focus_tween.is_valid():
		_focus_tween.kill()
	_focus_tween = null
	if _animating() and visible and not is_equal_approx(_focus_k, target):
		_focus_tween = create_tween()
		_focus_tween.tween_method(_set_focus_k, _focus_k, target, Tokens.ANIM_WINDOW_FOCUS) \
			.set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN_OUT)
	else:
		_focus_k = target
	_apply_style()


func _set_focus_k(v: float) -> void:
	_focus_k = v
	_apply_style()


## How focused the window looks now: 0 inactive .. 1 focused (mid-way while crossfading).
func focus_mix() -> float:
	return _focus_k


func _animating() -> bool:
	if anim_gate.is_valid():
		return bool(anim_gate.call())
	return not Tokens.reduce_motion and is_inside_tree()


## Jumps the focus crossfade, tab pill slide and page fade to their ends.
func finish_fx() -> void:
	var all: Array[Tween] = _tab_tweens.duplicate()
	all.append(_focus_tween)
	for t in all:
		if t != null and t.is_valid():
			t.custom_step(60.0)
	_tab_tweens.clear()
	_focus_tween = null


## Window-level animations still running (focus crossfade, tab pill, page fade).
func running_fx() -> int:
	var n := 0
	for t in _tab_tweens:
		if t != null and t.is_valid() and t.is_running():
			n += 1
	if _focus_tween != null and _focus_tween.is_valid() and _focus_tween.is_running():
		n += 1
	return n


func set_resizable(on: bool) -> void:
	resizable = on
	_grip.visible = on
	for e: Control in _edges.values():
		e.visible = on
	_btn_zoom.disabled = not on
	_btn_zoom.queue_redraw()


func set_closable(on: bool) -> void:
	closable = on
	_btn_close.visible = on


func title_height() -> float:
	return float(Tokens.WIN_TITLE_H)


## Height of the chrome above the content (title bar, plus the tab strip when shown).
func chrome_height() -> float:
	return float(Tokens.WIN_TITLE_H + (Tokens.WIN_TAB_H if tab_ids.size() > 1 else 0))


## Move by delta (title-bar drag). Goes through the manager when one is connected.
func drag_by(delta: Vector2) -> void:
	if move_requested.get_connections().is_empty():
		position += delta
	else:
		move_requested.emit(position + delta)


## Grow by delta (grip drag). Goes through the manager when one is connected.
func resize_by(delta: Vector2) -> void:
	if not resizable:
		return
	if resize_requested.get_connections().is_empty():
		size = (size + delta).max(min_size)
	else:
		resize_requested.emit(size + delta)


## Resize from an edge or corner: sides.x -1 moves the left edge, 1 the right; sides.y -1 the top,
## 1 the bottom. The opposite edge stays put; the size never goes below min_size.
func resize_edge_by(sides: Vector2i, delta: Vector2) -> void:
	if not resizable:
		return
	var p := position
	var e := position + size
	if sides.x < 0:
		p.x = minf(p.x + delta.x, e.x - min_size.x)
	elif sides.x > 0:
		e.x = maxf(e.x + delta.x, p.x + min_size.x)
	if sides.y < 0:
		p.y = minf(p.y + delta.y, e.y - min_size.y)
	elif sides.y > 0:
		e.y = maxf(e.y + delta.y, p.y + min_size.y)
	var r := Rect2(p, e - p)
	if rect_requested.get_connections().is_empty():
		position = r.position
		size = r.size
	else:
		rect_requested.emit(r)


# ---- tabs (driven by the window manager) ------------------------------------------------

## Shows another window's content as tab `id` (the page is reparented here).
func adopt_page(id: String, page_node: Control, title: String, tab_accent: Color) -> void:
	if page_node.get_parent() != null:
		page_node.get_parent().remove_child(page_node)
	page_node.name = "content_" + id
	page_node.modulate.a = 1.0
	add_child(page_node)
	move_child(page_node, _content.get_index() + 1)
	_pages[id] = page_node
	_tab_titles[id] = title
	_tab_accents[id] = tab_accent


## Takes tab `id`'s page out of this window and returns it.
func release_page(id: String) -> Control:
	var p: Control = _pages.get(id, null)
	_pages.erase(id)
	_tab_titles.erase(id)
	_tab_accents.erase(id)
	if p != null and p.get_parent() == self:
		remove_child(p)
	return p


## Takes this window's own content out (it becomes a tab page elsewhere).
func take_own_content() -> Control:
	if _content.get_parent() == self:
		remove_child(_content)
	return _content


## Puts this window's own content back after it was a tab elsewhere.
func restore_own_content(page_node: Control) -> void:
	if page_node.get_parent() != null:
		page_node.get_parent().remove_child(page_node)
	page_node.name = "content"
	page_node.visible = true
	page_node.modulate.a = 1.0
	add_child(page_node)
	move_child(page_node, _tab_strip.get_index() + 1)
	set_id(win_id)
	_title_label.text = _own_title
	_shown_accent = accent
	_refresh_tab_buttons()
	_layout()
	_apply_style()


## Sets the tab order (ids must have pages here) and rebuilds the strip.
func set_tabs(ids: PackedStringArray) -> void:
	tab_ids = ids.duplicate()
	if not tab_ids.has(active_tab) and not tab_ids.is_empty():
		active_tab = tab_ids[0]
	for c in _tab_strip.get_children():
		_tab_strip.remove_child(c)
		c.queue_free()
	if tab_ids.size() > 1:
		for id in tab_ids:
			_tab_strip.add_child(_make_tab(id))
	_tab_strip.visible = tab_ids.size() > 1
	select_tab(active_tab)
	_layout()
	_place_pill(false)


## Shows tab `id`. When it changes the shown tab (and animations are on), the selected pill slides
## to it and its page fades in; which page is visible changes at once either way.
func select_tab(id: String) -> void:
	if not _pages.has(id):
		return
	var prev := active_tab
	active_tab = id
	for pid: String in _pages:
		var pg := _pages[pid] as Control
		pg.visible = pid == id
		pg.modulate.a = 1.0
	_title_label.text = str(_tab_titles.get(id, ""))
	_shown_accent = _tab_accents.get(id, accent)
	_refresh_tab_buttons()
	_apply_style()
	var animate := prev != id and _pages.has(prev) and tab_ids.size() > 1 and _animating()
	if animate:
		var pg := _pages[id] as Control
		pg.modulate.a = 0.0
		var t := pg.create_tween()
		t.tween_property(pg, "modulate:a", 1.0, Tokens.ANIM_WINDOW_TAB) \
			.set_trans(Tokens.ANIM_WINDOW_OPEN_TRANS).set_ease(Tween.EASE_OUT)
		_tab_tweens.append(t)
	_place_pill(animate)


## Moves tab `id` to position `index` in the strip (clamped). False when this window lacks the tab.
func move_tab(id: String, index: int) -> bool:
	var from := tab_ids.find(id)
	if from < 0:
		return false
	var to := clampi(index, 0, tab_ids.size() - 1)
	if to == from:
		return true
	tab_ids.remove_at(from)
	tab_ids.insert(to, id)
	var b := _tab_strip.get_node_or_null(NodePath("tab_" + id))
	if b != null:
		_tab_strip.move_child(b, to)
	_place_pill(_animating())
	return true


## Where tab `id`'s button sits (window coordinates): tabs share the strip in equal widths.
## Empty when the strip is hidden or the tab is not here.
func tab_slot_rect(id: String) -> Rect2:
	var i := tab_ids.find(id)
	var n := tab_ids.size()
	if i < 0 or n < 2:
		return Rect2()
	var sep := float(Tokens.SPACE_XS)
	var x0 := float(Tokens.SPACE_S)
	var w := (size.x - x0 * 2.0 - sep * (n - 1)) / n
	return Rect2(x0 + i * (w + sep), float(Tokens.WIN_TITLE_H - Tokens.SPACE_XS), maxf(w, 0.0), float(Tokens.WIN_TAB_H))


## The selected-tab pill's rect now (window coordinates; empty when hidden).
func tab_pill_rect() -> Rect2:
	return Rect2(_tab_pill.position, _tab_pill.size) if _tab_pill.visible else Rect2()


func _place_pill(animate: bool) -> void:
	if _tab_pill == null:
		return
	var live: Array[Tween] = []
	for t in _tab_tweens:
		if t != null and t.is_valid() and t.is_running():
			live.append(t)
	_tab_tweens = live
	var r := tab_slot_rect(active_tab)
	if r.size.x <= 0.0:
		_tab_pill.visible = false
		return
	var tab_accent: Color = _tab_accents.get(active_tab, accent)
	_tab_pill_style.bg_color = Tokens.c("surface_raised")
	_tab_pill_style.border_color = Color(tab_accent, 0.85)
	_tab_pill_style.border_width_bottom = Tokens.BORDER_W * 2
	_tab_pill_style.shadow_color = Tokens.shadow()
	_tab_pill_style.shadow_size = Tokens.BORDER_W * 2
	_tab_pill_style.shadow_offset = Vector2(0, Tokens.BORDER_W)
	if animate and _tab_pill.visible:
		var t := _tab_pill.create_tween()
		t.set_parallel(true).set_trans(Tokens.ANIM_WINDOW_OPEN_TRANS).set_ease(Tween.EASE_OUT)
		t.tween_property(_tab_pill, "position", r.position, Tokens.ANIM_WINDOW_TAB)
		t.tween_property(_tab_pill, "size", r.size, Tokens.ANIM_WINDOW_TAB)
		_tab_tweens.append(t)
	else:
		_tab_pill.position = r.position
		_tab_pill.size = r.size
	_tab_pill.visible = true


func _make_tab(id: String) -> Button:
	var b := Button.new()
	b.name = "tab_" + id
	b.toggle_mode = true
	b.focus_mode = Control.FOCUS_ALL
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	b.clip_text = true
	b.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	b.add_theme_font_size_override("font_size", Tokens.FONT_S)
	b.pressed.connect(func() -> void: tab_selected.emit(id))
	b.gui_input.connect(_on_tab_input.bind(id, b))
	# macOS: a small close "x" at the tab's left end, shown while the pointer is over the tab.
	# TextureButton: no theme stylebox, so it keeps its small size; drawn by hand like the lights.
	var x := TextureButton.new()
	x.name = "close"
	x.visible = false
	x.focus_mode = Control.FOCUS_NONE
	x.tooltip_text = "Close tab"
	x.mouse_default_cursor_shape = Control.CURSOR_ARROW
	var cs := float(Tokens.WIN_TAB_CLOSE)
	x.custom_minimum_size = Vector2(cs, cs)
	x.size = Vector2(cs, cs)
	x.draw.connect(_draw_tab_close.bind(x))
	x.pressed.connect(func() -> void: tab_close_requested.emit(id))
	x.mouse_exited.connect(_tab_hover.bind(b, false))
	x.mouse_entered.connect(x.queue_redraw)
	x.ignore_texture_size = true
	b.add_child(x)
	b.resized.connect(func() -> void: x.position = Vector2(Tokens.SPACE_S, (b.size.y - cs) * 0.5))
	b.mouse_entered.connect(_tab_hover.bind(b, true))
	b.mouse_exited.connect(_tab_hover.bind(b, false))
	return b


func _tab_hover(b: Button, on: bool) -> void:
	if not is_instance_valid(b):
		return
	var x := b.get_node_or_null("close") as TextureButton
	if x == null:
		return
	if not on and b.is_inside_tree():
		# Moving onto the x itself keeps the tab hovered.
		on = b.get_global_rect().has_point(b.get_global_mouse_position())
	x.visible = on and closable
	x.queue_redraw()


func _draw_tab_close(x: TextureButton) -> void:
	var c := x.size * 0.5
	if x.is_hovered():
		x.draw_circle(c, x.size.x * 0.5, Tokens.border(), true, -1.0, true)
	var k := x.size.x * 0.17
	var g := Tokens.text_dim()
	x.draw_line(c - Vector2(k, k), c + Vector2(k, k), g, 1.2, true)
	x.draw_line(c + Vector2(-k, k), c + Vector2(k, -k), g, 1.2, true)


func _refresh_tab_buttons() -> void:
	if _tab_strip == null:
		return
	for c in _tab_strip.get_children():
		var b := c as Button
		if b == null or b.is_queued_for_deletion():
			continue
		var id := String(b.name).substr(4)
		var on := id == active_tab
		b.text = str(_tab_titles.get(id, id))
		b.tooltip_text = b.text
		b.set_pressed_no_signal(on)
		var tab_accent: Color = _tab_accents.get(id, accent)
		for state in ["normal", "hover", "pressed", "hover_pressed", "focus"]:
			b.add_theme_stylebox_override(state, _tab_style(tab_accent, on, state))
		var fc := Tokens.text() if on else Tokens.text_dim()
		for key in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color",
				"font_focus_color"]:
			b.add_theme_color_override(key, fc)


func _tab_style(_tab_accent: Color, on: bool, state: String) -> StyleBox:
	var sb := StyleBoxFlat.new()
	sb.set_corner_radius_all(Tokens.RADIUS_S)
	sb.anti_aliasing = true
	sb.content_margin_left = Tokens.SPACE_M
	sb.content_margin_right = Tokens.SPACE_M
	if state == "focus":
		sb.draw_center = false
		sb.border_color = Tokens.focus()
		sb.set_border_width_all(Tokens.FOCUS_W)
		return sb
	if on:
		# The sliding `tab_pill` below draws the selected tab's fill and accent line.
		sb.bg_color = Color(Tokens.border(), 0.0)
	elif state.begins_with("hover"):
		sb.bg_color = Tokens.border()
	else:
		sb.bg_color = Color(Tokens.border(), 0.0)
	return sb


# ---- layout and style --------------------------------------------------------------------

func _layout() -> void:
	if _shadow == null:
		return
	var m := maxf(float(Tokens.WIN_SHADOW * 2 + Tokens.WIN_SHADOW_Y),
		Tokens.WIN_SHADOW_SIGMA * 3.0 + Tokens.WIN_SHADOW_DROP)
	_shadow.position = Vector2(-m, -m)
	_shadow.size = size + Vector2(m, m) * 2.0
	_shadow_mat.set_shader_parameter("rect_size", _shadow.size)
	_shadow_mat.set_shader_parameter("box_pos", Vector2(m, m))
	_shadow_mat.set_shader_parameter("box_size", size)
	_shadow_mat.set_shader_parameter("corner_radius", float(Tokens.WIN_RADIUS))
	_glass_mat.set_shader_parameter("rect_size", size)
	var top := chrome_height()
	_glass_mat.set_shader_parameter("bar_h", top)
	for p: Control in _pages.values():
		p.offset_top = top
	if not _pages.values().has(_content):
		_content.offset_top = top
	var w := size.x
	var h := size.y
	var ew := float(Tokens.WIN_EDGE)
	var half := ew * 0.5
	var cw := float(Tokens.WIN_CORNER)
	_place(_edges["edge_left"], Vector2(-half, cw - half), Vector2(ew, h - cw * 2.0 + ew))
	_place(_edges["edge_right"], Vector2(w - half, cw - half), Vector2(ew, h - cw * 2.0 + ew))
	_place(_edges["edge_top"], Vector2(cw - half, -half), Vector2(w - cw * 2.0 + ew, half + Tokens.BORDER_W * 2))
	_place(_edges["edge_bottom"], Vector2(cw - half, h - half), Vector2(w - cw * 2.0 + ew, ew))
	_place(_edges["corner_tl"], Vector2(-half, -half), Vector2(cw * 0.5, cw * 0.5))
	_place(_edges["corner_tr"], Vector2(w - cw * 0.5 + half, -half), Vector2(cw * 0.5, cw * 0.5))
	_place(_edges["corner_bl"], Vector2(-half, h - cw + half), Vector2(cw, cw))
	_place(_grip, Vector2(w - cw + half, h - cw + half), Vector2(cw, cw))
	for t in _tab_tweens:
		if t != null and t.is_valid() and t.is_running():
			return     # a pill slide is running; it ends on the slot
	_place_pill(false)


func _place(c: Control, pos: Vector2, s: Vector2) -> void:
	c.position = pos
	c.size = s.max(Vector2.ZERO)


func _apply_style() -> void:
	if _frame_style == null:
		return
	# Colours follow the active palette (light, dark, high contrast); sizes come from WIN_ tokens.
	_frame_style.border_color = Tokens.c("border_strong") if is_focused else Tokens.border()
	_glass_mat.set_shader_parameter("tint", Tokens.window_bg())
	_glass_mat.set_shader_parameter("bar_line", Tokens.border())
	_glass_mat.set_shader_parameter("highlight", Tokens.c("highlight"))
	# Tint and shadow follow _focus_k, so a focus change crossfades them (set_focused).
	var f := _focus_k
	var k := lerpf(Tokens.WIN_TINT_IDLE, 1.0, f)
	_glass_mat.set_shader_parameter("accent", _shown_accent)
	_glass_mat.set_shader_parameter("tint_start", Tokens.WIN_TINT_START * k)
	_glass_mat.set_shader_parameter("tint_end", Tokens.WIN_TINT_END * k)
	var sh := Tokens.shadow()
	var dark := Tokens.is_dark()
	var amb := lerpf(Tokens.WIN_SHADOW_ALPHA_DARK_IDLE, Tokens.WIN_SHADOW_ALPHA_DARK, f) if dark \
		else lerpf(Tokens.WIN_SHADOW_ALPHA_IDLE, Tokens.WIN_SHADOW_ALPHA, f)
	var con := lerpf(Tokens.WIN_CONTACT_ALPHA_DARK_IDLE, Tokens.WIN_CONTACT_ALPHA_DARK, f) if dark \
		else lerpf(Tokens.WIN_CONTACT_ALPHA_IDLE, Tokens.WIN_CONTACT_ALPHA, f)
	_shadow_mat.set_shader_parameter("shadow_color", Color(sh, amb))
	_shadow_mat.set_shader_parameter("sigma", lerpf(Tokens.WIN_SHADOW_SIGMA_IDLE, Tokens.WIN_SHADOW_SIGMA, f))
	_shadow_mat.set_shader_parameter("drop", Vector2(0, lerpf(Tokens.WIN_SHADOW_DROP_IDLE, Tokens.WIN_SHADOW_DROP, f)))
	_shadow_mat.set_shader_parameter("contact_alpha", con)
	_shadow_mat.set_shader_parameter("contact_sigma", lerpf(Tokens.WIN_CONTACT_SIGMA_IDLE, Tokens.WIN_CONTACT_SIGMA, f))
	_shadow_mat.set_shader_parameter("contact_drop",
		Vector2(0, lerpf(Tokens.WIN_CONTACT_DROP_IDLE, Tokens.WIN_CONTACT_DROP, f)))
	if _title_label != null:
		_title_label.add_theme_color_override("font_color", Tokens.text() if is_focused else Tokens.text_dim())
	_redraw_lights()


func shown_accent() -> Color:
	return _shown_accent


# ---- input -----------------------------------------------------------------------------

func _on_window_input(event: InputEvent) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.pressed and mb.button_index == MOUSE_BUTTON_LEFT:
		focus_requested.emit()


func _on_title_input(event: InputEvent) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.button_index == MOUSE_BUTTON_LEFT:
		if mb.pressed:
			focus_requested.emit()
			if mb.double_click:
				_dragging = false
				if resizable:
					zoom_requested.emit()
			else:
				_dragging = true
				_drag_pointer = position + _title_bar.position + mb.position
				drag_started.emit(_drag_pointer)
		elif _dragging:
			_dragging = false
			drag_ended.emit(_drag_pointer, true)
		_title_bar.accept_event()
		return
	var mm := event as InputEventMouseMotion
	if mm != null and _dragging:
		if (mm.button_mask & MOUSE_BUTTON_MASK_LEFT) == 0:
			_dragging = false
			drag_ended.emit(_drag_pointer, false)
			return
		_drag_pointer += mm.relative
		if drag_moved.get_connections().is_empty():
			drag_by(mm.relative)
		else:
			drag_moved.emit(mm.relative, _drag_pointer)
		_title_bar.accept_event()


func is_dragging() -> bool:
	return _dragging


func _on_grip_input(event: InputEvent) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.button_index == MOUSE_BUTTON_LEFT:
		_resizing = mb.pressed and resizable
		if mb.pressed:
			focus_requested.emit()
		_grip.accept_event()
		return
	var mm := event as InputEventMouseMotion
	if mm != null and _resizing:
		if (mm.button_mask & MOUSE_BUTTON_MASK_LEFT) == 0:
			_resizing = false
			return
		resize_by(mm.relative)
		_grip.accept_event()


func _on_edge_input(event: InputEvent, sides: Vector2i, handle: Control) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.button_index == MOUSE_BUTTON_LEFT:
		_edge_sides = sides if (mb.pressed and resizable) else Vector2i.ZERO
		if mb.pressed:
			focus_requested.emit()
		handle.accept_event()
		return
	var mm := event as InputEventMouseMotion
	if mm != null and _edge_sides != Vector2i.ZERO:
		if (mm.button_mask & MOUSE_BUTTON_MASK_LEFT) == 0:
			_edge_sides = Vector2i.ZERO
			return
		resize_edge_by(_edge_sides, mm.relative)
		handle.accept_event()


func _on_tab_input(event: InputEvent, id: String, b: Button) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.button_index == MOUSE_BUTTON_LEFT:
		if mb.pressed:
			_tab_drag = id
			_tab_drag_acc = Vector2.ZERO
			_tab_drag_from = position + _tab_strip.position + b.position + mb.position
		else:
			_tab_drag = ""
		return
	var mm := event as InputEventMouseMotion
	if mm != null and _tab_drag == id:
		if (mm.button_mask & MOUSE_BUTTON_MASK_LEFT) == 0:
			_tab_drag = ""
			return
		_tab_drag_acc += mm.relative
		if absf(_tab_drag_acc.y) >= Tokens.WIN_DETACH_DIST and tab_ids.size() > 1:
			_tab_drag = ""
			b.accept_event()
			tab_detach_requested.emit(id, _tab_drag_from + _tab_drag_acc)
			return
		# Sideways past WIN_TAB_REORDER of a slot: swap with the neighbour (repeatable).
		var pitch := tab_slot_rect(id).size.x + Tokens.SPACE_XS
		if tab_ids.size() > 1 and pitch > 0.0 and absf(_tab_drag_acc.x) >= pitch * Tokens.WIN_TAB_REORDER:
			var dir := 1 if _tab_drag_acc.x > 0.0 else -1
			var to := tab_ids.find(id) + dir
			if to >= 0 and to < tab_ids.size():
				_tab_drag_acc.x -= dir * pitch
				b.accept_event()
				if tab_move_requested.get_connections().is_empty():
					move_tab(id, to)
				else:
					tab_move_requested.emit(id, to)
