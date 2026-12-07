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

`apps.json`: `[{id, title, icon, scene, size, dock}]`, `scene` may be empty (placeholder window
until the app's PR). `manifest.json`: `{models: {id: path}, icons: {...}, scenes: {...}}`.
`tools/ci/check-godot-assets.sh` checks that every manifest entry exists and every glTF parses.

`assets/asset_registry.gd` (extends `RefCounted`): `load(path := "res://assets/manifest.json") -> Error`,
`resolve(kind, id) -> String` (`""` if unknown), `ids(kind)`, `kinds()`, `validate() -> PackedStringArray`
(missing files, glTF/GLB that `GLTFDocument` can't parse). Bot: `list [kind]` (`kind|id|path` lines) |
`resolve <kind> <id>` (`path=...`) | `validate` (one problem per line, then `problems=N`).
The model viewer resolves bare ids through it (`load_model("terminal")`).

**Adding a model:**
1. Put a glTF 2.0 file (`.gltf` with embedded buffers, or `.glb`) in `godot/project/models/`. Only
   original or licence-cleared art; the procedural ones come from `tools/art/rack_gltf.py` and
   `tools/art/terminal_gltf.py` (rerun the script, commit the output). Commit the `.import` file Godot
   writes next to it, like `rack.gltf.import`.
2. Add `"<id>": "res://models/<file>"` under `models` in `godot/project/assets/manifest.json`.
3. Run `tools/ci/check-godot-assets.sh` (uses `GODOT_BIN`, default
   `build/godot/Godot_v4.4.1-stable_linux.x86_64`; optional argument: another manifest). It prints
   each problem and `problems=N` and exits 1 on any. Then try it: `ui model load <id>`.
