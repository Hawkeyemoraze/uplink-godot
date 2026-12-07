# Revelation plot scenes in data (phase 6)

> **TL;DR** The original plot's scenes (`PlotGenerator::Run_ActXSceneY`) are JSON in
> `data/plot/*.json`, run by a small interpreter (`reimagined/plot/`). A scene that is not in
> data runs its C++ as before. `tools/ci/plot-parity.sh` runs every scene both ways and fails on
> any difference.

This is the original game's story, moved from code to data with identical behaviour. It is not
the B3 storyline engine (`STORY.md`, acts 100 and up), which is for new storylines.

## How it runs

- `PlotGenerator::Run_Scene ( act, scene )` stores act and scene, then calls
  `RiPlotRunSceneFromData`. If data has that scene, its `do` list runs and the C++ is skipped.
  `Initialise` does the same for scene 1.1. Before that it builds the story companies (ARC, the
  Andromeda server, Arunmor, Darwin Research Associates) from `data/companies/vanilla-story.json` and
  `data/servers/vanilla-story.json`, falling back to `Initialise_ARC` and the others (`MODDING.md`,
  "Vanilla servers in data"; checked by `tools/ci/vanilla-parity.sh`).
- `RI_PLOT_FROM_CODE=1` runs the C++ for every scene (used by the parity check).
- Mods: a file in a mod's `data/plot/` with the same `act` and `scene` replaces the scene;
  `"remove": true` deletes it, and the C++ runs again.

## Format

```json
{ "plot": { "scenes": [
  { "act": 1, "scene": 3, "comment": "...", "do": [
      { "news": { "headline": "...", "details": [ { "ut": "plot.key", "en": "English" }, { "handle": "act1scene3agent" } ] } },
      { "schedule": { "act": 1, "scene": 4, "days": 2, "hours_random": 12 } } ] } ] } }
```

Ops run in order, and each mirrors the C++ it replaced call for call, with the same random
numbers in the same order. That is what keeps the parity check exact.

**Text** values: `"literal"`; `{ "ut": key, "en": english }` (goes through `UT`, as the C++ did:
keep the C++ key and use `UT` only where the C++ did); `{ "handle": person }` (`{ "handle": { "name": "PLAYER" } }` is the player's handle), `{ "name": person }`,
`{ "var": plot variable }`, `{ "ip": computer }`; an array joins its parts.

**People** are plot variables (`act1scene3agent`, `act1scene4agent`, `act2scene1agent`,
`saveitforthejury_guytobeframed`) or `{ "name": "literal" }`. **Computers** are
`{ "central_mainframe" | "internal_services" | "file_server" | "public_access" | "access_terminal" |
"lan" | "bank": company }`, `{ "personal_pc" | "voice_phone": person }`, or a literal name.
A person or computer that is missing stops the scene with the incompatible-save message, as the
C++ `UplinkIncompatibleSaveGameAssert` did.

**Constants** (`DATATYPE_DATA`, `WIDGET_TEXTBOX`, `PERSON_STATUS_DEAD`, `SCREEN_FILESERVERSCREEN`,
`NEWS_TYPE_*`, `LOG_*`) are written by their C++ names.

| Op | Mirrors |
|---|---|
| `set` `{ var: value, ... }` | assigning PlotGenerator members (same names) |
| `when` `{ cond, then, else }` | `if`; cond: `{ var, equals / not / min / max }`, `all`, `any`, `not`, `true` |
| `require` `{ person / computer }` | the lookups and asserts at the top of a scene |
| `schedule` `{ act, scene, from: now / start, days, days_random, hours, hours_random, minutes, minutes_random }` | `RunPlotSceneEvent` with `AdvanceDay ( rnd + n )`, then hours, then minutes |
| `news` `{ headline, details, type, data1, data2 }` | `CompanyUplink::CreateNews` |
| `mail` `{ to, from, from_size, subject, body, links, codes }` | `Message` ... `Send`; `from_size` truncates like a C++ buffer |
| `pick_top_agents` `[ var, var ]` | the score sort in `Run_Act1Scene2` |
| `person_status` `{ person, status }` | `Person::SetStatus` |
| `connect` `{ person, computer }` | `Agent::EstablishConnection` |
| `log` `{ computer, from_ip: random_location / text, from_name, data1, suspicious, type }` | `AccessLog` on the computer |
| `file` `{ computer, title, type, size, encrypted, compressed, version, softwaretype, grow_databank }` | `Data` + `databank.PutData` |
| `screen` `{ computer, index, delete_existing, type: password / menu / generic / dialog / message, ... }` | building a `ComputerScreen` |
| `widgets` `{ computer, screen, add, remove }` | `DialogScreen::AddWidget` / `RemoveWidget` |
| `special_mission` `{ id: SPECIALMISSION_*, to: player / bbs / cond }` | `GenerateMission_*` (from `data/plot/missions.json` when it is there, see below) then `GiveMission` / `CreateMission` |
| `run_revelation` `{ computer, version, player_responsible, success }` | `PlotGenerator::RunRevelation` |
| `add` `{ var: n }` | `++` / `+=` on a numeric plot variable |
| `when_story_blocks_vanilla_offers` `{ then, else }` | `if ( RiStoryBlocksVanillaOffers () )` (B3 Sinkhole gate, scenes 2.1 and 2.3) |
| `when_player_has_file` `{ title, then, else }` | `player->gateway.databank.GetData ( title )` (scene 2.1) |
| `replace_pc_with_message_screen` `{ computer, company, main_title, sub_title, text }` | scene 2.1: the computer is replaced by an untargetable PC with the same name and IP and one message screen |
| `remove_player_special_mission` `{ id: SPECIALMISSION_* }` | `PlotGenerator::PlayerFailsSpecialMission` (scene 3.1) |
| `add_menu_option` `{ computer, screen, caption, tooltip, next, security, index }` | `MenuScreen::AddOption` on a menu the computer already has (scene 3.2) |
| `remove_special_mission` `{ id: SPECIALMISSION_*, then, else }` | `PlotGenerator::RemoveSpecialMission`; `then` runs if the mission was on the BBS and is removed, `else` if not |
| `revelation_fail_special_missions` `[ SPECIALMISSION_*, ... ]` | `PlayerFailsSpecialMission` for each, in order (Act 5) |
| `revelation_complete_special_mission` `SPECIALMISSION_*` | `PlayerCompletesSpecialMission` |
| `revelation_mail_with_program` `{ to, from, subject, body, data: { title, type, size, encrypted, compressed, version, softwaretype } }` | `Data` + `Message` ... `AttachData` / `Send`; `version` a number or `{ var }` |
| `plot_game_speed_normal` `true` | `SetGameSpeed ( GAMESPEED_NORMAL )` and the four `hud_speed` redraws |
| `revelation_launch_random` `{ count, types: [ COMPUTER_TYPE_* ], version, player_responsible, success }` | `GetRandomComputer ( types )` + `RunRevelation`, `count` times |
| `faith_on_random_infected` `{ version, player_responsible }` | `RunFaith` on a random `infected` entry, when there is one |
| `schedule_launch_gap` `{ act, scene, ahead, behind, min }` | `RunPlotSceneEvent` in `(int) ( 3 - ( ahead - behind ) )` minutes (floats), at least `min` |
| `story_takes_over_outbreak_stop` `true` | `if ( RiStoryTakesOverOutbreak () ) return;` (B3) |
| `story_outbreak_contained_scene56` `true` | `if ( RiStoryContainsOutbreak () ) { Run_Act5Scene6 (); return; }` (B3; 5.6 from data when it is there) |
| `story_ending_reached` `"id"` | `RiStoryEndingReached ( id )` (B3) |
| `plot_win_code` `{ desc, extra }` | `game->WinCode` |
| `plot_game_over` text | `game->GameOver ( reason )`; last op of its branch |

## Replies to the player's mail

`PlotGenerator::PlayerContactsARC` and `PlayerContactsARUNMOR` (the player mails `internal@ARC.net`
or `internal@Arunmor.net`) are the `"replies"` list in `data/plot/replies.json`:

```json
{ "plot": { "scenes": [], "replies": [
  { "to": "ARC", "do": [ { "when": { "cond": { "var": "act", "equals": 4 }, "then": [ ..., { "reply": true } ] } },
                         { "reply": false } ] } ] } }
```

Each function starts with `RiPlotPlayerContacts ( "ARC" | "ARUNMOR", msg )` (`plotreplies.h`). If
data has a reply for that company its `do` list runs and its `reply` op is the function's return
value (handled: the mail does not go on to the player's missions); a list that ends or stops without
`reply` returns false. A company with no reply in data, a mod's `{ "to": "ARC", "remove": true }`,
or `RI_PLOT_FROM_CODE=1` runs the C++. The ops below are in `plotops_replies.cpp`.

| Op | Mirrors |
|---|---|
| `reply` `true / false` | `return true / false;` (ends the reply) |
| `when_mail` `{ cond, then, else }` | `if` on the player's mail. cond: `{ "mail_attached": { type, title } }` (attached, `TYPE`, `strcmp` title), `{ "mail_attached_version_above": var }` (`attached->version > var`), `{ "mail_body_has_special_mission": SPECIALMISSION_* }` (`strstr` of the mission's description in the body); `all` / `any` / `not` combine them left to right; anything else is a plot condition |
| `set_from_mail_attachment_version` `var` | `version_faith = attached->version;` |
| `pay_player` `{ amount, reason }` | `ChangeBalance`; amount a number or `PAYMENT_SPECIALMISSION_BACKFIRE` |
| `player_rating` `{ uplink, neuromancer }` | `ChangeUplinkScore`, then `ChangeNeuromancerScore` |
| `mark_special_mission_completed` `SPECIALMISSION_*` | `specialmissionscompleted \|= 1 << id` |
| `plot_act_scene` `{ act, scene }` | `act = ...; scene = ...;` without running a scene |
| `is_mission_complete` `SPECIALMISSION_*` | `IsMissionComplete_*` (from `data/plot/complete.json` when the check is there, see below) |

Still C++: `PlayerCompletesSpecialMission` / `PlayerFailsSpecialMission` (no mail or news text, only the
`"Anonymous donation"` ledger reason).

## Mission completion checks

`PlotGenerator::IsMissionComplete_Tracer`, `_TakeMeToYourLeader`, `_ARCInfiltration`, `_MaidenFlight`,
`_Darwin`, `_SaveItForTheJury` and `_ShinyHammer` (called by the replies above when the player mails a
mission's description) are the `"complete"` list in `data/plot/complete.json`:

```json
{ "plot": { "scenes": [], "complete": [
  { "id": "SPECIALMISSION_TRACER", "do": [ { "require": { "computer": ... } },
      { "when_complete": { "cond": ..., "then": [ ..., { "mission_complete_result": true } ],
                           "else": [ ..., { "mission_complete_result": false } ] } } ] } ] } }
```

Each C++ function starts with `RiPlotIsMissionComplete ( *this, SPECIALMISSION_* )` (`plotreplies.h`). If
data has that check its `do` list runs and `mission_complete_result` is the function's return value (a
list that ends or stops without one returns false, as a failed lookup does in C++). A check not in data,
a mod's `{ "id": ..., "remove": true }`, or `RI_PLOT_FROM_CODE=1` runs the C++. Each call is recorded as
`plotcomplete[SPECIALMISSION_*]=data|code` (bot `plot report`). The mails, plot state, `PlayerCompletesSpecialMission`
(`revelation_complete_special_mission`) and scheduling are the ops above; the checks themselves are ops
and conditions in `plotops_complete.cpp`, each a copy of the C++ test:

| Op / condition | Mirrors |
|---|---|
| `mission_complete_result` `true / false` | `return true / false;` (ends the check) |
| `when_complete` `{ cond, then, else }` | `if` on a completion condition (below); `all` / `any` / `not` combine them, anything else is a plot condition |
| cond `{ "var_is_ip_of": { var, computer } }` | `strcmp ( tracer_lastknownip, comp->ip ) == 0` (Tracer) |
| cond `{ "revelation_infection": computer, "at_least" / "above": n }` | `comp->isinfected_revelation >= / > n` (Take Me To Your Leader, Maiden Flight) |
| cond `{ "computer_running": computer }`, `{ "databank_formatted": computer }` | `comp->isrunning`, `comp->databank.formatted` (Shiny Hammer) |
| cond `{ "local": name, "equals": n }` | a C++ local (`foundsize`, `success`) |
| `count_found_files` `{ computer, title_has, files, as }` | the file loop of ARC Infiltration / Darwin: unencrypted files whose title has the text and reads `"%s %d.dat"` with `0 <= index < files`, each index once; the size total goes in local `as` |
| `add_found_share` `{ var, local, factor, divisor }` | `int change = (int) ( factor * ((float) found / (float) divisor) ); var += change;` |
| `plot_clamp_min` `{ var, min }` | `if ( var < min ) var = min;` (floats, `version_faith` / `version_revelation`) |
| `complete_mail` `{ to, from, subject, body }` | `mail` whose texts may use `{ "local": name }` (printed like `<< foundsize`) |
| `framed_check` `{ as }` | Save It For The Jury's log trace and arrest news search, with its side effect (the traced log set back to `LOG_NOTSUSPICIOUS`); 2 / 1 / 0 in local `as` |

The parity check requires `data` in the data worlds and `code` in the code worlds for every
`plotcomplete` line, and fails if a check in data never runs from data. The `arc_mail_complete` run
(`run-all arc mail complete`, `BOT.md`) puts the world in the state each check looks for, so both branches
of every check (all three Save It For The Jury outcomes, all four Shiny Hammer ones) run.

Oddities kept as they are: Take Me To Your Leader tests `>= 0.0`, and a computer's
`isinfected_revelation` is 0.0 when it is clean, so in a real game it always succeeds; Maiden Flight tests
`> 0.0`. ARC Infiltration and Darwin test `encrypted` twice. In C++ a matching title with no number after
the first word leaves the file index uninitialised (undefined behaviour); the data version counts no such
file. Shiny Hammer schedules 4.12 in `RandomNumber ( 3 ) + 2` hours, the others `RandomNumber ( 6 ) + 2`.

A new op is a function plus `RI_PLOT_OP ( "name", Fn );` in its own file under
`reimagined/plot/` (`plotops.h` has the helpers). Keep logic-heavy parts (sorting, searching)
inside an op, mirroring the C++ exactly, and keep text and sequencing in data.

## Special missions

The nine `PlotGenerator::GenerateMission_*` functions (Tracer, TakeMeToYourLeader, ARCInfiltration,
CounterAttack, MaidenFlight, Darwin, SaveItForTheJury, ShinyHammer, GrandTour) are entries in
`data/plot/missions.json`, built by `reimagined/plot/plotmissions.cpp`. `RiPlotBuildSpecialMission ( plot, id )`
builds from data when the id is there (and `RI_PLOT_FROM_CODE` is not set), else calls the C++ function.
The `special_mission` op and `PlotGenerator::PlayerContactsARC` (Maiden Flight) go through it.

```json
{ "plot": { "missions": [
  { "id": "SPECIALMISSION_TRACER", "do": [ step, ... ], "mission": [ { "setter": value }, ... ] } ] } }
```

`do` runs first, in the C++ order, and names the C++ locals (`ourcomp`, `target`, `poorsod`, ...):

| Step | Mirrors |
|---|---|
| `computer` `{ as, new_file_server: company }` | `WorldGenerator::GenerateEmptyFileServer` |
| `computer` `{ as, find: computer reference }` | `GetComputer ( NameGenerator::... )` |
| `computer` `{ as, personal_pc_of: local person }` | `GeneratePersonalComputerName` cut to `MAX_COMPUTERNAME`, `GetComputer` |
| `computer` `{ as, random_type: COMPUTER_TYPE_*, store_ip: var }` | `GetRandomComputer ( type )`, IP copied to the plot variable |
| `person` `{ as, random: true, store_name: var }` | `GetRandomPerson`, name copied to the plot variable |
| `file` `{ computer, title, type, size, encrypted, compressed, version, softwaretype }` | `Data` + `databank.PutData` |
| `account` `{ computer, password, security }` | the `temp????` account: four `RandomNumber ( 26 )` (the C++ expression as it is), `Record`, `GenerateAccessCode`; sets locals `username`, `password`, `code` |
| `format_databank` local | `databank.Format ()` |
| `files` `{ computer, count, title, type, size, encrypted }` | the research files loop: title, then size, then encrypted (`{ random: n, add: k }` = `RandomNumber ( n ) + k`), grow the databank until it fits, `PutData` |

A step that finds nothing shows the incompatible-save message and builds no mission, as the C++
`UplinkIncompatibleSaveGameAssert ... return NULL` does (the two random picks of SaveItForTheJury,
an `UplinkAssert` in C++, do the same instead of stopping the game).

`mission` is the `Mission` setters in the C++ order: `type`, `completion` (5 values, `null` = NULL),
`employer`, `contact`, `payment` (`n`, or `{ amount, max }` / `{ amount, max_factor }` = `(int) ( amount * factor )`),
`difficulty`, `min_rating`, `accept_rating`, `description`, `details`, `full_details`, `why_so_much_money`,
`how_secure`, `who_is_the_target`, `link` (local computer), `code` (`{ computer, code: "code" }`).

Mission text adds to the scene text values: `{ "ip_of": local }`, `{ "name_of": local }` (computer or person),
`{ "local": "username" }`, `{ "const": "PAYMENT_SPECIALMISSION_*" }` and whole numbers (printed as ints, like
`<< 10`), `{ "special_mission_description": SPECIALMISSION_* }` (the C++ `MISSION_DESCRIPTION` table, kept
in C++ because replies are matched against it), `{ "company_chars": local, "count": 4 }` (`%c%c%c%c` of the
company name) and `{ "index": true }` (the file number in `files`). Payments are written by their
`PAYMENT_SPECIALMISSION_*` names. Mods replace an entry by `id`; `"remove": true` brings back the C++.

`plot report` prints `plotmission[SPECIALMISSION_*]=data|code` for each mission built (the C++ functions
note `code` themselves) and `plot missions` lists the ids in data. The parity check requires `data` in the
data worlds and `code` in the code worlds, and fails if a mission in data is never built from data in any
run (the `maidenflight` runs build Maiden Flight in a `harness[maidenflight]` step).

## Moving a scene

1. Copy the texts with `tools/dev/plot-cstr.py uplink/src/world/generator/plotgenerator.cpp <first> <last>`
   (never retype story text).
2. Write the scene's ops in `data/plot/actN.json`, in the C++ order.
3. Build and run `tools/ci/plot-parity.sh build/linux/bin build/plotparity`. It must pass with the
   scene listed under "scenes that ran from data".

## The parity check

`tools/ci/plot-parity.sh` (CI Linux job, triage line `PLOT PARITY`) makes six worlds per run: loyalty ARC,
Arunmor, none and `arc+` plus the flag and `_mail` runs, seeds 1 to 3, scenes, missions and replies from data and from code. `core_plot_dump` runs bot
`plot run-all <loyalty>` in each, which runs every scene in order and records what each one
changed (news, mail, missions, scheduled scenes, plot state, people, computers' screens, files and
logs). The `_mail` runs (`arc mail`, `arunmor mail backfire`, `none mail backfire`) also mail ARC and
Arunmor between the scenes so every reply branch runs, and each `plotreply[ARC|ARUNMOR]` line must
say `data` (or `code` when that reply is not in data, and always in the code worlds); `arc_mail_complete`
also reaches both branches of every completion check (`plotcomplete[...]` lines, same rule). `RI_FROZEN_CLOCK=1` keeps real time out of world generation, so the same seed gives the
same world and every line is compared. Bot commands: `BOT.md` (`plot`).
