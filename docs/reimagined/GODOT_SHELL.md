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

### Dock (`shell/dock/dock.gd`)

`setup(apps: Array[Dictionary])`, `set_running(id, bool)`, `set_focused(id)`, `set_badge(id, n)`.
Signal `app_pressed(id)`. Buttons are named `dock_<id>`. Bot: `list | click <id> | badge <id> <n> | state`.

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
`fit_camera()`, `set_spin(rad_per_s)`, `orbit(yaw, pitch)`, `zoom(f)`, mouse drag orbits and wheel zooms.
State: `path, meshes, aabb, spin, yaw, pitch, distance`. Bot: `load <id|path> | orbit <yaw> <pitch> | zoom <f> | spin <r> | state`.

### Apps and assets

`apps.json`: `[{id, title, icon, scene, size, dock}]`, `scene` may be empty (placeholder window
until the app's PR). `manifest.json`: `{models: {id: path}, icons: {...}, scenes: {...}}`.
`tools/ci/check-godot-assets.sh` checks that every manifest entry exists and every glTF parses.
