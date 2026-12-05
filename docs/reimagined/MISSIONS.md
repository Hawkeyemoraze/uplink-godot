# Missions: registry (D2-c) and twists (B6)

Code: `uplink/src/reimagined/missions/`. Data: `uplink/content/data/missions/*.json`
(format in `MODDING.md`, "Missions (D2-c)"). Unit tests: `tests/reimagined/test_missions.cpp`
(`ri_b6_tests`). In-game test: smoke mode `missions`.

## What the player sees

| Twist | How it looks | Rules |
|---|---|---|
| **Timed** | `URGENT: ...` on the BBS, with a TIME LIMIT line. Pays more (base data: x1.4). | The clock starts when the contract is accepted; the deadline is the mission's due date. When it passes, the usual "Mission FAILED" mail arrives, the score drops as for any failure, and the contract is removed. |
| **Multi-stage** | `Part 1 of 2: ...` on the BBS, with the number of parts and the bonus. | Each part pays as normal. Completing a part brings the next one by mail from the employer, straight into the mission list (not the BBS), against the **same target**. The last part pays the bonus. A missed deadline, or the target disappearing, ends the series (a mail says so). |
| **Investigation** | "Investigate a break-in and trace the intruder", with a time limit. | An NPC agent really broke into one of the employer's internal machines through 3 to 6 systems. Every hop left access logs; some were wiped (recoverable with a log undeleter). Follow the logs back to the attacker's own computer and mail the employer the name. Difficulty and pay follow the length of the trail. |

Base chains: `takedown` (steal a file, then wipe the machine; rating 3+) and `dismantle`
(copy a mainframe, wipe it, destroy it; 72 h per part; rating 6+).

Profiles created before B6 keep the vanilla mix: no twists, chains or investigations.
The decision is stored in the `B6.missions` extension block; a save without that block
counts as B6 only if the profile was created by a SAV63 build.

## Lifetime counters

`b6.timed_completed`, `b6.timed_failed`, `b6.investigations_completed`, `b6.chains_completed`.

## Adding a mission kind (B8 DNS and later)

1. Write the generator. It gets the employer, an optional shared target (chain stages),
   the data row's `params`, and the stage. It posts the mission with
   `CompanyUplink::CreateMission` and returns it, or NULL to skip.
2. A new kind of objective needs its own mission TYPE from your slot,
   `RI_MISSIONTYPE_FIRST(RI_SLOT_B8) + n` (10 per slot), and a completion check.
   `MissionGenerator::IsMissionComplete` hands unknown TYPEs to the registry, and
   `MissionCompleted` uses the kind's `neuromancer` value. Kinds that reuse a vanilla TYPE
   (e.g. a new way to set up a steal-file job) leave `complete` NULL.
3. Register it in your own .cpp and add a data row:

```cpp
static Mission *GenResolveHost ( const RiMissionGenContext &c ) { ... }
static bool     DoneResolveHost ( Mission *m, Person *p, Message *msg ) { ... }
#define MISSION_RI_RESOLVEHOST ( RI_MISSIONTYPE_FIRST ( RI_SLOT_B8 ) + 0 )
static const RiMissionKind kResolve = { "dns_resolve", MISSION_RI_RESOLVEHOST, GenResolveHost, DoneResolveHost,
                                        0 /*targetMask*/, 0 /*flags*/, 0 /*neuromancer*/, false /*vanilla*/ };
RI_REGISTER_MISSION_KIND ( kResolve );
```

```json
{ "missions": [ { "id": "dns_resolve", "kind": "dns_resolve", "weight": [ 0, 0, 5, 8 ] } ] }
```

Set `targetMask` (COMPUTER_TYPE_* bits) if the kind can work on a target handed to it, so
chains can use it. `vanilla` should stay false for new content (new-profiles-only rule).
Remember that `Agent::AttemptMission` ignores TYPEs it doesn't know, so NPC agents never
take your contracts unless you add that.

## Hooks for other features

`missionhooks.h`: weight and payment hooks (the stock market, B4/B5) and observers
(POSTED, ACCEPTED, COMPLETED, FAILED, STAGE_ISSUED, CHAIN_COMPLETED, CHAIN_FAILED). With
weight hooks registered, 8 candidate employers are drawn per contract and each data row
is weighted per employer, so a hook can steer *which companies* post *which contracts*.
Without hooks the choice is the vanilla one (one random employer).

`RiMissionGenerateEntry ( id, employer )` makes a contract from a data row on demand
(events, story, cheats). `RiMissionStartChain` starts a chain directly.

## Notes for maintainers

- Vanilla `Agent::CheckMissionDueDates` is never called by the game, so due dates did
  nothing before B6. B6 checks only its own contracts (from `Player::Update`).
- Contracts are tracked by pointer, trusted only while the mission is in the player's
  list or on the BBS with the same description and employer. Saved by list + index +
  that fingerprint.
- The next chain stage is issued on the update after completion, outside the mail loop
  in `Person::Update`.
- The staged intrusion does not start a trace, so its logs are "not suspicious" and the
  vanilla admin check doesn't post a second trace contract for it.
