# Bot control mode

Lets a script or an assistant play and debug the game through text. It is off unless the
environment variable `UPLINK_BOT_DIR` names an existing folder. Use a throwaway profile too:

    $env:UPLINK_BOT_DIR  = "C:\temp\bot"
    $env:UPLINK_USER_DIR = "C:\temp\bot-profile"
    .\uplink.exe
    tools\bot\bot.ps1 -Dir C:\temp\bot state list

| Command | Effect |
|---|---|
| `state` | handle, date, balance, rating, mission and message counts |
| `option <name>` | one game option's value, e.g. `option game_firsttime` (read only) |
| `list [text]` | buttons on screen as `name\|x,y,w,h\|caption\|tooltip`, optionally filtered |
| `click <name>` | click a button; fails if something covers it |
| `clickat x y` | click a position |
| `type <text>` | type into the field last clicked |
| `key enter\|esc\|tab\|backspace` | press a key |
| `shot` | save a screenshot in the user folder |
| `where`, `files`, `logs` | the connected computer, its files and its logs. `files` gives `row=` per line, the number of the `fileserverscreen_file <row>` button; free-space rows are listed as `free` |
| `software`, `run <title> [version]` | programs you own; start one (same path as `software.run`), then `click` its target |
| `missions`, `messages`, `links [text]`, `heat` | your missions, mail, known addresses and heat |
| `econ ...`, `stock ...` | the living economy: prices, treasuries, news, contracts, payouts, trading (`WORLDECON.md`) |
| `world describe <computer>`, `world describe-company <name>`, `world describe-fixed`, `world vanilla` | one `key=value` line per fact about a computer or company (screens, accounts, security, files); the hand-made vanilla companies; which of them the last world built from data (`MODDING.md`, "Vanilla servers in data") |
| `world templates`, `world template-parity [seeds=N] [kind ...]`, `world describe-all` | the random-server templates from `data/servertemplates/` and how many servers of each the last world built from data or code; the check that each template builds the same computer from data as from C++ (one `kind` line per template, `DIFF` lines with the first differences, last line `template-parity ... result=PASS` or `FAIL`); every company and computer of the world (`MODDING.md`, "Server templates") |
| `world lans`, `world lan-parity [seeds=N] [lan\|layout\|system ...]` | the random-LAN data from `data/lantemplates/` and how often the last world (and later calls) built each computer, system and layout from data or C++ (`lan[<part>:<id>] data=N code=N`, then `variant[<layout>] <i>=<n>` for the picks made); the check that whole LANs (company sizes around every difficulty step), every layout (every variant of its first pick) and every system type build the same from data as from C++ (one `case` line per case, `DIFF` / `UNREPEATABLE` / `NOT_FROM_DATA` / `UNCOVERED` lines, last line `lan-parity ... result=PASS` or `FAIL`). `world describe` lists a LAN's systems (`lansystem[i]`) and links (`lanlink[i]`) (`MODDING.md`, "Random LANs") |
| `newagent [handle] [background=<id>] [city=<Name_With_Underscores>]`, `newagent cities` | from the login menu (`UPLINK_SEED=<n>` fixes the world): new world, register and log in a fresh agent (what the playtest-all bot session uses). Refused while an agent is logged in |
| `play start [hops]\|step\|auto\|set bail\|hops <n>\|stats\|log` | **real play**: plays a paid contract through the real screens and tools with the trace live (see *Real play*) |
| `timetrial setup [hops=<n>] [seed=<n>] [who=human\|bot]\|status\|result\|reset` | the time trial: the bot's day-one job as a launch mode for a human, with timestamps and a result file (`TIMETRIAL.md`) |
| `job list\|take\|do <n>\|auto [count]\|stats` | **shortcut** (no cracking, no game time, no trace): plays paid contracts end to end (see *Paid jobs*) |
| `shop`, `buy <title> [version]`, `route <ip> [hops]`, `peek <ip>` | the software list with prices, a purchase, a bounce route plus connect, and a computer's user records (debugging) |
| `plot describe\|report\|data\|missions\|complete\|run-all <arc\|arunmor\|none>[+]\|mail <ARC\|ARUNMOR> ...` | the Revelation plot's state, which scenes ran from data, and every scene run back to back (see *Plot*) |
| `ledger [reset]` | exact money figures: spent and earned per description, jobs with employer, companies hacked, peak heat per key |
| `mission ...` | mission templates: `templates`, `twists`, `view <company>`, `gen <id\|chain:id> [company]`, `roll <n>`, `board`, `accept <n>`, `done <n> [text]`, `tracked` (`MISSIONS.md`) |
| `mission texts [reload]`, `mission texts set <kind> <name> <index\|-1> <text>` | the contract texts loaded from `data/missiontexts/` (one `kind\|...` line each: fields, `part:` names, entry counts, `*` = changed by a mod) and the counters `applied`, `fallbacks`, `kept` (locale), `code_runs`; `set` changes one loaded text for a test (`\n` = newline) (`MODDING.md`, "Mission texts") |
| `mission text-parity [seeds=N] [kind ...]` | for each vanilla kind (all 15 by default) and seed (default 4): `srand`, generate with the C++ text, describe the mission (every text field, payment, ratings, completion strings, links, codes, the next `rand ()`), undo it (mission, added files, records, file server, balances); then with the data text; then with the C++ text again as a control. Lines `same\|kind\|seed\|description`, `DIFF\|...` with the first differing lines, `UNREPEATABLE\|...` (the undo missed something), `skip\|...` (no contract in ten tries), then `text-parity ... result=PASS\|FAIL`. PASS needs no difference and at least one field taken from data, so it only passes in English. `tools/ci/missiontext-parity.sh` runs it; scenario `tools\bot\scenarios\missiontexts.ps1` |
| `news texts [reload]`, `news texts set <kind> <name> <index\|-1> <text>` | the news story texts loaded from `data/newstexts/` (one `kind\|...` line each: fields, `part:` names, entry counts, `*` = changed by a mod) and the counters `applied`, `fallbacks`, `nodata` (a kind with no data), `kept` (locale), `code_runs`; `set` changes one loaded text for a test (`\n` = newline) (`MODDING.md`, "News texts") |
| `news text-parity [seeds=N] [kind ...]` | for each story kind (all 8 by default: `hacked_socialsecurity`, `hacked_academic`, `hacked_criminal`, `hacked_bank`, `destroyed`, `stolen`, `deleted`, `arrested`), each variant the code picks without a random number (recent hacks 1-4, file type, files deleted, the arrested person's rating) and each seed (default 6): `srand`, write the story with the C++ text, describe it (type, date, data1, data2, headline, details, the number of stories, computers, companies and people, the next `rand ()`), undo it (story, recent-hack count, rating); then with the data text; then with the C++ text again as a control. Market hooks are suspended meanwhile. Lines `same\|kind\|variant\|headline` (first seed), `DIFF\|...`, `UNREPEATABLE\|...`, `skip\|...` (no such computer or agent in this world), `unused\|...` (data entries no story used), then `text-parity ... entries=used/total never=... nodata=... result=PASS\|FAIL`. PASS needs no difference and at least one field taken from data, so it only passes in English. `tools/ci/newstext-parity.sh` runs it (and also fails on `unused`, `never` or `nodata`); scenario `tools\bot\scenarios\newstexts.ps1` |

Rivals (`RIVALGOALS.md`): `rivals list|traces|hunts`, `rivals hit <company>`, `rivals goal <handle> earn|hit|shadow|frame [company]`,
`rivals step <days>`, `rivals follow <trace>`, `rivals scrub <trace>`, `rivals grudge <handle> <n>`; the Rivals screen:
`rivals screen [open|close]`, `rivals trail <trace>`, `rivals locate <trace>`, `rivals strength <trace> <n>`.
Scenarios: `tools\bot\scenarios\rivals.ps1`, `tools\bot\scenarios\rivalsui.ps1`.

Saves v2 (`SAVES.md`, "JSON blocks"): `savejson list|dump [tag]|roundtrip|stats`. Scenario: `tools\bot\scenarios\savejson.ps1`.
Disconnect: `disconnect` (drop the connection), `disconnect click` (the menu bar button), `disconnect key` (Ctrl+D), `disconnect status`. Scenario: `tools\bot\scenarios\disconnect.ps1`.

UTF-8 text fields (`TEXT.md`): `text probes|roundtrip [name]|cuts [reset]|sample`. Scenario: `tools\bot\scenarios\text.ps1`.
Command layer (`COMMANDS.md`): `cmd <name> [json args]` runs a named command and prints its JSON envelope, `cmds [prefix]` lists them,
`events [since]` reads the event stream. New game features should add commands there (the Godot UI uses the same ones). Scenario: `tools\bot\scenarios\commands.ps1`.

Features add their own commands with `RiBotRegisterCommand` (`reimagined/bot/bot.h`).

## Playing

 Everything else is done with `list` and `click`: buy software and take jobs on their server screens, build a route on the world map (`click worldmap <ip>`, then `click worldmap_connect`), and set game speed with `click hud_speed 1`. Menus animate, so wait a second before listing a freshly opened one.

## Trace pursuit (`trace`)

| Command | Effect |
|---|---|
| `trace` | route hops (`hopN=ip\|ok or compromised\|clear or traced`), trace on/off and progress, seconds remaining, feds heat tier, gateway CPU, the last hop factor, the last target response and any lockout countdown |
| `trace begin` | start the trace on the live connection |
| `trace compromise <ip>` | mark a hop compromised (its trace step takes about a third of the time) |
| `trace respond tipoff\|reroute\|lockout` | force a target response |

Scripted run on Windows: `tools\playtest.bat -Modes pursuit` (also part of the standard and full suites).

## Paid jobs, the shortcut (`job`)

`job auto [count]` takes the best-paying playable contract from the Uplink BBS (it posts more if the board has none), builds a three-relay bounce route from the links the agent knows, connects, copies the file to the gateway (steal) or deletes it (destroy), clears the logs it left, disconnects, mails the employer and is paid. `job stats` gives `done`, `failed`, `earned`, `companies` and `last_error`. Only steal and destroy one named file are played; encrypted files need a Decrypter on the gateway and a full gateway memory fails the job (the reason is in `last_error`).

The macro skips the cracking tools, so a job costs no game time and no trace runs. It does use the real route and connection, file and log banks, mission check and payout. The timed session in `tools\bot\session.ps1` calls `job auto 2` every 15 s and the report shows jobs done, companies hacked and money. Scenario: `tools\bot\scenarios\jobs.ps1`. Why the bot earned $0 before: the timed session only sampled state and never played a job.

## Real play (`play`)

`play auto` is what the timed session calls about once a second while the game runs at normal speed. When idle it waits for the first-run dialogs to finish, buys Password_Breaker and Log_Deleter if the agent has none (the shop is a shortcut), takes the best playable contract and builds a bounce route (`play set hops <n>`, default 5 relays; the game only offers as many as the agent knows computers). Then, one decision per call, through the real screens: starts Password_Breaker on the login screen and waits for it, opens the file server, scrolls to the file, runs File_Copier or File_Deleter on it, closes the tool windows, opens Admin and the access logs and deletes the entries it left with Log_Deleter, disconnects, and mails the employer (a message is built instead of typed). It reads the live trace (`trace`) and disconnects when `bail` seconds are left (`play set bail <s>`, default 8); a trace that lands first ends the attempt as `traced`. `play stats` and `play log` give attempts, paid, traced, bailed, failed, earned and per-phase game seconds (crack, file, logs). It does not reroute, and it needs the contract's file on the file server and a plain login (security bypassers are not bought).

## Plot (`plot`)

The parity harness for the Revelation plot scenes in data (`PLOTDATA.md`). `plot describe` prints one `key=value` line per piece of plot state (act, scene, the three agents, flags, loyalty, versions, `numuses_revelation`, `completed_*`, `specialmissionscompleted`, `infected`, `revelation_*`). `plot report` lists `plotscene[A.S]=data|code` for each scene run since the last reset and `plotmission[SPECIALMISSION_*]=data|code` for each special mission built, `plot data` one `A.S` line per scene defined in data, and `plot missions` one `SPECIALMISSION_*` line per special mission defined in data. `plot run-all <arc|arunmor|none>` sets the loyalty, puts the clock back to the game start date, reseeds the random numbers from `UPLINK_SEED` and runs every scene through `PlotGenerator::Run_Scene` in story order (5.7, the game over, last) with no game time and no scheduler in between. Optional flags after the loyalty reach other branches: `cancelsmail`, `visitsites` (set `playercancelsmail` / `playervisitsplotsites`), `revelationfile` (RevelationCoreV0.7 in the player's gateway) and `maidenflight` (a `harness[maidenflight].` step before scene 1.1 gives the player that special mission, built as `PlayerContactsARC` builds it); `core_plot_dump <bin> "arc cancelsmail" <out>` passes them. After each scene it prints `scene[A.S].<key>=<value>` for every fact that changed (`<removed>` for gone ones): Uplink news, BBS and player missions, player mail, plot scenes waiting in the scheduler, plot state, people's status, story flags, and every computer's screens, files, logs and memory, plus the scene's `plotscene` line. A loyalty with `+` (`arc+`) also reaches the late act 5 branches: after 5.6 one Revelation launch (`harness[launch].` lines), then 5.5 twice (`scene[5.5].run2.`, `run3.`). It is a determinism check, not a story: scenes see state a real game would not have. `plot report` also lists `plotreply[ARC|ARUNMOR]=data|code` for each mail the player sent ARC or Arunmor. `plot mail <ARC|ARUNMOR> [attach <title> <version> [program|data]] [mission <SPECIALMISSION_*>]` mails the company from the player (the mission's description in the body, the file attached) through `PlayerContactsARC` / `ARUNMOR` and prints `handled=0|1`, the `plotreply` line and what changed. `run-all ... mail` sends a fixed set of such mails after scenes 1.1, 2.1 (with and without the B3 Sinkhole flag), 2.2, 2.3, 3.1, 4.15 (each mission named, then again with the `completed_*` flags set) and 5.1, printed as `mail[A.S#n].<key>=<value>`; `backfire` adds Revelation sent to Arunmor in 2.3, and the dump starts with `plotreplydata[ARC|ARUNMOR]=1` for each reply in data. `plot report` also lists `plotcomplete[SPECIALMISSION_*]=data|code` for each `IsMissionComplete_*` call (printed with the mail that made it), `plot complete` one `SPECIALMISSION_*` line per completion check in data (`data/plot/complete.json`), and the dump starts with `plotcompletedata[SPECIALMISSION_*]=1` for each. `run-all ... mail complete` also puts the world in the states the checks look for before more mails (lines `mail[A.S#n].complete.<key>=<value>`, a state that finds nothing it needs prints `complete.state[<name>]=missing`): in 2.2 the Arunmor internal services machine at infection 0.0 (Maiden Flight not complete), then 1.0 (complete, the story moves to 2.4); after the 4.15 mails the `completed_*` flags cleared, Arunmor's infection at -1.0 then 0.0 (Take Me To Your Leader no, then yes), `tracer_lastknownip` set to ARC's internal services IP (Tracer), files on the Arunmor and ARC file servers (ARC Infiltration, Darwin: an encrypted one, a duplicate and an out-of-range index, a lowercase title), a suspicious connection log on the framed man's bank from another personal computer (the wrong person), then from his own (framed), then his arrest in the news, and Arunmor's LAN in each of the four running/formatted states (Shiny Hammer, `version_faith` set to 0.5 first for the third so the 0.2 floor applies). `tools/ci/plot-parity.sh` runs it for each loyalty and seeds 1 to 3, with the scenes from data and with `RI_PLOT_FROM_CODE=1`, and compares (`tests/coreapi/plot_dump.cpp`).

## Ledger (`ledger`)

Every change to the player's balance goes through `Person::ChangeBalance`, which calls `RiBotLedgerNote` (one line, marked `ReImagined:`). `ledger` prints `start= spent= earned= end= hacked=`, then `spent|<description>|<total>|<count>`, `earned|...`, `job|<employer>|<company>|<pay>|play or job`, `hacked|<company>|<n>` and `heat|<key>|<peak>`. `ledger reset` starts a new count.
