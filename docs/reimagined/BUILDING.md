# Building Uplink ReImagined on Windows 11

This replaces the Visual Studio 2005 instructions (`BUILDING.windows.txt`). The old
`.sln`/`.vcproj` files are still in the tree for reference but are no longer used.

## What changed from the Dev CD build

| | Dev CD (2007) | ReImagined |
|---|---|---|
| Build system | VS2005 `.sln` + 12 `.vcproj`, Linux makefiles | One `CMakeLists.txt` + `CMakePresets.json` |
| Compiler | VC++ 8, 32-bit | VS 2022 / 2026 (MSVC v143+), **x64**, C++17 |
| Window/input | SDL 1.2.11 | **SDL2** (only `lib/gucci/gucci_sdl.cpp` touches SDL) |
| Audio | patched SDL_mixer 1.2.7 | **SDL2_mixer** + **libmikmod** for the original `.uni` soundtrack |
| Fonts | gltt 2.5 + FreeType 1.3.1 (Windows), FTGL (Linux) | **FTGL 2.4 + FreeType 2** on every platform |
| Images | libtiff 3.7 | libtiff 4.x |
| Dependencies | prebuilt `.lib`/`.dll` in `contrib/` | **vcpkg** manifest (`vcpkg.json`), pinned baseline |
| Still compiled from `contrib/` | | `tcp4u` (multi-monitor), `irclib` (IRC), `unrar/sha1.cpp` (save checksums) |

Every edit to original Dev CD files is marked with a `ReImagined:` comment. See
`docs/reimagined/devcd-changes.patch` for the full diff.

## 1. One-time setup

1. **Visual Studio 2022 (17.8 or newer) or Visual Studio 2026**, Community is fine.
   In the installer pick the **Desktop development with C++** workload. Make sure
   these components are ticked (they are by default): *MSVC x64/x86 build tools*,
   *Windows 11 SDK*, *C++ CMake tools for Windows*, *vcpkg package manager*.
2. **Git for Windows**: <https://git-scm.com/download/win>
3. **vcpkg**. Either use the copy bundled with Visual Studio (in a *Developer
   PowerShell*, `VCPKG_ROOT` is already set), or install your own:
   ```powershell
   git clone https://github.com/microsoft/vcpkg C:\dev\vcpkg
   C:\dev\vcpkg\bootstrap-vcpkg.bat
   setx VCPKG_ROOT C:\dev\vcpkg
   ```
   Open a new terminal afterwards so `VCPKG_ROOT` is picked up.

## 2. Build

Unzip the tree into a folder of your choice, for example
`C:\Documents\Uplink Project\uplink-reimagined`, then from a **Developer PowerShell
for VS**:

```powershell
cd "C:\Documents\Uplink Project\uplink-reimagined"
cmake --preset windows-x64            # VS 2026 users: --preset windows-x64-vs2026
cmake --build --preset windows-release
.\build\windows-x64\bin\RelWithDebInfo\uplink.exe
```

The first configure builds SDL2, SDL2_mixer, FreeType, FTGL, libtiff and libmikmod
through vcpkg. That takes roughly 10 to 20 minutes once, then it's cached.

**In the Visual Studio IDE instead:** *File → Open → Folder…*, pick the tree, choose
the `windows-x64` configure preset in the toolbar, select `uplink.exe` as the startup
item and press F5. The game starts windowed by default.
Or generate a classic solution: after `cmake --preset windows-x64`, open
`build\windows-x64\UplinkReImagined.sln`.

### Game data

The build copies the `.dat` files from `uplink/bin` (the Dev CD data, v10.0) next to
`uplink.exe`. To use the data from your own installed Uplink instead:

```powershell
cmake --preset windows-x64 -DUPLINK_DATA_DIR="C:/GOG Games/Uplink"
```

vcpkg copies `SDL2.dll`, `SDL2_mixer.dll`, `freetype.dll`, etc. next to the exe
automatically.

### Useful command-line options

Uplink's own option syntax: `-name` turns an option off, `+name` turns it on,
`!name value` sets a number.

```
uplink.exe +graphics_fullscreen                     # fullscreen (borderless, desktop size)
uplink.exe +graphics_fullscreen -graphics_borderless # exclusive fullscreen (display mode switch)
uplink.exe !graphics_screenwidth 1280 !graphics_screenheight 1024
uplink.exe +graphics_safemode                        # troubleshooting
```

### Where your data lives

Saves (`*.usr`), retired agents (`usersold\`), `options`, `debug.log`, screenshots and
crash reports (`ERRORLOG.TXT`, `CRASH.DMP`) go to `%APPDATA%\UplinkReImagined\`
(Linux: `$XDG_DATA_HOME/uplink-reimagined/`, default `~/.local/share/uplink-reimagined/`).

On the first start, saves and options from an older install are **copied** in from
`<exe folder>\users\` (and `%LOCALAPPDATA%\VirtualStore\...` on Windows, `~/.uplink/` on
Linux). Originals are never moved or deleted and existing files in the new folder are never
overwritten. `migration.txt` in the new folder lists what was copied; delete it to run the
copy again.

Overrides: set `UPLINK_USER_DIR` to use another folder, or put an empty `portable.txt`
next to `uplink.exe` to keep the original `users\` folder next to the exe.

### Build options

| CMake option | Default | Meaning |
|---|---|---|
| `UPLINK_EDITION` | `FULLGAME` | `FULLGAME`, `DEMOGAME` or `TESTGAME` |
| `UPLINK_CHEATS` | `OFF` | Enables the F1 cheat screen (`CHEATMODES_ENABLED`) |
| `UPLINK_WITH_MIKMOD` | `ON` | Play the original `.uni` music via libmikmod |
| `UPLINK_STAGE_DATA` | `ON` | Copy `.dat` files next to the exe after each build |
| `UPLINK_DATA_DIR` | `uplink/bin` | Where the `.dat` files come from |

## 3. Linux (cloud containers, CI, headless checks)

**Fresh container or thread workspace? Run the setup script first.** It installs the
compiler, CMake/Ninja/ccache, SDL2, SDL2_mixer, FreeType, FTGL, libtiff, libmikmod,
the GL/GLU headers (the usual "GL/gl.h not found" failure), Mesa software rendering,
xvfb and ImageMagick. It is idempotent and also what CI runs.

```bash
tools/dev/setup-linux.sh --build      # install deps + configure + build (~2 min with 8 cores)
tools/ci/smoke-linux.sh build/linux/bin build/smoke menu saveload   # run smoke modes under Xvfb
./build/linux/bin/uplink              # needs a display; use xvfb-run on a headless box
```

Without `--build` it only installs packages; then `cmake --preset linux && cmake --build --preset linux`.
Smoke modes are listed in `SMOKE_TESTS.md`. Use `SEEDS`/`UPLINK_SEED` to reproduce world-specific crashes.

## What has been verified, and what hasn't

Verified in the prep thread (Ubuntu 24.04, GCC 13, x64):
- the full game and all libraries compile and link with this CMake setup;
- the game boots, renders the intro and registration screens (text via FTGL,
  TIFF images), mouse clicks and keyboard typing (including Backspace and Shift)
  work through the SDL2 layer;
- the original MikMod `.uni` soundtrack is decoded and mixed via libmikmod;
- every Windows-only source file passes a MinGW-w64 x64 syntax check, except the
  two that use MSVC-only `__try/__except` (`uplink.cpp`, `ExceptionHandler.cpp`),
  which MSVC handles.

**Not yet verified:** an actual MSVC build on Windows 11. The first Windows build
is the first task in `WORK_ORDER.md`. Expect a handful of small MSVC-specific
fixes; please paste any errors into the project thread.

Known 64-bit risk to check early: save files are written with raw `fwrite` of
C types. Windows x64 keeps `int` and `long` at 32 bits, so saves should be
compatible, but create an agent, save, quit and reload once to confirm.

---

# Putting the tree in a private GitHub repository

The license forbids distributing the source (see `LICENSE_SUMMARY.md`), so the
repo **must be private**, and you should not add collaborators.

1. Go to <https://github.com/new>.
   - Repository name: `uplink-reimagined` (any name works)
   - Visibility: **Private**
   - Leave *Add a README*, *.gitignore* and *license* **unticked** (the tree has its own).
   - Click **Create repository**.
2. In PowerShell, inside the unzipped tree:
   ```powershell
   cd "C:\Documents\Uplink Project\uplink-reimagined"
   git init -b main
   git config core.autocrlf false        # keep the Dev CD's original line endings
   git add .
   git commit -m "Import Uplink Dev CD source (v10.0) with modern CMake/SDL2 build"
   git remote add origin https://github.com/YOUR-USERNAME/uplink-reimagined.git
   git push -u origin main
   ```
   The push is about 250 MB; the largest file (`world.dat`) is 14 MB, well under
   GitHub's 100 MB per-file limit, so Git LFS isn't needed.
3. Check it on GitHub: the repo page should show a **Private** badge. Under
   *Settings → General* leave visibility private, and don't enable GitHub Pages.
   (Forks of a private repo stay private, but don't fork it to other accounts.)
4. So later project threads can work on the code, attach the repo to the Claude
   project in the project settings (Resources section).

## Playing without rebuilding (prebuilt updates)

Every push to `main` that passes CI uploads a ready-to-play Windows build
(`uplink-windows-x64`: exe, DLLs, game data; no saves) as a private workflow artifact
kept for 30 days. To fetch the newest one, install the GitHub CLI once
(`winget install GitHub.cli`, then `gh auth login`), and double-click
`tools\update\update.bat`. It unpacks into `C:\Documents\Uplink Project\play`
(override with `-PlayDir`). Saves stay in `%APPDATA%` and are never touched.
