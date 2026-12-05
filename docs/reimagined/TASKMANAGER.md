# Task Manager v2 (A7)

## For players

The CPU bar in the HUD shows one row per running program. Each row now has three controls:

* `<` `>` ask for less or more CPU, as before.
* The small **pin** button at the right end of the row cycles through four modes, using the
  row's *current* share as the limit:
  `A` auto, `m` **minimum** (the program never gets less), `M` **maximum** (never more),
  `=` **hold** (exactly this share).
* A row that is **starved** turns **red** (and pulses). A program is starved when it has less
  than 6% of the CPU, or when the minimums of all programs add up to more than 100% and it
  could not get its full minimum. A program you capped low on purpose is not starved.

If the minimums do not add up to 100%, the spare CPU is shared out by the `<` `>` requests.
If every program has a maximum and they add up to less than 100%, the rest of the CPU idles.

Pins need a **Task Manager Scheduler** (hardware market, "Task Manager" category). The tiers:

| Tier | Item | Cost | Programs at once | Extra copies of each app | Pins |
|---|---|---|---|---|---|
| 0 | (stock) | | 8 | +0 | locked |
| 1 | Task Manager Scheduler | 4000 | 10 | +1 | yes |
| 2 | Task Manager Realtime Scheduler | 12000 | 13 | +2 | yes |
| 3 | Task Manager Quantum Scheduler | 30000 | 16 | +3 | yes |

Since the hardware overhaul, RAM adds to "Programs at once" (+2 for every doubling above 8 GB),
and a program's CPU share is capped by the cores it can use. See HARDWARE.md.

Copies of one app: one-shot utilities (IP Lookup, Trace Tracker, IP Probe, Defrag, LAN Scan,
Proxy/Firewall Disable, ...) are limited to **1**. Crackers, bypassers and LAN tools start at
**2**. File and log tools, and any tool a mod adds, start at **3**. The tier adds to the last two.
The story's Tutorial and Revelation are never refused. Starting a program over a limit shows a
message and does not start it.

Existing agents' hardware shops are filled when the agent is created, so **new agents** see the
Scheduler items. (Same rule as every hardware data row, see MODDING.md.)

**CPU presets.** Once a Scheduler is fitted the toolbar has a **CPU** button: save the split
you have set up under a name and bring it back with one click, or with `cpu preset <name>`
through the Script Daemon. See HARDWARE.md, "CPU presets".

## For code (Script Daemon, C3 tools)

CPU shares are fractions of the whole CPU (0.0 to 1.0). The API is in `lib/vanbakel/vanbakel.h`
and is **not** gated by the hardware tier (the tier only gates the player's pin buttons):

```cpp
SvbHoldShare   ( pid, 0.40 );     // floor = ceiling = 40%: "maintain this CPU split"
SvbSetFloor    ( pid, 0.25 );     // at least 25%
SvbSetCeiling  ( pid, 0.50 );     // at most 50%
SvbClearLimits ( pid );
SvbSetShare    ( pid, 0.30 );     // like the player pressing < >, limits still apply
SvbGetShare    ( pid ); SvbGetFloor ( pid ); SvbGetCeiling ( pid );
SvbIsStarved   ( pid ); SvbNumStarved ();
SvbCountTasks  ( "Password_Breaker" );
```

Everything returns `false` / `-1` for an unknown PID. Limits live as long as the task and are not
saved (tasks are not saved either). To see whether the player may start another program, call
`TaskManager::CheckCanRun ( name )` (0 ok, 1 too many programs, 2 too many copies);
`TaskManager::GetTier ()` gives the hardware tier.

The arithmetic is `SvbCpuSolve` in `lib/vanbakel/cpumodel.cpp` and the tier rules are
`reimagined/taskmanager/taskmodel.cpp`; both are pure and unit tested in
`tests/reimagined/test_taskmanager.cpp`. To change tier numbers or per-app limits, edit the
tables in `taskmodel.cpp`; to change the Scheduler's prices, edit
`uplink/content/data/hardware/taskmanager.json` (hardware type `taskmgr`, `value` = tier).
