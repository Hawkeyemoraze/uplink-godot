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

## Component interfaces

### Window manager (`shell/wm/window_manager.gd`, extends `Control`, full-rect)

```
open(id, title, content: Control = null, opts := {}) -> Control   # opts: pos, size, accent, min_size, resizable, closable
get_window(id) -> Control           # null if not open
close(id) -> bool
focus(id) -> bool                   # raises to the top, marks focused
minimize(id) -> bool / restore(id) -> bool
move(id, pos: Vector2) / resize(id, size: Vector2)   # clamped to the desktop and min size
ids() -> PackedStringArray          # bottom to top
focused() -> String
signals: window_opened(id), window_closed(id), window_focused(id), window_minimized(id), window_restored(id)
bot: list | open <id> [title] | close <id> | focus <id> | min <id> | restore <id> | move <id> <x> <y> | resize <id> <w> <h> | drag <id> <dx> <dy> | state
```
A `shell_window.gd` window: glass backdrop (`res://shaders/glass.gdshader`), accent border,
title bar (drag to move, minimise and close buttons), resize grip, content container
(`content()`), focus ring. Real mouse drags and the bot's `drag` take the same code path.

### Theme (`shell/theme/shell_theme.gd`)

`build() -> Theme` from tokens (Button, Label, PanelContainer, LineEdit, ItemList, ScrollContainer,
ProgressBar, TooltipPanel, plus type variations `TitleBar`, `DockButton`, `Toast`, `MenuBar`).
`main.gd` sets it on the root Control so every app inherits it.
Bot: `ui theme` lists token names and values; `ui theme check` reports any shell node with a
colour override that is not a token value.

### Dock (`shell/dock/dock.gd`, extends `PanelContainer`, bottom-centre)

```
setup(apps: Array[Dictionary])      # one button per app with dock == true, in order; rebuilds
set_running(id, bool)               # small accent bar under the button
set_focused(id)                     # brighter, wider, thicker bar; "" clears
set_badge(id, n)                    # hidden at 0, "99+" above 99
ids(), has_app(id), get_button(id), is_running(id), focused(), badge(id)
state() -> {count, ids, running: PackedStringArray, focused, badges: {id: n}}
signal app_pressed(id)
bot: list (id|running|focused|badge|title) | click <id> | badge <id> <n> | state (count=, running=a,b, focused=)
```
Nodes: `slot_<id>` > `dock_<id>` (Button in `Tokens.accent(id)`, tooltip = title, holds Label
`badge_<id>`) + `run_<id>` (ColorRect marker, transparent when not running). The bot's `click`
emits the Button's `pressed`, the same path as a real click. The dock does not open windows
itself: `main.gd` connects `app_pressed` to the window manager.

### Notifications (`shell/notify/notification_center.gd`)

`notify(title, body := "", level := "info", opts := {}) -> int` (level: info, success, warning,
danger; opts: seconds, app). Toasts stack top-right, expire after `TOAST_SECONDS`, click to dismiss,
history keeps the last 50. Signals `notified(id)`, `dismissed(id)`.
Bot: `send <level> <title>[|body] | list | history | dismiss <id> | clear | state`.

### Model viewer (`shell/model/model_viewer.gd`, extends `SubViewportContainer`)

`load_model(path) -> Error` (res:// or absolute glTF/GLB, via the asset registry id or a path),
`fit_camera()`, `set_spin(rad_per_s)`, `orbit(yaw, pitch)`, `zoom(f)`, mouse drag orbits and wheel zooms.
State: `path, meshes, aabb, spin, yaw, pitch, distance`. Bot: `load <id|path> | orbit <yaw> <pitch> | zoom <f> | spin <r> | state`.

### Apps and assets

`apps.json`: `[{id, title, icon, scene, size: [w, h], dock, builtin?}]` in dock order (monitor,
network, connection, tools, mail, missions, browser, gateway, market, then the two prototype
windows `classic` "Classic gateway" and `hardware` "Hardware (3D)" with `builtin: true`).
`scene` may be empty (placeholder window until the app's PR); `icon` is empty until the icons land.
`app_registry.gd` (RefCounted): `load(path := "res://shell/apps/apps.json") -> Error` (keeps valid
entries; duplicate ids, missing or mistyped fields go into `errors`), `apps() -> Array[Dictionary]`
(`size` as `Vector2i`, `builtin` defaulted to false), `get_app(id)` (`{}` if unknown), `has(id)`,
`placeholder_content(id) -> Control` (centred Label `placeholder_<id>`, "<title> is coming in a
later update"). Bot: `list` (id|title|scene|dock) | `show <id>` (key=value) | `errors` (one per
line, then `errors=N`). `manifest.json`: `{models: {id: path}, icons: {...}, scenes: {...}}`.
`tools/ci/check-godot-assets.sh` checks that every manifest entry exists and every glTF parses.
