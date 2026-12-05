# Design specs (implementation-ready)

These specs cover features that have **not started yet**. Each one is written so that a thread can
pick it up and build it without reading the whole engine again. Docs only: nothing here changes
game code.

Read these first: `../ARCHITECTURE.md` (engine map, hotspots), `../WORK_ORDER.md` (who owns what),
`../EXTENDING.md` (ids, save chunk, registries) and `../MODDING.md` (D2 data rules).

| File | Feature | When | Needs |
|---|---|---|---|
| [FRAMEWORKS.md](FRAMEWORKS.md) | Shared pieces several features need: conditions, correspondence (mail + phone calls), story beats, heat, difficulty knobs | Build each one with the first feature that needs it | F0-3, D2 |
| [C1_DEFENSIVE.md](C1_DEFENSIVE.md) | Rivals backtrace and attack the gateway; warning signs, hardening, repair, counter-hack | After B4/B5 (can start earlier, see spec) | F-HEAT, F-MAIL, F-COND |
| [B3_STORY_NGPLUS.md](B3_STORY_NGPLUS.md) | ARC/Andromeda aftermath act, second exclusive storyline ("Sinkhole"), post-game and New Game+ | Wave 4 | F-BEATS, F-COND, F-MAIL |
| [C5_PUZZLE_HACKS.md](C5_PUZZLE_HACKS.md) | Hand-made one-off hacks for key story missions | Wave 4, beside B3 | B2 puzzle kinds, F-COND |
| [C6_DIFFICULTY_TUTORIAL.md](C6_DIFFICULTY_TUTORIAL.md) | Difficulty presets, interactive data-driven tutorial, in-game manual | Wave 5 (knobs can land earlier) | F-DIFF, F-COND |
| [PENTEST.md](PENTEST.md) | White hat contracts: authorised pentests, findings, a report where you choose what to disclose, backdoors and the risk of being caught | Now (after B6, B2, F-HEAT) | D2-c, B2, F-HEAT, C8 |
| [C7_EXTORTION.md](C7_EXTORTION.md) | The five-stage ransom case for new profiles: recon, data theft, timed encryption, negotiation, leaks and credibility | Now | C7, C8, B5, HW |
| [HW_HARDWARE_OVERHAUL.md](HW_HARDWARE_OVERHAUL.md) | Modern hardware: multi-core CPUs, GPUs for cracking, DDR3 to DDR5 RAM, gateway platforms, storage tiers, bandwidth, running costs and heat, CPU presets | Now | A7, C1, C6, C7 |
| [FOLLOWUPS.md](FOLLOWUPS.md) | Short notes on what is still open for the already-built C3, B7, B8 and A10 | Any time | D2-c for mission hooks |

Suggested build order: F-COND and F-MAIL first (small, used by everything), then F-DIFF (C6
knobs, so every later feature reads them from day one), then F-HEAT with C1, F-BEATS with B3,
C5 beside B3, and the C6 tutorial last because it describes the final UI.

## Conventions used in every spec

* **Ids**: each feature uses only its own slot from `reimagined/core/ids.h`
  (A10=10, B3=15, B4=16, B5=17, C1=21, C3=22, C3AI=23, C5=24, C6=25). The shared frameworks take
  new slots appended to that table (27 onwards); FRAMEWORKS.md names them.
* **Saves**: one extension block per feature (`"C1.defense"` and so on, version 1). No edits to
  vanilla `Save()/Load()`.
* **Strings**: `UT("reimagined.<slot>.<area>_<item>", "English")`. Each spec lists its keys.
  Data files carry English text plus an optional `"key"` so locale files can override it.
* **Data**: new folders under `uplink/content/data/`, loaded with `RiForEachDataFile` and merged
  by key, with `remove`/`replace` working as in D2-a/D2-b. Bad entries are skipped with a
  `DATA :` warning and never assert.
* **Original files**: only one-line hooks marked `ReImagined (<slot>):`, keeping CRLF and Latin-1.
* **Generator changes** (anything that adds servers or companies at world creation) only reach
  **new** agents. A feature that must also work on old saves creates its servers lazily, the
  first time they are needed, the way B2 placement does.
* **Tests**: pure rules go in a `*rules.cpp` with a unit-test target (`ri_<slot>_tests`), plus a
  smoke-test mode in `reimagined/smoketest/` driven by `UPLINK_SMOKE_*` variables.
* **Counters and achievements**: every feature adds `RiStatAdd("<slot>.<event>")` counters and
  ships rows in `data/achievements/<slot>.json`. Never add bits to the vanilla
  `specialmissionscompleted` field (bits 0 to 11 are the 12 Special Awards; the obituary screen
  reads 16 bits and the title tables have 16 entries).
