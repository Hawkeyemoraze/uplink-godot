# Bounce routing: quality, knowledge, planner, owned hops, anonymizers, outages, latency

Owner request (2026-12-05): build all six ideas (bounce quality, auto-route planner, owned nodes
as bounces, rentable anonymizers, routes that change, latency tied to bandwidth) and **"servers
should also require that I have the required knowledge to use it as a bounce."**

Slot: `RI_SLOT_A4` (bounce routes). Code: `uplink/src/reimagined/bounce/` (pure rules
`bouncerules.*`, engine side `bounce_game.*`, planner panel `bounce_panel.cpp`). Data:
`data/bounce/base.json`. Save block `A4.bounce`. Strings `reimagined.bounce.*`. Tests
`ri_bounce_tests`. Player guide: `docs/reimagined/BOUNCE.md`.

Everything here is game mechanics inside Uplink's fiction (timers, credits, odds). Nothing models a
real-world anonymisation technique.

## 0. How the trace works today (what this builds on)

* A trace runs from the target back towards the gateway, one hop at a time. The time for each step
  is `Player::TimeToTrace ( target, hop )`: the target's `tracespeed`, x 0.1 if the player has no
  account on the hop (when the target does more than fine), x 0.7 with an account, x 1.0 with
  admin, then C7 floods and the C6 difficulty knob.
* Every hop writes a bounce log (`Connection::Connect`). When an admin later notices a hack,
  `LogBank::TraceLog` walks those logs back from the target; a missing log ends the walk, so the
  hacker is not found.
* A4 already stores named routes, the last route, and remembered logins. A12 draws routes on the
  zoomable map.

## 1. Knowledge: which servers you can bounce through

**My reading of the owner's rule** (owner can correct this): a server can only be a *bounce*
(not the gateway, not the target) if you have discovered it **and** know enough about it to relay
through it. What "enough" means depends on how well the server is protected:

| Tier | Which servers | What you need |
|---|---|---|
| **Open** | Public access servers, public bank servers, and any server whose front screen needs no login (InterNIC, the Uplink public server, a company's public access server) | It is in your links (you discovered it) |
| **Login** | Internal services machines, file servers, personal computers, phone systems, most other servers | A way in: an account or a code you hold for it (cracked, bought, given), a remembered login (A4), or an owned node there |
| **Admin** | Central mainframes, LANs, and any server behind a login that is run by the government or has heavy security (total security level 10 or more by default) | Admin access, or an owned node there (botnet node, backdoor) |

Public front ends (open tier) stay open however well guarded and whoever runs them: InterNIC is a
government server but anyone may relay through it.

* The tier comes from `data/bounce/base.json` (`tiers.by_type`, `tiers.heavy_guard`,
  `tiers.government_admin`, and an `overrides` list by IP). B1 server types fall back to *Login*.
* The check runs when you dial (map Connect, A4 Load/Connect/Redial, planner, Script Daemon). You can
  still click any known server onto the route; the map marks the ones you cannot use (dim, with the
  reason in the info line), and dialling refuses with a message naming the first such hop and what
  it needs.
* If a server gets *patched* (section 5), the logins you held stop counting until you get in again.
* C6 knob `bounce_knowledge` (0 or 1, default 1 in every preset) turns the rule off.
* Not done (possible later): servers that need a specific protocol tool or skill.

## 2. Bounce quality (shown on the map)

Hovering or clicking a server on the large map fills an info line under the map:

    Acme Internal Services   Login: you have an account   Trace +42s   Logs: kept   Guard: medium   18 ms   Online

* **Trace**: seconds this hop adds to a trace from the current target (the route's last server);
  with no target yet, the multiplier (`x0.1`, `x0.7`, `x1.0`, owned and rented bonuses). It is
  `TimeToTrace` with this feature's bonuses, so it matches what the trace really does.
* **Logs**: `kept`, `kept (admin: you can wipe them)`, or `none` (owned nodes; section 3).
* **Guard**: none / light / medium / heavy from the total level of its security systems
  (0, 1-4, 5-9, 10+).
* **Latency**: what the hop adds (section 6). **Status**: online, offline until a time, patched.
* The current route's summary sits on the same line when nothing is hovered:
  `Route: 5 hops, trace 3m 10s, 3 logs lead back, 120 ms, anonymizer Shade VPN`.

## 3. Your own nodes as bounces

| Node | Where it comes from | Knowledge | Trace | Logs |
|---|---|---|---|---|
| Botnet node | C7 Botnet_Controller recruits | satisfied (admin) | x1.25 on top of admin | none |
| Backdoor | Pentest finding withheld or sold and still open; C7 implant doors | satisfied (admin) | x1.5 on top of admin | none |
| Admin access | Any server you hold admin on | satisfied | x1.0 (vanilla) | kept, you can wipe |

"Logs: none" means `Connection::Connect` writes no bounce log for the player on that hop, so a
later log trace stops there. Nodes can still be lost the usual ways (C7 discovery, findings closing).

## 4. Paid anonymizers (black market)

A new service on the Underground Exchange (`RiBlackMarketAddService`, screen
`RI_HUB_FIRST_FREE_SCREEN + 2`): **Anonymizers**. One can be active at a time, rented per game day,
charged at midnight; if you cannot pay it lapses (mail). Changing service takes effect on the next
connection.

| Service | Hidden hops | Each hop (x an admin bounce) | Latency | Per day | Needs rating |
|---|---|---|---|---|---|
| Shade VPN | 1 | 1.0 | +30 ms | 400c | 3 |
| Onion proxy chain | 3 | 0.9 | +110 ms | 1,500c | 5 |
| Ghost relay mesh | 5 | 0.9 | +200 ms | 4,000c | 7 |

* When the trace reaches your gateway it must first get through the service's hidden hops, each
  costing the trace as long as a bounce you hold admin on (x `hop_trace`). Applied in
  `TimeToTrace` on the step through the gateway. (A multiplier on that step alone would do little:
  vanilla traces your own gateway at x0.1.)
* The first bounce's log names the service, not your gateway, so a log trace ends there.
* Services have outages too (section 5); during one, dialling with it on is refused until you turn it
  off or it comes back.

## 5. Routes that change

Once per game hour, for each server you know (links) the game rolls an **outage**: offline for
1 to 8 hours. Chance per hour by tier: open 0.10 %, login 0.15 %, admin 0.20 %, owned 0.05 %,
anonymizer 0.20 %. Servers on your **live** route roll x4 (so roughly one in ten long hacks sees a
drop). Once per game day each server you rely on by login (not open, not owned) may be **patched**
(0.5 %): its passwords change (`Computer::ChangeSecurityCodes`), your remembered logins for it are
dropped, and it needs a new login before it counts again (any successful login there clears it).

* An offline server cannot be dialled through; saved routes and the planner say which hop is down.
  Offline is a ReImagined table, not `Computer::isrunning`, so no vanilla system is affected.
* **Mid-hack**: if a hop on your live route drops, a message says so and a toolbar button
  `Reroute 30` counts down (30 game seconds). Click it to replace the hop with the planner's best usable substitute
  (same position, trace progress kept; the new hop writes its log). If time runs out, or no
  substitute exists, the connection drops (as if you disconnected).
* The target itself never drops this way (missions stay possible).
* Rates and durations are in `data/bounce/base.json`; C6 knob `bounce_outages` (0 to 2, default 1).

## 6. Latency and bandwidth

* Each hop adds `base_ms (6) + distance x ms_per_unit (0.25)` (map units between consecutive hops;
  the map is about 600 units wide), plus the anonymizer's latency.
* Effective bandwidth = gateway bandwidth x `max ( 0.35, 1 - extra / 1200 )`, where `extra` is the
  latency the route adds over dialling the target directly. A direct connection keeps 100 %, a
  short detour (40 ms extra) 97 %, a world-spanning 8-hop chain (600 ms extra) 50 %.
* Applied through `RiBounceBandwidthNow ()` (the live connection's factor) in the hardware
  overhaul's `RiHwCopyTicks` for remote copies (File Copier, voice samples): ticks / factor.
  C7 floods are not routed through you and keep their own bandwidth rule.

## 7. Auto-route planner

World map (large): **Plan** opens a panel. Target = the route's last server (or the server you
click next). Modes:

* **Slowest trace**: the usable hops with the most trace seconds against this target.
* **Fewest logs**: no-log hops first (owned nodes); then the best-trace hops you hold admin on
  (wipeable); then others only up to the minimum hop count.
* **Cheapest**: picks hops like slowest trace, but never uses a paid anonymizer (the other two modes
  use the one you rent, if any).

Common rules: only online hops that pass the knowledge check; up to `Hops` (default 6, 1 to 28,
+/- buttons); then ordered greedily nearest-next from the gateway towards the target, which keeps
latency down. The panel shows the result's hops, estimated total trace time, latency, logs that
lead back, and daily cost, and **Use** loads it into the connection (Connect then dials as usual).
Planner logic is pure (`RiBouncePlan`) and unit tested.

## 8. Saves and old games

* Save block `A4.bounce` v1: outages (ip, until), patched ips, active anonymizer, rental day,
  live-route snapshot (anonymizer used, reroute deadline). Old saves get an empty table.
* No vanilla `Save()/Load()` changes. Edits to original files are marked `ReImagined:`:
  `player.cpp` (`TimeToTrace` factor), `connection.cpp` (skip/rename bounce logs),
  `worldmap_interface.cpp` (dial check, info line, Plan button, dim marks).

## 9. PRs

1. Spec, pure rules + tests, knowledge check on dialling.
2. Map info line + planner panel.
3. Owned nodes (trace bonus, no logs) + anonymizer service.
4. Outages, patching, mid-hack reroute, latency factor.
