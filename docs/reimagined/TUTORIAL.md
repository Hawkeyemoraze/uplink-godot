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

## The interactive tutorial (C6-b part 2)

Toolbar button **Tutorial** (hidden once every chapter is done) opens the chapter list; the panel at the
top of the screen shows the running step. A new agent is asked once, a few seconds after the HUD appears:
**Yes** starts the first chapter, **Later** never asks again for that agent, **Classic tutorial** runs the
original `Tutorial` program. Nobody is asked once any agent of the profile finished all chapters
(`c6.tutorial_completed`, in `lifetime_stats.txt`).

* The control to use gets a pulsing border (`RiTutHighlightDraw`, one call after `EclDrawAllButtons` in
  `app/opengl.cpp`; the smoke harness makes the same call so screenshots show it).
* The runner polls the step's F-COND condition every half second and moves on when it holds.
  **Skip step** moves on at once, **Show me** opens the screen named by `show_screen`, **Stop** leaves the
  chapter and keeps progress.
* Progress (chapters done, running chapter and step, asked flags) is saved in block `C6.tutorial` v1.
  Loading a save in the middle of a step restarts that step.

### Data: `data/tutorial/*.json`

```json
{ "format": 1, "chapters": [
  { "id": "gateway", "title": "Your gateway", "order": 1, "steps": [
    { "id": "memory", "text": "Click Memory.", "highlight": "hud_memory", "show_screen": "memory",
      "until": { "local_screen": "memory" } } ] } ] }
```

`highlight` is an Eclipse button name or a prefix with a trailing `*`. A chapter without steps, a step
without `id`, `text` or `until`, or a repeated step id skips the whole chapter with a `DATA :` message.
Chapter text is localised through `tutorial.<chapter>.<step>` and `tutorial.<chapter>.title`.

Conditions added for tutorials (besides F-COND's own): `route_length`, `local_screen`
(`map`, `hardware`, `memory`, `status`, `email`, `finance`, `mission`, `notes`, `manual`, ...) and
`since_step` (`{ "stat": key, "min": n }`: the lifetime counter grew by n since the step began).

### Shipped chapters
`gateway` (hardware, memory, finances, notes, a note, saving) and `help` (the manual). The practice
chapters that need the Training Range come with it in a later PR.

### Stats
`c6.chapter_<id>`, `c6.tutorial_started`, `c6.tutorial_skipped`, `c6.tutorial_completed`.
