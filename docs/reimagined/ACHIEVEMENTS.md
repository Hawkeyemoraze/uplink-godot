# Statistics and achievements (A10 groundwork)

Code: `uplink/src/reimagined/achievements/`; counters: `reimagined/stats/lifestats.*`.

## Stats page

Toolbar button **Stats** opens a panel with two pages (click the page bar to switch, ^ v scroll):

* **Statistics**: the lifetime counters in `lifetime_stats.txt` (profile-wide, never reset). Known
  keys have friendly labels (`statsrows.cpp`, translated through `reimagined.a10.stat.<key>`); any
  other key is listed by name. New counters are added with `RiStatAdd` / `RiStatMax` from any
  feature (prefix with the slot name).
* **Achievements**: every definition with locked / unlocked, the description as tooltip.

A10 itself keeps these derived counters up to date (checked every few seconds from the toolbar):
`a10.seconds_played`, `a10.best_uplink_score`, `a10.best_neuromancer_score`, `a10.best_balance`,
`a10.most_systems_hacked`, `a10.most_people_hurt`, `a10.most_high_security_hacks`.

## Achievements

Defined in `data/achievements/*.json` (merged by `id` in layer order, a mod can patch one or add
`"remove": true`):

```json
{ "format": 1, "achievements": [
    { "id": "award.backfire", "title": "Backfire", "description": "...", "award": 0 },
    { "id": "net.connected",  "title": "Well connected", "description": "Make 100 connections.",
      "stat": "a4.connections", "min": 100 } ] }
```

* `award`: a bit of the plot's special missions bitfield (`specialmissionscompleted`). `base.json`
  has the 12 Special Awards (bits 0 to 11).
* `stat` / `min`: unlocked when the lifetime stat reaches `min`. `base.json` has three starters.

Unlocks are stored in the lifetime stats file as `ach.<id> 1`, so they belong to the player profile
and survive agents dying. On unlocking, the player gets a mail from Uplink Corporation. More
achievements can be added later as data once storylines exist (a new storyline just bumps a stat
or sets a bit).

## Coverage (A10 wave)

`data/achievements/a10.json` adds rows for the features without a file of their own: storylines and
New Game+ (b3), puzzles (c5), mission chains/investigations/timed (b6), security (b2), gateway
defence and raids (c1), cybercrime (c7), underground market (c8), white hat audits (pentest),
difficulty levels, tutorial/manual (c6), contacts, route length and play time. Every counter the
features write now has a friendly label on the stats page. Titles and descriptions are looked up as
`reimagined.a10.ach.<id>.title` / `.desc` (English from the JSON is the fallback).

## Place counters

A data file may also carry a `"counters"` array. Each row bumps a lifetime stat when the player
connects to an address (`"on": "connect"`, the last hop) or logs in there (`"on": "login"`, optional
`"user"`). `b7.json` uses it for the hidden servers, so mods can count visits to their own secret
servers and key achievements off them.
