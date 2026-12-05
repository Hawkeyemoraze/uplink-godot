# Tutorial and manual (C6-b)

Code: `uplink/src/reimagined/tutorial/`. Design: `design/C6_DIFFICULTY_TUTORIAL.md`.
Unit tests: `tests/reimagined/test_manual.cpp` (`ri_c6b_tests`). Smoke mode: `manual`.

## The manual (landed first)

A toolbar button **Manual** opens a screen in the right-hand panel. The title closes it, the second
row cycles **Software / Hardware / Screens / Systems**, `^` `v` scroll. Click an entry to read it,
**Back to the list** returns. The software shop's description pane has a **Manual** button that opens
the entry of the selected item.

### Where the text comes from (`manualdata.h`)

* `data/manual/*.json`: `{ "format": 1, "topics": [ { "id", "category", "title", "lines": [...] } ] }`.
  Used for hardware (`hw.cpu`), screens (`screen.map`) and systems (`sys.trace`).
* A `"manual": [ "line", ... ]` field on a **software** row (`data/software/*.json`) becomes topic
  `sw.<name>`; on a **hardware** row (`data/hardware/*.json`) topic `hw.<name>`. A mod documents its
  own tool next to its definition. `"manual_title"` overrides the title.
* Layers merge by id; fields a later layer leaves out are kept; `"remove": true` deletes a topic. Any
  other `category` a mod uses is listed after the four standard ones.
* Text is ASCII (the game draws Latin-1) and wrapped by the screen. Player-visible strings go through
  `UT ( "reimagined.manual.<id>.<line number>" )` and `...<id>.title`, so translations can replace them.

`ri_c6b_tests` fails if a shipped software row has no manual entry.

### Stats
`c6.manual_opened`.
