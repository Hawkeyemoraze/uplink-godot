# Godot front end (prototype gate)

The plan: keep the licensed C++ game (world, generators, story) and move its front end to
Godot 4, one ZephyrOS app at a time, so the desktop can mix 2D and 3D. **Rule: the game and every
feature must be testable by a bot** (bot commands, a headless smoke check, a scenario).

## Pieces

| Piece | Where | What |
|---|---|---|
| Core library | `libuplink_core.so` (CMake option `UPLINK_BUILD_CORE`, on for Linux) | The whole game, built once as position-independent objects and linked into both `uplink` and the library |
| C API | `uplink/src/reimagined/coreapi/uplink_core.h` | `uc_init`, `uc_step` (one frame), `uc_execute` (any bot command from `BOT.md`), `uc_frame` (RGBA capture), mouse and key input |
| Command layer | `uplink/src/reimagined/cmd/`, `COMMANDS.md` | Named JSON commands and a typed event stream: the only way Godot screens read and change the game. `uc_command`, `uc_events`; `UplinkCore.command`, `events`; `scripts/core_client.gd` |
| Engine hooks | `lib/gucci/gucci_sdl.cpp`, `uplink/src/uplink.cpp` | `GciMainLoopStep` (the old loop body), frame capture before present, `UPLINK_HIDDEN_WINDOW`, `RiCoreInit` (the start-up of `RunUplink` without the loop) |
| Core test | `tests/coreapi/core_api_test.cpp`, `tools/ci/coreapi-linux.sh` | New agent, state, unknown command, frame capture, all through the C API with a hidden window |
| Godot extension | `godot/src/` (godot-cpp, `godot/SConstruct`) | `UplinkCore` node: `start`, `step`, `execute`, `get_frame`, `mouse`, `key` |
| Desktop shell | `godot/project/shell/` (`docs/reimagined/GODOT_SHELL.md`) | Theme and design tokens, window manager, dock with app icons, notifications, glTF model viewer, app list (`apps.json`) and asset manifest (`assets/manifest.json`, checked by `tools/ci/check-godot-assets.sh`). `main.gd` adds the two built-in windows: the classic game (input passed through; a player's run starts with it closed, `--classic` opens it, tests and bot runs keep it open) and the 3D hardware view |
| Native apps | `godot/project/scripts/apps/` | Shell apps (`GODOT_SHELL.md`, "Adding an app") built on `CoreClient` only: `mail_app.tscn` and `missions_app.tscn` are the `scene` of `mail` and `missions` in `shell/apps/apps.json`, so the dock opens them in shell windows `win_mail` / `win_missions`; `shell_ready(desktop)` hands over `desktop.client`. **Mail** (`mail_app.gd`): `messages.list` rows (from, subject, date), reading pane from `message.read`. **Missions** (`missions_app.gd`): `missions.list` rows (employer, pay, description), details pane. Lists are re-read on `message.*` / `mission.*` / `session.*` events and resyncs, never per frame. `main.gd` raises a toast and the Mail dock badge on `message.received` while Mail is not focused (focusing Mail clears it). Tests `tests/test_apps.gd` (scenes alone, stand-in client, no core), `tests/test_apps_core.gd` (real core), smoke checks in `_smoke_apps()` |
| Godot bot | `bot()` in `godot/project/scripts/main.gd` | `ui list`, `ui click <dock_id>`, `ui state`, `ui open <app>`, `ui cmd <name> [json]`, `ui events [prefix]`, `ui status`, `ui mail` / `ui missions` (open the app if needed; `rows=<n> selected=<row>`, then `row\|index\|...` as the app shows them (Mail newest first: row 0 is the newest, `index` its `messages.list` index); `ui mail open <row>` header and body, `ui missions open <row>` details; also `ui app mail\|missions [rows\|open <row>]`), and `ui wm|dock|notify|model|apps|assets|theme ...` for each shell piece; any other line goes to the core. `UPLINK_GODOT_BOT_DIR` polls `cmd.txt` / writes `reply.txt` like the classic bot |
| Game menu bar | `godot/project/scripts/game_bar.gd`, `speed_control.gd` (main.gd adds them to the shell menu bar) | Trace alarm pill "Trace 42% · 18 s" while a trace runs (`trace.*`, `trace.state`; pulses past 75% or with 8 s left; click raises the Trace Tracker when Trace_Tracker is owned, else Connection), toasts when a trace starts and when the link is cut (`connection.lost`: traced or by the remote host), the game speed control (pause, normal, fast, mega fast; mega fast only while not connected) also in View, Ctrl+D disconnects. Bot: `ui status` (trace, trace_pct, trace_left, trace_text, trace_urgent, speed, megafast_enabled, last_toast), `ui trace [click]`, `ui speed [0-3]`. The start screen shows a game-over sheet on `game.over` (`ui start gameover`, `ui start newagent`) and marks the lost agent in Continue. Test `tests/test_game_bar.gd` |
| Trace Tracker | `godot/project/apps/tracetracker/` (apps.json `tracetracker`, not in the dock, `"floating": true`) | The Trace_Tracker program as a small floating window; the detail grows with the newest version owned (`software.list`): v1 status (no trace / begun / in progress / imminent / traced), v2 + percent and bar, v3 + seconds left, v4 + the route hop by hop with traced hops (`trace.state` route), v5 + compromised hops and the target response. No Trace_Tracker: says to buy it and opens Uplink services on Software. Opens by itself (without taking focus) when a trace starts and Trace_Tracker is owned, and when a Trace_Tracker task starts (`tools.list`, e.g. Run in Tools); also Window > Trace Tracker and the trace pill. Danger colour, pulses past 75% or with 8 s left; height fits what the version shows. Bot: `ui app tracetracker state\|route\|refresh\|buy`. Test `tests/test_tracetracker_app.gd` |
| Godot unit tests | `godot/project/tests/test_*.gd` (gdUnit4 v5.1.1, fetched pinned by `godot-linux.sh` into `addons/gdUnit4`, not committed) | One shared instance of `main.tscn` per suite (the core starts once per process): extension, frames, dock, toggles, glTF meshes, bot errors, click mapping. The script fails on a parse error or zero tests too, because gdUnit4 then exits 0 |
| Godot smoke | `tools/ci/godot-linux.sh`, CI job "Godot front end + bot smoke" | Downloads Godot 4.4.1 and godot-cpp, builds the extension, runs `--bot-smoke` headless and in an Xvfb window (screenshot artifact `godot-linux`) |
| Godot playtests | `godot/project/scripts/playtests/<name>.gd` (extends `base.gd`: `ui`, `check`, `wait_for`, `route_to`, `take_contract`, `crack_and_log_in`, `copy_home`, `cheat`), `main.gd --playtest=<name>` | Longer bot runs past day one (later contracts, hacking tools, story acts) through the native apps; setup that is not under test may use `cheat <id>`. CI job "Godot playtests" runs every file with `RI_CHEATS=1` (`GODOT_PART=playtests tools/ci/godot-linux.sh`, `GODOT_PLAYTESTS="a b"` for some); a new playtest is only a new file |

## Running it

```
cmake --preset linux && cmake --build --preset linux
tools/ci/coreapi-linux.sh                     # the core alone
tools/ci/godot-linux.sh                       # needs github.com for Godot, godot-cpp, gdUnit4; GODOT_WINDOWED=0 skips the window run
# by hand, after godot-linux.sh built the extension:
build/godot/Godot_v4.4.1-stable_linux.x86_64 --path godot/project -- --game-dir=$PWD/build/linux/bin
```

Windows 11 (Visual Studio 2022 or 2026 with C++, Python with `python -m pip install --user scons`):

```
cmake --preset windows-x64 -DUPLINK_BUILD_CORE=ON          # or windows-x64-vs2026
cmake --build --preset windows-release                     # or vs2026-release
tools\ci\godot-windows.ps1 -BuildDir build\windows-x64     # extension, gdUnit4, bot smoke headless + windowed
# by hand: build\godot\Godot_v4.4.1-stable_win64.exe --path godot\project -- --game-dir=<build>\bin\RelWithDebInfo
```

The script copies `uplink_core.dll` and its DLLs into `godot/project/bin`, gives every run a throwaway
`UPLINK_USER_DIR` (never your `%APPDATA%` saves) and passes `--log-file`: on Windows the core's
`debug.log` writes overwrite the lines Godot printed there, so the smoke results are read from Godot's own log.
Windows-only pitfalls fixed so far: SDL's cached GL context (classic window showed Godot's screen, 3D rack
black), the D3D11 presenter starting in host mode, and a crash on exit when Godot unloaded SDL2.dll while the
core's hidden window was still open (the extension now shuts the core down when it unloads).

The core changes into its game folder (it reads `data/` and `locales/` relative to it) and its
`stdout` goes to `debug.log` in the user folder, so Godot's `print` lines land there too.

## Known limits of the prototype

- Windows runs locally (below) but has no CI job yet; Linux CI covers the Godot side.
- The classic game still renders with its own GL context into a hidden SDL window; Godot shows
  its frames as a texture. Each app moves to a native Godot scene in phase 5.
- Sound still plays through SDL_mixer inside the core.
