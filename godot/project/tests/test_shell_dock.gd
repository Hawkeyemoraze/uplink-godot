# ReImagined (Godot shell): the dock (docs/reimagined/GODOT_SHELL.md, "Dock").
extends GdUnitTestSuite

const Dock := preload("res://shell/dock/dock.gd")
const AppRegistry := preload("res://shell/apps/app_registry.gd")
const Tokens := preload("res://shell/theme/tokens.gd")
const AssetRegistry := preload("res://assets/asset_registry.gd")

var pressed: Array[String] = []


func before_test() -> void:
	pressed.clear()


func _on_pressed(id: String) -> void:
	pressed.append(id)


func _apps() -> Array[Dictionary]:
	var reg := AppRegistry.new()
	reg.load()
	return reg.apps().filter(func(a: Dictionary) -> bool: return bool(a["dock"]))  # settings is not docked


func _dock() -> Control:
	var d: Control = Dock.new()
	auto_free(d)
	d.setup(_apps())
	d.app_pressed.connect(_on_pressed)
	return d


func test_button_per_app_in_order() -> void:
	var d := _dock()
	var apps := _apps()
	assert_int(d.ids().size()).is_equal(apps.size())
	for i in apps.size():
		var id: String = apps[i]["id"]
		assert_str(d.ids()[i]).is_equal(id)
		var b: Button = d.find_child("dock_" + id, true, false)
		assert_object(b).is_not_null()
		assert_str(b.tooltip_text).is_equal(apps[i]["title"])
		assert_object(b.get_theme_color("font_color")).is_equal(Tokens.accent(id))
		assert_object(d.find_child("run_" + id, true, false)).is_not_null()
		assert_object(d.find_child("badge_" + id, true, false)).is_not_null()


func test_non_dock_apps_are_skipped_and_setup_rebuilds() -> void:
	var d := _dock()
	var list: Array[Dictionary] = [{"id": "mail", "title": "Mail", "dock": true},
		{"id": "hidden", "title": "Hidden", "dock": false}]
	d.setup(list)
	assert_int(d.state()["count"]).is_equal(1)
	assert_object(d.find_child("dock_hidden", true, false)).is_null()
	assert_object(d.find_child("dock_monitor", true, false)).is_null()


func test_bot_click_emits_app_pressed() -> void:
	var d := _dock()
	assert_str(d.bot("click mail")).is_equal("ok\n")
	assert_array(pressed).is_equal(["mail"])


func test_real_mouse_click_emits_app_pressed() -> void:
	# A SubViewport of its own: the headless root window has no real size, so its stretch
	# transform would put the click anywhere. Events take the viewport's normal GUI path.
	var vp := SubViewport.new()
	vp.size = Vector2i(1440, 900)
	vp.handle_input_locally = true
	add_child(vp)
	auto_free(vp)
	var d: Control = Dock.new()
	vp.add_child(d)
	d.setup(_apps())
	d.app_pressed.connect(_on_pressed)
	await get_tree().process_frame
	await get_tree().process_frame
	var b: Button = d.get_button("network")
	var pos := b.get_global_rect().get_center()
	var move := InputEventMouseMotion.new()
	move.position = pos
	move.global_position = pos
	vp.push_input(move, true)
	for is_down: bool in [true, false]:
		var ev := InputEventMouseButton.new()
		ev.button_index = MOUSE_BUTTON_LEFT
		ev.pressed = is_down
		ev.button_mask = MOUSE_BUTTON_MASK_LEFT if is_down else 0
		ev.position = pos
		ev.global_position = pos
		vp.push_input(ev, true)
		await get_tree().process_frame
	assert_array(pressed).is_equal(["network"])
	# A press outside every button does nothing.
	pressed.clear()
	for is_down: bool in [true, false]:
		var miss := InputEventMouseButton.new()
		miss.button_index = MOUSE_BUTTON_LEFT
		miss.pressed = is_down
		miss.position = Vector2(4, 4)
		miss.global_position = Vector2(4, 4)
		vp.push_input(miss, true)
	assert_array(pressed).is_empty()


func test_running_and_focused_markers() -> void:
	var d := _dock()
	var run: ColorRect = d.find_child("run_mail", true, false)
	assert_float(run.self_modulate.a).is_equal(0.0)
	d.set_running("mail", true)
	assert_float(run.self_modulate.a).is_equal(1.0)
	assert_object(run.color).is_equal(Tokens.DOCK_DOT)
	var size := run.custom_minimum_size
	assert_float(size.x).is_equal(size.y)          # a small round dot
	d.set_focused("mail")
	assert_object(run.custom_minimum_size).is_equal(size)   # focused: same dot, only brighter
	assert_bool(run.color.a > Tokens.DOCK_DOT.a).is_true()
	d.set_focused("tools")
	assert_object(run.color).is_equal(Tokens.DOCK_DOT)
	d.set_running("mail", false)
	assert_float(run.self_modulate.a).is_equal(0.0)
	d.set_focused("nope")
	assert_str(d.focused()).is_equal("")


func test_badges() -> void:
	var d := _dock()
	var badge: Label = d.find_child("badge_mail", true, false)
	assert_bool(badge.visible).is_false()
	d.set_badge("mail", 3)
	assert_bool(badge.visible).is_true()
	assert_str(badge.text).is_equal("3")
	d.set_badge("mail", 99)
	assert_str(badge.text).is_equal("99")
	d.set_badge("mail", 100)
	assert_str(badge.text).is_equal("99+")
	assert_int(d.badge("mail")).is_equal(100)
	d.set_badge("mail", 0)
	assert_bool(badge.visible).is_false()


func test_state() -> void:
	var d := _dock()
	d.set_running("mail", true)
	d.set_running("tools", true)
	d.set_focused("tools")
	d.set_badge("missions", 2)
	var st: Dictionary = d.state()
	assert_int(st["count"]).is_equal(16)
	assert_array(Array(st["running"])).is_equal(["tools", "mail"])
	assert_str(st["focused"]).is_equal("tools")
	assert_int(st["badges"]["missions"]).is_equal(2)


func test_bot_formats() -> void:
	var d := _dock()
	d.set_running("mail", true)
	d.set_focused("mail")
	assert_str(d.bot("badge mail 120")).is_equal("ok\n")
	var lines: PackedStringArray = d.bot("list").split("\n", false)
	assert_int(lines.size()).is_equal(16)
	assert_str(lines[0]).is_equal("monitor|0|0|0|Monitor")
	assert_str(lines[4]).is_equal("mail|1|1|120|Mail")
	assert_str(lines[15]).is_equal("hardware|0|0|0|Hardware (3D)")
	assert_str(d.bot("state")).is_equal(
		"count=16
running=mail
focused=mail
icons=0
magnify=1
hover=-
bouncing=
")
	assert_str((d.find_child("badge_mail", true, false) as Label).text).is_equal("99+")


func test_bot_errors() -> void:
	var d := _dock()
	assert_str(d.bot("click")).starts_with("error: ")
	assert_str(d.bot("click nope")).is_equal("error: no dock app 'nope'\n")
	assert_str(d.bot("badge mail")).starts_with("error: ")
	assert_str(d.bot("badge nope 1")).is_equal("error: no dock app 'nope'\n")
	assert_str(d.bot("badge mail lots")).starts_with("error: ")
	assert_str(d.bot("wobble")).is_equal("error: unknown dock command 'wobble'\n")
	assert_str(d.bot("hover")).starts_with("error: ")
	assert_str(d.bot("hover nope")).is_equal("error: no dock app 'nope'\n")
	assert_str(d.bot("bounce")).starts_with("error: ")
	assert_str(d.bot("bounce nope")).is_equal("error: no dock app 'nope'\n")
	assert_array(pressed).is_empty()


# ---- macOS-style look: separator, magnification, bubble, bounce, badge pop -----------

func _icon_dock() -> Control:
	var assets := AssetRegistry.new()
	assets.load()
	var d: Control = Dock.new()
	auto_free(d)
	d.setup(_apps(), assets.load_icon)
	d.auto_advance = false
	return d


func after_test() -> void:
	Tokens.reduce_motion = false


func test_separator_before_builtin_apps() -> void:
	var d := _dock()
	assert_bool(d.has_separator()).is_true()
	var sep: Control = d.find_child("dock_sep", true, false)
	assert_object(sep).is_not_null()
	var box: Node = d.find_child("dock_box", false, false)
	# Right before the first built-in app (classic), after the last game app (market).
	assert_str(d.ids()[d.separator_index()]).is_equal("classic")
	assert_int(sep.get_index()).is_equal(box.get_node("slot_classic").get_index() - 1)
	# No built-in apps: no separator.
	d.setup([{"id": "mail", "title": "Mail", "dock": true}] as Array[Dictionary])
	assert_bool(d.has_separator()).is_false()
	assert_int(d.separator_index()).is_equal(-1)


func test_magnification_peaks_at_hover_and_falls_off_symmetrically() -> void:
	var d := _icon_dock()
	for id in d.ids():
		assert_float(d.icon_scale(id)).is_equal(1.0)
	d.set_hover_x(d.rest_center_x("mail"))
	assert_str(d.hovered()).is_equal("mail")
	assert_float(d.icon_scale("mail")).is_equal_approx(Tokens.DOCK_MAGNIFY_MAX, 0.0001)
	# tools (3) and missions (5) sit one pitch either side of mail (4); connection/browser two.
	assert_float(d.icon_scale("tools")).is_equal_approx(d.icon_scale("missions"), 0.0001)
	assert_float(d.icon_scale("connection")).is_equal_approx(d.icon_scale("browser"), 0.0001)
	assert_bool(d.icon_scale("tools") < d.icon_scale("mail")).is_true()
	assert_bool(d.icon_scale("connection") < d.icon_scale("tools")).is_true()
	assert_bool(d.icon_scale("tools") > 1.0).is_true()
	assert_float(d.icon_scale("hardware")).is_equal(1.0)   # far away
	# Between two icons both are equally big and below the peak.
	var mid: float = (d.rest_center_x("mail") + d.rest_center_x("missions")) * 0.5
	d.set_hover_x(mid)
	assert_float(d.icon_scale("mail")).is_equal_approx(d.icon_scale("missions"), 0.0001)
	assert_bool(d.icon_scale("mail") < Tokens.DOCK_MAGNIFY_MAX).is_true()
	d.clear_hover()
	for id in d.ids():
		assert_float(d.icon_scale(id)).is_equal(1.0)


func test_shown_scale_eases_and_settles() -> void:
	var d := _icon_dock()
	d.hover_app("network")
	assert_float(d.shown_scale("network")).is_equal(1.0)    # not yet drawn bigger
	d.advance(0.05)
	var mid: float = d.shown_scale("network")
	assert_bool(mid > 1.0 and mid < Tokens.DOCK_MAGNIFY_MAX).is_true()
	d.advance(2.0)
	assert_float(d.shown_scale("network")).is_equal_approx(Tokens.DOCK_MAGNIFY_MAX, 0.0001)
	assert_bool(d.is_settled()).is_true()
	var art: TextureRect = d.find_child("art_network", true, false)
	assert_float(art.scale.x).is_equal_approx(Tokens.DOCK_MAGNIFY_MAX, 0.0001)
	# Neighbours make room: the hovered slot is wider.
	assert_float((d.find_child("slot_network", true, false) as Control).custom_minimum_size.x) \
		.is_equal_approx(Tokens.DOCK_TILE * Tokens.DOCK_MAGNIFY_MAX, 0.01)


func test_magnify_off_keeps_every_icon_at_one() -> void:
	var d := _icon_dock()
	d.magnify = false
	d.hover_app("mail")
	for id in d.ids():
		assert_float(d.icon_scale(id)).is_equal(1.0)
	assert_str(d.bubble_text()).is_equal("Mail")    # the label still shows
	d.magnify = true
	assert_float(d.icon_scale("mail")).is_equal_approx(Tokens.DOCK_MAGNIFY_MAX, 0.0001)


func test_reduce_motion_scales_instantly_and_skips_bounce() -> void:
	var d := _icon_dock()
	Tokens.reduce_motion = true
	d.hover_app("mail")
	assert_float(d.shown_scale("mail")).is_equal_approx(Tokens.DOCK_MAGNIFY_MAX, 0.0001)
	assert_bool(d.bounce("mail")).is_true()
	assert_bool(d.is_bouncing("mail")).is_false()
	assert_float(d.bounce_offset("mail")).is_equal(0.0)
	d.set_running("mail", true)
	assert_bool(d.is_running("mail")).is_true()
	d.set_badge("mail", 2)
	assert_bool(d.is_settled()).is_true()


func test_bounce_runs_and_settles() -> void:
	var d := _icon_dock()
	assert_bool(d.bounce("nope")).is_false()
	assert_bool(d.bounce("tools")).is_true()
	assert_bool(d.is_bouncing("tools")).is_true()
	assert_array(Array(d.state()["bouncing"])).is_equal(["tools"])
	d.advance(Tokens.DOCK_BOUNCE_TIME / (2.0 * Tokens.DOCK_BOUNCES))   # top of the first bounce
	assert_bool(d.bounce_offset("tools") < -Tokens.DOCK_BOUNCE_HEIGHT * 0.5).is_true()
	var art: TextureRect = d.find_child("art_tools", true, false)
	assert_float(art.position.y).is_equal_approx(d.bounce_offset("tools"), 0.001)
	d.advance(Tokens.DOCK_BOUNCE_TIME)
	assert_bool(d.is_bouncing("tools")).is_false()
	assert_float(art.position.y).is_equal(0.0)
	assert_bool(d.is_settled()).is_true()
	assert_str(d.bot("bounce mail")).is_equal("bouncing=1\n")


func test_label_bubble_shows_hovered_title() -> void:
	var d := _icon_dock()
	var bubble: Control = d.find_child("dock_label", false, false)
	assert_object(bubble).is_not_null()
	assert_bool(bubble.visible).is_false()
	d.hover_app("hardware")
	assert_bool(bubble.visible).is_true()
	assert_str((d.find_child("dock_label_text", true, false) as Label).text).is_equal("Hardware (3D)")
	assert_str(d.bubble_text()).is_equal("Hardware (3D)")
	d.clear_hover()
	assert_bool(bubble.visible).is_false()
	assert_str(d.bubble_text()).is_equal("")
	# The native tooltip is replaced by the bubble, but the accessible name stays the title.
	var b: Button = d.get_button("mail")
	assert_str(b.tooltip_text).is_equal("Mail")
	assert_str(b.get_tooltip(Vector2(4, 4))).is_equal("")


func test_badge_pops_and_follows_the_icon() -> void:
	var d := _icon_dock()
	var badge: Label = d.find_child("badge_mail", true, false)
	d.set_badge("mail", 3)
	assert_bool(badge.scale.x < 1.0).is_true()     # starts small
	d.advance(Tokens.DOCK_BADGE_POP * 0.5)
	assert_bool(badge.scale.x > 1.0).is_true()     # overshoots
	d.advance(Tokens.DOCK_BADGE_POP)
	assert_float(badge.scale.x).is_equal(1.0)
	var rest_y := badge.position.y
	d.hover_app("mail")
	d.advance(2.0)
	assert_bool(badge.position.y < rest_y).is_true()  # rides up with the magnified icon
	# Lowering the count does not pop.
	d.set_badge("mail", 1)
	assert_float(badge.scale.x).is_equal(1.0)


func test_button_global_center_and_rest_positions() -> void:
	var d := _icon_dock()
	assert_object(d.button_global_center("nope")).is_equal(Vector2.ZERO)
	assert_bool(is_nan(d.rest_center_x("nope"))).is_true()
	var xs: Array[float] = []
	for id in d.ids():
		xs.append(d.rest_center_x(id))
	for i in range(1, xs.size()):
		assert_bool(xs[i] > xs[i - 1]).is_true()
	assert_float(xs[1] - xs[0]).is_equal_approx(float(Tokens.DOCK_TILE + Tokens.DOCK_GAP), 0.001)


func test_bot_hover_scales_bounce() -> void:
	var d := _icon_dock()
	var r: String = d.bot("hover mail")
	assert_str(r).starts_with("hover=mail\nx=")
	assert_str(r).ends_with("label=Mail\n")
	var lines: PackedStringArray = d.bot("scales").split("\n", false)
	assert_int(lines.size()).is_equal(d.ids().size())
	assert_str(lines[4]).is_equal("mail|1.50")
	assert_str(lines[0]).is_equal("monitor|1.00")
	assert_str(d.bot("state")).ends_with("magnify=1\nhover=mail\nbouncing=\n")
	assert_str(d.bot("hover %.1f" % d.rest_center_x("tools"))).starts_with("hover=tools\n")
	assert_str(d.bot("hover off")).is_equal("hover=-\nx=-\nlabel=\n")
	assert_str(d.bot("scales")).contains("mail|1.00\n")
	# The list format does not change.
	assert_str(d.bot("list").split("\n", false)[4]).is_equal("mail|0|0|0|Mail")


func test_keyboard_mode_shows_bubble_for_focused_icon() -> void:
	var d := _icon_dock()
	add_child(d)
	var first: String = d.focus_keyboard()
	assert_str(first).is_equal(d.ids()[0])
	assert_str(d.keyboard_focus()).is_equal(first)
	assert_str(d.bubble_text()).is_equal("Monitor")
	# Keyboard focus does not magnify (only the pointer does); scales stay deterministic.
	assert_float(d.icon_scale(first)).is_equal(1.0)
	d.get_button(first).release_focus()
	await get_tree().process_frame
	assert_str(d.keyboard_focus()).is_equal("")
	assert_str(d.bubble_text()).is_equal("")


# ---- dock feel (polish-dock) -----------------------------------------------------------

func test_launch_bounce_is_decaying_hops() -> void:
	# Sample the launch bounce: DOCK_BOUNCES hops, each lower than the one before, back on the
	# shelf at the end.
	var peaks: Array[float] = []
	var cur := 0.0
	var rising := true
	var prev := 0.0
	var steps := 900
	for i in steps + 1:
		var h: float = Dock.launch_hop(Tokens.DOCK_BOUNCE_TIME * i / steps)
		if rising and h < prev:
			peaks.append(prev)
			rising = false
		elif not rising and h > prev:
			rising = true
		prev = h
		cur = h
	assert_int(peaks.size()).is_equal(Tokens.DOCK_BOUNCES)
	assert_float(peaks[0]).is_equal_approx(1.0, 0.01)
	for k in range(1, peaks.size()):
		assert_bool(peaks[k] < peaks[k - 1]).is_true()
		assert_float(peaks[k]).is_equal_approx(pow(Tokens.DOCK_BOUNCE_DECAY, k), 0.01)
	assert_float(cur).is_equal_approx(0.0, 0.001)


func test_attention_bounce_until_focused() -> void:
	var d := _icon_dock()
	assert_bool(d.attention("nope")).is_false()
	assert_bool(d.attention("mail")).is_true()
	assert_bool(d.wants_attention("mail")).is_true()
	assert_array(Array(d.state()["attention"])).is_equal(["mail"])
	d.advance(Tokens.DOCK_ATTENTION_HOP * 0.5)
	assert_float(d.bounce_offset("mail")).is_equal_approx(-Tokens.DOCK_ATTENTION_HEIGHT, 0.5)
	d.advance(Tokens.DOCK_ATTENTION_HOP * 0.5)
	assert_float(d.bounce_offset("mail")).is_equal(0.0)   # resting between hops
	d.advance(Tokens.DOCK_ATTENTION_PERIOD - Tokens.DOCK_ATTENTION_HOP * 0.5)
	assert_bool(d.bounce_offset("mail") < 0.0).is_true()  # critical: hops again
	assert_bool(d.is_settled()).is_false()
	d.set_focused("mail")                                 # answered
	assert_bool(d.wants_attention("mail")).is_false()
	assert_float(d.bounce_offset("mail")).is_equal(0.0)
	# Informational: one hop, then done.
	d.attention("tools", true, false)
	d.advance(Tokens.DOCK_ATTENTION_HOP * 0.5)
	assert_bool(d.bounce_offset("tools") < 0.0).is_true()
	d.advance(Tokens.DOCK_ATTENTION_HOP)
	assert_bool(d.wants_attention("tools")).is_false()
	# Clicking answers too.
	d.attention("mail")
	d.bot("click mail")
	assert_bool(d.wants_attention("mail")).is_false()


func test_bot_attention() -> void:
	var d := _icon_dock()
	assert_str(d.bot("attention mail")).is_equal("attention=1\n")
	assert_str(d.bot("attention")).is_equal("attention=mail\n")
	assert_str(d.bot("attention mail off")).is_equal("attention=0\n")
	assert_str(d.bot("attention tools once")).is_equal("attention=1\n")
	assert_str(d.bot("attention")).is_equal("attention=tools\n")
	assert_str(d.bot("attention nope")).starts_with("error: ")
	assert_str(d.bot("attention mail loud")).starts_with("error: ")
	assert_str(d.bot("settle")).is_equal("settled=1\n")
	assert_str(d.bot("attention")).is_equal("attention=\n")


func test_reduce_motion_attention_records_without_moving() -> void:
	var d := _icon_dock()
	Tokens.reduce_motion = true
	d.attention("mail")
	assert_bool(d.wants_attention("mail")).is_true()
	d.advance(Tokens.DOCK_ATTENTION_HOP * 0.5)
	assert_float(d.bounce_offset("mail")).is_equal(0.0)
	assert_bool(d.is_settled()).is_true()
	d.attention("tools", true, false)                     # a one-off hop is just skipped
	assert_bool(d.wants_attention("tools")).is_false()


func test_running_dot_fades_and_scales_in_and_out() -> void:
	var d := _icon_dock()
	var run: ColorRect = d.find_child("run_mail", true, false)
	var mat := run.material as ShaderMaterial
	assert_float(d.dot_shown("mail")).is_equal(0.0)
	d.set_running("mail", true)
	assert_float(run.self_modulate.a).is_equal(1.0)       # the logical marker flips at once
	assert_float(float(mat.get_shader_parameter("vis"))).is_equal(0.0)
	d.advance(Tokens.DOCK_DOT_FADE * 0.5)
	assert_float(d.dot_shown("mail")).is_between(0.3, 0.7)
	assert_bool(run.scale.x < 1.0).is_true()
	d.advance(Tokens.DOCK_DOT_FADE)
	assert_float(float(mat.get_shader_parameter("vis"))).is_equal(1.0)
	assert_float(run.scale.x).is_equal(1.0)
	d.set_running("mail", false)
	assert_float(run.self_modulate.a).is_equal(0.0)
	d.advance(Tokens.DOCK_DOT_FADE * 0.5)
	assert_float(float(mat.get_shader_parameter("vis"))).is_greater(0.0)   # still fading out
	d.advance(Tokens.DOCK_DOT_FADE)
	assert_float(float(mat.get_shader_parameter("vis"))).is_equal(0.0)
	assert_bool(d.is_settled()).is_true()


func test_label_fades_in_after_delay_and_rides_the_icon() -> void:
	var d := _icon_dock()
	add_child(d)
	await get_tree().process_frame
	d.hover_app("mail")
	assert_str(d.bubble_text()).is_equal("Mail")
	assert_float(d.bubble_alpha()).is_equal(0.0)          # waits for the delay
	d.advance(Tokens.DOCK_LABEL_DELAY * 0.5)
	assert_float(d.bubble_alpha()).is_equal(0.0)
	d.advance(Tokens.DOCK_LABEL_DELAY * 0.5 + Tokens.DOCK_LABEL_FADE * 0.5)
	assert_float(d.bubble_alpha()).is_between(0.2, 0.8)
	d.advance(Tokens.DOCK_LABEL_FADE)
	assert_float(d.bubble_alpha()).is_equal(1.0)
	d.hover_app("tools")                                  # a neighbour: stays shown
	d.advance(0.0)
	assert_float(d.bubble_alpha()).is_equal(1.0)
	d.advance(1.0)
	# Above the magnified icon, leaving room for the arrow.
	var bubble: Control = d.find_child("dock_label", false, false)
	var b: Button = d.get_button("tools")
	var icon_top: float = b.get_global_rect().position.y + Tokens.DOCK_TILE * (1.0 - d.shown_scale("tools"))
	assert_float(bubble.get_global_rect().end.y).is_less_equal(icon_top - Tokens.DOCK_LABEL_ARROW)
	d.clear_hover()
	assert_float(d.bubble_alpha()).is_equal(0.0)
	d.hover_app("mail")
	assert_float(d.bubble_alpha()).is_equal(0.0)          # the delay starts again


func test_bubble_follows_the_palette() -> void:
	var d := _icon_dock()
	add_child(d)
	var sb := (d.find_child("dock_label", false, false) as Control).get_theme_stylebox("panel") as StyleBoxFlat
	assert_object(sb.bg_color).is_equal(Tokens.surface_raised())
	Tokens.set_theme("dark")
	d.notification(Control.NOTIFICATION_THEME_CHANGED)
	assert_object(sb.bg_color).is_equal(Tokens.surface_raised())
	assert_object((d.find_child("dock_label_text", true, false) as Label).get_theme_color("font_color")).is_equal(Tokens.text())
	Tokens.set_theme(Tokens.DEFAULT_THEME)
