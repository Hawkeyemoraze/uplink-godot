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
.\build\windows-x64\bin\RelWithDebInfo\uplink.exe -graphics_fullscreen
```

The first configure builds SDL2, SDL2_mixer, FreeType, FTGL, libtiff and libmikmod
through vcpkg. That takes roughly 10 to 20 minutes once, then it's cached.

**In the Visual Studio IDE instead:** *File → Open → Folder…*, pick the tree, choose
the `windows-x64` configure preset in the toolbar, select `uplink.exe` as the startup
item and press F5. F5 runs windowed (`-graphics_fullscreen` turns fullscreen off).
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
uplink.exe -graphics_fullscreen                     # windowed
uplink.exe !graphics_screenwidth 1280 !graphics_screenheight 1024
uplink.exe +graphics_safemode                        # troubleshooting
```

Saves, options and `debug.log` go to `users\` next to the exe on Windows (that is
original behaviour; moving them to `%APPDATA%` is a planned early fix, see
`WORK_ORDER.md`).

### Build options

| CMake option | Default | Meaning |
|---|---|---|
| `UPLINK_EDITION` | `FULLGAME` | `FULLGAME`, `DEMOGAME` or `TESTGAME` |
| `UPLINK_CHEATS` | `OFF` | Enables the F1 cheat screen (`CHEATMODES_ENABLED`) |
| `UPLINK_WITH_MIKMOD` | `ON` | Play the original `.uni` music via libmikmod |
| `UPLINK_STAGE_DATA` | `ON` | Copy `.dat` files next to the exe after each build |
| `UPLINK_DATA_DIR` | `uplink/bin` | Where the `.dat` files come from |

## 3. Linux (secondary, used for CI-style checks)

```bash
sudo apt install build-essential cmake ninja-build libsdl2-dev libsdl2-mixer-dev \
     libfreetype-dev libftgl-dev libtiff-dev libmikmod-dev libgl-dev libglu1-mesa-dev
cmake --preset linux && cmake --build --preset linux
./build/linux/bin/uplink -graphics_fullscreen
```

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
