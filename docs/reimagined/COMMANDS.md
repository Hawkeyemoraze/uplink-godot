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
RI_REGISTER_COMMAND ( "connection.connect", Cmd_Connect, "ip:string,hops:int?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Bounce through known computers and connect to ip" );
```

- **Names** `<area>.<verb>`, lower case, never renamed once a scenario uses them.
- **Arguments** spec: `name:type`, `?` = optional; types `string int number bool object array any`.
  Missing, mistyped and unknown arguments are refused with `bad_args` before the command runs.
- **Flags** `RI_CMD_NEEDS_GAME` (refused with `no_game` at the menu), `RI_CMD_ACTION` (changes the game).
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
| `events.since` | `since:int?,max:int?` | the event read below, for a bot that only has commands |
| `hardware.list` | `type:int?` | gateway parts: `items` [{title, type, type_name, cost, size, data, details, can_buy, refusal, reason}], `pending` [{title, due}] engineer visits |
| `hardware.buy` | `item:string` | pays and books the engineer like the hardware screen (installed about 14 game hours later); codes `not_for_sale`, `no_money`, `no_fit`, `no_memory`, `owned`; event `shop.bought` |
| `links.list` | `filter:string?` | known addresses in link order: `count`, `links` [{index, ip, computer}]; `filter` matches part of the ip or the name (`cmd_connection.cpp`) |
| `connection.state` | | `connected`, `ip`, `computer` (empty when idle), `gateway`, `route` [ips, gateway first, target last], `hops` (bounces), `trace` {active, progress, percent, traced} |
| `connection.connect` | `ip:string,hops:int?` | action. Bounces through up to `hops` (default 2, 0..16) known, running computers that pass the world map's bounce check, in link order, then connects and opens the target's first screen (what the map does after dialling). Result as `connection.state`. Codes: `already_connected`, `unknown_ip` (empty or no computer there), `is_gateway`, `not_known` (not in your links), `offline`, `route_refused` (bounce check, message says why), `connect_failed`, `bad_args` (hops out of range) |
| `connection.disconnect` | | action. What the world map's Disconnect button does (disconnect, reset the route, gateway screen). Result {ip, computer, connected}. Code `not_connected` |
| `remote.screen` | | `connected`, `ip`, `computer`, `screen` (index on the computer), `type` (`SCREEN_*` id, -1 = none), `kind` (`message`, `password`, `menu`, `fileserver`, `log`, ...; `reimagined` for added screens), `visible`, `title`, `subtitle` |
| `remote.files` | | files of the connected computer: `ip`, `computer`, `memory`, `files`, `offset` (rows scrolled off the file server screen), `rows` [{row, free, memory, size; files also index, title, type program/data, version, encrypted}]. Rows are numbered like the file server buttons and the bot `files` (shared `reimagined/bot/filerows.h`); reads the data bank whatever screen is shown. Code `not_connected` |
| `remote.logs` | | access logs of the connected computer: `ip`, `computer`, `count`, `logs` [{index, type, date, from_ip, from_name, suspicious, text}]. Code `not_connected` |
| `software.list` | | gateway memory: `items` [{index, title, version, size, type (`program`/`data`), software_type, encrypted, compressed}], `memory`, `used` |
| `software.run` | `title:string,version:number?` | action: starts the program through the task manager (highest owned version unless given) -> title, version, pid. Codes `not_owned`, `not_program` (a data file), `refused` (task limit, damaged copy) |
| `messages.list` | | `items` [{index, from, subject, date, attachment?}] |
| `message.read` | `index:int` | one mail: index, from, to, subject, date, body, attachment?, links. Code `no_message` |
| `missions.list` | | `items` [{index, employer, contact, pay, description, details, full_details, due?}] |
| `mission.complete` | `index:int,attach:string?` | action: mails the contact as Send Mail does (from PLAYER, the description in the body, a copy of gateway file `attach`); the contact reads it at once with `Person::Update` -> completed, employer, paid. Codes `no_mission`, `not_owned` (no such gateway file), `no_contact`, `not_accepted` (the employer's reason arrives as mail) |
| `shop.list` | | Uplink software for sale: `items` [{title, software_type, owned, versions [{version, cost, size}]}] (cost after the starting-city bonus) |
| `shop.buy` | `title:string,version:number?` | action: the Purchase button's path (HUD upgrades, bypassers, LAN tools too; first version unless given) -> title, version, cost, balance. Codes `not_for_sale` (title or version), `no_money`, `no_memory`, `needs_upgrade` (bypasser / LAN tool without its HUD upgrade) |
| `agent.heat` | `top:int?` | `total` and `top` [{key, heat}] hottest first (default 20) |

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
| `connection.changed` | ip, computer, connected, hops | the remote host or the link state changed |
| `screen.changed` | screen, title, subtitle, computer | the remote screen changed |
| `trace.started`, `trace.progress`, `trace.ended` | hops, progress | an active trace started, moved a hop, stopped |
| `world.day` | | the game date passed midnight |
| `shop.bought` | kind (hardware), title, type, type_name, cost, balance, message | `hardware.buy` bought a part |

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

## Plan

1. (this) the layer, `game.state`, events, C API, Godot client, bot bridge.
2. Game commands per area, each with events and tests: connection and route, remote screens and
   files and logs, software and tools, mail and missions, shop and gateway, economy and rivals.
3. Bot text commands become formatters over the same commands, so there is one implementation.
4. Godot apps (Mail, Missions, Network, ...) built on `CoreClient` only (Mail and Missions: `godot/project/scripts/apps/`, `GODOT.md`); the Eclipse screen for
   each app goes when its Godot app has bot coverage.
