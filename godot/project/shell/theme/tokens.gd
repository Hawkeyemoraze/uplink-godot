extends RefCounted
## ReImagined (Godot shell): design tokens, the one place for colours, sizes and timings.
## docs/reimagined/GODOT_SHELL.md. Use `const Tokens := preload("res://shell/theme/tokens.gd")`
## and read the constants; never hard-code a colour or size in a shell component.

# ---- colour --------------------------------------------------------------------------
const BG_TOP := Color("#0b1a2e")
const BG_BOTTOM := Color("#1d3b5c")
const SURFACE := Color(0.05, 0.09, 0.15, 0.78)       # dock, menu bar, toasts
const SURFACE_RAISED := Color(0.08, 0.13, 0.21, 0.9)  # title bars, focused controls
const GLASS_TINT := Color(0.07, 0.11, 0.18, 0.62)
const TEXT := Color("#cfe8ff")
const TEXT_DIM := Color("#8aa4bf")
const TEXT_INVERSE := Color("#0b1a2e")
const BORDER := Color(1, 1, 1, 0.12)
const FOCUS := Color("#4fc3f7")
const SURFACE_HOVER := Color(0.12, 0.19, 0.29, 0.92)  # hovered buttons and rows
const SURFACE_PRESSED := Color(0.03, 0.06, 0.1, 0.92) # pressed buttons, input fields
const SELECTION := Color(0.31, 0.76, 0.97, 0.28)      # selected rows, text selection
const TEXT_DISABLED := Color(0.54, 0.64, 0.75, 0.45)
const SCRIM := Color(0, 0, 0, 0.35)                   # drop shadows

# Status colours (notifications, badges).
const INFO := Color("#4fc3f7")
const SUCCESS := Color("#81c784")
const WARNING := Color("#ffb74d")
const DANGER := Color("#e57373")

# One accent per app, by app id (dock order). Unknown ids use ACCENT_DEFAULT.
const ACCENTS := {
	"monitor": Color("#4fc3f7"), "network": Color("#81c784"), "connection": Color("#ffb74d"),
	"tools": Color("#ba68c8"), "mail": Color("#e57373"), "missions": Color("#fff176"),
	"browser": Color("#4db6ac"), "gateway": Color("#90a4ae"), "market": Color("#f06292"),
}
const ACCENT_DEFAULT := Color("#cfd8dc")

# High-contrast palette (settings theme "high_contrast", ShellTheme.build_with): opaque surfaces,
# brighter borders and text, a stronger focus ring. Each replaces the token named after HC_.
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

# ---- size (pixels at 1440x900; the project stretches canvas items) -------------------
const SPACE_XS := 4
const SPACE_S := 8
const SPACE_M := 12
const SPACE_L := 16
const SPACE_XL := 24
const RADIUS_S := 6
const RADIUS_M := 10
const RADIUS_L := 14
const BORDER_W := 1
const SHADOW := 8
const FOCUS_W := 2
const HC_FOCUS_W := 3
const SCROLLBAR_W := 8

const FONT_S := 13
const FONT_M := 16
const FONT_L := 20
const FONT_XL := 28

const MENU_BAR_H := 30
const TITLE_BAR_H := 28
const DOCK_BUTTON := Vector2(64, 40)        # text-only dock button (no icon resolver)
const DOCK_ICON_BUTTON := Vector2(60, 56)   # dock button showing an app icon (title as tooltip)
const DOCK_ICON := 44                       # drawn icon size inside DOCK_ICON_BUTTON
const WINDOW_MIN := Vector2(200, 120)
const RESIZE_GRIP := 6

# ---- time (seconds) ------------------------------------------------------------------
const ANIM_FAST := 0.12
const ANIM_NORMAL := 0.2
const TOAST_SECONDS := 5.0

## Settings "reduce_motion": components skip cosmetic tweens while it is true. The desktop sets
## it from its settings; a static so any component can read it without a reference.
static var reduce_motion := false


static func accent(app_id: String) -> Color:
	return ACCENTS.get(app_id, ACCENT_DEFAULT)


# ---- windows (shell/wm: macOS-like chrome, snapping, tabs, window animations) ---------
const WIN_RADIUS := 12                 # window corner radius
const WIN_TITLE_H := 38                # unified title bar / toolbar height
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
const WIN_OPEN_SCALE := 0.92           # open animation starts at this scale
const WIN_CLOSE_SCALE := 0.9           # close animation ends at this scale
const WIN_MIN_SCALE := 0.06            # minimise animation ends at this scale (at the dock icon)
const ANIM_WINDOW_OPEN := 0.18
const ANIM_WINDOW_CLOSE := 0.15
const ANIM_WINDOW_MIN := 0.32
const ANIM_WINDOW_ZOOM := 0.22
const ANIM_WINDOW_MERGE_DWELL := 0.5  # rest a dragged title on another title this long to merge
