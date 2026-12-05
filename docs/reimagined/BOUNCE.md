# Bounce routing

Design: `design/BOUNCE_ROUTING.md`. Code: `uplink/src/reimagined/bounce/`. Data: `data/bounce/base.json`.
Tests: `ri_bounce_tests`, smoke mode `bounce`. Save block `A4.bounce`.

## Which servers you can bounce through

A server in the middle of a route (not your gateway, not the target) must be one you **know
well enough**:

| Server | What you need |
|---|---|
| Public access servers, public banks, servers with no login on the front screen (InterNIC, the Uplink public server) | Just discover it |
| Internal services machines, file servers, personal computers, phone systems, most others | A login: an account or code you hold, a remembered login, or your own node there |
| Central mainframes, LANs, and servers behind a login that are government-run or have total security level 10+ | Admin access, or your own node there (botnet node, backdoor) |

You can still click any known server onto a route. When you press Connect (or Load/Connect/Redial in
the Routes panel), the first hop you cannot use is named with what it needs, and nothing is dialled.
Offline servers are refused the same way. Difficulty knob **Bounces need knowledge**
(`bounce_knowledge`, 1 = on) turns the rule off.

## On the map

* A line along the bottom of the large map describes the server under the mouse: its tier and
  whether you can use it, the trace time it adds against your current target (or its trace
  multiplier when you have no target yet), whether it keeps logs, how well guarded it is, and the
  latency it would add. With the mouse elsewhere it shows your route: bounces, trace time, whether
  the log trail leads back to you, latency and the bandwidth you keep.
* Servers you cannot bounce through have a red cross.

## Plan

**Plan** (top of the large map) builds a route to your target (the last server of your route):

* **Slowest trace**: the bounces that slow a trace the most.
* **Fewest logs**: your own nodes, then servers you hold admin on (you can wipe their logs), then
  others only up to 3 hops.
* **Cheapest**: like slowest trace, but never pays for an anonymizer.

Set the number of hops with - and +, then **Use this route** and Connect.

## Your own nodes

Botnet nodes (Botnet_Controller), backdoors (pentest findings you withheld or sold, while they
stay open) and Update_Implant backdoors are your own nodes:

* they always count as known well enough, whatever the server;
* they slow a trace like admin access x1.25 (botnet) or x1.5 (backdoor);
* they keep **no log** of your connection, so a later log trace stops there.

## Anonymizers (black market)

The Underground Exchange rents **Anonymizers** by the day (charged at the start of each game day;
if your account can't cover it, the rental ends and you get a mail):

| Service | Hidden hops | Latency | Per day | Rating |
|---|---|---|---|---|
| Shade VPN | 1 | +30 ms | 400c | 3 |
| Onion proxy chain | 3 (each 0.9 of an admin bounce) | +110 ms | 1,500c | 5 |
| Ghost relay mesh | 5 (each 0.9) | +200 ms | 4,000c | 7 |

When a trace reaches your gateway it must first get through the hidden hops, each as slow as a
bounce you hold admin on. The first bounce's log names the service instead of your gateway, so a
log trace ends there. A rental applies from your next connection. The planner's **Cheapest** mode
dials without it.

## Routes that change

* Servers go **offline** for 1 to 8 hours now and then (more often for well-guarded ones, rarely for
  your own nodes). Offline servers can't be dialled through; the planner skips them and the map
  marks them.
* Servers on the route you are connected through drop more often. When one does, a message tells
  you and a **Reroute** button counts down 30 game seconds: click it to swap in the best usable
  server (trace progress kept). Run out of time and the connection drops.
* Once a day a server you rely on by login may be **patched**: its passwords change, your
  remembered logins for it are dropped, and it needs a new login before you can bounce through it.
* An anonymizer can be down too; dialling with it is refused until it's back or you stop renting.
* Difficulty knob **Bounce outages** (`bounce_outages`, 0 to 2) scales all of this.

## Latency

Every bounce adds latency (6 ms plus distance on the map), and anonymizers add their own. A route
keeps less of your bandwidth the more latency it adds over dialling the target directly
(`1 - extra / 1200`, at least 35 %), so remote file copies take
longer through a long chain. The map line and the planner show both.

## For code

`RiBounceCheckRoute ( ips, err )` checks a route (gateway first, target last).
`RiBounceFactsFor ( ip, target )` gives everything the rules know about one server.
