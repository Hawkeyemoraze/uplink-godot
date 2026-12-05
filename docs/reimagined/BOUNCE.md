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

## For code

`RiBounceCheckRoute ( ips, err )` checks a route (gateway first, target last).
`RiBounceFactsFor ( ip, target )` gives everything the rules know about one server.
