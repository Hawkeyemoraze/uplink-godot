# The underground (C8): dirty money, the tumbler, credential stuffing, the Exchange

Design and numbers: `design/C8_UNDERGROUND.md`. Code: `uplink/src/reimagined/c8/`. Tuning:
`data/c8/base.json`. Shop rows: `data/software/c8.json`. Knobs: `data/difficulty/c8.json`.
Unit tests: `ri_c8_tests`. Smoke mode: `underground`.

## What the player sees

| Piece | How it works |
|---|---|
| **Dirty money** | Ransoms, botnet rent and implant payouts (C7), Exchange sales and criminal contracts (Change Account 100%, Frame/Remove User, Remove Computer, Remove Company 50%, Change Data 25%) raise fed heat when they arrive (+1 per 4,000, 1 to 8) and every day while unlaundered (+1 per 25,000, at most 6). Spent money stops counting. |
| **Crypto_Tumbler** V1-V3 (3k / 10k / 24k) | A task window: *Launder 10,000*, *Launder all*, and on V2+ *Auto*. Fee 12 / 8 / 5% at once, daily cap 25k / 80k / 250k, clean after 12 / 6 / 2 game hours. Each settled batch has an 8 / 4 / 1.5% chance of a chain-analysis lead (feds +5, a warning mail). Auto mode launders incoming dirty money on arrival while the program is in memory. |
| **User DBs** | Files named `<Company> user DB` on company Internal Services (35%) and Mainframes (50%), new profiles only; 40% are encrypted. Copy (and decrypt) them to your gateway. |
| **Cred_Stuffer** V1-V3 (4k / 9k / 18k) | Click it, then a password or user-id screen. Odds: the company's own DB 45 / 60 / 75%, known logins for its other machines 10% each (max 30%), other companies' DBs 3% each (max 15%), times `1.1 - 0.1 x highest security level`, max 90%. Success fills the login and keeps the code. Failure leaves a suspicious log and a 24-hour lockout. A monitored system starts a trace. |
| **The Exchange** | *Zero-day exchange* on the black market server (profiles with contract hubs, `HUBS.md`), otherwise *Exchange* on the Uplink Internal Services menu, above *Software upgrades*. Today's stock: 4 to 7 zero-days (levels follow your rating) and 2 or 3 user DBs. Click to buy. *Your goods* lists exploits and unencrypted user DBs in memory, plus goods other features register; click to sell (dirty money). Selling a user DB leaks it: the company's shares drop (B5) and corp heat +6. |
| **Zero-days** | One-use programs `0day_Proxy`, `0day_Firewall`, `0day_Monitor` (run while connected: bypass one such system until you disconnect), `0day_Login` (click a login screen), `0day_Lock` (click a Security v2 lock). The level must be at least the target's. Quiet: no log, no trace. Mainframes sometimes hold one. |

## For other features

* `RiDirtyIncome ( credits, source )` (`c8/dirtymoney.h`): call after paying the player.
* `RiUndergroundValuationFactor ( company )` (`c8/c8_game.h`): 0.6 to 2.0 from the B5 share price
  against the market median; use it to size payouts by how valuable the victim is.
* `RI_REGISTER_EXCHANGE_GOODS ( name, list, sell )` (`c8/exchange.h`): sell your own items on the
  Exchange. The Exchange pays, applies the knob and NG+, and books the money as dirty.

## Saves

`C8.dirty` (ledger, batches, auto flag), `C8.stuff` (placement salt, visited computers, lockouts),
`C8.exchange` (today's purchases), `C8.zeroday` (active bypasses, ended after a load). All v1.
Profiles from before C8 have no placement; the Exchange and the tumbler still work for them.
