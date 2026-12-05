# Follow-ups for features already built (C3, B7, B8, A10)

These features merged before the specs in this folder were written. Below is only what is still
open and who should pick it up. Each item is small.

## Mission hooks (one batch, owner: D2-c/B6 thread, Wave 3)

`missiongenerator.cpp` is owned by D2-c/B6, so C3, B8 and B7 left their mission types out. Once
D2-c has the mission-type registry, add these as **data mission types**, not new `case` branches:

| Type | From | Briefing | Completion |
|---|---|---|---|
| `resolve_host` | B8 (`DNS.md`) | gives a host name (`RiWorldHostName`) instead of an IP | target in the player's links, then a normal steal/destroy goal on it |
| `dns_redirect` | B8 | "make `<host>` point to `<ip>`" | record `Address` field on DNS Root A or B equals the IP (F-COND `record`) |
| `locate_person` | C3 Device Tracker | "find the city <person> is in" | the player mails the city name back to the employer (F-MAIL reply expectation `body_contains`) |
| `pretext_login` | C3 Social Engineer | "get us a login to <company>" | the player mails a code for that company's system; check against `Agent::codes` of the reply |
| `capture_traffic` | C3 Route Tap | "tap a bounce used by <company/agent>" | a Route Tap capture mail for that target is in the inbox |
| `find_hidden` | B7 | rare, high-rating only: "find the server that answers to <clue>" | target in links (Night Owl / HALCYON-7 / Perihelion, or a mod's hidden server) |

Payments go through F-DIFF `payment` once it exists. B6's multi-stage "investigation" template
is the natural home for `locate_person` + `resolve_host` chains.

## C3

* **Heat**: when F-HEAT lands (C1 or B5), add `RiHeatAdd` calls in `taprules.cpp` (tap discovered
  with log: corp +10) and `serules.cpp` (failure: corp +3). One line each.
* **C1 link**: Route Tap V3 rival-traffic captures should hand the rival's gateway IP to C1
  (`RiDefenseLearnRivalIp ( agent, ip )`), enabling counter-hacks without Counter_Trace.
* **C6 knobs**: `c3_suspicion_decay` and `c3_tap_discovery` (see C6 spec).
* **B3**: Echoes E3 needs a scripted capture: add `RiTapAddCapture ( tapserver, template )` so a
  story beat can make the next capture on a given server carry a fixed mail.
* **Manual**: `manual` lines for `Device_Tracker`, `Route_Tap`, `Social_Engineer` once C6-b adds
  the field.

## B7

* **NG+ nod**: B3's NG+ writes a "previous run" log into the HALCYON-7 scenario archive. B7's
  server data stays as is; B3 adds the file at world creation through a beat with
  `start: "new_game"` and condition `ngplus_level min 1`.
* **More secrets via data**: the clue chain only uses data features (DNS Root B records, call
  records, board posts). Document in MODDING.md, under the B7 row, how a mod adds its own hidden
  server with a clue in Root B, so mod makers can reuse the pattern.
* **Achievements**: `data/achievements/b7.json` with stat-based rows. B7 needs to bump counters
  for that (`b7.nightowl_visited`, `b7.halcyon_entered`, `b7.perihelion_opened`); add them on first
  connect / first admin login.

## B8

* Mission hooks above.
* **Phones and F-MAIL**: F-MAIL phone calls must call `RiPhoneOutcomeForStatus` before a
  dialogue, so story contacts in jail or dead behave like everyone else.
* **C5/B3**: Sinkhole S2 edits a DNS Root B record; check that `DNS_Lookup` re-reads records live
  (not cached at start) so the redirect is visible to the player at once.

## A10

* **New achievements as data**: C1, B3, C5, C6 each ship `data/achievements/<slot>.json` (rows
  listed in their specs). No A10 code change is needed for `stat`/`min` rows.
* **Condition rows**: A10 currently supports `award` and `stat`/`min`. When F-COND lands, add an
  optional `"when"` (an F-COND condition, evaluated with the existing periodic check) for rows
  like "finish a storyline on Elite without lowering". Small change in
  `reimagined/achievements/`.
* **Award icons**: the obituary loads `awards/award%d.tif` for bits 0 to 15. New achievements
  need their own icon field (`"icon": "awards/c1_return.tif"`), falling back to a generic icon.
* **Stats page labels**: add friendly labels (`statsrows.cpp`) for the new counters as each
  feature lands, or they show by key.
