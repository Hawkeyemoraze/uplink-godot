# Sim/UI command layer

> **TL;DR** One way in and one way out between the simulation and any interface. Named
> commands take a JSON object and return a JSON envelope; a typed event stream reports what
> changed. The Godot UI, the bot (text and JSON) and smoke modes all use the same layer, so
> anything the UI can do, a bot can test. Code: `uplink/src/reimagined/cmd/`.

This is the phase-4 prerequisite in `GODOT.md`: the Godot front end replaces the Eclipse
interface screen by screen, and each Godot screen reads and acts only through this layer.

## Pieces

| Piece | Where | What |
|---|---|---|
| Registry | `reimagined/cmd/cmd.h`, `cmd.cpp` | `RI_REGISTER_COMMAND`, argument checking, the reply envelope, `cmd.list`. No game headers (unit-tested alone) |
| Events | `reimagined/cmd/events.h`, `events.cpp` | `RiEventEmit`, a bounded ring (2048) read with a cursor. No game headers |
| Game side | `reimagined/cmd/cmd_game.cpp` | Logged-in check, date stamp, the session watcher, `game.state`, `events.since`, bot bridge, smoke mode `commands` |
| Agent commands | `reimagined/cmd/cmd_agent.cpp`, `agent_ops.h` | software, mail, missions, shop, heat; `agent_ops` is the one game path shared with the text bot `run`, `shop`, `buy`; smoke mode `cmdagent`, scenario `cmdagent.ps1` |
| Mission board | `reimagined/cmd/cmd_bbs.cpp` | `missions.available`, `mission.accept`, event `bbs.changed`; smoke mode `cmdbbs`, scenario `cmdbbs.ps1` |
| World commands | `reimagined/cmd/cmd_world.cpp` | game speed and save, gateway, economy and stocks, rivals, trace; reads and trades share their path with the text bot `econ`, `stock` (`worldecon_game.h`), `rivals` (`rivalgoals_game.h`), `trace` (`pursuit_game.h`); smoke mode `cmdworld`, scenario `cmdworld.ps1` |
| C API | `reimagined/coreapi/uplink_core.h` | `uc_command ( json )`, `uc_events ( since, max )` |
| Godot | `godot/src/uplink_core_node.*`, `godot/project/scripts/core_client.gd` | `UplinkCore.command(name, args)`, `events(since, max)`; `CoreClient.run()`, signal `event` |
| Tests | `tests/reimagined/test_cmd.cpp`, `tests/coreapi/core_api_test.cpp`, `godot/project/tests/test_commands.gd`, smoke `commands`, `tools/bot/scenarios/commands.ps1` | |

## Commands

```cpp
static bool Cmd_Connect ( const RiJson &args, RiCmdReply &reply )
{
    std::string ip = args.GetString ( "ip", "" );
    if ( !Known ( ip ) ) return reply.Fail ( "unknown_ip", "no computer at " + ip );
    ...
    reply.result.Set ( "computer", RiJson::Str ( name ) );
    return true;
}
RI_REGISTER_COMMAND ( "connection.connect", Cmd_Connect, "ip:string,hops:int?,route:array?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Bounce through known computers and connect to ip" );
```

- **Names** `<area>.<verb>`, lower case, never renamed once a scenario uses them.
- **Arguments** spec: `name:type`, `?` = optional; types `string int number bool object array any`.
  Missing, mistyped and unknown arguments are refused with `bad_args` before the command runs.
- **Flags** `RI_CMD_NEEDS_GAME` (refused with `no_game` at the menu), `RI_CMD_ACTION` (changes the game).
  A paused game (HUD pause, `game.speed` 0) is still a session (`RiCmdInSession`): commands answer and no
  `session.*` event fires; at the menu and after game over there is no session.
- **Replies** `{"ok":true,"cmd":..,"result":{..}}` or `{"ok":false,"cmd":..,"error":{"code":..,"message":..}}`.
  Layer codes: `bad_request`, `unknown_command`, `bad_args`, `no_game`. A command picks its own
  short snake_case codes; a bot or UI branches on the code, never on the message.
- **Requests** as text: `{"cmd":"game.state","args":{},"id":7}`; `id` is echoed.
- A command must not keep pointers into game lists across calls (`BUG_PATTERNS.md`): look things up again by name or index each call.
- Player-visible text in a result (screen titles, mail) is the game's own text; error messages are for developers, not `UT()` strings.

| Command | Args | What |
|---|---|---|
| `cmd.list` | `prefix:string?` | every command: name, args, action, needs_game, summary |
| `game.state` | | `running`; when running: handle, date, balance, rating, missions, messages, `remote` {ip, computer, connected, screen, title, subtitle}, `trace` {active, progress, hops} |
| `session.list` | | at any time: `running`, `handle` and `balance` when an agent is logged in, saved `agents`, and the choices for `session.new`: `cities`, `backgrounds`, `difficulties` |
| `session.new` | `handle:string,password:string,background:string?,city:string?,difficulty:string?,opening:bool?` | action, at the login screen: new world and agent, as New Game plus the registration page (its own Done script); ends disconnected on the agent's own gateway with the HUD, as the game's short registration path does. `opening` opts in to the C6 opening day as answering Yes to the tutorial question does. Codes `session_running`, `bad_handle` (empty, reserved, or one of `: / \ ? . , " < > \| *` or a space), `bad_password` (1 to 32 characters), `exists`, `unknown_background`, `unknown_difficulty`, `unknown_city` (the agent is created at the default city), `failed` |
| `session.load` | `handle:string` | action, at the login screen: loads a saved agent as the login screen's Proceed does. Codes `session_running`, `no_agent`, `failed` |
| `session.end` | | action: saves and logs out to the login screen, as the HUD's main-menu button does -> saved, running. Code `no_agent` |
| `events.since` | `since:int?,max:int?` | the event read below, for a bot that only has commands |
| `map.locations` | | what the world map shows: `width`, `height` (virtual map size), `gateway` and `locations` [{ip, computer, x, y, colored, displayed, in_route}] (known links that are displayed or in the route, link order), `route` [ips], `connected` (`cmd_map.cpp`) |
| `news.list` | `max:int?` | the Uplink news board, newest first: `count`, `items` [{index, date, headline, details, type}] (default 50) (`cmd_uplink.cpp`) |
| `uplink.rankings` | `max:int?` | the rankings screen's order (agents and the player by Uplink score): `count`, `items` [{rank, handle, score, rating, rating_name, status (active, in_jail, deceased), player}] (default top 10), `player` (the same, with the player's rank) |
| `hardware.list` | `type:int?` | gateway parts: `items` [{title, type, type_name, cost, size, data, details, can_buy, refusal, reason}], `pending` [{title, due}] engineer visits |
| `hardware.buy` | `item:string` | pays and books the engineer like the hardware screen (installed about 14 game hours later); codes `not_for_sale`, `no_money`, `no_fit`, `no_memory`, `owned`; event `shop.bought` |
| `links.list` | `filter:string?` | known addresses in link order: `count`, `links` [{index, ip, computer}]; `filter` matches part of the ip or the name (`cmd_connection.cpp`) |
| `connection.state` | | `connected`, `ip`, `computer` (empty when idle), `gateway`, `route` [ips, gateway first, target last], `hops` (bounces), `trace` {active, progress, percent, traced} |
| `connection.connect` | `ip:string,hops:int?` | action. Bounces through up to `hops` (default 2, 0..16) known, running computers that pass the world map's bounce check, in link order, then connects and opens the target's first screen (what the map does after dialling). Result as `connection.state`. Codes: `already_connected`, `unknown_ip` (empty or no computer there), `is_gateway`, `not_known` (not in your links), `offline`, `route_refused` (bounce check, message says why), `connect_failed`, `bad_args` (hops out of range) |
| `connection.connect` | `ip:string,hops:int?,route:array?` | action. `route` is the player's own bounce list (ips in order, each known, running and used once; not with `hops`). Otherwise Bounces through up to `hops` (default 2, 0..16) known, running computers that pass the world map's bounce check, in link order, then connects and opens the target's first screen (what the map does after dialling). Result as `connection.state`. Codes: `already_connected`, `unknown_ip` (empty or no computer there), `is_gateway`, `not_known` (not in your links), `offline`, `route_refused` (bounce check, message says why), `connect_failed`, `bad_args` (hops out of range) |
| `connection.disconnect` | | action. What the world map's Disconnect button does (disconnect, reset the route, gateway screen). Result {ip, computer, connected}. Code `not_connected` |
| `remote.screen` | | `connected`, `ip`, `computer`, `screen` (index on the computer), `type` (`SCREEN_*` id, -1 = none), `kind` (`message`, `password`, `menu`, `fileserver`, `log`, ...; `reimagined` for added screens), `visible`, `title`, `subtitle`; on a message screen also `text` and `button` (its Continue caption, pressed with `remote.back`); on a dialog `search` (true = a record database search dialog, see `record.search`) |
| `remote.files` | | files of the connected computer: `ip`, `computer`, `memory`, `files`, `offset` (rows scrolled off the file server screen), `rows` [{row, free, memory, size; files also index, title, type program/data, version, encrypted}]. Rows are numbered like the file server buttons and the bot `files` (shared `reimagined/bot/filerows.h`); reads the data bank whatever screen is shown. Code `not_connected` |
| `remote.logs` | | access logs of the connected computer: `ip`, `computer`, `count`, `logs` [{index, type, date, from_ip, from_name, suspicious, text}]. Code `not_connected` |
| `software.list` | | gateway memory: `items` [{index, title, version, size, type (`program`/`data`), software_type, encrypted, compressed}], `memory`, `used` |
| `software.run` | `title:string,version:number?` | action: starts the program through the task manager (highest owned version unless given) -> title, version, pid. Codes `not_owned`, `not_program` (a data file), `refused` (task limit, damaged copy) |
| `messages.list` | | `items` [{index, from, subject, date, attachment?}] |
| `message.read` | `index:int` | one mail: index, from, to, subject, date, body, attachment?, links. Code `no_message` |
| `missions.list` | | `items` [{index, employer, contact, pay, description, details, full_details, due?}] |
| `mission.complete` | `index:int,attach:string?` | action: mails the contact as Send Mail does (from PLAYER, the description in the body, a copy of gateway file `attach`); the contact reads it at once with `Person::Update` -> completed, employer, paid. Codes `no_mission`, `not_owned` (no such gateway file), `no_contact`, `not_accepted` (the employer's reason arrives as mail) |
| `missions.available` | `hub:string?` | contracts on the Uplink BBS (`all`, `legal` or `black_market`; the black market only once unlocked): rating, hubs, black_market, `items` [{index, hub, employer, pay, difficulty, min_rating, accept_rating, accept_rating_name?, readable, description (empty when not readable), can_accept, why?}]. `index` is the board position `mission.accept` takes; `why` is a refusal code below |
| `mission.accept` | `index:int` | action: the BBS Accept button's rules (`BBSScreenInterface::AcceptClick`); the contract moves to `missions.list` -> accepted, employer, pay, description, mission_index. Codes `no_mission`, `hidden` (rating below min_rating), `contact_employer` (accept_rating -1), `refused` (trace-the-player contracts), `rating_too_low`, `locked` |
| `shop.list` | | Uplink software for sale: `items` [{title, software_type, owned, versions [{version, cost, size}]}] (cost after the starting-city bonus) |
| `shop.buy` | `title:string,version:number?` | action: the Purchase button's path (HUD upgrades, bypassers, LAN tools too; first version unless given) -> title, version, cost, balance. Codes `not_for_sale` (title or version), `no_money`, `no_memory`, `needs_upgrade` (bypasser / LAN tool without its HUD upgrade) |
| `agent.heat` | `top:int?` | `total` and `top` [{key, heat}] hottest first (default 20) |
| `game.speed` | `speed:int?` | action. Reads, or sets like the HUD speed buttons (and the ZephyrOS menu-bar control): 0 paused, 1 normal, 2 fast, 3 megafast (4 only in cheat builds). Result `speed`, `name`, `previous`, `max`, `speeds` [names]. Code `bad_speed` (out of range; the speed is unchanged) |
| `game.save` | | action. Saves the agent now through `App::SaveGame` (the live profile, as autosave and log out do; a paused game is saved as running and stays paused). Result handle, path, bytes. Codes `not_saveable` (not registered yet), `save_failed` (no file written) |
| `gateway.state` | | `id`, `model` {name, description, max_cpus, max_memory, max_upgrades, max_security, bandwidth}, `pending_model` (bought, fitted at next log in), `nuked`, `proximity`, `cpu` {speed, count, rating, cores, threads, line}, `gpu` {cracking}, `ram` {gb, sticks, mts, program_bonus}, `memory` {size, slots, files, used, storage_factor, auto_arrange}, `modem` {type, speed, bandwidth}, `power` {draw, cpu_watts, gpu_watts, supply, cooling, throttle, debt, last_bill, upkeep}, `hud_upgrades` [map_shows_trace, connection_analysis, irc_client, lan_view], `task_manager_tier`, `hardware` [{name, type cpu/modem/cooling/memory/security/power/taskmgr/defense/gpu/ram/storage/other, value}], `security` {devices, count, firewall_tier, intrusion_monitor, backup_array, threat quiet/rumours/interest/hostile, under_attack} (`HARDWARE.md`, `DEFENSE.md`) |
| `econ.summary` | | `seeded`, `companies`, `trading`; once the market runs: `index`, `day_change_pct`, `mood`, `regime`, `panic`, `treasury`, `flush`/`tight`/`crunch` company counts (`WORLDECON.md`) |
| `econ.companies` | `filter:string?,limit:int?` | `count`, `companies` [{name, sector, price, day_change_pct, trading, status, stress, runway, cash, budget, hiring, pay, rating, standing, owned}] in market order; `filter` matches part of the name (default limit 200) |
| `econ.company` | `name:string` | one company as above plus `high`, `low`, `day_open`, `prev_close`, `daily` (last 30 closes), `hourly` (last 24). Code `unknown_company` (exact name) |
| `econ.news` | `limit:int?` | `count`, `news` [{index, date, headline, details, type, subject}] newest first (default 20; `type` 1701+ are market stories, `subject` the company or IP) |
| `stock.portfolio` | | `holdings` [{company, shares, price, value, paid}], `value` (all holdings at market), `balance` |
| `stock.quote` | `company:string,qty:int?` | the company as in `econ.companies` plus, for `qty` (default 1): `fill` (price per share after the order's own impact), `fee`, `cost`, and `max_affordable`. Codes `unknown_company`, `bad_qty` |
| `stock.buy` | `company:string,qty:int` | action. The trading screen's path (`RiTradeShares`: the fill moves the price, broker fee) -> company, qty, owned, cost, balance. Codes `unknown_company`, `bad_qty` (< 1), `no_money`, `not_trading` (suspended / defunct), `banned` (regulator), `refused` (other, message says why) |
| `stock.sell` | `company:string,qty:int` | action. As `stock.buy`; sells at most what is owned (qty in the result is negative, cost negative = proceeds). Codes as `stock.buy` plus `no_shares` (none owned) |
| `rivals.list` | | `rivals` [{index, handle, name, state (exposed/allied/hostile/watching/active), status (the screen's word), goal, target, progress, needed, money, score, grudge, notoriety, contracts, raids}], `completed`, `abandoned`, `frames`, `scrubbed`, `traces`, `hunts`, `day` (`RIVALGOALS.md`) |
| `trace.state` | | the trace pursuit (`PURSUIT.md`): `connected`, `active`, `hops`, `progress`, `remaining_seconds` (-1 = no countdown), `feds_tier`, `cpu`, `factor`, `response`, `lockout_in`, `route` [{ip, compromised, traced}] gateway first, `saved` {progress, hops, penalty_pending} |
| `remote.login` | `user:string?,password:string` | action: on the user ID or password screen shown, fills its boxes and runs its own Proceed (check, access log, admin trace, A4 remembered login) -> screen, type, title, subtitle, security_level, security_name. Codes `not_connected`, `wrong_screen`, `not_ready` (screen not built yet), `refused` |
| `remote.options` | | the menu shown: options [{option, caption, security, allowed}], security_level. Code `wrong_screen` |
| `remote.menu` | `option:int` | action: picks a menu option as clicking it does (refused when your security level is above the option's, the rule that dims it) -> the new screen. Codes `wrong_screen`, `no_option`, `denied`, `no_screen` |
| `remote.back` | | action: the Close / Continue / OK of the screen shown (message with a button, file server and other generic screens, logs, links, BBS, disconnected). Codes `wrong_screen`, `no_screen` |
| `remote.links` | `filter:string?` | the links screen shown (InterNIC, a company's links, your own links; works while disconnected on the gateway's own links): `type` (all, local, player), `filter`, `count`, `items` [{index, ip, computer, known}] (known = already in your links). `filter` types into its filter box and presses Filter. Codes `wrong_screen`, `not_ready` (no filter box) |
| `link.add` | `ip:string` | action: adds a row of the links screen shown to your links, as its + button does (the list scrolls there first) -> ip, added. Codes `wrong_screen` (also on your own links), `no_link` (not on this screen), `known`, `not_ready`, `refused` |
| `link.delete` | `ip:string` | action: on your own links screen, removes a link as its delete button does -> ip, deleted. Codes `wrong_screen`, `no_link`, `protected` (InterNIC), `not_ready`, `refused` |
| `record.search` | `name:string` | action: on a record database's search dialog (academic, criminal, social security), types the name and presses OK; the record screen opens and looks through the records over game time as in the game -> as `record.view` (`searching` true); `record.found` follows. Codes `not_connected`, `not_ready`, `wrong_screen`, `bad_args` |
| `record.view` | | the record screen shown: `kind` (record, academic, criminal, socsec), computer, index (-1 none), searching, name, `fields` {field: value as the screen shows it}, editable, `actions` (set, goto, add, clear, arrest), `count` (records screen). Codes `not_connected`, `not_ready`, `wrong_screen` |
| `records.list` | `name:string?` | the generic records screen's records: computer, current, `items` [{index, name}] (`name` = case-blind part of the name). Code `wrong_screen` |
| `record.goto` | `index:int` | action: shows that record on the records screen, as Prev / Next do -> as `record.view`. Codes `wrong_screen`, `no_record` |
| `record.set` | `fields:object` | action: types the values into the screen's boxes ({field: value}, names as `record.view` shows) and presses its Commit (records, academic, social security screens; the screen's own proxy check, change and access log) -> as `record.view`, committed, message. Codes `wrong_screen`, `bad_args`, `read_only` (no Commit at your access level), `searching`, `no_record`, `unknown_field` (nothing changed), `blocked` (proxy) |
| `record.criminal` | `action:string,conviction:string?` | action: on a criminal record, `add` (a conviction), `clear` (the history) or `arrest`, as its buttons do -> as `record.view`, done, message_title/message (the screen's answer, e.g. Arrest Authorised). Codes `wrong_screen`, `bad_args`, `read_only`, `searching`, `no_record`, `blocked` |
| `tools.list` | | running programs: `tasks` [{pid, name}]; File_Copier, File_Deleter and Log_Deleter add state (idle/working/waiting_for_target/replacing/finished), progress, needed, percent; Password_Breaker adds them as letters found of the length, Dictionary_Hacker as words tried of the dictionary (state failed: not in the dictionary) |
| `tool.run` | `title:string,version:number?,file:int?,log:int?,login:bool?,user:string?,memory:int?` | action: starts an owned program (`software.run`) and aims it the way the player does, by clicking on the screen shown: `file` = a `remote.files` row on the file server screen, `log` = a `remote.logs` index on the log screen (the screen scrolls there first; the click leaves the screen's own access log), `login:true` = the code box of a user ID or password screen for Password_Breaker or Dictionary_Hacker (`user` types the name first; empty means admin, as in the game). The cracker runs over game time, fills the box and gives the agent the access code; `tool.ended` then carries `cracked`, `user` and `password`. `memory` = a gateway memory slot (`slot` in `software.list`, which lists every file in gateway memory) for File_Deleter and the like: the HUD's memory banks panel opens, scrolls to the slot, the slot is clicked, and the panel closes again. -> the task, version, target (and user). Codes `bad_args` (not exactly one of file/log/login/memory, or `user` on a password-only screen), `not_connected`, `not_ready`, `wrong_screen`, `wrong_tool` (login with another program), `unknown_user` (the computer has no such user: the tool closed itself), `no_file` (also an empty memory slot), `no_log`, `blocked` (firewall for files, proxy for logs), `not_owned`, `not_program`, `refused` |
| `tool.deliver` | `pid:int,slot:int?` | action: puts a File_Copier download that is `waiting_for_target` into gateway memory (`slot`, or the first place it fits), as clicking a memory slot does. Codes `no_task`, `wrong_tool`, `not_ready`, `bad_slot`, `no_memory` |
| `tool.close` | `pid:int` | action: closes a running program as its close button does -> pid, closed. Code `no_task` |
| `bank.accounts` | | the player's accounts: `items` [{ip, bank, account, name, balance, loan}], `total`, `connected_bank` (ip of the bank connected to, else empty) (`cmd_bank.cpp`) |
| `bank.open` | `name:string,password:string` | action: opens an account at the bank the player is connected to, as its "open account" screen does (link to the bank kept) -> ip, account, bank. Codes `not_connected` (no bank connected), `bad_args` (empty name or password), `name_taken`; event `bank.opened` |
| `bank.transfer` | `from_ip:string,from_account:string,to_ip:string,to_account:string,amount:int` | action: moves money from one of the player's accounts while connected to its bank (the transfer screen's rule) through `BankAccount::TransferMoney` (logs, robbery check, C6 "Moving money") -> balance (source after), amount. Codes `bad_amount` (< 1), `not_yours`, `not_connected`, `no_account`, `same_account`, `no_money`, `failed`; event `bank.transfer` |
| `agent.status` | | the local Status screen (AGENT STATUS), read as StatusInterface reads it: `handle`, `uplink` {grade (the screen's "GRADE n"), rating, name, score}, `neuromancer` {rating, name, score}, `credit_rating`, `criminal` {record (the player has one), convictions (its Convictions field, "None" without one)}, `background`, `awards` [{index, title, description}] (completed special missions). Godot Status app |
| `analyser.state` | | the local Connection Analyser: `installed` (HUD_ConnectionAnalysis), `connected`, `localhost`, `ip`, `computer`, `monitoring` (the security monitor is active), `screen_open` (the classic panel), `systems` [{index, name, type (proxy, firewall, encryption, monitor), level, enabled, bypassed, secure (the screen's padlock: enabled and not bypassed), monitored (its red box), bypasser (the tool for it), bypasser_version (owned, 0 = none)}]; systems are empty while not installed or not connected. Godot Analyser app |
| `analyser.bypass` | `index:int,version:number?` | action: starts the owned bypasser for that system (highest version unless given), makes it the task manager's target program and clicks the system on the classic analyser (the panel opens for the click and closes again), so `SecurityBypass::SetTarget` runs as for the player -> index, system, title, version, pid, level, bypassed (false: the version is below the system's level; the task keeps running as in the game). Codes `not_installed`, `not_connected`, `no_system`, `not_owned`, `not_ready` (no HUD, or a system the analyser does not show: it shows at most three), `refused` |
| `irc.state` | | the local IRC screen: `installed` (HUD_IRC-Client), `connected`, `online` (the socket is still open), `server`, `port`, `channel`, `nick`, `realname` (the live session's, else the screen's starting boxes), `screen_open`, `users` [{name, op}], `lines` [{user ("" for server lines), text, kind (text, action, joinpart, topic, motd, mode, info)}] (the screen's 200-line buffer). Also hands lines received on irclib's thread to the game, as the open screen does each frame. Godot IRC app |
| `irc.connect` | `server:string?,port:int?,channel:string?,nick:string?,realname:string?` | action: types the values (defaults as the screen starts: irc.uplinkcorp.net, 6667, #Uplink, the agent's handle) into the screen's boxes and presses Connect (the panel opens for the click and closes again; the chat stays connected) -> connected, server, port, channel, nick. Codes `not_installed`, `already_connected`, `bad_args`, `connect_failed`, `not_ready` |
| `irc.disconnect` | | action: presses the screen's Disconnect (sends QUIT; waits up to 5 s for the server to close) -> connected. Codes `not_connected`, `not_ready` |
| `irc.send` | `text:string` | action: types the line into the screen's input box and presses Post (`/action ...`, `/nick ...` as on the screen; at most 400 characters) -> sent. Codes `bad_args`, `not_connected`, `not_ready` |

## Events

`{"seq":12,"type":"agent.balance","date":"14:02.10, 24 March 2010","data":{"balance":3123,"change":123}}`

`seq` starts at 1 and only grows (also across new games and loads). Read with a cursor:
`RiEventsSince ( cursor )` / `uc_events ( cursor, max )` returns `{"next":..,"dropped":..,"events":[..]}`;
pass `next` back next time. `dropped > 0` means the ring overflowed before you read: re-read
your state with commands. Every read first runs the watcher, so a read right after a command
already sees its effects.

| Type | Data | When |
|---|---|---|
| `session.started` | handle | an agent is logged in (new game, load, a handle change during registration) |
| `session.ended` | handle | log out, or a new game / load replaces the session |
| `agent.balance` | balance, change | the balance changed; once with change 0 at session start |
| `agent.transaction` | amount, description, balance | one per change to the player's account (`Person::ChangeBalance`), exact even when several land between reads |
| `agent.rating` | rating, change | the Uplink rating changed |
| `message.received` | index, from, subject | a new mail (not mail the save already held) |
| `message.removed` | count | mail was deleted |
| `mission.added` | index, employer, pay, description | a mission was accepted or given |
| `mission.removed` | count | a mission ended (done, failed, abandoned) |
| `bbs.changed` | count, change | contracts were posted on or taken off the Uplink BBS |
| `connection.changed` | ip, computer, connected, hops | the remote host or the link state changed |
| `screen.changed` | screen, title, subtitle, computer | the remote screen changed |
| `trace.started`, `trace.progress`, `trace.ended` | hops, progress | an active trace started, moved a hop, stopped |
| `world.day` | | the game date passed midnight |
| `game.speed` | speed, name, previous | the game speed changed (`game.speed`, the HUD, ZephyrOS, a script); a command's change is reported at once |
| `game.saved` | handle | the live profile was written (`game.save`, autosave, log out) |
| `stock.trade` | company, qty (signed), price (fill per share), fee, owned, balance | a share trade went through, from any screen, standing order or command (`RiTradeShares`) |
| `world.news` | headline, type, subject, news_date | a news story was posted (any source; stories a loaded save already held are not reported) |
| `shop.bought` | kind (hardware), title, type, type_name, cost, balance, message | `hardware.buy` bought a part |
| `tool.ended` | pid; for a login crack also login, ip, cracked, user?, password (only when cracked) | a program started by `tool.run` stopped (closed, or it closed itself). A crack counts when the agent now holds the access code the tool gives on success |
| `record.found` | as `record.view`, plus found | a record screen's search stopped: found = it is showing the record searched for |
| `bank.opened` | ip, account | `bank.open` opened an account |
| `bank.transfer` | from_ip, from_account, to_ip, to_account, amount | `bank.transfer` moved money |

The session watcher (`cmd_game.cpp`) diffs these facts every frame and before every read, so
no original file had to change. A feature with its own news emits directly: `RiEventEmit ( "rivals.hunt", data )`;
add the type to the table above.

## Bot

| Command | Effect |
|---|---|
| `cmd <name> [json args]` | runs a command, prints the envelope as one JSON line: `cmd game.state`, `cmd events.since {"since":10}` |
| `cmds [prefix]` | `name\|args\|action or query\|summary` per line |
| `events [since]` | `next=<n> dropped=<n>`, then one JSON event per line |

On the Godot desktop: `ui cmd <name> [json]` runs it through `CoreClient` (the path the UI uses),
`ui events [type prefix]` lists the last 64 events Godot received, `ui status` shows the menu-bar
status that is driven by `session.*` and `agent.balance` events.

Scenario: `tools\bot\scenarios\commands.ps1`. Smoke mode: `commands` (`SMOKE_TESTS.md`).
Connection and remote commands: scenario `tools\bot\scenarios\cmdconnection.ps1`, smoke mode `cmdconnection`.
Remote screens (login, menus, back): smoke mode `cmdremote`, scenario `cmdremote.ps1`. Files and logs change only through tools that run over game time (File_Copier, File_Deleter, Log_Deleter); their commands are `tools.*` / `tool.*` (smoke mode `cmdtools`, scenario `cmdtools.ps1`); the password crackers use `tool.run {login:true}` (smoke mode `cmdcrack`, scenario `cmdcrack.ps1`); gateway memory files use `tool.run {memory}` (smoke mode `cmdmemory`, scenario `cmdmemory.ps1`). Links screens: smoke mode `cmdlinks`, scenario `cmdlinks.ps1`.

World commands (speed, save, gateway, economy, stocks, rivals, trace): scenario `tools\bot\scenarios\cmdworld.ps1`, smoke mode `cmdworld`.

Text bot commands that read the game are formatters over these commands (plan step 3), so the text, the
Godot apps and the API cannot drift apart: `state` and `where` print `game.state`, `links` prints `links.list`,
`files` / `logs` print `remote.files` / `remote.logs`, `heat` prints `agent.heat`,
`software` prints `software.list`, `messages` prints `messages.list` + `message.read`, `missions` prints `missions.list`,
`shop` / `buy` print `shop.list` / `shop.buy`. Helpers: `reimagined/bot/botcmd.h`. Their output is unchanged, except that a
paused game now counts as running (as for every command). `tests/coreapi` checks text and command agree.

## Plan

1. (this) the layer, `game.state`, events, C API, Godot client, bot bridge.
2. Game commands per area, each with events and tests: connection and route, remote screens and
   files and logs, software and tools, mail and missions, shop and gateway, economy and rivals.
3. Bot text commands become formatters over the same commands, so there is one implementation (in progress: see Bot).
4. Godot apps (Mail, Missions, Network, ...) built on `CoreClient` only; the Eclipse screen for
   each app goes when its Godot app has bot coverage.
