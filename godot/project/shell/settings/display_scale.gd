extends RefCounted
## ReImagined (Godot shell): display scale for hiDPI screens (docs/reimagined/GODOT_SHELL.md,
## "Settings"). The project stretches canvas items from a 1440x900 base, so the picture always
## renders at the window's real pixel size; this decides how big one logical pixel is.
##
## With settings ui_scale_auto on (default), the effective scale (stretch x content_scale_factor)
## follows the screen like macOS: Retina / Wayland report screen_get_scale() (2.0), Windows
## reports its effective DPI (144 = 150%, 192 = 200%), so one logical pixel is the OS's point.
## The window then shows more desktop on a big monitor instead of blowing the 1440x900 layout up,
## but never less than Tokens.AUTO_MIN_LOGICAL. ui_scale multiplies on top (both modes).
## With ui_scale_auto off the content scale factor is ui_scale, as before.
##   var f := DisplayScale.content_factor(win.size, base, DisplayScale.screen_scale(), auto, ui_scale)

const Tokens := preload("res://shell/theme/tokens.gd")


## The project's base viewport size (display/window/size/viewport_*).
static func base_size() -> Vector2:
	return Vector2(float(ProjectSettings.get_setting("display/window/size/viewport_width", 1440)),
		float(ProjectSettings.get_setting("display/window/size/viewport_height", 900)))


## Env override of the detected screen scale (screenshots, bots, a screen that reports wrongly).
const SCALE_ENV := "UPLINK_SCREEN_SCALE"


## The OS scale of `screen` (-1 = the window's screen): 1.0, 1.25, 1.5, 2.0, ...
## UPLINK_SCREEN_SCALE=<number> overrides it.
static func screen_scale(screen: int = -1) -> float:
	var env := OS.get_environment(SCALE_ENV).strip_edges()
	if env.is_valid_float() and env.to_float() > 0.0:
		return clampf(env.to_float(), 0.5, Tokens.DPI_MAX)
	if DisplayServer.get_name() == "headless":
		return 1.0
	if screen < 0:
		screen = DisplayServer.window_get_current_screen()
	return detect(DisplayServer.screen_get_scale(screen), DisplayServer.screen_get_dpi(screen),
		Vector2(DisplayServer.screen_get_size(screen)), OS.get_name())


## The scale for a screen with this reported scale, DPI, size and OS (pure, for tests).
## macOS / Wayland / mobile report a real scale. Windows reports the effective (scaled) DPI.
## X11 reports a physical DPI that is often wrong, so only clear hiDPI panels count there.
static func detect(reported: float, dpi: int, screen_size: Vector2, os_name: String) -> float:
	if reported > 1.01:
		return snap(reported)
	if os_name == "Windows" and dpi > 0:
		return snap(float(dpi) / Tokens.DPI_BASE)
	var short_side := minf(screen_size.x, screen_size.y)
	if dpi >= 192 and short_side >= 1400.0:
		return 2.0
	if dpi >= 144 and short_side >= 1080.0:
		return 1.5
	return 1.0


static func snap(s: float) -> float:
	return clampf(snappedf(s, Tokens.DPI_SNAP), 1.0, Tokens.DPI_MAX)


## How much canvas_items stretch already scales a window of `win_size` (aspect expand).
static func stretch(win_size: Vector2, base: Vector2) -> float:
	if base.x <= 0.0 or base.y <= 0.0 or win_size.x <= 0.0 or win_size.y <= 0.0:
		return 1.0
	return minf(win_size.x / base.x, win_size.y / base.y)


## The effective scale auto mode aims for: the screen scale, capped so the window still holds
## Tokens.AUTO_MIN_LOGICAL logical pixels.
static func auto_scale(win_size: Vector2, scr: float) -> float:
	if win_size.x <= 0.0 or win_size.y <= 0.0:
		return 1.0
	var cap := minf(win_size.x / Tokens.AUTO_MIN_LOGICAL.x, win_size.y / Tokens.AUTO_MIN_LOGICAL.y)
	return maxf(minf(scr, cap), 0.1)


## Window.content_scale_factor for these inputs.
static func content_factor(win_size: Vector2, base: Vector2, scr: float, auto: bool, ui_scale: float) -> float:
	if not auto:
		return ui_scale
	return auto_scale(win_size, scr) / stretch(win_size, base) * ui_scale


## Whether drawing must snap to device pixels at this effective scale: true between whole
## numbers (1.25, 1.5, 1.75). There canvas_items stretch puts every glyph quad at a fraction of
## a device pixel (logical x 10 = device 12.5), and the linear filter smears the hinted glyph
## over two pixels: text looks soft and its edge columns faint, as if clipped. Snapping each
## vertex to a device pixel keeps glyphs 1:1 with the screen. At whole scales positions already
## land on pixels, so motion keeps its sub-pixel smoothness there.
static func pixel_snap(effective: float) -> bool:
	return absf(effective - roundf(effective)) > 0.01


## Snaps `vp` (the root window, a popup) to device pixels when `effective` needs it.
static func apply_pixel_snap(vp: Viewport, effective: float) -> void:
	if vp == null:
		return
	var on := pixel_snap(effective)
	if vp.snap_2d_vertices_to_pixel != on:
		vp.snap_2d_vertices_to_pixel = on


## Settings for `win` and a settings store: {auto, screen, stretch, factor, effective, logical, window}.
static func info(win: Window, store: RefCounted) -> Dictionary:
	var setting := bool(store.get_value("ui_scale_auto")) if store.has_key("ui_scale_auto") else false
	var auto := setting
	# Headless (tests, CI bots) has no real screen or window size: auto acts as off there, unless
	# UPLINK_SCREEN_SCALE names a scale.
	if DisplayServer.get_name() == "headless" and OS.get_environment(SCALE_ENV).strip_edges() == "":
		auto = false
	var ui := float(store.get_value("ui_scale"))
	var ws := Vector2(win.size) if win != null else base_size()
	var scr := screen_scale()
	var st := stretch(ws, base_size())
	var f := content_factor(ws, base_size(), scr, auto, ui)
	var eff := st * f
	return {"auto": setting, "active": auto, "screen": scr, "stretch": st, "factor": f, "effective": eff,
		"logical": ws / maxf(eff, 0.01), "window": ws,
		"snap": win.snap_2d_vertices_to_pixel if win != null else pixel_snap(eff)}


## Bot lines (`ui settings scale`).
static func lines(d: Dictionary) -> PackedStringArray:
	var lg: Vector2 = d["logical"]
	var ws: Vector2 = d["window"]
	return PackedStringArray([
		"auto=%d" % int(d["auto"]), "auto_active=%d" % int(d["active"]), "screen_scale=%s" % _num(d["screen"]),
		"stretch=%s" % _num(d["stretch"]), "content_scale_factor=%s" % _num(d["factor"]),
		"effective=%s" % _num(d["effective"]), "window=%dx%d" % [roundi(ws.x), roundi(ws.y)],
		"logical=%dx%d" % [roundi(lg.x), roundi(lg.y)], "pixel_snap=%d" % int(d.get("snap", false)),
	])


static func _num(f: float) -> String:
	return str(snappedf(f, 0.01))


## Auto mode on a hiDPI screen: grows a still-default-sized window so the base layout keeps its
## physical size (Godot opens it at 1440x900 device pixels, tiny on Retina / 200%), within the
## usable screen rect, centred. Returns true when it resized.
static func fit_window(win: Window, scr: float) -> bool:
	if win == null or scr <= 1.01 or DisplayServer.get_name() == "headless":
		return false
	if win.mode != Window.MODE_WINDOWED or Vector2(win.size) != base_size():
		return false
	var usable := DisplayServer.screen_get_usable_rect(win.current_screen)
	var want := (base_size() * scr).min(Vector2(usable.size) * 0.95)
	win.size = Vector2i(want)
	win.position = usable.position + (usable.size - win.size) / 2
	return true
