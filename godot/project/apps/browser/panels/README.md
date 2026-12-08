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
