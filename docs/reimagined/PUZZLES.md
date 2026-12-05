# C5: one-off puzzle hacks

Hand-made hacks for key story missions that are solved by thinking, not by a faster cracker.
Design: `docs/reimagined/design/C5_PUZZLE_HACKS.md`. Code: `uplink/src/reimagined/puzzles/`.
Data: `uplink/content/data/puzzles/*.json` (merged like other D2 data; mods can add, patch or
remove puzzles by id).

| Piece | Where |
|---|---|
| Rules (no UI, unit tested) | `c5logic.{h,cpp}`: `RiC5Maze`, `RiC5Dump`, `RiC5Breach`, `RiC5Switch`, `RiC5Forensics` |
| Saved screen | `PuzzleHackScreen` (`c5screen.h`), OID `OID_RI_C5_PUZZLESCREEN` (slot C5) |
| UI | `PuzzleHackScreenInterface` + one kind per puzzle type (`kind_*.cpp`, `RI_REGISTER_C5_KIND`) |
| State, placement, story API | `c5game.{h,cpp}`, save block `"C5.puzzles"` v1 |
| Option | `game_c5_classic_story` (default on): copied into the agent at creation |
| Software | `Dump_Analyser` V1/V2 (`dumpanalyser.cpp`, `data/software/c5.json`) |
| Tests | `ri_c5_tests` (`tests/reimagined/test_puzzles.cpp`), smoke mode `puzzles` |

## Shipped puzzles

| Id | Kind | Placed by |
|---|---|---|
| `classic_arc_maze` | fsmaze | C5: ARCInfiltration accepted, connect to the ARC LAN (gates its file server) |
| `classic_darwin_dump` | memdump | C5: Darwin accepted, connect to the Darwin Research Associates LAN |
| `echoes_ledger_maze` | fsmaze | B3 Echoes E2 (story API) |
| `echoes_inquiry` | forensics | B3 Echoes E4 |
| `echoes_lastcell` | breach (3 nodes) | B3 Echoes E5 |
| `sinkhole_switch` | switchboard | B3 Sinkhole S3 |
| `sinkhole_carrier` | breach (3 nodes) | B3 Sinkhole S5 |

The two `classic_` puzzles only appear for agents created with the option on. Agents from older
saves have no `C5.puzzles` block and keep the vanilla missions. The puzzle sits in front of the
file server; solving it puts the file server back, and the rest of the vanilla mission is
unchanged.

## How a placed puzzle works

* **Gating**: `RiC5Place` moves the target screen (by default the computer's first file server
  screen) to a new index and puts the puzzle at the old one, so every menu entry, LAN link or
  bookmark leads to the puzzle. Solving swaps the original screen back (also on every later
  connect, so a breach solved from another node opens every node's file server).
* **Progress** is saved after every action (maze position and key files, dump view, breach
  arming and schedule, switchboard patches, forensics order and tag), so the player can
  disconnect and come back. Seeded variation (file names, keys, codes) is stable per game.
* **Failures** (wrong key, wrong commit, broken timing rule, move budget, emergency line) count,
  apply `lockout_seconds` as a trace penalty (B2's rule: start a trace, or bring the next hop
  closer), send the contact's **hint mail** after `hint_after` failures, and set the
  **fallback** flag after `fallback_after`. Decoys and symlinks in the maze add a trace step
  without counting a failure.
* **Fallback**: `"story"` (default) only raises the flag and the listener event, and B3 offers its
  own slower path; `"bruteforce"` (classic puzzles) shows a *Brute force (slow)* button: a minute
  under trace, then access; `"none"` (E5) has no fallback.

## Story API (`c5game.h`)

```cpp
RiC5SetVariable ( "echoes_inquiry", "{mole}", moleName );       // before the player opens it
RiC5Place ( "IBI Case Files Database", "echoes_inquiry" );        // name or IP; returns the screen index
const char *cells [] = { "Andromeda Cell 1", "Andromeda Cell 2", "Andromeda Cell 3" };
RiC5PlaceBreach ( "echoes_lastcell", cells, 3 );
RiC5AddListener ( MyFn );   // (id, RI_C5_EVENT_SOLVED | _FAILED | _FALLBACK, answer)
RiC5IsSolved ( id ); RiC5Failures ( id ); RiC5FallbackOffered ( id );
RiC5Unplace ( computer, id );   // take an unsolved puzzle away again (B3: mission finished the slow way)
RiC5Answer ( id ); RiC5AnswerCorrect ( id );                       // forensics: who was named
RiC5ResetPuzzle ( id );                                            // e.g. E5 resets after a game hour
```

`RiC5Place ( computer, id, node, gatescreen )`: `node` is the breach node; `gatescreen` picks the
screen to gate (`-1`: first file server, or a screen of its own if there is none). Placing is
idempotent.

## Format

```json
{ "format": 1, "puzzles": [ {
    "id": "sinkhole_switch", "kind": "switchboard",
    "title": "Meridian patch panel",              // puzzle screen subtitle
    "help": [ "line", "line" ],                   // about 3 short lines fit
    "contact": "wren@lattice.net",                // hint mail sender
    "hint": "...",                                // hint mail body
    "lockout_seconds": 25, "hint_after": 2, "fallback_after": 3,
    "fallback": "story",                          // story | bruteforce | none
    "copy_goal": true,                            // fsmaze: Take copies the goal file to the gateway
    "layout": { ... }
} ] }
```

`"variants": { "{name}": [ "a", "b" ] }` in a layout picks one value per game for every text
field (file names, codes, cast). Story variables set with `RiC5SetVariable` replace them.
`"remove": true` deletes a puzzle by id. Every layout is validated on load (solvable, chain
complete, schedule exists, goal reachable without touching an emergency line); a bad one is
skipped with a `DATA :` line in `debug.log`.

Layouts by kind:

* **fsmaze**: `budget` (moves), `nodes`: `{ "path": "/a/b", "kind": "dir|file|link|token|goal",
  "needs": "<token>", "target": "/path", "grants": "<token>", "text": "...", "decoy": bool }`.
  Reading a token file grants its token; a `dir` with `needs` is locked until then (links into it
  too). Open/Back/link cost moves (a link costs 2); reading is free.
* **memdump**: `size` (1 to 16 KB), `key_words`, `key_format` (`{word}`, `{nn}`), `noise_words`,
  `plants` (`{ "offset": "0x0000" | "auto", "text" }`), `chain_start`, `chain` (step texts;
  `{next}` becomes the next step's offset, the last holds `{key}`), `decoys`, `decoy_format`
  (`{fake}`: same shape as the real slot, different key).
* **breach**: `window` (seconds), `nodes` (`name`, `arm`: `lightsout` + `size` or `code` + `code`,
  `notes`), `rules` (`{ "a", "b", "min", "max" }`: fire(b) - fire(a) in seconds).
* **switchboard**: `trunks`, `junctions`, `ports` (strings or `{ "id", "label" }`; junctions may
  give `row` / `col` for the board), `patches` (cords), `active` (plugged at start),
  `emergency` (`{ "trunk", "port" }`), `goal` (`{ "trunks": [...], "port" }`).
* **forensics**: `events` (`{ "time": "HH:MM", "zone": hours, "system", "text", "forged" }`, one
  forged), `suspects`, `answer`.

Text keys for translation: `puzzles.<id>.title|help|hint`, `puzzles.<id>.text.<path>` (maze files),
`puzzles.<id>.event.<n>` (forensics lines); screen strings are `reimagined.c5.*`.

## Stats and achievements

Stats: `c5.solved`, `c5.failures`, `c5.hints`, `c5.fallbacks`, `c5.breach_perfect`,
`c5.nohint.<kind>`, `c5.nohint_kinds`. Achievements (`data/achievements/c5.json`):
*No hints needed* (all five kinds without a hint), *Clockwork* (a breach fired inside half its
window).

## Dump_Analyser

Software (`data/software/c5.json`, code `puzzles/dumpanalyser.cpp`). Run it while a memory dump
is on screen: it scans the dump (CPU share and version set the speed), then V1 highlights
printable strings of 4+ characters and V2 also boxes every `0xNNNN` that looks like a pointer.
Without it every byte is drawn alike. It never reads the key or follows the chain. Stat
`c5.dump_analysed`.

## Not done yet

* The C6 knobs (`c5_window`, `c5_budget`, `c5_lockout`).
* F-BEATS `puzzle` action and F-MAIL hints: the story thread calls the API above; hints are plain
  messages until F-MAIL exists. Heat (+10 on an emergency line) waits for F-HEAT.
* Script Daemon hint voice and schedule executor.
