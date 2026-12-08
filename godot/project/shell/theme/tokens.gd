extends RefCounted
## ReImagined (Godot shell): design tokens, the one place for colours, sizes and timings.
## docs/reimagined/GODOT_SHELL.md ("Theme"). Use `const Tokens := preload("res://shell/theme/tokens.gd")`
## and read the constants; never hard-code a colour or size in a shell component.
##
## Three palettes: "light" (default, macOS-like translucent white), "dark" and "high_contrast".
## The desktop picks one from settings (`Tokens.set_theme(name)`) before it rebuilds the Theme.
## Components that draw or override colours read the ACTIVE palette, never a fixed one:
##   Tokens.c("surface")  /  Tokens.surface(), Tokens.text(), Tokens.focus(), ...
##   Tokens.palette()     # the whole active palette {key: Color}; keys in PALETTE_KEYS
## and refresh on NOTIFICATION_THEME_CHANGED (the desktop sets a new Theme after every switch).
## The old upper-case colour names (SURFACE, TEXT, FOCUS, ...) still compile: they are the
## dark palette's values.

# ---- palettes ------------------------------------------------------------------------
const THEMES: PackedStringArray = ["light", "dark", "high_contrast"]
const DEFAULT_THEME := "light"

## Keys every palette has (palette()[key] is always a Color).
const PALETTE_KEYS: PackedStringArray = [
	"bg_top", "bg_bottom", "surface", "surface_raised", "surface_hover", "surface_pressed",
	"field", "glass_tint", "window", "titlebar", "toolbar", "menu_bar", "dock",
	"text", "text_dim", "text_disabled", "text_inverse", "border", "border_strong", "highlight",
	"focus", "focus_glow", "selection", "selection_idle", "scrim", "shadow",
	"info", "success", "warning", "danger", "close", "minimise", "zoom",
	"wall_base", "wall_a", "wall_b", "wall_c", "wall_d",
]

# Light (default): translucent white glass, hairline borders, near-black text, blue focus.
const LIGHT_BG_TOP := Color("#dfe9fb")
const LIGHT_BG_BOTTOM := Color("#f6dfe9")
const LIGHT_SURFACE := Color(1, 1, 1, 0.72)             # panels, dock, toasts
const LIGHT_SURFACE_RAISED := Color(1, 1, 1, 0.94)      # buttons, tooltips, popups
const LIGHT_SURFACE_HOVER := Color(0.94, 0.94, 0.96, 0.96)
const LIGHT_SURFACE_PRESSED := Color(0.86, 0.86, 0.89, 0.96)
const LIGHT_FIELD := Color(1, 1, 1, 0.98)               # text fields
const LIGHT_GLASS_TINT := Color(0.98, 0.98, 0.99, 0.70)
const LIGHT_WINDOW := Color(0.985, 0.985, 0.99, 0.86)   # window body
const LIGHT_TITLEBAR := Color(0.95, 0.95, 0.965, 0.82)
const LIGHT_TOOLBAR := Color(0.965, 0.965, 0.975, 0.80)
const LIGHT_MENU_BAR := Color(1, 1, 1, 0.58)
const LIGHT_DOCK := Color(1, 1, 1, 0.42)
const LIGHT_TEXT := Color("#1d1d1f")
const LIGHT_TEXT_DIM := Color("#6e6e73")
const LIGHT_TEXT_DISABLED := Color(0.11, 0.11, 0.12, 0.32)
const LIGHT_TEXT_INVERSE := Color("#ffffff")
const LIGHT_BORDER := Color(0, 0, 0, 0.10)
const LIGHT_BORDER_STRONG := Color(0, 0, 0, 0.18)
const LIGHT_HIGHLIGHT := Color(1, 1, 1, 0.85)           # inner top highlight of glass and buttons
const LIGHT_FOCUS := Color("#0a7aff")
const LIGHT_FOCUS_GLOW := Color(0.04, 0.48, 1.0, 0.30)
const LIGHT_SELECTION := Color(0.04, 0.48, 1.0, 0.20)
const LIGHT_SELECTION_IDLE := Color("#5b8fd6")   # selected row in an unfocused list: carries white text
const LIGHT_SCRIM := Color(0, 0, 0, 0.16)
const LIGHT_SHADOW := Color(0.05, 0.05, 0.12, 0.22)
const LIGHT_INFO := Color("#0a7aff")
const LIGHT_SUCCESS := Color("#1f9d48")
const LIGHT_WARNING := Color("#d77a00")
const LIGHT_DANGER := Color("#e5352b")
const LIGHT_WALL_BASE := Color("#eef2fb")
const LIGHT_WALL_A := Color("#5aa2ff")
const LIGHT_WALL_B := Color("#a985ff")
const LIGHT_WALL_C := Color("#ff8fb8")
const LIGHT_WALL_D := Color("#ffc977")

# Dark: the legacy names. Smoky graphite glass, light text.
const BG_TOP := Color("#14122b")
const BG_BOTTOM := Color("#2a1638")
const SURFACE := Color(0.12, 0.12, 0.14, 0.72)          # dock, menu bar, toasts
const SURFACE_RAISED := Color(0.25, 0.25, 0.28, 0.92)   # buttons, title bars, tooltips
const SURFACE_HOVER := Color(0.31, 0.31, 0.34, 0.94)    # hovered buttons and rows
const SURFACE_PRESSED := Color(0.17, 0.17, 0.19, 0.94)  # pressed buttons
const FIELD := Color(0.09, 0.09, 0.1, 0.85)             # text fields
const GLASS_TINT := Color(0.11, 0.11, 0.13, 0.66)
const WINDOW := Color(0.13, 0.13, 0.15, 0.86)
const TITLEBAR := Color(0.18, 0.18, 0.2, 0.84)
const TOOLBAR := Color(0.16, 0.16, 0.18, 0.82)
const MENU_BAR := Color(0.08, 0.08, 0.1, 0.52)
const DOCK := Color(0.16, 0.16, 0.18, 0.46)
const TEXT := Color("#f5f5f7")
const TEXT_DIM := Color("#a1a1a8")
const TEXT_DISABLED := Color(0.96, 0.96, 0.97, 0.32)
const TEXT_INVERSE := Color("#1d1d1f")
const BORDER := Color(1, 1, 1, 0.12)
const BORDER_STRONG := Color(1, 1, 1, 0.22)
const HIGHLIGHT := Color(1, 1, 1, 0.10)
const FOCUS := Color("#2b8cff")
const FOCUS_GLOW := Color(0.17, 0.55, 1.0, 0.38)
const SELECTION := Color(0.17, 0.55, 1.0, 0.36)          # text selection
const SELECTION_IDLE := Color("#35598a")                 # selected row in an unfocused list (opaque, white text)
const SCRIM := Color(0, 0, 0, 0.42)                      # drop shadows
const SHADOW_COLOR := Color(0, 0, 0, 0.5)
const WALL_BASE := Color("#0e0c22")
const WALL_A := Color("#3b46ff")
const WALL_B := Color("#b02a8c")
const WALL_C := Color("#0d86b8")
const WALL_D := Color("#ff6b3d")

# Status colours (notifications, badges); the dark values, also used by high contrast.
const INFO := Color("#2b8cff")
const SUCCESS := Color("#32d16a")
const WARNING := Color("#ffa31a")
const DANGER := Color("#ff4f45")

# Window controls (the coloured title-bar dots), same in every palette.
const WIN_CLOSE := Color("#ff5f57")
const WIN_MINIMISE := Color("#febc2e")
const WIN_ZOOM := Color("#2ac840")

# One vivid accent per app, by app id (dock order). Unknown ids use ACCENT_DEFAULT.
# tools/art/zephyr_icons.py reads these two (keep the Color("#rrggbb") form).
const ACCENTS := {
	"monitor": Color("#2f86ff"), "network": Color("#2fc463"), "connection": Color("#ff9a1f"),
	"tools": Color("#a55eea"), "mail": Color("#ff4d4f"), "missions": Color("#ffc928"),
	"browser": Color("#1fc0e6"), "gateway": Color("#6c63ff"), "market": Color("#ff4f8b"),
	"finance": Color("#e0a526"), "status": Color("#00a3a3"), "analyser": Color("#ff6b3d"), "irc": Color("#c86dd7"),
	"tracetracker": Color("#e8335f"),
}
const ACCENT_DEFAULT := Color("#8e8e99")

# High-contrast palette (settings theme "high_contrast"): opaque surfaces, brighter borders and
# text, a stronger focus ring. Keys it lacks come from the dark palette.
const HC_SURFACE := Color("#05080d")
const HC_SURFACE_RAISED := Color("#111b2a")
const HC_SURFACE_HOVER := Color("#1f3048")
const HC_SURFACE_PRESSED := Color("#000000")
const HC_GLASS_TINT := Color("#05080d")
const HC_TEXT := Color("#ffffff")
const HC_TEXT_DIM := Color("#dbe9f7")
const HC_TEXT_DISABLED := Color("#a3b3c4")
const HC_BORDER := Color("#d0e4f8")
const HC_FOCUS := Color("#ffd54f")
const HC_SELECTION := Color("#1f5f94")
const HC_SCRIM := Color(0, 0, 0, 0.6)

const LIGHT := {
	"bg_top": LIGHT_BG_TOP, "bg_bottom": LIGHT_BG_BOTTOM, "surface": LIGHT_SURFACE,
	"surface_raised": LIGHT_SURFACE_RAISED, "surface_hover": LIGHT_SURFACE_HOVER,
	"surface_pressed": LIGHT_SURFACE_PRESSED, "field": LIGHT_FIELD, "glass_tint": LIGHT_GLASS_TINT,
	"window": LIGHT_WINDOW, "titlebar": LIGHT_TITLEBAR, "toolbar": LIGHT_TOOLBAR,
	"menu_bar": LIGHT_MENU_BAR, "dock": LIGHT_DOCK, "text": LIGHT_TEXT, "text_dim": LIGHT_TEXT_DIM,
	"text_disabled": LIGHT_TEXT_DISABLED, "text_inverse": LIGHT_TEXT_INVERSE, "border": LIGHT_BORDER,
	"border_strong": LIGHT_BORDER_STRONG, "highlight": LIGHT_HIGHLIGHT, "focus": LIGHT_FOCUS,
	"focus_glow": LIGHT_FOCUS_GLOW, "selection": LIGHT_SELECTION, "selection_idle": LIGHT_SELECTION_IDLE, "scrim": LIGHT_SCRIM,
	"shadow": LIGHT_SHADOW, "info": LIGHT_INFO, "success": LIGHT_SUCCESS, "warning": LIGHT_WARNING,
	"danger": LIGHT_DANGER, "close": WIN_CLOSE, "minimise": WIN_MINIMISE, "zoom": WIN_ZOOM,
	"wall_base": LIGHT_WALL_BASE, "wall_a": LIGHT_WALL_A, "wall_b": LIGHT_WALL_B,
	"wall_c": LIGHT_WALL_C, "wall_d": LIGHT_WALL_D,
}
const DARK := {
	"bg_top": BG_TOP, "bg_bottom": BG_BOTTOM, "surface": SURFACE, "surface_raised": SURFACE_RAISED,
	"surface_hover": SURFACE_HOVER, "surface_pressed": SURFACE_PRESSED, "field": FIELD,
	"glass_tint": GLASS_TINT, "window": WINDOW, "titlebar": TITLEBAR, "toolbar": TOOLBAR,
	"menu_bar": MENU_BAR, "dock": DOCK, "text": TEXT, "text_dim": TEXT_DIM,
	"text_disabled": TEXT_DISABLED, "text_inverse": TEXT_INVERSE, "border": BORDER,
	"border_strong": BORDER_STRONG, "highlight": HIGHLIGHT, "focus": FOCUS, "focus_glow": FOCUS_GLOW,
	"selection": SELECTION, "selection_idle": SELECTION_IDLE, "scrim": SCRIM, "shadow": SHADOW_COLOR, "info": INFO, "success": SUCCESS,
	"warning": WARNING, "danger": DANGER, "close": WIN_CLOSE, "minimise": WIN_MINIMISE,
	"zoom": WIN_ZOOM, "wall_base": WALL_BASE, "wall_a": WALL_A, "wall_b": WALL_B, "wall_c": WALL_C,
	"wall_d": WALL_D,
}
const HC := {
	"surface": HC_SURFACE, "surface_raised": HC_SURFACE_RAISED, "surface_hover": HC_SURFACE_HOVER,
	"surface_pressed": HC_SURFACE_PRESSED, "field": HC_SURFACE_PRESSED, "glass_tint": HC_GLASS_TINT,
	"window": HC_SURFACE, "titlebar": HC_SURFACE_RAISED, "toolbar": HC_SURFACE_RAISED,
	"menu_bar": HC_SURFACE, "dock": HC_SURFACE, "text": HC_TEXT, "text_dim": HC_TEXT_DIM,
	"text_disabled": HC_TEXT_DISABLED, "text_inverse": HC_SURFACE_PRESSED, "border": HC_BORDER,
	"border_strong": HC_BORDER, "highlight": HC_SURFACE_HOVER, "focus": HC_FOCUS,
	"focus_glow": HC_FOCUS, "selection": HC_SELECTION, "selection_idle": HC_SELECTION, "scrim": HC_SCRIM, "shadow": HC_SCRIM,
}

# ---- size (pixels at 1440x900; the project stretches canvas items) -------------------
const SPACE_XS := 4
const SPACE_S := 8
const SPACE_M := 12
const SPACE_L := 16
const SPACE_XL := 24
const RADIUS_S := 6          # chips, badges, small rows
const RADIUS_M := 10         # panels, cards, toasts
const RADIUS_L := 18         # dock
const RADIUS_CONTROL := 8    # buttons, fields, option buttons
const RADIUS_WINDOW := 12    # windows
const RADIUS_PILL := 999     # fully rounded ends (StyleBoxFlat clamps to half the height)
const BORDER_W := 1
const SHADOW := 14           # popups, toasts
const SHADOW_WINDOW := 30    # focused window shadow size
const SHADOW_OFFSET := 6     # downwards shadow offset
const FOCUS_W := 3           # focus ring (a soft glow outside the control)
const HC_FOCUS_W := 3
const SCROLLBAR_W := 8

const FONT_S := 12
const FONT_M := 14
const FONT_L := 18
const FONT_XL := 26
const FONT_FAMILIES: PackedStringArray = ["Inter", "SF Pro Text", "Segoe UI", "Helvetica Neue",
	"Noto Sans", "Arial", "DejaVu Sans"]
const FONT_WEIGHT := 400
const FONT_WEIGHT_BOLD := 650

const MENU_BAR_H := 28
const TITLE_BAR_H := 28
const TOOLBAR_H := 38
const CONTROL_H := 26                       # buttons, fields, option buttons (minimum height)
const DOCK_BUTTON := Vector2(64, 40)        # text-only dock button (no icon resolver)
const DOCK_ICON_BUTTON := Vector2(60, 56)   # dock button showing an app icon (title as tooltip)
const DOCK_ICON := 44                       # drawn icon size inside DOCK_ICON_BUTTON
const WINDOW_MIN := Vector2(200, 120)
const RESIZE_GRIP := 6
const GLASS_BLUR := 14.0                    # glass.gdshader radius (px)

# ---- widgets and hiDPI (polish-widgets slice: macOS controls, display scale) -----------
# Per-palette widget colours: Tokens.widget(key) reads the active one (high contrast has its own).
const WIDGET_LIGHT := {
	"button_top": Color("#ffffff"), "button_bottom": Color("#f6f6f8"),
	"button_hover_top": Color("#fbfbfc"), "button_hover_bottom": Color("#efeff2"),
	"button_pressed_top": Color("#e2e2e6"), "button_pressed_bottom": Color("#dcdce1"),
	"button_border": Color(0, 0, 0, 0.13), "button_shadow": Color(0, 0, 0, 0.16),
	"accent_top": Color("#3b95ff"), "accent_bottom": Color("#0a74f5"),
	"accent_hover_top": Color("#4e9fff"), "accent_hover_bottom": Color("#1a7ef7"),
	"accent_pressed_top": Color("#0866d6"), "accent_pressed_bottom": Color("#055fcc"),
	"accent_border": Color(0.0, 0.25, 0.65, 0.35), "accent_rim": Color(1, 1, 1, 0.28),
	"segment_track": Color(0, 0, 0, 0.085), "segment_selected": Color("#ffffff"),
	"segment_hover": Color(0, 0, 0, 0.045), "segment_divider": Color(0, 0, 0, 0.12),
	"switch_off": Color(0, 0, 0, 0.11), "slider_track": Color(0, 0, 0, 0.11),
	"knob": Color("#ffffff"), "knob_border": Color(0, 0, 0, 0.1), "knob_shadow": Color(0, 0, 0, 0.3),
	"check_border": Color(0, 0, 0, 0.24), "check_fill": Color("#ffffff"),
	"scroll_thumb": Color(0, 0, 0, 0.3), "scroll_thumb_hover": Color(0, 0, 0, 0.5),
	"progress_track": Color(0, 0, 0, 0.08), "field_border": Color(0, 0, 0, 0.16),
	"group": Color(1, 1, 1, 0.55), "group_border": Color(0, 0, 0, 0.07), "group_divider": Color(0, 0, 0, 0.07),
	"chevron_bg": Color("#0a7aff"), "chevron": Color("#ffffff"), "tab_pill": Color(0, 0, 0, 0.075),
}
const WIDGET_DARK := {
	"button_top": Color("#6c6c71"), "button_bottom": Color("#5f5f64"),
	"button_hover_top": Color("#77777c"), "button_hover_bottom": Color("#69696e"),
	"button_pressed_top": Color("#505055"), "button_pressed_bottom": Color("#4a4a4f"),
	"button_border": Color(0, 0, 0, 0.35), "button_shadow": Color(0, 0, 0, 0.32),
	"accent_top": Color("#3c98ff"), "accent_bottom": Color("#1979f0"),
	"accent_hover_top": Color("#52a4ff"), "accent_hover_bottom": Color("#2a86f7"),
	"accent_pressed_top": Color("#1468cf"), "accent_pressed_bottom": Color("#0f60c4"),
	"accent_border": Color(0, 0, 0, 0.35), "accent_rim": Color(1, 1, 1, 0.22),
	"segment_track": Color(1, 1, 1, 0.1), "segment_selected": Color("#6b6b70"),
	"segment_hover": Color(1, 1, 1, 0.06), "segment_divider": Color(1, 1, 1, 0.14),
	"switch_off": Color(1, 1, 1, 0.22), "slider_track": Color(1, 1, 1, 0.18),
	"knob": Color("#f2f2f4"), "knob_border": Color(0, 0, 0, 0.2), "knob_shadow": Color(0, 0, 0, 0.45),
	"check_border": Color(1, 1, 1, 0.26), "check_fill": Color(1, 1, 1, 0.08),
	"scroll_thumb": Color(1, 1, 1, 0.3), "scroll_thumb_hover": Color(1, 1, 1, 0.5),
	"progress_track": Color(1, 1, 1, 0.1), "field_border": Color(1, 1, 1, 0.14),
	"group": Color(1, 1, 1, 0.05), "group_border": Color(1, 1, 1, 0.08), "group_divider": Color(1, 1, 1, 0.08),
	"chevron_bg": Color("#2b8cff"), "chevron": Color("#ffffff"), "tab_pill": Color(1, 1, 1, 0.12),
}
const WIDGET_HC := {
	"button_top": Color("#111b2a"), "button_bottom": Color("#111b2a"),
	"button_hover_top": Color("#1f3048"), "button_hover_bottom": Color("#1f3048"),
	"button_pressed_top": Color("#000000"), "button_pressed_bottom": Color("#000000"),
	"button_border": Color("#d0e4f8"), "button_shadow": Color(0, 0, 0, 0.6),
	"accent_top": Color("#ffd54f"), "accent_bottom": Color("#ffd54f"),
	"accent_hover_top": Color("#ffe082"), "accent_hover_bottom": Color("#ffe082"),
	"accent_pressed_top": Color("#c9a227"), "accent_pressed_bottom": Color("#c9a227"),
	"accent_border": Color("#ffffff"), "accent_rim": Color(0, 0, 0, 0),
	"segment_track": Color("#05080d"), "segment_selected": Color("#1f5f94"),
	"segment_hover": Color("#1f3048"), "segment_divider": Color("#d0e4f8"),
	"switch_off": Color("#1f3048"), "slider_track": Color("#1f3048"),
	"knob": Color("#ffffff"), "knob_border": Color("#000000"), "knob_shadow": Color(0, 0, 0, 0.6),
	"check_border": Color("#d0e4f8"), "check_fill": Color("#000000"),
	"scroll_thumb": Color("#d0e4f8"), "scroll_thumb_hover": Color("#ffffff"),
	"progress_track": Color("#1f3048"), "field_border": Color("#d0e4f8"),
	"group": Color("#05080d"), "group_border": Color("#d0e4f8"), "group_divider": Color("#d0e4f8"),
	"chevron_bg": Color("#ffd54f"), "chevron": Color("#000000"), "tab_pill": Color("#1f5f94"),
}
const WIDGET_GRADIENT := true          # buttons drawn as oversampled gradient 9-patches (false = flat)
const BUTTON_SHADOW_Y := 0.5           # button drop shadow offset (px)
const BUTTON_SHADOW_BLUR := 1.5        # button drop shadow softness (px)
const SEGMENT_PAD := 2                 # inset of the selected segment inside the track
const SEGMENT_H := 24                  # segmented control / pill tab height
const SWITCH_SIZE := Vector2(38, 22)   # CheckButton switch (logical px)
const CHECK_SIZE := 16                 # CheckBox box
const CHECK_RADIUS := 4.5
const KNOB_SIZE := 20                  # slider knob diameter (+ shadow room)
const SLIDER_TRACK_H := 4
const PROGRESS_H := 6                  # progress bar track thickness
const SCROLL_THUMB_IDLE := 5           # overlay scroll thumb width (px), idle
const SCROLL_THUMB_HOVER := 9          # ... while hovered or dragged
const SETTINGS_LABEL_W := 140          # settings row label column (minimum; it expands)
const SETTINGS_CONTROL_W := 170        # settings row control column
const SETTINGS_VALUE_W := 44           # settings row value column (right-aligned)
const SETTINGS_ROW_H := 36             # settings row minimum height
const GLASS_DITHER := 1.0              # glass.gdshader triangular dither amplitude (in 1/255 steps)
const GLASS_TAPS := 32                 # glass.gdshader blur samples (documented; the shader's const)
# Display scale (settings ui_scale_auto): shell/settings/display_scale.gd.
const DPI_BASE := 96.0                 # Windows: effective DPI / DPI_BASE = scale
const DPI_SNAP := 0.25                 # detected scales snap to this step
const DPI_MAX := 3.0
const AUTO_MIN_LOGICAL := Vector2(1024, 640)   # auto scale never leaves less desktop than this
const FONT_GRAY_AT := 1.75             # at this effective scale and above: grayscale AA, no hinting
const ICON_OVERSAMPLE := 4             # procedural widgets are painted this many times larger


## One widget colour of the active palette (WIDGET_LIGHT / WIDGET_DARK / WIDGET_HC).
static func widget(key: String, name: String = "") -> Color:
	return widget_palette(name).get(key, ACCENT_DEFAULT)


static func widget_palette(name: String = "") -> Dictionary:
	var n := theme_name if name == "" else name
	match n:
		"dark":
			return WIDGET_DARK
		"high_contrast":
			return WIDGET_HC
	return WIDGET_LIGHT

# ---- time (seconds) ------------------------------------------------------------------
const ANIM_FAST := 0.12
const ANIM_NORMAL := 0.2
const ANIM_SLOW := 0.35
const TOAST_SECONDS := 5.0
const WALLPAPER_SPEED := 0.035              # wallpaper.gdshader flow speed (0 with reduce_motion)

## Settings "reduce_motion": components skip cosmetic tweens while it is true. The desktop sets
## it from its settings; a static so any component can read it without a reference.
static var reduce_motion := false

## The active palette's name (one of THEMES). The desktop sets it with set_theme() from settings
## before it rebuilds the Theme; ShellTheme.build() uses it.
static var theme_name := DEFAULT_THEME


static func accent(app_id: String) -> Color:
	return ACCENTS.get(app_id, ACCENT_DEFAULT)


## Makes `name` the active palette (unknown names fall back to DEFAULT_THEME). Returns the name used.
static func set_theme(name: String) -> String:
	theme_name = name if THEMES.has(name) else DEFAULT_THEME
	return theme_name


## The palette {key: Color} of `name` ("" = the active one). Every key in PALETTE_KEYS is there.
static func palette(name: String = "") -> Dictionary:
	var n := theme_name if name == "" else name
	match n:
		"dark":
			return DARK
		"high_contrast":
			var p := DARK.duplicate()
			p.merge(HC, true)
			return p
	return LIGHT


## One colour of the active palette (ACCENT_DEFAULT for an unknown key).
static func c(key: String) -> Color:
	return palette().get(key, ACCENT_DEFAULT)


static func is_dark() -> bool:
	return theme_name != "light"


static func surface() -> Color: return c("surface")
static func surface_raised() -> Color: return c("surface_raised")
static func surface_hover() -> Color: return c("surface_hover")
static func surface_pressed() -> Color: return c("surface_pressed")
static func glass_tint() -> Color: return c("glass_tint")
static func window_bg() -> Color: return c("window")
static func titlebar() -> Color: return c("titlebar")
static func text() -> Color: return c("text")
static func text_dim() -> Color: return c("text_dim")
static func text_disabled() -> Color: return c("text_disabled")
static func border() -> Color: return c("border")
static func focus() -> Color: return c("focus")
static func selection() -> Color: return c("selection")
static func shadow() -> Color: return c("shadow")


## Maps a colour of the dark (legacy) palette to the same key in the active palette; any other
## colour comes back unchanged. For code that still holds an old constant such as Tokens.TEXT.
static func adapt(col: Color) -> Color:
	for k: String in DARK:
		if (DARK[k] as Color).is_equal_approx(col):
			return c(k)
	return col


# ---- windows (shell/wm: macOS-like chrome, snapping, tabs, window animations) ---------
const WIN_RADIUS := 12                 # window corner radius
const WIN_TITLE_H := 38                # unified title bar / toolbar height
const WIN_CONTENT_PAD := 16          # app content inset from the window's sides and bottom
const WIN_TAB_H := 30                  # tab strip under the title bar (windows with 2+ tabs)
const WIN_TAB_ACTIVE := Color(1, 1, 1, 0.1)   # selected tab fill (accent underline on top)
const WIN_LIGHT_D := 12                # traffic-light circle diameter
const WIN_LIGHT_GAP := 8               # gap between traffic-light circles
const WIN_LIGHT_LEFT := 14             # left inset of the first traffic light
const WIN_LIGHT_HIT := 20              # traffic-light button hit square
const WIN_TRAFFIC_RED := Color("#f25a52")
const WIN_TRAFFIC_YELLOW := Color("#f6b93b")
const WIN_TRAFFIC_GREEN := Color("#3cc35c")
const WIN_TRAFFIC_IDLE := Color(0.55, 0.6, 0.68, 0.4)   # unfocused window, disabled button
const WIN_GLYPH := Color(0.12, 0.05, 0.02, 0.62)        # x - and zoom glyphs on hover
const WIN_SHADOW := 44                 # focused window shadow blur (px)
const WIN_SHADOW_IDLE := 26            # unfocused window shadow blur
const WIN_SHADOW_Y := 16               # shadow drop (px down)
const WIN_SHADOW_Y_IDLE := 8
const WIN_SHADOW_COLOR := Color(0, 0, 0, 0.72)
const WIN_SHADOW_IDLE_COLOR := Color(0, 0, 0, 0.42)
const WIN_BORDER_FOCUS := Color(1, 1, 1, 0.2)           # 1px hairline, focused window
const WIN_BORDER_IDLE := Color(1, 1, 1, 0.09)
const WIN_TINT_START := 0.36           # accent tint of the title bar, left end (alpha)
const WIN_TINT_END := 0.07             # ... right end
const WIN_TINT_IDLE := 0.45            # unfocused windows multiply the tint by this
const WIN_BLUR := 7.0                  # frosted glass blur radius (px)
const WIN_EDGE := 8                    # invisible resize band along each edge (half outside)
const WIN_CORNER := 16                 # resize corner square
const WIN_SNAP_EDGE := 6               # pointer this close to a screen edge snaps (px)
const WIN_SNAP_GAP := 6                # gap around zoomed and snapped windows
const WIN_DETACH_DIST := 26            # drag a tab this far out of the strip to detach it
const WIN_OPEN_SCALE := 0.94           # open animation starts at this scale
const WIN_CLOSE_SCALE := 0.94          # close animation ends at this scale
const WIN_MIN_SCALE := 0.06            # minimise animation ends at this scale (at the dock icon)
const ANIM_WINDOW_OPEN := 0.3          # ease-out quint: most of the motion in the first third
const ANIM_WINDOW_CLOSE := 0.16        # closing is quicker than opening (ease in)
const ANIM_WINDOW_MIN := 0.46          # genie into the dock icon (restore plays it backwards)
const ANIM_WINDOW_ZOOM := 0.3          # ease-out expo
const ANIM_WINDOW_MERGE_DWELL := 0.5  # rest a dragged title on another title this long to merge

# ---- window motion and tabs (polish pass, slice "window motion and tabs") ----------------
# Transitions: macOS windows are crisp, never bouncy, so everything eases out without overshoot.
const ANIM_WINDOW_OPEN_TRANS := Tween.TRANS_QUINT
const ANIM_WINDOW_CLOSE_TRANS := Tween.TRANS_CUBIC
const ANIM_WINDOW_ZOOM_TRANS := Tween.TRANS_EXPO
const ANIM_WINDOW_FOCUS := ANIM_FAST   # shadow, title tint and traffic lights crossfade on focus change
const ANIM_WINDOW_TAB := 0.22          # tab switch: page fade and selected-pill slide
const ANIM_WINDOW_MERGE := 0.3         # a merged window shrinks into its tab
const ANIM_WINDOW_DETACH := 0.32       # a detached tab grows out into its own window
const WIN_GENIE_X_END := 0.7           # minimise: the width has reached the icon at this fraction
const WIN_GENIE_Y_START := 0.22        # ... the height starts shrinking at this fraction
const WIN_GENIE_FADE := 0.72           # ... the ghost fades out after this fraction
const WIN_GENIE_WARP := 0.8            # strength of the curved genie warp (snapshot ghosts only)
const WIN_DETACH_FADE := 0.4           # detach: the new window starts at this opacity
const WIN_MERGE_FADE := 0.15           # merge: the ghost ends at this opacity, inside the tab
# Shadow: two layers like macOS, a large faint ambient one and a tight contact one under the edge.
# Sigma in px; alpha replaces the palette "shadow" colour's alpha (light / dark palettes differ:
# a dark desktop needs more to read, but never a black slab); inactive windows are lighter.
const WIN_SHADOW_SIGMA := 24.0
const WIN_SHADOW_SIGMA_IDLE := 14.0
const WIN_SHADOW_DROP := 20.0
const WIN_SHADOW_DROP_IDLE := 9.0
const WIN_SHADOW_ALPHA := 0.4
const WIN_SHADOW_ALPHA_IDLE := 0.2
const WIN_SHADOW_ALPHA_DARK := 0.65
const WIN_SHADOW_ALPHA_DARK_IDLE := 0.32
const WIN_CONTACT_SIGMA := 2.5
const WIN_CONTACT_SIGMA_IDLE := 1.6
const WIN_CONTACT_DROP := 1.5
const WIN_CONTACT_DROP_IDLE := 1.0
const WIN_CONTACT_ALPHA := 0.24
const WIN_CONTACT_ALPHA_IDLE := 0.14
const WIN_CONTACT_ALPHA_DARK := 0.5
const WIN_CONTACT_ALPHA_DARK_IDLE := 0.32
# Tabs: equal-width tabs filling the strip, a selected pill that slides, close "x" on hover.
const WIN_TAB_CLOSE := 16              # hover close button square in a tab
const WIN_TAB_REORDER := 0.5           # drag a tab this fraction of a slot sideways to swap it


# ---- dock (macOS-style shelf, shell/dock/dock.gd; docs/reimagined/GODOT_SHELL.md "Dock") ------
const DOCK_SHELF := Color(0.86, 0.9, 0.96, 0.24)          # frosted glass tint over the blurred desktop
const DOCK_SHELF_BORDER := Color(1, 1, 1, 0.3)            # hairline rim
const DOCK_SHELF_SHADOW := Color(0, 0, 0, 0.3)
const DOCK_SHELF_RADIUS := 22
const DOCK_SHELF_PAD := 8                                 # padding inside the shelf (sides and top)
const DOCK_SHELF_BOTTOM := 8                              # gap between the shelf and the screen edge
const DOCK_TILE := 56                                     # icon art size (logical px; the PNGs are 256)
const DOCK_TILE_BUTTON := Vector2(56, 56)                 # icon button (hit area at rest)
const DOCK_GAP := 6                                       # between dock slots
const DOCK_DOT := Color(1, 1, 1, 0.72)                    # running indicator
const DOCK_DOT_FOCUSED := Color(1, 1, 1, 1)               # running indicator of the focused app
const DOCK_DOT_SIZE := 4
const DOCK_BADGE := Color("#ff3b30")
const DOCK_BADGE_TEXT := Color(1, 1, 1, 1)
const DOCK_BADGE_SIZE := 20
const DOCK_BUBBLE := Color(0.13, 0.14, 0.17, 0.88)        # label bubble above the hovered icon
const DOCK_BUBBLE_TEXT := Color(1, 1, 1, 0.96)
const DOCK_SEPARATOR := Color(1, 1, 1, 0.3)               # line before the built-in apps
const DOCK_PRESS_TINT := Color(0.62, 0.62, 0.66, 1)       # icon modulate while pressed
const DOCK_ICON_HIDDEN := Color(1, 1, 1, 0)               # the Button's own icon (art is drawn on top)
const DOCK_MAGNIFY_MAX := 1.5                             # scale of the icon under the pointer
const DOCK_MAGNIFY_RANGE := 2.6                           # falloff reach, in icon pitches
const DOCK_MAGNIFY_RATE := 18.0                           # smoothing towards the target scale (1/s)
const DOCK_BOUNCE_TIME := 0.9                             # launch bounce, seconds for all bounces
const DOCK_BOUNCES := 3                                   # decaying hops (heights DOCK_BOUNCE_DECAY^k)
const DOCK_BOUNCE_HEIGHT := 22
const DOCK_BADGE_POP := 0.3                               # badge pop, seconds

# ---- dock feel, menu bar, notifications (slice: polish-dock) ----------------------------
const DOCK_BOUNCE_DECAY := 0.42                           # each launch hop is this fraction of the last
const DOCK_ATTENTION_HEIGHT := 30                         # attention hop (an app wants you), px
const DOCK_ATTENTION_HOP := 0.5                           # one attention hop, seconds
const DOCK_ATTENTION_PERIOD := 1.25                       # critical attention repeats this often
const DOCK_LABEL_DELAY := 0.1                             # hover this long before the name bubble shows
const DOCK_LABEL_FADE := 0.12                             # bubble fade in/out
const DOCK_LABEL_ARROW := 6                               # bubble arrow half width (px)
const DOCK_DOT_FADE := 0.25                               # running dot fades/scales in and out
const DOCK_PRESS_FADE := 0.08                             # icon darkens/brightens this fast when pressed
const TOAST_SLIDE_IN := 0.42                              # toast slides in from the right edge
const TOAST_SLIDE_OUT := 0.26                             # toast slides/fades out when dismissed
const TOAST_MOVE_RATE := 14.0                             # stacked toasts glide to their new place (1/s)
const TOAST_ICON := 34                                    # app icon tile on the left of a toast
const TOAST_RADIUS := 16                                  # toast card corners
const TOAST_SHADOW := Color(0, 0, 0, 0.16)                # soft shadow under a toast card
const TOAST_SHADOW_SIZE := 22
const TOAST_CLOSE := 20                                   # round close button (shows on hover)
const TOAST_LEVEL_DOT := 10                               # level dot on an app icon (warning, danger)
const MENU_PILL_LIGHT := Color(0, 0, 0, 0.08)             # menu title hover pill (light theme)
const MENU_PILL_DARK := Color(1, 1, 1, 0.16)              # menu title hover pill (dark themes)
const MENU_PILL_OPEN_LIGHT := Color(0, 0, 0, 0.14)        # menu title while its menu is open
const MENU_PILL_OPEN_DARK := Color(1, 1, 1, 0.24)
const MENU_POPUP_FADE := 0.1                              # popup menus fade in
