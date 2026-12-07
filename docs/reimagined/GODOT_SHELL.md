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
| `shell/model/` | `model_viewer.gd` (glTF in a 2D window: load, fit, orbit, spin) | `ui model` |
| `shell/apps/` | `apps.json` (the app list) and `app_registry.gd` | `ui apps` |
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

Stable API for apps: `open_app`, `toggle_app`, `register_content`, `wm.window/focus/close`,
`notify.notify`, `dock.set_badge`, `assets.resolve/load_icon`, the model viewer, `tokens.gd`.
Changing these is a breaking change: update this file and tell the app threads.

## Component interfaces

### Window manager (`shell/wm/window_manager.gd`, extends `Control`, full-rect)

```
open(id, title, content: Control = null, opts := {}) -> Control   # opts: pos, size, accent, min_size, resizable, closable
window(id) -> Control               # null if not open (not get_window: Node.get_window() exists)
close(id) -> bool
focus(id) -> bool                   # raises to the top, marks focused (restores a minimised window)
minimize(id) -> bool / restore(id) -> bool
move(id, pos: Vector2) / resize(id, size: Vector2)   # clamped to the desktop and min size
ids() -> PackedStringArray          # bottom to top
focused() -> String                 # "" when no visible window
cycle() -> String                   # focus the lowest visible unfocused window (alt-tab)
state() -> Dictionary               # count, focused, order, windows: {id: {title, visible, focused, rect}}
signals: window_opened(id), window_closed(id), window_focused(id), window_minimized(id), window_restored(id)
bot: list | open <id> [title...] | close <id> | focus <id> | min <id> | restore <id> | move <id> <x> <y> | resize <id> <w> <h> | drag <id> <dx> <dy> | cycle | state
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
- Bot replies: `list` gives one `id|visible|focused|x,y,w,h|title` line per window, visible and focused as 0/1 (bottom to top,
  empty when none); `open`, `focus`, `min`, `restore`, `move`, `resize`, `drag` answer that window's
  line; `close` answers `closed=<id>`; `cycle` answers `focused=<id>`; `state` answers
  `count=`, `focused=`, `order=a,b,c` lines. Errors: `error: no window '<id>'`, `error: bad number '<s>'`,
  `error: usage: ...`, `error: no visible window` (cycle), `error: unknown wm command '<word>'`.

A `shell_window.gd` window: glass backdrop (`glass`, `res://shaders/glass.gdshader`), accent border
(`frame`, `StyleBoxFlat`; focused: `FOCUS` colour, double width), title bar (`title_bar` with
`title`, `btn_min`, `btn_close`), resize grip (`grip`, bottom-right), content container (`content`,
`content()`). Signals to the manager: `focus_requested`, `close_requested`, `minimize_requested`,
`move_requested(pos)`, `resize_requested(size)`. Title-bar and grip drags call `drag_by(delta)` /
`resize_by(delta)`, the same functions the bot's `drag` uses, so tests can emit `gui_input` events
and get the same result.

### Theme (`shell/theme/shell_theme.gd`)

A dark glass look: translucent navy surfaces over the gradient desktop, hairline white borders,
rounded corners, a cyan focus ring. Every value comes from `tokens.gd`:

- Colours: `SURFACE` (panels, dock, toasts), `SURFACE_RAISED` (buttons, title bars, tooltips),
  `SURFACE_HOVER`, `SURFACE_PRESSED` (pressed buttons, input fields), `SELECTION`, `BORDER`,
  `FOCUS`, `TEXT` / `TEXT_DIM` / `TEXT_DISABLED` / `TEXT_INVERSE`, `SCRIM` (shadows), status
  `INFO` / `SUCCESS` / `WARNING` / `DANGER`, per-app `ACCENTS` (`Tokens.accent(id)`).
- Sizes: `SPACE_*` (padding), `RADIUS_S/M/L`, `BORDER_W`, `FOCUS_W`, `SHADOW`, `SCROLLBAR_W`,
  `FONT_S/M/L/XL` (default font size `FONT_M`), bar and button sizes. Timings: `ANIM_*`, `TOAST_SECONDS`.

`static build() -> Theme` styles Button, OptionButton, MenuButton, CheckBox, Label, PanelContainer,
Panel, LineEdit, TextEdit, ItemList, Tree, ScrollContainer, V/HScrollBar, ProgressBar, PopupMenu,
TooltipPanel/TooltipLabel, TabContainer and Godot's MenuBar. Type variations (set
`theme_type_variation`):

| Variation | Base | Use |
|---|---|---|
| `TitleBar` | PanelContainer | window title bar (raised, top corners rounded, bottom hairline) |
| `DockButton` | Button | dock buttons (flat until hovered, `FONT_S`; accent font colour per app) |
| `Toast` | PanelContainer | notification card (glass with shadow) |
| `MenuBarPanel` | PanelContainer | top menu bar strip (flat `SURFACE`, bottom hairline) |
| `HeaderLabel` | Label | headings (`FONT_L`) |
| `DimLabel` | Label | secondary text (`FONT_S`, `TEXT_DIM`) |

The menu bar variation is `MenuBarPanel`, not `MenuBar`: `MenuBar` is a built-in Godot class and
`Theme` refuses it as a variation name (a PanelContainer using it silently gets the default panel).

`main.gd` sets the theme on the root Control so every app inherits it. Components still may set
colour overrides, but only to token values (for example an app accent).
Bot (`static bot(args, root = null)`): `ui theme` / `ui theme tokens` lists every token as
`NAME=value` (colours `#rrggbbaa`, dictionaries as `ACCENTS.mail=...`); `ui theme check` walks
`root` and prints `path|override|#rrggbbaa` for each font colour override that is not a token
colour, then `violations=N`.

### Dock (`shell/dock/dock.gd`, extends `PanelContainer`, bottom-centre)

```
setup(apps: Array[Dictionary], icon_for: Callable = Callable())
                                    # one button per app with dock == true, in order; rebuilds.
                                    # icon_for(icon_id) -> Texture2D|null (desktop passes assets.load_icon):
                                    # an app whose icon resolves gets an icon-only DOCK_ICON_BUTTON, title as
                                    # tooltip; no resolver (or null) = text button. has_icon(id)
set_running(id, bool)               # small accent bar under the button
set_focused(id)                     # brighter, wider, thicker bar; "" clears
set_badge(id, n)                    # hidden at 0, "99+" above 99
ids(), has_app(id), get_button(id), is_running(id), focused(), badge(id)
state() -> {count, ids, running: PackedStringArray, focused, badges: {id: n}}
signal app_pressed(id)
bot: list (id|running|focused|badge|title) | click <id> | badge <id> <n> | state (count=, running=a,b, focused=, icons=N buttons with an icon)
```
Nodes: `slot_<id>` > `dock_<id>` (Button in `Tokens.accent(id)`, tooltip = title, holds Label
`badge_<id>`) + `run_<id>` (ColorRect marker, transparent when not running). The bot's `click`
emits the Button's `pressed`, the same path as a real click. The dock does not open windows
itself: `main.gd` connects `app_pressed` to the window manager.

### Notifications (`shell/notify/notification_center.gd`, extends `Control`, full-rect)

```
notify(title, body := "", level := "info", opts := {}) -> int   # level: info, success, warning, danger (unknown -> info)
                                    # opts: seconds (default TOAST_SECONDS, 0 = sticky), app (accent border)
dismiss(id) -> bool                 # close button: removes the toast, emits dismissed
activate(id) -> bool                # click on the toast: dismisses, marks read, emits activated
advance(seconds)                    # expiry clock; _process(delta) calls it unless auto_advance = false
clear()                             # dismisses every toast and empties the history (panel "Clear" button)
visible_ids() -> PackedInt32Array   # newest first;  remaining(id) -> float
history() -> Array[Dictionary]      # oldest first, last 50: {id, title, body, level, app, time, read}
unread_count() -> int
set_panel_open(bool) / toggle_panel() -> bool / is_panel_open()   # opening marks all read
state() -> Dictionary               # visible, history, unread, last, panel
signals: notified(id), dismissed(id), activated(id)
bot: send <level> <title>[|body] -> id=N | list -> id|level|remaining|title ("-" when sticky)
     | history -> id|level|read(0/1)|title | dismiss <id> | activate <id> | advance <seconds> -> visible=N
     | clear -> cleared=N | panel -> panel=0/1 | state -> visible= history= unread= last= panel=
```
The overlay ignores the mouse; only toasts and the panel take it. Toasts (`toast_<id>`, close
button `toast_close_<id>`, level-coloured `toast_stripe`) stack top-right under the menu bar,
newest on top; at most 4 are visible, older ones leave the screen (emitting `dismissed`) but stay
in history. Expiry is deterministic (no timers); the fade-in tween is cosmetic. The history side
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
windows `classic` "Classic gateway" and `hardware` "Hardware (3D)" with `builtin: true`).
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

**Icons:** `assets/icons/<id>.png`, 64x64, drawn by `tools/art/zephyr_icons.py --png-dir
godot/project/assets/icons --size 64` (tinted with the `tokens.gd` accents; rerun after changing an
accent, then `--import` and commit the `.png` and `.png.import` files) and listed under `icons`.

**Adding a model:**
1. Put a glTF 2.0 file (`.gltf` with embedded buffers, or `.glb`) in `godot/project/models/`. Only
   original or licence-cleared art; the procedural ones come from `tools/art/rack_gltf.py` and
   `tools/art/terminal_gltf.py` (rerun the script, commit the output). Commit the `.import` file Godot
   writes next to it, like `rack.gltf.import`.
2. Add `"<id>": "res://models/<file>"` under `models` in `godot/project/assets/manifest.json`.
3. Run `tools/ci/check-godot-assets.sh` (uses `GODOT_BIN`, default
   `build/godot/Godot_v4.4.1-stable_linux.x86_64`; optional argument: another manifest). It prints
   each problem and `problems=N` and exits 1 on any. Then try it: `ui model load <id>`.
