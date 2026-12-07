# Godot front end (prototype gate)

The plan: keep the licensed C++ game (world, generators, story) and move its front end to
Godot 4, one ZephyrOS app at a time, so the desktop can mix 2D and 3D. **Rule: the game and every
feature must be testable by a bot** (bot commands, a headless smoke check, a scenario).

## Pieces

| Piece | Where | What |
|---|---|---|
| Core library | `libuplink_core.so` (CMake option `UPLINK_BUILD_CORE`, on for Linux) | The whole game, built once as position-independent objects and linked into both `uplink` and the library |
| C API | `uplink/src/reimagined/coreapi/uplink_core.h` | `uc_init`, `uc_step` (one frame), `uc_execute` (any bot command from `BOT.md`), `uc_frame` (RGBA capture), mouse and key input |
| Engine hooks | `lib/gucci/gucci_sdl.cpp`, `uplink/src/uplink.cpp` | `GciMainLoopStep` (the old loop body), frame capture before present, `UPLINK_HIDDEN_WINDOW`, `RiCoreInit` (the start-up of `RunUplink` without the loop) |
| Core test | `tests/coreapi/core_api_test.cpp`, `tools/ci/coreapi-linux.sh` | New agent, state, unknown command, frame capture, all through the C API with a hidden window |
| Godot extension | `godot/src/` (godot-cpp, `godot/SConstruct`) | `UplinkCore` node: `start`, `step`, `execute`, `get_frame`, `mouse`, `key` |
| Prototype desktop | `godot/project/` | Menu bar, dock (the planned app order plus Classic and 3D toggles), a glass window showing the classic game with input passed through, a 3D window with `models/rack.gltf` (drawn by `tools/art/rack_gltf.py`) |
| Godot bot | `bot()` in `godot/project/scripts/main.gd` | `ui list`, `ui click <button>`, `ui state`; any other line goes to the core. `UPLINK_GODOT_BOT_DIR` polls `cmd.txt` / writes `reply.txt` like the classic bot |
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
