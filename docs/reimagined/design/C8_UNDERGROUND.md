# C8: Credential stuffing, crypto tumbler, zero-day exchange (and the underground price list)

Owner request (2026-12-05): add the six cybercrime tools, "make sure they're balanced in the game and
the value market is set up correctly". C8 owns three of them plus the shared price pass; C7
(`design/C7_CYBERCRIME.md`, sibling thread) owns ransomware, the botnet and the supply-chain implant.

Slot: `RI_SLOT_C8` (30). Code: `uplink/src/reimagined/c8/`. Data: `data/c8/base.json` (tuning),
`data/software/c8.json` (shop rows), `data/difficulty/c8.json` (knobs), `data/achievements/c8.json`.
Save blocks: `C8.dirty`, `C8.stuff`, `C8.exchange` (all version 1). Strings: `reimagined.c8.*`.
Doc on landing: `docs/reimagined/UNDERGROUND.md`.

---

## 1. Dirty money (shared with C7)

Money the feds could follow. One ledger per agent.

```cpp
#include "reimagined/c8/dirtymoney.h"
RiDirtyIncome ( credits, "ransom" );     // after the money is already in the player's account
int dirty = RiDirtyBalance ();
```

| Source | Dirty share | Who calls |
|---|---|---|
| Ransom paid, botnet rented out, supply-chain payout | 100% | C7 |
| Exploit or user database sold on the exchange | 100% | C8 |
| Contract payment: Change Account (bank fraud) | 100% | C8 (mission COMPLETED observer) |
| Contract payment: Frame User, Remove User, Remove Computer, Remove Company | 50% | C8 |
| Contract payment: Change Data (academic, social, criminal records) | 25% | C8 |
| Every other contract | 0% | (vanilla jobs stay clean) |

Shares are data (`dirty_missions` in `data/c8/base.json`), keyed by mission type name.

**Feds heat from dirty money** (F-HEAT key `feds`; for scale: backtraces start at 60, a raid at 90,
everything decays 2 a day):

* on receipt: +1 per 4,000 credits, at least 1, at most 8 per payment;
* every game day: +1 per 25,000 unlaundered credits, at most 6 a day.

So holding 50,000 dirty credits cancels the normal decay, and 150,000 pushes fed heat up 4 a day.
Both numbers are multiplied by the C6 knob `c8_dirty_heat` (Story 0.5, Agent 1.0, Veteran 1.25,
Elite 1.5). Spending money does not clean it: the ledger never exceeds the bank balance (it is
clamped down when the balance drops below it, e.g. after a fine or a big purchase), which is the
"you spent it, it's gone" rule.

## 2. Crypto tumbler (`Crypto_Tumbler`)

A small task-manager window: **Dirty: 34,000c**, buttons *Launder 10,000*, *Launder all*, and on V2+
*Auto: on/off*.

| Version | Cost | Fee | Daily cap | Settles after | Chain-analysis risk per batch | Auto |
|---|---|---|---|---|---|---|
| 1 | 3,000 | 12% | 25,000 | 12 game hours | 8% | no |
| 2 | 10,000 | 8% | 80,000 | 6 game hours | 4% | yes |
| 3 | 24,000 | 5% | 250,000 | 2 game hours | 1.5% | yes |

* *Launder* takes the fee from the bank at once and moves the amount out of the ledger into a
  pending batch; until it settles the batch still counts for the daily heat. Settled money is clean.
* *Auto* (V2+, program in memory, need not run): every dirty payment goes straight through the
  tumbler: fee charged, no receipt heat, subject to the daily cap (the rest stays dirty).
* Chain analysis: when a batch settles, that chance of a lead: feds +5 and a short warning mail.
* Balance target: the fee is always cheaper than the heat it avoids (a 20,000 ransom costs 1,600 to
  launder on V2, against +5 fed heat and a daily drip), but the cap and settle delay mean a big
  score still makes you hot for a day or two.

## 3. Credential stuffing (`Cred_Stuffer`)

Leaked user databases plus the logins you already know, sprayed at a login screen.

**User databases** are files named `<Company> user DB` (2 to 6 GQ). Where they come from:

* placed on the file server of a company's Internal Services or Mainframe the first time the player
  connects (C8 profiles only; 35% / 50%; encrypted 40% of the time at the computer's level);
* bought on the exchange (§4);
* never on banks, Uplink, government or the player's own machines.

**Using it**: click `Cred_Stuffer`, then click a password or user-id screen (like Password Breaker).
After a short run (`40 x screen difficulty / version` CPU ticks, a few seconds) it either fills in a
working login, gives the code (so A4 remembers it) and finishes, or fails.

Chance for computer of company C, combining independent sources (`1 - product(1 - p)`):

| Source | Chance |
|---|---|
| A user DB of C in your memory | V1 45%, V2 60%, V3 75% |
| Each other machine of C you have a saved login for (A4 / agent codes) | 10% each, at most 30% |
| Each user DB of another company (password reuse) | 3% each, at most 15% |

Then multiplied by the target's password policy: `1.1 - 0.1 x highest security level` (no
security: 1.1, level 5: 0.6), capped at 90%.

Starting a run on a monitored system starts a trace (as Password Breaker does). Failure: a
*suspicious* "repeated failed logins" log (same chain as Dictionary Hacker, so the usual Log Deleter
answer works) and the machine locks the stuffer out for 24 game hours. The roll is deterministic per computer per game day and pool, so retrying without
new data is pointless. Success is quiet. Shop: V1 4,000, V2 9,000, V3 18,000.

Balance: Password Breaker (1,500) still opens everything, slowly and quietly. The stuffer is the
fast, chancy, loud alternative for long, well-defended passwords; the payoff for stealing user DBs.

## 4. The exchange (zero-days and user databases)

An **Exchange** entry on the Uplink Internal Services menu, just above *Software upgrades* (added
the first time the player connects, so older profiles get it too). When the contract hubs
(`HUBS.md`) give a profile a black market server, the Exchange moves there (screen 10). Two lists: *For sale* (refreshed every game day)
and *Your goods* (exploits and user DBs in your memory, with the price the exchange pays).

### Zero-days

One-use programs in memory, named `0day_<Layer>` with version = level (1 to 5). Run one while
connected (layers) or click it onto the screen (login, lock). It works if its level is at least the
target's level, then deletes itself. Quiet: no log, no trace start.

| Exploit | Skips | List price at level L | L5 vs. the permanent tool |
|---|---|---|---|
| `0day_Proxy` | one proxy, this connection | 350 L | 1,750 vs Proxy_Bypass V5 20,000 |
| `0day_Firewall` | one firewall, this connection | 350 L | 1,750 vs Firewall_Bypass V5 10,000 |
| `0day_Monitor` | the monitor, this connection (no trace from it) | 800 L | 4,000 vs Monitor_Bypass V5 25,000 |
| `0day_Login` | one password / user-id screen, once (no code is given) | 600 L | 3,000 vs Password_Breaker 1,500 (slow) |
| `0day_Lock` | one Security v2 lock (VDPIN, pattern, C5 locks excluded) | 900 + 300 L | 2,400 vs VDPIN_Breaker V3 7,500 |

Level of a target: the system's level for proxy/firewall/monitor; the computer's highest security
level (at least 1) for login and lock.

### User databases

List price `1,500 x size factor x valuation factor`: size 2..6 GQ gives 0.8..1.6; valuation is the
company's live share price against the market median (B5), clamped 0.6..2.0. So a big bank-sector
leak lists near 4,800, a small shell's near 700.

### Prices and the spread

* Buy price = list x noise (0.85..1.15, re-rolled daily) x demand (`1 + max(0, -market mood) / 400`,
  so a panicking market pays a little more for exploits) x `c8_market_price` (C6) x NG+ `(1 + 0.1 N)`
  (the same scale NG+ applies to contracts).
* The exchange pays **45%** of today's list for an exploit and **50%** for a user DB. Selling is
  dirty income (§1).
* Selling a user DB leaks it: the company gets the B5 "all files stolen" market hit (-5 to -12%)
  and corp heat +6.
* Daily stock: 4 to 7 exploits (levels weighted to the player's rating), 2 or 3 user DBs.

### Where found exploits come from

Company Mainframes hold a `0day_<Layer>` program 15% of the time (placed with the user DBs, new
profiles only), at the mainframe's highest security level. A V3 Counter_Trace capture of a rival (C1) is a natural later
source; out of scope here.

## 5. The underground price list (all six tools)

Contract pay for scale: difficulty x 800..2,200 per job, so about 2,000 early, 8,000-15,000 mid,
15,000-30,000 late. Shop software today runs 100 to 50,000.

| Tool | Thread | Shop price | Income or saving it unlocks | Heat |
|---|---|---|---|---|
| Cred_Stuffer V1/V2/V3 | C8 | 4,000 / 9,000 / 18,000 | saves minutes per login; user DBs sell for 700..4,800 | failure: suspicious log (corp +8 when noticed) |
| Crypto_Tumbler V1/V2/V3 | C8 | 3,000 / 10,000 / 24,000 | fee 12/8/5% instead of feds heat | chain analysis 8/4/1.5%: feds +5 |
| Zero-days | C8 | 350..4,000 per use (exchange) | one skipped layer | none |
| Ransomware V1/V2/V3 | C7 | 9,000 / 18,000 / 35,000 | ransoms (C7 spec) | corp +20, ransom = dirty income |
| Botnet_Controller V1/V2/V3 | C7 | 7,000 / 15,000 / 28,000 | rental income (C7 spec) | node found corp +6; DDoS corp +10 feds +3; rent = dirty income |
| Update_Implant V1/V2 | C7 | 20,000 / 40,000 | late supply-chain payouts (C7 spec) | found: vendor corp +25, feds +10; payout = dirty income |

Rules the pass checks (`ri_c8_tests` "price sanity", run against the real data files):

1. A zero-day costs at most 20% of the permanent tool that does the same job at the same level.
2. The exchange never pays more than it charges (sell < buy for every item, every day).
3. A tool pays back in 1 to 6 typical uses at the stage of the game you can afford it.
4. Laundering is always cheaper than the receipt heat it avoids would be to shed (fee per credit
   < 10%), and never free.
5. C7 payouts scale with the victim's valuation the same way user DBs do (shared helper
   `RiUndergroundValuationFactor (company)` in `c8/c8rules.h`).

## 6. Difficulty, NG+, stats

Knobs (in `data/difficulty/c8.json`): `c8_dirty_heat` (harder: up; 0.5 / 1 / 1.25 / 1.5),
`c8_market_price` (harder: up; 0.85 / 1 / 1.1 / 1.25), `c8_stuff_chance` (harder: down;
1.2 / 1 / 0.9 / 0.8). NG+ scales exchange prices like contracts.

Stats: `c8.laundered`, `c8.tumbler_fees`, `c8.tumbler_leads`, `c8.stuff_success`, `c8.stuff_fail`,
`c8.exploits_bought`, `c8.exploits_used`, `c8.exploits_sold`, `c8.dbs_bought`, `c8.dbs_sold`,
`c8.dirty_received`. Achievements: *Spin cycle* (launder 250,000), *Password reuse is a sin* (25
stuffed logins), *Broker* (sell 20 zero-days), *Leaker* (sell 10 user DBs).

## 7. Verification

* `ri_c8_tests`: ledger, heat, tumbler, stuffing odds, prices, price sanity against the data files.
* Smoke mode `underground` (`UPLINK_SMOKE_MODE=underground`, deterministic with `UPLINK_SEED`): new
  game, dirty income, launder, a stuffed login on a placed user DB, buy and use a firewall zero-day,
  sell a user DB, save, reload, check the blocks.
* `ri_c8_tests` balance simulation: a 20,000 payment every 3 days for 90 days. Never laundering
  puts fed heat over 60 (backtraces) on day 21 and at 100 later; a V1 tumbler used by hand peaks at
  3 for 72,000 in fees; V2 auto mode stays at 0 for 48,000.

## 8. Delivery

1. This spec, slot, dirty-money ledger, `RiDirtyIncome`, contract shares, daily heat, tests.
2. Crypto tumbler.
3. User DB placement + Cred_Stuffer.
4. Exchange screen, zero-days, selling.
5. Balance pass across C7 + C8 with the smoke run and pacing numbers; `UNDERGROUND.md`.
