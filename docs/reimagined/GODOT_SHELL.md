# Godot shell (window manager, theme, dock, notifications, models, assets)

The reusable desktop the Godot front end is built on (`godot/project/shell/`). Game screens
(apps) sit on top of it and talk to the game only through the command layer
(`docs/reimagined/COMMANDS.md`); the shell itself never calls the core.

**Rule: every shell element is drivable and checkable by the bot.** Each component has a
`bot(args: String) -> String` method; `main.gd` routes `ui <component> <args>` to it.

## Layout

| Folder | Piece | Bot prefix |
|---|---|---|
| `shell/theme/` | `tokens.gd` (colours, sizes, timings), `shell_theme.gd` (builds the Godot `Theme`) | `ui theme` |
| `shell/wm/` | `shell_window.gd` (one window), `window_manager.gd` (open, focus, z-order, move, resize, minimise, close) | `ui wm` |
| `shell/dock/` | `dock.gd` (app buttons, running and focused markers, badges) | `ui dock` |
| `shell/notify/` | `notification_center.gd` (toasts and history) | `ui notify` |
| `shell/model/` | `model_viewer.gd` (glTF in a 2D window: load, fit, orbit, spin, pick, markers), `model_overlay.gd`, `model_thumbnail.gd`, `scene3d_layer.gd` (see "2D and 3D") | `ui model`, `ui scene3d` |
| `shell/apps/` | `apps.json` (the app list) and `app_registry.gd` | `ui apps` |
| `shell/settings/` | `settings_store.gd` (typed settings, window layout, JSON file), `settings_panel.gd` (the Settings window) | `ui settings` |
| `shell/input/` | `shortcuts.gd` (desktop keyboard shortcuts, by name or by key) | `ui keys`, `ui key` |
| `shell/bot/` | `ui_driver.gd` (generic driver: any Control by node path) | `ui ctl` |
| `assets/` | `manifest.json` (every model, icon and scene the game loads, by id) and `asset_registry.gd` | `ui assets` |

## Conventions

- Components are plain scripts loaded with `preload(...)`; no `class_name`, no autoloads, so a
  test can build any one of them alone.
- No colour, size or duration literals in components: read them from `tokens.gd`.
- Node names are stable, lower-case ids (`win_mail`, `dock_mail`, `toast_3`) so the bot and tests
  can find them.
- Bot replies: `key=value` lines or one record per line with `|` separated fields; failures start
  with `error: ` and never throw. Unknown sub-commands answer `error: unknown ... '<word>'`.
- Each component emits signals for what it does (`window_opened(id)`, `notified(id)`, ...) and
  keeps a small state dictionary the bot reads (`state() -> Dictionary`).
- Every component has its own gdUnit4 suite `godot/project/tests/test_shell_<name>.gd` that builds
  it without the game core (fast; `main.tscn` is only loaded by `test_desktop.gd`).

## Adding an app (for app threads)

The shell owns the desktop; each app is a scene that the shell puts in a window. To add one:

1. Build the app as a scene whose root is a `Control` (full-rect, size flags expand), for example
   `res://apps/mail/mail.tscn`, and set `"scene"` for its id in `shell/apps/apps.json`. The app
   ids, titles, icons and default sizes are already there; keep the id.
2. The dock click opens it: `desktop.open_app(id)` instances the scene into window `win_<id>`.
   Until `scene` is set the window shows `placeholder_<id>`.
3. If the root script has `func shell_ready(desktop: Control) -> void`, the shell calls it once
   after the window opens, so the app can reach `desktop.notify`, `desktop.dock` (badges),
   `desktop.wm`, `desktop.assets` and `desktop.client` (the command layer's CoreClient; null until
   the core is up). Talk to the game only through the command layer
   (`docs/reimagined/COMMANDS.md`), never `UplinkCore` directly.
4. Bot: give the root script `func bot(args: String) -> String` (same reply rules as above) and it
   is reachable as `ui app <id> <args>` while the window is open.
5. Style with the theme (inherited from the desktop) and `tokens.gd`; `ui theme check` must stay
   at `violations=0`. Use type variations such as `HeaderLabel`, `DimLabel`, `Toast`.
6. Tests: a gdUnit4 suite that instances the scene alone, plus a check in the Godot bot smoke.
7. Name your controls (`query`, `send`, `folder_list`) and give icon-only or one-symbol buttons a
   `tooltip_text`: named controls get generic bot coverage for free (`ui ctl tree @<id>`,
   `ui ctl press @<id>/send`, `ui ctl type @<id>/query ...`, see "Generic bot driver"), and
   `ui ctl audit` (checked by `test_shell_a11y.gd` for the shell) lists any control without an
   accessible name. Make the first control that should take typing `FOCUS_ALL`: focusing the
   window gives it keyboard focus.

An app entry may add `"floating": true` (Trace Tracker): its window stays above normal windows
(`wm.open` option `floating`, `wm.is_floating(id)`), like a macOS utility panel. Adding an app id
changes the lists in `tests/test_shell_apps.gd` (and the dock counts in `test_shell_dock.gd` /
`test_shell_icons.gd` when it is docked); its icon is drawn by `tools/art/zephyr_icons.py`.

Stable API for apps: `open_app`, `toggle_app`, `register_content`, `wm.window/focus/close`,
`notify.notify`, `dock.set_badge`, `assets.resolve/load_icon`, the model viewer, `tokens.gd`.
Changing these is a breaking change: update this file and tell the app threads.

## Keyboard and accessibility

`shell/input/shortcuts.gd` (a `Node`, `desktop.shortcuts`) owns the desktop shortcuts. Every combo
has Ctrl or Alt, so plain typing (letters, Enter, Tab, Backspace) still reaches the focused window,
the classic game view included; modifiers must match exactly (Ctrl+Shift+W is not Ctrl+W).

| Action | Keys | Does |
|---|---|---|
| `cycle` | Ctrl+Tab, Alt+backtick | focus the next window (`wm.cycle()`) |
| `close` | Ctrl+W | close the focused window |
| `minimise` | Ctrl+M | minimise the focused window |
| `notifications` | Ctrl+N | show or hide the notification panel |
| `dock` | Ctrl+F3 | keyboard focus to the dock (the macOS key): Left/Right move (wrapping), Enter/Space open, Esc leaves |
| `settings` | Ctrl+, | open the `settings` app; an error (and the key passes on) while no such app exists |
| `disconnect` | Ctrl+D | (main.gd, with the game) drop the connection, as in the classic game; an error (and the key passes on) while not connected |

- API: `ACTIONS` (name, keys, desc), `actions()`, `has_action(name)`, `run(name) -> String`
  (`action=<name>` plus what it did, or `error: ...`), `action_for_event(InputEventKey)`, static
  `parse_combo("ctrl+w")` / `combo_text(event)`, `last_action`, `signal action_run(action, result)`.
  `register(name, keys, desc, fn)` adds an action from outside the shell (fn returns the reply).
  Shortcuts are caught in `_input`; `settings` waits for `_shortcut_input` while a
  `TextEdit` has focus, so the editor's own binding wins there.
- Focus: when a window becomes focused, `wm.focus_content(id)` gives keyboard focus to its first
  visible, enabled `FOCUS_ALL` control (unless focus is already inside it), so typing follows the
  focused window and returns to the next window's content when one closes. Title bar buttons are
  `FOCUS_ALL` (Tab-reachable, theme focus ring). Dock buttons stay `FOCUS_NONE` for the mouse (a
  click must not take keys from the game view) and become focusable only between Ctrl+F3 and
  leaving (`dock.focus_keyboard()`, `keyboard_focus()`, `is_keyboard_active()`,
  `leave_keyboard()`, `signal keyboard_left(activated)`).
- Names: every interactive shell control has text of two or more characters or a tooltip
  (`btn_min` "Minimise", `btn_close` "Close", toast `×` "Dismiss", dock icons their title).
- Bot: `ui keys` (`action|combo,combo|description` per action) | `ui key <action>` (runs it by name)
  | `ui key <combo>` (a real key press and release pushed through the viewport; replies
  `key=<combo>` and `action=<name>` or `action=-` when nothing caught it). Combos: `ctrl`, `alt`,
  `shift`, `meta` plus a Godot key name or a symbol (`ctrl+comma`, `alt+quoteleft`, `enter`, `shift+b`).
- Tests: `test_shell_a11y.gd` (each shortcut, plain letters type into a focused LineEdit and run
  nothing, dock arrows and Esc, focus hand-back, focus rings, `ui ctl audit` = `unnamed=0` with
  every app and a toast open); `test_desktop.gd` checks the classic game view still gets plain keys.

## Generic bot driver

`shell/bot/ui_driver.gd` (`desktop.driver`) drives any Control under the desktop by node path, so
an app needs no bot code of its own to be clicked, typed into and read. `ui ctl <verb> ...`:

| Verb | Reply |
|---|---|
| `tree [path] [depth]` | `path\|class\|text\|visible\|disabled\|x,y,w,h` per visible Control, depth-first (rect in viewport pixels) |
| `find <name\|text>` | paths of visible controls named exactly that, or whose text or tooltip contains it (any case) |
| `press <path>` | emits a button's `pressed` (toggles first for CheckBox/CheckButton): `pressed=<path>` [`on=0\|1`]; errors when hidden or disabled |
| `type <path> <text>` | LineEdit: sets text, emits `text_changed`; a trailing `\n` also emits `text_submitted` (`text=`, `submitted=`). TextEdit, SpinBox too |
| `select <path> <index>` | OptionButton, ItemList (emit `item_selected`), TabContainer, TabBar: `selected=`, `text=` |
| `text <path>` | `text=<visible text>` of a Label, button, LineEdit, TextEdit or RichTextLabel |
| `click <path>` | a real left click (motion, press, release) at the control centre through `Viewport.push_input`: `clicked=`, `at=x,y`, `hit=<path under the mouse or ->` |
| `key <combo>` | same as `ui key <combo>` |
| `describe [path]` | accessibility-style dump: windows top to bottom (title, focused or minimised, visible text, controls as `Class "name" = "value" state [node]`), dock, notifications, `focus: <path> <class> "<name>"` |
| `audit [path]` | visible interactive controls without an accessible name (`path\|class`), then `checked=N`, `unnamed=N` |

Paths are node-name paths relative to the desktop (`wm/win_mail/content/...`, `dock/dock_box/slot_mail/dock_mail`).
`@<id>/rest` starts inside window `win_<id>`'s content (`@tools/form/query`; `@tools` alone is the
content container). Errors: `error: no control at '<path>'`, `... is not a Control`,
`... is a <Class>, not a button`, `error: index N out of range (0..M)`, `error: unknown ctl verb`.
The accessible name is the control's text (two or more characters; not for LineEdit, TextEdit and
OptionButton, whose text is the value), else its tooltip, else its placeholder.
Tests: `test_shell_driver.gd` (every verb on a small app registered with `register_content`:
LineEdit, Button, OptionButton, CheckBox, Label; `@window` paths; errors).

## Component interfaces

### Window manager (`shell/wm/window_manager.gd`, extends `Control`, full-rect)

```
open(id, title, content: Control = null, opts := {}) -> Control   # opts: pos, size, accent, min_size, resizable, closable
window(id) -> Control               # null if not open (for a tab: the window holding it)
content_of(id) -> Container         # id's content holder (its own window's, or its tab page)
close(id) -> bool
focus(id) -> bool                   # raises to the top, marks focused (restores; selects the tab)
minimize(id) -> bool / restore(id) -> bool
move(id, pos: Vector2) / resize(id, size: Vector2)   # clamped to the desktop and min size
zoom(id) -> bool                    # toggle: zoom area <-> the rect before (false: not resizable)
snap(id, "left"|"right"|"max"|"restore") -> bool / is_zoomed(id) / zoom_mode(id) -> "", "zoom", "left", ...
zoom_area() -> Rect2 / snap_rect(mode) -> Rect2   # between top_inset (menu bar) and bottom_inset (dock), WIN_SNAP_GAP inside
merge(a, b) -> bool / detach(id) -> bool / tabs_of(id) -> PackedStringArray / tab_move(id, index) -> bool
ids() -> PackedStringArray          # bottom to top
focused() -> String                 # "" when no visible window
cycle() -> String                   # focus the lowest visible unfocused window (alt-tab)
state() -> Dictionary               # count, focused, order, windows: {id: {title, visible, focused, rect}}
set_top_inset(px) / set_bottom_inset(px); minimize_target: Callable(id) -> Vector2 or null
instant / edge_snap / drag_merge / merge_dwell; running_animations(), finish_animations(), drag_preview()
signals: window_opened(id), window_closed(id), window_focused(id), window_minimized(id), window_restored(id)
bot: list | open <id> [title...] | close <id> | focus <id> | min <id> | restore <id> | move <id> <x> <y> | resize <id> <w> <h> | drag <id> <dx> <dy> | cycle | state
     | zoom <id> | snap <id> <left|right|max|restore> | merge <a> <b> | detach <id> | tabs [id] | anim [finish]
     | tab_move <id> <index> | fx <id>
```
- Windows are children named `win_<id>`; child order is z-order. The manager has `mouse_filter`
  IGNORE (the desktop below gets clicks) and focuses a window on any left click inside it (`_input`).
- `open` on an open id restores and focuses it and returns the same window (title and content
  unchanged). New windows cascade by `TITLE_BAR_H` from (`SPACE_XL`, `MENU_BAR_H + SPACE_S`), default
  size `WINDOW_MIN * 3`. `content` may already have a parent: it is reparented into the window.
  `accent` is a `Color`, an app id or a hex string (default: `Tokens.accent(id)`).
- Clamping: windows stay wholly inside the manager rect (so the title bar is always reachable);
  size is at least `min_size` (default `Tokens.WINDOW_MIN`) and at most what fits right/below.
  Minimise and close pass focus to the top visible window.
- Zoom and snap: double-click on the title bar or the green light toggles zoom. Dragging a title bar
  with the pointer at the left/right screen edge snaps to that half, at the top edge (under the menu
  bar) maximises; a translucent accent `snap_preview` shows the target while dragging (`edge_snap`
  false turns it off). Dragging a zoomed or snapped window restores its old size under the cursor. A
  zoomed window follows inset and desktop size changes. The desktop sets `bottom_inset` to the dock
  top and `minimize_target` to the dock button centre (fallback: bottom centre).
- Resizing: invisible bands on all four edges and corners (`edge_*`, `corner_*`, `grip` bottom-right)
  with resize cursors; `WIN_EDGE` wide, half outside the window.
- Tabs ("windows like tabs"): `merge(a, b)` puts b's window (and its tabs) into a's window as tabs
  (`tab_strip` with `tab_<id>` buttons under the title bar); the merged window keeps a's rect.
  `window(id)` for any tab returns that window, `focus(id)` selects the tab, `content_of(id)` gives
  its page; closing the selected tab closes only that tab. `detach(id)` gives the tab its own window
  back (offset from the group). Dragging a title bar and resting the pointer on another window's
  title bar for `merge_dwell` (`ANIM_WINDOW_MERGE_DWELL`) shows a merge preview, and dropping merges;
  passing over a title bar never merges. Dragging a tab `WIN_DETACH_DIST` out of the strip detaches it.
  The bot list keeps one line per id (tabs share the window's rect; only the selected tab is visible).
  Tabs are equal width and fill the strip; the selected tab is drawn by a `tab_pill` that slides to
  the new tab while the new page fades in (`ANIM_WINDOW_TAB`). Hovering a tab shows its close
  button (`tab_<id>/close`, closes that tab). Dragging a tab sideways past `WIN_TAB_REORDER` of a
  slot swaps it with its neighbour (`tab_move(id, index)`, bot `tab_move`, answers the `tabs` line).
- Animations (visual only, state changes at once; macOS-crisp ease-out quint/expo, no overshoot):
  open (scale `WIN_OPEN_SCALE` -> 1 and fade, `ANIM_WINDOW_OPEN`), close (a ghost picture fades and
  shrinks, quicker, `ANIM_WINDOW_CLOSE`), minimise (genie: the ghost gets narrower first, then
  shorter, travelling into the dock icon; a snapshot ghost also bends with the curved warp of
  `window_ghost.gdshader`, headless uses a plain glass card; the window is hidden at once), restore
  (the genie backwards on the window), zoom/snap (scale from the old rect), merge (the merged
  window's ghost shrinks into its tab, `ANIM_WINDOW_MERGE`), detach (the new window grows out of
  the tab, `ANIM_WINDOW_DETACH`). Focus changes crossfade the shadow, title tint and traffic lights
  over `ANIM_WINDOW_FOCUS` (the border and title text switch at once). Ghosts stay above windows.
  Skipped under `Tokens.reduce_motion` or `instant`; `finish_animations()` / `ui wm anim finish`
  jumps to the end (window-level fades too). `ui wm fx <id>` answers `focus_mix=`, `pill=x,y,w,h`
  (or `-`), `scale=`, `alpha=`, `running=` for that window.
- Shadow (`window_shadow.gdshader`): two Gaussian layers, a large faint ambient one and a tight
  contact one (`WIN_SHADOW_*`, `WIN_CONTACT_*`; alphas per light/dark palette), lighter on inactive
  windows; no hard band below the window.
- Bot replies: `list` gives one `id|visible|focused|x,y,w,h|title` line per window, visible and focused as 0/1 (bottom to top,
  empty when none); `open`, `focus`, `min`, `restore`, `move`, `resize`, `drag`, `detach` answer that window's
  line; `zoom` and `snap` add `zoom=<mode>` (`-` when not zoomed); `merge` and `tabs <id>` answer `host|a,b|selected`
  (`tabs` alone: one such line per tabbed window); `anim` answers `running=<n>`; `close` answers
  `closed=<id>`; `cycle` answers `focused=<id>`; `state` answers `count=`, `focused=`, `order=a,b,c`
  lines. Errors: `error: no window '<id>'`, `error: bad number '<s>'`, `error: usage: ...`,
  `error: no visible window` (cycle), `error: window '<id>' is not resizable`, `error: bad snap mode
  '<s>' (left|right|max|restore)`, `error: cannot merge '<a>' with itself`, `error: '<a>' and '<b>'
  are already tabs of one window`, `error: '<id>' is not a tab`, `error: unknown wm command '<word>'`.

A `shell_window.gd` window, modern-macOS style: soft drop shadow (`shadow`, `window_shadow.gdshader`;
larger and darker when focused), frosted glass body clipped to `WIN_RADIUS` (`glass`,
`window_glass.gdshader`, behind a full-viewport `backbuffer` copy so it blurs the windows below) with
an accent-tinted unified title bar (`WIN_TINT_*`, quieter when unfocused), a hairline border (`frame`,
`StyleBoxFlat`, `WIN_BORDER_FOCUS` / `WIN_BORDER_IDLE`), the title bar (`title_bar` with centred
`title` and traffic lights on the left: `btn_close` red, `btn_min` yellow, `btn_zoom` green; glyphs
on hover, grey when the window is unfocused, tooltips Close / Minimise / Zoom), the content container
(`content`, `content()`) and the resize handles. Signals to the manager: `focus_requested`,
`close_requested`, `minimize_requested`, `zoom_requested`, `move_requested(pos)`,
`resize_requested(size)`, `rect_requested(rect)`, `drag_started/moved/ended`, `tab_selected(id)`,
`tab_detach_requested(id, pointer)`. Title-bar and grip drags call the same move/resize code the bot's
`drag` uses, so tests can emit `gui_input` events and get the same result. Visual check:
`res://tools/wm_shot.gd` (focused, unfocused, tabbed and snapped windows; run like `compose_shot.gd`).

### Theme (`shell/theme/shell_theme.gd`)

A modern desktop look inspired by current macOS (original art, no copied assets): translucent glass
surfaces, hairline borders, pill-rounded controls with a soft shadow, a glowing focus ring, crisp
procedurally drawn check boxes, switches and slider knobs (drawn at `ICON_OVERSAMPLE` x with
mipmaps). Widgets (polish-widgets): push buttons and the AccentButton are oversampled gradient
9-patches (`StyleBoxTexture`, `ShellTheme.fill_of(sb)` gives the fill; high contrast stays flat),
pop-up buttons end in an accent chevron square, TabContainer is a segmented control, a lone TabBar
uses pill tabs, scroll thumbs are thin pills that thicken on hover, fields get a hugging accent ring.
Colours in `Tokens.WIDGET_LIGHT/DARK/HC` (`Tokens.widget(key)`), sizes in the widgets block of
`tokens.gd`. `shaders/glass.gdshader`: 32 taps rotated per pixel and a gaussian-like falloff (no
rings), radius and corner antialiasing in device pixels (same look at 1x and 2x), triangular
dither of `grain`/255 (`GLASS_DITHER`) against banding.
Three palettes in `tokens.gd`: `light` (default), `dark`, `high_contrast`.

**Colours: read the active palette, never a fixed constant.** wm, dock, notifications and apps call
the static accessors, which follow the theme the desktop applied:

- `Tokens.c(key)` (any key in `Tokens.PALETTE_KEYS`), `Tokens.palette(name = "")` (the whole
  `{key: Color}`), shortcuts `Tokens.surface()`, `surface_raised()`, `surface_hover()`,
  `surface_pressed()`, `glass_tint()`, `window_bg()`, `titlebar()`, `text()`, `text_dim()`,
  `text_disabled()`, `border()`, `focus()`, `selection()`, `shadow()`; `Tokens.is_dark()`.
- Keys include `window`, `titlebar`, `toolbar`, `menu_bar`, `dock`, `glass_tint`, `highlight`,
  `focus_glow`, `close` / `minimise` / `zoom` (title-bar dots), `wall_*` (wallpaper).
- `Tokens.set_theme(name)` / `Tokens.theme_name`: the desktop sets it from settings, then sets a
  new Theme, so components refresh their own overrides on `NOTIFICATION_THEME_CHANGED`.
- The old upper-case names (`SURFACE`, `TEXT`, `FOCUS`, ...) still compile; they are the dark
  palette (`LIGHT_*`, `HC_*` hold the others). `Tokens.adapt(old_constant)` maps one to the active
  palette. Per-app `ACCENTS` (`Tokens.accent(id)`) and `WIN_*` are the same in every palette.
- Sizes: `SPACE_*`, `RADIUS_S/M/L/CONTROL/WINDOW/PILL`, `BORDER_W`, `FOCUS_W`, `SHADOW`,
  `SHADOW_WINDOW`, `SHADOW_OFFSET`, `SCROLLBAR_W`, `FONT_S/M/L/XL` (default `FONT_M`),
  `MENU_BAR_H`, `TITLE_BAR_H`, `TOOLBAR_H`, `CONTROL_H`, `GLASS_BLUR`. Timings: `ANIM_*`,
  `TOAST_SECONDS`, `WALLPAPER_SPEED`; `Tokens.reduce_motion` (skip cosmetic tweens).

Text: one shared `SystemFont` with a fallback list (`FONT_FAMILIES`), grayscale antialiasing,
light hinting and subpixel positioning; `project.godot` enables hiDPI and asks for 2D MSAA (a no-op
with a warning on the Compatibility renderer).

`static build() -> Theme` (active palette) and `build_with({theme, font_scale})` style Button,
OptionButton, MenuButton, CheckBox, CheckButton (switch), H/VSlider, Label, PanelContainer, Panel,
LineEdit, TextEdit (rounded, focus glow), ItemList, Tree, ScrollContainer, thin V/HScrollBar,
ProgressBar, PopupMenu, TooltipPanel/TooltipLabel (glass), TabContainer/TabBar and Godot's
MenuBar. Building never changes `Tokens.theme_name`. Type variations (set `theme_type_variation`):

| Variation | Base | Use |
|---|---|---|
| `TitleBar` | PanelContainer | window title bar (palette `titlebar`, top corners rounded, bottom hairline) |
| `Toolbar` | PanelContainer | strip under a title bar for app tool buttons (palette `toolbar`) |
| `ToolbarButton` | Button | flat toolbar button, rounded hover; give it an accent font colour |
| `AccentButton` | Button | primary button filled with the focus colour |
| `DockButton` | Button | dock buttons (flat until hovered, `FONT_S`; accent font colour per app) |
| `Toast` | PanelContainer | notification card (glass with shadow) |
| `MenuBarPanel` | PanelContainer | top menu bar strip (palette `menu_bar`, bottom hairline) |
| `MenuBarButton` / `MenuAppLabel` / `MenuBarLabel` | MenuButton / Label / Label | menu bar titles, bold app name, clock |
| `HeaderLabel` | Label | headings (`FONT_L`, bold) |
| `DimLabel` | Label | secondary text (`FONT_S`, `text_dim`) |
| `Segmented` / `SegmentButton` | PanelContainer / Button | segmented control: the track, holding an HBox of toggle buttons in one ButtonGroup (the pressed one a raised pill); `ShellTheme.tint_segment(b, accent)` fills a selected segment with an app colour |
| `GroupBox` / `SectionLabel` / `ValueLabel` | PanelContainer / Label / Label | grouped settings card, its caption, right-column values (tabular digits) |

The menu bar variation is `MenuBarPanel`, not `MenuBar`: `MenuBar` is a built-in Godot class and
`Theme` refuses it as a variation name (a PanelContainer using it silently gets the default panel).

Shaders: `shaders/wallpaper.gdshader` (node `background`: original flowing colour ribbons from the
palette's `wall_*`, light and dark blends, `speed` 0 under reduce_motion) and `shaders/glass.gdshader`
(frosted blur with vibrancy `saturation`, `tint` from the palette, optional `rect_size` +
`corner_radius` rounding and a top `rim` highlight). The desktop pushes palette uniforms in
`_apply_palette()`.

Menu bar (`desktop.gd`, `MENU_BAR_H` tall, glass): `logo` (menu with About/Settings/Notifications),
`active_app` (title of the focused window), `menu_file`, `menu_edit`, `menu_view` (3D backdrop,
appearance, reduce motion), `menu_window` (Minimise, Zoom (calls `wm.zoom(id)` when the wm has it),
Close, Cycle Windows), `menu_help`; right: status labels from `main.gd`, `btn_settings`,
`btn_notifications`, `clock` ("Mon 7 Dec 11:30"). Bot: `ui menu list` (`Title|item,item`, then
`active_app=`), `ui menu open <title>` (`open=<id>`, then `item|enabled|checked`), `ui menu close`,
`ui menu choose <title> <item>` (`chose=<id>/<item>` and the action's `key=value`, or `error: `).
Menu titles and bar buttons get a translucent rounded pill on hover (`MENU_PILL_*`, a stronger
`MENU_PILL_OPEN_*` while the menu is open; high contrast keeps the Theme's styles), restyled on a
palette switch. A popup menu fades in over `MENU_POPUP_FADE` (its internal panel's modulate;
skipped with reduce motion): `menu_fade(id)` reads it, `finish_menu_fade()` jumps to the end.

Visual check: `xvfb-run -a -s "-screen 0 1440x900x24" $GODOT_BIN --path godot/project
--rendering-driver opengl3 -s res://tools/look_shot.gd -- --theme=light|dark --out=<png>
[--menu=window] [--scale=2]`.

`main.gd` sets the theme on the root Control so every app inherits it. Components still may set
colour overrides, but only to token values (for example an app accent).
Bot (`static bot(args, root = null)`): `ui theme` / `ui theme tokens` lists every token as
`NAME=value` (colours `#rrggbbaa`, dictionaries as `ACCENTS.mail=...`); `ui theme check` walks
`root` and prints `path|override|#rrggbbaa` for each font colour override that is not a token
colour, then `violations=N`.

### Dock (`shell/dock/dock.gd`, extends `PanelContainer`, bottom-centre)

A floating frosted-glass shelf (blurred desktop behind a `DOCK_SHELF` tint, hairline rim, soft
shadow), icons only (`DOCK_TILE` 56 px drawn from the 256 px mipmapped PNGs), a white running dot
under each running icon, a red round badge, a label bubble above the hovered (or keyboard-focused)
icon and a thin separator (`dock_sep`) before the first `builtin` app. All tokens: the `DOCK_*`
block at the end of `tokens.gd`.

```
setup(apps: Array[Dictionary], icon_for: Callable = Callable())
                                    # one button per app with dock == true, in order; rebuilds.
                                    # icon_for(icon_id) -> Texture2D|null (desktop passes assets.load_icon):
                                    # an app whose icon resolves gets an icon-only button (title = bubble +
                                    # accessible name/tooltip_text); no resolver (or null) = text button. has_icon(id)
set_running(id, bool)               # running dot under the icon
set_focused(id)                     # brighter dot; "" clears
set_badge(id, n)                    # hidden at 0, "99+" above 99; a rising count pops the badge
ids(), has_app(id), get_button(id), is_running(id), focused(), badge(id)
magnify: bool                       # hover magnification (setting dock_magnify, default on); off = all 1.0
set_hover_x(x) / hover_app(id) / clear_hover()   # virtual pointer (global x); holds until clear_hover
hovered() -> id|""  icon_scale(id) -> target scale  shown_scale(id) -> drawn scale (eases to target)
bounce(id) -> bool                  # launch bounce; desktop.open_app calls it for a newly opened window
attention(id, on := true, critical := true) -> bool   # the app wants attention: critical hops every
                                    # DOCK_ATTENTION_PERIOD until set_focused(id)/click/attention(id, false);
                                    # not critical = one hop. wants_attention(id)
is_bouncing(id), bounce_offset(id), launch_hop(t) (static), is_settled(), bubble_text(), bubble_alpha(),
dot_shown(id), has_separator(), separator_index()
button_global_center(id) -> Vector2 # e.g. the minimise target; rest_center_x(id)
advance(dt)                         # moves every animation; _process calls it unless auto_advance = false
state() -> {count, ids, running, focused, badges, icons, magnify, hover, bouncing, attention, settled}
signal app_pressed(id)
bot: list (id|running|focused|badge|title) | click <id> | badge <id> <n>
     | state (count=, running=a,b, focused=, icons=, magnify=0/1, hover=id|-, bouncing=a,b)
     | hover <id|x|off> -> hover= x= label= | scales -> id|scale lines | bounce <id> -> bouncing=id
     | attention -> attention=a,b | attention <id> [once|off] -> attention=0/1 | settle -> settled=0/1
```
Nodes: `slot_<id>` > `dock_<id>` (Button, tooltip = title, holds TextureRect `art_<id>` and Label
`badge_<id>`) + `run_<id>` (ColorRect dot, transparent when not running); `dock_label` >
`dock_label_text` is the bubble. Magnification is `1 + (MAX-1)(1+cos(pi d/reach))/2` of the
distance `d` between the hover x and each icon's rest centre (reach `DOCK_MAGNIFY_RANGE` pitches),
so it peaks under the pointer and falls off symmetrically; the art scales about its bottom centre
and the slot widens, while the Button's hit area and node names stay put. Animations are visual
only: tests turn `auto_advance` off and call `advance(dt)`; `Tokens.reduce_motion` makes scales
instant and skips bounce and pop. The launch bounce is `DOCK_BOUNCES` gravity hops, each
`DOCK_BOUNCE_DECAY` of the last and lasting in proportion to sqrt(height), `DOCK_BOUNCE_TIME` in
all. A toast for a docked app that is not focused asks for attention (desktop `_on_notified`:
`danger` = critical, otherwise one hop). The running dot fades and grows in / shrinks and fades out
over `DOCK_DOT_FADE` (shader uniform `vis`; `run_<id>.self_modulate.a` stays the logical 1/0 marker).
The press tint eases in over `DOCK_PRESS_FADE`. The bubble (palette `surface_raised`, hairline,
small arrow) fades in after the pointer rests `DOCK_LABEL_DELAY` on an icon and stays while moving
to a neighbour; keyboard focus shows it at once. The bot's `click` emits the Button's `pressed`, the same path as
a real click. The dock does not open windows itself: `main.gd` connects `app_pressed` to the
window manager. Visual check: `godot/project/tools/dock_shot.gd` (real-window render).

### Notifications (`shell/notify/notification_center.gd`, extends `Control`, full-rect)

```
notify(title, body := "", level := "info", opts := {}) -> int   # level: info, success, warning, danger (unknown -> info)
                                    # opts: seconds (default TOAST_SECONDS, 0 = sticky), app (icon tile)
icon_for: Callable                  # app_id -> Texture2D|null; the desktop resolves apps.json icons
dismiss(id) -> bool                 # close button: removes the toast, emits dismissed
activate(id) -> bool                # click on the toast: dismisses, marks read, emits activated
advance(seconds)                    # expiry clock; _process(delta) calls it unless auto_advance = false
clear()                             # dismisses every toast and empties the history (panel "Clear" button)
visible_ids() -> PackedInt32Array   # newest first;  remaining(id) -> float
history() -> Array[Dictionary]      # oldest first, last 50: {id, title, body, level, app, time, read}
unread_count() -> int
set_panel_open(bool) / toggle_panel() -> bool / is_panel_open()   # opening marks all read
state() -> Dictionary               # visible, history, unread, last, panel
animate(dt) / finish_animations() / is_settled() / animations_running()   # _process unless auto_animate = false
toast_offset(id) -> Vector2, leaving_ids(), set_hover_toast(id) (0 real mouse, -1 none), hovered_toast()
signals: notified(id), dismissed(id), activated(id)
bot: send <level> <title>[|body] -> id=N | list -> id|level|remaining|title ("-" when sticky)
     | history -> id|level|read(0/1)|title | dismiss <id> | activate <id> | advance <seconds> -> visible=N
     | clear -> cleared=N | panel -> panel=0/1 | state -> visible= history= unread= last= panel=
     | anim [finish] -> running=N
```
The overlay ignores the mouse; only toasts and the panel take it. Toasts (`toast_<id>`) stack
top-right under the menu bar, newest on top; at most 4 are visible, older ones leave the screen
(emitting `dismissed`) but stay in history. Expiry is deterministic (no timers). A toast is a
frosted card (`toast_glass` blur under the palette `surface`, `toast_rim` hairline, soft
`TOAST_SHADOW`, `TOAST_RADIUS`): `toast_icon` tile on the left (the app icon via `icon_for`, else a
bell on the app accent or level colour; `toast_stripe` is the level dot on an app icon for
warning/danger/success), bold `toast_title`, dim `toast_body`, and a round `toast_close_<id>` over the
top-left corner that shows on hover. Toasts slide in from the right (`TOAST_SLIDE_IN`, ease-out);
a dismissed or expired toast leaves the stack at once and an inert `leaving_<id>` ghost slides
right and fades (`TOAST_SLIDE_OUT`, layer `toast_leaving`); the rest glide to their places
(`TOAST_MOVE_RATE`). All instant under reduce motion. The history side
panel is `notify_history` (list `notify_history_list`, button `notify_clear`). The bot's `send`
rejects an unknown level; errors are `error: usage ...`, `error: unknown level`, `error: bad id`,
`error: no toast N`, `error: bad seconds`.

### Model viewer (`shell/model/model_viewer.gd`, extends `SubViewportContainer`)

`load_model(path) -> Error` (res:// or absolute glTF/GLB, via the asset registry id or a path),
`fit_camera()`, `set_spin(rad_per_s)`, `orbit(dyaw_deg, dpitch_deg)` (pitch clamped to -80..80), `zoom(f)` (above 1 moves
closer, clamped to the fitted distance /4..x4), `clear()`; mouse drag orbits and wheel zooms through the same calls.
A failed load also clears the previous model (`path` is then `""`). Signals `model_loaded(path)`, `model_failed(path, err)`.
State: `path, meshes, aabb, spin, yaw, pitch, distance` (degrees). Bot: `load <id|path> | orbit <dyaw> <dpitch> | zoom <f> | spin <r> | fit | state`;
every success replies with the state lines.

### Apps and assets

`apps.json`: `[{id, title, icon, scene, size: [w, h], dock, builtin?}]` in dock order (monitor,
network, connection, tools, mail, missions, browser, gateway, market, then the two prototype
windows `classic` "Classic gateway" and `hardware` "Hardware (3D)" with `builtin: true`, then
`settings` with `dock: false`, opened from the menu bar).
`scene` may be empty (placeholder window until the app's PR); `icon` is an id under `icons` in the
asset manifest (`classic` uses `terminal`). Apps with a scene so far: `mail`
(`res://scripts/apps/mail_app.tscn`) and `missions` (`res://scripts/apps/missions_app.tscn`), also
listed under `scenes` in the manifest; bot `ui app mail|missions [rows | open <row>]` (and
`ui mail|missions [open <row>]` in `main.gd`, which opens the window first). `main.gd` sets the
Mail dock badge and a toast on `message.received` (`GODOT.md`, "Native apps").
`app_registry.gd` (RefCounted): `load(path := "res://shell/apps/apps.json") -> Error` (keeps valid
entries; duplicate ids, missing or mistyped fields go into `errors`), `apps() -> Array[Dictionary]`
(`size` as `Vector2i`, `builtin` defaulted to false), `get_app(id)` (`{}` if unknown), `has(id)`,
`placeholder_content(id) -> Control` (centred Label `placeholder_<id>`, "<title> is coming in a
later update"). Bot: `list` (id|title|scene|dock) | `show <id>` (key=value) | `errors` (one per
line, then `errors=N`). `manifest.json`: `{models: {id: path}, icons: {...}, scenes: {...}}`.
`tools/ci/check-godot-assets.sh` checks that every manifest entry exists and every glTF parses.

`assets/asset_registry.gd` (extends `RefCounted`): `load(path := "res://assets/manifest.json") -> Error`,
`resolve(kind, id) -> String` (`""` if unknown), `ids(kind)`, `kinds()`, `validate() -> PackedStringArray`
(missing files, glTF/GLB that `GLTFDocument` can't parse, icons that don't load as a PNG/WebP/JPEG),
`load_icon(id) -> Texture2D` (reads the file into an `ImageTexture`, imported or not; null if unknown),
static `load_image(path)`, `check_icon(path)`. Bot: `list [kind]` (`kind|id|path` lines) |
`resolve <kind> <id>` (`path=...`) | `validate` (one problem per line, then `problems=N`).
The model viewer resolves bare ids through it (`load_model("terminal")`).

**Icons:** `assets/icons/<id>.png`, 256x256 squircle tiles (vivid per-app gradient from
`MAC_COLOURS`, soft highlight, baked shadow, white glyph), drawn by `tools/art/zephyr_icons.py
--png-dir godot/project/assets/icons --size 256` (`--style glass` = the older accent-tinted art;
rerun after changing a colour or glyph, then `--import` and commit the `.png` and `.png.import`
files; imports generate mipmaps) and listed under `icons`.

**Adding a model:**
1. Put a glTF 2.0 file (`.gltf` with embedded buffers, or `.glb`) in `godot/project/models/`. Only
   original or licence-cleared art; the procedural ones come from `tools/art/rack_gltf.py` and
   `tools/art/terminal_gltf.py` (rerun the script, commit the output). Commit the `.import` file Godot
   writes next to it, like `rack.gltf.import`.
2. Add `"<id>": "res://models/<file>"` under `models` in `godot/project/assets/manifest.json`.
3. Run `tools/ci/check-godot-assets.sh` (uses `GODOT_BIN`, default
   `build/godot/Godot_v4.4.1-stable_linux.x86_64`; optional argument: another manifest). It prints
   each problem and `problems=N` and exits 1 on any. Then try it: `ui model load <id>`.

### Settings (`shell/settings/`)

`settings_store.gd` (RefCounted, `signal changed(key)`). Keys, in `list` order:

| Key | Type | Default | Valid |
|---|---|---|---|
| `ui_scale` | float | 1.0 | 0.75..2.0 |
| `font_scale` | float | 1.0 | 0.8..1.6 |
| `theme` | string | `light` | `light`, `dark`, `high_contrast` (old files keep their value) |
| `reduce_motion` | bool | false | |
| `toast_seconds` | float | 5.0 (`Tokens.TOAST_SECONDS`) | 0..30 |
| `remember_layout` | bool | true | |
| `dock_magnify` | bool | false | (stored; the dock does not read it yet) |
| `ui_scale_auto` | bool | true | match the screen's scale (hiDPI, below) |

API: `get_value(key)`, `set_value(key, value) -> String` (`""` or the reason; accepts typed values
or bot text such as `"1.5"`, `"on"`; out-of-range values are refused, not clamped; floats snap to
0.01; `changed` fires only when the value moves), `reset()` (defaults and layout cleared),
`load(path := "user://shell_settings.json") -> Error` (missing file = defaults; bad values keep
their default and go into `errors`; non-JSON = `ERR_PARSE_ERROR`), `save() -> Error` (to the loaded
path, atomically: `<path>.tmp`, flush, close, rename over the target), `record_window(id, rect,
minimized)`, `save_layout(wm)` (every open window), `layout_for(id)` (`{pos, size, minimized}` or
`{}`), `layout_ids()`. File: `{"version": 1, "settings": {...}, "layout": {id: {pos: [x, y],
size: [w, h], minimized}}}`. (`get`/`set` are named `get_value`/`set_value`: Object's can't be
overridden.)

Desktop: owns `desktop.settings`. The path is `desktop.settings_path` (set before `add_child`, for
tests), else env `UPLINK_SHELL_SETTINGS`, else `user://shell_settings.json`;
`tools/dev/godot-test.sh` points the env at a temp file so test runs never touch the player's file.
`apply_settings()` rebuilds the theme with `ShellTheme.build_with({font_scale, theme})` (font sizes
scaled; `high_contrast` swaps colours for the `HC_*` tokens in `tokens.gd` and widens focus rings
to `HC_FOCUS_W`; `build()` is `build_with({})`), sets the window's `content_scale_factor` to
`ui_scale` (or, with `ui_scale_auto`, the hiDPI factor below times `ui_scale`; the WM still clamps
to its own rect), `Tokens.reduce_motion` (notifications skip their
fade-in; any new tween should check it) and the notification centre's `default_seconds`. With
`remember_layout`, `open_app` reuses a window's saved rect unless the caller passes `pos` or
`size`; moves, resizes and minimises are recorded and saved 0.5 s later, a close or leaving the
tree saves at once. Settings window: menu bar button `btn_settings` opens app `settings`
(`settings_panel.gd`: macOS System Settings layout, `margin` > `form` > `section_<id>` (SectionLabel)
+ `group_<id>` (GroupBox card: appearance, motion, notifications, windows) > `rows` > `row_<key>`
(label | control | right-aligned `val_<key>` ValueLabel with tabular digits; sliders only, switches
and the pop-up show their own state); controls `set_<key>` (HSlider, CheckButton switch,
OptionButton), `btn_reset`, `btn_save` (AccentButton)); it writes the store and follows store changes.

hiDPI (`shell/settings/display_scale.gd`): the project stretches canvas items from 1440x900, so
everything renders at the window's device pixels. With `ui_scale_auto` the effective scale
(stretch x `content_scale_factor`) follows the screen like macOS: `screen_get_scale()` where the OS
reports one (Retina, Wayland), Windows' effective DPI / 96 (150% = 1.5), on X11 only clear hiDPI
panels (DPI >= 192 = 2, >= 144 = 1.5); snapped to 0.25; never less than `AUTO_MIN_LOGICAL` logical
pixels on screen. A default-sized window on a hiDPI screen is grown to keep its physical size at
startup. Env `UPLINK_SCREEN_SCALE=<n>` overrides the detected scale (screenshots, bots); headless
runs treat auto as off unless it is set. `ShellTheme.set_display_scale(eff)` switches fonts to
greyscale AA without hinting from `FONT_GRAY_AT` (LCD + light hinting below). Between whole scales
(125%, 150%, 175%) the root window and every popup snap 2D vertices to device pixels
(`DisplayScale.pixel_snap`, `apply_pixel_snap`): canvas_items stretch otherwise puts each glyph
at a fraction of a pixel and the linear filter smears it (soft text, faint edge columns that
read as clipped). Whole scales keep sub-pixel motion. Procedural widgets
are painted at `Tokens.ICON_OVERSAMPLE` x with mipmaps and the project's default canvas filter is
linear-with-mipmaps (icon PNGs import with mipmaps, `test_shell_icons.gd` checks), so art is sharp
at 2x and smooth at 1x. `look_shot.gd --scale=2` (with `--resolution 2880x1800`) renders a 2x screen.

Bot: `ui settings list` (`key=value` lines, bools as 1/0) | `get <key>` | `set <key> <value>`
(prints the stored `key=value`) | `reset` | `save` (`saved=<path>`) | `path` (`path=`, `exists=0|1`);
failures start with `error: `. `ui app settings state` lists what the form shows.
`ui settings scale`: `auto=` (setting), `auto_active=`, `screen_scale=`, `stretch=`,
`content_scale_factor=`, `effective=`, `window=WxH`, `logical=WxH`, `pixel_snap=0|1`.

## 2D and 3D

Apps mix 2D UI with glTF models through four pieces in `shell/model/` (suite
`tests/test_shell_compose.gd`; windowed check `godot/project/tools/compose_shot.gd`, run under
`xvfb-run -a -s "-screen 0 1440x900x24" $GODOT_BIN --path godot/project --rendering-driver opengl3
-s res://tools/compose_shot.gd [-- --out=/tmp/compose.png]`).

- **Thumbnail** (`model_thumbnail.gd`, `TextureRect`): `t.setup(id_or_path, px)` builds an offscreen
  `SubViewport` (own world, transparent, `UPDATE_ONCE`) framed so the model's AABB fills a fixed
  three-quarter view. After the first drawn frame the image is copied to an `ImageTexture` and the
  viewport freed (`keep_viewport = true` keeps it live); signal `rendered`, `ready_texture()`.
  Headless nothing is drawn: `rendered` still fires and `state()` reports `meshes`. Bot: `state`
  (`model= path= meshes= size= ready= baked=`).
- **Desktop backdrop** (`scene3d_layer.gd`, child `scene3d` of the desktop, between `background` and
  `wm`, mouse IGNORE, faded by `BACKDROP_ALPHA`): off by default (hidden, viewport not updated).
  `set_enabled(true)` loads `server_room` if nothing is loaded; `load_scene(id)` takes an id under
  `scenes` (falling back to `models`) or a path; a `.tscn` is accepted only when its root is a
  `Node3D`. The camera orbits slowly (`set_orbit(rad_per_s)`) and tilts with the mouse
  (`set_parallax(deg)`, 0 = off); glTF animations loop. Bot: `ui scene3d on | off | load <id|path>
  | clear | orbit <rad_per_s> | parallax <deg> | state` (`enabled= scene= path= meshes= yaw= orbit=
  parallax=`).
- **Markers** (`model_overlay.gd`, child `markers` of a viewer): `viewer.add_marker(id, anchor, text)`
  with a `Vector3` in model space or a node name (a mesh anchors at its AABB centre, looked up again
  each frame). Nodes `marker_<id>` > `dot` + `label`, placed with `Camera3D.unproject_position`;
  hidden while the anchor is behind the camera, outside the viewer or missing.
  `remove_marker(id)`, `update_markers()`.
- **Viewer picking** (`model_viewer.gd`): `pick(pos)` returns the nearest mesh name under a
  viewer-local point ("" for none; a camera ray against each mesh AABB, then its triangles); a left
  click without a drag emits `mesh_clicked(name)`. `highlight(mesh)` tints one mesh with a `FOCUS`
  overlay material (`""` clears, false for an unknown mesh); `mesh_names()`; optional glTF
  animations: `animations()`, `play_animation(name)` (`ERR_UNAVAILABLE` without an
  `AnimationPlayer`). Shared statics: `instantiate_gltf(file)`, `aabb_of(root)`.
  Bot (`ui model ...`): `meshes` (one per line) | `pick <x> <y>` / `click <x> <y>` (`mesh=`) |
  `highlight <mesh>|off` (`highlight=`) | `anims` | `play <name>` / `stop` (`animation=`) |
  `markers` / `mark <id> <node|x,y,z> [text]` (one `id|x|y|visible` line each) | `unmark <id>`
  (`removed=`); `state` adds `highlight= animation= markers=`.

The backdrop model `models/server_room.gltf` (floor grid, two rack rows with LEDs, a beacon with the
animations `idle` and `pulse`) comes from `tools/art/server_room_gltf.py` and is listed under both
`scenes` and `models`.
