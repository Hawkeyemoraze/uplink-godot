# Defensive gameplay (C1)

Rival agents and the companies you hit come after your gateway. You always get
warning signs first, you can harden the gateway, repair damage and hit back.
Design: `design/C1_DEFENSIVE.md`. Heat: `HEAT.md`.

## What the player sees

1. **Heat builds** (see `HEAT.md`). The Gateway Monitor's Threat line moves from
   *quiet* to *rumours*, *interest* and *active hostility*.
2. **Warning signs.** Once a day the game may start a threat. For the next 15 to
   60 game minutes you get at least two of: a port scan in the Gateway Monitor
   log, a mail from an informant, an "INBOUND TRACE DETECTED" alert under the top
   toolbar (and a bounty notice, for bounties).
3. **Strike.** One of the five below. A red "GATEWAY UNDER ATTACK" alert flashes
   while someone is inside or walking your route; clicking it opens the monitor.
4. **Aftermath.** Damage is listed in the monitor with a Repair button. A
   landed intrusion makes the news.
5. **Counter-hack.** Trace a rival agent to their own gateway and end it.

| Strike | Who | What happens | What you can do |
|---|---|---|---|
| Intrusion | rival agent | A connection into your gateway, 20 game minutes unopposed. A data file is taken at 25%, 50% and 75%; at 100% one program is corrupted and a file is planted. | **Disconnect** in the monitor (needs a Gateway Firewall). A firewall also slows it by 25% per level. Run Counter_Trace. |
| Backtrace | agent, company, feds | Walks your last route back from the target, one node every 4 game minutes. | Any node that no longer holds a log of yours stops it. If it reaches the gateway: companies and the feds fine you (vanilla Pay Fine), and whoever comes next needs only the minimum warning. |
| Flood | agent, company | Bandwidth halved for 2 to 12 game hours. | Traffic_Filter running: half the effect (V2: a quarter). Firewall level 2: a quarter less. Level 3: immune. |
| Frame | rival agent | "Unauthorised systems access" is added to your Convictions at the Global Criminal Database. | Remove it within 3 game days (vanilla GCD hack), or fed heat rises by 20 (30 if an intruder's planted file is still on your gateway). |
| Bounty | company | A price on your handle for 5 game days. Each day an agent may take it and start a backtrace or intrusion with the minimum warning. | Ends when the company's heat drops below 15 or it goes under. |

## Fairness rules (unit tested)

* No threat in an agent's first 7 game days, while the tutorial runs, or after
  Revelation is loose.
* One active threat; 2 game days of quiet after it ends.
* Chance per game day = `base_rate` (0.05) x heat curve (0 below 15 notoriety,
  1.0 at 60, 1.5 at 100) x `RiDiff("c1_aggression")`.
* **No strike before two distinct warning signs were shown and the full warning
  time has passed.** If a sign is missing when the time comes, it is shown then
  and the strike waits five more minutes.
* A jump in game time (more than 30 game minutes between two frames) never
  skips the warning or fast-forwards a strike: the strike moves to two game
  minutes after the jump.
* "No recon" cases in the design (known gateway address, bounty hunter) use the
  **minimum** warning instead of none, so the two-sign rule has no exceptions.

## Hardening, software, repair

Hardware is sold from the monitor's **Harden** page (rows of type `defense` in
`data/hardware/c1defense.json`; it takes no slot in the gateway):

| Name | Cost | Effect |
|---|---|---|
| Gateway Firewall (Level 1/2/3) | 6,000 / 14,000 / 30,000 | Disconnect button; intrusions 25/50/75% slower; level 2 softens floods, level 3 ignores them |
| Intrusion Monitor | 4,000 | 50% more warning time; the monitor names the kind of attacker |
| Backup Array | 9,000 | Nightly backup; lost files can be restored; software repairs are free |

Software (`data/software/c1defense.json`, Uplink software market in new profiles):
`Counter_Trace` V1 to V3 (kind of attacker, their name, a rival agent's gateway
address), `Traffic_Filter` V1 to V2, `Gateway_Scan`.

Repair: a corrupted program refuses to run. Repair costs 25% of its shop price
(free with a Backup Array) and takes 10 game minutes. Lost files come back only
from the Backup Array, and only if they were in the last nightly backup.

## Counter-hack

Counter_Trace V3 during an intrusion or backtrace by a rival agent creates
"<handle>'s Gateway" (password screen, file server, logs; traced in 5 seconds)
and adds it to your links. On it:

* delete `intrusion_toolkit` and `trace_engine`: the rival gives up, their heat
  halves, their current threat ends;
* copy `casenotes_<handle>` to your gateway, then **Report** on the monitor's
  Rivals page: the rival is jailed, their heat drops to 0, and it makes the news.

## Script Daemon

The daemon comments through `RiDaemonSay` on probes, inbound traces, each strike
(urgent), a blocked intruder, a lost trail, a landed strike, a beaten rival. It
never defends by itself.

## World ties (B4/B5)

* Corp heat follows the reactive world's grudges (`RiWorldGrudges`,
  `RiWorldCompanyHeat`); notoriety is the hotter of `RiHeatTotal()` and
  `RiWorldNotoriety()`.
* A share price that falls 15% or more after your hack: that company +10 heat.
* A company with 30+ heat that is liquidated hires a rival out of spite (+30
  agent heat) before its own heat goes to 0.
* Other features can start a threat: `RiDefenseStartThreat("corp:<name>")`.

## Code

| File | What |
|---|---|
| `reimagined/defense/defenserules.{h,cpp}` | Pure rules (pacing, attacker and strike choice, warning, fairness gate, damage). |
| `reimagined/defense/threats.{h,cpp}` | Saved state and the `"C1.defense"` block (v1). |
| `reimagined/defense/defense_game.{h,cpp}` | Engine: per-frame state machine (`RI_REGISTER_TICK`), daily roll (`RI_NOTIFY_C1_DAILY`), signs, strikes, repair, hardware, rival gateway, self test. |
| `reimagined/defense/gatewaymonitor_interface.{h,cpp}` | Gateway Monitor (`SCREEN_RI_C1_MONITOR`), toolbar button `ri_c1_monitor`, HUD alert `ri_c1_alert`. |
| `reimagined/taskmanager/defensetools.cpp` | The three tools. |
| `data/defense/base.json` | Tunables. |

Hooks in original files (`ReImagined (C1)` / `(F-HEAT)`): `Gateway::GetBandwidth`
(flood factor), `TaskManager::RunSoftware` (corrupted software),
`ConsequenceGenerator::{CaughtHacking, ComputerHacked, MissionCompleted}` (heat).

Difficulty knobs read (all 1.0 until C6): `c1_aggression`, `c1_warning`,
`c1_cooldown`.

Stats: `c1.threats`, `c1.signs_seen`, `c1.intrusions_blocked`, `c1.strikes_taken`,
`c1.files_lost`, `c1.repairs`, `c1.counter_traces`, `c1.rivals_jailed`,
`c1.backtraces_survived`, `c1.feuds_ended`, `c1.frames_cleared`,
`c1.hardware_bought`. Achievements: `data/achievements/c1.json`.

## Differences from the design document

* Threat stages are driven by a per-frame tick with the times kept in the save
  block, not by scheduler event objects, so no OIDs are used and a save stays
  loadable without the feature.
* Hardening hardware is its own table type sold from the monitor, instead of
  type `security`, which would compete for the gateway's few security slots.
* The rival's gateway is built in code rather than from a `data/servers` template.
* Reporting a rival is a button in the monitor (with their case notes on your
  gateway) rather than a mail, because the correspondence framework (F-MAIL)
  does not exist yet.
* Not built: the Raid strike (vanilla arrest flow untouched), the Trace Tracker's
  inbound state (the HUD alert does that job), a BBS mission for the bounty, and
  `c1_damage`. Feds only backtrace, from 60 heat.

## Tests

* `ri_c1_tests` (`tests/reimagined/test_defense.cpp`): heat table, difficulty
  knobs, every fairness rule, strike and attacker choice, damage maths, config
  parsing, save round trip.
* Smoke mode `features`: `RiDefenseSelfTest` drives real threats through the
  game (warning signs, time jump, intrusion, save/load mid-strike, disconnect,
  hardware purchase, restore, flood and bandwidth, repair, counter-trace to the
  rival's gateway, feud end, backtrace, frame), takes `feat-defense` with the
  monitor mid-attack, then leaves heat and a threat in recon that must survive
  the real save, log out and load.
