# Browser screen panels

The Browser (`apps/browser/browser.gd`) draws the common remote screens itself. Any other
`remote.screen` kind gets a panel: a file `apps/browser/panels/<name>_panel.gd` that
`extends "res://apps/browser/panels/panel_base.gd"` and overrides:

- `kinds()`: the `remote.screen` kinds it draws (`ScreenKind` in `cmd_connection.cpp`).
- `show_screen(screen, first)`: read what the screen needs through `run("<command>")` and draw it.
- `state()`: extra `key=value` lines for `ui app browser state` (after `panel=<kind>`).
  Never rename the Browser's own keys; other suites parse them.
- `bot(words)`: bot words for this screen. Drive the real controls (`press(button, what)`).

The Browser loads every `*_panel.gd` here on its own: adding a panel touches no other file.
Colours only from `Tokens.c("key")` (tests/test_app_palette.gd). Each panel gets a
`tests/test_browser_<name>.gd` suite and a core smoke for its commands.

High-security gates (`highsec_panel.gd`, `cypher_panel.gd`, `voice_panel.gd`, `puzzle_panel.gd`) share
`gate_base.gd` (header, guidance line, progress, tools, Cancel / Proceed and the `gate`, `proceed`,
`cancel`, `tool` bot words) and `gate_art.gd` (glyph tiles, the cypher grid, the voice graph). A panel
may define `claims(screen)` to take only some screens of its kind (the puzzle panel takes the
`reimagined` kind only when `puzzle.view` answers), and `tick()`, which the Browser calls a few times
a second while the same screen stays open. Tests: `tests/test_browser_gates.gd` (stub browser) and
the gate cases in `tests/test_browser_app.gd`.
