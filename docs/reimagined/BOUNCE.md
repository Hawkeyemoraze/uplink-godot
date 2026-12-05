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
| Central mainframes, LANs, government systems, anything with total security level 10+ | Admin access, or your own node there (botnet node, backdoor) |

You can still click any known server onto a route. When you press Connect (or Load/Connect/Redial in
the Routes panel), the first hop you cannot use is named with what it needs, and nothing is dialled.
Offline servers are refused the same way. Difficulty knob **Bounces need knowledge**
(`bounce_knowledge`, 1 = on) turns the rule off.

## For code

`RiBounceCheckRoute ( ips, err )` checks a route (gateway first, target last).
`RiBounceFactsFor ( ip, target )` gives everything the rules know about one server.
