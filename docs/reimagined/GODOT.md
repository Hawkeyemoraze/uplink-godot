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
| Desktop shell | `godot/project/shell/` (`docs/reimagined/GODOT_SHELL.md`) | Theme and design tokens, window manager, dock with app icons, notifications, glTF model viewer, app list (`apps.json`) and asset manifest (`assets/manifest.json`, checked by `tools/ci/check-godot-assets.sh`). `main.gd` adds the two built-in windows: the classic game (input passed through) and the 3D hardware view |
| Godot bot | `bot()` in `godot/project/scripts/main.gd` | `ui list`, `ui click <dock_id>`, `ui state`, `ui open <app>`, `ui cmd <name> [json]`, `ui events [prefix]`, `ui status`, and `ui wm|dock|notify|model|apps|assets|theme ...` for each shell piece; any other line goes to the core. `UPLINK_GODOT_BOT_DIR` polls `cmd.txt` / writes `reply.txt` like the classic bot |
| Godot unit tests | `godot/project/tests/test_*.gd` (gdUnit4 v5.1.1, fetched pinned by `godot-linux.sh` into `addons/gdUnit4`, not committed) | One shared instance of `main.tscn` per suite (the core starts once per process): extension, frames, dock, toggles, glTF meshes, bot errors, click mapping. The script fails on a parse error or zero tests too, because gdUnit4 then exits 0 |
| Godot smoke | `tools/ci/godot-linux.sh`, CI job "Godot front end + bot smoke" | Downloads Godot 4.4.1 and godot-cpp, builds the extension, runs `--bot-smoke` headless and in an Xvfb window (screenshot artifact `godot-linux`) |

## Running it

```
cmake --preset linux && cmake --build --preset linux
tools/ci/coreapi-linux.sh                     # the core alone
tools/ci/godot-linux.sh                       # needs github.com for Godot, godot-cpp, gdUnit4; GODOT_WINDOWED=0 skips the window run
# by hand, after godot-linux.sh built the extension:
build/godot/Godot_v4.4.1-stable_linux.x86_64 --path godot/project -- --game-dir=$PWD/build/linux/bin
```

The core changes into its game folder (it reads `data/` and `locales/` relative to it) and its
`stdout` goes to `debug.log` in the user folder, so Godot's `print` lines land there too.

## Known limits of the prototype

- Linux only. Windows needs the core as a DLL (the D3D11 present path) and a Windows extension build.
- The classic game still renders with its own GL context into a hidden SDL window; Godot shows
  its frames as a texture. Each app moves to a native Godot scene in phase 5.
- Sound still plays through SDL_mixer inside the core.
