# Contract hubs: legal contracts and the black market

Code: `uplink/src/reimagined/missions/hubs.{h,cpp}`. Save block: `HUBS.state`.

## What the player sees

| Hub | Where | What it posts |
|---|---|---|
| **Legal** | Uplink Internal Services, "Mission list" (the old BBS). The subject column reads "Subject (Legal contracts)". | Ordinary and white hat jobs with clean pay: steal-file, destroy-file, find-data, traces and investigations, DNS lookups, white hat pentests. |
| **Black market** | The **Underground Exchange**, a hidden server at `139.616.0.112`. Its "Contract board" is the same BBS screen. | Fraud and record changes, account changes, framing, removing people and computers, DNS redirects and blackouts, and later ransoms and exploit sales. |

The black market address arrives by mail from "a friend" when the agent reaches Uplink
rating 3 (`RI_HUB_UNLOCK_RATING`). Until then the server exists but the player has no
link to it. Both hubs show one shared contract list (`CompanyUplink::missions`), so
accepting, contacting, NPC agents, B6 twists and the market hooks all behave as before.

**New profiles only.** Profiles created before C8 keep the single BBS.

## Putting a contract on a hub

* Data: add `"hub": "legal"` or `"hub": "black_market"` to a row in `data/missions/*.json`.
* Code: `RiMissionHubSetKindDefault ( "my_kind", RI_HUB_BLACK )` once at start-up, or
  `RiMissionSetHub ( mission, hub )` on a contract you post yourself.
* Nothing set: the kind's default. Black by default: `changedata`, `change_*`,
  `changeaccount`, `frameuser`, `removeuser`, `removecomputer`, `dns_redirect`,
  `dns_blackout`, `dns_destroy`. Everything else, including unknown kinds, is legal.
* A multi-stage chain posts on the black market if any stage kind is black.

Tags are stored by a fingerprint of the contract (TYPE, employer, description) in the
`HUBS.state` block, and dropped once the contract leaves the BBS.

## Adding a service to the black market

Zero-day exchange, tumbler and similar screens live on the computer from
`RiBlackMarket ()` (NULL when hubs are off). Use screen ids from
`RI_HUB_FIRST_FREE_SCREEN` (10) up, and `RiBlackMarketAddService ( caption, tip, screen )` to
add the menu line. Register a `RiBlackMarketExtension` with
`RiBlackMarketRegisterExtension` to build them when the server is created; call your
setup again for profiles loaded from a save (it must be safe to run repeatedly).
`RiBlackMarketUnlocked ()` tells whether the player has been given the address.

## Not done yet

Heat or notoriety gating of the black market, and per-hub reputation, are left to the
heat work (`HEAT.md`).
