extends Control
## ReImagined (Godot shell): notification centre, toasts and history (docs/reimagined/GODOT_SHELL.md).
## Full-rect overlay that ignores the mouse except on toasts and the history panel. Expiry is
## advanced by _process(delta) and by advance(seconds) (tests and bot), never by timers.
## Toasts are macOS-style frosted cards (app icon tile, bold title, dim body, a round close
## button that shows on hover). They slide in from the right edge, slide and fade out when they
## leave (a "leaving_<id>" ghost: the toast itself is gone from the stack at once), and the stack
## glides to its new layout. Visual only, run by animate(dt) (_process unless auto_animate is
## false); finish_animations() jumps to the end; Tokens.reduce_motion makes it instant.

signal notified(id: int)
signal dismissed(id: int)
signal activated(id: int)

const Tokens := preload("res://shell/theme/tokens.gd")
const ShellTheme := preload("res://shell/theme/shell_theme.gd")

# Frosted card body: the blurred desktop behind the toast with the palette surface laid over
# it, cut to rounded corners. Unlike shaders/glass.gdshader it keeps COLOR.a, so the card fades
# with the toast's modulate.
const CARD_SHADER := """
shader_type canvas_item;
uniform sampler2D screen_tex : hint_screen_texture, filter_linear;
uniform vec4 tint : source_color = vec4(1.0, 1.0, 1.0, 0.72);
uniform float radius = 14.0;
uniform float saturation = 1.6;
uniform vec2 rect_size = vec2(1.0);
uniform float corner_radius = 0.0;
void fragment() {
	vec3 sum = texture(screen_tex, SCREEN_UV).rgb;
	float wsum = 1.0;
	for (int i = 1; i < 20; i++) {
		float fi = float(i);
		float r = sqrt(fi / 20.0) * radius;
		float a = fi * 2.39996323;
		float w = 1.0 - 0.5 * fi / 20.0;
		sum += texture(screen_tex, SCREEN_UV + vec2(cos(a), sin(a)) * r * SCREEN_PIXEL_SIZE).rgb * w;
		wsum += w;
	}
	vec3 col = sum / wsum;
	float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));
	col = mix(vec3(luma), col, saturation);
	col = mix(col, tint.rgb, tint.a);
	vec2 p = (UV - 0.5) * rect_size;
	vec2 q = abs(p) - (rect_size * 0.5 - vec2(corner_radius));
	float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - corner_radius;
	COLOR = vec4(clamp(col, 0.0, 1.0), COLOR.a * clamp(0.5 - d, 0.0, 1.0));
}
"""

# The level dot on an app icon: a round dot with a ring in the card colour.
const DOT_SHADER := """
shader_type canvas_item;
uniform vec4 ring : source_color = vec4(1.0);
void fragment() {
	float d = length(UV - vec2(0.5));
	vec4 c = mix(COLOR, vec4(ring.rgb, COLOR.a * ring.a), smoothstep(0.30, 0.34, d));
	c.a *= 1.0 - smoothstep(0.46, 0.5, d);
	COLOR = c;
}
"""

static var _card_shader: Shader
static var _dot_shader: Shader

const MAX_VISIBLE := 4
const MAX_HISTORY := 50
const LEVELS := {
	"info": Tokens.INFO, "success": Tokens.SUCCESS,
	"warning": Tokens.WARNING, "danger": Tokens.DANGER,
}
# Widths derived from tokens (no size literals in shell components).
const TOAST_W: float = Tokens.WINDOW_MIN.x + Tokens.SPACE_XL * 5    # 320
const PANEL_W: float = TOAST_W + Tokens.SPACE_XL * 2                # 368

## When false, _process does not advance expiry (tests drive time with advance()).
var auto_advance := true
## Lifetime of a toast that does not pass opts.seconds (the desktop sets it from settings).
var default_seconds: float = Tokens.TOAST_SECONDS
## When false, _process does not run the slide/fade animations (tests call animate(dt)).
var auto_animate := true
## icon_for(app_id) -> Texture2D|null: the app icon drawn on the left of its toasts (the desktop
## sets it from the app list and asset registry). Without one the tile shows a bell glyph.
var icon_for := Callable()

var _next_id := 1
var _last_id := 0
# Visible toasts, newest first: {id, remaining, seconds, node, y (drawn), t (seconds into slide-in)}.
var _toasts: Array[Dictionary] = []
# Toasts on their way out: {node, t, y}.
var _leaving: Array[Dictionary] = []
var _hover_toast := 0              # set_hover_toast (bot/tests): 0 = real mouse, -1 = none
var _icons := {}                   # app id -> Texture2D|null (icon_for cache)
# History, oldest first: {id, title, body, level, app, time, read}.
var _history: Array[Dictionary] = []
var _stack: Control
var _ghosts: Control
var _panel: PanelContainer
var _panel_list: VBoxContainer


func _init() -> void:
	name = "notify"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)

	if _card_shader == null:
		_card_shader = Shader.new()
		_card_shader.code = CARD_SHADER
		_dot_shader = Shader.new()
		_dot_shader.code = DOT_SHADER
	# The toasts are laid out by _layout (newest at the top, SPACE_S apart), not a container, so
	# they can slide in and glide when one leaves. Leaving toasts move to "toast_leaving".
	_stack = _make_layer("toasts")
	_ghosts = _make_layer("toast_leaving")

	_build_panel()


func _make_layer(layer_name: String) -> Control:
	var layer := Control.new()
	layer.name = layer_name
	layer.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	layer.offset_left = -TOAST_W - Tokens.SPACE_M
	layer.offset_right = -Tokens.SPACE_M
	layer.offset_top = Tokens.MENU_BAR_H + Tokens.SPACE_M
	layer.offset_bottom = layer.offset_top
	layer.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	add_child(layer)
	return layer


var _last_usec := 0

func _process(delta: float) -> void:
	# Expiry follows the wall clock, not delta: the engine caps one frame's delta, so on a slow
	# frame rate toasts outlived their duration several times over (playtests s2 #13, s4 #11).
	var now := Time.get_ticks_usec()
	var wall := float(now - _last_usec) / 1000000.0 if _last_usec > 0 else delta
	_last_usec = now
	if auto_advance and not _toasts.is_empty():
		advance(maxf(delta, minf(wall, 1.0)))
	if auto_animate and not is_settled():
		animate(maxf(delta, minf(wall, 0.25)))      # slides finish on time too, not half off-screen


# ---- public API ----------------------------------------------------------------------

func notify(title: String, body := "", level := "info", opts := {}) -> int:
	if not LEVELS.has(level):
		level = "info"
	var id := _next_id
	_next_id += 1
	_last_id = id
	var app: String = str(opts.get("app", ""))
	var seconds: float = float(opts.get("seconds", default_seconds))
	if seconds < 0.0:
		seconds = 0.0
	_history.append({
		"id": id, "title": title, "body": body, "level": level, "app": app,
		"time": Time.get_unix_time_from_system(), "read": _panel.visible,
	})
	while _history.size() > MAX_HISTORY:
		_history.pop_front()

	var node := _make_toast(id, title, body, level, app)
	_stack.add_child(node)
	_stack.move_child(node, 0)
	_toasts.push_front({"id": id, "remaining": seconds, "seconds": seconds, "node": node,
		"y": 0.0, "t": Tokens.TOAST_SLIDE_IN if Tokens.reduce_motion else 0.0})
	_layout(0.0)
	# Older toasts leave the screen but stay in history.
	while _toasts.size() > MAX_VISIBLE:
		_remove_toast(_toasts.size() - 1)
	_refresh_panel()
	notified.emit(id)
	return id


## Removes a visible toast. False if it is not on screen.
func dismiss(id: int) -> bool:
	var i := _toast_index(id)
	if i < 0:
		return false
	_remove_toast(i)
	return true


## Dismisses a visible toast as if clicked and emits activated(id).
func activate(id: int) -> bool:
	var i := _toast_index(id)
	if i < 0:
		return false
	var h := _history_entry(id)
	if not h.is_empty():
		h["read"] = true
	_remove_toast(i)
	activated.emit(id)
	_refresh_panel()
	return true


## Advances toast expiry by `seconds`; sticky toasts (seconds 0) never expire.
func advance(seconds: float) -> void:
	var expired: Array[int] = []
	for t in _toasts:
		if float(t["seconds"]) <= 0.0:
			continue
		t["remaining"] = float(t["remaining"]) - seconds
		if float(t["remaining"]) <= 0.0:
			expired.append(int(t["id"]))
	for id in expired:
		dismiss(id)


## Dismisses every toast and empties the history.
func clear() -> void:
	while not _toasts.is_empty():
		_remove_toast(_toasts.size() - 1)
	_history.clear()
	_refresh_panel()


func visible_ids() -> PackedInt32Array:
	var out := PackedInt32Array()
	for t in _toasts:
		out.append(int(t["id"]))
	return out


func remaining(id: int) -> float:
	var i := _toast_index(id)
	return float(_toasts[i]["remaining"]) if i >= 0 else 0.0


func history() -> Array[Dictionary]:
	return _history.duplicate(true)


func unread_count() -> int:
	var n := 0
	for h in _history:
		if not bool(h["read"]):
			n += 1
	return n


func is_panel_open() -> bool:
	return _panel.visible


## Opens or closes the history panel; opening marks every entry read.
func set_panel_open(open: bool) -> void:
	_panel.visible = open
	if open:
		for h in _history:
			h["read"] = true
	_refresh_panel()


func toggle_panel() -> bool:
	set_panel_open(not _panel.visible)
	return _panel.visible


# ---- animation -----------------------------------------------------------------------

## Moves the slide-in, slide-out and stack animations on by dt seconds (visual only).
func animate(dt: float) -> void:
	for t in _toasts:
		t["t"] = minf(float(t["t"]) + dt, Tokens.TOAST_SLIDE_IN)
	var keep: Array[Dictionary] = []
	for g in _leaving:
		g["t"] = float(g["t"]) + dt
		if Tokens.reduce_motion or float(g["t"]) >= Tokens.TOAST_SLIDE_OUT:
			_free_node(g["node"])
		else:
			keep.append(g)
	_leaving = keep
	_layout(dt)


## Jumps every toast animation to its end.
func finish_animations() -> void:
	for t in _toasts:
		t["t"] = Tokens.TOAST_SLIDE_IN
	for g in _leaving:
		_free_node(g["node"])
	_leaving.clear()
	_layout(-1.0)


## True when no toast is sliding, leaving or gliding.
func is_settled() -> bool:
	if not _leaving.is_empty():
		return false
	var y := 0.0
	for t in _toasts:
		if float(t["t"]) < Tokens.TOAST_SLIDE_IN or not is_equal_approx(float(t["y"]), y):
			return false
		y += _toast_height(t["node"]) + Tokens.SPACE_S
	for t in _toasts:
		var close := _close_button(t["node"])
		if close != null and not is_equal_approx(close.modulate.a, _close_target(int(t["id"]))):
			return false
	return true


## Number of toast animations still running (slide-ins, leaving ghosts, glides).
func animations_running() -> int:
	var n := _leaving.size()
	var y := 0.0
	for t in _toasts:
		if float(t["t"]) < Tokens.TOAST_SLIDE_IN or not is_equal_approx(float(t["y"]), y):
			n += 1
		y += _toast_height(t["node"]) + Tokens.SPACE_S
	return n


## Ids of toasts sliding out (their "leaving_<id>" ghosts), oldest first.
func leaving_ids() -> PackedInt32Array:
	var out := PackedInt32Array()
	for g in _leaving:
		out.append(int(g["id"]))
	return out


## Where the toast is drawn in the stack (its slide offset in x, its glide position in y).
func toast_offset(id: int) -> Vector2:
	var i := _toast_index(id)
	if i < 0:
		return Vector2.ZERO
	return (_toasts[i]["node"] as Control).position


## Hover a toast for the bot and tests (its close button shows): an id, -1 for none, 0 for the
## real mouse again.
func set_hover_toast(id: int) -> void:
	_hover_toast = id


## The toast under the pointer (or set_hover_toast's), 0 if none.
func hovered_toast() -> int:
	if _hover_toast != 0:
		return maxi(_hover_toast, 0) if _toast_index(_hover_toast) >= 0 else 0
	if not is_inside_tree():
		return 0
	var m := get_global_mouse_position()
	for t in _toasts:
		var r := (t["node"] as Control).get_global_rect()
		if r.grow_individual(Tokens.TOAST_CLOSE * 0.3, Tokens.TOAST_CLOSE * 0.3, 0, 0).has_point(m):
			return int(t["id"])
	return 0


func _close_target(id: int) -> float:
	return 1.0 if hovered_toast() == id else 0.0


func _close_button(node: Node) -> Control:
	for c in node.find_children("toast_close_*", "Button", true, false):
		return c as Control
	return null


func _toast_height(node: Control) -> float:
	return node.get_combined_minimum_size().y


# Slide-in: a soft ease-out from beyond the right edge; the stack glides to its targets.
# dt < 0 snaps everything to its target.
func _layout(dt: float) -> void:
	var slide := TOAST_W + Tokens.SPACE_M * 2
	var instant := dt < 0.0 or Tokens.reduce_motion
	var k := 1.0 if instant else 1.0 - exp(-Tokens.TOAST_MOVE_RATE * dt)
	var y := 0.0
	var hover := hovered_toast()
	for t in _toasts:
		var node := t["node"] as Control
		var h := _toast_height(node)
		node.size = Vector2(TOAST_W, h)
		var fresh := float(t["t"]) <= 0.0
		var cy := y if (instant or fresh) else lerpf(float(t["y"]), y, k)
		if absf(cy - y) < 0.5:
			cy = y
		t["y"] = cy
		var u := clampf(float(t["t"]) / Tokens.TOAST_SLIDE_IN, 0.0, 1.0)
		var e := 1.0 - pow(1.0 - u, 4.0)
		node.position = Vector2(slide * (1.0 - e), cy)
		node.modulate.a = clampf(u * 2.5, 0.0, 1.0)
		var close := _close_button(node)
		if close != null:
			var ct := 1.0 if hover == int(t["id"]) else 0.0
			var step := 1.0 if instant else dt / Tokens.ANIM_FAST
			close.modulate.a = ct if absf(close.modulate.a - ct) <= step else close.modulate.a + signf(ct - close.modulate.a) * step
		_size_glass(node)
		y += h + Tokens.SPACE_S
	for g in _leaving:
		var node := g["node"] as Control
		var u := clampf(float(g["t"]) / Tokens.TOAST_SLIDE_OUT, 0.0, 1.0)
		node.position = Vector2(slide * 0.6 * u * u, float(g["y"]))
		node.modulate.a = 1.0 - u


func _size_glass(node: Control) -> void:
	var glass := node.get_node_or_null("toast_glass") as ColorRect
	if glass != null:
		(glass.material as ShaderMaterial).set_shader_parameter("rect_size", node.size)


func _free_node(node: Variant) -> void:
	if is_instance_valid(node):
		var n := node as Node
		if n.get_parent() != null:
			n.get_parent().remove_child(n)
		n.queue_free()


func state() -> Dictionary:
	return {
		"visible": _toasts.size(), "history": _history.size(),
		"unread": unread_count(), "last": _last_id, "panel": 1 if _panel.visible else 0,
	}


# ---- bot -----------------------------------------------------------------------------

func bot(args: String) -> String:
	var a := args.strip_edges()
	var parts := a.split(" ", false, 1)
	var cmd := parts[0] if parts.size() > 0 else ""
	var rest := parts[1].strip_edges() if parts.size() > 1 else ""
	match cmd:
		"send":
			var p := rest.split(" ", false, 1)
			if p.size() < 2:
				return "error: usage: send <level> <title>[|body]"
			if not LEVELS.has(p[0]):
				return "error: unknown level '%s'" % p[0]
			var tb := p[1].split("|", true, 1)
			var title := tb[0].strip_edges()
			if title.is_empty():
				return "error: usage: send <level> <title>[|body]"
			var body := tb[1].strip_edges() if tb.size() > 1 else ""
			return "id=%d" % notify(title, body, p[0])
		"list":
			var lines: PackedStringArray = []
			for t in _toasts:
				var h := _history_entry(int(t["id"]))
				var rem := "-" if float(t["seconds"]) <= 0.0 else "%.1f" % float(t["remaining"])
				lines.append("%d|%s|%s|%s" % [t["id"], h.get("level", "info"), rem, h.get("title", "")])
			return "\n".join(lines)
		"history":
			var lines: PackedStringArray = []
			for h in _history:
				lines.append("%d|%s|%d|%s" % [h["id"], h["level"], 1 if h["read"] else 0, h["title"]])
			return "\n".join(lines)
		"dismiss", "activate":
			if rest.is_empty() or not rest.is_valid_int():
				return "error: bad id '%s'" % rest
			var id := rest.to_int()
			var ok := dismiss(id) if cmd == "dismiss" else activate(id)
			if not ok:
				return "error: no toast %d" % id
			return "%s=%d" % ["dismissed" if cmd == "dismiss" else "activated", id]
		"advance":
			if not rest.is_valid_float() or rest.to_float() < 0.0:
				return "error: bad seconds '%s'" % rest
			advance(rest.to_float())
			return "visible=%d" % _toasts.size()
		"clear":
			var n := _history.size()
			clear()
			return "cleared=%d" % n
		"panel":
			return "panel=%d" % (1 if toggle_panel() else 0)
		"anim":
			# anim -> running=<n>; anim finish -> jumps to the end, running=0
			if rest == "finish":
				finish_animations()
			elif not rest.is_empty():
				return "error: usage: anim [finish]"
			return "running=%d" % animations_running()
		"state":
			var s := state()
			return "visible=%d\nhistory=%d\nunread=%d\nlast=%d\npanel=%d" % [
				s["visible"], s["history"], s["unread"], s["last"], s["panel"]]
	return "error: unknown notify command '%s'" % cmd


# ---- internals -----------------------------------------------------------------------

func _toast_index(id: int) -> int:
	for i in _toasts.size():
		if int(_toasts[i]["id"]) == id:
			return i
	return -1


func _history_entry(id: int) -> Dictionary:
	for h in _history:
		if int(h["id"]) == id:
			return h
	return {}


# The toast leaves the stack at once (names, ids and state never wait for the animation); a
# renamed, inert ghost of it slides right and fades in the "toast_leaving" layer.
func _remove_toast(i: int) -> void:
	var t: Dictionary = _toasts[i]
	_toasts.remove_at(i)
	var node := t["node"] as Control
	if is_instance_valid(node):
		if node.get_parent() != null:
			node.get_parent().remove_child(node)
		if Tokens.reduce_motion or not is_inside_tree():
			node.queue_free()
		else:
			node.name = "leaving_%d" % int(t["id"])
			node.mouse_filter = Control.MOUSE_FILTER_IGNORE
			for c in node.find_children("*", "Control", true, false):
				(c as Control).mouse_filter = Control.MOUSE_FILTER_IGNORE
				if c.name.begins_with("toast_close_"):
					c.name = "leaving_close"
			_ghosts.add_child(node)
			_leaving.append({"id": int(t["id"]), "node": node, "t": 0.0, "y": float(t["y"])})
	_layout(0.0)   # with reduce_motion the stack closes up at once; otherwise it glides
	dismissed.emit(int(t["id"]))


func _icon_for_app(app: String) -> Texture2D:
	if app.is_empty() or not icon_for.is_valid():
		return null
	if not _icons.has(app):
		_icons[app] = icon_for.call(app) as Texture2D
	return _icons[app]


func _make_toast(id: int, title: String, body: String, level: String, app: String) -> PanelContainer:
	var toast := PanelContainer.new()
	toast.name = "toast_%d" % id
	toast.theme_type_variation = &"Toast"
	toast.mouse_filter = Control.MOUSE_FILTER_STOP
	toast.custom_minimum_size.x = TOAST_W
	toast.mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND
	# The panel draws the soft shadow (and the plain card where the glass cannot draw); the glass
	# child draws the frosted body over it and the rim child the hairline on top.
	var sb := StyleBoxFlat.new()
	sb.set_corner_radius_all(Tokens.TOAST_RADIUS)
	sb.corner_detail = 12
	sb.set_border_width_all(Tokens.BORDER_W)
	sb.shadow_size = Tokens.TOAST_SHADOW_SIZE
	sb.shadow_offset = Vector2(0, Tokens.SHADOW_OFFSET)
	sb.anti_aliasing = true
	toast.add_theme_stylebox_override("panel", sb)

	var glass := ColorRect.new()
	glass.name = "toast_glass"
	glass.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var gm := ShaderMaterial.new()
	gm.shader = _card_shader
	gm.set_shader_parameter("radius", Tokens.GLASS_BLUR)
	gm.set_shader_parameter("corner_radius", float(Tokens.TOAST_RADIUS))
	glass.material = gm
	toast.add_child(glass)

	var pad := MarginContainer.new()
	pad.name = "toast_pad"
	pad.mouse_filter = Control.MOUSE_FILTER_PASS
	for side in ["margin_left", "margin_top", "margin_bottom", "margin_right"]:
		pad.add_theme_constant_override(side, Tokens.SPACE_M)
	toast.add_child(pad)

	var row := HBoxContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_PASS
	row.add_theme_constant_override("separation", Tokens.SPACE_M - 2)
	pad.add_child(row)

	row.add_child(_make_icon(level, app))

	var col := VBoxContainer.new()
	col.mouse_filter = Control.MOUSE_FILTER_PASS
	col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	col.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	col.add_theme_constant_override("separation", Tokens.BORDER_W)
	row.add_child(col)
	# Text width is known up front so wrapped labels report their real height before the first
	# layout pass (the stack positions toasts by that height).
	var text_w := TOAST_W - Tokens.SPACE_M * 2 - Tokens.TOAST_ICON - (Tokens.SPACE_M - 2)

	var t := Label.new()
	t.name = "toast_title"
	t.text = title
	t.add_theme_font_override("font", ShellTheme.font(Tokens.FONT_WEIGHT_BOLD))
	t.add_theme_font_size_override("font_size", Tokens.FONT_M - 1)
	t.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	t.custom_minimum_size.x = text_w
	t.size.x = text_w
	col.add_child(t)
	if not body.is_empty():
		var b := Label.new()
		b.name = "toast_body"
		b.text = body
		b.add_theme_font_size_override("font_size", Tokens.FONT_M - 1)
		b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		b.custom_minimum_size.x = text_w
		b.size.x = text_w
		col.add_child(b)

	var rim := Panel.new()
	rim.name = "toast_rim"
	rim.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var rsb := StyleBoxFlat.new()
	rsb.draw_center = false
	rsb.set_border_width_all(Tokens.BORDER_W)
	rsb.set_corner_radius_all(Tokens.TOAST_RADIUS)
	rsb.corner_detail = 12
	rsb.anti_aliasing = true
	rim.add_theme_stylebox_override("panel", rsb)
	toast.add_child(rim)
	# The round close button sits over the card's top-left corner (macOS style) and shows while
	# the toast is hovered. The rim is not a container, so it can hold it there.
	var close := Button.new()
	close.name = "toast_close_%d" % id
	close.tooltip_text = "Dismiss"   # the cross is drawn (_draw_close), so it sits dead centre
	close.focus_mode = Control.FOCUS_NONE
	close.custom_minimum_size = Vector2(Tokens.TOAST_CLOSE, Tokens.TOAST_CLOSE)
	close.size = close.custom_minimum_size
	close.position = -close.size * 0.3
	close.draw.connect(_draw_close.bind(close))
	close.modulate.a = 0.0             # shows while the toast is hovered
	close.pressed.connect(dismiss.bind(id))
	rim.add_child(close)

	_style_toast(toast)
	toast.gui_input.connect(_on_toast_input.bind(id))
	return toast


# The tile on the left: the app's icon when icon_for resolves one, else a rounded tile in the
# app's accent (or the level colour) with a bell. toast_stripe is the level dot: on an app's
# toast it marks warning, danger and success at the icon's corner; on a plain toast the tile
# itself carries the level colour.
func _draw_close(close: Button) -> void:
	var c := close.size * 0.5
	var r := close.size.x * 0.17
	var col := Tokens.text_dim()
	close.draw_line(c - Vector2(r, r), c + Vector2(r, r), col, Tokens.BORDER_W * 1.5, true)
	close.draw_line(c + Vector2(-r, r), c + Vector2(r, -r), col, Tokens.BORDER_W * 1.5, true)


func _make_icon(level: String, app: String) -> Control:
	var box := Control.new()
	box.name = "toast_icon"
	box.mouse_filter = Control.MOUSE_FILTER_PASS
	box.custom_minimum_size = Vector2(Tokens.TOAST_ICON, Tokens.TOAST_ICON)
	box.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	var tex := _icon_for_app(app)
	var tile := Panel.new()
	tile.name = "toast_icon_tile"
	tile.mouse_filter = Control.MOUSE_FILTER_IGNORE
	tile.set_anchors_preset(Control.PRESET_FULL_RECT)
	var tsb := StyleBoxFlat.new()
	tsb.bg_color = Tokens.accent(app) if not app.is_empty() else LEVELS[level]
	if tex != null:
		tsb.bg_color = Tokens.DOCK_ICON_HIDDEN
	tsb.set_corner_radius_all(Tokens.RADIUS_CONTROL)
	tsb.anti_aliasing = true
	tile.add_theme_stylebox_override("panel", tsb)
	box.add_child(tile)
	var art := TextureRect.new()
	art.name = "toast_icon_art"
	art.mouse_filter = Control.MOUSE_FILTER_IGNORE
	art.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	art.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	art.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	if tex != null:
		art.texture = tex
		art.set_anchors_preset(Control.PRESET_FULL_RECT)
	else:
		art.texture = ShellTheme.glyph("bell")
		var g := Tokens.TOAST_ICON * 0.5
		art.position = Vector2(g, g) * 0.5
		art.size = Vector2(g, g)
	box.add_child(art)
	var dot := ColorRect.new()
	dot.name = "toast_stripe"
	dot.color = LEVELS[level]
	dot.mouse_filter = Control.MOUSE_FILTER_IGNORE
	dot.visible = not app.is_empty() and level != "info"
	var ds := float(Tokens.TOAST_LEVEL_DOT)
	dot.size = Vector2(ds, ds)
	dot.position = Vector2(Tokens.TOAST_ICON - ds * 0.75, Tokens.TOAST_ICON - ds * 0.75)
	var dm := ShaderMaterial.new()
	dm.shader = _dot_shader
	dot.material = dm
	box.add_child(dot)
	return box


## Colours of one toast from the active palette (built and after a theme switch).
func _style_toast(toast: Control) -> void:
	var card := Tokens.surface_raised() if Tokens.theme_name == "high_contrast" else Tokens.surface()
	var sb := toast.get_theme_stylebox("panel") as StyleBoxFlat
	if sb != null:
		sb.bg_color = card
		sb.border_color = Tokens.border()
		sb.shadow_color = Tokens.TOAST_SHADOW if not Tokens.is_dark() else Tokens.shadow()
	var glass := toast.get_node_or_null("toast_glass") as ColorRect
	if glass != null:
		var gm := glass.material as ShaderMaterial
		gm.set_shader_parameter("tint", card)
		gm.set_shader_parameter("saturation", 1.4 if Tokens.is_dark() else 1.7)
	var rim := toast.get_node_or_null("toast_rim") as Panel
	if rim != null:
		(rim.get_theme_stylebox("panel") as StyleBoxFlat).border_color = Tokens.c("border_strong")
	var dot := toast.find_child("toast_stripe", true, false) as ColorRect
	if dot != null:
		(dot.material as ShaderMaterial).set_shader_parameter("ring", Tokens.surface_raised())
	for n in ["toast_title", "toast_body"]:
		var l := toast.find_child(n, true, false) as Label
		if l != null:
			l.add_theme_color_override("font_color", Tokens.text() if n == "toast_title" else Tokens.text_dim())
	var close := _close_button(toast) as Button
	if close != null:
		var csb := StyleBoxFlat.new()
		csb.bg_color = Tokens.surface_raised()
		csb.border_color = Tokens.c("border_strong")
		csb.set_border_width_all(Tokens.BORDER_W)
		csb.set_corner_radius_all(Tokens.TOAST_CLOSE)
		csb.set_content_margin_all(0)
		csb.anti_aliasing = true
		csb.shadow_color = Tokens.shadow()
		csb.shadow_size = Tokens.SPACE_XS
		var hsb := csb.duplicate() as StyleBoxFlat
		hsb.bg_color = Tokens.surface_hover()
		close.add_theme_stylebox_override("normal", csb)
		close.add_theme_stylebox_override("hover", hsb)
		close.add_theme_stylebox_override("pressed", hsb)
		close.add_theme_stylebox_override("focus", StyleBoxEmpty.new())
		close.queue_redraw()


func _on_toast_input(event: InputEvent, id: int) -> void:
	var mb := event as InputEventMouseButton
	if mb != null and mb.pressed and mb.button_index == MOUSE_BUTTON_LEFT:
		if is_inside_tree():
			get_viewport().set_input_as_handled()
		activate(id)


func _build_panel() -> void:
	_panel = PanelContainer.new()
	_panel.name = "notify_history"
	_panel.visible = false
	_panel.mouse_filter = Control.MOUSE_FILTER_STOP
	_panel.set_anchors_preset(Control.PRESET_RIGHT_WIDE)
	_panel.offset_left = -PANEL_W
	_panel.offset_right = 0
	_panel.offset_top = Tokens.MENU_BAR_H
	_panel.offset_bottom = 0
	_panel.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	var sb := StyleBoxFlat.new()
	sb.bg_color = Tokens.surface_raised()
	sb.border_color = Tokens.border()
	sb.border_width_left = Tokens.BORDER_W
	sb.content_margin_left = Tokens.SPACE_M
	sb.content_margin_right = Tokens.SPACE_M
	sb.content_margin_top = Tokens.SPACE_M
	sb.content_margin_bottom = Tokens.SPACE_M
	_panel.add_theme_stylebox_override("panel", sb)

	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", Tokens.SPACE_S)
	_panel.add_child(col)

	var head := HBoxContainer.new()
	col.add_child(head)
	var title := Label.new()
	title.name = "notify_title"
	title.text = "Notifications"
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	title.add_theme_color_override("font_color", Tokens.text())
	title.add_theme_font_size_override("font_size", Tokens.FONT_L)
	head.add_child(title)
	var clear_btn := Button.new()
	clear_btn.name = "notify_clear"
	clear_btn.text = "Clear"
	clear_btn.pressed.connect(clear)
	head.add_child(clear_btn)

	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	col.add_child(scroll)
	_panel_list = VBoxContainer.new()
	_panel_list.name = "notify_history_list"
	_panel_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_panel_list.add_theme_constant_override("separation", Tokens.SPACE_S)
	scroll.add_child(_panel_list)
	add_child(_panel)


func _notification(what: int) -> void:
	if what == NOTIFICATION_THEME_CHANGED and _panel != null:
		_restyle()


## Re-reads the active palette (Tokens.c) after the desktop switched themes.
func _restyle() -> void:
	var psb := _panel.get_theme_stylebox("panel") as StyleBoxFlat
	if psb != null:
		psb.bg_color = Tokens.surface_raised()
		psb.border_color = Tokens.border()
	var pt := _panel.find_child("notify_title", true, false) as Label
	if pt != null:
		pt.add_theme_color_override("font_color", Tokens.text())
	for toast in _stack.get_children():
		_style_toast(toast as Control)
	_refresh_panel()


## Rebuilds the history list (newest first) while the panel is open.
func _refresh_panel() -> void:
	for c in _panel_list.get_children():
		_panel_list.remove_child(c)
		c.queue_free()
	if not _panel.visible:
		return
	for i in range(_history.size() - 1, -1, -1):
		var h: Dictionary = _history[i]
		var row := HBoxContainer.new()
		row.name = "history_%d" % int(h["id"])
		row.add_theme_constant_override("separation", Tokens.SPACE_S)
		var stripe := ColorRect.new()
		stripe.color = LEVELS[h["level"]]
		stripe.custom_minimum_size.x = Tokens.SPACE_XS
		row.add_child(stripe)
		var col := VBoxContainer.new()
		col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(col)
		var t := Label.new()
		t.text = str(h["title"])
		t.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		t.add_theme_color_override("font_color", Tokens.text())
		col.add_child(t)
		if not str(h["body"]).is_empty():
			var b := Label.new()
			b.text = str(h["body"])
			b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			b.add_theme_color_override("font_color", Tokens.text_dim())
			b.add_theme_font_size_override("font_size", Tokens.FONT_S)
			col.add_child(b)
		_panel_list.add_child(row)
