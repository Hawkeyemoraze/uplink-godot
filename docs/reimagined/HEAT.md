# Heat (F-HEAT) and difficulty knobs (F-DIFF)

Shared frameworks from `design/FRAMEWORKS.md`, built with C1.

## Heat

How angry each enemy is at the player, 0 to 100 per faction key:
`feds`, `corp:<company name>`, `agent:<agent name>`, `faction:<id>`.

```cpp
#include "reimagined/heat/heat.h"
RiHeatAdd ( "corp:Acme Systems", 8, "hacked" );
int heat  = RiHeatGet ( "feds" );
int total = RiHeatTotal ();            // hottest + half the second + a quarter of the third, max 100
#include "reimagined/heat/heat_game.h"
int notoriety = RiHeatNotoriety ();    // the hotter of RiHeatTotal and the reactive world's notoriety (B5)
```

| Source | Hook | Heat |
|---|---|---|
| Break-in noticed | `ConsequenceGenerator::ComputerHacked` | corp +8 |
| Traced | `ConsequenceGenerator::CaughtHacking` | corp +15, feds +5 |
| Mission against a company's system | `ConsequenceGenerator::MissionCompleted` | corp +5 |
| Mission that harmed an agent (frame, remove, trace) | same | agent +25 |
| B5 grudges | daily | corp heat is at least `RiWorldCompanyHeat` for the five worst grudges |
| Share price crashed after your hack, ruined company's revenge, professional jealousy | C1 (`DEFENSE.md`) | corp +10, agent +30, agent +12 |

Every game day each faction loses 2 (`data/defense/base.json`, `heat.decay_per_day`);
a liquidated company and a jailed or dead agent drop to 0. Saved in the
`"HEAT.table"` block (v1). `heat.cpp` has no engine dependencies and is covered
by `ri_c1_tests`. There is no screen of its own: the Gateway Monitor shows
words, not numbers.

## Difficulty knobs

```cpp
#include "reimagined/difficulty/difficulty.h"
float aggression = RiDiff ( "c1_aggression" );     // 1.0 until C6 adds presets
int   minutes    = RiDiffI ( "c1_warning", 15 );
```

Only the API exists so far: every knob is 1.0 unless set with `RiDiffSet`
(tests, and later C6's presets, which will also save them per agent).
