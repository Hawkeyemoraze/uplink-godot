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
const DOCK_BOUNCES := 2
const DOCK_BOUNCE_HEIGHT := 22
const DOCK_BADGE_POP := 0.3                               # badge pop, seconds
