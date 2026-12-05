# Notes for Claude working in this repo

- **Private, license-restricted source.** Never push, paste, or upload any part of
  this tree anywhere public (public repos, gists, issues on other repos, pastebins,
  web tools). See `docs/reimagined/LICENSE_SUMMARY.md`.
- Read `docs/reimagined/ARCHITECTURE.md` (engine map, conflict hotspots) and
  `docs/reimagined/WORK_ORDER.md` (who owns which hot files in the current wave)
  before changing code.
- **Fresh Linux container? Run `tools/dev/setup-linux.sh --build` first** (installs SDL/GL/GLU
  headers, xvfb, ccache; builds the game). Then run smoke modes with
  `tools/ci/smoke-linux.sh build/linux/bin build/smoke <modes>` before waiting on CI.
- Before editing a hot file (`lib/gucci`, `lib/eclipse`, `app/opengl*`, `missiongenerator.cpp`,
  `worldgenerator.cpp`, ...) read `docs/OWNERSHIP.md` and check open PRs touching it.
- Build: `cmake --preset linux && cmake --build --preset linux` (Linux) or the
  `windows-x64` presets (Windows 11, vcpkg). Target platform is Windows 11 x64.
- Mark every edit to an original Dev CD file with a `ReImagined:` comment.
  New subsystems go in `uplink/src/reimagined/`.
- Most original files use **CRLF** line endings and Latin-1 text. Preserve both
  (no reformatting, no whole-file rewrites, no encoding changes).
- Save format: never insert fields into existing `Save()/Load()`; use the
  extension chunk and your reserved OID / SCREEN_* ranges (from task F0-3).
- New player-visible strings go through the localization function once D1-core exists.
- Generator changes (`world/generator/*`) only appear in **new** profiles.
